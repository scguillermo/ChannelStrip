// =============================================================================
//  Dynamics.h — procesadores de dinámica adicionales:
//    · Gate:            puerta de ruido / expansor con histéresis, hold y
//                       filtros en el detector (HPF/LPF)
//    · TransientShaper: realza o suaviza el ataque y la cola de cada golpe
//                       (independiente del nivel)
// =============================================================================
#pragma once

#include "Biquad.h"
#include <atomic>

namespace cs
{
    // ------------------------------------------------------------------------
    class Gate
    {
    public:
        static constexpr float kHpfOffHz = 20.0f, kLpfOffHz = 20000.0f;

        struct Params
        {
            bool  expander     = false;   // false = puerta, true = expansor 1:2
            float thresholdDb  = -50.0f;
            float rangeDb      = 40.0f;   // atenuación máxima
            float attackMs     = 1.0f;
            float holdMs       = 50.0f;
            float releaseMs    = 120.0f;
            float hysteresisDb = 4.0f;
            float scHpfHz      = kHpfOffHz;
            float scLpfHz      = kLpfOffHz;
        };

        void prepare (double sr) noexcept
        {
            sampleRate = sr;
            levelRelease = (float) std::exp (-1.0 / (0.010 * sr));   // envolvente de pico, 10 ms
            updateCoeffs();
            reset();
        }

        void reset() noexcept
        {
            hpf.reset(); lpf.reset();
            env = 0.0f; gainDb = -params.rangeDb; open = false; holdCounter = 0;
        }

        void setParams (const Params& p) noexcept
        {
            const bool filtersChanged = std::abs (p.scHpfHz - params.scHpfHz) > 0.01f || std::abs (p.scLpfHz - params.scLpfHz) > 0.5f;
            params = p;
            updateCoeffs (filtersChanged);
        }

        void process (float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);
            const bool useHpf = params.scHpfHz > kHpfOffHz + 0.5f;
            const bool useLpf = params.scLpfHz < kLpfOffHz - 1.0f;
            float minGain = 0.0f;

            for (int i = 0; i < numSamples; ++i)
            {
                float peak = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    float s = data[ch][i];
                    if (useHpf) s = hpf.process (s, ch);
                    if (useLpf) s = lpf.process (s, ch);
                    peak = std::max (peak, std::abs (s));
                }
                env = peak > env ? peak : peak + levelRelease * (env - peak);
                const float lv = gainToDb (env, -120.0f);

                float target;
                if (! params.expander)
                {
                    if (lv > params.thresholdDb)                              { open = true; holdCounter = holdSamples; }
                    else if (lv < params.thresholdDb - params.hysteresisDb)
                    {
                        if (holdCounter > 0) --holdCounter; else open = false;
                    }
                    target = open ? 0.0f : -params.rangeDb;
                }
                else
                {
                    // Expansor 1:2 por debajo del umbral, limitado por el rango.
                    if (lv > params.thresholdDb) holdCounter = holdSamples;
                    else if (holdCounter > 0) --holdCounter;
                    target = holdCounter > 0 ? 0.0f : std::max (-params.rangeDb, lv - params.thresholdDb);
                }

                gainDb = target + (target > gainDb ? attackCoeff : releaseCoeff) * (gainDb - target);
                minGain = std::min (minGain, gainDb);

                const float g = dbToGain (gainDb);
                for (int ch = 0; ch < numChannels; ++ch)
                    data[ch][i] *= g;
            }
            lastGainDb.store (minGain, std::memory_order_relaxed);
        }

        float getLastGainDb() const noexcept { return lastGainDb.load (std::memory_order_relaxed); }

    private:
        void updateCoeffs (bool filters = true) noexcept
        {
            attackCoeff  = (float) std::exp (-1.0 / (0.001 * std::max (0.02f, params.attackMs)  * sampleRate));
            releaseCoeff = (float) std::exp (-1.0 / (0.001 * std::max (1.0f,  params.releaseMs) * sampleRate));
            holdSamples  = (int) (0.001 * params.holdMs * sampleRate);
            if (filters)
            {
                hpf.setCoeffs (BiquadCoeffs::make (FilterType::HighPass, sampleRate, params.scHpfHz, 0.7071, 0.0));
                lpf.setCoeffs (BiquadCoeffs::make (FilterType::LowPass,  sampleRate, params.scLpfHz, 0.7071, 0.0));
            }
        }

        double sampleRate = 44100.0;
        Params params;
        Biquad hpf, lpf;
        float env = 0.0f, gainDb = 0.0f, levelRelease = 0.0f, attackCoeff = 0.0f, releaseCoeff = 0.0f;
        bool open = false;
        int holdCounter = 0, holdSamples = 0;
        std::atomic<float> lastGainDb { 0.0f };
    };

    // ------------------------------------------------------------------------
    class TransientShaper
    {
    public:
        struct Params
        {
            float attack  = 0.0f;   // -1..+1  (−100 % .. +100 %)
            float sustain = 0.0f;   // -1..+1
        };

        void prepare (double sr) noexcept
        {
            auto c = [sr] (double ms) { return (float) std::exp (-1.0 / (0.001 * ms * sr)); };
            fastA = c (0.5);  fastR = c (60.0);
            slowA = c (25.0); slowR = c (60.0);
            susFastR = c (25.0); susSlowR = c (350.0);
            gainSmooth = c (1.0);
            reset();
        }

        void reset() noexcept { eFast = eSlow = eSusFast = eSusSlow = 0.0f; gDb = 0.0f; }
        void setParams (const Params& p) noexcept { params = p; }

        void process (float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);
            float maxAbs = 0.0f;

            for (int i = 0; i < numSamples; ++i)
            {
                float x = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch) x = std::max (x, std::abs (data[ch][i]));

                auto follow = [x] (float& e, float a, float r) { e = x + (x > e ? a : r) * (e - x); };
                follow (eFast, fastA, fastR);
                follow (eSlow, slowA, slowR);
                follow (eSusFast, fastA, susFastR);
                follow (eSusSlow, fastA, susSlowR);

                // Ataque: la envolvente rápida adelanta a la lenta en cada golpe.
                const float attackDiff  = std::clamp (gainToDb (eFast, -100.0f) - gainToDb (eSlow, -100.0f), 0.0f, 24.0f);
                // Cola: la envolvente de liberación lenta queda por encima de la rápida.
                const float sustainDiff = std::clamp (gainToDb (eSusSlow, -100.0f) - gainToDb (eSusFast, -100.0f), 0.0f, 24.0f);

                const float target = std::clamp (params.attack * attackDiff * 0.75f + params.sustain * sustainDiff * 0.6f, -18.0f, 18.0f);
                gDb = target + gainSmooth * (gDb - target);
                maxAbs = std::max (maxAbs, std::abs (gDb));

                const float g = dbToGain (gDb);
                for (int ch = 0; ch < numChannels; ++ch)
                    data[ch][i] *= g;
            }
            lastGainDb.store (maxAbs, std::memory_order_relaxed);
        }

        float getLastActivityDb() const noexcept { return lastGainDb.load (std::memory_order_relaxed); }

    private:
        Params params;
        float fastA = 0, fastR = 0, slowA = 0, slowR = 0, susFastR = 0, susSlowR = 0, gainSmooth = 0;
        float eFast = 0, eSlow = 0, eSusFast = 0, eSusSlow = 0, gDb = 0;
        std::atomic<float> lastGainDb { 0.0f };
    };
}

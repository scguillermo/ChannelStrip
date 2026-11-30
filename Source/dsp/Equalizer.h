// =============================================================================
//  Equalizer.h — EQ paramétrico de 4 bandas con dinámica por banda.
//     Banda 1: Low Shelf   Banda 2: Low-Mid   Banda 3: High-Mid   Banda 4: High Shelf
//
//  Modos de diseño:
//     0 Digital       — bilineal clásica (RBJ)
//     1 Analógico     — respuesta igualada a la analógica hasta Nyquist (matched)
//     2 Proporcional  — analógico + Q que se estrecha al aumentar la ganancia,
//                       como en las consolas clásicas
//
//  EQ dinámico: cada banda puede variar su ganancia según el nivel de la señal
//  en su propia zona de frecuencias (umbral + rango). Rango negativo = atenúa
//  cuando se supera el umbral (de-esser, control de resonancias); positivo =
//  realza cuando se supera.
// =============================================================================
#pragma once

#include "Biquad.h"
#include <array>
#include <atomic>

namespace cs
{
    class Equalizer
    {
    public:
        static constexpr int   kNumBands = 4;
        static constexpr float kShelfQ   = 0.70710678f;

        struct Band
        {
            float freq = 1000.0f, gainDb = 0.0f, q = 0.7f;
            bool  dynOn = false;
            float dynThresholdDb = -24.0f, dynRangeDb = -6.0f;
        };

        struct Params
        {
            std::array<Band, kNumBands> bands;
            int   mode = 0;
            float dynAttackMs = 5.0f, dynReleaseMs = 80.0f;
        };

        static FilterType typeForBand (int b) noexcept
        {
            return b == 0 ? FilterType::LowShelf
                 : b == kNumBands - 1 ? FilterType::HighShelf
                 : FilterType::Peak;
        }

        static BiquadCoeffs coeffsFor (int b, float freq, float gainDb, float q, double sampleRate, int mode)
        {
            const auto type = typeForBand (b);
            double qq = (type == FilterType::Peak) ? q : kShelfQ;
            if (mode == 2 && type == FilterType::Peak)
                qq *= 1.0 + std::abs (gainDb) / 9.0;     // Q proporcional a la ganancia
            return mode == 0 ? BiquadCoeffs::make (type, sampleRate, freq, qq, gainDb)
                             : BiquadCoeffs::makeMatched (type, sampleRate, freq, qq, gainDb);
        }

        static BiquadCoeffs coeffsForBand (int b, const Band& band, double sampleRate, int mode = 0)
        {
            return coeffsFor (b, band.freq, band.gainDb, band.q, sampleRate, mode);
        }

        // Magnitud total (dB) del EQ estático en una frecuencia — usada por la interfaz y las pruebas.
        static float responseDb (const Params& p, double freq, double sampleRate)
        {
            double mag = 1.0;
            for (int b = 0; b < kNumBands; ++b)
                mag *= coeffsForBand (b, p.bands[(size_t) b], sampleRate, p.mode).magnitudeAt (freq, sampleRate);
            return (float) (20.0 * std::log10 (std::max (mag, 1.0e-9)));
        }

        void prepare (double sr) noexcept
        {
            sampleRate = sr;
            for (int b = 0; b < kNumBands; ++b)
            {
                auto& s = smooth[(size_t) b];
                const auto& band = params.bands[(size_t) b];
                s.freq.prepare (sr, 40.0f);  s.freq.snapTo (band.freq);
                s.gain.prepare (sr, 40.0f);  s.gain.snapTo (band.gainDb);
                s.q.prepare (sr, 40.0f);     s.q.snapTo (band.q);
                dynGain[(size_t) b] = 0.0f;
                envDb[(size_t) b] = -120.0f;
                appliedGain[(size_t) b] = band.gainDb;
                updateBand (b);
                updateDetector (b);
            }
            updateDynTimes();
            reset();
        }

        void reset() noexcept
        {
            for (auto& f : filters) f.reset();
            for (auto& d : detectors) d.reset();
            for (int b = 0; b < kNumBands; ++b) { envDb[(size_t) b] = -120.0f; dynGain[(size_t) b] = 0.0f; }
        }

        void setParams (const Params& p) noexcept
        {
            const bool modeChanged = p.mode != params.mode;
            const bool timesChanged = std::abs (p.dynAttackMs - params.dynAttackMs) > 1.0e-3f
                                   || std::abs (p.dynReleaseMs - params.dynReleaseMs) > 1.0e-3f;
            params = p;
            for (int b = 0; b < kNumBands; ++b)
            {
                auto& s = smooth[(size_t) b];
                s.freq.setTarget (p.bands[(size_t) b].freq);
                s.gain.setTarget (p.bands[(size_t) b].gainDb);
                s.q.setTarget (p.bands[(size_t) b].q);
                if (modeChanged) updateBand (b);
            }
            if (timesChanged) updateDynTimes();
        }

        void process (float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);

            for (int start = 0; start < numSamples; start += kSubBlock)
            {
                const int n = std::min (kSubBlock, numSamples - start);

                std::array<bool, kNumBands> active {};
                for (int b = 0; b < kNumBands; ++b)
                {
                    auto& s = smooth[(size_t) b];
                    const auto& band = params.bands[(size_t) b];
                    bool dirty = false;

                    if (s.freq.isSmoothing() || s.gain.isSmoothing() || s.q.isSmoothing())
                    {
                        s.freq.skip (n); s.gain.skip (n); s.q.skip (n);
                        dirty = true;
                        updateDetector (b);
                    }

                    // Dinámica: el detector escucha la entrada del EQ en la zona de la banda.
                    float dyn = 0.0f;
                    if (band.dynOn && std::abs (band.dynRangeDb) > 0.01f)
                    {
                        auto& det = detectors[(size_t) b];
                        float env = envDb[(size_t) b];
                        for (int i = 0; i < n; ++i)
                        {
                            float x = 0.0f;
                            for (int ch = 0; ch < numChannels; ++ch) x += data[ch][start + i];
                            x = det.process (x / (float) numChannels, 0);
                            const float lv = gainToDb (std::abs (x), -120.0f);
                            env = lv > env ? lv + dynAttack * (env - lv) : lv + dynRelease * (env - lv);
                        }
                        envDb[(size_t) b] = env;
                        const float amount = std::clamp ((env - band.dynThresholdDb) / 12.0f, 0.0f, 1.0f);
                        dyn = band.dynRangeDb * amount;
                    }
                    dynGain[(size_t) b] = dyn;

                    const float total = s.gain.getCurrent() + dyn;
                    if (dirty || std::abs (total - appliedGain[(size_t) b]) > 0.02f)
                    {
                        appliedGain[(size_t) b] = total;
                        updateBand (b);
                    }

                    active[(size_t) b] = std::abs (total) > 0.01f;
                    if (active[(size_t) b] && ! wasActive[(size_t) b])
                        filters[(size_t) b].reset();   // reactivada: sin muestras viejas
                    wasActive[(size_t) b] = active[(size_t) b];
                }

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    float* x = data[ch] + start;
                    for (int b = 0; b < kNumBands; ++b)
                    {
                        if (! active[(size_t) b]) continue;
                        auto& f = filters[(size_t) b];
                        for (int i = 0; i < n; ++i)
                            x[i] = f.process (x[i], ch);
                    }
                }
            }

            for (int b = 0; b < kNumBands; ++b)
                dynGainOut[(size_t) b].store (dynGain[(size_t) b], std::memory_order_relaxed);
        }

        // Ganancia dinámica actual de cada banda (dB) — para dibujar la curva en vivo.
        float getDynamicGainDb (int band) const noexcept { return dynGainOut[(size_t) band].load (std::memory_order_relaxed); }

    private:
        static constexpr int kSubBlock = 16;
        struct BandSmoothers { OnePoleSmoother freq, gain, q; };

        void updateBand (int b) noexcept
        {
            auto& s = smooth[(size_t) b];
            filters[(size_t) b].setCoeffs (coeffsFor (b, s.freq.getCurrent(), appliedGain[(size_t) b], s.q.getCurrent(),
                                                      sampleRate, params.mode));
        }

        void updateDetector (int b) noexcept
        {
            auto& s = smooth[(size_t) b];
            const auto type = typeForBand (b);
            const auto detType = type == FilterType::LowShelf ? FilterType::LowPass
                               : type == FilterType::HighShelf ? FilterType::HighPass : FilterType::BandPass;
            const double q = type == FilterType::Peak ? std::max (0.5f, s.q.getCurrent()) : kShelfQ;
            detectors[(size_t) b].setCoeffs (BiquadCoeffs::make (detType, sampleRate, s.freq.getCurrent(), q, 0.0));
        }

        void updateDynTimes() noexcept
        {
            dynAttack  = (float) std::exp (-1.0 / (0.001 * std::max (0.1f, params.dynAttackMs)  * sampleRate));
            dynRelease = (float) std::exp (-1.0 / (0.001 * std::max (1.0f, params.dynReleaseMs) * sampleRate));
        }

        double sampleRate = 44100.0;
        Params params;
        std::array<BandSmoothers, kNumBands> smooth;
        std::array<Biquad, kNumBands> filters, detectors;
        std::array<bool, kNumBands> wasActive {};
        std::array<float, kNumBands> envDb {}, dynGain {}, appliedGain {};
        std::array<std::atomic<float>, kNumBands> dynGainOut {};
        float dynAttack = 0.0f, dynRelease = 0.0f;
    };
}

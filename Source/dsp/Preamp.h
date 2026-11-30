// =============================================================================
//  Preamp.h — etapa de entrada: ganancia, polaridad, filtro paso alto y
//  paso bajo (12 dB/oct, Butterworth).
//  Convención: HPF en su mínimo (20 Hz) = apagado; LPF en su máximo (20 kHz) = apagado.
// =============================================================================
#pragma once

#include "Biquad.h"

namespace cs
{
    class Preamp
    {
    public:
        static constexpr float kHpfOffHz = 20.0f;
        static constexpr float kLpfOffHz = 20000.0f;

        struct Params
        {
            float gainDb   = 0.0f;
            float hpfHz    = kHpfOffHz;
            float lpfHz    = kLpfOffHz;
            bool  invert   = false;
        };

        void prepare (double sr) noexcept
        {
            sampleRate = sr;
            gain.prepare (sr, 20.0f);
            hpfFreq.prepare (sr, 30.0f);
            lpfFreq.prepare (sr, 30.0f);
            gain.snapTo (signedGain (params));
            hpfFreq.snapTo (params.hpfHz);
            lpfFreq.snapTo (params.lpfHz);
            updateFilters();
            reset();
        }

        void reset() noexcept { hpf.reset(); lpf.reset(); }

        void setParams (const Params& p) noexcept
        {
            params = p;
            // Al invertir polaridad la ganancia pasa suavemente por cero: sin click.
            gain.setTarget (signedGain (p));
            hpfFreq.setTarget (p.hpfHz);
            lpfFreq.setTarget (p.lpfHz);
        }

        void process (float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);

            for (int start = 0; start < numSamples; start += kSubBlock)
            {
                const int n = std::min (kSubBlock, numSamples - start);

                if (hpfFreq.isSmoothing() || lpfFreq.isSmoothing() || needsUpdate)
                {
                    hpfFreq.skip (n);
                    lpfFreq.skip (n);
                    updateFilters();
                }

                const bool useHpf = hpfFreq.getCurrent() > kHpfOffHz + 0.5f;
                const bool useLpf = lpfFreq.getCurrent() < kLpfOffHz - 1.0f;

                for (int i = start; i < start + n; ++i)
                {
                    const float g = gain.next();
                    for (int ch = 0; ch < numChannels; ++ch)
                    {
                        float x = data[ch][i] * g;
                        if (useHpf) x = hpf.process (x, ch);
                        if (useLpf) x = lpf.process (x, ch);
                        data[ch][i] = x;
                    }
                }
            }
        }

    private:
        static constexpr int kSubBlock = 16;

        static float signedGain (const Params& p) noexcept
        {
            return dbToGain (p.gainDb) * (p.invert ? -1.0f : 1.0f);
        }

        void updateFilters() noexcept
        {
            constexpr double butterQ = 0.70710678118;
            hpf.setCoeffs (BiquadCoeffs::make (FilterType::HighPass, sampleRate, hpfFreq.getCurrent(), butterQ, 0.0));
            lpf.setCoeffs (BiquadCoeffs::make (FilterType::LowPass,  sampleRate, lpfFreq.getCurrent(), butterQ, 0.0));
            needsUpdate = false;
        }

        double sampleRate = 44100.0;
        Params params;
        OnePoleSmoother gain, hpfFreq, lpfFreq;
        Biquad hpf, lpf;
        bool needsUpdate = true;
    };
}

// =============================================================================
//  Loudness.h — medidor de sonoridad según ITU-R BS.1770-4 / EBU R128:
//    · Momentary (ventana 400 ms)
//    · Short-term (ventana 3 s)
//    · Integrated (con compuerta absoluta -70 LUFS y relativa -10 LU)
//  Toda la acumulación ocurre en el hilo de audio con memoria fija; los
//  resultados se publican con atómicos para la interfaz.
// =============================================================================
#pragma once

#include "DspCommon.h"
#include <array>
#include <atomic>

namespace cs
{
    class LoudnessMeter
    {
    public:
        static constexpr float kSilence = -100.0f;

        // Coeficientes del filtro K (pre-filtro shelving + RLB paso alto) para cualquier
        // frecuencia de muestreo (mismo método que libebur128).
        struct KCoeffs { double b[3], a[3]; };

        static void computeKWeighting (double sr, KCoeffs& shelf, KCoeffs& hp)
        {
            {
                const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                const double K  = std::tan (kPi * f0 / sr);
                const double Vh = std::pow (10.0, G / 20.0);
                const double Vb = std::pow (Vh, 0.4996667741545416);
                const double a0 = 1.0 + K / Q + K * K;
                shelf.b[0] = (Vh + Vb * K / Q + K * K) / a0;
                shelf.b[1] = 2.0 * (K * K - Vh) / a0;
                shelf.b[2] = (Vh - Vb * K / Q + K * K) / a0;
                shelf.a[0] = 1.0;
                shelf.a[1] = 2.0 * (K * K - 1.0) / a0;
                shelf.a[2] = (1.0 - K / Q + K * K) / a0;
            }
            {
                const double f0 = 38.13547087602444, Q = 0.5003270373238773;
                const double K  = std::tan (kPi * f0 / sr);
                const double d  = 1.0 + K / Q + K * K;
                hp.b[0] = 1.0; hp.b[1] = -2.0; hp.b[2] = 1.0;
                hp.a[0] = 1.0;
                hp.a[1] = 2.0 * (K * K - 1.0) / d;
                hp.a[2] = (1.0 - K / Q + K * K) / d;
            }
        }

        void prepare (double sr) noexcept
        {
            computeKWeighting (sr, shelf, hp);
            binLength = std::max (1, (int) std::lround (sr * 0.1));   // bloques de 100 ms
            reset();
        }

        void reset() noexcept
        {
            for (auto& s : state) s = {};
            binAccum = 0.0; binCount = 0;
            bins.fill (0.0); binsFilled = 0; binWrite = 0;
            resetIntegratedNow();
            momentary.store (kSilence); shortTerm.store (kSilence);
        }

        // Puede llamarse desde la interfaz: el reinicio se hace en el hilo de audio.
        void requestIntegratedReset() noexcept { resetRequested.store (true); }

        void process (const float* const* data, int numChannels, int numSamples) noexcept
        {
            if (resetRequested.exchange (false))
                resetIntegratedNow();

            numChannels = std::min (numChannels, kMaxChannels);
            for (int i = 0; i < numSamples; ++i)
            {
                double sum = 0.0;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const double y = filter (data[ch][i], ch);
                    sum += y * y;          // pesos G = 1.0 para L y R
                }
                binAccum += sum;
                if (++binCount >= binLength)
                    completeBin();
            }
        }

        float getMomentary()  const noexcept { return momentary.load(); }
        float getShortTerm()  const noexcept { return shortTerm.load(); }
        float getIntegrated() const noexcept { return integrated.load(); }

        static float energyToLufs (double z) noexcept
        {
            return z > 1.0e-15 ? (float) (-0.691 + 10.0 * std::log10 (z)) : kSilence;
        }

    private:
        static constexpr int kBinsShort = 30;              // 3 s
        static constexpr int kBinsMomentary = 4;           // 400 ms
        static constexpr float kHistMin = -70.0f;          // compuerta absoluta
        static constexpr int kHistBins = 900;              // -70 .. +20 LUFS en pasos de 0,1 LU

        struct ChState { double s1a = 0, s2a = 0, s1b = 0, s2b = 0; };

        double filter (float xIn, int ch) noexcept
        {
            auto& s = state[(size_t) ch];
            const double x = xIn;
            const double y1 = shelf.b[0] * x + s.s1a;
            s.s1a = shelf.b[1] * x - shelf.a[1] * y1 + s.s2a;
            s.s2a = shelf.b[2] * x - shelf.a[2] * y1;
            const double y2 = hp.b[0] * y1 + s.s1b;
            s.s1b = hp.b[1] * y1 - hp.a[1] * y2 + s.s2b;
            s.s2b = hp.b[2] * y1 - hp.a[2] * y2;
            return y2;
        }

        double meanOfLastBins (int count) const noexcept
        {
            const int n = std::min (count, binsFilled);
            if (n == 0) return 0.0;
            double sum = 0.0;
            for (int k = 1; k <= n; ++k)
                sum += bins[(size_t) ((binWrite - k + kBinsShort) % kBinsShort)];
            return sum / n;
        }

        void completeBin() noexcept
        {
            bins[(size_t) binWrite] = binAccum / binCount;
            binWrite = (binWrite + 1) % kBinsShort;
            binsFilled = std::min (binsFilled + 1, kBinsShort);
            binAccum = 0.0; binCount = 0;

            const double zM = meanOfLastBins (kBinsMomentary);
            momentary.store (binsFilled >= kBinsMomentary ? energyToLufs (zM) : kSilence);
            shortTerm.store (energyToLufs (meanOfLastBins (kBinsShort)));

            // Bloques de compuerta: 400 ms con solapamiento del 75 % (uno cada 100 ms).
            if (binsFilled >= kBinsMomentary)
            {
                const float l = energyToLufs (zM);
                if (l > kHistMin)
                {
                    const int idx = std::clamp ((int) ((l - kHistMin) * 10.0f), 0, kHistBins - 1);
                    histEnergy[(size_t) idx] += zM;
                    histCount[(size_t) idx]  += 1;
                    absEnergy += zM; absCount += 1;
                    updateIntegrated();
                }
            }
        }

        void updateIntegrated() noexcept
        {
            if (absCount == 0) { integrated.store (kSilence); return; }
            const float relGate = energyToLufs (absEnergy / (double) absCount) - 10.0f;
            const int start = std::clamp ((int) std::ceil ((relGate - kHistMin) * 10.0f), 0, kHistBins);
            double e = 0.0; double c = 0.0;
            for (int i = start; i < kHistBins; ++i) { e += histEnergy[(size_t) i]; c += histCount[(size_t) i]; }
            integrated.store (c > 0 ? energyToLufs (e / c) : kSilence);
        }

        void resetIntegratedNow() noexcept
        {
            histEnergy.fill (0.0); histCount.fill (0.0);
            absEnergy = 0.0; absCount = 0;
            integrated.store (kSilence);
        }

        KCoeffs shelf {}, hp {};
        std::array<ChState, kMaxChannels> state {};
        int binLength = 4800, binCount = 0;
        double binAccum = 0.0;
        std::array<double, kBinsShort> bins {};
        int binsFilled = 0, binWrite = 0;

        std::array<double, kHistBins> histEnergy {}, histCount {};
        double absEnergy = 0.0; long long absCount = 0;

        std::atomic<float> momentary { kSilence }, shortTerm { kSilence }, integrated { kSilence };
        std::atomic<bool> resetRequested { false };
    };
}

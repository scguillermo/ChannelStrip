// =============================================================================
//  Limiter.h — limitador final "brickwall" con anticipación (lookahead) y
//  detección de picos verdaderos (True Peak, interpolación 4x).
//
//  Algoritmo:
//    1. Ganancia requerida por muestra:  min(1, techo / pico)
//    2. Mínimo deslizante en una ventana de L muestras (lo que viene)
//    3. Liberación exponencial hacia arriba
//    4. Promedio móvil de L muestras -> la ganancia baja suavemente y llega
//       a tiempo antes de cada pico (sin distorsión de ataque)
//    5. El audio se retrasa L-1 muestras para alinearse con la ganancia
//    6. Recorte final de seguridad exactamente en el techo
//  Latencia constante: L - 1 + 4 muestras (4 por el interpolador True Peak).
// =============================================================================
#pragma once

#include "DspCommon.h"
#include <array>
#include <atomic>
#include <vector>

namespace cs
{
    class Limiter
    {
    public:
        struct Params
        {
            float inputDb   = 0.0f;
            float ceilingDb = -1.0f;
            float releaseMs = 60.0f;
            bool  truePeak  = true;
        };

        static constexpr int kTpDelay = 4;

        void prepare (double sr)
        {
            sampleRate = sr;
            L = std::max (2, (int) std::lround (0.0015 * sr));     // 1,5 ms de anticipación
            const int cap = L + kTpDelay + 8;
            for (auto& d : delay) d.assign ((size_t) cap, 0.0f);
            delayMask = cap;  // tamaño (no potencia de 2: índice con módulo)
            minVals.assign ((size_t) L + 1, 1.0f);
            minIdx.assign ((size_t) L + 1, 0);
            box.assign ((size_t) L, 1.0f);
            inputGain.prepare (sr, 20.0f);
            inputGain.snapTo (dbToGain (params.inputDb));
            buildTpFilter();
            setParams (params);
            reset();
        }

        void reset() noexcept
        {
            for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
            for (auto& h : tpHist) h.fill (0.0f);
            writePos = 0; t = 0;
            qHead = qTail = 0;
            std::fill (box.begin(), box.end(), 1.0f);
            boxSum = (double) L; boxPos = 0;
            gEnv = 1.0f;
        }

        int getLatencySamples() const noexcept { return L - 1 + kTpDelay; }

        void setParams (const Params& p) noexcept
        {
            params = p;
            ceiling = dbToGain (p.ceilingDb);
            inputGain.setTarget (dbToGain (p.inputDb));
            releaseCoeff = (float) std::exp (-1.0 / (0.001 * std::max (1.0f, p.releaseMs) * sampleRate));
        }

        void process (float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);
            const int cap = delayMask;
            float minGain = 1.0f;

            for (int i = 0; i < numSamples; ++i)
            {
                const float ig = inputGain.next();

                // Entrada al retardo + historial del interpolador.
                float peak = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float x = data[ch][i] * ig;
                    delay[(size_t) ch][(size_t) writePos] = x;
                    auto& h = tpHist[(size_t) ch];
                    for (int k = 0; k < 7; ++k) h[(size_t) k] = h[(size_t) k + 1];
                    h[7] = x;

                    // Pico de la muestra alineada con el interpolador (retrasada kTpDelay).
                    peak = std::max (peak, std::abs (h[(size_t) (7 - kTpDelay)]));
                    if (params.truePeak)
                        for (int ph = 0; ph < 3; ++ph)
                        {
                            float acc = 0.0f;
                            for (int k = 0; k < 8; ++k) acc += tp[(size_t) ph][(size_t) k] * h[(size_t) k];
                            peak = std::max (peak, std::abs (acc));
                        }
                }

                const float req = peak > ceiling ? ceiling / peak : 1.0f;

                // Mínimo deslizante (cola monótona).
                while (qTail != qHead && minVals[(size_t) ((qTail - 1 + L + 1) % (L + 1))] >= req)
                    qTail = (qTail - 1 + L + 1) % (L + 1);
                minVals[(size_t) qTail] = req; minIdx[(size_t) qTail] = t;
                qTail = (qTail + 1) % (L + 1);
                while (minIdx[(size_t) qHead] <= t - L) qHead = (qHead + 1) % (L + 1);
                const float gMin = minVals[(size_t) qHead];

                gEnv = gMin < gEnv ? gMin : gMin + releaseCoeff * (gEnv - gMin);

                // Promedio móvil de L muestras.
                boxSum += (double) gEnv - (double) box[(size_t) boxPos];
                box[(size_t) boxPos] = gEnv;
                boxPos = (boxPos + 1) % L;
                const float g = (float) (boxSum / (double) L);
                minGain = std::min (minGain, g);

                // Salida: muestra retrasada L-1 (+ kTpDelay) alineada con g.
                const int rp = (writePos - (L - 1 + kTpDelay) + cap * 2) % cap;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float y = delay[(size_t) ch][(size_t) rp] * g;
                    data[ch][i] = std::clamp (y, -ceiling, ceiling);
                }

                writePos = (writePos + 1) % cap;
                ++t;
            }
            lastGrDb.store (gainToDb (minGain, -60.0f), std::memory_order_relaxed);
        }

        float getLastGainReductionDb() const noexcept { return lastGrDb.load (std::memory_order_relaxed); }

    private:
        void buildTpFilter()
        {
            // Interpolación 4x: fases 1/4, 2/4, 3/4 entre las muestras 3 y 4 del historial
            // (sinc enventanado de 8 coeficientes, normalizado a ganancia unidad).
            for (int ph = 0; ph < 3; ++ph)
            {
                const double frac = (ph + 1) / 4.0;
                double sum = 0.0;
                for (int k = 0; k < 8; ++k)
                {
                    const double x = (3.0 + frac) - k;    // distancia a la muestra k
                    const double s = std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * x) / (kPi * x);
                    const double w = 0.5 * (1.0 + std::cos (kPi * x / 4.5));   // ventana de Hann
                    tp[(size_t) ph][(size_t) k] = (float) (s * w);
                    sum += s * w;
                }
                for (int k = 0; k < 8; ++k) tp[(size_t) ph][(size_t) k] = (float) (tp[(size_t) ph][(size_t) k] / sum);
            }
        }

        double sampleRate = 44100.0;
        Params params;
        float ceiling = 0.891f, releaseCoeff = 0.0f, gEnv = 1.0f;
        int L = 64;
        std::array<std::vector<float>, kMaxChannels> delay;
        int delayMask = 0, writePos = 0;
        long long t = 0;
        std::vector<float> minVals; std::vector<long long> minIdx;
        int qHead = 0, qTail = 0;
        std::vector<float> box; double boxSum = 0.0; int boxPos = 0;
        std::array<std::array<float, 8>, kMaxChannels> tpHist {};
        std::array<std::array<float, 8>, 3> tp {};
        OnePoleSmoother inputGain;
        std::atomic<float> lastGrDb { 0.0f };
    };
}

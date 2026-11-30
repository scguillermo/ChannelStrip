// =============================================================================
//  MatchEq.h — "EQ por referencia": compara el espectro promedio de una pista
//  con el de una referencia y ajusta las 4 bandas del EQ para acercarlos.
//
//  1. Ambos espectros se expresan en dB sobre una rejilla de 1/6 de octava.
//  2. Objetivo = referencia − pista, sin el nivel medio (no se iguala volumen),
//     suavizado a 1/3 de octava y limitado a ±12 dB.
//  3. Ajuste por coordenadas: cada banda busca la frecuencia, Q y ganancia que
//     mejor explican lo que falta (resto de bandas fijas), varias pasadas.
// =============================================================================
#pragma once

#include "Equalizer.h"
#include <vector>

namespace cs
{
    struct MatchEq
    {
        static constexpr double kMinF = 25.0, kMaxF = 16000.0;

        static std::vector<double> grid()
        {
            std::vector<double> g;
            for (double f = kMinF; f <= kMaxF; f *= std::pow (2.0, 1.0 / 6.0)) g.push_back (f);
            return g;
        }

        // Rango de cada banda (igual que los parámetros del plugin).
        struct Range { double fMin, fMax; bool hasQ; };
        static Range bandRange (int b)
        {
            static const Range r[4] = { { 20, 500, false }, { 80, 2000, true }, { 500, 10000, true }, { 2000, 20000, false } };
            return r[b];
        }

        static std::vector<float> computeTarget (const std::vector<float>& refDb, const std::vector<float>& trackDb, float amount)
        {
            const auto g = grid();
            const size_t n = std::min ({ g.size(), refDb.size(), trackDb.size() });
            std::vector<float> diff (n, 0.0f), out (n, 0.0f);

            double mean = 0.0; int cnt = 0;
            for (size_t i = 0; i < n; ++i)
            {
                diff[i] = refDb[i] - trackDb[i];
                if (g[i] >= 100.0 && g[i] <= 8000.0) { mean += diff[i]; ++cnt; }
            }
            mean = cnt > 0 ? mean / cnt : 0.0;

            for (size_t i = 0; i < n; ++i)
            {
                double s = 0.0; int c = 0;
                for (long j = (long) i - 1; j <= (long) i + 1; ++j)
                    if (j >= 0 && j < (long) n) { s += diff[(size_t) j] - mean; ++c; }
                out[i] = (float) std::clamp (s / std::max (1, c) * amount, -12.0, 12.0);
            }
            return out;
        }

        static Equalizer::Params fit (const std::vector<float>& target, double sampleRate, int mode, float maxGain = 12.0f)
        {
            const auto g = grid();
            const size_t n = std::min (g.size(), target.size());

            std::vector<double> w (n);
            for (size_t i = 0; i < n; ++i) w[i] = (g[i] >= 40.0 && g[i] <= 12000.0) ? 1.0 : 0.3;

            Equalizer::Params p;
            p.mode = mode;
            const float defaults[4] = { 100.0f, 400.0f, 2500.0f, 10000.0f };
            for (int b = 0; b < 4; ++b) p.bands[(size_t) b] = { defaults[b], 0.0f, 1.0f };

            std::array<std::vector<double>, 4> resp;
            for (auto& r : resp) r.assign (n, 0.0);

            auto bandResponse = [&] (int b, double f, double gain, double q, std::vector<double>& out)
            {
                const auto c = Equalizer::coeffsFor (b, (float) f, (float) gain, (float) q, sampleRate, mode);
                for (size_t i = 0; i < n; ++i)
                    out[i] = 20.0 * std::log10 (std::max (1.0e-9, c.magnitudeAt (g[i], sampleRate)));
            };

            std::vector<double> desired (n), candidate (n);
            const double qs[] = { 0.5, 0.7, 1.0, 1.4, 2.0, 3.0, 4.5 };

            // Primera pasada: shelves (tendencias anchas); después, todas las bandas.
            const int order0[4] = { 0, 3, 1, 2 };
            for (int pass = 0; pass < 6; ++pass)
            {
                for (int bi = 0; bi < 4; ++bi)
                {
                    const int b = order0[bi];
                    for (size_t i = 0; i < n; ++i)
                    {
                        double others = 0.0;
                        for (int o = 0; o < 4; ++o) if (o != b) others += resp[(size_t) o][i];
                        desired[i] = target[i] - others;
                    }

                    const auto range = bandRange (b);
                    double bestErr = 1e300, bestF = p.bands[(size_t) b].freq, bestG = 0.0, bestQ = p.bands[(size_t) b].q;

                    auto evaluate = [&] (double f, double gain, double q)
                    {
                        bandResponse (b, f, gain, q, candidate);
                        double e = 0.02 * gain * gain * (double) n / 10.0;   // preferir ganancias moderadas
                        for (size_t i = 0; i < n; ++i) { const double d = candidate[i] - desired[i]; e += w[i] * d * d; }
                        if (e < bestErr) { bestErr = e; bestF = f; bestG = gain; bestQ = q; }
                    };

                    const int numF = 20;
                    for (int fi = 0; fi < numF; ++fi)
                    {
                        const double f = range.fMin * std::pow (range.fMax / range.fMin, (double) fi / (numF - 1));
                        const int numQ = range.hasQ ? 7 : 1;
                        for (int qi = 0; qi < numQ; ++qi)
                            for (double gain = -maxGain; gain <= maxGain + 1e-9; gain += 2.0)
                                evaluate (f, gain, range.hasQ ? qs[qi] : Equalizer::kShelfQ);
                    }
                    // Refinado fino alrededor del mejor resultado
                    const double f0 = bestF, g0 = bestG, q0 = bestQ;
                    for (double fm : { 0.84, 0.92, 1.0, 1.09, 1.19 })
                        for (double gd = -1.5; gd <= 1.5 + 1e-9; gd += 0.25)
                            for (double qm : { 0.8, 1.0, 1.25 })
                            {
                                const double f = std::clamp (f0 * fm, range.fMin, range.fMax);
                                const double gn = std::clamp (g0 + gd, (double) -maxGain, (double) maxGain);
                                evaluate (f, gn, range.hasQ ? std::clamp (q0 * qm, 0.3, 8.0) : Equalizer::kShelfQ);
                            }

                    p.bands[(size_t) b].freq = (float) bestF;
                    p.bands[(size_t) b].gainDb = (float) bestG;
                    p.bands[(size_t) b].q = (float) bestQ;
                    bandResponse (b, bestF, bestG, bestQ, resp[(size_t) b]);
                }
            }
            return p;
        }
    };
}

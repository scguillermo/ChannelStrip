// =============================================================================
//  Compressor.h — compresor feed-forward con:
//    · Threshold, Ratio, Knee (rodilla suave), Attack, Release, Makeup
//    · Detección Peak o RMS
//    · Mezcla en paralelo (Mix, estilo "New York compression")
//    · Filtro paso alto en la cadena de detección (SC HPF)
//    · Sidechain externo opcional (key) y modo "SC Listen" para escuchar
//      exactamente lo que oye el detector
//    · Detección estéreo enlazada (el mismo GR en ambos canales)
//  Computador de ganancia en dB con rodilla suave y balística "smooth branching"
//  (Giannoulis, Massberg & Reiss, JAES 2012).
// =============================================================================
#pragma once

#include "Biquad.h"

namespace cs
{
    class Compressor
    {
    public:
        static constexpr float kScHpfOffHz = 20.0f;

        struct Params
        {
            float thresholdDb = -18.0f;
            float ratio       = 4.0f;
            float kneeDb      = 6.0f;
            float attackMs    = 10.0f;
            float releaseMs   = 120.0f;
            float makeupDb    = 0.0f;
            float mix         = 1.0f;   // 0..1
            float scHpfHz     = kScHpfOffHz;
            bool  rms         = false;  // false = Peak
            bool  listen      = false;  // escuchar la señal del detector
            int   model       = 0;      // 0 Limpio (VCA), 1 FET, 2 Opto
            bool  autoRelease = false;  // liberación dependiente del programa (Limpio/FET)
        };

        // Curva estática: nivel de entrada (dB) -> nivel de salida (dB).
        static float staticCurve (float xDb, float threshold, float ratio, float knee) noexcept
        {
            const float over = xDb - threshold;
            if (knee > 0.0f && 2.0f * std::abs (over) <= knee)
            {
                const float t = over + knee * 0.5f;
                return xDb + (1.0f / ratio - 1.0f) * t * t / (2.0f * knee);
            }
            if (over > 0.0f)
                return threshold + over / ratio;
            return xDb;
        }

        void prepare (double sr) noexcept
        {
            sampleRate = sr;
            makeup.prepare (sr, 20.0f);  makeup.snapTo (dbToGain (params.makeupDb));
            mix.prepare (sr, 20.0f);     mix.snapTo (params.mix);
            rmsCoeff = (float) std::exp (-1.0 / (0.015 * sr));   // ventana RMS ~15 ms
            crestPeakCoeff = (float) std::exp (-1.0 / (0.05 * sr));
            crestRmsCoeff  = (float) std::exp (-1.0 / (0.4 * sr));
            optoUpCoeff    = (float) std::exp (-1.0 / (1.5 * sr));
            optoDownCoeff  = (float) std::exp (-1.0 / (6.0 * sr));
            updateTimes();
            updateScFilter();
            reset();
        }

        void reset() noexcept
        {
            scHpf.reset();
            grState = 0.0f;
            msState = 0.0f;
            crestPeak = crestMs = 0.0f;
            optoMemory = 0.0f;
            lastBlockGrDb = 0.0f;
            lastBlockLevelDb = -120.0f;
        }

        void setParams (const Params& p) noexcept
        {
            const bool scChanged = std::abs (p.scHpfHz - params.scHpfHz) > 1.0e-3f;
            params = p;
            makeup.setTarget (dbToGain (p.makeupDb));
            mix.setTarget (p.mix);
            updateTimes();                 // barato (2 exp por bloque)
            if (scChanged) updateScFilter();
        }

        // data: audio a comprimir (in-place).  key: señal de sidechain externa (opcional).
        void process (float* const* data, int numChannels, int numSamples,
                      const float* const* key = nullptr, int keyChannels = 0) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);
            const bool external = key != nullptr && keyChannels > 0;
            const float* const* det = external ? key : data;
            const int detCh = external ? std::min (keyChannels, kMaxChannels) : numChannels;
            const bool useScHpf = params.scHpfHz > kScHpfOffHz + 0.5f;

            const int model = params.model;
            const bool useRms = params.rms || model == 2;                   // el opto siempre "promedia"
            const float knee  = model == 2 ? std::max (params.kneeDb, 6.0f) : params.kneeDb;
            const float attackC = model == 1 ? fetAttackCoeff : attackCoeff;

            float maxGr = 0.0f, maxLevel = -120.0f;
            float filt[kMaxChannels] {};
            float releaseC = releaseCoeff;

            for (int i = 0; i < numSamples; ++i)
            {
                // 1) Detección (enlace estéreo: pico máximo o potencia media entre canales).
                float peak = 0.0f, sumSq = 0.0f;
                for (int ch = 0; ch < detCh; ++ch)
                {
                    float s = det[ch][i];
                    if (useScHpf) s = scHpf.process (s, ch);
                    filt[ch] = s;
                    peak = std::max (peak, std::abs (s));
                    sumSq += s * s;
                }

                float xDb;
                const float ms = sumSq / (float) std::max (1, detCh);
                if (useRms)
                {
                    msState = ms + rmsCoeff * (msState - ms);
                    xDb = msState > 1.0e-12f ? 10.0f * std::log10 (msState) : -120.0f;
                }
                else
                {
                    xDb = gainToDb (peak, -120.0f);
                }
                maxLevel = std::max (maxLevel, xDb);

                // Liberación adaptativa (se recalcula cada 32 muestras: exp() es caro)
                if ((i & 31) == 0)
                    releaseC = adaptiveReleaseCoeff (model);

                if (params.autoRelease || model == 2)
                {
                    crestPeak = std::max (peak, crestPeak * crestPeakCoeff);
                    crestMs   = ms + crestRmsCoeff * (crestMs - ms);
                }

                // 2) Computador de ganancia (dominio logarítmico).
                const float target = staticCurve (xDb, params.thresholdDb, params.ratio, knee) - xDb; // <= 0

                // 3) Balística: ataque cuando la reducción aumenta, liberación cuando disminuye.
                const float coeff = (target < grState) ? attackC : releaseC;
                grState = target + coeff * (grState - target);
                maxGr = std::min (maxGr, grState);

                if (model == 2)   // memoria del elemento óptico: se "carga" al comprimir
                {
                    const float load = std::clamp (-grState / 12.0f, 0.0f, 1.0f);
                    optoMemory = load + (load > optoMemory ? optoUpCoeff : optoDownCoeff) * (optoMemory - load);
                }

                // 4a) SC Listen: se escucha la señal del detector (ya filtrada).
                if (params.listen)
                {
                    for (int ch = 0; ch < numChannels; ++ch)
                        data[ch][i] = filt[std::min (ch, detCh - 1)];
                    makeup.next(); mix.next();
                    continue;
                }

                // 4b) Ganancia + makeup y mezcla paralela.
                const float wetGain = dbToGain (grState) * makeup.next();
                const float m       = mix.next();

                if (model == 1)
                {
                    // FET: la etapa de ganancia añade armónicos en proporción a la compresión.
                    const float color = std::min (1.0f, -grState / 15.0f) * 0.55f;
                    for (int ch = 0; ch < numChannels; ++ch)
                    {
                        // El elemento de ganancia "ve" la señal de entrada: satura antes de reducir.
                        const float dry = data[ch][i];
                        const float shaped = color > 0.001f ? (1.0f - color) * dry + color * std::tanh (dry * 1.5f) / 1.5f : dry;
                        data[ch][i] = dry + m * (shaped * wetGain - dry);
                    }
                }
                else
                {
                    const float g = (1.0f - m) + m * wetGain;
                    for (int ch = 0; ch < numChannels; ++ch)
                        data[ch][i] *= g;
                }
            }

            lastBlockGrDb    = maxGr;
            lastBlockLevelDb = maxLevel;
        }

        // Reducción de ganancia máxima del último bloque (dB, <= 0) — para el medidor.
        float getLastGainReductionDb() const noexcept { return lastBlockGrDb; }
        // Nivel máximo visto por el detector en el último bloque (dB) — para la curva de transferencia.
        float getLastDetectorLevelDb() const noexcept { return lastBlockLevelDb; }

    private:
        float timeToCoeff (float ms) const noexcept
        {
            return (float) std::exp (-1.0 / (0.001 * std::max (0.05f, ms) * sampleRate));
        }

        float adaptiveReleaseCoeff (int model) const noexcept
        {
            float rel = params.releaseMs;
            if (model == 2)
            {
                // Opto: recupera rápido el primer tramo y luego lento, más cuanto más tiempo comprimió.
                rel = grState < -3.0f ? rel : rel * (2.0f + 6.0f * optoMemory);
            }
            else if (params.autoRelease)
            {
                // Factor de cresta alto (transitorios) -> liberación rápida; material sostenido -> lenta.
                const float crestDb = gainToDb (crestPeak, -120.0f) - 10.0f * std::log10 (crestMs + 1.0e-12f);
                rel *= 2.0f - 1.7f * std::clamp (crestDb / 18.0f, 0.0f, 1.0f);
            }
            else
            {
                return releaseCoeff;
            }
            return timeToCoeff (rel);
        }

        void updateTimes() noexcept
        {
            fetAttackCoeff = timeToCoeff (std::max (0.02f, params.attackMs * 0.25f));
            attackCoeff  = (float) std::exp (-1.0 / (0.001 * std::max (0.05f, params.attackMs)  * sampleRate));
            releaseCoeff = (float) std::exp (-1.0 / (0.001 * std::max (1.0f,  params.releaseMs) * sampleRate));
        }

        void updateScFilter() noexcept
        {
            scHpf.setCoeffs (BiquadCoeffs::make (FilterType::HighPass, sampleRate, params.scHpfHz, 0.70710678, 0.0));
        }

        double sampleRate = 44100.0;
        Params params;
        OnePoleSmoother makeup, mix;
        Biquad scHpf;
        float attackCoeff = 0.0f, releaseCoeff = 0.0f, rmsCoeff = 0.0f, fetAttackCoeff = 0.0f;
        float crestPeakCoeff = 0.0f, crestRmsCoeff = 0.0f, crestPeak = 0.0f, crestMs = 0.0f;
        float optoUpCoeff = 0.0f, optoDownCoeff = 0.0f, optoMemory = 0.0f;
        float grState = 0.0f, msState = 0.0f;
        float lastBlockGrDb = 0.0f, lastBlockLevelDb = -120.0f;
    };
}

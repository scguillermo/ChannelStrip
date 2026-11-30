// =============================================================================
//  DspCommon.h — utilidades compartidas por todo el núcleo DSP.
//  C++ puro (sin JUCE) para poder probar el procesamiento de forma aislada.
// =============================================================================
#pragma once

#include <algorithm>
#include <cmath>

namespace cs
{
    constexpr int    kMaxChannels = 2;
    constexpr double kPi          = 3.14159265358979323846;

    inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

    inline float gainToDb (float g, float floorDb = -120.0f) noexcept
    {
        return g > 0.0f ? std::max (floorDb, 20.0f * std::log10 (g)) : floorDb;
    }

    // Suavizador de un polo: evita "clicks" (zipper noise) al mover parámetros.
    class OnePoleSmoother
    {
    public:
        void prepare (double sampleRate, float timeMs = 20.0f) noexcept
        {
            coeff = (float) std::exp (-1.0 / (0.001 * timeMs * sampleRate));
        }

        void  setTarget (float t) noexcept      { target = t; }
        void  snapTo (float v) noexcept         { target = current = v; }
        float getTarget() const noexcept        { return target; }
        float getCurrent() const noexcept       { return current; }
        bool  isSmoothing() const noexcept      { return std::abs (target - current) > 1.0e-5f * (1.0f + std::abs (target)); }

        float next() noexcept
        {
            current = target + coeff * (current - target);
            return current;
        }

        // Avanza n muestras de golpe (para parámetros que se actualizan por sub-bloques).
        float skip (int n) noexcept
        {
            current = target + std::pow (coeff, (float) n) * (current - target);
            if (! isSmoothing()) current = target;
            return current;
        }

    private:
        float coeff = 0.0f, target = 0.0f, current = 0.0f;
    };

    // Bloqueador de DC (paso alto de 1er orden ~10 Hz).
    class DcBlocker
    {
    public:
        void prepare (double sampleRate) noexcept
        {
            r = (float) std::exp (-2.0 * kPi * 10.0 / sampleRate);
            reset();
        }
        void reset() noexcept { for (int c = 0; c < kMaxChannels; ++c) x1[c] = y1[c] = 0.0f; }

        float process (float x, int ch) noexcept
        {
            const float y = x - x1[ch] + r * y1[ch];
            x1[ch] = x; y1[ch] = y;
            return y;
        }

    private:
        float r = 0.999f;
        float x1[kMaxChannels] {}, y1[kMaxChannels] {};
    };
}

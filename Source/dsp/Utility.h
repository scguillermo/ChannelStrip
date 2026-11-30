// =============================================================================
//  Utility.h — piezas auxiliares del procesado:
//    · MidSide:        codificación/decodificación L/R <-> M/S
//    · DelayLine:      retardo entero multicanal (compensación de latencia)
//    · StereoWidth:    control de anchura estéreo (0–200 %)
//    · SpscRing:       cola sin bloqueos audio -> interfaz (analizador)
//    · LevelFollower:  pico + RMS por canal para los medidores
// =============================================================================
#pragma once

#include "DspCommon.h"
#include "Biquad.h"
#include <array>
#include <atomic>
#include <vector>

namespace cs
{
    // ------------------------------------------------------------------------
    struct MidSide
    {
        // L/R -> M/S in-place.  M = (L+R)/2, S = (L-R)/2  (decodificación sin pérdida)
        static void encode (float* l, float* r, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                const float s = 0.5f * (l[i] - r[i]);
                l[i] = m; r[i] = s;
            }
        }

        // M/S -> L/R in-place.
        static void decode (float* m, float* s, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                const float l = m[i] + s[i];
                const float r = m[i] - s[i];
                m[i] = l; s[i] = r;
            }
        }
    };

    // ------------------------------------------------------------------------
    class DelayLine
    {
    public:
        // Reserva memoria (llamar fuera del hilo de audio).
        void prepare (int maxDelaySamples, int numChannels)
        {
            int size = 1;
            while (size < maxDelaySamples + 1) size <<= 1;
            mask = size - 1;
            channels = std::min (numChannels, kMaxChannels);
            for (auto& b : buffers) b.assign ((size_t) size, 0.0f);
            writePos = 0;
        }

        void reset() noexcept
        {
            for (auto& b : buffers) std::fill (b.begin(), b.end(), 0.0f);
        }

        int getMaxDelay() const noexcept { return mask; }

        // Retarda 'data' in-place 'delay' muestras.
        void process (float* const* data, int numChannels, int numSamples, int delay) noexcept
        {
            if (mask == 0) return;
            delay = std::clamp (delay, 0, mask);
            numChannels = std::min (numChannels, channels);
            int wp = writePos;
            for (int i = 0; i < numSamples; ++i)
            {
                const int rp = (wp - delay) & mask;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    auto& b = buffers[(size_t) ch];
                    b[(size_t) wp] = data[ch][i];
                    data[ch][i] = b[(size_t) rp];
                }
                wp = (wp + 1) & mask;
            }
            writePos = wp;
        }

    private:
        std::array<std::vector<float>, kMaxChannels> buffers;
        int mask = 0, writePos = 0, channels = 0;
    };

    // ------------------------------------------------------------------------
    class StereoWidth
    {
    public:
        void prepare (double sr) { width.prepare (sr, 30.0f); width.snapTo (target); }
        void setWidth (float w01) noexcept { target = w01; width.setTarget (w01); }   // 1.0 = 100 %

        void process (float* l, float* r, int n) noexcept
        {
            if (! width.isSmoothing() && std::abs (width.getCurrent() - 1.0f) < 1.0e-4f)
                return;   // 100 %: transparente

            for (int i = 0; i < n; ++i)
            {
                const float w = width.next();
                const float m = 0.5f * (l[i] + r[i]);
                const float s = 0.5f * (l[i] - r[i]) * w;
                l[i] = m + s; r[i] = m - s;
            }
        }

    private:
        OnePoleSmoother width;
        float target = 1.0f;
    };

    // ------------------------------------------------------------------------
    // Cola de un productor / un consumidor sin bloqueos. Si se llena, descarta.
    template <size_t Capacity>
    class SpscRing
    {
        static_assert ((Capacity & (Capacity - 1)) == 0, "Capacity debe ser potencia de 2");
    public:
        void push (const float* src, int n) noexcept
        {
            const size_t w = write.load (std::memory_order_relaxed);
            const size_t r = read.load (std::memory_order_acquire);
            const size_t free = Capacity - (w - r);
            const size_t count = std::min ((size_t) std::max (0, n), free);
            for (size_t i = 0; i < count; ++i)
                buf[(w + i) & (Capacity - 1)] = src[i];
            write.store (w + count, std::memory_order_release);
        }

        int pop (float* dst, int maxCount) noexcept
        {
            const size_t r = read.load (std::memory_order_relaxed);
            const size_t w = write.load (std::memory_order_acquire);
            const size_t count = std::min ((size_t) std::max (0, maxCount), w - r);
            for (size_t i = 0; i < count; ++i)
                dst[i] = buf[(r + i) & (Capacity - 1)];
            read.store (r + count, std::memory_order_release);
            return (int) count;
        }

    private:
        std::array<float, Capacity> buf {};
        std::atomic<size_t> write { 0 }, read { 0 };
    };

    // ------------------------------------------------------------------------
    // Pico (máximo desde la última lectura) y RMS (300 ms) por canal, publicados con atómicos.
    class LevelFollower
    {
    public:
        void prepare (double sr) noexcept
        {
            coeff = (float) std::exp (-1.0 / (0.3 * sr));
            for (auto& m : ms) m = 0.0f;
        }

        void process (const float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float pk = 0.0f, state = ms[ch];
                for (int i = 0; i < numSamples; ++i)
                {
                    const float x = data[ch][i];
                    pk = std::max (pk, std::abs (x));
                    state = x * x + coeff * (state - x * x);
                }
                ms[ch] = state < 1.0e-20f ? 0.0f : state;
                float prev = peak[ch].load (std::memory_order_relaxed);
                while (pk > prev && ! peak[ch].compare_exchange_weak (prev, pk)) {}
                rms[ch].store (std::sqrt (ms[ch]), std::memory_order_relaxed);
            }
            if (numChannels == 1)   // mono: el canal derecho refleja al izquierdo
            {
                float prev = peak[1].load (std::memory_order_relaxed);
                const float pk = peak[0].load (std::memory_order_relaxed);
                while (pk > prev && ! peak[1].compare_exchange_weak (prev, pk)) {}
                rms[1].store (rms[0].load());
            }
        }

        // Lectura desde la interfaz (el pico se reinicia al leerlo).
        float takePeak (int ch) noexcept { return peak[ch].exchange (0.0f); }
        float getRms (int ch) const noexcept { return rms[ch].load (std::memory_order_relaxed); }

    private:
        float coeff = 0.0f;
        float ms[kMaxChannels] {};
        std::atomic<float> peak[kMaxChannels] {}, rms[kMaxChannels] {};
    };

    // ------------------------------------------------------------------------
    // Bass Mono: elimina el contenido estéreo (canal Side) por debajo de una
    // frecuencia con un paso alto de 4º orden en el Side. 20 Hz = apagado.
    class BassMono
    {
    public:
        static constexpr float kOffHz = 20.0f;

        void prepare (double sr) noexcept { sampleRate = sr; update (frequency, true); reset(); }
        void reset() noexcept { hp1.reset(); hp2.reset(); }

        void setFrequency (float hz) noexcept { update (hz, false); }

        void process (float* l, float* r, int n) noexcept
        {
            if (frequency <= kOffHz + 0.5f) { wasOn = false; return; }
            if (! wasOn) { reset(); wasOn = true; }
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                float s = 0.5f * (l[i] - r[i]);
                s = hp2.process (hp1.process (s, 0), 0);
                l[i] = m + s; r[i] = m - s;
            }
        }

    private:
        void update (float hz, bool force) noexcept
        {
            if (! force && std::abs (hz - frequency) < 0.01f) return;
            frequency = hz;
            const auto c = BiquadCoeffs::make (FilterType::HighPass, sampleRate, std::max (hz, kOffHz), 0.70710678, 0.0);
            hp1.setCoeffs (c); hp2.setCoeffs (c);
        }

        double sampleRate = 44100.0;
        float frequency = kOffHz;
        bool wasOn = false;
        Biquad hp1, hp2;
    };

    // ------------------------------------------------------------------------
    // Correlación de fase estéreo (-1 = fuera de fase, 0 = sin relación, +1 = mono).
    class CorrelationMeter
    {
    public:
        void prepare (double sr) noexcept { coeff = (float) std::exp (-1.0 / (0.3 * sr)); lr = ll = rr = 0.0f; }

        void process (const float* l, const float* r, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                lr = l[i] * r[i] + coeff * (lr - l[i] * r[i]);
                ll = l[i] * l[i] + coeff * (ll - l[i] * l[i]);
                rr = r[i] * r[i] + coeff * (rr - r[i] * r[i]);
            }
            const float den = std::sqrt (ll * rr);
            value.store (den > 1.0e-9f ? std::clamp (lr / den, -1.0f, 1.0f) : 1.0f, std::memory_order_relaxed);
        }

        float get() const noexcept { return value.load (std::memory_order_relaxed); }

    private:
        float coeff = 0.0f, lr = 0.0f, ll = 0.0f, rr = 0.0f;
        std::atomic<float> value { 1.0f };
    };
}

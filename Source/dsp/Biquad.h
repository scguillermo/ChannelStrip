// =============================================================================
//  Biquad.h — filtro de segundo orden (fórmulas del "Audio EQ Cookbook" de
//  Robert Bristow-Johnson), forma directa II transpuesta, estado por canal.
// =============================================================================
#pragma once

#include "DspCommon.h"
#include <complex>

namespace cs
{
    enum class FilterType { HighPass, LowPass, LowShelf, HighShelf, Peak, BandPass };

    struct BiquadCoeffs
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; // normalizados (a0 = 1)

        static BiquadCoeffs make (FilterType type, double sampleRate, double freq, double q, double gainDb)
        {
            freq = std::clamp (freq, 1.0, sampleRate * 0.49);
            q    = std::max (q, 0.025);

            const double A     = std::pow (10.0, gainDb / 40.0);
            const double w0    = 2.0 * kPi * freq / sampleRate;
            const double cosw  = std::cos (w0);
            const double sinw  = std::sin (w0);
            const double alpha = sinw / (2.0 * q);

            double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

            switch (type)
            {
                case FilterType::HighPass:
                    b0 =  (1 + cosw) / 2;  b1 = -(1 + cosw);  b2 = (1 + cosw) / 2;
                    a0 =   1 + alpha;      a1 = -2 * cosw;    a2 = 1 - alpha;
                    break;

                case FilterType::LowPass:
                    b0 =  (1 - cosw) / 2;  b1 =  1 - cosw;    b2 = (1 - cosw) / 2;
                    a0 =   1 + alpha;      a1 = -2 * cosw;    a2 = 1 - alpha;
                    break;

                case FilterType::BandPass:   // ganancia 0 dB en el centro (detectores del EQ dinámico)
                    b0 =  alpha;           b1 = 0;            b2 = -alpha;
                    a0 =  1 + alpha;       a1 = -2 * cosw;    a2 = 1 - alpha;
                    break;

                case FilterType::Peak:
                    b0 = 1 + alpha * A;    b1 = -2 * cosw;    b2 = 1 - alpha * A;
                    a0 = 1 + alpha / A;    a1 = -2 * cosw;    a2 = 1 - alpha / A;
                    break;

                case FilterType::LowShelf:
                {
                    const double sq = 2 * std::sqrt (A) * alpha;
                    b0 =      A * ((A + 1) - (A - 1) * cosw + sq);
                    b1=  2 * A * ((A - 1) - (A + 1) * cosw);
                    b2 =      A * ((A + 1) - (A - 1) * cosw - sq);
                    a0 =           (A + 1) + (A - 1) * cosw + sq;
                    a1 =     -2 * ((A - 1) + (A + 1) * cosw);
                    a2 =           (A + 1) + (A - 1) * cosw - sq;
                    break;
                }

                case FilterType::HighShelf:
                {
                    const double sq = 2 * std::sqrt (A) * alpha;
                    b0 =      A * ((A + 1) + (A - 1) * cosw + sq);
                    b1 = -2 * A * ((A - 1) + (A + 1) * cosw);
                    b2 =      A * ((A + 1) + (A - 1) * cosw - sq);
                    a0 =           (A + 1) - (A - 1) * cosw + sq;
                    a1 =      2 * ((A - 1) - (A + 1) * cosw);
                    a2 =           (A + 1) - (A - 1) * cosw - sq;
                    break;
                }
            }

            BiquadCoeffs c;
            c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0;
            c.a1 = a1 / a0; c.a2 = a2 / a0;
            return c;
        }

        // Magnitud lineal de la respuesta en una frecuencia (para dibujar la curva del EQ).
        double magnitudeAt (double freq, double sampleRate) const
        {
            const double w = 2.0 * kPi * freq / sampleRate;
            const std::complex<double> z1 = std::polar (1.0, -w);
            const std::complex<double> z2 = z1 * z1;
            const auto num = b0 + b1 * z1 + b2 * z2;
            const auto den = 1.0 + a1 * z1 + a2 * z2;
            return std::abs (num / den);
        }

        // ---------------------------------------------------------------------
        //  Diseño "analógico" (matched): mismos polos que el filtro analógico por
        //  invariancia al impulso y ceros elegidos para igualar la magnitud
        //  analógica en DC, Nyquist y la frecuencia de la banda (método de
        //  M. Vicanek, "Matched Second Order Digital Filters", 2016).
        //  Evita la "compresión" de las curvas cerca de Nyquist que sufre la
        //  transformación bilineal: un shelf a 16 kHz se comporta como en hardware.
        // ---------------------------------------------------------------------
        struct Analog { double n2, n1, n0, d2, d1, d0; };   // H(s) con s en rad/muestra

        static Analog analogPrototype (FilterType type, double w0, double q, double gainDb)
        {
            const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
            // Polinomio en S = s/w0  ->  (a S^2 + b S + c) = (a s^2 + b w0 s + c w0^2)
            auto poly = [w0] (double a, double b, double c, double& o2, double& o1, double& o0)
            { o2 = a; o1 = b * w0; o0 = c * w0 * w0; };

            Analog h {};
            switch (type)
            {
                case FilterType::LowPass:  poly (0, 0, 1, h.n2, h.n1, h.n0);            poly (1, 1 / q, 1, h.d2, h.d1, h.d0); break;
                case FilterType::HighPass: poly (1, 0, 0, h.n2, h.n1, h.n0);            poly (1, 1 / q, 1, h.d2, h.d1, h.d0); break;
                case FilterType::BandPass: poly (0, 1 / q, 0, h.n2, h.n1, h.n0);        poly (1, 1 / q, 1, h.d2, h.d1, h.d0); break;
                case FilterType::Peak:     poly (1, A / q, 1, h.n2, h.n1, h.n0);        poly (1, 1 / (A * q), 1, h.d2, h.d1, h.d0); break;
                case FilterType::LowShelf: poly (A, A * sA / q, A * A, h.n2, h.n1, h.n0); poly (A, sA / q, 1, h.d2, h.d1, h.d0); break;
                case FilterType::HighShelf:poly (A * A, A * sA / q, A, h.n2, h.n1, h.n0); poly (1, sA / q, A, h.d2, h.d1, h.d0); break;
            }
            return h;
        }

        static double analogMagSq (const Analog& h, double w)
        {
            const double nr = h.n0 - h.n2 * w * w, ni = h.n1 * w;
            const double dr = h.d0 - h.d2 * w * w, di = h.d1 * w;
            return (nr * nr + ni * ni) / std::max (1.0e-30, dr * dr + di * di);
        }

        static BiquadCoeffs makeMatched (FilterType type, double sampleRate, double freq, double q, double gainDb)
        {
            freq = std::clamp (freq, 1.0, sampleRate * 0.4999);
            q    = std::max (q, 0.025);
            const double w0 = 2.0 * kPi * freq / sampleRate;
            const auto h = analogPrototype (type, w0, q, gainDb);

            // Polos: invariancia al impulso del denominador analógico.
            const double wp = std::sqrt (h.d0 / h.d2);
            const double zeta = h.d1 / (2.0 * h.d2 * wp);
            double a1;
            if (zeta <= 1.0) a1 = -2.0 * std::exp (-zeta * wp) * std::cos (wp * std::sqrt (1.0 - zeta * zeta));
            else             a1 = -2.0 * std::exp (-zeta * wp) * std::cosh (wp * std::sqrt (zeta * zeta - 1.0));
            const double a2 = std::exp (-2.0 * zeta * wp);

            const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4.0 * a2;

            // Ceros: magnitud analógica en DC, Nyquist y la frecuencia de la banda.
            const double wm = std::min (w0, 0.9 * kPi);
            const double s2 = std::pow (std::sin (wm * 0.5), 2.0);
            const double p0 = 1.0 - s2, p1 = s2, p2 = 4.0 * p0 * p1;

            const double B0 = A0 * analogMagSq (h, 0.0);
            const double B1 = A1 * analogMagSq (h, kPi);
            const double B2 = (analogMagSq (h, wm) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;

            const double sB0 = std::sqrt (std::max (0.0, B0)), sB1 = std::sqrt (std::max (0.0, B1));
            const double W = 0.5 * (sB0 + sB1);
            BiquadCoeffs c;
            c.b0 = 0.5 * (W + std::sqrt (std::max (0.0, W * W + B2)));
            c.b1 = 0.5 * (sB0 - sB1);
            c.b2 = std::abs (c.b0) > 1.0e-12 ? -B2 / (4.0 * c.b0) : 0.0;
            c.a1 = a1; c.a2 = a2;
            return c;
        }
    };

    class Biquad
    {
    public:
        void setCoeffs (const BiquadCoeffs& c) noexcept
        {
            b0 = (float) c.b0; b1 = (float) c.b1; b2 = (float) c.b2;
            a1 = (float) c.a1; a2 = (float) c.a2;
        }

        void reset() noexcept { for (int c = 0; c < kMaxChannels; ++c) s1[c] = s2[c] = 0.0f; }

        inline float process (float x, int ch) noexcept
        {
            const float y = b0 * x + s1[ch];
            s1[ch] = b1 * x - a1 * y + s2[ch];
            s2[ch] = b2 * x - a2 * y;
            return y;
        }

    private:
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float s1[kMaxChannels] {}, s2[kMaxChannels] {};
    };
}

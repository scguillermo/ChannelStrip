// =============================================================================
//  Saturator.h — saturación por "waveshaping" con tres caracteres:
//    · Cinta (Tape):        tanh simétrica, armónicos impares suaves
//    · Válvula (Tube):      curva asimétrica, añade armónicos pares (calidez)
//    · Transistor:          recorte algebraico duro pero sin esquinas
//  Compensación automática de ganancia: una señal de referencia de -12 dBFS
//  sale al mismo nivel con cualquier Drive, así "Drive" cambia el color y la
//  densidad sin cambiar el volumen percibido.
//
//  IMPORTANTE: este bloque debe correr sobreamuestreado (el wrapper JUCE lo
//  hace a 4x) para que los armónicos generados no produzcan aliasing.
//  La mezcla dry/wet se hace aquí dentro, en el dominio sobreamuestreado,
//  para que ambas señales tengan exactamente la misma fase.
// =============================================================================
#pragma once

#include "DspCommon.h"

namespace cs
{
    class Saturator
    {
    public:
        enum class Type { Tape = 0, Tube = 1, Transistor = 2 };

        struct Params
        {
            float driveDb = 6.0f;   // 0..36 dB
            Type  type    = Type::Tape;
            float mix     = 1.0f;   // 0..1
        };

        static constexpr float kTubeBias = 0.25f;

        // Curva de transferencia sin compensar.
        static float shape (float x, Type t) noexcept
        {
            switch (t)
            {
                case Type::Tape:
                    return std::tanh (x);

                case Type::Tube:
                {
                    // Desplazamiento del punto de trabajo -> asimetría -> armónicos pares.
                    // Se resta tanh(bias) para que shape(0) = 0 (el DC residual lo quita el DcBlocker).
                    return std::tanh (x + kTubeBias) - std::tanh (kTubeBias);
                }

                case Type::Transistor:
                {
                    // x / (1 + |x|^4)^(1/4): lineal abajo, recorte casi duro arriba.
                    const float x2 = x * x;
                    return x / std::sqrt (std::sqrt (1.0f + x2 * x2));
                }
            }
            return x;
        }

        static constexpr float kRefLevel = 0.25f;   // -12 dBFS

        // Ganancia de compensación: lleva la referencia de vuelta a su nivel original.
        static float compensation (float driveGain, Type t) noexcept
        {
            const float x = driveGain * kRefLevel;
            const float out = 0.5f * (shape (x, t) - shape (-x, t));   // promedio +/- (la válvula es asimétrica)
            return out > 1.0e-9f ? kRefLevel / out : 1.0f;
        }

        void prepare (double sr) noexcept
        {
            drive.prepare (sr, 30.0f);  drive.snapTo (dbToGain (params.driveDb));
            mix.prepare (sr, 20.0f);    mix.snapTo (params.mix);
            dc.prepare (sr);
            reset();
        }

        void reset() noexcept { dc.reset(); }

        void setParams (const Params& p) noexcept
        {
            params = p;
            drive.setTarget (dbToGain (p.driveDb));
            mix.setTarget (p.mix);
        }

        void process (float* const* data, int numChannels, int numSamples) noexcept
        {
            numChannels = std::min (numChannels, kMaxChannels);
            const Type t = params.type;
            const bool smoothing = drive.isSmoothing();
            float makeup = compensation (drive.getCurrent(), t);

            for (int i = 0; i < numSamples; ++i)
            {
                const float g = drive.next();
                const float m = mix.next();
                if (smoothing) makeup = compensation (g, t);

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float dry = data[ch][i];
                    float wet = shape (dry * g, t) * makeup;
                    if (t == Type::Tube) wet = dc.process (wet, ch);
                    data[ch][i] = dry + m * (wet - dry);
                }
            }
        }

    private:
        Params params;
        OnePoleSmoother drive, mix;
        DcBlocker dc;
    };
}

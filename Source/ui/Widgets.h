// =============================================================================
//  Widgets.h — controles reutilizables de la interfaz.
//
//   ProSlider      perilla con ajuste fino (Shift) y reset con Opción/Alt-clic
//   Knob           ProSlider + etiqueta + conexión al parámetro
//   PowerButton    botón de encendido de sección
//   IconButton     botón con icono vectorial (deshacer, guardar, engranaje…)
//   ChipButton     botón de texto conmutado, conectado a un parámetro booleano
//   SegmentedChoice selector segmentado para parámetros de elección
//   StereoMeter    medidor L/R con RMS, pico, retención y LED de saturación
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

using APVTS = juce::AudioProcessorValueTreeState;

// -----------------------------------------------------------------------------
class ProSlider : public juce::Slider
{
public:
    ProSlider();
    void mouseDown (const juce::MouseEvent&) override;

    // Modo de arrastre global (preferencia): 0 vertical, 1 vertical+horizontal, 2 circular.
    static inline int dragMode = 1;
    void applyDragMode();

    std::function<void()> onRightClick;   // si se asigna, el clic derecho abre un menú en vez de arrastrar
};

// -----------------------------------------------------------------------------
class Knob : public juce::Component
{
public:
    Knob (APVTS&, const char* paramId, const juce::String& label, juce::Colour accent,
          const juce::String& tooltip = {});

    void resized() override;
    ProSlider slider;
    juce::Label label;

private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

// -----------------------------------------------------------------------------
class PowerButton : public juce::Button
{
public:
    PowerButton (APVTS&, const char* paramId, juce::Colour accent, const juce::String& tooltip = {});
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

private:
    juce::Colour accent;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// -----------------------------------------------------------------------------
class IconButton : public juce::Button
{
public:
    enum class Icon { Undo, Redo, Save, Prev, Next, Gear, Copy, Window, Close, Menu };

    IconButton (Icon, const juce::String& tooltip = {});
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;
    static juce::Path makeIcon (Icon, juce::Rectangle<float> area);

private:
    Icon icon;
};

// -----------------------------------------------------------------------------
class ChipButton : public juce::TextButton
{
public:
    ChipButton (APVTS&, const char* paramId, const juce::String& buttonText, juce::Colour accent,
                const juce::String& tooltip = {});
private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// -----------------------------------------------------------------------------
class SegmentedChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    SegmentedChoice (APVTS&, const char* paramId, juce::StringArray labels, juce::Colour accent,
                     bool vertical = false, const juce::String& tooltip = {});

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int segmentAt (juce::Point<int>) const;
    juce::Rectangle<float> segmentBounds (int i) const;

    juce::StringArray labels;
    juce::Colour accent;
    bool vertical;
    int selected = 0, hovered = -1;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// -----------------------------------------------------------------------------
class StereoMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StereoMeter (juce::String captionText) : caption (std::move (captionText)) {}

    // Valores lineales; peak = máximo desde la última actualización.
    void update (float peakL, float peakR, float rmsL, float rmsR);
    void resetHold();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { resetHold(); }

    static float dbToNorm (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f); }

private:
    struct Channel
    {
        float peakDb = -100.0f, rmsDb = -100.0f, holdDb = -100.0f, maxDb = -100.0f;
        int holdFrames = 0;
        bool clipped = false;
    };

    void updateChannel (Channel&, float peak, float rms);
    juce::String caption;
    Channel ch[2];
};

// Barra horizontal de actividad (reducción de ganancia de puerta, limitador…).
class HBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    HBar (juce::Colour c, float rangeDb, bool fromRight = true) : colour (c), range (rangeDb), right (fromRight) {}
    void setValueDb (float db);          // 0 = sin actividad, negativo = reducción
    void paint (juce::Graphics&) override;
private:
    juce::Colour colour;
    float range, value = 0.0f;
    bool right;
};

// Correlación de fase: −1 (fuera de fase) … +1 (mono).
class CorrelationBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setValue (float v) { value = v; repaint(); }
    void paint (juce::Graphics&) override;
private:
    float value = 1.0f;
};

// Escala en dB para colocar entre dos StereoMeter.
class MeterScale : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
};

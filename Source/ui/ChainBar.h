// =============================================================================
//  ChainBar.h — barra de la cadena de señal:
//    · Arrastra los módulos para cambiar su orden (Preamp va siempre primero;
//      Limitador y Salida, siempre al final).
//    · Clic en el punto de cada módulo: encender/apagar.
//    · Delta, Level Match, calidad del sobremuestreo, modo Eco y uso de CPU.
// =============================================================================
#pragma once

#include "../PluginProcessor.h"
#include "Widgets.h"

class ChainBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ChainBar (ChannelStripProcessor&);

    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    std::function<void (const juce::String&, bool)> onStatus;

    static juce::String moduleName (int m);
    static juce::Colour moduleColour (int m);

private:
    juce::Rectangle<float> slotRect (int index) const;
    juce::Rectangle<float> fixedRect (int which) const;   // 0 PRE, 1 LIM, 2 OUT
    int slotAt (float x) const;
    bool moduleOn (int m) const;
    void toggleModule (int m);
    juce::String chainDescription() const;

    ChannelStripProcessor& processor;
    ChainOrder order;
    int dragIndex = -1, hoverIndex = -1;
    float dragX = 0.0f, grabOffset = 0.0f;
    bool dragged = false;
    float chainEnd = 0.0f;

    ChipButton deltaButton, matchButton;
    std::array<juce::TextButton, 4> qualityButtons;
    juce::TextButton ecoButton { "ECO" };
    juce::Rectangle<int> cpuArea, qualityLabelArea;
    double cpuDisplay = 0.0;
};

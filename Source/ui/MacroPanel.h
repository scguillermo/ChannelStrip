// =============================================================================
//  MacroPanel.h — 8 macros automatizables desde Logic. Cada macro controla uno
//  o varios parámetros de los plugins cargados en los inserts.
//  Clic derecho en un macro: aprender (mover un control del plugin), quitar
//  asignaciones o renombrar.
// =============================================================================
#pragma once

#include "../PluginProcessor.h"
#include "Widgets.h"

class MacroPanel : public juce::Component
{
public:
    explicit MacroPanel (ChannelStripProcessor&);

    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (const juce::String&, bool)> onStatus;
    std::function<void (int macro)> onRenameRequest;
    std::function<void (int slot)> onOpenSlotWindow;

private:
    void showMenu (int macro);
    int targetCount (int macro) const;

    ChannelStripProcessor& processor;
    std::array<std::unique_ptr<Knob>, 8> knobs;
    int blink = 0;
};

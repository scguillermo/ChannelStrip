// =============================================================================
//  HeaderBar.h — barra superior: logotipo, presets (anterior/siguiente,
//  navegador, guardar), snapshots A–D, deshacer/rehacer, grupo de enlace,
//  ajustes y bypass.
// =============================================================================
#pragma once

#include "../PluginProcessor.h"
#include "Widgets.h"

class HeaderBar : public juce::Component
{
public:
    explicit HeaderBar (ChannelStripProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();   // 30 Hz

    void save();      // también desde Cmd+S
    void saveAs();

    // Servicios que proporciona el editor
    std::function<void (const juce::String& title, const juce::String& message,
                        const juce::String& initial, std::function<void (juce::String)> onOk)> askText;
    std::function<void (const juce::String& title, const juce::String& message,
                        std::function<void()> onOk)> askConfirm;
    std::function<void()> onOpenBrowser, onOpenSession;
    std::function<void (juce::Component* target)> onSettings;
    std::function<void (const juce::String&, bool isError)> onStatus;

private:
    void showCopyMenu();

    ChannelStripProcessor& processor;

    IconButton prevButton  { IconButton::Icon::Prev, "Preset anterior (flecha izquierda)" };
    IconButton nextButton  { IconButton::Icon::Next, "Preset siguiente (flecha derecha)" };
    IconButton saveButton  { IconButton::Icon::Save, "Guardar preset (Cmd+S)" };
    juce::TextButton presetButton;

    std::array<juce::TextButton, 4> snapButtons;
    IconButton copyButton  { IconButton::Icon::Copy, "Copiar el snapshot actual en otro" };

    IconButton undoButton  { IconButton::Icon::Undo, "Deshacer (Cmd+Z)" };
    IconButton redoButton  { IconButton::Icon::Redo, "Rehacer (Cmd+Shift+Z)" };

    juce::TextButton linkButton;
    IconButton gearButton  { IconButton::Icon::Gear, "Ajustes" };
    ChipButton bypassButton;

    juce::Rectangle<int> logoArea;
};

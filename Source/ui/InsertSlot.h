// =============================================================================
//  InsertSlot.h — interfaz de un insert: encendido, nombre del plugin (clic =
//  menú de Audio Units agrupados por fabricante), abrir editor y quitar.
//  El editor del plugin alojado se abre en su propia ventana flotante.
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "Widgets.h"

class HostedPluginWindow : public juce::DocumentWindow
{
public:
    HostedPluginWindow (juce::AudioPluginInstance&, const juce::String& title, std::function<void()> onCloseRequest);
    ~HostedPluginWindow() override;
    void closeButtonPressed() override { if (onClose) onClose(); }

private:
    std::function<void()> onClose;
};

class InsertSlot : public juce::Component,
                   private ChannelStripProcessor::SlotListener
{
public:
    InsertSlot (ChannelStripProcessor&, int index, const char* powerParamId, const juce::String& caption,
                const juce::String& position);
    ~InsertSlot() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (const juce::String& message, bool isError)> onStatus;

    void openEditorWindow();
    void closeEditorWindow();
    void setPositionText (const juce::String& t) { if (t != position) { position = t; repaint(); } }

private:
    void slotAboutToChange (int slot) override;
    void slotChanged (int slot) override;
    void showLoadMenu();
    void load (const juce::String& fileOrIdentifier);
    void chooseVst3File();
    void refresh();

    ChannelStripProcessor& processor;
    const int index;
    juce::String caption, position;

    PowerButton power;
    juce::TextButton nameButton;
    IconButton editButton { IconButton::Icon::Window, juce::String::fromUTF8 ("Abrir la ventana del plugin") };
    IconButton removeButton { IconButton::Icon::Close, "Quitar el plugin de este insert" };

    std::unique_ptr<HostedPluginWindow> window;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_WEAK_REFERENCEABLE (InsertSlot)
};

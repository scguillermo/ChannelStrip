// =============================================================================
//  PresetBrowser.h — navegador de presets: búsqueda, filtros por categoría,
//  favoritos (★), carga con doble clic o Enter, guardar y eliminar.
// =============================================================================
#pragma once

#include "ModalPanel.h"
#include "../PluginProcessor.h"

class PresetBrowser : public ModalPanel, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (ChannelStripProcessor&);

    void open() override;
    void refresh();
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void()> onSaveAs;
    std::function<void (const juce::String& name)> onDeleteRequest;
    std::function<void (const juce::String&, bool)> onStatus;

private:
    struct Entry { juce::String name, category, key; bool user; int factoryIndex; };

    void layoutContent() override;
    void paintContent (juce::Graphics&) override;
    bool handleKey (const juce::KeyPress&) override;

    int getNumRows() override { return (int) visible.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { load (row); }

    void rebuild();
    void load (int row);
    juce::Rectangle<int> filterArea() const;

    ChannelStripProcessor& processor;
    std::vector<Entry> all, visible;
    juce::StringArray filters;
    int filter = 0;

    juce::TextEditor search;
    juce::ListBox list { "presets", this };
    juce::TextButton loadButton { "Cargar" }, saveAsButton { "Guardar como..." }, deleteButton { "Eliminar" }, folderButton { "Carpeta" };
};

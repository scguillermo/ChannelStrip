// =============================================================================
//  PresetManager.h — presets de fábrica y de usuario, comparación A/B.
//
//  · Presets de fábrica: definidos en código. También se exponen al host como
//    "programas", así que aparecen en el menú de presets nativo de Logic.
//  · Presets de usuario: archivos XML en
//        macOS:  ~/Library/Audio/Presets/<Empresa>/Channel Strip/*.chpreset
//    Guardan valores reales (Hz, dB…), por lo que sobreviven a cambios de rango.
//  · A/B: dos instantáneas de todos los parámetros de sonido.
//  · Todas las cargas son una única acción de deshacer.
//
//  Debe usarse desde el hilo de mensajes (salvo setCurrentProgram del host).
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class PresetManager : private juce::AudioProcessorValueTreeState::Listener
{
public:
    struct FactoryPreset
    {
        juce::String name;
        juce::String category;
        std::vector<std::pair<const char*, float>> values;   // id -> valor real (el resto, por defecto)
    };

    PresetManager (juce::AudioProcessorValueTreeState&, juce::UndoManager&);
    ~PresetManager() override;

    // ---- Fábrica ---------------------------------------------------------------
    static const std::vector<FactoryPreset>& getFactoryPresets();
    void loadFactoryPreset (int index);

    // ---- Usuario --------------------------------------------------------------
    static juce::File getUserPresetFolder();
    juce::StringArray getUserPresetNames() const;
    bool loadUserPreset (const juce::String& name);
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    static juce::String sanitiseName (const juce::String&);

    // ---- Navegación ---------------------------------------------------------------
    void loadNext()      { step (+1); }
    void loadPrevious()  { step (-1); }
    juce::String getCurrentPresetName() const   { return currentName; }
    bool isCurrentUserPreset() const            { return currentIsUser; }
    int  getCurrentFactoryIndex() const         { return currentIsUser ? -1 : currentFactory; }
    bool isDirty() const                        { return dirty.load(); }

    // ---- Snapshots A/B/C/D ----------------------------------------------------------
    static constexpr int kNumSnapshots = 4;
    void selectSnapshot (int slot);            // 0 = A … 3 = D
    int  getActiveSnapshot() const             { return activeAB; }
    void copyActiveTo (int slot);
    bool snapshotIsEmpty (int slot) const      { return slot != activeAB && ! ab[slot].isValid(); }
    // Compatibilidad
    void selectAB (int slot)                   { selectSnapshot (slot); }
    int  getActiveAB() const                   { return activeAB; }
    void copyActiveToOther()                   { copyActiveTo (activeAB == 0 ? 1 : 0); }

    // ---- Favoritos ("F:nombre" fábrica, "U:nombre" usuario) --------------------------
    bool isFavorite (const juce::String& key) const;
    void toggleFavorite (const juce::String& key);
    juce::StringArray getFavorites() const     { return favorites; }

    // ---- Estado de la sesión ----------------------------------------------------------
    std::unique_ptr<juce::XmlElement> createStateXml() const;
    void restoreFromXml (const juce::XmlElement*);

private:
    juce::ValueTree capture() const;
    void apply (const juce::ValueTree& preset, const juce::String& undoName);
    void applyFactory (const FactoryPreset&);
    void step (int delta);
    void parameterChanged (const juce::String&, float) override;

    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager& undo;

    juce::String currentName { "Inicial" };
    bool currentIsUser = false;
    int  currentFactory = 0;
    std::atomic<bool> dirty { false };
    std::atomic<int>  suppressDirty { 0 };

    void loadFavorites();
    void saveFavorites() const;

    juce::ValueTree ab[kNumSnapshots];
    int activeAB = 0;
    juce::StringArray favorites;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};

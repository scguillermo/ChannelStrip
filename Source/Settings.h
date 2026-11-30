// =============================================================================
//  Settings.h — preferencias globales del usuario (compartidas por todas las
//  instancias y recordadas entre sesiones):
//     macOS: ~/Library/Application Support/<Empresa>/Channel Strip.settings
// =============================================================================
#pragma once

#include <juce_data_structures/juce_data_structures.h>

class GlobalSettings
{
public:
    GlobalSettings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "Channel Strip";
        o.filenameSuffix      = ".settings";
        o.folderName          = JucePlugin_Manufacturer;
        o.osxLibrarySubFolder = "Application Support";
        o.millisecondsBeforeSaving = 500;
        props = std::make_unique<juce::PropertiesFile> (o);
    }

    int   getInt   (const juce::String& key, int def) const   { return props->getIntValue (key, def); }
    float getFloat (const juce::String& key, float def) const { return (float) props->getDoubleValue (key, def); }
    bool  getBool  (const juce::String& key, bool def) const  { return props->getBoolValue (key, def); }

    void set (const juce::String& key, const juce::var& v)
    {
        props->setValue (key, v);
        props->saveIfNeeded();
        listeners.call ([] (Listener& l) { l.settingsChanged(); });
    }

    struct Listener { virtual ~Listener() = default; virtual void settingsChanged() = 0; };
    void addListener (Listener* l)    { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    // Claves
    static constexpr const char* kTheme       = "theme";         // índice del tema
    static constexpr const char* kKnobMode    = "knobMode";      // 0 vertical, 1 vertical+horizontal, 2 circular
    static constexpr const char* kScale       = "defaultScale";  // escala por defecto de ventanas nuevas
    static constexpr const char* kTooltips    = "tooltips";
    static constexpr const char* kQuality     = "quality";       // calidad por defecto de instancias nuevas
    static constexpr const char* kOfflineHQ   = "offlineHQ";

private:
    std::unique_ptr<juce::PropertiesFile> props;
    juce::ListenerList<Listener> listeners;
};

// Una sola instancia compartida por todas las ventanas del plugin en el proceso.
using SharedSettings = juce::SharedResourcePointer<GlobalSettings>;

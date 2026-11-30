#include "PresetManager.h"
#include "Parameters.h"

namespace
{
    const juce::Identifier kPresetTag  { "ChannelStripPreset" };
    const juce::Identifier kParamTag   { "PARAM" };
    const juce::Identifier kIdAttr     { "id" };
    const juce::Identifier kValueAttr  { "value" };
    const char* kExtension = ".chpreset";
}

// =============================================================================
//  Presets de fábrica (valores reales; lo no indicado queda en su valor por defecto)
// =============================================================================
const std::vector<PresetManager::FactoryPreset>& PresetManager::getFactoryPresets()
{
    using namespace ID;
    static const std::vector<FactoryPreset> presets
    {
        { "Inicial", "General", {} },

        { utf8 ("Voz \xc2\xb7 Presencia"), "Voz",
          { { preHpf, 90 }, { eqLmFreq, 300 }, { eqLmGain, -2.0f }, { eqLmQ, 1.2f },
            { eqHmFreq, 3500 }, { eqHmGain, 3.0f }, { eqHmQ, 1.0f }, { eqHfFreq, 12000 }, { eqHfGain, 2.5f },
            { compThresh, -20 }, { compRatio, 3 }, { compAttack, 8 }, { compRelease, 120 }, { compMakeup, 3 },
            { satOn, 1 }, { satType, 1 }, { satDrive, 6 }, { satMix, 40 } } },

        { utf8 ("Voz \xc2\xb7 Radio"), "Voz",
          { { preHpf, 250 }, { preLpf, 6000 }, { eqLmFreq, 800 }, { eqLmGain, 3.0f }, { eqHmFreq, 2500 }, { eqHmGain, 5.0f },
            { compThresh, -28 }, { compRatio, 8 }, { compAttack, 3 }, { compRelease, 80 }, { compMakeup, 8 },
            { satOn, 1 }, { satType, 2 }, { satDrive, 14 }, { satMix, 70 } } },

        { utf8 ("Voz \xc2\xb7 Coros suaves"), "Voz",
          { { preHpf, 140 }, { eqLmFreq, 350 }, { eqLmGain, -2.5f }, { eqHfFreq, 10000 }, { eqHfGain, 3.0f },
            { compThresh, -24 }, { compRatio, 2.5f }, { compAttack, 15 }, { compRelease, 200 }, { compKnee, 10 },
            { compMakeup, 3 }, { compDetect, 1 }, { outWidth, 130 } } },

        { utf8 ("Voz \xc2\xb7 De-esser din\xc3\xa1mico"), "Voz",
          { { preHpf, 90 }, { eqHmFreq, 6500 }, { eqHmQ, 2.5f }, { eqDyn[2][0], 1 }, { eqDyn[2][1], -32 }, { eqDyn[2][2], -8 },
            { eqHfFreq, 12000 }, { eqHfGain, 2.0f }, { eqLmFreq, 280 }, { eqLmGain, -2.0f },
            { compModel, 2 }, { compThresh, -22 }, { compRatio, 3 }, { compAttack, 10 }, { compRelease, 150 }, { compMakeup, 3 } } },

        { utf8 ("Bater\xc3\xad" "a \xc2\xb7 Puerta + Punch"), utf8 ("Bater\xc3\xad" "a"),
          { { gateOn, 1 }, { gateThresh, -40 }, { gateRange, 30 }, { gateHold, 40 }, { gateRelease, 80 }, { gateScHpf, 80 },
            { trOn, 1 }, { trAttack, 60 }, { trSustain, -20 },
            { compModel, 1 }, { compThresh, -18 }, { compRatio, 4 }, { compAttack, 10 }, { compRelease, 80 }, { compMakeup, 3 } } },

        { utf8 ("Bombo \xc2\xb7 Punch"), utf8 ("Bater\xc3\xad" "a"),
          { { preHpf, 30 }, { eqLfFreq, 60 }, { eqLfGain, 4.0f }, { eqLmFreq, 350 }, { eqLmGain, -4.0f }, { eqLmQ, 1.5f },
            { eqHmFreq, 3500 }, { eqHmGain, 3.0f }, { eqHmQ, 2.0f },
            { compThresh, -18 }, { compRatio, 4 }, { compAttack, 25 }, { compRelease, 90 }, { compMakeup, 3 },
            { satOn, 1 }, { satType, 0 }, { satDrive, 8 }, { satMix, 50 } } },

        { utf8 ("Caja \xc2\xb7 Snap"), utf8 ("Bater\xc3\xad" "a"),
          { { preHpf, 80 }, { eqLfFreq, 200 }, { eqLfGain, 2.0f }, { eqLmFreq, 500 }, { eqLmGain, -2.0f },
            { eqHmFreq, 5000 }, { eqHmGain, 3.0f }, { eqHfFreq, 10000 }, { eqHfGain, 2.0f },
            { compThresh, -20 }, { compRatio, 5 }, { compAttack, 5 }, { compRelease, 70 }, { compMakeup, 4 },
            { satOn, 1 }, { satType, 2 }, { satDrive, 10 }, { satMix, 35 } } },

        { utf8 ("Bus de bater\xc3\xad" "a \xc2\xb7 Paralelo"), utf8 ("Bater\xc3\xad" "a"),
          { { eqHfFreq, 9000 }, { eqHfGain, 2.0f },
            { compThresh, -30 }, { compRatio, 8 }, { compAttack, 10 }, { compRelease, 120 }, { compKnee, 4 },
            { compMakeup, 10 }, { compMix, 45 }, { compScHpf, 80 },
            { satOn, 1 }, { satType, 0 }, { satDrive, 10 }, { satMix, 50 } } },

        { utf8 ("Bajo \xc2\xb7 Redondo"), "Bajo",
          { { preHpf, 35 }, { preLpf, 9000 }, { eqLfFreq, 80 }, { eqLfGain, 2.0f }, { eqLmFreq, 250 }, { eqLmGain, -2.0f },
            { eqHmFreq, 800 }, { eqHmGain, 2.0f },
            { compThresh, -22 }, { compRatio, 4 }, { compAttack, 20 }, { compRelease, 150 }, { compMakeup, 4 },
            { satOn, 1 }, { satType, 1 }, { satDrive, 12 }, { satMix, 60 } } },

        { utf8 ("Guitarra el\xc3\xa9" "ctrica \xc2\xb7 Brillo"), "Guitarra",
          { { preHpf, 90 }, { eqLmFreq, 400 }, { eqLmGain, -2.5f }, { eqHmFreq, 3000 }, { eqHmGain, 2.0f },
            { eqHfFreq, 8000 }, { eqHfGain, 2.0f },
            { compThresh, -16 }, { compRatio, 3 }, { compAttack, 15 }, { compRelease, 150 }, { compMakeup, 2 } } },

        { utf8 ("Guitarra ac\xc3\xbastica \xc2\xb7 Clara"), "Guitarra",
          { { preHpf, 80 }, { eqLmFreq, 220 }, { eqLmGain, -3.0f }, { eqLmQ, 1.4f }, { eqHmFreq, 4000 }, { eqHmGain, 2.0f },
            { eqHfFreq, 12000 }, { eqHfGain, 3.0f },
            { compThresh, -22 }, { compRatio, 3 }, { compAttack, 12 }, { compRelease, 140 }, { compMakeup, 3 } } },

        { utf8 ("Piano \xc2\xb7 C\xc3\xa1lido"), "Teclados",
          { { preHpf, 40 }, { eqLfFreq, 120 }, { eqLfGain, 1.5f }, { eqHmFreq, 3000 }, { eqHmGain, -1.5f },
            { eqHfFreq, 12000 }, { eqHfGain, 1.0f },
            { compThresh, -18 }, { compRatio, 2 }, { compAttack, 30 }, { compRelease, 250 }, { compKnee, 12 }, { compMakeup, 1.5f },
            { satOn, 1 }, { satType, 0 }, { satDrive, 6 }, { satMix, 40 } } },

        { utf8 ("Synth \xc2\xb7 Ancho"), "Teclados",
          { { preHpf, 60 }, { eqHfFreq, 9000 }, { eqHfGain, 2.0f },
            { compThresh, -18 }, { compRatio, 2 }, { compAttack, 20 }, { compRelease, 200 }, { compMakeup, 2 },
            { outWidth, 150 } } },

        { utf8 ("M/S \xc2\xb7 Lados brillantes"), "Mezcla",
          { { eqTarget, 2 }, { eqLfFreq, 200 }, { eqLfGain, -3.0f }, { eqHfFreq, 8000 }, { eqHfGain, 4.0f },
            { compOn, 0 }, { outWidth, 120 } } },

        { utf8 ("Master \xc2\xb7 Pegamento"), "Mezcla",
          { { eqLfFreq, 40 }, { eqLfGain, 1.0f }, { eqHfFreq, 14000 }, { eqHfGain, 1.0f },
            { compThresh, -12 }, { compRatio, 2 }, { compAttack, 30 }, { compRelease, 300 }, { compKnee, 12 },
            { compMakeup, 1.5f }, { compScHpf, 100 }, { compDetect, 1 },
            { satOn, 1 }, { satType, 0 }, { satDrive, 3 }, { satMix, 30 } } },

        { utf8 ("Master \xc2\xb7 Streaming \xe2\x88\x92" "14 LUFS"), "Mezcla",
          { { eqLfFreq, 40 }, { eqLfGain, 0.8f }, { eqHfFreq, 14000 }, { eqHfGain, 1.0f },
            { compThresh, -14 }, { compRatio, 2 }, { compAttack, 30 }, { compRelease, 250 }, { compKnee, 12 }, { compAutoRel, 1 },
            { compMakeup, 1 }, { compScHpf, 100 }, { outBassMono, 100 },
            { limOn, 1 }, { limInput, 4 }, { limCeiling, -1 }, { limRelease, 80 } } },

        { utf8 ("Bajo \xc2\xb7 Mono y controlado"), "Bajo",
          { { preHpf, 30 }, { eqLmFreq, 250 }, { eqLmGain, -2.0f }, { eqHmFreq, 900 }, { eqHmGain, 1.5f },
            { compModel, 1 }, { compThresh, -20 }, { compRatio, 5 }, { compAttack, 15 }, { compRelease, 120 }, { compMakeup, 4 },
            { satOn, 1 }, { satType, 1 }, { satDrive, 10 }, { satMix, 50 }, { outBassMono, 200 } } },

        { utf8 ("Lo-Fi \xc2\xb7 Cinta vieja"), "Efecto",
          { { preHpf, 150 }, { preLpf, 5000 }, { eqLmFreq, 1000 }, { eqLmGain, 2.0f },
            { compThresh, -25 }, { compRatio, 6 }, { compAttack, 5 }, { compRelease, 60 }, { compMakeup, 6 },
            { satOn, 1 }, { satType, 0 }, { satDrive, 22 }, { satMix, 100 } } },
    };
    return presets;
}

// =============================================================================
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, juce::UndoManager& u)
    : apvts (s), undo (u)
{
    loadFavorites();
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! isExcludedFromPresets (rp->paramID))
                apvts.addParameterListener (rp->paramID, this);
}

PresetManager::~PresetManager()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.removeParameterListener (rp->paramID, this);
}

void PresetManager::parameterChanged (const juce::String&, float)
{
    if (suppressDirty.load() == 0)
        dirty = true;
}

juce::ValueTree PresetManager::capture() const
{
    juce::ValueTree t (kPresetTag);
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! isExcludedFromPresets (rp->paramID))
            {
                juce::ValueTree v (kParamTag);
                v.setProperty (kIdAttr, rp->paramID, nullptr);
                v.setProperty (kValueAttr, rp->convertFrom0to1 (rp->getValue()), nullptr);
                t.appendChild (v, nullptr);
            }
    return t;
}

void PresetManager::apply (const juce::ValueTree& preset, const juce::String& undoName)
{
    undo.beginNewTransaction (undoName);
    ++suppressDirty;

    for (auto* p : apvts.processor.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr || isExcludedFromPresets (rp->paramID))
            continue;

        float value01 = rp->getDefaultValue();
        const auto child = preset.getChildWithProperty (kIdAttr, rp->paramID);
        if (child.isValid())
            value01 = rp->convertTo0to1 ((float) child.getProperty (kValueAttr));

        if (std::abs (value01 - rp->getValue()) > 1.0e-6f)
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (value01);
            rp->endChangeGesture();
        }
    }

    --suppressDirty;
    dirty = false;
}

void PresetManager::applyFactory (const FactoryPreset& fp)
{
    juce::ValueTree t (kPresetTag);
    for (auto& [id, value] : fp.values)
    {
        juce::ValueTree v (kParamTag);
        v.setProperty (kIdAttr, juce::String (id), nullptr);
        v.setProperty (kValueAttr, value, nullptr);
        t.appendChild (v, nullptr);
    }
    apply (t, "Preset: " + fp.name);
}

void PresetManager::loadFactoryPreset (int index)
{
    const auto& all = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size()))
        return;

    applyFactory (all[(size_t) index]);
    currentName = all[(size_t) index].name;
    currentIsUser = false;
    currentFactory = index;
}

// ---- Usuario -------------------------------------------------------------------
juce::File PresetManager::getUserPresetFolder()
{
   #if JUCE_MAC
    auto base = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets");
   #else
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #endif
    return base.getChildFile (JucePlugin_Manufacturer).getChildFile (JucePlugin_Name);
}

juce::String PresetManager::sanitiseName (const juce::String& n)
{
    return juce::File::createLegalFileName (n.trim()).substring (0, 64);
}

juce::StringArray PresetManager::getUserPresetNames() const
{
    juce::StringArray names;
    for (auto& f : getUserPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = sanitiseName (rawName);
    if (name.isEmpty())
        return false;

    auto folder = getUserPresetFolder();
    if (! folder.createDirectory())
        return false;

    auto tree = capture();
    tree.setProperty ("name", name, nullptr);
    tree.setProperty ("version", 1, nullptr);

    auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + kExtension)))
        return false;

    currentName = name;
    currentIsUser = true;
    dirty = false;
    return true;
}

bool PresetManager::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (getUserPresetFolder().getChildFile (name + kExtension));
    if (xml == nullptr || ! xml->hasTagName (kPresetTag))
        return false;

    apply (juce::ValueTree::fromXml (*xml), "Preset: " + name);
    currentName = name;
    currentIsUser = true;
    return true;
}

bool PresetManager::deleteUserPreset (const juce::String& name)
{
    auto f = getUserPresetFolder().getChildFile (name + kExtension);
    if (! f.existsAsFile() || ! f.moveToTrash())
        return false;

    if (currentIsUser && currentName == name)
        dirty = true;
    return true;
}

void PresetManager::step (int delta)
{
    const int numFactory = (int) getFactoryPresets().size();
    const auto users = getUserPresetNames();
    const int total = numFactory + users.size();
    if (total == 0) return;

    int current = currentIsUser ? numFactory + users.indexOf (currentName) : currentFactory;
    if (current < 0) current = 0;
    const int next = ((current + delta) % total + total) % total;

    if (next < numFactory) loadFactoryPreset (next);
    else                   loadUserPreset (users[next - numFactory]);
}

// ---- A/B -----------------------------------------------------------------------
void PresetManager::selectSnapshot (int slot)
{
    slot = juce::jlimit (0, kNumSnapshots - 1, slot);
    if (slot == activeAB)
        return;

    ab[activeAB] = capture();
    if (! ab[slot].isValid())
        ab[slot] = ab[activeAB].createCopy();   // una instantánea vacía empieza como la actual

    const bool wasDirty = dirty.load();
    apply (ab[slot], juce::String::charToString ((juce::juce_wchar) ('A' + slot)));
    dirty = wasDirty;
    activeAB = slot;
}

void PresetManager::copyActiveTo (int slot)
{
    slot = juce::jlimit (0, kNumSnapshots - 1, slot);
    if (slot != activeAB)
        ab[slot] = capture();
}

// ---- Favoritos -----------------------------------------------------------------
void PresetManager::loadFavorites()
{
    favorites.clear();
    if (auto xml = juce::XmlDocument::parse (getUserPresetFolder().getChildFile ("favoritos.xml")))
        for (auto* e : xml->getChildWithTagNameIterator ("FAV"))
            favorites.addIfNotAlreadyThere (e->getStringAttribute ("key"));
}

void PresetManager::saveFavorites() const
{
    juce::XmlElement xml ("FAVORITOS");
    for (auto& f : favorites)
        xml.createNewChildElement ("FAV")->setAttribute ("key", f);
    auto folder = getUserPresetFolder();
    if (folder.createDirectory())
        xml.writeTo (folder.getChildFile ("favoritos.xml"));
}

bool PresetManager::isFavorite (const juce::String& key) const { return favorites.contains (key); }

void PresetManager::toggleFavorite (const juce::String& key)
{
    if (favorites.contains (key)) favorites.removeString (key);
    else                          favorites.add (key);
    saveFavorites();
}

// ---- Sesión ----------------------------------------------------------------------
std::unique_ptr<juce::XmlElement> PresetManager::createStateXml() const
{
    auto xml = std::make_unique<juce::XmlElement> ("PRESETS");
    xml->setAttribute ("name", currentName);
    xml->setAttribute ("user", currentIsUser);
    xml->setAttribute ("factory", currentFactory);
    xml->setAttribute ("dirty", dirty.load());
    xml->setAttribute ("ab", activeAB);

    auto current = capture();
    for (int i = 0; i < kNumSnapshots; ++i)
    {
        // La instantánea activa es el estado actual.
        const auto& t = (i == activeAB) ? current : ab[i];
        if (t.isValid())
            if (auto child = t.createXml())
            {
                child->setTagName ("SNAP_" + juce::String (i));
                xml->addChildElement (child.release());
            }
    }
    return xml;
}

void PresetManager::restoreFromXml (const juce::XmlElement* xml)
{
    if (xml == nullptr) return;

    currentName    = xml->getStringAttribute ("name", "Inicial");
    currentIsUser  = xml->getBoolAttribute ("user", false);
    currentFactory = xml->getIntAttribute ("factory", 0);
    activeAB       = juce::jlimit (0, kNumSnapshots - 1, xml->getIntAttribute ("ab", 0));

    for (int i = 0; i < kNumSnapshots; ++i)
    {
        ab[i] = {};
        auto* child = xml->getChildByName ("SNAP_" + juce::String (i));
        if (child == nullptr && i < 2)   // sesiones de la v2
            child = xml->getChildByName (i == 0 ? "AB_A" : "AB_B");
        if (child != nullptr)
        {
            auto copy = *child;
            copy.setTagName (kPresetTag.toString());
            ab[i] = juce::ValueTree::fromXml (copy);
        }
    }
    dirty = xml->getBoolAttribute ("dirty", false);
}

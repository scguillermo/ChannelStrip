#include "HostedSlot.h"
#include "AUNames.h"

HostedSlot::~HostedSlot()
{
    auto old = setInstance (nullptr, {});
    old.reset();
}

void HostedSlot::prepare (double sr, int maxBlockSize, int numChannels)
{
    sampleRate = sr;
    maxBlock   = juce::jmax (1, maxBlockSize);
    channels   = juce::jlimit (1, 2, numChannels);

    int workChannels = 2;
    if (instance != nullptr)
    {
        instance->releaseResources();
        workChannels = configure (*instance);
    }

    const juce::SpinLock::ScopedLockType sl (lock);
    dry.setSize (2, maxBlock);
    work.setSize (juce::jmax (2, workChannels), maxBlock);
    dryDelay.prepare (kMaxCompensation, 2);
    if (instance != nullptr)
        latency = instance->getLatencySamples();
}

void HostedSlot::release()
{
    if (instance != nullptr)
        instance->releaseResources();
}

int HostedSlot::configure (juce::AudioPluginInstance& p) const
{
    // Bus principal con nuestro número de canales; los buses extra (sidechain del
    // plugin alojado, salidas auxiliares) se desactivan.
    const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    auto layout = p.getBusesLayout();

    for (int i = 0; i < layout.inputBuses.size(); ++i)
        layout.inputBuses.getReference (i) = (i == 0) ? set : juce::AudioChannelSet::disabled();
    for (int i = 0; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.getReference (i) = (i == 0) ? set : juce::AudioChannelSet::disabled();

    if (! p.setBusesLayout (layout))
    {
        // Algunos plugins solo aceptan estéreo: se intenta estéreo y, si no, su configuración por defecto.
        auto stereo = layout;
        if (stereo.inputBuses.size() > 0)  stereo.inputBuses.getReference (0)  = juce::AudioChannelSet::stereo();
        if (stereo.outputBuses.size() > 0) stereo.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
        p.setBusesLayout (stereo);
    }

    p.setNonRealtime (false);
    if (sampleRate > 0.0)
        p.prepareToPlay (sampleRate, maxBlock);

    return juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
}

std::unique_ptr<juce::AudioPluginInstance> HostedSlot::setInstance (std::unique_ptr<juce::AudioPluginInstance> newInstance,
                                                                    const juce::PluginDescription& desc)
{
    int workChannels = 2;
    if (newInstance != nullptr)
    {
        workChannels = configure (*newInstance);
        newInstance->addListener (this);
    }

    std::unique_ptr<juce::AudioPluginInstance> old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        old = std::move (instance);
        instance = std::move (newInstance);
        description = instance != nullptr ? desc : juce::PluginDescription();
        if (maxBlock > 0 && work.getNumChannels() < workChannels)
            work.setSize (workChannels, maxBlock);
        dryDelay.reset();
        wasEnabled = true;
        numTargets = 0;      // las asignaciones son del plugin anterior
        hasInstance = instance != nullptr;
        latency = instance != nullptr ? instance->getLatencySamples() : 0;
    }

    if (old != nullptr)
    {
        old->removeListener (this);
        old->releaseResources();
    }

    if (onLatencyChanged) onLatencyChanged();
    return old;
}

void HostedSlot::audioProcessorParameterChanged (juce::AudioProcessor*, int parameterIndex, float)
{
    const int m = learnMacro.load();
    if (m < 0) return;
    learnedParam = parameterIndex;
    learnedMacro = m;
    learnMacro = -1;
    if (onLearned) onLearned();
}

bool HostedSlot::takeLearnedParameter (int& macro, int& paramIndex) noexcept
{
    const int p = learnedParam.exchange (-1);
    if (p < 0) return false;
    macro = learnedMacro.exchange (-1);
    paramIndex = p;
    return macro >= 0;
}

void HostedSlot::addTarget (const MacroTarget& t)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (int i = 0; i < numTargets; ++i)
        if (targets[(size_t) i].macro == t.macro && targets[(size_t) i].paramIndex == t.paramIndex)
        {
            targets[(size_t) i] = t;
            return;
        }
    if (numTargets < kMaxTargets)
    {
        targets[(size_t) numTargets] = t;
        lastApplied[(size_t) numTargets] = -1.0f;
        ++numTargets;
    }
}

void HostedSlot::removeTarget (int macro, int paramIndex)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (int i = numTargets - 1; i >= 0; --i)
        if (targets[(size_t) i].macro == macro && (paramIndex < 0 || targets[(size_t) i].paramIndex == paramIndex))
        {
            for (int k = i; k < numTargets - 1; ++k) { targets[(size_t) k] = targets[(size_t) k + 1]; lastApplied[(size_t) k] = lastApplied[(size_t) k + 1]; }
            --numTargets;
        }
}

void HostedSlot::removeTargetsForMacro (int macro) { removeTarget (macro, -1); }

void HostedSlot::clearTargets()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    numTargets = 0;
}

std::vector<HostedSlot::MacroTarget> HostedSlot::getTargets() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return { targets.begin(), targets.begin() + numTargets };
}

juce::String HostedSlot::getParameterName (int paramIndex) const
{
    if (instance == nullptr) return {};
    const auto& params = instance->getParameters();
    return juce::isPositiveAndBelow (paramIndex, params.size()) ? params[paramIndex]->getName (40) : juce::String();
}

void HostedSlot::audioProcessorChanged (juce::AudioProcessor* p, const ChangeDetails& details)
{
    if (details.latencyChanged && p != nullptr)
    {
        latency = p->getLatencySamples();
        if (onLatencyChanged) onLatencyChanged();
    }
}

std::unique_ptr<juce::XmlElement> HostedSlot::createStateXml() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (instance == nullptr)
        return nullptr;

    auto xml = std::make_unique<juce::XmlElement> ("SLOT");
    xml->setAttribute ("name", name);
    xml->addChildElement (description.createXml().release());

    juce::MemoryBlock state;
    instance->getStateInformation (state);
    xml->setAttribute ("state", state.toBase64Encoding());

    for (int i = 0; i < numTargets; ++i)
    {
        auto* m = xml->createNewChildElement ("MACRO");
        m->setAttribute ("macro", targets[(size_t) i].macro);
        m->setAttribute ("param", targets[(size_t) i].paramIndex);
        m->setAttribute ("min", (double) targets[(size_t) i].min);
        m->setAttribute ("max", (double) targets[(size_t) i].max);
    }
    return xml;
}

void HostedSlot::process (juce::AudioBuffer<float>& buffer, int numChannels, bool enabled, const float* macros) noexcept
{
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || instance == nullptr)
        return;   // slot vacío o cambiando de plugin: la señal pasa intacta

    // Macros -> parámetros del plugin alojado (solo si cambian, para no saturar al plugin).
    if (macros != nullptr && numTargets > 0)
    {
        const auto& params = instance->getParameters();
        for (int i = 0; i < numTargets; ++i)
        {
            const auto& t = targets[(size_t) i];
            if (! juce::isPositiveAndBelow (t.paramIndex, params.size()) || ! juce::isPositiveAndBelow (t.macro, 8))
                continue;
            const float v = juce::jlimit (0.0f, 1.0f, t.min + macros[t.macro] * (t.max - t.min));
            if (std::abs (v - lastApplied[(size_t) i]) > 1.0e-4f)
            {
                params[t.paramIndex]->setValue (v);
                lastApplied[(size_t) i] = v;
            }
        }
    }

    const int n = buffer.getNumSamples();
    numChannels = juce::jmin (numChannels, buffer.getNumChannels(), 2);
    if (n <= 0 || n > maxBlock || numChannels <= 0)
        return;

    // Copia seca retardada (= latencia del plugin): ruta del slot apagado y del fundido.
    const int lat = latency.load();
    for (int ch = 0; ch < numChannels; ++ch)
        dry.copyFrom (ch, 0, buffer, ch, 0, n);
    dryDelay.process (dry.getArrayOfWritePointers(), numChannels, n, lat);

    if (! enabled && ! wasEnabled)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.copyFrom (ch, 0, dry, ch, 0, n);
        return;
    }

    // Procesado por el plugin alojado, adaptando el número de canales.
    const int pin  = instance->getTotalNumInputChannels();
    const int pout = instance->getTotalNumOutputChannels();
    const int wch  = juce::jmin (work.getNumChannels(), juce::jmax (pin, pout, 1));

    for (int ch = 0; ch < wch; ++ch)
    {
        if (ch < pin)
            work.copyFrom (ch, 0, buffer, juce::jmin (ch, numChannels - 1), 0, n);
        else
            work.clear (ch, 0, n);
    }

    juce::AudioBuffer<float> view (work.getArrayOfWritePointers(), wch, n);
    instance->processBlock (view, midi);
    midi.clear();

    for (int ch = 0; ch < numChannels; ++ch)
    {
        if (pout > 0)
            buffer.copyFrom (ch, 0, work, juce::jmin (ch, pout - 1), 0, n);
        else
            buffer.copyFrom (ch, 0, dry, ch, 0, n);
    }

    // Fundido al encender/apagar el insert (sin clicks).
    if (enabled != wasEnabled)
    {
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const auto* d = dry.getReadPointer (ch);
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) (i + 1) / (float) n;
                const float w = enabled ? t : 1.0f - t;
                out[i] = d[i] + w * (out[i] - d[i]);
            }
        }
        wasEnabled = enabled;
    }
}

// -----------------------------------------------------------------------------
std::vector<AvailablePlugin> enumerateAudioUnitEffects (juce::AudioPluginFormatManager& fm,
                                                        const juce::String& excludeSuffix)
{
    std::vector<AvailablePlugin> result;

    for (auto* format : fm.getFormats())
    {
        if (format->getName() != "AudioUnit")
            continue;

        for (auto& id : format->searchPathsForPlugins ({}, true, true))
        {
            if (! id.contains ("Effects/"))                       continue;   // solo efectos
            if (excludeSuffix.isNotEmpty() && id.endsWith (excludeSuffix)) continue;   // no a sí mismo

            AvailablePlugin p;
            p.identifier = id;

            const auto full = auComponentFullName (id);           // "Fabricante: Nombre"
            if (full.containsChar (':'))
            {
                p.manufacturer = full.upToFirstOccurrenceOf (":", false, false).trim();
                p.name         = full.fromFirstOccurrenceOf (":", false, false).trim();
            }
            else
            {
                p.name = full.isNotEmpty() ? full : format->getNameOfPluginFromIdentifier (id);
                p.manufacturer = "Otros";
            }
            result.push_back (p);
        }
    }

    std::sort (result.begin(), result.end(), [] (const AvailablePlugin& a, const AvailablePlugin& b)
    {
        const int m = a.manufacturer.compareIgnoreCase (b.manufacturer);
        return m != 0 ? m < 0 : a.name.compareIgnoreCase (b.name) < 0;
    });
    return result;
}

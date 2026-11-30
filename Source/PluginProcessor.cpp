#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String fourCC (int code)
    {
        juce::String s;
        for (int shift = 24; shift >= 0; shift -= 8)
            s += (juce::juce_wchar) ((code >> shift) & 0xff);
        return s;
    }

    bool allFinite (const juce::AudioBuffer<float>& b, int numCh)
    {
        for (int ch = 0; ch < numCh; ++ch)
        {
            const auto r = juce::FloatVectorOperations::findMinAndMax (b.getReadPointer (ch), b.getNumSamples());
            if (! std::isfinite (r.getStart()) || ! std::isfinite (r.getEnd()))
                return false;
        }
        return true;
    }

    void crossfade (float* const* wet, const float* const* dry, int numCh, int n, bool fadeIn)
    {
        for (int ch = 0; ch < numCh; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) (i + 1) / (float) n;
                const float w = fadeIn ? t : 1.0f - t;
                wet[ch][i] = dry[ch][i] + w * (wet[ch][i] - dry[ch][i]);
            }
    }
}

// =============================================================================
ChannelStripProcessor::ChannelStripProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "PARAMETERS", createParameterLayout()),
      presets (apvts, undoManager),
      requestedOrder (pack (defaultChainOrder())),
      activeOrder (defaultChainOrder())
{
    auto get = [this] (const char* id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    raw.preOn = get (ID::preOn); raw.preGain = get (ID::preGain); raw.preHpf = get (ID::preHpf);
    raw.preLpf = get (ID::preLpf); raw.prePhase = get (ID::prePhase);

    raw.eqOn = get (ID::eqOn); raw.eqTarget = get (ID::eqTarget); raw.eqMode = get (ID::eqMode);
    raw.eqLfFreq = get (ID::eqLfFreq); raw.eqLfGain = get (ID::eqLfGain);
    raw.eqLmFreq = get (ID::eqLmFreq); raw.eqLmGain = get (ID::eqLmGain); raw.eqLmQ = get (ID::eqLmQ);
    raw.eqHmFreq = get (ID::eqHmFreq); raw.eqHmGain = get (ID::eqHmGain); raw.eqHmQ = get (ID::eqHmQ);
    raw.eqHfFreq = get (ID::eqHfFreq); raw.eqHfGain = get (ID::eqHfGain);
    raw.eqDynAttack = get (ID::eqDynAttack); raw.eqDynRelease = get (ID::eqDynRelease);
    for (int b = 0; b < 4; ++b)
        for (int k = 0; k < 3; ++k)
            raw.eqDyn[b][k] = get (ID::eqDyn[b][k]);

    raw.compOn = get (ID::compOn); raw.compThresh = get (ID::compThresh); raw.compRatio = get (ID::compRatio);
    raw.compAttack = get (ID::compAttack); raw.compRelease = get (ID::compRelease); raw.compKnee = get (ID::compKnee);
    raw.compMakeup = get (ID::compMakeup); raw.compMix = get (ID::compMix); raw.compScHpf = get (ID::compScHpf);
    raw.compDetect = get (ID::compDetect); raw.compScExt = get (ID::compScExt); raw.compScListen = get (ID::compScListen);
    raw.compTarget = get (ID::compTarget); raw.compModel = get (ID::compModel); raw.compAutoRel = get (ID::compAutoRel);

    raw.gateOn = get (ID::gateOn); raw.gateMode = get (ID::gateMode); raw.gateThresh = get (ID::gateThresh);
    raw.gateRange = get (ID::gateRange); raw.gateAttack = get (ID::gateAttack); raw.gateHold = get (ID::gateHold);
    raw.gateRelease = get (ID::gateRelease); raw.gateHyst = get (ID::gateHyst);
    raw.gateScHpf = get (ID::gateScHpf); raw.gateScLpf = get (ID::gateScLpf);

    raw.trOn = get (ID::trOn); raw.trAttack = get (ID::trAttack); raw.trSustain = get (ID::trSustain);
    raw.satOn = get (ID::satOn); raw.satDrive = get (ID::satDrive); raw.satType = get (ID::satType); raw.satMix = get (ID::satMix);
    raw.limOn = get (ID::limOn); raw.limInput = get (ID::limInput); raw.limCeiling = get (ID::limCeiling);
    raw.limRelease = get (ID::limRelease); raw.limTruePeak = get (ID::limTruePeak);

    raw.outGain = get (ID::outGain); raw.outWidth = get (ID::outWidth); raw.outBassMono = get (ID::outBassMono);
    raw.bypass = get (ID::bypass); raw.delta = get (ID::delta); raw.levelMatch = get (ID::levelMatch);
    raw.slotPreOn = get (ID::slotPreOn); raw.slotPostOn = get (ID::slotPostOn);
    for (int m = 0; m < 8; ++m) raw.macro[m] = get (ID::macro[m]);

    // Preferencias globales para instancias nuevas
    quality   = juce::jlimit (0, 3, settings->getInt (GlobalSettings::kQuality, 2));
    offlineHQ = settings->getBool (GlobalSettings::kOfflineHQ, true);

    juce::addDefaultFormatsToManager (formatManager);

    slots[0] = std::make_unique<HostedSlot> ("A");
    slots[1] = std::make_unique<HostedSlot> ("B");
    for (auto& s : slots)
    {
        s->onLatencyChanged = [this] { triggerAsyncUpdate(); };
        s->onLearned        = [this] { triggerAsyncUpdate(); };
    }

    for (int m = 0; m < 8; ++m)
        macroNames[(size_t) m] = "M" + juce::String (m + 1);

    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.addParameterListener (rp->paramID, this);

    InstanceRegistry::get().add (this);
}

ChannelStripProcessor::~ChannelStripProcessor()
{
    InstanceRegistry::get().remove (this);
    cancelPendingUpdate();
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.removeParameterListener (rp->paramID, this);
    for (int i = 0; i < kNumSlots; ++i)
        clearSlot (i);
}

// =============================================================================
//  Configuración
// =============================================================================
bool ChannelStripProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void ChannelStripProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    preparedBlockSize = juce::jmax (1, samplesPerBlock);
    const int numCh = juce::jlimit (1, 2, getMainBusNumOutputChannels());

    updateParameters();

    preamp.prepare (sampleRate);
    gate.prepare (sampleRate);
    transient.prepare (sampleRate);
    equalizer.prepare (sampleRate);
    compressor.prepare (sampleRate);
    limiter.prepare (sampleRate);
    bassMono.prepare (sampleRate);
    width.prepare (sampleRate);
    inputLevel.prepare (sampleRate);
    outputLevel.prepare (sampleRate);
    loudness.prepare (sampleRate);
    inputLoudness.prepare (sampleRate);
    correlation.prepare (sampleRate);
    loadMeasurer.reset (sampleRate, preparedBlockSize);

    // Sobremuestreo 2x/4x/8x con latencia entera; la menor se rellena hasta la mayor.
    osLatency[0] = 0;
    osMaxLatency = 0;
    for (int i = 0; i < 3; ++i)
    {
        oversamplers[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) 2, (size_t) (i + 1), juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[(size_t) i]->initProcessing ((size_t) preparedBlockSize);
        osLatency[(size_t) i + 1] = juce::roundToInt (oversamplers[(size_t) i]->getLatencyInSamples());
        osMaxLatency = juce::jmax (osMaxLatency, osLatency[(size_t) i + 1]);
    }
    for (int i = 0; i < 4; ++i)
        saturators[(size_t) i].prepare (sampleRate * (1 << i));
    osPad.prepare (osMaxLatency + 1, 2);
    lastFactor = -1;

    scratch.setSize (2, preparedBlockSize);
    scratchOs.setSize (2, preparedBlockSize * 8);
    dryBuffer.setSize (2, preparedBlockSize);
    bypassDelay.prepare (kMaxLatency, 2);

    for (auto& s : slots)
        s->prepare (sampleRate, preparedBlockSize, numCh);

    preSwitch.wasOn  = raw.preOn->load()  > 0.5f;
    gateSwitch.wasOn = raw.gateOn->load() > 0.5f;
    trSwitch.wasOn   = raw.trOn->load()   > 0.5f;
    eqSwitch.wasOn   = raw.eqOn->load()   > 0.5f;
    compSwitch.wasOn = raw.compOn->load() > 0.5f;
    satSwitch.wasOn  = raw.satOn->load()  > 0.5f;
    wasBypassed      = raw.bypass->load() > 0.5f;
    lastEqTarget     = (int) raw.eqTarget->load();
    lastCompTarget   = (int) raw.compTarget->load();

    activePacked = requestedOrder.load();
    activeOrder = unpack (activePacked);
    orderFade = 0;

    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (raw.outGain->load()));
    deltaMix.reset (sampleRate, 0.03);
    deltaMix.setCurrentAndTargetValue (raw.delta->load() > 0.5f ? 1.0f : 0.0f);
    bypassMatchGain.reset (sampleRate, 0.05);
    bypassMatchGain.setCurrentAndTargetValue (1.0f);

    updateLatency();
}

void ChannelStripProcessor::releaseResources()
{
    for (auto& s : slots)
        s->release();
}

double ChannelStripProcessor::getTailLengthSeconds() const
{
    double tail = 0.0;
    for (auto& s : slots)
        if (auto* p = s->getInstance())
            tail = juce::jmax (tail, p->getTailLengthSeconds());
    return tail;
}

void ChannelStripProcessor::updateLatency()
{
    int total = osMaxLatency + limiter.getLatencySamples();
    for (auto& s : slots)
        total += s->getLatencySamples();
    total = juce::jmin (total, kMaxLatency - 1);

    totalLatency = total;
    if (total != getLatencySamples())
        setLatencySamples (total);
}

void ChannelStripProcessor::handleAsyncUpdate()
{
    std::unique_ptr<juce::XmlElement> inserts;
    {
        const juce::ScopedLock sl (pendingLock);
        inserts = std::move (pendingInserts);
    }
    if (inserts != nullptr)
        restoreSlots (*inserts);

    // Macros que acaban de aprender un parámetro del plugin alojado
    for (int s = 0; s < kNumSlots; ++s)
    {
        int macro = -1, param = -1;
        if (slots[(size_t) s]->takeLearnedParameter (macro, param))
        {
            slots[(size_t) s]->addTarget ({ macro, param, 0.0f, 1.0f });
            if (onMacroLearned) onMacroLearned (s, macro, param);
        }
    }

    updateLatency();
}

// =============================================================================
//  Parámetros
// =============================================================================
void ChannelStripProcessor::updateParameters()
{
    cs::Preamp::Params pp;
    pp.gainDb = raw.preGain->load();
    pp.hpfHz  = raw.preHpf->load();
    pp.lpfHz  = raw.preLpf->load();
    pp.invert = raw.prePhase->load() > 0.5f;
    preamp.setParams (pp);

    cs::Gate::Params gp;
    gp.expander = raw.gateMode->load() > 0.5f;
    gp.thresholdDb = raw.gateThresh->load(); gp.rangeDb = raw.gateRange->load();
    gp.attackMs = raw.gateAttack->load(); gp.holdMs = raw.gateHold->load(); gp.releaseMs = raw.gateRelease->load();
    gp.hysteresisDb = raw.gateHyst->load(); gp.scHpfHz = raw.gateScHpf->load(); gp.scLpfHz = raw.gateScLpf->load();
    gate.setParams (gp);

    transient.setParams ({ raw.trAttack->load() * 0.01f, raw.trSustain->load() * 0.01f });

    cs::Equalizer::Params ep;
    ep.mode = juce::jlimit (0, 2, (int) raw.eqMode->load());
    ep.dynAttackMs = raw.eqDynAttack->load();
    ep.dynReleaseMs = raw.eqDynRelease->load();
    const float freqs[4] = { raw.eqLfFreq->load(), raw.eqLmFreq->load(), raw.eqHmFreq->load(), raw.eqHfFreq->load() };
    const float gains[4] = { raw.eqLfGain->load(), raw.eqLmGain->load(), raw.eqHmGain->load(), raw.eqHfGain->load() };
    const float qs[4]    = { cs::Equalizer::kShelfQ, raw.eqLmQ->load(), raw.eqHmQ->load(), cs::Equalizer::kShelfQ };
    for (int b = 0; b < 4; ++b)
    {
        auto& band = ep.bands[(size_t) b];
        band.freq = freqs[b]; band.gainDb = gains[b]; band.q = qs[b];
        band.dynOn = raw.eqDyn[b][0]->load() > 0.5f;
        band.dynThresholdDb = raw.eqDyn[b][1]->load();
        band.dynRangeDb = raw.eqDyn[b][2]->load();
    }
    equalizer.setParams (ep);

    cs::Compressor::Params cp;
    cp.thresholdDb = raw.compThresh->load();
    cp.ratio       = raw.compRatio->load() >= 19.95f ? 1000.0f : raw.compRatio->load();
    cp.attackMs    = raw.compAttack->load();
    cp.releaseMs   = raw.compRelease->load();
    cp.kneeDb      = raw.compKnee->load();
    cp.makeupDb    = raw.compMakeup->load();
    cp.mix         = raw.compMix->load() * 0.01f;
    cp.scHpfHz     = raw.compScHpf->load();
    cp.rms         = raw.compDetect->load() > 0.5f;
    cp.listen      = raw.compScListen->load() > 0.5f;
    cp.model       = juce::jlimit (0, 2, (int) raw.compModel->load());
    cp.autoRelease = raw.compAutoRel->load() > 0.5f;
    compressor.setParams (cp);

    cs::Saturator::Params sp;
    sp.driveDb = raw.satDrive->load();
    sp.type    = (cs::Saturator::Type) juce::jlimit (0, 2, (int) raw.satType->load());
    sp.mix     = raw.satMix->load() * 0.01f;
    for (auto& s : saturators) s.setParams (sp);

    cs::Limiter::Params lp;
    const bool limOn = raw.limOn->load() > 0.5f;
    lp.inputDb   = limOn ? raw.limInput->load() : 0.0f;
    lp.ceilingDb = limOn ? raw.limCeiling->load() : 60.0f;    // apagado: techo inalcanzable (solo retardo)
    lp.releaseMs = raw.limRelease->load();
    lp.truePeak  = raw.limTruePeak->load() > 0.5f;
    limiter.setParams (lp);

    bassMono.setFrequency (raw.outBassMono->load());
    width.setWidth (raw.outWidth->load() * 0.01f);
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (raw.outGain->load()));
    deltaMix.setTargetValue (raw.delta->load() > 0.5f ? 1.0f : 0.0f);

    for (int m = 0; m < 8; ++m)
        macroValues[m] = raw.macro[m]->load() * 0.01f;
}

void ChannelStripProcessor::parameterChanged (const juce::String& id, float)
{
    // Grupos enlazados: solo cambios hechos por el usuario en la interfaz.
    if (applyingLinked || linkGroup.load() <= 0 || isExcludedFromPresets (id))
        return;
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;
    if (auto* p = apvts.getParameter (id))
        InstanceRegistry::get().propagate (this, id, p->getValue(), isGainParameter (id));
}

void ChannelStripProcessor::applyLinkedParameter (const juce::String& id, float value01)
{
    if (auto* p = apvts.getParameter (id))
    {
        const juce::ScopedValueSetter<bool> svs (applyingLinked, true);
        if (std::abs (p->getValue() - value01) > 1.0e-6f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (value01);
            p->endChangeGesture();
        }
    }
}

void ChannelStripProcessor::updateTrackProperties (const TrackProperties& props)
{
    const juce::ScopedLock sl (nameLock);
    trackName = props.name.value_or (juce::String());
}

juce::String ChannelStripProcessor::getInstanceName() const
{
    const juce::ScopedLock sl (nameLock);
    return trackName.isNotEmpty() ? trackName : "Channel Strip #" + juce::String (instanceNumber);
}

juce::String ChannelStripProcessor::getMacroName (int m) const
{
    return juce::isPositiveAndBelow (m, 8) ? macroNames[(size_t) m] : juce::String();
}

void ChannelStripProcessor::setMacroName (int m, const juce::String& name)
{
    if (juce::isPositiveAndBelow (m, 8))
        macroNames[(size_t) m] = name.trim().isEmpty() ? "M" + juce::String (m + 1) : name.trim().substring (0, 12);
}

void ChannelStripProcessor::resetDsp()
{
    preamp.reset(); gate.reset(); transient.reset(); equalizer.reset(); compressor.reset();
    for (auto& s : saturators) s.reset();
    for (auto& o : oversamplers) if (o) o->reset();
    limiter.reset(); bassMono.reset(); osPad.reset();
    bypassDelay.reset();
}

// =============================================================================
//  Cadena y calidad
// =============================================================================
uint32_t ChannelStripProcessor::pack (const ChainOrder& o) noexcept
{
    uint32_t v = 0;
    for (int i = 0; i < Module::count; ++i) v |= (uint32_t) (o[(size_t) i] & 0xf) << (4 * i);
    return v;
}

ChainOrder ChannelStripProcessor::unpack (uint32_t v) noexcept
{
    ChainOrder o {};
    for (int i = 0; i < Module::count; ++i) o[(size_t) i] = (int) ((v >> (4 * i)) & 0xf);
    return o;
}

bool ChannelStripProcessor::isValidOrder (const ChainOrder& o) noexcept
{
    std::array<bool, Module::count> seen {};
    for (int m : o)
    {
        if (m < 0 || m >= Module::count || seen[(size_t) m]) return false;
        seen[(size_t) m] = true;
    }
    return true;
}

void ChannelStripProcessor::setChainOrder (const ChainOrder& o)
{
    if (isValidOrder (o))
        requestedOrder = pack (o);
}

void ChannelStripProcessor::setQuality (int q)
{
    quality = juce::jlimit (0, 3, q);
}

// =============================================================================
//  Ganancia automática
// =============================================================================
void ChannelStripProcessor::startAutoGain()
{
    autoGainState = 0;
    agSum = 0.0; agCount = 0; agSamples = 0;   // el hilo de audio no los toca con estado 0
    autoGainState = 1;
}

int ChannelStripProcessor::pollAutoGain()
{
    const int s = autoGainState.load();
    if (s == 2)
    {
        autoGainState = 0;
        const float target = juce::jlimit (-24.0f, 24.0f, -18.0f - autoGainResultDb.load());
        undoManager.beginNewTransaction ("Auto Gain");
        if (auto* p = apvts.getParameter (ID::preGain))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (target));
            p->endChangeGesture();
        }
        return 1;
    }
    if (s == 3) { autoGainState = 0; return -1; }
    return 0;
}

// =============================================================================
//  Procesado
// =============================================================================
template <typename ProcessFn, typename ResetFn>
void ChannelStripProcessor::processSection (bool on, SectionSwitch& state, float* const* data, int numCh, int numSamples,
                                            juce::AudioBuffer<float>& scr, ProcessFn&& process, ResetFn&& resetFn)
{
    if (! on && ! state.wasOn)
        return;

    if (on && state.wasOn)
    {
        process (data, numCh, numSamples);
        return;
    }

    if (on) resetFn();

    const bool canFade = numSamples <= scr.getNumSamples() && numCh <= scr.getNumChannels();
    if (canFade)
        for (int ch = 0; ch < numCh; ++ch)
            scr.copyFrom (ch, 0, data[ch], numSamples);

    process (data, numCh, numSamples);

    if (canFade)
        crossfade (data, scr.getArrayOfReadPointers(), numCh, numSamples, on);

    state.wasOn = on;
}

void ChannelStripProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    juce::AudioProcessLoadMeasurer::ScopedTimer loadTimer (loadMeasurer, n);

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    if (n == 0 || preparedBlockSize == 0)
        return;

    auto main = getBusBuffer (buffer, false, 0);
    const int numCh = juce::jmin (2, main.getNumChannels());
    if (numCh == 0)
        return;

    // Sidechain (bus 1 de entrada): para el compresor y para capturar la referencia del Match EQ.
    const float* keyPtrs[2] {};
    int keyCh = 0;
    if (getBusCount (true) > 1)
        if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0)
        {
            auto sc = getBusBuffer (buffer, true, 1);
            keyCh = juce::jmin (2, sc.getNumChannels());
            for (int ch = 0; ch < keyCh; ++ch)
                keyPtrs[ch] = sc.getReadPointer (ch);
        }
    sidechainActive = keyCh > 0;
    const bool useExternal = raw.compScExt->load() > 0.5f && keyCh > 0;

    updateParameters();

    // Calidad del sobremuestreo para este bloque (la latencia no cambia).
    const int factor = eco.load() ? 0 : ((isNonRealtime() && offlineHQ.load()) ? 3 : quality.load());
    if (factor != lastFactor)
    {
        if (factor > 0) oversamplers[(size_t) factor - 1]->reset();
        saturators[(size_t) factor].reset();
        lastFactor = factor;
    }
    activeFactor = factor;

    for (int start = 0; start < n; start += preparedBlockSize)
    {
        const int len = juce::jmin (preparedBlockSize, n - start);
        juce::AudioBuffer<float> chunk (main.getArrayOfWritePointers(), numCh, start, len);

        const float* keyChunk[2] {};
        for (int ch = 0; ch < keyCh; ++ch)
            keyChunk[ch] = keyPtrs[ch] + start;

        processChunk (chunk, keyCh > 0 ? keyChunk : nullptr, keyCh, useExternal);
    }
}

void ChannelStripProcessor::processChunk (juce::AudioBuffer<float>& chunk, const float* const* rawKey, int rawKeyCh,
                                          bool useExternalKey)
{
    const int n = chunk.getNumSamples();
    const int numCh = chunk.getNumChannels();
    float* const* data = chunk.getArrayOfWritePointers();
    const bool lightweight = eco.load();

    inputLevel.process (data, numCh, n);
    inputLoudness.process (data, numCh, n);

    auto pushMono = [&] (auto& fifo, const float* const* src, int chans)
    {
        float mono[256];
        for (int s = 0; s < n; s += 256)
        {
            const int len = juce::jmin (256, n - s);
            for (int i = 0; i < len; ++i)
                mono[i] = chans > 1 ? 0.5f * (src[0][s + i] + src[1][s + i]) : src[0][s + i];
            fifo.push (mono, len);
        }
    };

    if (analyzerEnabled.load() && ! lightweight)
        pushMono (analyzerPreFifo, data, numCh);

    if (matchCapture.load())
    {
        pushMono (matchInFifo, data, numCh);
        if (rawKey != nullptr) pushMono (matchRefFifo, rawKey, rawKeyCh);
    }

    // Ganancia automática: mide la entrada (antes del preamp) ignorando silencios.
    if (autoGainState.load() == 1)
    {
        double ms = 0.0;
        for (int ch = 0; ch < numCh; ++ch)
            for (int i = 0; i < n; ++i) ms += (double) data[ch][i] * data[ch][i];
        ms /= (double) (n * numCh);
        agSamples += n;
        if (ms > 1.0e-6)   // > -60 dBFS RMS
        {
            agSum += ms * n; agCount += n;
        }
        const double sr = currentSampleRate.load();
        if ((double) agCount >= 3.0 * sr)
        {
            autoGainResultDb = (float) (10.0 * std::log10 (agSum / (double) agCount));
            autoGainState = 2;
        }
        else if ((double) agSamples >= 12.0 * sr)
            autoGainState = 3;
    }

    // Ruta seca retardada exactamente la latencia total (bypass, delta).
    for (int ch = 0; ch < numCh; ++ch)
        dryBuffer.copyFrom (ch, 0, chunk, ch, 0, n);
    bypassDelay.process (dryBuffer.getArrayOfWritePointers(), numCh, n, totalLatency.load());

    const bool bypassed = raw.bypass->load() > 0.5f;

    // Level Match: al activar el bypass se mide la diferencia de loudness procesado/original;
    // mientras LEVEL MATCH esté encendido, la señal seca suena al mismo volumen que la procesada.
    if (bypassed && ! wasBypassed)
    {
        bypassFrozenGain = 1.0f;
        const float in = inputLoudness.getShortTerm(), out = loudness.getShortTerm();
        if (in > -70.0f && out > -70.0f)
            bypassFrozenGain = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, out - in));
    }
    bypassMatchGain.setTargetValue (bypassed && raw.levelMatch->load() > 0.5f ? bypassFrozenGain : 1.0f);

    if (bypassMatchGain.isSmoothing() || std::abs (bypassMatchGain.getCurrentValue() - 1.0f) > 1.0e-4f)
    {
        juce::AudioBuffer<float> dryView (dryBuffer.getArrayOfWritePointers(), numCh, n);
        bypassMatchGain.applyGain (dryView, n);
    }

    if (bypassed && wasBypassed)
    {
        for (int ch = 0; ch < numCh; ++ch)
            chunk.copyFrom (ch, 0, dryBuffer, ch, 0, n);
    }
    else
    {
        const float* const* key = useExternalKey ? rawKey : nullptr;
        runChain (data, numCh, n, key, useExternalKey ? rawKeyCh : 0);

        // Delta: escuchar solo lo que el plugin cambia (procesado − seco alineado).
        if (deltaMix.isSmoothing() || deltaMix.getTargetValue() > 0.5f)
            for (int i = 0; i < n; ++i)
            {
                const float d = deltaMix.getNextValue();
                for (int ch = 0; ch < numCh; ++ch)
                    data[ch][i] -= d * dryBuffer.getSample (ch, i);
            }

        if (bypassed != wasBypassed)
        {
            crossfade (data, dryBuffer.getArrayOfReadPointers(), numCh, n, ! bypassed);
            wasBypassed = bypassed;
        }
    }

    // Red de seguridad: NaN/Inf (por ejemplo, de un plugin alojado) -> silencio y reinicio.
    if (! allFinite (chunk, numCh))
    {
        chunk.clear();
        resetDsp();
    }

    outputLevel.process (data, numCh, n);
    loudness.process (data, numCh, n);
    if (numCh == 2) correlation.process (data[0], data[1], n);
    else            correlation.process (data[0], data[0], n);

    if (analyzerEnabled.load() && ! lightweight)
        pushMono (analyzerFifo, data, numCh);

    lastGrForDisplay = juce::jmin (compressor.getLastGainReductionDb(), limiter.getLastGainReductionDb());
}

void ChannelStripProcessor::runModule (int module, float* const* data, int numCh, int n,
                                       const float* const* key, int keyChannels)
{
    auto proc = [] (auto& dsp) { return [&dsp] (float* const* d, int c, int s) { dsp.process (d, c, s); }; };

    auto inTarget = [] (int target, auto&& fn)
    {
        return [target, fn] (float* const* d, int c, int s) mutable
        {
            if (target == 0 || c < 2) { fn (d, c, s); return; }
            cs::MidSide::encode (d[0], d[1], s);
            float* one[1] = { d[target == 1 ? 0 : 1] };
            fn (one, 1, s);
            cs::MidSide::decode (d[0], d[1], s);
        };
    };

    switch (module)
    {
        case Module::Gate:
            processSection (raw.gateOn->load() > 0.5f, gateSwitch, data, numCh, n, scratch, proc (gate), [this] { gate.reset(); });
            break;

        case Module::Transient:
            processSection (raw.trOn->load() > 0.5f, trSwitch, data, numCh, n, scratch, proc (transient), [this] { transient.reset(); });
            break;

        case Module::Eq:
        {
            const int target = (int) raw.eqTarget->load();
            if (target != lastEqTarget) { equalizer.reset(); lastEqTarget = target; }
            processSection (raw.eqOn->load() > 0.5f, eqSwitch, data, numCh, n, scratch,
                            inTarget (target, proc (equalizer)), [this] { equalizer.reset(); });
            break;
        }

        case Module::Comp:
        {
            const int target = (int) raw.compTarget->load();
            if (target != lastCompTarget) { compressor.reset(); lastCompTarget = target; }
            const bool on = raw.compOn->load() > 0.5f;
            auto compFn = [this, key, keyChannels] (float* const* d, int c, int s) { compressor.process (d, c, s, key, keyChannels); };
            processSection (on, compSwitch, data, numCh, n, scratch, inTarget (target, compFn), [this] { compressor.reset(); });

            const float gr = on ? compressor.getLastGainReductionDb() : 0.0f;
            float prev = meterGr.load();
            while (gr < prev && ! meterGr.compare_exchange_weak (prev, gr)) {}
            meterCompLevel = on ? compressor.getLastDetectorLevelDb() : -120.0f;
            break;
        }

        case Module::Sat:
        {
            const int f = activeFactor.load();
            const bool on = raw.satOn->load() > 0.5f;
            auto& sat = saturators[(size_t) f];

            if (f == 0)
            {
                processSection (on, satSwitch, data, numCh, n, scratch, proc (sat), [&sat] { sat.reset(); });
            }
            else
            {
                juce::dsp::AudioBlock<float> block (data, (size_t) numCh, (size_t) n);
                auto& os = *oversamplers[(size_t) f - 1];
                auto osBlock = os.processSamplesUp (block);
                float* osPtrs[2] {};
                for (int ch = 0; ch < numCh; ++ch) osPtrs[ch] = osBlock.getChannelPointer ((size_t) ch);
                processSection (on, satSwitch, osPtrs, numCh, (int) osBlock.getNumSamples(), scratchOs, proc (sat), [&sat] { sat.reset(); });
                os.processSamplesDown (block);
            }
            // Relleno para que todas las calidades tengan la misma latencia.
            osPad.process (data, numCh, n, osMaxLatency - osLatency[(size_t) f]);
            break;
        }

        case Module::InsertA:
        case Module::InsertB:
        {
            const int s = module == Module::InsertA ? 0 : 1;
            juce::AudioBuffer<float> view (data, numCh, n);
            slots[(size_t) s]->process (view, numCh, (s == 0 ? raw.slotPreOn : raw.slotPostOn)->load() > 0.5f, macroValues);
            break;
        }

        default: break;
    }
}

void ChannelStripProcessor::runChain (float* const* data, int numCh, int n, const float* const* key, int keyChannels)
{
    auto proc = [] (auto& dsp) { return [&dsp] (float* const* d, int c, int s) { dsp.process (d, c, s); }; };

    // 1) Preamp (siempre primero)
    processSection (raw.preOn->load() > 0.5f, preSwitch, data, numCh, n, scratch, proc (preamp), [this] { preamp.reset(); });

    // 2) Cambio de orden: fundido de salida con el orden viejo, luego entrada con el nuevo.
    const uint32_t requested = requestedOrder.load();
    bool fadeOut = false, fadeIn = false;
    if (orderFade == 1)
    {
        activePacked = requested;
        activeOrder = unpack (activePacked);
        orderFade = 0;
        fadeIn = true;
    }
    else if (requested != activePacked)
    {
        orderFade = 1;
        fadeOut = true;
    }

    // 3) Módulos en el orden elegido
    for (int m : activeOrder)
        runModule (m, data, numCh, n, key, keyChannels);

    // 4) Limitador (siempre en la ruta: apagado = solo retardo, la latencia no cambia)
    limiter.process (data, numCh, n);

    // 5) Bass Mono, anchura y salida
    if (numCh == 2)
    {
        bassMono.process (data[0], data[1], n);
        width.process (data[0], data[1], n);
    }
    juce::AudioBuffer<float> view (data, numCh, n);
    outputGain.applyGain (view, n);

    if (fadeOut || fadeIn)
        for (int ch = 0; ch < numCh; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) (i + 1) / (float) n;
                data[ch][i] *= fadeIn ? t : 1.0f - t;
            }
}

// =============================================================================
//  Inserts
// =============================================================================
const std::vector<AvailablePlugin>& ChannelStripProcessor::getAvailableAudioUnits (bool forceRescan)
{
    if (! auCacheValid || forceRescan)
    {
        const auto self = "," + fourCC (JucePlugin_PluginCode) + "," + fourCC (JucePlugin_ManufacturerCode);
        auCache = enumerateAudioUnitEffects (formatManager, self);
        auCacheValid = true;
    }
    return auCache;
}

juce::String ChannelStripProcessor::loadPluginIntoSlot (int slot, const juce::String& fileOrIdentifier)
{
    for (auto* format : formatManager.getFormats())
    {
        if (! format->fileMightContainThisPluginType (fileOrIdentifier))
            continue;

        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile (found, fileOrIdentifier);

        for (auto* d : found)
            if (! d->isInstrument)
                return loadPluginIntoSlot (slot, *d);
        if (! found.isEmpty())
            return loadPluginIntoSlot (slot, *found.getFirst());
    }
    return "No se pudo abrir el plugin: " + fileOrIdentifier;
}

juce::String ChannelStripProcessor::loadPluginIntoSlot (int slot, const juce::PluginDescription& desc,
                                                       const juce::MemoryBlock* stateToRestore)
{
    if (! juce::isPositiveAndBelow (slot, kNumSlots))
        return "Slot inexistente";

    const double sr = currentSampleRate.load() > 0.0 ? currentSampleRate.load() : 44100.0;
    const int bs = preparedBlockSize > 0 ? preparedBlockSize : 512;

    juce::String error;
    auto instance = formatManager.createPluginInstance (desc, sr, bs, error);
    if (instance == nullptr)
        return error.isNotEmpty() ? error : juce::String ("No se pudo crear la instancia de ") + desc.name;

    if (stateToRestore != nullptr && stateToRestore->getSize() > 0)
        instance->setStateInformation (stateToRestore->getData(), (int) stateToRestore->getSize());

    swapSlotInstance (slot, std::move (instance), desc);
    return {};
}

void ChannelStripProcessor::clearSlot (int slot)
{
    if (juce::isPositiveAndBelow (slot, kNumSlots) && slots[(size_t) slot] != nullptr && slots[(size_t) slot]->hasPlugin())
        swapSlotInstance (slot, nullptr, {});
}

void ChannelStripProcessor::swapSlotInstance (int slot, std::unique_ptr<juce::AudioPluginInstance> inst,
                                              const juce::PluginDescription& desc)
{
    slotListeners.call ([slot] (SlotListener& l) { l.slotAboutToChange (slot); });
    auto old = slots[(size_t) slot]->setInstance (std::move (inst), desc);
    old.reset();
    slotListeners.call ([slot] (SlotListener& l) { l.slotChanged (slot); });
    updateLatency();
}

void ChannelStripProcessor::restoreSlots (const juce::XmlElement& inserts)
{
    for (int i = 0; i < kNumSlots; ++i)
    {
        const juce::XmlElement* found = nullptr;
        for (auto* child : inserts.getChildWithTagNameIterator ("SLOT"))
            if (child->getIntAttribute ("index", -1) == i)
                found = child;

        if (found == nullptr)
        {
            clearSlot (i);
            continue;
        }

        juce::PluginDescription desc;
        if (auto* d = found->getChildByName ("PLUGIN"); d != nullptr && desc.loadFromXml (*d))
        {
            juce::MemoryBlock state;
            state.fromBase64Encoding (found->getStringAttribute ("state"));
            if (loadPluginIntoSlot (i, desc, &state).isEmpty())
                for (auto* m : found->getChildWithTagNameIterator ("MACRO"))
                    slots[(size_t) i]->addTarget ({ m->getIntAttribute ("macro"), m->getIntAttribute ("param"),
                                                    (float) m->getDoubleAttribute ("min", 0.0), (float) m->getDoubleAttribute ("max", 1.0) });
        }
    }
}

// =============================================================================
//  Programas (presets de fábrica para el host)
// =============================================================================
int ChannelStripProcessor::getNumPrograms()
{
    return juce::jmax (1, (int) PresetManager::getFactoryPresets().size());
}

int ChannelStripProcessor::getCurrentProgram()
{
    return juce::jmax (0, presets.getCurrentFactoryIndex());
}

void ChannelStripProcessor::setCurrentProgram (int index)
{
    presets.loadFactoryPreset (index);
}

const juce::String ChannelStripProcessor::getProgramName (int index)
{
    const auto& all = PresetManager::getFactoryPresets();
    return juce::isPositiveAndBelow (index, (int) all.size()) ? all[(size_t) index].name : juce::String();
}

juce::AudioProcessorParameter* ChannelStripProcessor::getBypassParameter() const
{
    return apvts.getParameter (ID::bypass);
}

// =============================================================================
//  Estado de la sesión
// =============================================================================
void ChannelStripProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement root ("ChannelStripState");
    root.setAttribute ("version", 3);
    root.setAttribute ("uiScale", (double) uiScale.load());
    root.setAttribute ("analyzer", analyzerEnabled.load());
    root.setAttribute ("quality", quality.load());
    root.setAttribute ("offlineHQ", offlineHQ.load());
    root.setAttribute ("eco", eco.load());
    root.setAttribute ("linkGroup", linkGroup.load());
    root.setAttribute ("linkSkipGains", linkSkip.load());

    if (auto params = apvts.copyState().createXml())
        root.addChildElement (params.release());

    root.addChildElement (presets.createStateXml().release());

    auto* chain = root.createNewChildElement ("CHAIN");
    juce::StringArray order;
    for (int m : getChainOrder()) order.add (juce::String (m));
    chain->setAttribute ("order", order.joinIntoString (","));

    auto* macros = root.createNewChildElement ("MACROS");
    for (int m = 0; m < 8; ++m)
        macros->setAttribute ("name" + juce::String (m), macroNames[(size_t) m]);

    auto* inserts = root.createNewChildElement ("INSERTS");
    for (int i = 0; i < kNumSlots; ++i)
        if (auto slotXml = slots[(size_t) i]->createStateXml())
        {
            slotXml->setAttribute ("index", i);
            inserts->addChildElement (slotXml.release());
        }

    copyXmlToBinary (root, destData);
}

void ChannelStripProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const juce::XmlElement* params = nullptr;
    if (xml->hasTagName (apvts.state.getType()))      params = xml.get();           // v1
    else if (xml->hasTagName ("ChannelStripState"))   params = xml->getChildByName (apvts.state.getType());
    else return;

    if (params != nullptr)
    {
        apvts.replaceState (juce::ValueTree::fromXml (*params));

        // Migración: en v1/v2 el orden era un parámetro ("Comp → EQ" = 1).
        if (xml->getChildByName ("CHAIN") == nullptr)
        {
            auto order = defaultChainOrder();
            for (auto* p : params->getChildWithTagNameIterator ("PARAM"))
                if (p->getStringAttribute ("id") == ID::order && p->getDoubleAttribute ("value") > 0.5)
                    std::swap (order[2], order[3]);
            setChainOrder (order);
        }
    }

    if (! xml->hasTagName ("ChannelStripState"))
        return;

    uiScale = (float) juce::jlimit (0.0, 2.5, xml->getDoubleAttribute ("uiScale", 0.0));
    analyzerEnabled = xml->getBoolAttribute ("analyzer", true);
    if (xml->hasAttribute ("quality")) quality = juce::jlimit (0, 3, xml->getIntAttribute ("quality", 2));
    offlineHQ = xml->getBoolAttribute ("offlineHQ", offlineHQ.load());
    eco = xml->getBoolAttribute ("eco", false);
    linkGroup = juce::jlimit (0, 8, xml->getIntAttribute ("linkGroup", 0));
    linkSkip = xml->getBoolAttribute ("linkSkipGains", true);
    presets.restoreFromXml (xml->getChildByName ("PRESETS"));

    if (auto* chain = xml->getChildByName ("CHAIN"))
    {
        auto tokens = juce::StringArray::fromTokens (chain->getStringAttribute ("order"), ",", "");
        if (tokens.size() == Module::count)
        {
            ChainOrder o {};
            for (int i = 0; i < Module::count; ++i) o[(size_t) i] = tokens[i].getIntValue();
            setChainOrder (o);
        }
    }

    if (auto* macros = xml->getChildByName ("MACROS"))
        for (int m = 0; m < 8; ++m)
            setMacroName (m, macros->getStringAttribute ("name" + juce::String (m)));

    if (auto* inserts = xml->getChildByName ("INSERTS"))
    {
        if (juce::MessageManager::existsAndIsCurrentThread())
            restoreSlots (*inserts);
        else
        {
            const juce::ScopedLock sl (pendingLock);
            pendingInserts = std::make_unique<juce::XmlElement> (*inserts);
            triggerAsyncUpdate();
        }
    }
}

juce::AudioProcessorEditor* ChannelStripProcessor::createEditor()
{
    return new ChannelStripEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelStripProcessor();
}

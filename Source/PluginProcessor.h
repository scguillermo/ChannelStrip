// =============================================================================
//  PluginProcessor.h — el motor del plugin. Cadena de audio:
//
//   Entrada ─► Preamp ─► [ módulos en el orden elegido por el usuario:
//                          Puerta · Transient · EQ · Compresor · Saturador ·
//                          Insert A · Insert B ]
//          ─► Limitador ─► Bass Mono ─► Anchura ─► Salida
//
//   · Latencia constante: no cambia al activar módulos, cambiar la calidad del
//     sobremuestreo o el orden de la cadena.
//   · Bypass del host, Delta y Level Match usan la ruta seca alineada a la muestra.
//   · Bloques mayores que los preparados se procesan por trozos (bounce offline).
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "PresetManager.h"
#include "Settings.h"
#include "host/HostedSlot.h"
#include "host/InstanceRegistry.h"
#include "dsp/Preamp.h"
#include "dsp/Equalizer.h"
#include "dsp/Compressor.h"
#include "dsp/Saturator.h"
#include "dsp/Dynamics.h"
#include "dsp/Limiter.h"
#include "dsp/Loudness.h"
#include "dsp/Utility.h"

namespace Module
{
    enum : int { Gate = 0, Transient = 1, Eq = 2, Comp = 3, Sat = 4, InsertA = 5, InsertB = 6 };
    constexpr int count = 7;
}
using ChainOrder = std::array<int, Module::count>;

class ChannelStripProcessor : public juce::AudioProcessor,
                              public LinkedInstance,
                              private juce::AsyncUpdater,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    ChannelStripProcessor();
    ~ChannelStripProcessor() override;

    // --- AudioProcessor ------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return JucePlugin_Name; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;
    void updateTrackProperties (const TrackProperties&) override;

    // --- Estado compartido con la interfaz --------------------------------------
    juce::UndoManager undoManager { 30000, 80 };
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    SharedSettings settings;

    cs::LevelFollower inputLevel, outputLevel;
    cs::LoudnessMeter loudness, inputLoudness;
    cs::CorrelationMeter correlation;
    cs::SpscRing<16384> analyzerFifo, analyzerPreFifo;
    cs::SpscRing<65536> matchInFifo, matchRefFifo;
    std::atomic<bool>  matchCapture { false };
    std::atomic<float> meterGr { 0.0f };
    std::atomic<float> meterCompLevel { -120.0f };
    std::atomic<bool>  analyzerEnabled { true };
    std::atomic<float> uiScale { 0.0f };          // 0 = usar la preferencia global

    float getGateGainDb() const noexcept          { return gate.getLastGainDb(); }
    float getLimiterGrDb() const noexcept         { return limiter.getLastGainReductionDb(); }
    float getTransientActivityDb() const noexcept { return transient.getLastActivityDb(); }
    float getEqDynamicGainDb (int band) const noexcept { return equalizer.getDynamicGainDb (band); }
    double getCpuLoad() const noexcept            { return loadMeasurer.getLoadAsProportion(); }

    double getCurrentSampleRate() const noexcept  { return currentSampleRate.load(); }
    bool   isSidechainConnected() const noexcept  { return sidechainActive.load(); }
    int    getTotalLatency() const noexcept       { return totalLatency.load(); }

    // --- Cadena reordenable ----------------------------------------------------------
    static ChainOrder defaultChainOrder()         { return { Module::Gate, Module::InsertA, Module::Eq, Module::Comp,
                                                             Module::Transient, Module::Sat, Module::InsertB }; }
    ChainOrder getChainOrder() const noexcept     { return unpack (requestedOrder.load()); }
    void setChainOrder (const ChainOrder&);

    // --- Calidad, eco, CPU -------------------------------------------------------
    void setQuality (int q);                       // 0 = 1x, 1 = 2x, 2 = 4x, 3 = 8x
    int  getQuality() const noexcept              { return quality.load(); }
    void setOfflineHQ (bool b)                    { offlineHQ = b; }
    bool getOfflineHQ() const noexcept            { return offlineHQ.load(); }
    void setEcoMode (bool b)                      { eco = b; }
    bool getEcoMode() const noexcept              { return eco.load(); }
    int  getActiveOversampling() const noexcept   { return activeFactor.load(); }

    // --- Ganancia de entrada automática -------------------------------------------
    void startAutoGain();
    bool isAutoGainRunning() const noexcept       { return autoGainState.load() == 1; }
    // 0 = nada nuevo, 1 = terminado (ajustado), -1 = no hubo señal suficiente
    int  pollAutoGain();

    // --- Macros ------------------------------------------------------------------
    juce::String getMacroName (int m) const;
    void setMacroName (int m, const juce::String& name);

    // --- Grupos enlazados (LinkedInstance) --------------------------------------
    void setLinkGroup (int g)                     { linkGroup = juce::jlimit (0, 8, g); }
    int  getLinkGroup() const override            { return linkGroup.load(); }
    void setLinkSkipGains (bool b)                { linkSkip = b; }
    bool linkSkipsGains() const override          { return linkSkip.load(); }
    void applyLinkedParameter (const juce::String& id, float value01) override;
    juce::String getInstanceName() const override;
    float getDisplayGrDb() const override         { return lastGrForDisplay.load(); }
    float getDisplayLufs() const override         { return loudness.getShortTerm(); }
    bool  isInstanceBypassed() const override     { return raw.bypass->load() > 0.5f; }

    // --- Inserts (plugins alojados) -------------------------------------------
    static constexpr int kNumSlots = 2;
    HostedSlot& getSlot (int i) noexcept          { return *slots[(size_t) i]; }
    juce::AudioPluginFormatManager& getFormatManager() noexcept { return formatManager; }
    const std::vector<AvailablePlugin>& getAvailableAudioUnits (bool forceRescan = false);
    juce::String loadPluginIntoSlot (int slot, const juce::String& fileOrIdentifier);
    juce::String loadPluginIntoSlot (int slot, const juce::PluginDescription&, const juce::MemoryBlock* stateToRestore = nullptr);
    void clearSlot (int slot);

    struct SlotListener
    {
        virtual ~SlotListener() = default;
        virtual void slotAboutToChange (int slot) = 0;
        virtual void slotChanged (int slot) = 0;
    };
    void addSlotListener (SlotListener* l)    { slotListeners.add (l); }
    void removeSlotListener (SlotListener* l) { slotListeners.remove (l); }

    // Se llama desde el editor cuando un macro aprendió un parámetro.
    std::function<void (int slot, int macro, int paramIndex)> onMacroLearned;

private:
    void handleAsyncUpdate() override;
    void parameterChanged (const juce::String& id, float) override;
    void updateLatency();
    void updateParameters();
    void processChunk (juce::AudioBuffer<float>& chunk, const float* const* rawKey, int rawKeyCh, bool useExternalKey);
    void runChain (float* const* data, int numCh, int n, const float* const* key, int keyChannels);
    void runModule (int module, float* const* data, int numCh, int n, const float* const* key, int keyChannels);
    void resetDsp();
    void swapSlotInstance (int slot, std::unique_ptr<juce::AudioPluginInstance>, const juce::PluginDescription&);
    void restoreSlots (const juce::XmlElement& inserts);

    static uint32_t pack (const ChainOrder&) noexcept;
    static ChainOrder unpack (uint32_t) noexcept;
    static bool isValidOrder (const ChainOrder&) noexcept;

    struct SectionSwitch { bool wasOn = false; };
    template <typename ProcessFn, typename ResetFn>
    void processSection (bool on, SectionSwitch& state, float* const* data, int numCh, int numSamples,
                         juce::AudioBuffer<float>& scratch, ProcessFn&& process, ResetFn&& resetFn);

    struct RawParams
    {
        std::atomic<float> *preOn, *preGain, *preHpf, *preLpf, *prePhase;
        std::atomic<float> *eqOn, *eqLfFreq, *eqLfGain, *eqLmFreq, *eqLmGain, *eqLmQ,
                           *eqHmFreq, *eqHmGain, *eqHmQ, *eqHfFreq, *eqHfGain, *eqTarget, *eqMode,
                           *eqDynAttack, *eqDynRelease;
        std::atomic<float> *eqDyn[4][3];
        std::atomic<float> *compOn, *compThresh, *compRatio, *compAttack, *compRelease,
                           *compKnee, *compMakeup, *compMix, *compScHpf, *compDetect,
                           *compScExt, *compScListen, *compTarget, *compModel, *compAutoRel;
        std::atomic<float> *gateOn, *gateMode, *gateThresh, *gateRange, *gateAttack, *gateHold,
                           *gateRelease, *gateHyst, *gateScHpf, *gateScLpf;
        std::atomic<float> *trOn, *trAttack, *trSustain;
        std::atomic<float> *satOn, *satDrive, *satType, *satMix;
        std::atomic<float> *limOn, *limInput, *limCeiling, *limRelease, *limTruePeak;
        std::atomic<float> *outGain, *outWidth, *outBassMono, *bypass, *delta, *levelMatch;
        std::atomic<float> *slotPreOn, *slotPostOn;
        std::atomic<float> *macro[8];
    } raw {};

    // DSP
    cs::Preamp          preamp;
    cs::Gate            gate;
    cs::TransientShaper transient;
    cs::Equalizer       equalizer;
    cs::Compressor      compressor;
    std::array<cs::Saturator, 4> saturators;          // uno por frecuencia de trabajo (1x … 8x)
    cs::Limiter         limiter;
    cs::BassMono        bassMono;
    cs::StereoWidth     width;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;   // 2x, 4x, 8x
    std::array<int, 4> osLatency {};
    int osMaxLatency = 0;
    cs::DelayLine osPad;                               // iguala la latencia entre calidades

    SectionSwitch preSwitch, gateSwitch, trSwitch, eqSwitch, compSwitch, satSwitch;
    juce::AudioBuffer<float> scratch, scratchOs, dryBuffer;
    cs::DelayLine bypassDelay;
    bool wasBypassed = false;
    int lastEqTarget = 0, lastCompTarget = 0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outputGain;
    juce::SmoothedValue<float> deltaMix, bypassMatchGain;
    float bypassFrozenGain = 1.0f;
    float macroValues[8] {};

    // Cadena
    std::atomic<uint32_t> requestedOrder;
    ChainOrder activeOrder;
    uint32_t activePacked = 0;
    int orderFade = 0;                                 // 0 normal, 1 fundido de salida

    // Calidad
    std::atomic<int>  quality { 2 }, activeFactor { 2 };
    std::atomic<bool> offlineHQ { true }, eco { false };
    int lastFactor = -1;

    // Auto gain
    std::atomic<int> autoGainState { 0 };
    std::atomic<float> autoGainResultDb { 0.0f };
    double agSum = 0.0; long long agCount = 0, agSamples = 0;

    // Inserts
    juce::AudioPluginFormatManager formatManager;
    std::array<std::unique_ptr<HostedSlot>, kNumSlots> slots;
    juce::ListenerList<SlotListener> slotListeners;
    std::vector<AvailablePlugin> auCache;
    bool auCacheValid = false;
    juce::CriticalSection pendingLock;
    std::unique_ptr<juce::XmlElement> pendingInserts;

    // Varios
    std::array<juce::String, 8> macroNames;
    std::atomic<int>  linkGroup { 0 };
    std::atomic<bool> linkSkip { true };
    bool applyingLinked = false;
    juce::String trackName;
    mutable juce::CriticalSection nameLock;
    std::atomic<float> lastGrForDisplay { 0.0f };

    juce::AudioProcessLoadMeasurer loadMeasurer;
    int preparedBlockSize = 0;
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int>  totalLatency { 0 };
    std::atomic<bool> sidechainActive { false };

    static constexpr int kMaxLatency = 1 << 17;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStripProcessor)
};

// =============================================================================
//  HostedSlot.h — un "insert" que aloja un plugin de terceros (AU o VST3)
//  dentro del Channel Strip.
//
//  Seguridad de hilos:
//    · El hilo de audio solo intenta tomar el candado (try-lock). Si el hilo de
//      mensajes está cambiando el plugin en ese instante, el audio pasa sin
//      procesar durante ese bloque, pero nunca se bloquea.
//    · Las instancias viejas se destruyen siempre en el hilo de mensajes.
//    · Cuando el slot está apagado, la señal pasa por un retardo igual a la
//      latencia del plugin, así la latencia total del Channel Strip no cambia
//      al encender o apagar el insert.
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/Utility.h"

class HostedSlot : private juce::AudioProcessorListener
{
public:
    explicit HostedSlot (juce::String slotName) : name (std::move (slotName)) {}
    ~HostedSlot() override;

    const juce::String& getSlotName() const noexcept { return name; }

    // ---- Hilo de mensajes ----------------------------------------------------
    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void release();

    // Instala un plugin nuevo (o nullptr para vaciar). Devuelve el anterior para que
    // el llamador lo destruya cuando sea seguro (después de cerrar su ventana).
    std::unique_ptr<juce::AudioPluginInstance> setInstance (std::unique_ptr<juce::AudioPluginInstance>,
                                                            const juce::PluginDescription&);

    juce::AudioPluginInstance* getInstance() const noexcept   { return instance.get(); }
    bool hasPlugin() const noexcept                            { return hasInstance.load(); }
    juce::PluginDescription getDescription() const             { return description; }
    juce::String getPluginName() const                         { return hasPlugin() ? description.name : juce::String(); }
    int getLatencySamples() const noexcept                     { return latency.load(); }

    std::unique_ptr<juce::XmlElement> createStateXml() const;

    // Se invoca (desde cualquier hilo) cuando el plugin alojado cambia su latencia.
    std::function<void()> onLatencyChanged;

    // ---- Macros: asignaciones macro -> parámetro del plugin alojado --------------
    struct MacroTarget { int macro = -1; int paramIndex = -1; float min = 0.0f, max = 1.0f; };
    static constexpr int kMaxTargets = 32;

    void startLearning (int macro) noexcept     { learnMacro = macro; }
    void stopLearning() noexcept                { learnMacro = -1; }
    int  getLearningMacro() const noexcept      { return learnMacro.load(); }
    // Si el plugin alojado movió un parámetro durante el aprendizaje, lo devuelve (y lo consume).
    bool takeLearnedParameter (int& macro, int& paramIndex) noexcept;

    void addTarget (const MacroTarget&);        // hilo de mensajes
    void removeTargetsForMacro (int macro);
    void removeTarget (int macro, int paramIndex);
    void clearTargets();
    std::vector<MacroTarget> getTargets() const;
    juce::String getParameterName (int paramIndex) const;

    std::function<void()> onLearned;            // se invoca desde cualquier hilo

    // ---- Hilo de audio -----------------------------------------------------------
    // 'buffer' debe tener como máximo maxBlockSize muestras. 'macros' = 8 valores 0..1 (o nullptr).
    void process (juce::AudioBuffer<float>& buffer, int numChannels, bool enabled, const float* macros = nullptr) noexcept;

private:
    int configure (juce::AudioPluginInstance&) const;   // devuelve canales de trabajo necesarios
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override;
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;

    juce::String name;
    mutable juce::SpinLock lock;
    std::unique_ptr<juce::AudioPluginInstance> instance;
    juce::PluginDescription description;
    std::atomic<bool> hasInstance { false };
    std::atomic<int>  latency { 0 };

    std::array<MacroTarget, kMaxTargets> targets {};
    std::array<float, kMaxTargets> lastApplied {};
    int numTargets = 0;
    std::atomic<int> learnMacro { -1 }, learnedMacro { -1 }, learnedParam { -1 };

    juce::AudioBuffer<float> work, dry;
    juce::MidiBuffer midi;
    cs::DelayLine dryDelay;
    bool wasEnabled = true;

    double sampleRate = 0.0;
    int maxBlock = 0, channels = 2;

    static constexpr int kMaxCompensation = 1 << 16;   // ~1,4 s a 48 kHz

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostedSlot)
};

// -----------------------------------------------------------------------------
// Lista de Audio Units de efecto instalados (rápida: no instancia los plugins).
struct AvailablePlugin
{
    juce::String identifier;     // identificador que entiende JUCE
    juce::String name;
    juce::String manufacturer;
};

std::vector<AvailablePlugin> enumerateAudioUnitEffects (juce::AudioPluginFormatManager&,
                                                        const juce::String& excludeSubtypeAndManufacturer);

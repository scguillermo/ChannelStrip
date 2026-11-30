// =============================================================================
//  Parameters.h — IDs y definición de todos los parámetros automatizables.
//  Los IDs NO deben cambiar una vez publicado el plugin: las sesiones de los
//  usuarios guardan sus valores con estos nombres.
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Preamp.h"
#include "dsp/Compressor.h"
#include "dsp/Dynamics.h"
#include "dsp/Utility.h"

// Texto con acentos/símbolos: juce::String exige decodificar UTF-8 explícitamente.
inline juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

namespace ID
{
    // Preamp
    inline constexpr const char* preOn     = "pre_on";
    inline constexpr const char* preGain   = "pre_gain";
    inline constexpr const char* preHpf    = "pre_hpf";
    inline constexpr const char* preLpf    = "pre_lpf";
    inline constexpr const char* prePhase  = "pre_phase";

    // Ecualizador
    inline constexpr const char* eqOn      = "eq_on";
    inline constexpr const char* eqLfFreq  = "eq_lf_freq";
    inline constexpr const char* eqLfGain  = "eq_lf_gain";
    inline constexpr const char* eqLmFreq  = "eq_lm_freq";
    inline constexpr const char* eqLmGain  = "eq_lm_gain";
    inline constexpr const char* eqLmQ     = "eq_lm_q";
    inline constexpr const char* eqHmFreq  = "eq_hm_freq";
    inline constexpr const char* eqHmGain  = "eq_hm_gain";
    inline constexpr const char* eqHmQ     = "eq_hm_q";
    inline constexpr const char* eqHfFreq  = "eq_hf_freq";
    inline constexpr const char* eqHfGain  = "eq_hf_gain";
    inline constexpr const char* eqTarget  = "eq_target";       // Estéreo / Mid / Side
    inline constexpr const char* eqMode    = "eq_mode";         // Digital / Analógico / Proporcional
    inline constexpr const char* eqDynAttack  = "eq_dyn_att";
    inline constexpr const char* eqDynRelease = "eq_dyn_rel";
    // Dinámica por banda: [banda][0 = on, 1 = umbral, 2 = rango]
    inline constexpr const char* eqDyn[4][3] = { { "eq_lf_dyn", "eq_lf_dthr", "eq_lf_drange" },
                                                 { "eq_lm_dyn", "eq_lm_dthr", "eq_lm_drange" },
                                                 { "eq_hm_dyn", "eq_hm_dthr", "eq_hm_drange" },
                                                 { "eq_hf_dyn", "eq_hf_dthr", "eq_hf_drange" } };

    // Compresor
    inline constexpr const char* compOn      = "comp_on";
    inline constexpr const char* compThresh  = "comp_thresh";
    inline constexpr const char* compRatio   = "comp_ratio";
    inline constexpr const char* compAttack  = "comp_attack";
    inline constexpr const char* compRelease = "comp_release";
    inline constexpr const char* compKnee    = "comp_knee";
    inline constexpr const char* compMakeup  = "comp_makeup";
    inline constexpr const char* compMix     = "comp_mix";
    inline constexpr const char* compScHpf   = "comp_schpf";
    inline constexpr const char* compDetect  = "comp_detect";   // Peak / RMS
    inline constexpr const char* compScExt   = "comp_sc_ext";   // sidechain externo
    inline constexpr const char* compScListen= "comp_sc_listen";
    inline constexpr const char* compTarget  = "comp_target";   // Estéreo / Mid / Side
    inline constexpr const char* compModel   = "comp_model";    // Limpio / FET / Opto
    inline constexpr const char* compAutoRel = "comp_autorel";

    // Puerta / expansor
    inline constexpr const char* gateOn      = "gate_on";
    inline constexpr const char* gateMode    = "gate_mode";
    inline constexpr const char* gateThresh  = "gate_thresh";
    inline constexpr const char* gateRange   = "gate_range";
    inline constexpr const char* gateAttack  = "gate_attack";
    inline constexpr const char* gateHold    = "gate_hold";
    inline constexpr const char* gateRelease = "gate_release";
    inline constexpr const char* gateHyst    = "gate_hyst";
    inline constexpr const char* gateScHpf   = "gate_schpf";
    inline constexpr const char* gateScLpf   = "gate_sclpf";

    // Transient shaper
    inline constexpr const char* trOn        = "tr_on";
    inline constexpr const char* trAttack    = "tr_attack";
    inline constexpr const char* trSustain   = "tr_sustain";

    // Limitador
    inline constexpr const char* limOn       = "lim_on";
    inline constexpr const char* limInput    = "lim_input";
    inline constexpr const char* limCeiling  = "lim_ceiling";
    inline constexpr const char* limRelease  = "lim_release";
    inline constexpr const char* limTruePeak = "lim_tp";

    // Saturador
    inline constexpr const char* satOn     = "sat_on";
    inline constexpr const char* satDrive  = "sat_drive";
    inline constexpr const char* satType   = "sat_type";
    inline constexpr const char* satMix    = "sat_mix";

    // Global
    inline constexpr const char* outGain   = "out_gain";
    inline constexpr const char* outWidth  = "out_width";
    inline constexpr const char* outBassMono = "out_bassmono";
    inline constexpr const char* order     = "order";           // v1/v2 (ahora: cadena reordenable)
    inline constexpr const char* delta     = "delta";           // escuchar solo la diferencia
    inline constexpr const char* levelMatch = "level_match";    // bypass con nivel igualado
    inline constexpr const char* macro[8]  = { "macro_1", "macro_2", "macro_3", "macro_4",
                                               "macro_5", "macro_6", "macro_7", "macro_8" };
    inline constexpr const char* bypass    = "bypass";          // bypass del host (Logic)

    // Inserts (plugins alojados)
    inline constexpr const char* slotPreOn  = "slot_pre_on";
    inline constexpr const char* slotPostOn = "slot_post_on";
}

// Parámetros que NO forman parte de un preset (estado de la sesión, no del sonido).
inline bool isExcludedFromPresets (const juce::String& id)
{
    return id == ID::bypass || id == ID::slotPreOn || id == ID::slotPostOn
        || id == ID::delta || id == ID::levelMatch || id.startsWith ("macro_");
}

// Ganancias que se pueden excluir al enlazar instancias.
inline bool isGainParameter (const juce::String& id)
{
    return id == ID::preGain || id == ID::outGain || id == ID::limInput || id == ID::compMakeup;
}

inline juce::StringArray targetChoices()
{
    return { utf8 ("Est\xc3\xa9reo"), "Mid", "Side" };
}

namespace ParamFormat
{
    inline juce::String freq (float hz)
    {
        if (hz < 1000.0f) return juce::String (juce::roundToInt (hz)) + " Hz";
        return juce::String (hz / 1000.0f, hz < 10000.0f ? 2 : 1) + " kHz";
    }

    inline float parseFreq (const juce::String& text, float offValue)
    {
        auto t = text.trim().toLowerCase();
        if (t.startsWith ("off")) return offValue;
        const float v = t.getFloatValue();
        return t.containsChar ('k') ? v * 1000.0f : v;
    }

    inline juce::String db (float v)      { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }
    inline juce::String ms (float v)      { return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; }
    inline juce::String percent (float v) { return juce::String (juce::roundToInt (v)) + " %"; }
    inline juce::String ratio (float v)   { return v >= 19.95f ? utf8 ("\xe2\x88\x9e:1") : juce::String (v, 1) + ":1"; } // ∞:1
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using Float  = AudioParameterFloat;
    using Attr   = AudioParameterFloatAttributes;

    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto range = [] (float min, float max, float centre)
    {
        NormalisableRange<float> r (min, max);
        r.setSkewForCentre (centre);
        return r;
    };

    auto freqAttr = [] (float offAt = -1.0f)
    {
        return Attr()
            .withStringFromValueFunction ([offAt] (float v, int)
            {
                if (offAt > 0.0f && std::abs (v - offAt) < offAt * 0.001f) return String ("OFF");
                return ParamFormat::freq (v);
            })
            .withValueFromStringFunction ([offAt] (const String& t) { return ParamFormat::parseFreq (t, offAt); });
    };

    auto dbAttr = []
    {
        return Attr()
            .withStringFromValueFunction ([] (float v, int) { return ParamFormat::db (v); })
            .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); });
    };

    // La versión (1 = v1/v2, 2 = v3) permite a los hosts AU mantener el orden de los parámetros antiguos.
    int version = 1;
    auto addFloat = [&p, &version] (const char* id, const String& name, NormalisableRange<float> r, float def, Attr a)
    {
        p.push_back (std::make_unique<Float> (ParameterID { id, version }, name, r, def, a));
    };

    auto addBool = [&p, &version] (const char* id, const String& name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, version }, name, def));
    };

    auto addChoice = [&p, &version] (const char* id, const String& name, const StringArray& choices, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, version }, name, choices, def));
    };

    auto msAttr = []
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::ms (v); });
    };
    auto pctAttr = []
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::percent (v); });
    };

    // ---------------------------------------------------------------- Preamp
    addBool  (ID::preOn,    "Preamp On", true);
    addFloat (ID::preGain,  "Preamp Gain", { -24.0f, 24.0f, 0.1f }, 0.0f, dbAttr());
    addFloat (ID::preHpf,   "Preamp HPF", range (cs::Preamp::kHpfOffHz, 500.0f, 100.0f), cs::Preamp::kHpfOffHz, freqAttr (cs::Preamp::kHpfOffHz));
    addFloat (ID::preLpf,   "Preamp LPF", range (2000.0f, cs::Preamp::kLpfOffHz, 8000.0f), cs::Preamp::kLpfOffHz, freqAttr (cs::Preamp::kLpfOffHz));
    addBool  (ID::prePhase, "Preamp Phase Invert", false);

    // ---------------------------------------------------------- Ecualizador
    const NormalisableRange<float> eqGain (-18.0f, 18.0f, 0.1f);
    const auto qRange = range (0.3f, 8.0f, 1.2f);
    auto qAttr = Attr().withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 2); });

    addBool  (ID::eqOn,     "EQ On", true);
    addFloat (ID::eqLfFreq, "EQ Low Freq",      range (20.0f, 500.0f, 100.0f),    100.0f,   freqAttr());
    addFloat (ID::eqLfGain, "EQ Low Gain",      eqGain, 0.0f, dbAttr());
    addFloat (ID::eqLmFreq, "EQ Low-Mid Freq",  range (80.0f, 2000.0f, 400.0f),   400.0f,   freqAttr());
    addFloat (ID::eqLmGain, "EQ Low-Mid Gain",  eqGain, 0.0f, dbAttr());
    addFloat (ID::eqLmQ,    "EQ Low-Mid Q",     qRange, 1.0f, qAttr);
    addFloat (ID::eqHmFreq, "EQ High-Mid Freq", range (500.0f, 10000.0f, 2500.0f), 2500.0f, freqAttr());
    addFloat (ID::eqHmGain, "EQ High-Mid Gain", eqGain, 0.0f, dbAttr());
    addFloat (ID::eqHmQ,    "EQ High-Mid Q",    qRange, 1.0f, qAttr);
    addFloat (ID::eqHfFreq, "EQ High Freq",     range (2000.0f, 20000.0f, 8000.0f), 10000.0f, freqAttr());
    addFloat (ID::eqHfGain, "EQ High Gain",     eqGain, 0.0f, dbAttr());
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::eqTarget, 1 }, "EQ Target", targetChoices(), 0));

    // ------------------------------------------------------------ Compresor
    addBool  (ID::compOn,      "Comp On", true);
    addFloat (ID::compThresh,  "Comp Threshold", { -60.0f, 0.0f, 0.1f }, -18.0f, dbAttr());
    addFloat (ID::compRatio,   "Comp Ratio",     range (1.0f, 20.0f, 4.0f), 4.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::ratio (v); }));
    addFloat (ID::compAttack,  "Comp Attack",    range (0.1f, 100.0f, 10.0f), 10.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::ms (v); }));
    addFloat (ID::compRelease, "Comp Release",   range (10.0f, 2000.0f, 150.0f), 150.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::ms (v); }));
    addFloat (ID::compKnee,    "Comp Knee",      { 0.0f, 24.0f, 0.1f }, 6.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; }));
    addFloat (ID::compMakeup,  "Comp Makeup",    { 0.0f, 24.0f, 0.1f }, 0.0f, dbAttr());
    addFloat (ID::compMix,     "Comp Mix",       { 0.0f, 100.0f, 1.0f }, 100.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::percent (v); }));
    addFloat (ID::compScHpf,   "Comp Sidechain HPF", range (cs::Compressor::kScHpfOffHz, 300.0f, 80.0f), cs::Compressor::kScHpfOffHz,
              freqAttr (cs::Compressor::kScHpfOffHz));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::compDetect, 1 }, "Comp Detection",
                 StringArray { "Peak", "RMS" }, 0));
    addBool  (ID::compScExt,    "Comp External Sidechain", false);
    addBool  (ID::compScListen, "Comp Sidechain Listen", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::compTarget, 1 }, "Comp Target", targetChoices(), 0));

    // ------------------------------------------------------------ Saturador
    addBool  (ID::satOn,    "Sat On", false);
    addFloat (ID::satDrive, "Sat Drive", { 0.0f, 36.0f, 0.1f }, 6.0f, dbAttr());
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::satType, 1 }, "Sat Type",
                 StringArray { "Cinta", utf8 ("V\xc3\xa1lvula"), "Transistor" }, 0));
    addFloat (ID::satMix,   "Sat Mix", { 0.0f, 100.0f, 1.0f }, 100.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::percent (v); }));

    // --------------------------------------------------------------- Global
    addFloat (ID::outGain, "Output Gain", { -24.0f, 24.0f, 0.1f }, 0.0f, dbAttr());
    addFloat (ID::outWidth, "Stereo Width", { 0.0f, 200.0f, 1.0f }, 100.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return ParamFormat::percent (v); }));


    // --------------------------------------------------------- Inserts / host
    addBool (ID::slotPreOn,  "Insert Pre On",  true);
    addBool (ID::slotPostOn, "Insert Post On", true);
    addBool (ID::bypass,     "Bypass", false);

    // ===================================================== Versión 3 (nuevos)
    version = 2;

    // EQ: modo y dinámica por banda
    addChoice (ID::eqMode, "EQ Mode", { "Digital", utf8 ("Anal\xc3\xb3gico"), "Proporcional" }, 1);
    const char* bandNames[4] = { "Low", "Low-Mid", "High-Mid", "High" };
    for (int b = 0; b < 4; ++b)
    {
        addBool  (ID::eqDyn[b][0], String ("EQ ") + bandNames[b] + " Dynamic", false);
        addFloat (ID::eqDyn[b][1], String ("EQ ") + bandNames[b] + " Dyn Threshold", { -60.0f, 0.0f, 0.1f }, -24.0f, dbAttr());
        addFloat (ID::eqDyn[b][2], String ("EQ ") + bandNames[b] + " Dyn Range", { -18.0f, 18.0f, 0.1f }, -6.0f, dbAttr());
    }
    addFloat (ID::eqDynAttack,  "EQ Dyn Attack",  range (0.5f, 50.0f, 5.0f), 5.0f, msAttr());
    addFloat (ID::eqDynRelease, "EQ Dyn Release", range (10.0f, 1000.0f, 100.0f), 80.0f, msAttr());

    // Compresor: modelo
    addChoice (ID::compModel, "Comp Model", { "Limpio", "FET", "Opto" }, 0);
    addBool   (ID::compAutoRel, "Comp Auto Release", false);

    // Puerta / expansor
    addBool   (ID::gateOn, "Gate On", false);
    addChoice (ID::gateMode, "Gate Mode", { "Puerta", "Expansor" }, 0);
    addFloat  (ID::gateThresh,  "Gate Threshold", { -80.0f, 0.0f, 0.1f }, -50.0f, dbAttr());
    addFloat  (ID::gateRange,   "Gate Range",     { 0.0f, 80.0f, 0.1f }, 40.0f,
               Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; }));
    addFloat  (ID::gateAttack,  "Gate Attack",    range (0.05f, 50.0f, 2.0f), 1.0f, msAttr());
    addFloat  (ID::gateHold,    "Gate Hold",      range (0.0f, 500.0f, 60.0f), 50.0f, msAttr());
    addFloat  (ID::gateRelease, "Gate Release",   range (5.0f, 2000.0f, 150.0f), 120.0f, msAttr());
    addFloat  (ID::gateHyst,    "Gate Hysteresis",{ 0.0f, 12.0f, 0.1f }, 4.0f,
               Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; }));
    addFloat  (ID::gateScHpf,   "Gate Key HPF",   range (cs::Gate::kHpfOffHz, 2000.0f, 150.0f), cs::Gate::kHpfOffHz, freqAttr (cs::Gate::kHpfOffHz));
    addFloat  (ID::gateScLpf,   "Gate Key LPF",   range (1000.0f, cs::Gate::kLpfOffHz, 6000.0f), cs::Gate::kLpfOffHz, freqAttr (cs::Gate::kLpfOffHz));

    // Transient shaper
    addBool  (ID::trOn,      "Transient On", false);
    addFloat (ID::trAttack,  "Transient Attack",  { -100.0f, 100.0f, 1.0f }, 0.0f, pctAttr());
    addFloat (ID::trSustain, "Transient Sustain", { -100.0f, 100.0f, 1.0f }, 0.0f, pctAttr());

    // Limitador
    addBool  (ID::limOn,       "Limiter On", false);
    addFloat (ID::limInput,    "Limiter Input",   { -12.0f, 24.0f, 0.1f }, 0.0f, dbAttr());
    addFloat (ID::limCeiling,  "Limiter Ceiling", { -12.0f, 0.0f, 0.1f }, -1.0f,
              Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dBTP"; }));
    addFloat (ID::limRelease,  "Limiter Release", range (1.0f, 1000.0f, 60.0f), 60.0f, msAttr());
    addBool  (ID::limTruePeak, "Limiter True Peak", true);

    // Salida y escucha
    addFloat (ID::outBassMono, "Bass Mono", range (cs::BassMono::kOffHz, 500.0f, 120.0f), cs::BassMono::kOffHz, freqAttr (cs::BassMono::kOffHz));
    addBool  (ID::delta,      "Delta Listen", false);
    addBool  (ID::levelMatch, "Level Match", false);

    // Macros (controlan parámetros de los plugins alojados)
    for (int m = 0; m < 8; ++m)
        addFloat (ID::macro[m], "Macro " + String (m + 1), { 0.0f, 100.0f, 0.1f }, 0.0f, pctAttr());

    return { p.begin(), p.end() };
}

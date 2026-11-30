// =============================================================================
//  PluginEditor.h — ventana del plugin.
//
//  Toda la interfaz se diseña a un tamaño base de 1440×940 dentro de MainView,
//  y el editor la escala (60–200 %) con una transformación vectorial, nítida en
//  pantallas Retina. El tamaño se guarda con la sesión y puede fijarse como
//  predeterminado. Al cambiar de tema la vista se reconstruye (el estado vive
//  en el procesador, no en la vista).
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Widgets.h"
#include "ui/Displays.h"
#include "ui/InsertSlot.h"
#include "ui/HeaderBar.h"
#include "ui/ChainBar.h"
#include "ui/MacroPanel.h"
#include "ui/PresetBrowser.h"
#include "ui/SessionPanels.h"

// -----------------------------------------------------------------------------
// Cuadro de diálogo dentro del propio plugin (texto, confirmación o información).
class Overlay : public juce::Component
{
public:
    Overlay();

    void showText (const juce::String& title, const juce::String& message, const juce::String& initial,
                   std::function<void (juce::String)> onOk);
    void showConfirm (const juce::String& title, const juce::String& message, std::function<void()> onOk);
    void showInfo (const juce::String& title, const juce::String& message);
    void close();

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void open();
    void accept();
    juce::Rectangle<int> boxBounds() const;

    juce::String title, message;
    juce::TextEditor editor;
    juce::TextButton okButton { "Aceptar" }, cancelButton { "Cancelar" };
    std::function<void()> okAction;
    std::function<void (juce::String)> textAction;
    enum class Mode { Text, Confirm, Info } mode = Mode::Info;
};

// -----------------------------------------------------------------------------
class LoudnessView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LoudnessView (ChannelStripProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    ChannelStripProcessor& processor;
};

// -----------------------------------------------------------------------------
class MainView : public juce::Component
{
public:
    static constexpr int kWidth = 1440, kHeight = 940;

    explicit MainView (ChannelStripProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
    bool keyPressed (const juce::KeyPress&) override;

    void setStatus (const juce::String& message, bool isError);
    bool anyPanelOpen() const;

    std::function<void (juce::Component* target)> onSettings;

    // Expuestos para el editor
    HeaderBar header;
    ChainBar chainBar;
    Overlay overlay;
    PresetBrowser browser;
    MatchEqPanel matchPanel;
    SessionPanel sessionPanel;

private:
    void paintPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, juce::Colour accent, bool hasPower) const;
    void setEqPage (int page);
    void adjustLoudness();

    ChannelStripProcessor& processor;

    // Preamp
    PowerButton preOn;
    Knob preGain, preHpf, preLpf;
    ChipButton prePhase;
    juce::TextButton autoGainButton;

    // EQ
    PowerButton eqOn;
    SegmentedChoice eqMode, eqTarget;
    juce::TextButton analyzerButton { "FFT" };
    EqDisplay eqDisplay;
    juce::TextButton pageBands, pageDyn;
    Knob eqLfFreq, eqLfGain, eqLmFreq, eqLmGain, eqLmQ, eqHmFreq, eqHmGain, eqHmQ, eqHfFreq, eqHfGain;
    std::array<std::unique_ptr<ChipButton>, 4> dynOn;
    std::array<std::unique_ptr<Knob>, 4> dynThresh, dynRange;
    Knob dynAttack, dynRelease;
    int eqPage = 0;

    // Compresor
    PowerButton compOn;
    SegmentedChoice compTarget;
    CompDisplay compDisplay;
    SegmentedChoice compModel;
    ChipButton compAutoRel;
    Knob compThresh, compRatio, compKnee, compAttack, compRelease, compMakeup, compMix, compScHpf;
    SegmentedChoice compDetect;
    ChipButton compScExt, compScListen;

    // Saturador
    PowerButton satOn;
    SegmentedChoice satType;
    Knob satDrive, satMix;

    // Salida
    StereoMeter inMeter { "IN" }, outMeter { "OUT" };
    MeterScale meterScale;
    CorrelationBar correlationBar;
    LoudnessView loudnessView;
    Knob outWidth, outBassMono, outGain;

    // Puerta
    PowerButton gateOn;
    SegmentedChoice gateMode;
    HBar gateBar { Theme::gate, 40.0f };
    Knob gateThresh, gateRange, gateAttack, gateHold, gateRelease, gateHyst, gateScHpf, gateScLpf;

    // Transient
    PowerButton trOn;
    Knob trAttack, trSustain;
    HBar trBar { Theme::trans, 12.0f, false };

    // Limitador
    PowerButton limOn;
    ChipButton limTp;
    Knob limInput, limCeiling, limRelease;
    HBar limBar { Theme::limit, 12.0f };
    std::array<juce::TextButton, 4> lufsTargets;
    juce::TextButton lufsAdjust { "AJUSTAR" };
    int lufsTarget = 1;

    // Macros e inserts
    MacroPanel macros;
    InsertSlot slotA, slotB;

    juce::Rectangle<int> preArea, eqArea, compArea, satArea, outArea, gateArea, trArea, limArea, macroArea,
                         insertArea, eqHeaders, statusArea;
    juce::String statusMessage;
    bool statusIsError = false;
    int statusFrames = 0;
    int autoGainFrames = 0;
};

// -----------------------------------------------------------------------------
class ChannelStripEditor : public juce::AudioProcessorEditor,
                           private juce::Timer,
                           private GlobalSettings::Listener
{
public:
    explicit ChannelStripEditor (ChannelStripProcessor&);
    ~ChannelStripEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void setScale (float scale);
    MainView* getView() const { return view.get(); }

private:
    void timerCallback() override;
    void settingsChanged() override;
    void buildView();
    void showSettingsMenu (juce::Component* target);
    void applyTooltipSetting();
    float defaultScale() const;

    ChannelStripProcessor& processor;
    SharedSettings settings;
    ProLookAndFeel lnf;                       // antes que los componentes que lo usan
    std::unique_ptr<MainView> view;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    int appliedTheme = -1, appliedKnobMode = -1;
    int frame = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStripEditor)
};

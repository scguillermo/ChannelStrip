// =============================================================================
//  SessionPanels.h
//    · MatchEqPanel: captura el espectro de una referencia y de la pista,
//      calcula el EQ que acerca una a la otra y lo aplica (con deshacer).
//    · SessionPanel: grupos enlazados entre instancias y vista de todas las
//      instancias abiertas en la sesión.
// =============================================================================
#pragma once

#include <juce_dsp/juce_dsp.h>
#include "ModalPanel.h"
#include "../PluginProcessor.h"
#include "../dsp/MatchEq.h"

// Promedia espectros sobre la rejilla de 1/6 de octava del Match EQ.
class SpectrumAccumulator
{
public:
    static constexpr int kOrder = 13, kSize = 1 << kOrder;

    SpectrumAccumulator();
    void reset();
    void push (const float* x, int n, double sampleRate);
    std::vector<float> resultDb() const;
    double seconds (double sampleRate) const { return frames * (kSize / 2) / std::max (1.0, sampleRate); }
    bool hasData() const { return frames > 0; }

private:
    void analyze (double sampleRate);

    juce::dsp::FFT fft { kOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ring, fftData;
    std::vector<double> power;
    std::vector<int> counts;
    int pos = 0, sinceLast = 0, frames = 0;
};

class MatchEqPanel : public ModalPanel
{
public:
    explicit MatchEqPanel (ChannelStripProcessor&);
    ~MatchEqPanel() override;

    void tick();                 // 30 Hz desde el editor
    void close() override;
    std::function<void (const juce::String&, bool)> onStatus;

private:
    void paintContent (juce::Graphics&) override;
    void layoutContent() override;
    void toggleCapture (bool reference);
    void recompute();
    void apply();
    juce::Rectangle<int> graphArea() const;

    ChannelStripProcessor& processor;
    SpectrumAccumulator refAcc, trackAcc;
    bool capturingRef = false, capturingTrack = false;
    bool refFromSidechain = true;
    std::vector<float> target;
    cs::Equalizer::Params fitted;
    bool hasFit = false;
    std::vector<float> scratch;

    juce::TextButton srcSidechain { "Sidechain" }, srcInput { "Esta pista" };
    juce::TextButton captureRef, captureTrack;
    juce::Slider amount;
    juce::TextButton applyButton { "Aplicar al EQ" };
};

class SessionPanel : public ModalPanel
{
public:
    explicit SessionPanel (ChannelStripProcessor&);
    void tick() { if (isVisible()) repaint(); }
    void mouseDown (const juce::MouseEvent&) override;

private:
    void paintContent (juce::Graphics&) override;
    void layoutContent() override;
    juce::Rectangle<int> groupArea() const;

    ChannelStripProcessor& processor;
    juce::TextButton skipGains { "Excluir ganancias" };
};

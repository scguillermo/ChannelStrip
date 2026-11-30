// =============================================================================
//  Displays.h — pantallas gráficas:
//
//   EqDisplay    curva del EQ + analizador de espectro de la salida.
//                Los 4 nodos se arrastran (frecuencia/ganancia), la rueda
//                cambia la Q, doble clic pone la ganancia a 0 dB.
//   CompDisplay  curva de transferencia con el nivel actual + historial de
//                reducción de ganancia de los últimos 5 segundos.
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../PluginProcessor.h"
#include "Theme.h"

class EqDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EqDisplay (ChannelStripProcessor&);

    void tick();          // llamado por el temporizador del editor (30 Hz)
    void paint (juce::Graphics&) override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Band
    {
        juce::RangedAudioParameter *freq = nullptr, *gain = nullptr, *q = nullptr;
        std::unique_ptr<juce::ParameterAttachment> freqAtt, gainAtt, qAtt;
    };

    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    juce::Point<float> nodePosition (int band) const;
    int nodeAt (juce::Point<float>) const;
    cs::Equalizer::Params currentParams() const;

    ChannelStripProcessor& processor;
    std::array<Band, 4> bands;
    std::atomic<float>* eqOn = nullptr;
    int hoverNode = -1, dragNode = -1;

    // Analizador
    static constexpr int kFftOrder = 12, kFftSize = 1 << kFftOrder;
    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };
    struct Spectrum
    {
        std::array<float, kFftSize> history {};
        int pos = 0;
        std::array<float, kFftSize / 2> db {};
        bool has = false;
    };
    void processAnalyzer (cs::SpscRing<16384>& fifo, Spectrum& s);
    juce::Path spectrumPath (const Spectrum& s, float w, float h, double sr, bool closed) const;

    Spectrum post, pre;
    std::array<float, kFftSize * 2> fftData {};
    std::vector<float> incoming;
    std::array<float, 16> lastParamSnapshot {};
};

class CompDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CompDisplay (ChannelStripProcessor&);

    void pushGainReduction (float grDb);   // 30 Hz
    void paint (juce::Graphics&) override;

private:
    ChannelStripProcessor& processor;
    std::array<float, 150> grHistory {};    // 5 s a 30 fps
    int grPos = 0;
    float currentGr = 0.0f;
};

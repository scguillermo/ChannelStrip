#include "SessionPanels.h"

namespace { juce::String u (const char* s) { return juce::String::fromUTF8 (s); } }

// =============================================================================
//  SpectrumAccumulator
// =============================================================================
SpectrumAccumulator::SpectrumAccumulator()
{
    ring.assign ((size_t) kSize, 0.0f);
    fftData.assign ((size_t) kSize * 2, 0.0f);
    reset();
}

void SpectrumAccumulator::reset()
{
    const auto n = cs::MatchEq::grid().size();
    power.assign (n, 0.0);
    counts.assign (n, 0);
    std::fill (ring.begin(), ring.end(), 0.0f);
    pos = sinceLast = frames = 0;
}

void SpectrumAccumulator::push (const float* x, int n, double sr)
{
    for (int i = 0; i < n; ++i)
    {
        ring[(size_t) pos] = x[i];
        pos = (pos + 1) % kSize;
        if (++sinceLast >= kSize / 2) { sinceLast = 0; analyze (sr); }
    }
}

void SpectrumAccumulator::analyze (double sr)
{
    // Ignora fragmentos en silencio para no sesgar el promedio.
    double energy = 0.0;
    for (float v : ring) energy += (double) v * v;
    if (energy / kSize < 1.0e-8) return;

    for (int i = 0; i < kSize; ++i) fftData[(size_t) i] = ring[(size_t) ((pos + i) % kSize)];
    std::fill (fftData.begin() + kSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) kSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const int nBands = (int) power.size();
    for (int i = 1; i < kSize / 2; ++i)
    {
        const double f = i * sr / kSize;
        const int b = (int) std::lround (6.0 * std::log2 (f / cs::MatchEq::kMinF));
        if (b < 0 || b >= nBands) continue;
        power[(size_t) b] += (double) fftData[(size_t) i] * fftData[(size_t) i];
        counts[(size_t) b] += 1;
    }
    ++frames;
}

std::vector<float> SpectrumAccumulator::resultDb() const
{
    const size_t n = power.size();
    std::vector<float> db (n, -120.0f);
    for (size_t b = 0; b < n; ++b)
        if (counts[b] > 0) db[b] = (float) (10.0 * std::log10 (power[b] / counts[b] + 1.0e-20));

    // Bandas sin bins (graves a baja resolución): interpolar desde las vecinas.
    for (size_t b = 0; b < n; ++b)
        if (counts[b] == 0)
        {
            size_t l = b, r = b;
            while (l > 0 && counts[l] == 0) --l;
            while (r + 1 < n && counts[r] == 0) ++r;
            if (counts[l] > 0 && counts[r] > 0 && r != l) db[b] = db[l] + (db[r] - db[l]) * (float) (b - l) / (float) (r - l);
            else if (counts[r] > 0) db[b] = db[r];
            else if (counts[l] > 0) db[b] = db[l];
        }
    return db;
}

// =============================================================================
//  MatchEqPanel
// =============================================================================
MatchEqPanel::MatchEqPanel (ChannelStripProcessor& p) : ModalPanel ("Match EQ", 760, 540), processor (p)
{
    scratch.resize (16384);

    for (auto* b : { &srcSidechain, &srcInput })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, Theme::eq);
        addAndMakeVisible (b);
    }
    srcSidechain.setTooltip (u ("La referencia llega por el men\xc3\xba \"Side Chain\" de Logic (una pista con la canci\xc3\xb3n de referencia)"));
    srcInput.setTooltip (u ("Reproduce la canci\xc3\xb3n de referencia a trav\xc3\xa9s de esta misma pista"));
    srcSidechain.onClick = [this] { refFromSidechain = true;  srcSidechain.setToggleState (true, juce::dontSendNotification); srcInput.setToggleState (false, juce::dontSendNotification); };
    srcInput.onClick     = [this] { refFromSidechain = false; srcSidechain.setToggleState (false, juce::dontSendNotification); srcInput.setToggleState (true, juce::dontSendNotification); };
    srcSidechain.setToggleState (true, juce::dontSendNotification);

    for (auto* b : { &captureRef, &captureTrack })
    {
        b->setColour (juce::TextButton::buttonOnColourId, Theme::danger);
        addAndMakeVisible (b);
    }
    captureRef.onClick   = [this] { toggleCapture (true); };
    captureTrack.onClick = [this] { toggleCapture (false); };

    amount.setSliderStyle (juce::Slider::LinearHorizontal);
    amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 22);
    amount.setRange (0.0, 100.0, 1.0);
    amount.setValue (75.0, juce::dontSendNotification);
    amount.setTextValueSuffix (" %");
    amount.setColour (juce::Slider::thumbColourId, Theme::eq);
    amount.setColour (juce::Slider::trackColourId, Theme::eq.withAlpha (0.6f));
    amount.setColour (juce::Slider::backgroundColourId, Theme::display);
    amount.onValueChange = [this] { recompute(); };
    addAndMakeVisible (amount);

    applyButton.setColour (juce::TextButton::buttonColourId, Theme::eq);
    applyButton.setColour (juce::TextButton::textColourOffId, Theme::onAccent);
    applyButton.onClick = [this] { apply(); };
    addAndMakeVisible (applyButton);
}

MatchEqPanel::~MatchEqPanel()
{
    processor.matchCapture = false;
}

void MatchEqPanel::close()
{
    capturingRef = capturingTrack = false;
    processor.matchCapture = false;
    ModalPanel::close();
}

void MatchEqPanel::toggleCapture (bool reference)
{
    bool& flag = reference ? capturingRef : capturingTrack;
    if (! flag)
    {
        (reference ? refAcc : trackAcc).reset();
        // Vaciar lo acumulado en las colas antes de empezar.
        while (processor.matchInFifo.pop (scratch.data(), (int) scratch.size()) > 0) {}
        while (processor.matchRefFifo.pop (scratch.data(), (int) scratch.size()) > 0) {}
        flag = true;
    }
    else
    {
        flag = false;
        recompute();
    }
    processor.matchCapture = capturingRef || capturingTrack;
}

void MatchEqPanel::tick()
{
    if (! isVisible()) return;
    const double sr = processor.getCurrentSampleRate() > 0 ? processor.getCurrentSampleRate() : 48000.0;

    int got;
    while ((got = processor.matchInFifo.pop (scratch.data(), (int) scratch.size())) > 0)
    {
        if (capturingTrack) trackAcc.push (scratch.data(), got, sr);
        if (capturingRef && ! refFromSidechain) refAcc.push (scratch.data(), got, sr);
    }
    while ((got = processor.matchRefFifo.pop (scratch.data(), (int) scratch.size())) > 0)
        if (capturingRef && refFromSidechain) refAcc.push (scratch.data(), got, sr);

    captureRef.setToggleState (capturingRef, juce::dontSendNotification);
    captureTrack.setToggleState (capturingTrack, juce::dontSendNotification);
    captureRef.setButtonText (capturingRef ? u ("Detener (") + juce::String (refAcc.seconds (sr), 0) + " s)"
                                           : (refAcc.hasData() ? u ("1 \xc2\xb7 Referencia \xe2\x9c\x93 (") + juce::String (refAcc.seconds (sr), 0) + " s)"
                                                               : u ("1 \xc2\xb7 Capturar referencia")));
    captureTrack.setButtonText (capturingTrack ? u ("Detener (") + juce::String (trackAcc.seconds (sr), 0) + " s)"
                                               : (trackAcc.hasData() ? u ("2 \xc2\xb7 Pista \xe2\x9c\x93 (") + juce::String (trackAcc.seconds (sr), 0) + " s)"
                                                                     : u ("2 \xc2\xb7 Capturar esta pista")));
    applyButton.setEnabled (hasFit);
    repaint (graphArea());
}

void MatchEqPanel::recompute()
{
    hasFit = false;
    if (! refAcc.hasData() || ! trackAcc.hasData()) { repaint(); return; }
    const double sr = processor.getCurrentSampleRate() > 0 ? processor.getCurrentSampleRate() : 48000.0;
    target = cs::MatchEq::computeTarget (refAcc.resultDb(), trackAcc.resultDb(), (float) amount.getValue() * 0.01f);
    fitted = cs::MatchEq::fit (target, sr, juce::jlimit (0, 2, (int) processor.apvts.getRawParameterValue (ID::eqMode)->load()));
    hasFit = true;
    repaint();
}

void MatchEqPanel::apply()
{
    if (! hasFit) return;
    auto& s = processor.apvts;
    processor.undoManager.beginNewTransaction ("Match EQ");
    auto set = [&s] (const char* id, float v)
    {
        if (auto* p = s.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    };
    const char* ids[4][3] = { { ID::eqLfFreq, ID::eqLfGain, nullptr }, { ID::eqLmFreq, ID::eqLmGain, ID::eqLmQ },
                              { ID::eqHmFreq, ID::eqHmGain, ID::eqHmQ }, { ID::eqHfFreq, ID::eqHfGain, nullptr } };
    for (int b = 0; b < 4; ++b)
    {
        set (ids[b][0], fitted.bands[(size_t) b].freq);
        set (ids[b][1], fitted.bands[(size_t) b].gainDb);
        if (ids[b][2] != nullptr) set (ids[b][2], fitted.bands[(size_t) b].q);
    }
    set (ID::eqOn, 1.0f);
    if (onStatus) onStatus ("Match EQ aplicado (Cmd+Z para deshacer)", false);
    close();
}

juce::Rectangle<int> MatchEqPanel::graphArea() const
{
    auto r = content();
    r.removeFromTop (150);
    r.removeFromBottom (48);
    return r;
}

void MatchEqPanel::paintContent (juce::Graphics& g)
{
    auto r = content();
    auto intro = r.removeFromTop (44);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (13.0f));
    g.drawFittedText (u ("Captura unos 20\xe2\x80\x93" "30 segundos de una canci\xc3\xb3n de referencia y de tu pista (mejor en las partes m\xc3\xa1s representativas). "
                         "El EQ se ajusta para acercar el balance tonal, sin igualar el volumen."), intro, juce::Justification::topLeft, 3);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f, true));
    g.drawText ("FUENTE DE LA REFERENCIA", r.removeFromTop (20), juce::Justification::centredLeft);
    r.removeFromTop (40);
    g.drawText ("CANTIDAD", content().withTrimmedTop (114).removeFromTop (20).withTrimmedLeft (440), juce::Justification::centredLeft);

    // Gráfica: diferencia objetivo y EQ resultante
    auto ga = graphArea().toFloat();
    g.setColour (Theme::display);
    g.fillRoundedRectangle (ga, 6.0f);
    const auto grid = cs::MatchEq::grid();
    auto xFor = [&] (double f) { return ga.getX() + ga.getWidth() * (float) (std::log (f / grid.front()) / std::log (grid.back() / grid.front())); };
    auto yFor = [&] (double db) { return ga.getCentreY() - (float) db / 12.0f * (ga.getHeight() * 0.45f); };

    g.setColour (Theme::grid);
    for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 }) g.drawHorizontalLine (juce::roundToInt (yFor (db)), ga.getX(), ga.getRight());
    for (double f : { 100.0, 1000.0, 10000.0 }) g.drawVerticalLine (juce::roundToInt (xFor (f)), ga.getY(), ga.getBottom());

    if (hasFit && ! target.empty())
    {
        juce::Path t, e;
        const double sr = processor.getCurrentSampleRate() > 0 ? processor.getCurrentSampleRate() : 48000.0;
        for (size_t i = 0; i < target.size() && i < grid.size(); ++i)
        {
            const float x = xFor (grid[i]);
            if (i == 0) { t.startNewSubPath (x, yFor (target[i])); e.startNewSubPath (x, yFor (cs::Equalizer::responseDb (fitted, grid[i], sr))); }
            else        { t.lineTo (x, yFor (target[i]));          e.lineTo (x, yFor (cs::Equalizer::responseDb (fitted, grid[i], sr))); }
        }
        g.setColour (Theme::textDim);
        g.strokePath (t, juce::PathStrokeType (1.5f));
        g.setColour (Theme::eq);
        g.strokePath (e, juce::PathStrokeType (2.5f));

        g.setFont (Theme::font (11.0f));
        g.setColour (Theme::textDim);
        g.drawText (u ("\xe2\x80\x94 diferencia medida"), ga.reduced (10, 6).removeFromTop (14), juce::Justification::topLeft);
        g.setColour (Theme::eq);
        g.drawText (u ("\xe2\x80\x94 EQ propuesto"), ga.reduced (10, 6).withTrimmedTop (16).removeFromTop (14), juce::Justification::topLeft);
    }
    else
    {
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (13.0f));
        g.drawText (capturingRef || capturingTrack ? u ("Capturando\xe2\x80\xa6 reproduce el audio en Logic")
                                                   : u ("Captura la referencia y la pista para ver la propuesta"),
                    ga, juce::Justification::centred);
    }
}

void MatchEqPanel::layoutContent()
{
    auto r = content();
    r.removeFromTop (44 + 20);
    auto src = r.removeFromTop (32);
    srcSidechain.setBounds (src.removeFromLeft (120));
    src.removeFromLeft (6);
    srcInput.setBounds (src.removeFromLeft (120));
    r.removeFromTop (10);
    auto caps = r.removeFromTop (34);
    captureRef.setBounds (caps.removeFromLeft (210));
    caps.removeFromLeft (10);
    captureTrack.setBounds (caps.removeFromLeft (210));
    caps.removeFromLeft (20);
    amount.setBounds (caps);

    auto bottom = content().removeFromBottom (36);
    applyButton.setBounds (bottom.removeFromRight (150));
}

// =============================================================================
//  SessionPanel
// =============================================================================
SessionPanel::SessionPanel (ChannelStripProcessor& p) : ModalPanel (u ("Sesi\xc3\xb3n y grupos"), 720, 520), processor (p)
{
    skipGains.setClickingTogglesState (true);
    skipGains.setColour (juce::TextButton::buttonOnColourId, Theme::insert);
    skipGains.setTooltip (u ("Al enlazar, no copiar Gain, Makeup, Output ni la entrada del limitador (cada pista conserva su nivel)"));
    skipGains.setToggleState (p.linkSkipsGains(), juce::dontSendNotification);
    skipGains.onClick = [this] { processor.setLinkSkipGains (skipGains.getToggleState()); };
    addAndMakeVisible (skipGains);
}

juce::Rectangle<int> SessionPanel::groupArea() const
{
    return content().withTrimmedTop (64).removeFromTop (34).removeFromLeft (9 * 46);
}

void SessionPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto a = groupArea();
    if (a.contains (e.getPosition()))
    {
        processor.setLinkGroup ((e.x - a.getX()) / 46);
        repaint();
        return;
    }
    ModalPanel::mouseDown (e);
}

void SessionPanel::paintContent (juce::Graphics& g)
{
    auto r = content();
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (13.0f));
    g.drawFittedText (u ("Las instancias del mismo grupo se mueven juntas: al girar un control aqu\xc3\xad, cambia en todas las del grupo. "
                         "\xc3\x9atil para coros, baterías o tomas dobladas."), r.removeFromTop (40), juce::Justification::topLeft, 2);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f, true));
    g.drawText ("GRUPO DE ESTA INSTANCIA", r.removeFromTop (22), juce::Justification::centredLeft);

    const auto a = groupArea();
    for (int i = 0; i <= 8; ++i)
    {
        auto cell = juce::Rectangle<int> (a.getX() + i * 46, a.getY(), 42, a.getHeight()).toFloat();
        const bool sel = processor.getLinkGroup() == i;
        g.setColour (sel ? Theme::insert : Theme::control);
        g.fillRoundedRectangle (cell, 5.0f);
        g.setColour (sel ? Theme::onAccent : Theme::textDim);
        g.setFont (Theme::font (14.0f, true));
        g.drawText (i == 0 ? u ("\xe2\x80\x94") : juce::String (i), cell, juce::Justification::centred);
    }

    r.removeFromTop (34 + 20);
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f, true));
    auto header = r.removeFromTop (22);
    g.drawText (u ("INSTANCIAS EN LA SESI\xc3\x93N"), header, juce::Justification::centredLeft);

    auto table = r.withTrimmedBottom (10);
    g.setColour (Theme::display);
    g.fillRoundedRectangle (table.toFloat(), 6.0f);
    auto rows = table.reduced (12, 8);
    auto cols = rows.removeFromTop (20);
    g.setFont (Theme::font (10.5f, true));
    g.drawText ("PISTA", cols.removeFromLeft (280), juce::Justification::centredLeft);
    g.drawText ("GRUPO", cols.removeFromLeft (80), juce::Justification::centredLeft);
    g.drawText ("GR", cols.removeFromLeft (90), juce::Justification::centredLeft);
    g.drawText ("LUFS S", cols.removeFromLeft (90), juce::Justification::centredLeft);
    g.drawText ("ESTADO", cols, juce::Justification::centredLeft);

    InstanceRegistry::get().forEach ([&] (LinkedInstance& inst)
    {
        if (rows.getHeight() < 24) return;
        auto row = rows.removeFromTop (26);
        const bool self = &inst == static_cast<LinkedInstance*> (&processor);
        g.setColour (self ? Theme::insert : Theme::text);
        g.setFont (Theme::font (13.0f, self));
        g.drawText (inst.getInstanceName() + (self ? u ("  (esta)") : juce::String()), row.removeFromLeft (280), juce::Justification::centredLeft);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText (inst.getLinkGroup() == 0 ? u ("\xe2\x80\x94") : juce::String (inst.getLinkGroup()), row.removeFromLeft (80), juce::Justification::centredLeft);
        g.drawText (juce::String (inst.getDisplayGrDb(), 1) + " dB", row.removeFromLeft (90), juce::Justification::centredLeft);
        const float l = inst.getDisplayLufs();
        g.drawText (l <= -99.0f ? u ("\xe2\x80\x93\xe2\x88\x9e") : juce::String (l, 1), row.removeFromLeft (90), juce::Justification::centredLeft);
        g.setColour (inst.isInstanceBypassed() ? Theme::danger : Theme::good);
        g.drawText (inst.isInstanceBypassed() ? "Bypass" : "Activo", row, juce::Justification::centredLeft);
    });
}

void SessionPanel::layoutContent()
{
    const auto a = groupArea();
    skipGains.setBounds (a.getRight() + 16, a.getY(), 170, a.getHeight());
}

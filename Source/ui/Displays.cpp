#include "Displays.h"

namespace
{
    constexpr float kMinF = 20.0f, kMaxF = 20000.0f, kRangeDb = 18.0f;
    constexpr float kSpecTop = 0.0f, kSpecBottom = -84.0f;   // rango del analizador (dBFS)
}

// =============================================================================
//  EqDisplay
// =============================================================================
EqDisplay::EqDisplay (ChannelStripProcessor& p) : processor (p)
{
    auto& s = p.apvts;
    const char* ids[4][3] = { { ID::eqLfFreq, ID::eqLfGain, nullptr },
                              { ID::eqLmFreq, ID::eqLmGain, ID::eqLmQ },
                              { ID::eqHmFreq, ID::eqHmGain, ID::eqHmQ },
                              { ID::eqHfFreq, ID::eqHfGain, nullptr } };

    for (size_t b = 0; b < 4; ++b)
    {
        auto& band = bands[b];
        auto repaintFn = [this] (float) { repaint(); };
        band.freq = s.getParameter (ids[b][0]);
        band.gain = s.getParameter (ids[b][1]);
        band.freqAtt = std::make_unique<juce::ParameterAttachment> (*band.freq, repaintFn, s.undoManager);
        band.gainAtt = std::make_unique<juce::ParameterAttachment> (*band.gain, repaintFn, s.undoManager);
        if (ids[b][2] != nullptr)
        {
            band.q = s.getParameter (ids[b][2]);
            band.qAtt = std::make_unique<juce::ParameterAttachment> (*band.q, repaintFn, s.undoManager);
        }
    }
    eqOn = s.getRawParameterValue (ID::eqOn);
    post.db.fill (-120.0f);
    pre.db.fill (-120.0f);
    incoming.resize (8192);

    setTooltip (juce::String::fromUTF8 ("Arrastra los nodos: frecuencia y ganancia \xc2\xb7 Rueda: Q \xc2\xb7 Doble clic: 0 dB"));
}

float EqDisplay::xForFreq (float f) const
{
    return (float) getWidth() * std::log (f / kMinF) / std::log (kMaxF / kMinF);
}

float EqDisplay::freqForX (float x) const
{
    return kMinF * std::pow (kMaxF / kMinF, juce::jlimit (0.0f, 1.0f, x / (float) juce::jmax (1, getWidth())));
}

float EqDisplay::yForDb (float db) const
{
    const float pad = 10.0f;
    return juce::jmap (db, -kRangeDb, kRangeDb, (float) getHeight() - pad, pad);
}

float EqDisplay::dbForY (float y) const
{
    const float pad = 10.0f;
    return juce::jmap (y, (float) getHeight() - pad, pad, -kRangeDb, kRangeDb);
}

cs::Equalizer::Params EqDisplay::currentParams() const
{
    cs::Equalizer::Params p;
    for (size_t b = 0; b < 4; ++b)
    {
        auto& band = bands[b];
        p.bands[b].freq   = band.freq->convertFrom0to1 (band.freq->getValue());
        p.bands[b].gainDb = band.gain->convertFrom0to1 (band.gain->getValue());
        p.bands[b].q      = band.q != nullptr ? band.q->convertFrom0to1 (band.q->getValue()) : cs::Equalizer::kShelfQ;
    }
    return p;
}

juce::Point<float> EqDisplay::nodePosition (int b) const
{
    const auto p = currentParams();
    return { xForFreq (p.bands[(size_t) b].freq), yForDb (p.bands[(size_t) b].gainDb) };
}

int EqDisplay::nodeAt (juce::Point<float> pos) const
{
    int best = -1; float bestDist = 14.0f;
    for (int b = 0; b < 4; ++b)
    {
        const float d = nodePosition (b).getDistanceFrom (pos);
        if (d < bestDist) { bestDist = d; best = b; }
    }
    return best;
}

void EqDisplay::mouseMove (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n != hoverNode) { hoverNode = n; repaint(); }
    setMouseCursor (n >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void EqDisplay::mouseExit (const juce::MouseEvent&)
{
    hoverNode = -1;
    repaint();
}

void EqDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragNode = nodeAt (e.position);
    if (dragNode >= 0)
    {
        auto& b = bands[(size_t) dragNode];
        b.freqAtt->beginGesture();
        b.gainAtt->beginGesture();
    }
}

void EqDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    auto& b = bands[(size_t) dragNode];
    const auto pos = e.position;

    b.freqAtt->setValueAsPartOfGesture (b.freq->getNormalisableRange().snapToLegalValue (freqForX (pos.x)));
    if (! e.mods.isCommandDown())   // Cmd: solo frecuencia
        b.gainAtt->setValueAsPartOfGesture (juce::jlimit (-kRangeDb, kRangeDb, dbForY (pos.y)));
}

void EqDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0)
    {
        auto& b = bands[(size_t) dragNode];
        b.freqAtt->endGesture();
        b.gainAtt->endGesture();
    }
    dragNode = -1;
}

void EqDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n >= 0)
        bands[(size_t) n].gainAtt->setValueAsCompleteGesture (0.0f);
}

void EqDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int n = nodeAt (e.position);
    if (n < 0 || bands[(size_t) n].q == nullptr) return;

    auto& b = bands[(size_t) n];
    const float q = b.q->convertFrom0to1 (b.q->getValue());
    const float delta = (std::abs (w.deltaY) > 1.0e-6f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    b.qAtt->setValueAsCompleteGesture (b.q->getNormalisableRange().snapToLegalValue (q * std::pow (2.0f, delta)));
}

// ---- Analizador -----------------------------------------------------------------
void EqDisplay::processAnalyzer (cs::SpscRing<16384>& fifo, Spectrum& sp)
{
    int got = 0, total = 0;
    while ((got = fifo.pop (incoming.data(), (int) incoming.size())) > 0)
    {
        for (int i = 0; i < got; ++i)
        {
            sp.history[(size_t) sp.pos] = incoming[(size_t) i];
            sp.pos = (sp.pos + 1) % kFftSize;
        }
        total += got;
    }

    const float decay = 1.2f;   // dB por cuadro
    if (total == 0)
    {
        for (auto& v : sp.db) v = juce::jmax (-120.0f, v - decay);
        return;
    }

    for (int i = 0; i < kFftSize; ++i)
        fftData[(size_t) i] = sp.history[(size_t) ((sp.pos + i) % kFftSize)];
    std::fill (fftData.begin() + kFftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) kFftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const double sr = processor.getCurrentSampleRate() > 0.0 ? processor.getCurrentSampleRate() : 48000.0;
    const float norm = 4.0f / (float) kFftSize;   // Hann: ganancia coherente 0,5
    for (int i = 1; i < kFftSize / 2; ++i)
    {
        const float f = (float) (i * sr / kFftSize);
        const float tilt = 3.0f * std::log2 (juce::jmax (20.0f, f) / 1000.0f);   // +3 dB/oct: ruido rosa ≈ plano
        const float db = juce::Decibels::gainToDecibels (fftData[(size_t) i] * norm, -120.0f) + tilt;
        auto& v = sp.db[(size_t) i];
        v = db > v ? v + 0.6f * (db - v) : juce::jmax (db, v - decay);
    }
    sp.has = true;
}

juce::Path EqDisplay::spectrumPath (const Spectrum& sp, float w, float h, double sr, bool closed) const
{
    juce::Path spec;
    const int steps = (int) w / 2;
    for (int i = 0; i <= steps; ++i)
    {
        const float x0 = w * (float) i / (float) steps, x1 = w * (float) (i + 1) / (float) steps;
        const int b0 = juce::jlimit (1, kFftSize / 2 - 1, (int) (freqForX (x0) * kFftSize / sr));
        const int b1 = juce::jlimit (b0, kFftSize / 2 - 1, (int) (freqForX (x1) * kFftSize / sr));
        float db = -120.0f;
        for (int b = b0; b <= b1; ++b) db = juce::jmax (db, sp.db[(size_t) b]);
        const float y = juce::jmap (juce::jlimit (kSpecBottom, kSpecTop, db), kSpecBottom, kSpecTop, h, h * 0.08f);
        if (i == 0) { if (closed) { spec.startNewSubPath (x0, h); spec.lineTo (x0, y); } else spec.startNewSubPath (x0, y); }
        else spec.lineTo (x0, y);
    }
    if (closed) { spec.lineTo (w, h); spec.closeSubPath(); }
    return spec;
}

void EqDisplay::tick()
{
    const bool analyzer = processor.analyzerEnabled.load();
    if (analyzer)
    {
        processAnalyzer (processor.analyzerFifo, post);
        processAnalyzer (processor.analyzerPreFifo, pre);
    }

    // Repinta si el analizador está activo o si cambió algún parámetro del EQ.
    std::array<float, 16> snap {};
    size_t k = 0;
    for (auto& b : bands)
    {
        snap[k++] = b.freq->getValue();
        snap[k++] = b.gain->getValue();
        if (b.q) snap[k++] = b.q->getValue();
    }
    snap[10] = eqOn->load();
    snap[11] = processor.apvts.getRawParameterValue (ID::eqMode)->load();
    for (int b = 0; b < 4; ++b) snap[(size_t) (12 + b)] = processor.getEqDynamicGainDb (b);

    if (analyzer || snap != lastParamSnapshot)
    {
        lastParamSnapshot = snap;
        repaint();
    }
}

void EqDisplay::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();

    g.setColour (Theme::display);
    g.fillRoundedRectangle (r, 6.0f);

    // Rejilla
    g.setFont (Theme::font (9.5f));
    for (float f : { 30.0f, 50.0f, 100.0f, 200.0f, 300.0f, 500.0f, 1000.0f, 2000.0f, 3000.0f, 5000.0f, 10000.0f })
    {
        const bool major = juce::exactlyEqual (f, 100.0f) || juce::exactlyEqual (f, 1000.0f) || juce::exactlyEqual (f, 10000.0f);
        g.setColour (major ? Theme::grid.brighter (0.25f) : Theme::grid);
        g.drawVerticalLine (roundToInt (xForFreq (f)), 2.0f, h - 2.0f);
    }
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        g.setColour (std::abs (db) < 0.01f ? Theme::grid.brighter (0.5f) : Theme::grid);
        g.drawHorizontalLine (roundToInt (yForDb (db)), 2.0f, w - 2.0f);
        g.setColour (Theme::textFaint);
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (w - 28.0f, yForDb (db) - 12.0f, 24.0f, 11.0f),
                    Justification::right);
    }
    struct GridLabel { float f; const char* t; };
    for (auto gl : { GridLabel { 100.0f, "100" }, GridLabel { 1000.0f, "1k" }, GridLabel { 10000.0f, "10k" } })
    {
        g.setColour (Theme::textFaint);
        g.drawText (gl.t, Rectangle<float> (xForFreq (gl.f) + 3.0f, h - 14.0f, 30.0f, 11.0f), Justification::left);
    }

    const double sr = processor.getCurrentSampleRate() > 0.0 ? processor.getCurrentSampleRate() : 48000.0;

    // Analizador (detrás de la curva): salida rellena, entrada como línea
    if (processor.analyzerEnabled.load() && post.has)
    {
        g.setGradientFill (ColourGradient (Theme::textDim.withAlpha (0.28f), 0, 0, Theme::textDim.withAlpha (0.04f), 0, h, false));
        g.fillPath (spectrumPath (post, w, h, sr, true));
        if (pre.has)
        {
            g.setColour (Theme::textFaint.withAlpha (0.8f));
            g.strokePath (spectrumPath (pre, w, h, sr, false), PathStrokeType (1.0f));
        }
    }

    // Curva del EQ (mismos coeficientes que el audio)
    const bool on = eqOn->load() > 0.5f;
    const int mode = juce::jlimit (0, 2, (int) processor.apvts.getRawParameterValue (ID::eqMode)->load());
    const auto params = currentParams();
    std::array<cs::BiquadCoeffs, 4> coeffs, dynCoeffs;
    bool anyDyn = false;
    for (int b = 0; b < 4; ++b)
    {
        coeffs[(size_t) b] = cs::Equalizer::coeffsForBand (b, params.bands[(size_t) b], sr, mode);
        auto dynBand = params.bands[(size_t) b];
        const float dg = processor.getEqDynamicGainDb (b);
        anyDyn |= std::abs (dg) > 0.05f;
        dynBand.gainDb += dg;
        dynCoeffs[(size_t) b] = cs::Equalizer::coeffsForBand (b, dynBand, sr, mode);
    }

    Path curve;
    const int steps = (int) w;
    for (int i = 0; i <= steps; ++i)
    {
        const float x = w * (float) i / (float) steps;
        const double f = freqForX (x);
        double mag = 1.0;
        if (on && f < sr * 0.5)
            for (auto& c : coeffs) mag *= c.magnitudeAt (f, sr);
        const float y = yForDb ((float) Decibels::gainToDecibels (mag, -60.0));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }

    const auto col = on ? Theme::eq : Theme::textFaint;
    Path fill (curve);
    fill.lineTo (w, yForDb (0.0f));
    fill.lineTo (0.0f, yForDb (0.0f));
    fill.closeSubPath();
    g.setColour (col.withAlpha (0.13f));
    g.fillPath (fill);
    g.setColour (col.withAlpha (0.35f));
    g.strokePath (curve, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (col);
    g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

    // Curva dinámica en vivo (lo que el EQ dinámico está haciendo ahora mismo)
    if (on && anyDyn)
    {
        Path dyn;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = w * (float) i / (float) steps;
            const double f = freqForX (x);
            double mag = 1.0;
            if (f < sr * 0.5)
                for (auto& c : dynCoeffs) mag *= c.magnitudeAt (f, sr);
            const float y = yForDb ((float) Decibels::gainToDecibels (mag, -60.0));
            if (i == 0) dyn.startNewSubPath (x, y); else dyn.lineTo (x, y);
        }
        g.setColour (Theme::warn);
        const float dash[] = { 4.0f, 3.0f };
        PathStrokeType stroke (1.6f);
        Path dashed;
        stroke.createDashedStroke (dashed, dyn, dash, 2);
        g.fillPath (dashed);
    }

    // Nodos
    for (int b = 0; b < 4; ++b)
    {
        const auto p = nodePosition (b);
        const bool active = b == hoverNode || b == dragNode;
        const float rad = active ? 8.0f : 6.5f;
        g.setColour (Theme::display);
        g.fillEllipse (p.x - rad - 1.5f, p.y - rad - 1.5f, (rad + 1.5f) * 2.0f, (rad + 1.5f) * 2.0f);
        g.setColour (active ? col.brighter (0.3f) : col);
        g.fillEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (Theme::background);
        g.setFont (Theme::font (9.5f, true));
        g.drawText (String (b + 1), Rectangle<float> (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f), Justification::centred);

        if (active)
        {
            const auto& band = params.bands[(size_t) b];
            String info = (band.freq < 1000.0f ? String (roundToInt (band.freq)) + " Hz" : String (band.freq / 1000.0f, 2) + " kHz")
                          + "   " + (band.gainDb > 0 ? "+" : "") + String (band.gainDb, 1) + " dB";
            if (bands[(size_t) b].q != nullptr) info << "   Q " << String (band.q, 2);
            const float tw = 150.0f;
            auto box = Rectangle<float> (jlimit (4.0f, w - tw - 4.0f, p.x - tw * 0.5f), p.y < h * 0.5f ? p.y + 14.0f : p.y - 34.0f, tw, 20.0f);
            g.setColour (Theme::panelTop.withAlpha (0.95f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (Theme::text);
            g.setFont (Theme::font (11.0f));
            g.drawText (info, box, Justification::centred);
        }
    }

    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
}

// =============================================================================
//  CompDisplay
// =============================================================================
CompDisplay::CompDisplay (ChannelStripProcessor& p) : processor (p)
{
    setTooltip (juce::String::fromUTF8 ("Izquierda: curva de transferencia (entrada \xe2\x86\x92 salida) con el nivel actual.\n"
                                        "Derecha: reducci\xc3\xb3n de ganancia de los \xc3\xbaltimos 5 segundos."));
}

void CompDisplay::pushGainReduction (float grDb)
{
    currentGr = grDb > currentGr ? juce::jmin (0.0f, currentGr + 0.6f) : grDb;
    grHistory[(size_t) grPos] = grDb;
    grPos = (grPos + 1) % (int) grHistory.size();
    repaint();
}

void CompDisplay::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::display);
    g.fillRoundedRectangle (r, 6.0f);

    auto& s = processor.apvts;
    const bool on   = s.getRawParameterValue (ID::compOn)->load() > 0.5f;
    const float thr = s.getRawParameterValue (ID::compThresh)->load();
    float ratio     = s.getRawParameterValue (ID::compRatio)->load();
    if (ratio >= 19.95f) ratio = 1000.0f;
    const float knee = s.getRawParameterValue (ID::compKnee)->load();
    const auto col = on ? Theme::comp : Theme::textFaint;

    // ---- Curva de transferencia (cuadrado izquierdo)
    auto sq = r.removeFromLeft (r.getHeight()).reduced (8.0f);
    const float lo = -60.0f;
    auto px = [&] (float db) { return sq.getX() + (db - lo) / -lo * sq.getWidth(); };
    auto py = [&] (float db) { return sq.getBottom() - (db - lo) / -lo * sq.getHeight(); };

    g.setColour (Theme::grid);
    for (float db : { -48.0f, -36.0f, -24.0f, -12.0f })
    {
        g.drawVerticalLine (roundToInt (px (db)), sq.getY(), sq.getBottom());
        g.drawHorizontalLine (roundToInt (py (db)), sq.getX(), sq.getRight());
    }
    g.setColour (Theme::textFaint.withAlpha (0.5f));
    g.drawLine (px (lo), py (lo), px (0), py (0), 1.0f);   // diagonal 1:1

    Path curve;
    for (int i = 0; i <= 60; ++i)
    {
        const float x = lo + (float) i;
        const float y = cs::Compressor::staticCurve (x, thr, ratio, knee);
        if (i == 0) curve.startNewSubPath (px (x), py (y)); else curve.lineTo (px (x), py (jmax (lo, y)));
    }
    g.setColour (col);
    g.strokePath (curve, PathStrokeType (2.0f));

    // Umbral
    g.setColour (col.withAlpha (0.35f));
    const float dash[] = { 3.0f, 3.0f };
    g.drawDashedLine (Line<float> (px (thr), sq.getY(), px (thr), sq.getBottom()), dash, 2, 1.0f);

    // Nivel actual
    const float level = processor.meterCompLevel.load();
    if (on && level > lo)
    {
        const float lx = jmin (0.0f, level);
        const float ly = cs::Compressor::staticCurve (lx, thr, ratio, knee);
        g.setColour (Theme::text);
        g.fillEllipse (px (lx) - 3.5f, py (ly) - 3.5f, 7.0f, 7.0f);
    }
    g.setColour (Theme::panelEdge);
    g.drawRect (sq, 1.0f);

    // ---- Historial de GR (derecha)
    auto hist = r.reduced (8.0f);
    hist.removeFromLeft (2.0f);
    const float maxGr = 24.0f;
    auto hy = [&] (float gr) { return hist.getY() + jlimit (0.0f, 1.0f, -gr / maxGr) * hist.getHeight(); };

    g.setColour (Theme::grid);
    for (float gr : { -6.0f, -12.0f, -18.0f })
        g.drawHorizontalLine (roundToInt (hy (gr)), hist.getX(), hist.getRight());

    Path area;
    const int n = (int) grHistory.size();
    area.startNewSubPath (hist.getX(), hist.getY());
    for (int i = 0; i < n; ++i)
    {
        const float v = grHistory[(size_t) ((grPos + i) % n)];
        area.lineTo (hist.getX() + hist.getWidth() * (float) i / (float) (n - 1), hy (v));
    }
    area.lineTo (hist.getRight(), hist.getY());
    area.closeSubPath();
    g.setColour (col.withAlpha (0.35f));
    g.fillPath (area);
    g.setColour (col);
    g.strokePath (area, PathStrokeType (1.2f));

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (9.5f));
    for (float gr : { -6.0f, -12.0f, -18.0f })
        g.drawText (String ((int) gr), Rectangle<float> (hist.getRight() - 24.0f, hy (gr) - 11.0f, 22.0f, 10.0f), Justification::right);

    g.setColour (on ? Theme::text : Theme::textFaint);
    g.setFont (Theme::font (13.0f, true));
    g.drawText ("GR " + String (currentGr, 1) + " dB", hist.removeFromBottom (18.0f), Justification::centredLeft);

    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
}

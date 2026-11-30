#include "Widgets.h"

// =============================================================================
//  ProSlider
// =============================================================================
ProSlider::ProSlider()
{
    setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 16);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setScrollWheelEnabled (true);
    setPopupDisplayEnabled (false, false, nullptr);
    applyDragMode();
}

void ProSlider::applyDragMode()
{
    setSliderStyle (dragMode == 0 ? juce::Slider::RotaryVerticalDrag
                  : dragMode == 2 ? juce::Slider::Rotary
                                  : juce::Slider::RotaryHorizontalVerticalDrag);
}

void ProSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick)
    {
        onRightClick();
        return;
    }

    // Opción/Alt + clic = valor por defecto (convención de Logic).
    if (e.mods.isAltDown() && e.mods.isLeftButtonDown() && isDoubleClickReturnEnabled())
    {
        setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
        return;
    }

    // Shift = ajuste fino (6x más preciso).
    setMouseDragSensitivity (e.mods.isShiftDown() ? 1500 : 250);
    juce::Slider::mouseDown (e);
}

// =============================================================================
//  Knob
// =============================================================================
Knob::Knob (APVTS& state, const char* paramId, const juce::String& labelText, juce::Colour accent,
            const juce::String& tooltip)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setTooltip (tooltip.isNotEmpty()
                       ? tooltip + "\n" + juce::String::fromUTF8 ("Shift: ajuste fino \xc2\xb7 Opci\xc3\xb3n-clic: valor por defecto")
                       : juce::String());
    addAndMakeVisible (slider);

    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (Theme::font (11.0f, true));
    label.setColour (juce::Label::textColourId, Theme::textDim);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    // Incluye automatización, texto del valor, doble clic = defecto y deshacer.
    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (14));
    r.removeFromBottom (2);
    slider.setBounds (r);
}

// =============================================================================
//  PowerButton
// =============================================================================
PowerButton::PowerButton (APVTS& state, const char* paramId, juce::Colour c, const juce::String& tooltip)
    : juce::Button ("power"), accent (c)
{
    setClickingTogglesState (true);
    setTooltip (tooltip);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
}

void PowerButton::paintButton (juce::Graphics& g, bool isHighlighted, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    const auto c = r.withSizeKeepingCentre (d, d);
    const bool on = getToggleState();

    g.setColour (on ? accent.withAlpha (0.18f) : Theme::control);
    g.fillEllipse (c);
    g.setColour (on ? accent.withAlpha (0.8f) : Theme::panelEdge.brighter (isHighlighted ? 0.3f : 0.0f));
    g.drawEllipse (c.reduced (0.5f), 1.0f);

    // Icono de encendido
    const auto ic = c.reduced (d * 0.27f);
    juce::Path p;
    p.addCentredArc (ic.getCentreX(), ic.getCentreY(), ic.getWidth() * 0.5f, ic.getHeight() * 0.5f, 0.0f,
                     juce::MathConstants<float>::pi * 0.22f, juce::MathConstants<float>::pi * 1.78f, true);
    p.startNewSubPath (ic.getCentreX(), ic.getY() - d * 0.04f);
    p.lineTo (ic.getCentreX(), ic.getCentreY());
    g.setColour (on ? accent : Theme::textFaint.brighter (isHighlighted ? 0.4f : 0.0f));
    g.strokePath (p, juce::PathStrokeType (juce::jmax (1.4f, d * 0.08f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// =============================================================================
//  IconButton
// =============================================================================
IconButton::IconButton (Icon i, const juce::String& tooltip) : juce::Button ("icon"), icon (i)
{
    setTooltip (tooltip);
}

juce::Path IconButton::makeIcon (Icon icon, juce::Rectangle<float> a)
{
    using namespace juce;
    Path p;
    const float cx = a.getCentreX(), cy = a.getCentreY(), s = jmin (a.getWidth(), a.getHeight()) * 0.5f;

    switch (icon)
    {
        case Icon::Undo:
        case Icon::Redo:
        {
            const float dir = icon == Icon::Undo ? 1.0f : -1.0f;
            p.addCentredArc (cx, cy + s * 0.15f, s * 0.7f, s * 0.6f, 0.0f,
                             dir > 0 ? -MathConstants<float>::pi * 0.55f : MathConstants<float>::pi * 0.55f,
                             dir > 0 ?  MathConstants<float>::pi * 0.6f  : -MathConstants<float>::pi * 0.6f, true);
            const float ax = cx - dir * s * 0.62f, ay = cy - s * 0.3f;
            p.startNewSubPath (ax + dir * s * 0.05f, ay - s * 0.38f);
            p.lineTo (ax - dir * s * 0.02f, ay + s * 0.02f);
            p.lineTo (ax + dir * s * 0.42f, ay + s * 0.08f);
            break;
        }
        case Icon::Save:
            p.addRoundedRectangle (cx - s * 0.7f, cy - s * 0.7f, s * 1.4f, s * 1.4f, s * 0.15f);
            p.addRectangle (cx - s * 0.38f, cy - s * 0.7f, s * 0.76f, s * 0.42f);
            p.addRectangle (cx - s * 0.42f, cy + s * 0.12f, s * 0.84f, s * 0.58f);
            break;
        case Icon::Prev:
            p.startNewSubPath (cx + s * 0.25f, cy - s * 0.55f);
            p.lineTo (cx - s * 0.3f, cy);
            p.lineTo (cx + s * 0.25f, cy + s * 0.55f);
            break;
        case Icon::Next:
            p.startNewSubPath (cx - s * 0.25f, cy - s * 0.55f);
            p.lineTo (cx + s * 0.3f, cy);
            p.lineTo (cx - s * 0.25f, cy + s * 0.55f);
            break;
        case Icon::Gear:
        {
            const int teeth = 8;
            for (int i = 0; i < teeth; ++i)
            {
                const float ang = MathConstants<float>::twoPi * (float) i / teeth;
                Path t;
                t.addRoundedRectangle (-s * 0.13f, -s * 0.8f, s * 0.26f, s * 0.4f, s * 0.05f);
                p.addPath (t, AffineTransform::rotation (ang).translated (cx, cy));
            }
            p.addEllipse (cx - s * 0.52f, cy - s * 0.52f, s * 1.04f, s * 1.04f);
            p.addEllipse (cx - s * 0.2f, cy - s * 0.2f, s * 0.4f, s * 0.4f);
            break;
        }
        case Icon::Copy:
            p.addRoundedRectangle (cx - s * 0.65f, cy - s * 0.35f, s * 0.95f, s * 1.0f, s * 0.12f);
            p.startNewSubPath (cx - s * 0.3f, cy - s * 0.55f);
            p.lineTo (cx - s * 0.3f, cy - s * 0.7f);
            p.lineTo (cx + s * 0.65f, cy - s * 0.7f);
            p.lineTo (cx + s * 0.65f, cy + s * 0.35f);
            p.lineTo (cx + s * 0.45f, cy + s * 0.35f);
            break;
        case Icon::Window:
            p.addRoundedRectangle (cx - s * 0.75f, cy - s * 0.6f, s * 1.5f, s * 1.2f, s * 0.12f);
            p.startNewSubPath (cx - s * 0.75f, cy - s * 0.28f);
            p.lineTo (cx + s * 0.75f, cy - s * 0.28f);
            break;
        case Icon::Close:
            p.startNewSubPath (cx - s * 0.45f, cy - s * 0.45f); p.lineTo (cx + s * 0.45f, cy + s * 0.45f);
            p.startNewSubPath (cx + s * 0.45f, cy - s * 0.45f); p.lineTo (cx - s * 0.45f, cy + s * 0.45f);
            break;
        case Icon::Menu:
            for (int i = -1; i <= 1; ++i)
            {
                p.startNewSubPath (cx - s * 0.6f, cy + (float) i * s * 0.4f);
                p.lineTo (cx + s * 0.6f, cy + (float) i * s * 0.4f);
            }
            break;
    }
    return p;
}

void IconButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isDown ? Theme::control.darker (0.2f) : (isHighlighted ? Theme::controlHi : Theme::control));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    const auto col = ! isEnabled() ? Theme::textFaint.withAlpha (0.5f)
                                   : (isHighlighted ? Theme::text : Theme::textDim);
    const auto area = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()) * 0.55f,
                                               juce::jmin (r.getWidth(), r.getHeight()) * 0.55f);
    auto path = makeIcon (icon, area);
    g.setColour (col);

    if (icon == Icon::Gear)
    {
        path.setUsingNonZeroWinding (false);
        g.fillPath (path);
    }
    else
    {
        g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// =============================================================================
//  ChipButton
// =============================================================================
ChipButton::ChipButton (APVTS& state, const char* paramId, const juce::String& buttonText, juce::Colour accent,
                        const juce::String& tooltip)
    : juce::TextButton (buttonText)
{
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setTooltip (tooltip);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
}

// =============================================================================
//  SegmentedChoice
// =============================================================================
SegmentedChoice::SegmentedChoice (APVTS& state, const char* paramId, juce::StringArray l, juce::Colour c,
                                  bool isVertical, const juce::String& tooltip)
    : labels (std::move (l)), accent (c), vertical (isVertical)
{
    setTooltip (tooltip);
    param = state.getParameter (paramId);
    jassert (param != nullptr);

    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        selected = juce::roundToInt (v);
        repaint();
    }, state.undoManager);
    attachment->sendInitialUpdate();
}

juce::Rectangle<float> SegmentedChoice::segmentBounds (int i) const
{
    auto r = getLocalBounds().toFloat();
    const int n = juce::jmax (1, labels.size());
    if (vertical)
    {
        const float h = r.getHeight() / (float) n;
        return { r.getX(), r.getY() + h * (float) i, r.getWidth(), h };
    }
    const float w = r.getWidth() / (float) n;
    return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
}

int SegmentedChoice::segmentAt (juce::Point<int> p) const
{
    for (int i = 0; i < labels.size(); ++i)
        if (segmentBounds (i).contains (p.toFloat()))
            return i;
    return -1;
}

void SegmentedChoice::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Theme::display);
    g.fillRoundedRectangle (r, 5.0f);

    for (int i = 0; i < labels.size(); ++i)
    {
        const auto s = segmentBounds (i).reduced (2.0f);
        const bool sel = i == selected;
        if (sel)
        {
            g.setColour (accent.withAlpha (isEnabled() ? 0.9f : 0.4f));
            g.fillRoundedRectangle (s, 4.0f);
        }
        else if (i == hovered)
        {
            g.setColour (Theme::controlHi);
            g.fillRoundedRectangle (s, 4.0f);
        }
        g.setColour (sel ? Theme::onAccent : (i == hovered ? Theme::text : Theme::textDim));
        g.setFont (Theme::font (juce::jmin (12.0f, s.getHeight() * 0.55f), true));
        g.drawFittedText (labels[i], s.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
    }

    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void SegmentedChoice::mouseDown (const juce::MouseEvent& e)
{
    const int i = segmentAt (e.getPosition());
    if (i >= 0 && i != selected && attachment != nullptr)
        attachment->setValueAsCompleteGesture ((float) i);
}

void SegmentedChoice::mouseMove (const juce::MouseEvent& e)
{
    const int i = segmentAt (e.getPosition());
    if (i != hovered) { hovered = i; repaint(); }
}

void SegmentedChoice::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

// =============================================================================
//  StereoMeter
// =============================================================================
void StereoMeter::updateChannel (Channel& c, float peak, float rms)
{
    const float pDb = juce::Decibels::gainToDecibels (peak, -100.0f);
    const float rDb = juce::Decibels::gainToDecibels (rms,  -100.0f);

    c.peakDb = pDb > c.peakDb ? pDb : juce::jmax (pDb, c.peakDb - 1.6f);   // caída ~48 dB/s
    c.rmsDb  = rDb;
    if (pDb > c.holdDb)          { c.holdDb = pDb; c.holdFrames = 50; }
    else if (--c.holdFrames < 0) { c.holdDb = juce::jmax (c.peakDb, c.holdDb - 0.8f); }
    c.maxDb = juce::jmax (c.maxDb, pDb);
    if (peak >= 0.999f) c.clipped = true;
}

void StereoMeter::update (float peakL, float peakR, float rmsL, float rmsR)
{
    updateChannel (ch[0], peakL, rmsL);
    updateChannel (ch[1], peakR, rmsR);
    repaint();
}

void StereoMeter::resetHold()
{
    for (auto& c : ch) { c.maxDb = -100.0f; c.clipped = false; c.holdDb = -100.0f; }
    repaint();
}

void StereoMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto readout = r.removeFromBottom (16.0f);
    auto captionArea = r.removeFromBottom (14.0f);
    auto bars = r;

    const float barGap = 3.0f;
    const float barW = (bars.getWidth() - barGap) * 0.5f;

    for (int i = 0; i < 2; ++i)
    {
        auto b = juce::Rectangle<float> (bars.getX() + (float) i * (barW + barGap), bars.getY(), barW, bars.getHeight());
        auto led = b.removeFromTop (5.0f);
        b.removeFromTop (2.0f);

        g.setColour (ch[i].clipped ? Theme::danger : Theme::display);
        g.fillRoundedRectangle (led, 1.5f);

        g.setColour (Theme::display);
        g.fillRoundedRectangle (b, 2.0f);

        auto yFor = [&] (float db) { return b.getBottom() - dbToNorm (db) * b.getHeight(); };

        juce::ColourGradient grad (Theme::good, 0.0f, b.getBottom(), Theme::danger, 0.0f, b.getY(), false);
        grad.addColour (dbToNorm (-12.0f), Theme::good.interpolatedWith (Theme::warn, 0.4f));
        grad.addColour (dbToNorm (-3.0f),  Theme::warn);

        // Pico (tenue) y RMS (sólido)
        const float yp = yFor (ch[i].peakDb);
        g.setGradientFill (grad);
        g.setOpacity (0.35f);
        g.fillRect (juce::Rectangle<float> (b.getX(), yp, b.getWidth(), b.getBottom() - yp));
        g.setOpacity (1.0f);
        const float yr = yFor (ch[i].rmsDb);
        g.setGradientFill (grad);
        g.fillRect (juce::Rectangle<float> (b.getX(), yr, b.getWidth(), b.getBottom() - yr));

        // Retención de pico
        if (ch[i].holdDb > -60.0f)
        {
            g.setColour (ch[i].holdDb > -0.1f ? Theme::danger : Theme::text);
            g.fillRect (b.getX(), yFor (ch[i].holdDb) - 1.0f, b.getWidth(), 2.0f);
        }
    }

    g.setColour (Theme::textDim);
    g.setFont (Theme::font (10.0f, true));
    g.drawText (caption, captionArea, juce::Justification::centred);

    const float maxDb = juce::jmax (ch[0].maxDb, ch[1].maxDb);
    g.setColour (maxDb > -0.1f ? Theme::danger : Theme::text);
    g.setFont (Theme::font (11.0f));
    g.drawText (maxDb <= -99.0f ? juce::String::fromUTF8 ("\xe2\x80\x93\xe2\x88\x9e") : juce::String (maxDb, 1),
                readout, juce::Justification::centred);
}

void HBar::setValueDb (float db)
{
    const float v = juce::jmin (0.0f, db);
    value = v < value ? v : juce::jmin (0.0f, value + 0.7f);   // caída suave
    repaint();
}

void HBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::display);
    g.fillRoundedRectangle (r, 3.0f);
    const float norm = juce::jlimit (0.0f, 1.0f, -value / range);
    auto fill = r.reduced (2.0f);
    fill = right ? fill.removeFromRight (fill.getWidth() * norm) : fill.removeFromLeft (fill.getWidth() * norm);
    g.setColour (colour);
    g.fillRoundedRectangle (fill, 2.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
}

void CorrelationBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto label = r.removeFromBottom (12.0f);
    g.setColour (Theme::display);
    g.fillRoundedRectangle (r, 3.0f);

    const float cx = r.getCentreX();
    g.setColour (Theme::grid.brighter (0.3f));
    g.drawVerticalLine (juce::roundToInt (cx), r.getY(), r.getBottom());

    const float x = cx + juce::jlimit (-1.0f, 1.0f, value) * (r.getWidth() * 0.5f - 3.0f);
    const auto col = value < 0.0f ? Theme::danger : (value < 0.3f ? Theme::warn : Theme::good);
    g.setColour (col.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (cx, x), r.getY() + 3.0f, juce::jmax (cx, x), r.getBottom() - 3.0f));
    g.setColour (col);
    g.fillRoundedRectangle (x - 2.0f, r.getY() + 2.0f, 4.0f, r.getHeight() - 4.0f, 1.5f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (9.0f));
    g.drawText ("-1", label, juce::Justification::centredLeft);
    g.drawText ("FASE", label, juce::Justification::centred);
    g.drawText ("+1", label, juce::Justification::centredRight);
}

void MeterScale::paint (juce::Graphics& g)
{
    // Debe coincidir con la geometría de las barras de StereoMeter (LED 5 + 2, pie 30).
    auto r = getLocalBounds().toFloat();
    r.removeFromBottom (30.0f);
    r.removeFromTop (7.0f);

    g.setFont (Theme::font (9.5f));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        const float y = r.getBottom() - StereoMeter::dbToNorm (db) * r.getHeight();
        g.setColour (std::abs (db) < 0.01f ? Theme::textDim : Theme::textFaint);
        g.drawText (db > 0 ? "+" + juce::String ((int) db) : juce::String ((int) db),
                    juce::Rectangle<float> (r.getX(), y - 6.0f, r.getWidth(), 12.0f), juce::Justification::centred);
    }
}

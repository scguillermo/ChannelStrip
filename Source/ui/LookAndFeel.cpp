#include "LookAndFeel.h"

ProLookAndFeel::ProLookAndFeel()
{
   #if JUCE_MAC
    setDefaultSansSerifTypefaceName ("Helvetica Neue");
   #endif
    refreshColours();
}

void ProLookAndFeel::refreshColours()
{
    setColour (juce::ResizableWindow::backgroundColourId, Theme::background);

    setColour (juce::Slider::textBoxTextColourId,       Theme::text);
    setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId,  Theme::controlHi);

    setColour (juce::Label::textColourId,            Theme::textDim);
    setColour (juce::Label::textWhenEditingColourId, Theme::text);
    setColour (juce::Label::outlineWhenEditingColourId, Theme::panelEdge);

    setColour (juce::TextEditor::backgroundColourId,     Theme::display);
    setColour (juce::TextEditor::textColourId,           Theme::text);
    setColour (juce::TextEditor::outlineColourId,        Theme::panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, Theme::insert);
    setColour (juce::TextEditor::highlightColourId,      Theme::insert.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId,      Theme::text);

    setColour (juce::ComboBox::backgroundColourId, Theme::control);
    setColour (juce::ComboBox::outlineColourId,    Theme::panelEdge);
    setColour (juce::ComboBox::textColourId,       Theme::text);
    setColour (juce::ComboBox::arrowColourId,      Theme::textDim);

    setColour (juce::PopupMenu::backgroundColourId,            Theme::panelTop);
    setColour (juce::PopupMenu::textColourId,                  Theme::text);
    setColour (juce::PopupMenu::headerTextColourId,            Theme::textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::controlHi);
    setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);

    setColour (juce::TextButton::buttonColourId,  Theme::control);
    setColour (juce::TextButton::buttonOnColourId, Theme::insert);
    setColour (juce::TextButton::textColourOffId, Theme::textDim);
    setColour (juce::TextButton::textColourOnId,  Theme::onAccent);

    setColour (juce::TooltipWindow::backgroundColourId, Theme::panelTop);
    setColour (juce::TooltipWindow::textColourId,       Theme::text);
    setColour (juce::TooltipWindow::outlineColourId,    Theme::panelEdge);

    setColour (juce::ScrollBar::thumbColourId, Theme::controlHi);
}

// -----------------------------------------------------------------------------
void ProLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider& slider)
{
    using namespace juce;

    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float r     = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  c     = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool  on    = slider.isEnabled();
    const auto  accent = slider.findColour (Slider::rotarySliderFillColourId).withMultipliedAlpha (on ? 1.0f : 0.35f);

    // Escala exterior (11 marcas)
    g.setColour (Theme::textFaint.withAlpha (0.7f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const float len = (i == 0 || i == 5 || i == 10) ? r * 0.11f : r * 0.06f;
        const Point<float> p1 = c.getPointOnCircumference (r - len, a);
        const Point<float> p2 = c.getPointOnCircumference (r, a);
        g.drawLine ({ p1, p2 }, i % 5 == 0 ? 1.4f : 1.0f);
    }

    // Pista y arco de valor (los parámetros bipolares arrancan en el centro)
    const float trackR = r * 0.80f;
    const float lineW  = jmax (2.0f, r * 0.085f);

    Path track;
    track.addCentredArc (c.x, c.y, trackR, trackR, 0.0f, startAngle, endAngle, true);
    g.setColour (Theme::track);
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float fromAngle = bipolar ? startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                                    : startAngle;

    if (std::abs (angle - fromAngle) > 0.002f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, trackR, trackR, 0.0f, jmin (fromAngle, angle), jmax (fromAngle, angle), true);
        g.setColour (accent.withAlpha (on ? 0.22f : 0.08f));
        g.strokePath (arc, PathStrokeType (lineW * 2.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (arc, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Cuerpo de la perilla
    const float kr = r * 0.62f;
    g.setColour (Colours::black.withAlpha (Theme::current == 3 ? 0.18f : 0.55f));
    g.fillEllipse (c.x - kr - 1.0f, c.y - kr + 1.5f, kr * 2.0f + 2.0f, kr * 2.0f + 2.0f);

    ColourGradient body (Theme::knobTop, c.x, c.y - kr, Theme::knobBottom, c.x, c.y + kr, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

    ColourGradient face (Theme::knobTop.interpolatedWith (Theme::knobBottom, 0.35f), c.x, c.y - kr * 0.7f,
                         Theme::knobBottom.interpolatedWith (Theme::knobTop, 0.15f), c.x, c.y + kr * 0.7f, false);
    g.setGradientFill (face);
    const float fr = kr * 0.86f;
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);

    g.setColour (Theme::knobBottom.darker (0.6f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.06f));
    g.drawEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f, 1.0f);

    // Indicador
    const Point<float> p1 = c.getPointOnCircumference (kr * 0.30f, angle);
    const Point<float> p2 = c.getPointOnCircumference (kr * 0.82f, angle);
    g.setColour (on ? Theme::text : Theme::textFaint);
    g.drawLine ({ p1, p2 }, jmax (2.0f, r * 0.075f));
}

juce::Label* ProLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Theme::font (12.0f));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::textColourId,               Theme::text);
    l->setColour (juce::Label::backgroundColourId,         juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId,            juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundWhenEditingColourId, Theme::display);
    l->setColour (juce::Label::outlineWhenEditingColourId, s.findColour (juce::Slider::rotarySliderFillColourId));
    l->setColour (juce::TextEditor::textColourId,          Theme::text);
    l->setColour (juce::TextEditor::highlightColourId,     Theme::insert.withAlpha (0.4f));
    return l;
}

juce::Slider::SliderLayout ProLookAndFeel::getSliderLayout (juce::Slider& s)
{
    // Perilla arriba, valor debajo, sin solaparse.
    juce::Slider::SliderLayout layout;
    auto r = s.getLocalBounds();
    layout.textBoxBounds = r.removeFromBottom (16);
    layout.sliderBounds  = r;
    return layout;
}

// -----------------------------------------------------------------------------
void ProLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& backgroundColour,
                                           bool isHighlighted, bool isDown)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float corner = juce::jmin (5.0f, r.getHeight() * 0.3f);

    auto col = backgroundColour;
    if (! b.isEnabled())    col = col.withMultipliedAlpha (0.5f);
    else if (isDown)        col = col.darker (0.25f);
    else if (isHighlighted) col = col.brighter (0.10f);

    g.setColour (col);
    g.fillRoundedRectangle (r, corner);

    if (! b.getToggleState())
    {
        g.setColour (Theme::panelEdge.brighter (isHighlighted ? 0.25f : 0.0f));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }
}

void ProLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto col = b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                        .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f);
    g.setColour (col);
    g.setFont (Theme::font (juce::jmin (13.0f, (float) b.getHeight() * 0.48f), true));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), juce::Justification::centred, 1, 0.8f);
}

// -----------------------------------------------------------------------------
void ProLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                   int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path chevron;
    const float cx = (float) width - 14.0f, cy = (float) height * 0.5f;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (chevron, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font ProLookAndFeel::getComboBoxFont (juce::ComboBox& b)
{
    return Theme::font (juce::jmin (14.0f, (float) b.getHeight() * 0.5f));
}

juce::Font ProLookAndFeel::getPopupMenuFont()
{
    return Theme::font (14.0f);
}

void ProLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Theme::panelTop);
    g.setColour (Theme::panelEdge);
    g.drawRect (0, 0, width, height);
}

juce::Rectangle<int> ProLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                       juce::Rectangle<int> parentArea)
{
    juce::TextLayout tl;
    juce::AttributedString s;
    s.append (tipText, Theme::font (13.0f), Theme::text);
    tl.createLayoutWithBalancedLineLengths (s, 320.0f);

    const int w = (int) (tl.getWidth() + 18.0f), h = (int) (tl.getHeight() + 12.0f);
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6)  : screenPos.y + 6,
                                 w, h).constrainedWithin (parentArea);
}

void ProLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height);
    g.setColour (Theme::panelTop);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);

    juce::AttributedString s;
    s.append (text, Theme::font (13.0f), Theme::text);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, 320.0f);
    tl.draw (g, r.reduced (9.0f, 6.0f));
}

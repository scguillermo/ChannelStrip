#include "ChainBar.h"

namespace
{
    juce::String u (const char* s) { return juce::String::fromUTF8 (s); }
    constexpr float kLabelW = 70.0f, kFixedW = 56.0f, kChipW = 82.0f, kArrow = 12.0f, kH = 30.0f;
}

ChainBar::ChainBar (ChannelStripProcessor& p)
    : processor (p),
      deltaButton (p.apvts, ID::delta, u ("\xce\x94 DELTA"), Theme::warn,
                   u ("Escuchar solo lo que el plugin a\xc3\xb1" "ade o quita (procesado \xe2\x88\x92 original). Tecla D")),
      matchButton (p.apvts, ID::levelMatch, "LEVEL MATCH", Theme::insert,
                   u ("Al activar BYPASS, la se\xc3\xb1" "al original suena al mismo volumen que la procesada: comparas el sonido, no el nivel"))
{
    order = p.getChainOrder();
    setTooltip (u ("Arrastra los m\xc3\xb3" "dulos para cambiar el orden de la cadena. Clic en el punto: encender/apagar"));

    addAndMakeVisible (deltaButton);
    addAndMakeVisible (matchButton);

    const char* q[4] = { "1x", "2x", "4x", "8x" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = qualityButtons[(size_t) i];
        b.setButtonText (q[i]);
        b.setColour (juce::TextButton::buttonOnColourId, Theme::sat);
        b.setTooltip (u ("Sobremuestreo del saturador. M\xc3\xa1s alto = menos aliasing y m\xc3\xa1s CPU. La latencia no cambia"));
        b.onClick = [this, i] { processor.setQuality (i); processor.settings->set (GlobalSettings::kQuality, i); tick(); };
        addAndMakeVisible (b);
    }
    ecoButton.setClickingTogglesState (true);
    ecoButton.setColour (juce::TextButton::buttonOnColourId, Theme::good);
    ecoButton.setTooltip (u ("Modo Eco: sin sobremuestreo ni analizador, para sesiones grandes"));
    ecoButton.onClick = [this] { processor.setEcoMode (ecoButton.getToggleState()); };
    addAndMakeVisible (ecoButton);
}

juce::String ChainBar::moduleName (int m)
{
    switch (m)
    {
        case Module::Gate:      return "PUERTA";
        case Module::Transient: return "TRANSIENT";
        case Module::Eq:        return "EQ";
        case Module::Comp:      return "COMP";
        case Module::Sat:       return "SAT";
        case Module::InsertA:   return "INS A";
        case Module::InsertB:   return "INS B";
        default:                return {};
    }
}

juce::Colour ChainBar::moduleColour (int m)
{
    switch (m)
    {
        case Module::Gate:      return Theme::gate;
        case Module::Transient: return Theme::trans;
        case Module::Eq:        return Theme::eq;
        case Module::Comp:      return Theme::comp;
        case Module::Sat:       return Theme::sat;
        default:                return Theme::insert;
    }
}

bool ChainBar::moduleOn (int m) const
{
    auto v = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load() > 0.5f; };
    switch (m)
    {
        case Module::Gate:      return v (ID::gateOn);
        case Module::Transient: return v (ID::trOn);
        case Module::Eq:        return v (ID::eqOn);
        case Module::Comp:      return v (ID::compOn);
        case Module::Sat:       return v (ID::satOn);
        case Module::InsertA:   return v (ID::slotPreOn)  && processor.getSlot (0).hasPlugin();
        case Module::InsertB:   return v (ID::slotPostOn) && processor.getSlot (1).hasPlugin();
        default:                return false;
    }
}

void ChainBar::toggleModule (int m)
{
    const char* id = m == Module::Gate ? ID::gateOn : m == Module::Transient ? ID::trOn : m == Module::Eq ? ID::eqOn
                   : m == Module::Comp ? ID::compOn : m == Module::Sat ? ID::satOn : m == Module::InsertA ? ID::slotPreOn : ID::slotPostOn;
    if (auto* p = processor.apvts.getParameter (id))
    {
        processor.undoManager.beginNewTransaction();
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

juce::Rectangle<float> ChainBar::fixedRect (int which) const
{
    const float y = ((float) getHeight() - kH) * 0.5f;
    const float x0 = kLabelW;
    if (which == 0) return { x0, y, kFixedW, kH };
    const float afterChips = x0 + kFixedW + kArrow + Module::count * (kChipW + kArrow);
    if (which == 1) return { afterChips, y, kFixedW, kH };
    return { afterChips + kFixedW + kArrow, y, kFixedW - 8.0f, kH };
}

juce::Rectangle<float> ChainBar::slotRect (int i) const
{
    const float y = ((float) getHeight() - kH) * 0.5f;
    return { kLabelW + kFixedW + kArrow + (float) i * (kChipW + kArrow), y, kChipW, kH };
}

int ChainBar::slotAt (float x) const
{
    for (int i = 0; i < Module::count; ++i)
    {
        auto r = slotRect (i);
        if (x < r.getRight() + kArrow * 0.5f) return i;
    }
    return Module::count - 1;
}

void ChainBar::tick()
{
    if (dragIndex < 0)
        order = processor.getChainOrder();

    const int q = processor.getQuality();
    for (int i = 0; i < 4; ++i)
        qualityButtons[(size_t) i].setToggleState (i == q, juce::dontSendNotification);
    ecoButton.setToggleState (processor.getEcoMode(), juce::dontSendNotification);

    cpuDisplay = 0.85 * cpuDisplay + 0.15 * processor.getCpuLoad();
    repaint();
}

juce::String ChainBar::chainDescription() const
{
    juce::StringArray names { "PRE" };
    for (int m : order) names.add (moduleName (m));
    names.add ("LIM");
    return names.joinIntoString (u (" \xe2\x86\x92 "));
}

void ChainBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::panelTop, 0, 0, Theme::panelBottom, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f, true));
    g.drawText ("CADENA", juce::Rectangle<float> (14.0f, 0, kLabelW - 14.0f, r.getHeight()), juce::Justification::centredLeft);

    auto drawArrow = [&] (float x)
    {
        const float cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath (x + 3.0f, cy - 3.5f);
        p.lineTo (x + kArrow - 4.0f, cy);
        p.lineTo (x + 3.0f, cy + 3.5f);
        g.setColour (Theme::textFaint);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    };

    auto drawChip = [&] (juce::Rectangle<float> c, const juce::String& text, juce::Colour col, bool on, bool movable, bool lifted, bool hovered)
    {
        if (lifted)
        {
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.fillRoundedRectangle (c.translated (0, 3), 6.0f);
        }
        g.setColour (lifted ? Theme::controlHi.brighter (0.1f) : (hovered ? Theme::controlHi : Theme::control));
        g.fillRoundedRectangle (c, 6.0f);
        g.setColour (on ? col : Theme::panelEdge);
        g.drawRoundedRectangle (c.reduced (0.5f), 6.0f, on ? 1.5f : 1.0f);

        // Punto de encendido
        auto dot = juce::Rectangle<float> (c.getX() + 8.0f, c.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (on ? col : Theme::textFaint.withAlpha (0.5f));
        if (on) g.fillEllipse (dot); else g.drawEllipse (dot, 1.2f);

        g.setColour (on ? Theme::text : Theme::textFaint);
        g.setFont (Theme::font (11.0f, true));
        g.drawFittedText (text, c.withTrimmedLeft (20.0f).withTrimmedRight (movable ? 12.0f : 4.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);

        if (movable)   // asa de arrastre
        {
            g.setColour (Theme::textFaint.withAlpha (0.6f));
            for (int k = 0; k < 3; ++k)
                g.fillRect (c.getRight() - 9.0f, c.getCentreY() - 4.0f + (float) k * 3.0f, 4.0f, 1.2f);
        }
    };

    auto pre = fixedRect (0);
    drawChip (pre, "PRE", Theme::preamp, processor.apvts.getRawParameterValue (ID::preOn)->load() > 0.5f, false, false, false);
    drawArrow (pre.getRight());

    for (int i = 0; i < Module::count; ++i)
    {
        auto c = slotRect (i);
        drawArrow (c.getRight());
        if (i == dragIndex && dragged) continue;
        const int m = order[(size_t) i];
        drawChip (c, moduleName (m), moduleColour (m), moduleOn (m), true, false, i == hoverIndex);
    }

    auto lim = fixedRect (1);
    drawChip (lim, "LIMIT", Theme::limit, processor.apvts.getRawParameterValue (ID::limOn)->load() > 0.5f, false, false, false);
    drawArrow (lim.getRight());
    drawChip (fixedRect (2), "OUT", Theme::output, true, false, false, false);

    if (dragIndex >= 0 && dragged)
    {
        const int m = order[(size_t) dragIndex];
        auto c = slotRect (dragIndex).withX (dragX - grabOffset).translated (0, -2);
        drawChip (c, moduleName (m), moduleColour (m), moduleOn (m), true, true, false);
    }

    // CPU
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.0f, true));
    g.drawText ("CALIDAD", qualityLabelArea, juce::Justification::centredRight);
    const double cpu = cpuDisplay * 100.0;
    g.setColour (cpu > 70.0 ? Theme::danger : (cpu > 40.0 ? Theme::warn : Theme::textDim));
    g.setFont (Theme::font (11.5f, true));
    g.drawText ("CPU " + juce::String (cpu, cpu < 10.0 ? 1 : 0) + "%", cpuArea, juce::Justification::centredRight);
}

void ChainBar::resized()
{
    chainEnd = fixedRect (2).getRight();
    auto r = getLocalBounds().reduced (10, 7);
    r.removeFromLeft ((int) chainEnd + 6);

    cpuArea = r.removeFromRight (62);
    r.removeFromRight (8);
    ecoButton.setBounds (r.removeFromRight (44));
    r.removeFromRight (6);
    for (int i = 3; i >= 0; --i) { qualityButtons[(size_t) i].setBounds (r.removeFromRight (34)); r.removeFromRight (2); }
    qualityLabelArea = r.removeFromRight (52);
    r.removeFromRight (8);
    matchButton.setBounds (r.removeFromRight (100));
    r.removeFromRight (6);
    deltaButton.setBounds (r.removeFromRight (r.getWidth()));
}

void ChainBar::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < Module::count; ++i) if (slotRect (i).contains (e.position)) h = i;
    if (h != hoverIndex) { hoverIndex = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void ChainBar::mouseExit (const juce::MouseEvent&)
{
    hoverIndex = -1;
    repaint();
}

void ChainBar::mouseDown (const juce::MouseEvent& e)
{
    dragIndex = -1; dragged = false;

    // Puntos de encendido de PRE y LIMIT
    if (fixedRect (0).withWidth (20).contains (e.position)) { if (auto* p = processor.apvts.getParameter (ID::preOn)) p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); return; }
    if (fixedRect (1).withWidth (20).contains (e.position)) { if (auto* p = processor.apvts.getParameter (ID::limOn)) p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); return; }

    for (int i = 0; i < Module::count; ++i)
    {
        auto c = slotRect (i);
        if (! c.contains (e.position)) continue;
        if (e.position.x < c.getX() + 20.0f) { toggleModule (order[(size_t) i]); return; }
        dragIndex = i;
        grabOffset = e.position.x - c.getX();
        dragX = e.position.x;
        return;
    }
}

void ChainBar::mouseDrag (const juce::MouseEvent& e)
{
    if (dragIndex < 0) return;
    if (! dragged && e.getDistanceFromDragStart() < 4) return;
    dragged = true;
    dragX = juce::jlimit (slotRect (0).getX() + grabOffset, slotRect (Module::count - 1).getX() + grabOffset, e.position.x);

    const int target = slotAt (dragX - grabOffset + kChipW * 0.5f);
    if (target != dragIndex)
    {
        const int m = order[(size_t) dragIndex];
        std::vector<int> v (order.begin(), order.end());
        v.erase (v.begin() + dragIndex);
        v.insert (v.begin() + target, m);
        std::copy (v.begin(), v.end(), order.begin());
        dragIndex = target;
    }
    repaint();
}

void ChainBar::mouseUp (const juce::MouseEvent&)
{
    if (dragIndex >= 0 && dragged)
    {
        processor.setChainOrder (order);
        if (onStatus) onStatus (u ("Cadena: ") + chainDescription(), false);
    }
    dragIndex = -1; dragged = false;
    repaint();
}

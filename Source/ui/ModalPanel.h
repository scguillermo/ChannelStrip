// =============================================================================
//  ModalPanel.h — base para paneles que se abren sobre la interfaz (navegador
//  de presets, Match EQ, sesión): fondo oscurecido, tarjeta centrada, título,
//  cierre con Esc, con el botón ✕ o haciendo clic fuera.
// =============================================================================
#pragma once

#include "Theme.h"

class ModalPanel : public juce::Component
{
public:
    ModalPanel (juce::String panelTitle, int cardWidth, int cardHeight)
        : title (std::move (panelTitle)), cardW (cardWidth), cardH (cardHeight)
    {
        setVisible (false);
        setWantsKeyboardFocus (true);
        closeButton.setButtonText (juce::String::fromUTF8 ("\xe2\x9c\x95"));
        closeButton.setTooltip ("Cerrar (Esc)");
        closeButton.onClick = [this] { close(); };
        addAndMakeVisible (closeButton);
    }

    virtual void open()
    {
        setVisible (true);
        toFront (true);
        resized();
        grabKeyboardFocus();
    }

    virtual void close() { setVisible (false); if (onClose) onClose(); }
    std::function<void()> onClose;

    juce::Rectangle<int> card() const    { return getLocalBounds().withSizeKeepingCentre (cardW, cardH); }
    juce::Rectangle<int> content() const { return card().reduced (22, 0).withTrimmedTop (54).withTrimmedBottom (18); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        auto c = card().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (c.translated (0, 5).expanded (2), 12.0f);
        g.setColour (Theme::panelTop);
        g.fillRoundedRectangle (c, 12.0f);
        g.setColour (Theme::panelEdge);
        g.drawRoundedRectangle (c.reduced (0.5f), 12.0f, 1.0f);
        g.setColour (Theme::text);
        g.setFont (Theme::font (17.0f, true));
        g.drawText (title, card().reduced (22, 0).removeFromTop (54), juce::Justification::centredLeft);
        paintContent (g);
    }

    void resized() override
    {
        closeButton.setBounds (card().getRight() - 46, card().getY() + 12, 30, 30);
        layoutContent();
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { close(); return true; }
        return handleKey (k);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! card().contains (e.getPosition())) close();
    }

protected:
    virtual void paintContent (juce::Graphics&) {}
    virtual void layoutContent() {}
    virtual bool handleKey (const juce::KeyPress&) { return true; }   // modal: no deja pasar teclas

    juce::String title;
    int cardW, cardH;
    juce::TextButton closeButton;
};

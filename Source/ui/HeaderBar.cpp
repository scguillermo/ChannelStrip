#include "HeaderBar.h"

namespace { juce::String u (const char* s) { return juce::String::fromUTF8 (s); } }

HeaderBar::HeaderBar (ChannelStripProcessor& p)
    : processor (p),
      bypassButton (p.apvts, ID::bypass, "BYPASS", Theme::danger,
                    u ("Desactiva todo el plugin manteniendo la latencia (tecla B). Con LEVEL MATCH, al mismo volumen"))
{
    for (auto* b : { (juce::Component*) &prevButton, (juce::Component*) &nextButton, (juce::Component*) &saveButton,
                     (juce::Component*) &presetButton, (juce::Component*) &copyButton, (juce::Component*) &undoButton,
                     (juce::Component*) &redoButton, (juce::Component*) &linkButton, (juce::Component*) &gearButton,
                     (juce::Component*) &bypassButton })
        addAndMakeVisible (b);

    prevButton.onClick = [this] { processor.presets.loadPrevious(); refresh(); };
    nextButton.onClick = [this] { processor.presets.loadNext(); refresh(); };
    saveButton.onClick = [this] { save(); };

    presetButton.setTooltip (u ("Abrir el navegador de presets (b\xc3\xbasqueda, categor\xc3\xad" "as y favoritos)"));
    presetButton.onClick = [this] { if (onOpenBrowser) onOpenBrowser(); };
    presetButton.setColour (juce::TextButton::buttonColourId, Theme::display);
    presetButton.setColour (juce::TextButton::textColourOffId, Theme::text);

    for (int i = 0; i < 4; ++i)
    {
        auto& b = snapButtons[(size_t) i];
        b.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        b.setColour (juce::TextButton::buttonOnColourId, Theme::output);
        b.setTooltip (u ("Snapshot ") + b.getButtonText() + u (": guarda y compara ajustes distintos (tecla ") + juce::String (i + 1) + ")");
        b.onClick = [this, i] { processor.presets.selectSnapshot (i); refresh(); };
        addAndMakeVisible (b);
    }
    copyButton.onClick = [this] { showCopyMenu(); };

    undoButton.onClick = [this] { processor.undoManager.undo(); };
    redoButton.onClick = [this] { processor.undoManager.redo(); };

    linkButton.setTooltip (u ("Grupos enlazados y vista de todas las instancias de la sesi\xc3\xb3n"));
    linkButton.setColour (juce::TextButton::buttonOnColourId, Theme::insert);
    linkButton.onClick = [this] { if (onOpenSession) onOpenSession(); };

    gearButton.onClick = [this] { if (onSettings) onSettings (&gearButton); };

    refresh();
}

void HeaderBar::refresh()
{
    auto& pm = processor.presets;
    presetButton.setButtonText (pm.getCurrentPresetName() + (pm.isDirty() ? " *" : ""));
    for (int i = 0; i < 4; ++i)
    {
        auto& b = snapButtons[(size_t) i];
        b.setToggleState (pm.getActiveSnapshot() == i, juce::dontSendNotification);
        b.setColour (juce::TextButton::textColourOffId, pm.snapshotIsEmpty (i) ? Theme::textFaint : Theme::textDim);
    }
    undoButton.setEnabled (processor.undoManager.canUndo());
    redoButton.setEnabled (processor.undoManager.canRedo());

    const int g = processor.getLinkGroup();
    linkButton.setButtonText (g == 0 ? "LINK" : "LINK " + juce::String (g));
    linkButton.setToggleState (g > 0, juce::dontSendNotification);
}

void HeaderBar::showCopyMenu()
{
    auto& pm = processor.presets;
    juce::PopupMenu menu;
    const auto from = juce::String::charToString ((juce::juce_wchar) ('A' + pm.getActiveSnapshot()));
    menu.addSectionHeader ("Copiar " + from + " en...");
    for (int i = 0; i < 4; ++i)
        if (i != pm.getActiveSnapshot())
            menu.addItem (i + 1, juce::String::charToString ((juce::juce_wchar) ('A' + i)));

    juce::Component::SafePointer<HeaderBar> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copyButton), [safe, from] (int r)
    {
        if (safe == nullptr || r == 0) return;
        safe->processor.presets.copyActiveTo (r - 1);
        if (safe->onStatus) safe->onStatus (from + " copiado en " + juce::String::charToString ((juce::juce_wchar) ('A' + r - 1)), false);
        safe->refresh();
    });
}

void HeaderBar::save()
{
    auto& pm = processor.presets;
    if (! pm.isCurrentUserPreset()) { saveAs(); return; }

    const bool ok = pm.saveUserPreset (pm.getCurrentPresetName());
    if (onStatus) onStatus (ok ? "Preset guardado: " + pm.getCurrentPresetName() : u ("No se pudo guardar el preset"), ! ok);
    refresh();
}

void HeaderBar::saveAs()
{
    if (! askText) return;
    auto& pm = processor.presets;
    const auto suggestion = pm.isCurrentUserPreset() ? pm.getCurrentPresetName() : pm.getCurrentPresetName() + u (" (mi versi\xc3\xb3n)");

    juce::Component::SafePointer<HeaderBar> safe (this);
    askText ("Guardar preset", "Nombre del preset:", suggestion, [safe] (juce::String name)
    {
        if (safe == nullptr) return;
        name = PresetManager::sanitiseName (name);
        if (name.isEmpty()) return;

        auto doSave = [safe, name]
        {
            if (safe == nullptr) return;
            const bool ok = safe->processor.presets.saveUserPreset (name);
            if (safe->onStatus) safe->onStatus (ok ? "Preset guardado: " + name : u ("No se pudo guardar el preset"), ! ok);
            safe->refresh();
        };

        if (safe->processor.presets.getUserPresetNames().contains (name) && safe->askConfirm)
            safe->askConfirm ("Reemplazar preset", u ("Ya existe \"") + name + u ("\". \xc2\xbfReemplazarlo?"), doSave);
        else
            doSave();
    });
}

void HeaderBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::header.brighter (0.04f), 0, 0, Theme::header, 0, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (Theme::panelEdge);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, r.getWidth());

    // Logotipo
    auto logo = logoArea.toFloat();
    auto mark = logo.removeFromLeft (34.0f).withSizeKeepingCentre (32.0f, 32.0f);
    juce::ColourGradient grad (Theme::preamp, mark.getX(), mark.getY(), Theme::sat, mark.getRight(), mark.getBottom(), false);
    grad.addColour (0.35, Theme::eq);
    grad.addColour (0.65, Theme::comp);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (mark, 7.0f);
    g.setColour (juce::Colour (0xff0d0f12));
    for (int i = 0; i < 4; ++i)
    {
        const float x = mark.getX() + 7.0f + (float) i * 6.0f;
        const float y = mark.getY() + 8.0f + (float) ((i * 7) % 11);
        g.fillRoundedRectangle (x - 1.0f, mark.getY() + 6.0f, 2.0f, 20.0f, 1.0f);
        g.fillRoundedRectangle (x - 2.5f, y, 5.0f, 4.0f, 1.0f);
    }

    logo.removeFromLeft (10.0f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (18.0f, true));
    g.drawText ("CHANNEL STRIP", logo.removeFromTop (logo.getHeight() * 0.58f), juce::Justification::bottomLeft);
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f));
    g.drawText (juce::String (JucePlugin_Manufacturer).toUpperCase() + u ("  \xc2\xb7  v" JucePlugin_VersionString), logo, juce::Justification::topLeft);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.0f, true));
    g.drawText ("PRESET", prevButton.getX() - 54, prevButton.getY(), 48, prevButton.getHeight(), juce::Justification::centredRight);
    g.drawText ("SNAPSHOT", snapButtons[0].getX() - 70, snapButtons[0].getY(), 64, snapButtons[0].getHeight(), juce::Justification::centredRight);
}

void HeaderBar::resized()
{
    const int h = 30, y = (getHeight() - h) / 2;
    logoArea = juce::Rectangle<int> (14, 8, 230, getHeight() - 16);

    int x = 320;
    prevButton.setBounds (x, y, 30, h);           x += 34;
    presetButton.setBounds (x, y, 280, h);        x += 284;
    nextButton.setBounds (x, y, 30, h);           x += 34;
    saveButton.setBounds (x, y, 30, h);           x += 104;

    for (auto& b : snapButtons) { b.setBounds (x, y, 30, h); x += 32; }
    x += 2;
    copyButton.setBounds (x, y, 30, h);           x += 50;

    undoButton.setBounds (x, y, 30, h);           x += 34;
    redoButton.setBounds (x, y, 30, h);

    auto right = getLocalBounds().reduced (14, 0);
    bypassButton.setBounds (right.removeFromRight (90).withSizeKeepingCentre (90, h));
    right.removeFromRight (8);
    gearButton.setBounds (right.removeFromRight (30).withSizeKeepingCentre (30, h));
    right.removeFromRight (8);
    linkButton.setBounds (right.removeFromRight (80).withSizeKeepingCentre (80, h));
}

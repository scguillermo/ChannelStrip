#include "MacroPanel.h"

namespace { juce::String u (const char* s) { return juce::String::fromUTF8 (s); } }

MacroPanel::MacroPanel (ChannelStripProcessor& p) : processor (p)
{
    for (int m = 0; m < 8; ++m)
    {
        knobs[(size_t) m] = std::make_unique<Knob> (p.apvts, ID::macro[m], p.getMacroName (m), Theme::macro,
                                                    u ("Macro automatizable. Clic derecho: asignar a un control de un plugin de los inserts"));
        knobs[(size_t) m]->slider.onRightClick = [this, m] { showMenu (m); };
        addAndMakeVisible (*knobs[(size_t) m]);
    }
}

int MacroPanel::targetCount (int macro) const
{
    int n = 0;
    for (int s = 0; s < ChannelStripProcessor::kNumSlots; ++s)
        for (auto& t : processor.getSlot (s).getTargets())
            if (t.macro == macro) ++n;
    return n;
}

void MacroPanel::tick()
{
    ++blink;
    for (int m = 0; m < 8; ++m)
    {
        const auto name = processor.getMacroName (m);
        if (knobs[(size_t) m]->label.getText() != name)
            knobs[(size_t) m]->label.setText (name, juce::dontSendNotification);
    }
    repaint();
}

void MacroPanel::showMenu (int m)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (processor.getMacroName (m));
    for (int s = 0; s < ChannelStripProcessor::kNumSlots; ++s)
    {
        auto& slot = processor.getSlot (s);
        const auto label = u ("Aprender en Insert ") + slot.getSlotName()
                         + (slot.hasPlugin() ? u (" (") + slot.getPluginName() + ")" : u (" (vac\xc3\xado)"));
        menu.addItem (10 + s, label, slot.hasPlugin());
    }

    std::vector<std::pair<int, int>> removable;   // (slot, paramIndex)
    for (int s = 0; s < ChannelStripProcessor::kNumSlots; ++s)
        for (auto& t : processor.getSlot (s).getTargets())
            if (t.macro == m) removable.push_back ({ s, t.paramIndex });

    if (! removable.empty())
    {
        menu.addSeparator();
        for (size_t i = 0; i < removable.size(); ++i)
        {
            auto& slot = processor.getSlot (removable[i].first);
            menu.addItem (100 + (int) i, u ("Quitar: Insert ") + slot.getSlotName() + u (" \xc2\xb7 ") + slot.getParameterName (removable[i].second));
        }
        menu.addItem (2, "Quitar todas las asignaciones");
    }
    menu.addSeparator();
    menu.addItem (3, u ("Renombrar\xe2\x80\xa6"));

    juce::Component::SafePointer<MacroPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (knobs[(size_t) m].get()),
                        [safe, m, removable] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        if (r >= 100)
        {
            const auto& rm = removable[(size_t) (r - 100)];
            self.processor.getSlot (rm.first).removeTarget (m, rm.second);
        }
        else if (r >= 10)
        {
            const int s = r - 10;
            self.processor.getSlot (s).startLearning (m);
            if (self.onOpenSlotWindow) self.onOpenSlotWindow (s);
            if (self.onStatus) self.onStatus (u ("Mueve un control del plugin en Insert ") + self.processor.getSlot (s).getSlotName()
                                              + u (" para asignarlo a ") + self.processor.getMacroName (m), false);
        }
        else if (r == 2)
        {
            for (int s = 0; s < ChannelStripProcessor::kNumSlots; ++s)
                self.processor.getSlot (s).removeTargetsForMacro (m);
        }
        else if (r == 3 && self.onRenameRequest)
            self.onRenameRequest (m);
    });
}

void MacroPanel::paint (juce::Graphics& g)
{
    for (int m = 0; m < 8; ++m)
    {
        auto kb = knobs[(size_t) m]->getBounds();
        const int n = targetCount (m);
        bool learning = false;
        for (int s = 0; s < ChannelStripProcessor::kNumSlots; ++s)
            learning |= processor.getSlot (s).getLearningMacro() == m;

        auto badge = juce::Rectangle<int> (kb.getX(), kb.getBottom() + 2, kb.getWidth(), 16).reduced (6, 0).toFloat();
        if (learning)
        {
            g.setColour (Theme::warn.withAlpha ((blink / 8) % 2 == 0 ? 0.9f : 0.4f));
            g.fillRoundedRectangle (badge, 4.0f);
            g.setColour (Theme::onAccent);
            g.setFont (Theme::font (10.0f, true));
            g.drawText ("APRENDIENDO", badge, juce::Justification::centred);
        }
        else
        {
            g.setColour (n > 0 ? Theme::macro.withAlpha (0.2f) : Theme::display);
            g.fillRoundedRectangle (badge, 4.0f);
            g.setColour (n > 0 ? Theme::macro : Theme::textFaint);
            g.setFont (Theme::font (10.0f, n > 0));
            g.drawText (n == 0 ? u ("sin asignar") : juce::String (n) + (n == 1 ? " destino" : " destinos"), badge, juce::Justification::centred);
        }
    }
}

void MacroPanel::resized()
{
    auto r = getLocalBounds().withTrimmedBottom (20);
    const int w = r.getWidth() / 8;
    for (int m = 0; m < 8; ++m)
        knobs[(size_t) m]->setBounds (r.getX() + m * w, r.getY(), w, r.getHeight());
}

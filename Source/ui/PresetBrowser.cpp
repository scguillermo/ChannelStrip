#include "PresetBrowser.h"

namespace { juce::String u (const char* s) { return juce::String::fromUTF8 (s); } }

PresetBrowser::PresetBrowser (ChannelStripProcessor& p)
    : ModalPanel ("Presets", 820, 560), processor (p)
{
    search.setTextToShowWhenEmpty (u ("Buscar presets\xe2\x80\xa6"), Theme::textFaint);
    search.setFont (Theme::font (14.0f));
    search.setIndents (10, 7);
    search.onTextChange = [this] { rebuild(); };
    search.onReturnKey  = [this] { load (list.getSelectedRow()); };
    search.onEscapeKey  = [this] { close(); };
    addAndMakeVisible (search);

    list.setRowHeight (30);
    list.setColour (juce::ListBox::backgroundColourId, Theme::display);
    list.setColour (juce::ListBox::outlineColourId, Theme::panelEdge);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);

    loadButton.setColour (juce::TextButton::buttonColourId, Theme::insert);
    loadButton.setColour (juce::TextButton::textColourOffId, Theme::onAccent);
    loadButton.onClick   = [this] { load (list.getSelectedRow()); };
    saveAsButton.onClick = [this] { if (onSaveAs) onSaveAs(); };
    deleteButton.onClick = [this]
    {
        const int r = list.getSelectedRow();
        if (juce::isPositiveAndBelow (r, (int) visible.size()) && visible[(size_t) r].user && onDeleteRequest)
            onDeleteRequest (visible[(size_t) r].name);
    };
    folderButton.onClick = []
    {
        auto f = PresetManager::getUserPresetFolder();
        f.createDirectory();
        f.revealToUser();
    };
    for (auto* b : { &loadButton, &saveAsButton, &deleteButton, &folderButton })
        addAndMakeVisible (b);
}

void PresetBrowser::open()
{
    refresh();
    ModalPanel::open();
    search.grabKeyboardFocus();
}

void PresetBrowser::refresh()
{
    all.clear();
    const auto& factory = PresetManager::getFactoryPresets();
    filters = { "Todos", u ("\xe2\x98\x85 Favoritos") };
    for (int i = 0; i < (int) factory.size(); ++i)
    {
        all.push_back ({ factory[(size_t) i].name, factory[(size_t) i].category, "F:" + factory[(size_t) i].name, false, i });
        filters.addIfNotAlreadyThere (factory[(size_t) i].category);
    }
    for (auto& n : processor.presets.getUserPresetNames())
        all.push_back ({ n, "Usuario", "U:" + n, true, -1 });
    filters.add ("Usuario");
    filter = juce::jlimit (0, filters.size() - 1, filter);
    rebuild();
}

void PresetBrowser::rebuild()
{
    const auto q = search.getText().trim().toLowerCase();
    visible.clear();
    for (auto& e : all)
    {
        if (filter == 1 && ! processor.presets.isFavorite (e.key)) continue;
        if (filter >= 2 && e.category != filters[filter]) continue;
        if (q.isNotEmpty() && ! e.name.toLowerCase().contains (q) && ! e.category.toLowerCase().contains (q)) continue;
        visible.push_back (e);
    }
    list.updateContent();

    // Selecciona el preset actual si está visible.
    auto& pm = processor.presets;
    for (int i = 0; i < (int) visible.size(); ++i)
        if (visible[(size_t) i].name == pm.getCurrentPresetName() && visible[(size_t) i].user == pm.isCurrentUserPreset())
        {
            list.selectRow (i);
            break;
        }
    repaint();
}

void PresetBrowser::load (int row)
{
    if (! juce::isPositiveAndBelow (row, (int) visible.size())) return;
    const auto& e = visible[(size_t) row];
    bool ok = true;
    if (e.user) ok = processor.presets.loadUserPreset (e.name);
    else        processor.presets.loadFactoryPreset (e.factoryIndex);
    if (onStatus) onStatus (ok ? "Preset cargado: " + e.name : u ("No se pudo cargar ") + e.name, ! ok);
    list.repaint();
}

juce::Rectangle<int> PresetBrowser::filterArea() const
{
    return content().removeFromLeft (170);
}

void PresetBrowser::paintContent (juce::Graphics& g)
{
    auto r = filterArea().withTrimmedBottom (44);
    g.setFont (Theme::font (10.5f, true));
    g.setColour (Theme::textFaint);
    g.drawText (u ("CATEGOR\xc3\x8d" "AS"), r.removeFromTop (20), juce::Justification::centredLeft);
    for (int i = 0; i < filters.size(); ++i)
    {
        auto row = r.removeFromTop (30).reduced (0, 2);
        if (i == filter)
        {
            g.setColour (Theme::controlHi);
            g.fillRoundedRectangle (row.toFloat(), 5.0f);
        }
        g.setColour (i == filter ? Theme::text : Theme::textDim);
        g.setFont (Theme::font (13.5f, i == filter));
        g.drawText (filters[i], row.reduced (10, 0), juce::Justification::centredLeft);
    }

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (11.0f));
    g.drawText (u ("Doble clic: cargar \xc2\xb7 \xe2\x98\x85: favorito"),
                content().withTrimmedLeft (186).removeFromBottom (36).withTrimmedRight (430), juce::Justification::centredLeft);
}

void PresetBrowser::layoutContent()
{
    auto r = content();
    auto bottom = r.removeFromBottom (36);
    r.removeFromBottom (8);
    r.removeFromLeft (186);
    search.setBounds (r.removeFromTop (34));
    r.removeFromTop (8);
    list.setBounds (r);

    loadButton.setBounds (bottom.removeFromRight (100));
    bottom.removeFromRight (8);
    saveAsButton.setBounds (bottom.removeFromRight (130));
    bottom.removeFromRight (8);
    deleteButton.setBounds (bottom.removeFromRight (90));
    bottom.removeFromRight (8);
    folderButton.setBounds (bottom.removeFromRight (90));
}

bool PresetBrowser::handleKey (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::returnKey) { load (list.getSelectedRow()); return true; }
    return true;
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) visible.size())) return;
    const auto& e = visible[(size_t) row];
    auto& pm = processor.presets;
    const bool current = e.name == pm.getCurrentPresetName() && e.user == pm.isCurrentUserPreset();

    if (selected)
    {
        g.setColour (Theme::controlHi);
        g.fillRect (0, 0, width, height);
    }

    const bool fav = pm.isFavorite (e.key);
    g.setColour (fav ? Theme::warn : Theme::textFaint);
    g.setFont (Theme::font (16.0f));
    g.drawText (fav ? u ("\xe2\x98\x85") : u ("\xe2\x98\x86"), 0, 0, 34, height, juce::Justification::centred);

    g.setColour (current ? Theme::insert : Theme::text);
    g.setFont (Theme::font (14.0f, current));
    g.drawText (e.name, 36, 0, width - 200, height, juce::Justification::centredLeft);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (12.0f));
    g.drawText (e.category, width - 160, 0, 150, height, juce::Justification::centredRight);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (juce::isPositiveAndBelow (row, (int) visible.size()) && e.x < 34)
    {
        processor.presets.toggleFavorite (visible[(size_t) row].key);
        if (filter == 1) rebuild(); else list.repaintRow (row);
    }
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    if (e.x >= 34) load (row);
}

// Clic en las categorías (zona izquierda del panel)
void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    const auto area = filterArea();
    if (area.contains (e.getPosition()))
    {
        const int idx = (e.y - (area.getY() + 20)) / 30;
        if (juce::isPositiveAndBelow (idx, filters.size()))
        {
            filter = idx;
            rebuild();
        }
        return;
    }
    ModalPanel::mouseDown (e);
}

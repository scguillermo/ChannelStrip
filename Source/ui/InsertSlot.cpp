#include "InsertSlot.h"

// =============================================================================
//  Ventana del plugin alojado
// =============================================================================
HostedPluginWindow::HostedPluginWindow (juce::AudioPluginInstance& plugin, const juce::String& title,
                                        std::function<void()> onCloseRequest)
    : juce::DocumentWindow (title, Theme::background, juce::DocumentWindow::closeButton),
      onClose (std::move (onCloseRequest))
{
    setUsingNativeTitleBar (true);

    juce::AudioProcessorEditor* editor = plugin.hasEditor() ? plugin.createEditorAndMakeActive() : nullptr;
    if (editor == nullptr)
        editor = new juce::GenericAudioProcessorEditor (plugin);   // plugins sin interfaz propia

    setContentOwned (editor, true);
    setResizable (editor->isResizable(), false);
    setAlwaysOnTop (true);   // que no quede detrás de la ventana de Logic
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
    toFront (true);
}

HostedPluginWindow::~HostedPluginWindow()
{
    clearContentComponent();   // destruye el editor antes que la ventana
}

// =============================================================================
//  InsertSlot
// =============================================================================
InsertSlot::InsertSlot (ChannelStripProcessor& p, int i, const char* powerParamId,
                        const juce::String& cap, const juce::String& pos)
    : processor (p), index (i), caption (cap), position (pos),
      power (p.apvts, powerParamId, Theme::insert, "Activar/desactivar este insert (la latencia se mantiene)")
{
    addAndMakeVisible (power);

    nameButton.setTooltip (juce::String::fromUTF8 ("Clic para elegir un Audio Unit (o un VST3) para este insert"));
    nameButton.onClick = [this] { showLoadMenu(); };
    addAndMakeVisible (nameButton);

    editButton.onClick = [this] { openEditorWindow(); };
    addAndMakeVisible (editButton);

    removeButton.onClick = [this] { processor.clearSlot (index); };
    addAndMakeVisible (removeButton);

    processor.addSlotListener (this);
    refresh();
}

InsertSlot::~InsertSlot()
{
    processor.removeSlotListener (this);
    window.reset();
}

void InsertSlot::refresh()
{
    auto& slot = processor.getSlot (index);
    const bool has = slot.hasPlugin();
    nameButton.setButtonText (has ? slot.getPluginName()
                                  : juce::String::fromUTF8 ("Vac\xc3\xado \xe2\x80\x94 clic para cargar"));
    nameButton.setColour (juce::TextButton::textColourOffId, has ? Theme::text : Theme::textFaint);
    editButton.setEnabled (has);
    removeButton.setEnabled (has);
    repaint();
}

void InsertSlot::slotAboutToChange (int slot)
{
    if (slot == index)
        window.reset();   // el plugin anterior va a destruirse: su ventana primero
}

void InsertSlot::slotChanged (int slot)
{
    if (slot == index)
        refresh();
}

void InsertSlot::openEditorWindow()
{
    auto* instance = processor.getSlot (index).getInstance();
    if (instance == nullptr) return;

    if (window != nullptr) { window->toFront (true); return; }

    const auto title = "Insert " + caption + juce::String::fromUTF8 (" \xc2\xb7 ") + instance->getName();
    juce::WeakReference<InsertSlot> weak (this);
    window = std::make_unique<HostedPluginWindow> (*instance, title, [weak]
    {
        // Cerrar de forma diferida: no se puede destruir la ventana dentro de su propio callback.
        juce::MessageManager::callAsync ([weak] { if (weak != nullptr) weak->window.reset(); });
    });
}

void InsertSlot::closeEditorWindow()
{
    window.reset();
}

void InsertSlot::showLoadMenu()
{
    juce::PopupMenu menu;
    const auto& plugins = processor.getAvailableAudioUnits();

    menu.addSectionHeader ("Audio Units");
    if (plugins.empty())
    {
        menu.addItem (-1, juce::String::fromUTF8 ("(no se encontraron Audio Units de efecto)"), false);
    }
    else
    {
        juce::PopupMenu sub;
        juce::String currentManufacturer;
        for (size_t i = 0; i < plugins.size(); ++i)
        {
            if (plugins[i].manufacturer != currentManufacturer && sub.getNumItems() > 0)
            {
                menu.addSubMenu (currentManufacturer, sub);
                sub = juce::PopupMenu();
            }
            currentManufacturer = plugins[i].manufacturer;
            sub.addItem (1000 + (int) i, plugins[i].name);
        }
        if (sub.getNumItems() > 0)
            menu.addSubMenu (currentManufacturer, sub);
    }

    menu.addSeparator();
    menu.addItem (1, juce::String::fromUTF8 ("Cargar VST3 desde archivo\xe2\x80\xa6"));
    menu.addItem (2, "Volver a buscar Audio Units");
    if (processor.getSlot (index).hasPlugin())
    {
        menu.addSeparator();
        menu.addItem (3, "Abrir ventana del plugin");
        menu.addItem (4, "Quitar plugin");
    }

    juce::WeakReference<InsertSlot> weak (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton),
                        [weak] (int result)
    {
        if (weak == nullptr || result == 0) return;
        auto& self = *weak;

        if (result >= 1000)
        {
            const auto& list = self.processor.getAvailableAudioUnits();
            const auto idx = (size_t) (result - 1000);
            if (idx < list.size())
                self.load (list[idx].identifier);
        }
        else if (result == 1) self.chooseVst3File();
        else if (result == 2)
        {
            const auto n = self.processor.getAvailableAudioUnits (true).size();
            if (self.onStatus) self.onStatus (juce::String ((int) n) + " Audio Units de efecto encontrados", false);
        }
        else if (result == 3) self.openEditorWindow();
        else if (result == 4) self.processor.clearSlot (self.index);
    });
}

void InsertSlot::load (const juce::String& fileOrIdentifier)
{
    if (onStatus) onStatus ("Cargando...", false);
    const auto error = processor.loadPluginIntoSlot (index, fileOrIdentifier);

    if (error.isNotEmpty())
    {
        if (onStatus) onStatus (error, true);
        return;
    }

    if (onStatus) onStatus (processor.getSlot (index).getPluginName() + " cargado en el insert " + caption, false);
    openEditorWindow();
}

void InsertSlot::chooseVst3File()
{
   #if JUCE_MAC
    const juce::File start ("/Library/Audio/Plug-Ins/VST3");
   #else
    const auto start = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
   #endif

    chooser = std::make_unique<juce::FileChooser> ("Elige un plugin VST3", start, "*.vst3");
    juce::WeakReference<InsertSlot> weak (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::canSelectDirectories,
                          [weak] (const juce::FileChooser& fc)
    {
        if (weak == nullptr) return;
        const auto f = fc.getResult();
        if (f != juce::File())
            weak->load (f.getFullPathName());
    });
}

void InsertSlot::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::display.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    auto text = getLocalBounds().reduced (10, 6).withTrimmedLeft (34);
    g.setFont (Theme::font (11.0f, true));
    g.setColour (Theme::insert);
    g.drawText ("INSERT " + caption, text.removeFromTop (14), juce::Justification::centredLeft);
    g.setFont (Theme::font (10.5f));
    g.setColour (Theme::textFaint);
    g.drawText (position, text.removeFromTop (14), juce::Justification::centredLeft);
}

void InsertSlot::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    power.setBounds (r.removeFromLeft (26).withSizeKeepingCentre (26, 26));
    r.removeFromLeft (8);
    r.removeFromLeft (120);   // textos "INSERT A" / posición
    removeButton.setBounds (r.removeFromRight (30).withSizeKeepingCentre (30, 30));
    r.removeFromRight (6);
    editButton.setBounds (r.removeFromRight (30).withSizeKeepingCentre (30, 30));
    r.removeFromRight (8);
    nameButton.setBounds (r.withSizeKeepingCentre (r.getWidth(), 30));
}

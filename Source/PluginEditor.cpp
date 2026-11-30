#include "PluginEditor.h"

namespace { juce::String u (const char* s) { return juce::String::fromUTF8 (s); } }

// =============================================================================
//  Overlay
// =============================================================================
Overlay::Overlay()
{
    setVisible (false);
    setWantsKeyboardFocus (true);

    editor.setFont (Theme::font (15.0f));
    editor.setJustification (juce::Justification::centredLeft);
    editor.setIndents (8, 6);
    editor.onReturnKey = [this] { accept(); };
    editor.onEscapeKey = [this] { close(); };
    addChildComponent (editor);

    okButton.setColour (juce::TextButton::buttonColourId, Theme::insert);
    okButton.setColour (juce::TextButton::textColourOffId, Theme::onAccent);
    okButton.onClick = [this] { accept(); };
    cancelButton.onClick = [this] { close(); };
    addAndMakeVisible (okButton);
    addAndMakeVisible (cancelButton);
}

void Overlay::showText (const juce::String& t, const juce::String& m, const juce::String& initial, std::function<void (juce::String)> onOk)
{
    mode = Mode::Text; title = t; message = m; textAction = std::move (onOk); okAction = nullptr;
    editor.setText (initial, false);
    okButton.setButtonText ("Guardar");
    open();
    editor.grabKeyboardFocus();
    editor.selectAll();
}

void Overlay::showConfirm (const juce::String& t, const juce::String& m, std::function<void()> onOk)
{
    mode = Mode::Confirm; title = t; message = m; okAction = std::move (onOk); textAction = nullptr;
    okButton.setButtonText ("Aceptar");
    open();
}

void Overlay::showInfo (const juce::String& t, const juce::String& m)
{
    mode = Mode::Info; title = t; message = m; okAction = nullptr; textAction = nullptr;
    okButton.setButtonText ("Cerrar");
    open();
}

void Overlay::open()
{
    editor.setVisible (mode == Mode::Text);
    cancelButton.setVisible (mode != Mode::Info);
    setVisible (true);
    toFront (true);
    resized();
    repaint();
    if (mode != Mode::Text) grabKeyboardFocus();
}

void Overlay::close()
{
    setVisible (false);
    okAction = nullptr;
    textAction = nullptr;
}

void Overlay::accept()
{
    auto ok = okAction;
    auto text = textAction;
    const auto value = editor.getText();
    close();
    if (text) text (value);
    else if (ok) ok();
}

bool Overlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (k == juce::KeyPress::returnKey) { accept(); return true; }
    return true;
}

void Overlay::mouseDown (const juce::MouseEvent& e)
{
    if (! boxBounds().contains (e.getPosition()))
        close();
}

juce::Rectangle<int> Overlay::boxBounds() const
{
    const int lines = juce::jmax (1, juce::StringArray::fromLines (message).size());
    const int h = (mode == Mode::Text ? 180 : 120) + (mode == Mode::Info ? lines * 19 : 0);
    return getLocalBounds().withSizeKeepingCentre (mode == Mode::Info ? 680 : 460, h);
}

void Overlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    auto box = boxBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (box.translated (0, 4).expanded (2), 10.0f);
    g.setColour (Theme::panelTop);
    g.fillRoundedRectangle (box, 10.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (box.reduced (0.5f), 10.0f, 1.0f);

    auto r = box.reduced (22.0f, 18.0f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (16.0f, true));
    g.drawText (title, r.removeFromTop (24.0f), juce::Justification::centredLeft);
    r.removeFromTop (6.0f);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (13.5f));
    g.drawFittedText (message, r.removeFromTop (mode == Mode::Info ? r.getHeight() - 40.0f : 36.0f).toNearestInt(),
                      juce::Justification::topLeft, 40);
}

void Overlay::resized()
{
    auto box = boxBounds().reduced (22, 18);
    auto buttons = box.removeFromBottom (32);
    okButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (8);
    cancelButton.setBounds (buttons.removeFromRight (110));
    if (mode == Mode::Text)
        editor.setBounds (box.removeFromBottom (34).translated (0, -12));
}

// =============================================================================
//  LoudnessView
// =============================================================================
LoudnessView::LoudnessView (ChannelStripProcessor& p) : processor (p)
{
    setTooltip (u ("Sonoridad de la salida (ITU-R BS.1770 / EBU R128).\n"
                   "M: 400 ms \xc2\xb7 S: 3 s \xc2\xb7 I: integrada desde el \xc3\xbaltimo reinicio.\nClic para reiniciar la integrada."));
}

void LoudnessView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::display);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    auto inner = r.reduced (10.0f, 6.0f);
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.0f, true));
    g.drawText ("LUFS", inner.removeFromTop (14.0f), juce::Justification::centredLeft);

    auto fmt = [] (float v) { return v <= cs::LoudnessMeter::kSilence + 1.0f ? u ("\xe2\x80\x93\xe2\x88\x9e") : juce::String (v, 1); };
    const std::pair<const char*, float> rows[] = { { "M", processor.loudness.getMomentary() },
                                                   { "S", processor.loudness.getShortTerm() },
                                                   { "I", processor.loudness.getIntegrated() } };
    const float rowH = inner.getHeight() / 3.0f;
    for (auto& [label, value] : rows)
    {
        auto row = inner.removeFromTop (rowH);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f, true));
        g.drawText (label, row.removeFromLeft (16.0f), juce::Justification::centredLeft);
        g.setColour (label[0] == 'I' ? Theme::text : Theme::textDim);
        g.setFont (Theme::font (label[0] == 'I' ? 15.0f : 13.0f, label[0] == 'I'));
        g.drawText (fmt (value), row, juce::Justification::centredRight);
    }
}

void LoudnessView::mouseDown (const juce::MouseEvent&)
{
    processor.loudness.requestIntegratedReset();
}

// =============================================================================
//  MainView
// =============================================================================
MainView::MainView (ChannelStripProcessor& p)
    : header (p), chainBar (p), browser (p), matchPanel (p), sessionPanel (p), processor (p),
      // Preamp
      preOn   (p.apvts, ID::preOn, Theme::preamp, "Activar/desactivar el preamp"),
      preGain (p.apvts, ID::preGain, "GAIN", Theme::preamp, u ("Ganancia de entrada (\xc2\xb1" "24 dB)")),
      preHpf  (p.apvts, ID::preHpf,  "HPF",  Theme::preamp, u ("Filtro paso alto 12 dB/oct. Al m\xc3\xadnimo: apagado")),
      preLpf  (p.apvts, ID::preLpf,  "LPF",  Theme::preamp, u ("Filtro paso bajo 12 dB/oct. Al m\xc3\xa1ximo: apagado")),
      prePhase (p.apvts, ID::prePhase, u ("\xc3\x98 FASE"), Theme::preamp, "Invertir la polaridad"),
      // EQ
      eqOn     (p.apvts, ID::eqOn, Theme::eq, "Activar/desactivar el ecualizador"),
      eqMode   (p.apvts, ID::eqMode, { "DIG", "ANA", "PROP" }, Theme::eq, false,
                u ("Digital: cl\xc3\xa1sico. Anal\xc3\xb3gico: curvas iguales al hardware hasta 20 kHz. Proporcional: anal\xc3\xb3gico con Q que se estrecha al subir la ganancia")),
      eqTarget (p.apvts, ID::eqTarget, { "ST", "M", "S" }, Theme::eq, false, u ("Ecualizar en est\xc3\xa9reo, solo el centro (Mid) o solo los lados (Side)")),
      eqDisplay (p),
      eqLfFreq (p.apvts, ID::eqLfFreq, "FREQ", Theme::eq, "Frecuencia del shelf de graves"),
      eqLfGain (p.apvts, ID::eqLfGain, "GAIN", Theme::eq, "Ganancia del shelf de graves"),
      eqLmFreq (p.apvts, ID::eqLmFreq, "FREQ", Theme::eq, "Frecuencia de la banda medios-graves"),
      eqLmGain (p.apvts, ID::eqLmGain, "GAIN", Theme::eq, "Ganancia de la banda medios-graves"),
      eqLmQ    (p.apvts, ID::eqLmQ,    "Q",    Theme::eq, "Ancho de banda: Q alta = campana estrecha"),
      eqHmFreq (p.apvts, ID::eqHmFreq, "FREQ", Theme::eq, "Frecuencia de la banda medios-agudos"),
      eqHmGain (p.apvts, ID::eqHmGain, "GAIN", Theme::eq, "Ganancia de la banda medios-agudos"),
      eqHmQ    (p.apvts, ID::eqHmQ,    "Q",    Theme::eq, "Ancho de banda: Q alta = campana estrecha"),
      eqHfFreq (p.apvts, ID::eqHfFreq, "FREQ", Theme::eq, "Frecuencia del shelf de agudos"),
      eqHfGain (p.apvts, ID::eqHfGain, "GAIN", Theme::eq, "Ganancia del shelf de agudos"),
      dynAttack  (p.apvts, ID::eqDynAttack,  "ATTACK",  Theme::eq, u ("Rapidez con la que reaccionan las bandas din\xc3\xa1micas")),
      dynRelease (p.apvts, ID::eqDynRelease, "RELEASE", Theme::eq, u ("Rapidez con la que vuelven a su ganancia fija")),
      // Compresor
      compOn     (p.apvts, ID::compOn, Theme::comp, "Activar/desactivar el compresor"),
      compTarget (p.apvts, ID::compTarget, { "ST", "M", "S" }, Theme::comp, false, u ("Comprimir en est\xc3\xa9reo, solo el centro (Mid) o solo los lados (Side)")),
      compDisplay (p),
      compModel  (p.apvts, ID::compModel, { "LIMPIO", "FET", "OPTO" }, Theme::comp, false,
                  u ("Limpio (VCA): transparente. FET: r\xc3\xa1pido y con color. Opto: suave, liberaci\xc3\xb3n que se adapta al material")),
      compAutoRel (p.apvts, ID::compAutoRel, "AUTO REL", Theme::comp, u ("Liberaci\xc3\xb3n autom\xc3\xa1tica: r\xc3\xa1pida en transitorios, lenta en material sostenido")),
      compThresh  (p.apvts, ID::compThresh,  "THRESHOLD", Theme::comp, u ("Nivel a partir del cual empieza la compresi\xc3\xb3n")),
      compRatio   (p.apvts, ID::compRatio,   "RATIO",     Theme::comp, u ("Cu\xc3\xa1nto se reduce lo que supera el umbral. \xe2\x88\x9e:1 = limitador")),
      compKnee    (p.apvts, ID::compKnee,    "KNEE",      Theme::comp, u ("Suavidad de la entrada en compresi\xc3\xb3n")),
      compAttack  (p.apvts, ID::compAttack,  "ATTACK",    Theme::comp, u ("Rapidez con la que reacciona")),
      compRelease (p.apvts, ID::compRelease, "RELEASE",   Theme::comp, u ("Rapidez con la que deja de comprimir")),
      compMakeup  (p.apvts, ID::compMakeup,  "MAKEUP",    Theme::comp, u ("Ganancia para recuperar el nivel tras comprimir")),
      compMix     (p.apvts, ID::compMix,     "MIX",       Theme::comp, u ("Compresi\xc3\xb3n en paralelo")),
      compScHpf   (p.apvts, ID::compScHpf,   "SC HPF",    Theme::comp, u ("Quita graves del detector para que no haga \"bombear\" al compresor")),
      compDetect  (p.apvts, ID::compDetect, { "PEAK", "RMS" }, Theme::comp, false, u ("Detecci\xc3\xb3n por picos (r\xc3\xa1pida) o RMS (m\xc3\xa1s musical)")),
      compScExt   (p.apvts, ID::compScExt, "EXT SC", Theme::comp, u ("Usar el sidechain externo (men\xc3\xba \"Side Chain\" de Logic)")),
      compScListen (p.apvts, ID::compScListen, "LISTEN", Theme::warn, u ("Escuchar la se\xc3\xb1" "al del detector")),
      // Saturador
      satOn   (p.apvts, ID::satOn, Theme::sat, "Activar/desactivar el saturador"),
      satType (p.apvts, ID::satType, { "CINTA", u ("V\xc3\x81LVULA"), "TRANSISTOR" }, Theme::sat, true,
               u ("Cinta: arm\xc3\xb3nicos impares suaves. V\xc3\xa1lvula: pares, c\xc3\xa1lido. Transistor: recorte firme")),
      satDrive (p.apvts, ID::satDrive, "DRIVE", Theme::sat, u ("Cantidad de saturaci\xc3\xb3n. El nivel se compensa solo")),
      satMix   (p.apvts, ID::satMix,   "MIX",   Theme::sat, u ("Mezcla de se\xc3\xb1" "al limpia y saturada")),
      // Salida
      loudnessView (p),
      outWidth    (p.apvts, ID::outWidth,    "WIDTH",  Theme::output, u ("Anchura est\xc3\xa9reo: 0 % = mono, 200 % = muy ancho")),
      outBassMono (p.apvts, ID::outBassMono, "BASS MONO", Theme::output, u ("Pone en mono los graves por debajo de esta frecuencia. Al m\xc3\xadnimo: apagado")),
      outGain     (p.apvts, ID::outGain,     "OUTPUT", Theme::output, "Ganancia de salida"),
      // Puerta
      gateOn   (p.apvts, ID::gateOn, Theme::gate, "Activar/desactivar la puerta de ruido"),
      gateMode (p.apvts, ID::gateMode, { "PUERTA", "EXPANSOR" }, Theme::gate, false, u ("Puerta: corta por debajo del umbral. Expansor: baja suavemente (1:2)")),
      gateThresh  (p.apvts, ID::gateThresh,  "THRESH",  Theme::gate, u ("Nivel por debajo del cual se cierra")),
      gateRange   (p.apvts, ID::gateRange,   "RANGE",   Theme::gate, u ("Cu\xc3\xa1nto se atenua al cerrarse")),
      gateAttack  (p.apvts, ID::gateAttack,  "ATTACK",  Theme::gate, u ("Rapidez de apertura")),
      gateHold    (p.apvts, ID::gateHold,    "HOLD",    Theme::gate, u ("Tiempo que se mantiene abierta tras bajar la se\xc3\xb1" "al")),
      gateRelease (p.apvts, ID::gateRelease, "RELEASE", Theme::gate, u ("Rapidez de cierre")),
      gateHyst    (p.apvts, ID::gateHyst,    "HYST",    Theme::gate, u ("Hist\xc3\xa9resis: evita que tartamudee alrededor del umbral")),
      gateScHpf   (p.apvts, ID::gateScHpf,   "KEY HPF", Theme::gate, u ("Filtro del detector: ignora graves (p. ej. el bombo en el micr\xc3\xb3" "fono de la caja)")),
      gateScLpf   (p.apvts, ID::gateScLpf,   "KEY LPF", Theme::gate, u ("Filtro del detector: ignora agudos (p. ej. platillos)")),
      // Transient
      trOn      (p.apvts, ID::trOn, Theme::trans, "Activar/desactivar el transient shaper"),
      trAttack  (p.apvts, ID::trAttack,  "ATTACK",  Theme::trans, u ("Realza (+) o suaviza (\xe2\x88\x92) el golpe inicial")),
      trSustain (p.apvts, ID::trSustain, "SUSTAIN", Theme::trans, u ("Alarga (+) o acorta (\xe2\x88\x92) la cola de cada golpe")),
      // Limitador
      limOn      (p.apvts, ID::limOn, Theme::limit, "Activar/desactivar el limitador final"),
      limTp      (p.apvts, ID::limTruePeak, "TRUE PEAK", Theme::limit, u ("Detecta picos entre muestras (lo que exigen Spotify, Apple Music, etc.)")),
      limInput   (p.apvts, ID::limInput,   "INPUT",   Theme::limit, u ("Ganancia antes del limitador: m\xc3\xa1s volumen percibido")),
      limCeiling (p.apvts, ID::limCeiling, "CEILING", Theme::limit, u ("Nivel m\xc3\xa1ximo absoluto de salida")),
      limRelease (p.apvts, ID::limRelease, "RELEASE", Theme::limit, u ("Rapidez de recuperaci\xc3\xb3n")),
      // Macros e inserts
      macros (p),
      slotA (p, 0, ID::slotPreOn,  "A", {}),
      slotB (p, 1, ID::slotPostOn, "B", {})
{
    autoGainButton.setButtonText (u ("AUTO \xe2\x88\x92" "18"));
    autoGainButton.setTooltip (u ("Escucha 3 s de se\xc3\xb1" "al y ajusta GAIN para que la entrada quede a \xe2\x88\x92" "18 dBFS RMS (nivel ideal para el resto de la cadena)"));
    autoGainButton.setColour (juce::TextButton::buttonOnColourId, Theme::preamp);
    autoGainButton.onClick = [this]
    {
        processor.startAutoGain();
        autoGainFrames = 0;
        setStatus (u ("Escuchando la entrada\xe2\x80\xa6 reproduce la pista"), false);
    };

    analyzerButton.setClickingTogglesState (true);
    analyzerButton.setColour (juce::TextButton::buttonOnColourId, Theme::eq);
    analyzerButton.setTooltip (u ("Analizador de espectro: relleno = salida, l\xc3\xadnea = entrada"));
    analyzerButton.setToggleState (p.analyzerEnabled.load(), juce::dontSendNotification);
    analyzerButton.onClick = [this] { processor.analyzerEnabled = analyzerButton.getToggleState(); };

    for (auto* b : { &pageBands, &pageDyn })
    {
        b->setColour (juce::TextButton::buttonOnColourId, Theme::eq);
        addAndMakeVisible (b);
    }
    pageBands.setButtonText ("BANDAS");
    pageDyn.setButtonText (u ("DIN\xc3\x81MICA"));
    pageDyn.setTooltip (u ("EQ din\xc3\xa1mico: cada banda puede actuar solo cuando su zona supera un umbral (de-esser, resonancias\xe2\x80\xa6)"));
    pageBands.onClick = [this] { setEqPage (0); };
    pageDyn.onClick   = [this] { setEqPage (1); };

    const char* bandName[4] = { "LOW", "LOW-MID", "HIGH-MID", "HIGH" };
    for (int b = 0; b < 4; ++b)
    {
        dynOn[(size_t) b] = std::make_unique<ChipButton> (p.apvts, ID::eqDyn[b][0], "DYN", Theme::warn,
                                                          u ("Activar la din\xc3\xa1mica de la banda ") + bandName[b]);
        dynThresh[(size_t) b] = std::make_unique<Knob> (p.apvts, ID::eqDyn[b][1], "THRESH", Theme::warn, u ("Umbral a partir del cual la banda empieza a actuar"));
        dynRange[(size_t) b]  = std::make_unique<Knob> (p.apvts, ID::eqDyn[b][2], "RANGE",  Theme::warn,
                                                        u ("Cu\xc3\xa1nto cambia la banda al superar el umbral: negativo atenua (de-esser), positivo realza"));
    }

    // Botones de objetivo de loudness del limitador
    const char* targets[4] = { "-9", "-14", "-16", "-23" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = lufsTargets[(size_t) i];
        b.setButtonText (targets[i]);
        b.setColour (juce::TextButton::buttonOnColourId, Theme::limit);
        b.setTooltip (u ("Objetivo de loudness integrado (LUFS). \xe2\x88\x92" "14: Spotify/YouTube \xc2\xb7 \xe2\x88\x92" "16: Apple Music \xc2\xb7 \xe2\x88\x92" "23: TV (EBU R128)"));
        b.onClick = [this, i] { lufsTarget = i; for (int k = 0; k < 4; ++k) lufsTargets[(size_t) k].setToggleState (k == i, juce::dontSendNotification); };
        b.setToggleState (i == lufsTarget, juce::dontSendNotification);
    }
    lufsAdjust.setColour (juce::TextButton::buttonColourId, Theme::limit.withAlpha (0.25f));
    lufsAdjust.setTooltip (u ("Ajusta la entrada del limitador para acercar la salida al objetivo (reproduce la parte m\xc3\xa1s fuerte; puedes pulsar varias veces)"));
    lufsAdjust.onClick = [this] { adjustLoudness(); };

    gateBar.setTooltip (u ("Atenuaci\xc3\xb3n actual de la puerta"));
    trBar.setTooltip (u ("Actividad del transient shaper"));
    limBar.setTooltip (u ("Reducci\xc3\xb3n de ganancia del limitador"));
    inMeter.setTooltip (u ("Entrada: s\xc3\xb3lido = RMS, tenue = pico. Clic para reiniciar"));
    outMeter.setTooltip (u ("Salida: s\xc3\xb3lido = RMS, tenue = pico. Clic para reiniciar"));
    correlationBar.setTooltip (u ("Correlaci\xc3\xb3n de fase: +1 = mono, 0 = muy ancho, negativo = problemas de fase (se cancela en mono)"));

    std::vector<juce::Component*> all {
        &header, &chainBar, &preOn, &preGain, &preHpf, &preLpf, &prePhase, &autoGainButton,
        &eqOn, &eqMode, &eqTarget, &analyzerButton, &eqDisplay,
        &eqLfFreq, &eqLfGain, &eqLmFreq, &eqLmGain, &eqLmQ, &eqHmFreq, &eqHmGain, &eqHmQ, &eqHfFreq, &eqHfGain,
        &dynAttack, &dynRelease,
        &compOn, &compTarget, &compDisplay, &compModel, &compAutoRel, &compThresh, &compRatio, &compKnee, &compAttack,
        &compRelease, &compMakeup, &compMix, &compScHpf, &compDetect, &compScExt, &compScListen,
        &satOn, &satType, &satDrive, &satMix,
        &inMeter, &outMeter, &meterScale, &correlationBar, &loudnessView, &outWidth, &outBassMono, &outGain,
        &gateOn, &gateMode, &gateBar, &gateThresh, &gateRange, &gateAttack, &gateHold, &gateRelease, &gateHyst, &gateScHpf, &gateScLpf,
        &trOn, &trAttack, &trSustain, &trBar,
        &limOn, &limTp, &limInput, &limCeiling, &limRelease, &limBar, &lufsAdjust,
        &macros, &slotA, &slotB };
    for (auto* c : all) addAndMakeVisible (c);
    for (auto& b : lufsTargets) addAndMakeVisible (b);
    for (int b = 0; b < 4; ++b) { addAndMakeVisible (*dynOn[(size_t) b]); addAndMakeVisible (*dynThresh[(size_t) b]); addAndMakeVisible (*dynRange[(size_t) b]); }

    for (auto* c : std::initializer_list<juce::Component*> { &overlay, &browser, &matchPanel, &sessionPanel })
        addChildComponent (c);

    // Servicios
    auto status = [this] (const juce::String& m, bool e) { setStatus (m, e); };
    header.askText    = [this] (auto t, auto m, auto i, auto ok) { overlay.showText (t, m, i, ok); };
    header.askConfirm = [this] (auto t, auto m, auto ok) { overlay.showConfirm (t, m, ok); };
    header.onStatus   = status;
    header.onOpenBrowser = [this] { browser.open(); };
    header.onOpenSession = [this] { sessionPanel.open(); };
    header.onSettings = [this] (juce::Component* t) { if (onSettings) onSettings (t); };
    chainBar.onStatus = status;
    slotA.onStatus = status;
    slotB.onStatus = status;
    macros.onStatus = status;
    macros.onOpenSlotWindow = [this] (int s) { (s == 0 ? slotA : slotB).openEditorWindow(); };
    macros.onRenameRequest = [this] (int m)
    {
        overlay.showText ("Renombrar macro", u ("Nombre (m\xc3\xa1x. 12 caracteres):"), processor.getMacroName (m), [this, m] (juce::String n)
        {
            processor.setMacroName (m, n);
        });
    };
    browser.onStatus = status;
    browser.onSaveAs = [this] { browser.close(); header.saveAs(); };
    browser.onDeleteRequest = [this] (const juce::String& name)
    {
        overlay.showConfirm ("Eliminar preset", u ("\xc2\xbf" "Enviar \"") + name + u ("\" a la papelera?"), [this, name]
        {
            if (processor.presets.deleteUserPreset (name)) setStatus (u ("Preset eliminado: ") + name, false);
            browser.refresh();
        });
    };
    matchPanel.onStatus = status;
    processor.onMacroLearned = [this] (int s, int m, int param)
    {
        auto& slot = processor.getSlot (s);
        setStatus (processor.getMacroName (m) + u (" \xe2\x86\x92 Insert ") + slot.getSlotName() + u (" \xc2\xb7 ") + slot.getParameterName (param), false);
    };

    setEqPage (0);
    setSize (kWidth, kHeight);
    setWantsKeyboardFocus (true);
}

MainView::~MainView()
{
    processor.onMacroLearned = nullptr;
}

bool MainView::anyPanelOpen() const
{
    return overlay.isVisible() || browser.isVisible() || matchPanel.isVisible() || sessionPanel.isVisible();
}

void MainView::setEqPage (int page)
{
    eqPage = page;
    pageBands.setToggleState (page == 0, juce::dontSendNotification);
    pageDyn.setToggleState (page == 1, juce::dontSendNotification);
    for (auto* k : { &eqLfFreq, &eqLfGain, &eqLmFreq, &eqLmGain, &eqLmQ, &eqHmFreq, &eqHmGain, &eqHmQ, &eqHfFreq, &eqHfGain })
        k->setVisible (page == 0);
    for (int b = 0; b < 4; ++b)
    {
        dynOn[(size_t) b]->setVisible (page == 1);
        dynThresh[(size_t) b]->setVisible (page == 1);
        dynRange[(size_t) b]->setVisible (page == 1);
    }
    dynAttack.setVisible (page == 1);
    dynRelease.setVisible (page == 1);
    repaint();
}

void MainView::adjustLoudness()
{
    const float targetsLufs[4] = { -9.0f, -14.0f, -16.0f, -23.0f };
    const float target = targetsLufs[lufsTarget];
    float current = processor.loudness.getIntegrated();
    if (current <= -70.0f) current = processor.loudness.getShortTerm();
    if (current <= -70.0f)
    {
        setStatus (u ("Reproduce la pista (la parte m\xc3\xa1s fuerte) para medir el loudness"), true);
        return;
    }

    auto& s = processor.apvts;
    processor.undoManager.beginNewTransaction ("Ajustar loudness");
    auto* input = s.getParameter (ID::limInput);
    const float now = input->convertFrom0to1 (input->getValue());
    const float next = juce::jlimit (-12.0f, 24.0f, now + (target - current));
    input->beginChangeGesture(); input->setValueNotifyingHost (input->convertTo0to1 (next)); input->endChangeGesture();
    if (auto* on = s.getParameter (ID::limOn)) { on->beginChangeGesture(); on->setValueNotifyingHost (1.0f); on->endChangeGesture(); }
    processor.loudness.requestIntegratedReset();
    setStatus (u ("Entrada del limitador ") + (next >= 0 ? "+" : "") + juce::String (next, 1) + u (" dB (objetivo ")
               + juce::String (target, 0) + u (" LUFS). Vuelve a medir y repite si hace falta"), false);
}

void MainView::setStatus (const juce::String& message, bool isError)
{
    statusMessage = message;
    statusIsError = isError;
    statusFrames = isError ? 30 * 8 : 30 * 5;
    repaint (statusArea);
}

void MainView::tick()
{
    auto& p = processor;
    inMeter.update  (p.inputLevel.takePeak (0),  p.inputLevel.takePeak (1),  p.inputLevel.getRms (0),  p.inputLevel.getRms (1));
    outMeter.update (p.outputLevel.takePeak (0), p.outputLevel.takePeak (1), p.outputLevel.getRms (0), p.outputLevel.getRms (1));
    correlationBar.setValue (p.correlation.get());
    loudnessView.repaint();

    eqDisplay.tick();
    compDisplay.pushGainReduction (p.meterGr.exchange (0.0f));
    gateBar.setValueDb (p.apvts.getRawParameterValue (ID::gateOn)->load() > 0.5f ? p.getGateGainDb() : 0.0f);
    trBar.setValueDb (p.apvts.getRawParameterValue (ID::trOn)->load() > 0.5f ? -p.getTransientActivityDb() : 0.0f);
    limBar.setValueDb (p.apvts.getRawParameterValue (ID::limOn)->load() > 0.5f ? p.getLimiterGrDb() : 0.0f);
    header.refresh();
    chainBar.tick();
    macros.tick();
    matchPanel.tick();
    sessionPanel.tick();

    // Posición de los inserts en la cadena
    const auto order = p.getChainOrder();
    for (int i = 0; i < Module::count; ++i)
    {
        if (order[(size_t) i] == Module::InsertA) slotA.setPositionText (u ("posici\xc3\xb3n ") + juce::String (i + 2) + u (" de la cadena"));
        if (order[(size_t) i] == Module::InsertB) slotB.setPositionText (u ("posici\xc3\xb3n ") + juce::String (i + 2) + u (" de la cadena"));
    }

    if (analyzerButton.getToggleState() != p.analyzerEnabled.load())
        analyzerButton.setToggleState (p.analyzerEnabled.load(), juce::dontSendNotification);

    // Ganancia automática
    autoGainButton.setToggleState (p.isAutoGainRunning(), juce::dontSendNotification);
    const int ag = p.pollAutoGain();
    if (ag == 1)
    {
        const float g = p.apvts.getRawParameterValue (ID::preGain)->load();
        setStatus (u ("Ganancia de entrada ajustada a ") + (g >= 0 ? "+" : "") + juce::String (g, 1) + u (" dB (\xe2\x88\x92" "18 dBFS RMS)"), false);
    }
    else if (ag == -1)
        setStatus (u ("No hubo se\xc3\xb1" "al suficiente para la ganancia autom\xc3\xa1tica: reproduce la pista e int\xc3\xa9ntalo de nuevo"), true);

    if (statusFrames > 0 && --statusFrames == 0)
        statusMessage.clear();
    repaint (statusArea);
}

bool MainView::keyPressed (const juce::KeyPress& k)
{
    if (anyPanelOpen()) return false;
    const auto mods = k.getModifiers();
    const int code = k.getKeyCode();
    auto toggle = [this] (const char* id)
    {
        if (auto* p = processor.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
            p->endChangeGesture();
        }
    };

    if (mods.isCommandDown())
    {
        if (code == 'Z' || code == 'z') { mods.isShiftDown() ? processor.undoManager.redo() : processor.undoManager.undo(); return true; }
        if (code == 'S' || code == 's') { mods.isShiftDown() ? header.saveAs() : header.save(); return true; }
        if (code == 'F' || code == 'f') { browser.open(); return true; }
        return false;
    }
    if (code == juce::KeyPress::leftKey)  { processor.presets.loadPrevious(); return true; }
    if (code == juce::KeyPress::rightKey) { processor.presets.loadNext(); return true; }
    if (code == 'B' || code == 'b') { toggle (ID::bypass); return true; }
    if (code == 'D' || code == 'd') { toggle (ID::delta); return true; }
    if (code == 'L' || code == 'l') { toggle (ID::levelMatch); return true; }
    if (code >= '1' && code <= '4') { processor.presets.selectSnapshot (code - '1'); return true; }
    return false;
}

void MainView::paintPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                           juce::Colour accent, bool hasPower) const
{
    auto r = area.toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::panelTop, 0, r.getY(), Theme::panelBottom, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    g.setColour (accent.withAlpha (0.85f));
    g.fillRoundedRectangle (r.getX() + 14.0f, r.getY(), r.getWidth() - 28.0f, 2.0f, 1.0f);
    g.setColour (accent);
    g.setFont (Theme::font (12.5f, true));
    g.drawText (title, area.getX() + (hasPower ? 42 : 14), area.getY() + 10, 140, 22, juce::Justification::centredLeft);
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);

    paintPanel (g, preArea,  "PREAMP",      Theme::preamp, true);
    paintPanel (g, eqArea,   "ECUALIZADOR", Theme::eq,     true);
    paintPanel (g, compArea, "COMPRESOR",   Theme::comp,   true);
    paintPanel (g, satArea,  "SATURADOR",   Theme::sat,    true);
    paintPanel (g, outArea,  "SALIDA",      Theme::output, false);
    paintPanel (g, gateArea, "PUERTA",      Theme::gate,   true);
    paintPanel (g, trArea,   "TRANSIENT",   Theme::trans,  true);
    paintPanel (g, limArea,  "LIMITADOR",   Theme::limit,  true);
    paintPanel (g, macroArea,"MACROS",      Theme::macro,  false);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f));
    g.drawText (u ("controlan plugins de los inserts \xc2\xb7 clic derecho para asignar"), macroArea.getX() + 90, macroArea.getY() + 10,
                macroArea.getWidth() - 100, 22, juce::Justification::centredLeft);

    // Encabezados de las columnas del EQ
    g.setFont (Theme::font (10.0f, true));
    const char* names[] = { "1 \xc2\xb7 LOW", "2 \xc2\xb7 LOW-MID", "3 \xc2\xb7 HIGH-MID", "4 \xc2\xb7 HIGH", "TIEMPOS" };
    const int cols = eqPage == 0 ? 4 : 5;
    const int colW = eqHeaders.getWidth() / cols;
    for (int i = 0; i < cols; ++i)
    {
        auto c = juce::Rectangle<int> (eqHeaders.getX() + i * colW, eqHeaders.getY(), colW, eqHeaders.getHeight()).reduced (4, 0);
        g.setColour (Theme::grid.brighter (0.15f));
        g.fillRoundedRectangle (c.toFloat(), 3.0f);
        g.setColour (Theme::textDim);
        g.drawText (u (names[i]), c, juce::Justification::centred);
    }

    // Limitador: etiqueta del objetivo
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.0f, true));
    g.drawText ("OBJETIVO LUFS", lufsTargets[0].getX(), lufsTargets[0].getY() - 16, 140, 14, juce::Justification::centredLeft);
    g.drawText ("GR", limBar.getX(), limBar.getY() - 16, 40, 14, juce::Justification::centredLeft);

    // Barra de inserts
    {
        auto r = insertArea.toFloat();
        g.setGradientFill (juce::ColourGradient (Theme::panelTop, 0, r.getY(), Theme::panelBottom, 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (Theme::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
        g.setColour (Theme::insert);
        g.setFont (Theme::font (12.5f, true));
        g.drawText ("INSERTS", insertArea.getX() + 16, insertArea.getY() + 14, 100, 20, juce::Justification::centredLeft);
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawFittedText (u ("Plugins AU / VST3\ndentro del canal.\nArr\xc3\xa1stralos en la cadena."), insertArea.getX() + 16, insertArea.getY() + 36, 120, 48,
                          juce::Justification::topLeft, 3);
    }

    // Estado
    {
        g.setFont (Theme::font (11.0f));
        if (statusMessage.isNotEmpty())
        {
            g.setColour (statusIsError ? Theme::danger : Theme::good);
            g.drawFittedText (statusMessage, statusArea, juce::Justification::centredRight, 3);
        }
        else
        {
            const double sr = processor.getCurrentSampleRate();
            const int factor = 1 << processor.getActiveOversampling();
            const auto info = u ("Latencia ") + juce::String (processor.getTotalLatency()) + u (" muestras (")
                            + juce::String (processor.getTotalLatency() * 1000.0 / juce::jmax (1.0, sr), 1) + u (" ms)\n")
                            + juce::String (sr / 1000.0, 1) + u (" kHz \xc2\xb7 Saturador ") + juce::String (factor) + "x"
                            + (processor.getEcoMode() ? u (" \xc2\xb7 ECO") : juce::String())
                            + (processor.isSidechainConnected() ? u ("\nSidechain disponible") : juce::String());
            g.setColour (Theme::textFaint);
            g.drawFittedText (info, statusArea, juce::Justification::centredRight, 3);
        }
    }
}

void MainView::resized()
{
    constexpr int m = 8, gap = 8, titleH = 38;
    header.setBounds (0, 0, kWidth, 56);
    chainBar.setBounds (m, 64, kWidth - 2 * m, 44);
    for (auto* c : std::initializer_list<juce::Component*> { &overlay, &browser, &matchPanel, &sessionPanel })
        c->setBounds (getLocalBounds());

    auto row1 = juce::Rectangle<int> (m, 116, kWidth - 2 * m, 500);
    preArea  = row1.removeFromLeft (170); row1.removeFromLeft (gap);
    eqArea   = row1.removeFromLeft (480); row1.removeFromLeft (gap);
    compArea = row1.removeFromLeft (360); row1.removeFromLeft (gap);
    satArea  = row1.removeFromLeft (160); row1.removeFromLeft (gap);
    outArea  = row1;

    auto row2 = juce::Rectangle<int> (m, 624, kWidth - 2 * m, 200);
    gateArea  = row2.removeFromLeft (380); row2.removeFromLeft (gap);
    trArea    = row2.removeFromLeft (170); row2.removeFromLeft (gap);
    limArea   = row2.removeFromLeft (360); row2.removeFromLeft (gap);
    macroArea = row2;

    insertArea = { m, 832, kWidth - 2 * m, kHeight - 832 - m };

    auto placePower = [] (PowerButton& b, juce::Rectangle<int> panel) { b.setBounds (panel.getX() + 12, panel.getY() + 9, 24, 24); };
    auto body = [] (juce::Rectangle<int> panel) { return panel.withTrimmedTop (titleH).reduced (10, 0).withTrimmedBottom (10); };
    auto rightOfTitle = [] (juce::Rectangle<int> panel, int width, int offset = 0)
    { return juce::Rectangle<int> (panel.getRight() - 12 - width - offset, panel.getY() + 9, width, 24); };

    // ---- Preamp
    {
        placePower (preOn, preArea);
        auto r = body (preArea);
        preGain.setBounds (r.removeFromTop (150));
        r.removeFromTop (4);
        autoGainButton.setBounds (r.removeFromTop (24).reduced (24, 0));
        r.removeFromTop (10);
        preHpf.setBounds (r.removeFromTop (112).reduced (12, 0));
        r.removeFromTop (4);
        preLpf.setBounds (r.removeFromTop (112).reduced (12, 0));
        r.removeFromTop (12);
        prePhase.setBounds (r.removeFromTop (26).reduced (18, 0));
    }

    // ---- EQ
    {
        placePower (eqOn, eqArea);
        eqTarget.setBounds (rightOfTitle (eqArea, 84));
        eqMode.setBounds (rightOfTitle (eqArea, 132, 92));
        analyzerButton.setBounds (rightOfTitle (eqArea, 42, 92 + 140));

        auto r = body (eqArea);
        eqDisplay.setBounds (r.removeFromTop (160));
        r.removeFromTop (6);
        auto tabs = r.removeFromTop (24);
        pageBands.setBounds (tabs.removeFromLeft (90));
        tabs.removeFromLeft (4);
        pageDyn.setBounds (tabs.removeFromLeft (100));
        r.removeFromTop (6);
        eqHeaders = r.removeFromTop (18);
        r.removeFromTop (2);

        // Página de bandas
        {
            const int colW = r.getWidth() / 4, rowH = r.getHeight() / 3;
            auto column = [&] (int i, Knob& f, Knob& gn, Knob* q)
            {
                auto c = juce::Rectangle<int> (r.getX() + i * colW, r.getY(), colW, r.getHeight());
                f.setBounds (c.removeFromTop (rowH).reduced (4, 1));
                gn.setBounds (c.removeFromTop (rowH).reduced (4, 1));
                if (q) q->setBounds (c.removeFromTop (rowH).reduced (4, 1));
            };
            column (0, eqLfFreq, eqLfGain, nullptr);
            column (1, eqLmFreq, eqLmGain, &eqLmQ);
            column (2, eqHmFreq, eqHmGain, &eqHmQ);
            column (3, eqHfFreq, eqHfGain, nullptr);
        }
        // Página de dinámica
        {
            const int colW = r.getWidth() / 5;
            const int knobH = (r.getHeight() - 30) / 2;
            for (int b = 0; b < 4; ++b)
            {
                auto c = juce::Rectangle<int> (r.getX() + b * colW, r.getY(), colW, r.getHeight());
                dynOn[(size_t) b]->setBounds (c.removeFromTop (26).reduced (18, 1));
                c.removeFromTop (4);
                dynThresh[(size_t) b]->setBounds (c.removeFromTop (knobH).reduced (4, 1));
                dynRange[(size_t) b]->setBounds (c.removeFromTop (knobH).reduced (4, 1));
            }
            auto c = juce::Rectangle<int> (r.getX() + 4 * colW, r.getY() + 30, colW, r.getHeight() - 30);
            dynAttack.setBounds (c.removeFromTop (knobH).reduced (4, 1));
            dynRelease.setBounds (c.removeFromTop (knobH).reduced (4, 1));
        }
    }

    // ---- Compresor
    {
        placePower (compOn, compArea);
        compTarget.setBounds (rightOfTitle (compArea, 84));

        auto r = body (compArea);
        compDisplay.setBounds (r.removeFromTop (110));
        r.removeFromTop (8);
        auto modelRow = r.removeFromTop (26);
        compModel.setBounds (modelRow.removeFromLeft (220));
        modelRow.removeFromLeft (8);
        compAutoRel.setBounds (modelRow);
        r.removeFromTop (6);
        auto chips = r.removeFromBottom (28);
        r.removeFromBottom (6);

        const int colW = r.getWidth() / 3, rowH = r.getHeight() / 3;
        Knob* grid[3][3] = { { &compThresh, &compRatio, &compKnee }, { &compAttack, &compRelease, &compMakeup }, { &compMix, &compScHpf, nullptr } };
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                if (grid[row][col] != nullptr)
                    grid[row][col]->setBounds (juce::Rectangle<int> (r.getX() + col * colW, r.getY() + row * rowH, colW, rowH).reduced (6, 1));

        compDetect.setBounds (chips.removeFromLeft (120));
        chips.removeFromLeft (8);
        compScExt.setBounds (chips.removeFromLeft ((chips.getWidth() - 8) / 2));
        chips.removeFromLeft (8);
        compScListen.setBounds (chips);
    }

    // ---- Saturador
    {
        placePower (satOn, satArea);
        auto r = body (satArea);
        r.removeFromTop (4);
        satType.setBounds (r.removeFromTop (96).reduced (4, 0));
        r.removeFromTop (22);
        satDrive.setBounds (r.removeFromTop (180));
        r.removeFromTop (20);
        satMix.setBounds (r.removeFromTop (130).reduced (10, 0));
    }

    // ---- Salida
    {
        auto r = body (outArea);
        auto meters = r.removeFromTop (230);
        const int mw = 30, scaleW = 34;
        const int x0 = meters.getCentreX() - (mw * 2 + scaleW) / 2;
        inMeter.setBounds   (x0, meters.getY(), mw, meters.getHeight());
        meterScale.setBounds (x0 + mw, meters.getY(), scaleW, meters.getHeight());
        outMeter.setBounds  (x0 + mw + scaleW, meters.getY(), mw, meters.getHeight());
        r.removeFromTop (8);
        correlationBar.setBounds (r.removeFromTop (28).reduced (4, 0));
        r.removeFromTop (8);
        loudnessView.setBounds (r.removeFromTop (72));
        r.removeFromTop (8);
        auto knobs = r;
        const int kw = knobs.getWidth() / 3;
        outWidth.setBounds (knobs.removeFromLeft (kw));
        outBassMono.setBounds (knobs.removeFromLeft (kw));
        outGain.setBounds (knobs);
    }

    // ---- Puerta
    {
        placePower (gateOn, gateArea);
        gateBar.setBounds (rightOfTitle (gateArea, 70).reduced (0, 6));
        gateMode.setBounds (rightOfTitle (gateArea, 160, 78));
        auto r = body (gateArea);
        const int colW = r.getWidth() / 4, rowH = r.getHeight() / 2;
        Knob* grid[2][4] = { { &gateThresh, &gateRange, &gateAttack, &gateHold }, { &gateRelease, &gateHyst, &gateScHpf, &gateScLpf } };
        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < 4; ++col)
                grid[row][col]->setBounds (juce::Rectangle<int> (r.getX() + col * colW, r.getY() + row * rowH, colW, rowH).reduced (4, 1));
    }

    // ---- Transient
    {
        placePower (trOn, trArea);
        auto r = body (trArea);
        trBar.setBounds (r.removeFromBottom (12).reduced (6, 0));
        r.removeFromBottom (8);
        trAttack.setBounds (r.removeFromLeft (r.getWidth() / 2));
        trSustain.setBounds (r);
    }

    // ---- Limitador
    {
        placePower (limOn, limArea);
        limTp.setBounds (rightOfTitle (limArea, 96));
        auto r = body (limArea);
        auto bottom = r.removeFromBottom (26);
        r.removeFromBottom (20);
        auto right = r.removeFromRight (70);
        limBar.setBounds (right.withTrimmedTop (r.getHeight() / 2 - 6).withHeight (14));
        const int kw = r.getWidth() / 3;
        limInput.setBounds (r.removeFromLeft (kw));
        limCeiling.setBounds (r.removeFromLeft (kw));
        limRelease.setBounds (r);
        for (auto& b : lufsTargets) { b.setBounds (bottom.removeFromLeft (46)); bottom.removeFromLeft (3); }
        bottom.removeFromLeft (8);
        lufsAdjust.setBounds (bottom);
    }

    // ---- Macros
    macros.setBounds (body (macroArea).withTrimmedTop (2));

    // ---- Inserts
    {
        auto r = insertArea.reduced (10, 10);
        r.removeFromLeft (136);
        statusArea = r.removeFromRight (330);
        r.removeFromRight (12);
        const int w = (r.getWidth() - 10) / 2;
        slotA.setBounds (r.removeFromLeft (w));
        r.removeFromLeft (10);
        slotB.setBounds (r);
    }
}

// =============================================================================
//  Editor
// =============================================================================
ChannelStripEditor::ChannelStripEditor (ChannelStripProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    // Leer la escala antes de nada: setResizeLimits() puede redimensionar y sobrescribirla.
    const float s0 = p.uiScale.load() > 0.0f ? p.uiScale.load() : defaultScale();

    Theme::apply (settings->getInt (GlobalSettings::kTheme, 0));
    appliedTheme = Theme::current;
    ProSlider::dragMode = settings->getInt (GlobalSettings::kKnobMode, 1);
    appliedKnobMode = ProSlider::dragMode;
    lnf.refreshColours();
    setLookAndFeel (&lnf);

    buildView();
    applyTooltipSetting();
    settings->addListener (this);

    const double ratio = (double) MainView::kWidth / MainView::kHeight;
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (MainView::kWidth * 0.6), juce::roundToInt (MainView::kHeight * 0.6),
                     MainView::kWidth * 2, MainView::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (ratio);

    setScale (s0);
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

ChannelStripEditor::~ChannelStripEditor()
{
    stopTimer();
    settings->removeListener (this);
    tooltips.reset();
    view.reset();
    setLookAndFeel (nullptr);
}

float ChannelStripEditor::defaultScale() const
{
    const float saved = settings->getFloat (GlobalSettings::kScale, 0.0f);
    if (saved > 0.0f) return saved;

    // Automático: que quepa en la pantalla principal con margen.
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = d->userBounds;
        const float s = juce::jmin (1.0f, (float) (area.getHeight() - 140) / MainView::kHeight, (float) (area.getWidth() - 80) / MainView::kWidth);
        return juce::jlimit (0.6f, 1.0f, std::floor (s * 20.0f) / 20.0f);
    }
    return 0.85f;
}

void ChannelStripEditor::buildView()
{
    view = std::make_unique<MainView> (processor);
    addAndMakeVisible (*view);
    view->sendLookAndFeelChange();
    view->onSettings = [this] (juce::Component* t) { showSettingsMenu (t); };
    resized();
}

void ChannelStripEditor::applyTooltipSetting()
{
    if (settings->getBool (GlobalSettings::kTooltips, true))
    {
        if (tooltips == nullptr) tooltips = std::make_unique<juce::TooltipWindow> (this, 700);
    }
    else
        tooltips.reset();
}

void ChannelStripEditor::settingsChanged()
{
    // Otra ventana (u otra instancia) cambió una preferencia global.
    const int theme = settings->getInt (GlobalSettings::kTheme, 0);
    if (theme != appliedTheme)
    {
        Theme::apply (theme);
        appliedTheme = theme;
        lnf.refreshColours();
        buildView();
    }
    const int knobMode = settings->getInt (GlobalSettings::kKnobMode, 1);
    if (knobMode != appliedKnobMode)
    {
        ProSlider::dragMode = knobMode;
        appliedKnobMode = knobMode;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
        {
            if (auto* s = dynamic_cast<ProSlider*> (&c)) s->applyDragMode();
            for (auto* child : c.getChildren()) visit (*child);
        };
        if (view) visit (*view);
    }
    applyTooltipSetting();
}

void ChannelStripEditor::setScale (float s)
{
    s = juce::jlimit (0.6f, 2.0f, s);
    setSize (juce::roundToInt (MainView::kWidth * s), juce::roundToInt (MainView::kHeight * s));
}

void ChannelStripEditor::showSettingsMenu (juce::Component* target)
{
    auto& p = processor;
    const float current = (float) getWidth() / (float) MainView::kWidth;

    juce::PopupMenu sizes;
    const float options[] = { 0.6f, 0.75f, 0.85f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
    for (int i = 0; i < 8; ++i)
        sizes.addItem (10 + i, juce::String (juce::roundToInt (options[i] * 100.0f)) + " %", true, std::abs (current - options[i]) < 0.02f);
    sizes.addSeparator();
    sizes.addItem (20, u ("Usar este tama\xc3\xb1o en ventanas nuevas"));

    juce::PopupMenu themes;
    const auto names = Theme::names();
    for (int i = 0; i < names.size(); ++i)
        themes.addItem (30 + i, names[i], true, Theme::current == i);

    juce::PopupMenu knobs;
    knobs.addItem (40, "Arrastre vertical", true, ProSlider::dragMode == 0);
    knobs.addItem (41, "Vertical y horizontal", true, ProSlider::dragMode == 1);
    knobs.addItem (42, "Circular (seguir el giro)", true, ProSlider::dragMode == 2);

    juce::PopupMenu quality;
    const char* q[4] = { "1x (sin sobremuestreo)", "2x", "4x (recomendado)", "8x (máxima calidad)" };
    for (int i = 0; i < 4; ++i)
        quality.addItem (50 + i, u (q[i]), true, p.getQuality() == i);
    quality.addSeparator();
    quality.addItem (55, u ("8x autom\xc3\xa1tico al exportar (bounce)"), true, p.getOfflineHQ());
    quality.addItem (56, u ("Modo Eco (sin sobremuestreo ni analizador)"), true, p.getEcoMode());

    juce::PopupMenu menu;
    menu.addSubMenu (u ("Tama\xc3\xb1o de la interfaz"), sizes);
    menu.addSubMenu ("Tema", themes);
    menu.addSubMenu ("Perillas", knobs);
    menu.addSubMenu ("Calidad y CPU", quality);
    menu.addItem (60, "Analizador de espectro", true, p.analyzerEnabled.load());
    menu.addItem (61, "Mostrar ayudas (tooltips)", true, settings->getBool (GlobalSettings::kTooltips, true));
    menu.addSeparator();
    menu.addItem (70, u ("Match EQ\xe2\x80\xa6"));
    menu.addItem (71, u ("Sesi\xc3\xb3n y grupos enlazados\xe2\x80\xa6"));
    menu.addItem (72, u ("Navegador de presets\xe2\x80\xa6  (Cmd+F)"));
    menu.addSeparator();
    menu.addItem (80, "Volver a buscar Audio Units");
    menu.addItem (81, "Mostrar carpeta de presets");
    menu.addItem (82, "Atajos y ayuda");
    menu.addItem (83, "Acerca de Channel Strip");

    juce::Component::SafePointer<ChannelStripEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [safe, options] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto& pr = self.processor;
        auto* v = self.view.get();

        if (r >= 10 && r < 18)      self.setScale (options[r - 10]);
        else if (r == 20)           self.settings->set (GlobalSettings::kScale, (double) self.getWidth() / MainView::kWidth);
        else if (r >= 30 && r < 35) self.settings->set (GlobalSettings::kTheme, r - 30);
        else if (r >= 40 && r < 43) self.settings->set (GlobalSettings::kKnobMode, r - 40);
        else if (r >= 50 && r < 54) { pr.setQuality (r - 50); self.settings->set (GlobalSettings::kQuality, r - 50); }
        else if (r == 55)           { pr.setOfflineHQ (! pr.getOfflineHQ()); self.settings->set (GlobalSettings::kOfflineHQ, pr.getOfflineHQ()); }
        else if (r == 56)           pr.setEcoMode (! pr.getEcoMode());
        else if (r == 60)           pr.analyzerEnabled = ! pr.analyzerEnabled.load();
        else if (r == 61)           self.settings->set (GlobalSettings::kTooltips, ! self.settings->getBool (GlobalSettings::kTooltips, true));
        else if (r == 70 && v)      v->matchPanel.open();
        else if (r == 71 && v)      v->sessionPanel.open();
        else if (r == 72 && v)      v->browser.open();
        else if (r == 80 && v)
        {
            const auto n = pr.getAvailableAudioUnits (true).size();
            v->setStatus (juce::String ((int) n) + " Audio Units de efecto encontrados", false);
        }
        else if (r == 81)
        {
            auto folder = PresetManager::getUserPresetFolder();
            folder.createDirectory();
            folder.revealToUser();
        }
        else if (r == 82 && v)
            v->overlay.showInfo ("Atajos y ayuda",
                u ("\xe2\x80\xa2 Perillas: arrastra (Shift = ajuste fino). Opci\xc3\xb3n-clic o doble clic = valor por defecto. Clic en el n\xc3\xbamero = escribirlo.\n"
                   "\xe2\x80\xa2 EQ: arrastra los nodos; rueda = Q; doble clic = 0 dB; Cmd = solo frecuencia. P\xc3\xa1gina DIN\xc3\x81MICA para el EQ din\xc3\xa1mico.\n"
                   "\xe2\x80\xa2 Cadena: arrastra los m\xc3\xb3" "dulos para cambiar el orden; clic en el punto para encender/apagar.\n"
                   "\xe2\x80\xa2 Macros: clic derecho \xe2\x86\x92 Aprender y mueve un control del plugin cargado en un insert.\n"
                   "\xe2\x80\xa2 Cmd+Z / Cmd+Shift+Z: deshacer / rehacer \xc2\xb7 Cmd+S: guardar preset \xc2\xb7 Cmd+F: navegador\n"
                   "\xe2\x80\xa2 \xe2\x86\x90 \xe2\x86\x92: preset anterior / siguiente \xc2\xb7 1\xe2\x80\x93" "4: snapshots A\xe2\x80\x93" "D\n"
                   "\xe2\x80\xa2 B: bypass \xc2\xb7 D: escucha Delta \xc2\xb7 L: Level Match\n"
                   "\xe2\x80\xa2 Sidechain: men\xc3\xba \"Side Chain\" del plugin en Logic + EXT SC en el compresor."));
        else if (r == 83 && v)
            v->overlay.showInfo ("Channel Strip " JucePlugin_VersionString,
                u ("Preamp \xc2\xb7 Puerta \xc2\xb7 Transient \xc2\xb7 EQ din\xc3\xa1mico anal\xc3\xb3gico \xc2\xb7 Compresor VCA/FET/Opto \xc2\xb7 Saturador \xc2\xb7 Limitador True Peak\n"
                   "Inserts AU/VST3 con macros \xc2\xb7 Match EQ \xc2\xb7 Grupos enlazados\n" JucePlugin_Manufacturer " \xe2\x80\x94 hecho con JUCE"));
    });
}

void ChannelStripEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
}

void ChannelStripEditor::resized()
{
    if (view == nullptr) return;
    const float s = (float) getWidth() / (float) MainView::kWidth;
    view->setTransform (juce::AffineTransform::scale (s));
    view->setBounds (0, 0, MainView::kWidth, MainView::kHeight);
    processor.uiScale = s;
}

void ChannelStripEditor::timerCallback()
{
    if (view == nullptr) return;
    // Modo Eco: la interfaz se refresca a la mitad de velocidad.
    if (processor.getEcoMode() && (++frame % 2) != 0) return;
    view->tick();
}

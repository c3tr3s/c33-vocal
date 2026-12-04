#include "PluginEditor.h"

using namespace c33ui;

namespace
{
    juce::Font font (float h, bool bold = false)
    {
        auto o = juce::FontOptions().withHeight (h);
        if (bold) o = o.withStyle ("Bold");
        return juce::Font (o);
    }

    // Semilla de la vida: 7 círculos (geometría sagrada de la marca C33)
    void drawSeedOfLife (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float thickness)
    {
        g.setColour (col);
        g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, thickness);
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 6.0f;
            const float cx = c.x + r * std::cos (a), cy = c.y + r * std::sin (a);
            g.drawEllipse (cx - r, cy - r, 2 * r, 2 * r, thickness);
        }
        g.drawEllipse (c.x - 2 * r, c.y - 2 * r, 4 * r, 4 * r, thickness);
    }
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, textDim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, goldDim);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, track);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, cardEdge);
    setColour (juce::ComboBox::arrowColourId, gold);
    setColour (juce::PopupMenu::backgroundColourId, card);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, goldDim);
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::TextButton::buttonColourId, track);
    setColour (juce::TextButton::textColourOffId, gold);
    setColour (juce::TooltipWindow::backgroundColourId, card);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, goldDim);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float lineW = 3.0f;
    const float arcR = r - lineW;

    // pista
    juce::Path trackArc;
    trackArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, end, true);
    g.setColour (track);
    g.strokePath (trackArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // valor (desde el centro si es bipolar)
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float angle = start + pos * (end - start);
    const float from = bipolar ? (start + end) * 0.5f : start;
    if (std::fabs (angle - from) > 0.001f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, std::min (from, angle), std::max (from, angle), true);
        g.setColour (s.isEnabled() ? gold : goldDim);
        g.strokePath (valueArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // cuerpo
    const float bodyR = arcR - 7.0f;
    g.setColour (card.brighter (0.06f));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, 2 * bodyR, 2 * bodyR);
    g.setColour (cardEdge.brighter (0.2f));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, 2 * bodyR, 2 * bodyR, 1.0f);

    // punto indicador
    const float dotR = 2.6f;
    const auto dot = c.getPointOnCircumference (bodyR - 7.0f, angle);
    g.setColour (gold);
    g.fillEllipse (dot.x - dotR, dot.y - dotR, 2 * dotR, 2 * dotR);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? gold.withAlpha (0.18f) : track);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? gold : (highlighted ? textDim : cardEdge.brighter (0.3f)));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

    // pequeño LED
    const float d = 6.0f;
    g.setColour (on ? gold : textDim.withAlpha (0.5f));
    g.fillEllipse (r.getX() + 9.0f, r.getCentreY() - d * 0.5f, d, d);

    g.setColour (on ? text : textDim);
    g.setFont (font (12.5f, true));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (20.0f), juce::Justification::centred);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (track);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cardEdge.brighter (0.25f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (gold);
    g.fillPath (arrow);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (13.0f); }
juce::Font LookAndFeel::getLabelFont (juce::Label& l) { return l.getFont(); }

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? goldDim : (over ? track.brighter (0.15f) : track));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cardEdge.brighter (0.25f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* name,
            const char* tip, bool bipolar)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow),
      attachment (s, paramId, slider)
{
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, textDim);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 16);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setTooltip (juce::String::fromUTF8 (tip));
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    if (auto* p = s.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);

    label.setText (juce::String::fromUTF8 (name), juce::dontSendNotification);
    label.setFont (font (12.5f, true));
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, text);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

Choice::Choice (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* tip)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (paramId)))
        box.addItemList (p->choices, 1);
    box.setTooltip (juce::String::fromUTF8 (tip));
    box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, paramId, box);
}

Toggle::Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* name, const char* tip)
    : attachment (s, paramId, button)
{
    button.setButtonText (juce::String::fromUTF8 (name));
    button.setTooltip (juce::String::fromUTF8 (tip));
    addAndMakeVisible (button);
}

void Card::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (cardEdge);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    g.setColour (gold);
    g.setFont (font (13.0f, true));
    g.drawText (title, getLocalBounds().removeFromTop (34).reduced (12, 0), juce::Justification::centredLeft);
    g.setColour (cardEdge);
    g.drawHorizontalLine (34, 10.0f, (float) getWidth() - 10.0f);
}

void Card::resized()
{
    auto area = getLocalBounds().reduced (8, 0).withTrimmedTop (42).withTrimmedBottom (8);
    const int knobH = 104, wideH = 32;
    const int colW = area.getWidth() / columns;
    int col = 0;
    juce::Rectangle<int> row;

    for (auto& it : items)
    {
        if (it.wide)
        {
            if (col != 0) { col = 0; }
            it.c->setBounds (area.removeFromTop (wideH));
            area.removeFromTop (4);
            continue;
        }
        if (col == 0) row = area.removeFromTop (knobH);
        it.c->setBounds (row.getX() + col * colW, row.getY(), colW, knobH);
        if (++col >= columns) col = 0;
    }
}

//==============================================================================
C33VocalEditor::C33VocalEditor (C33VocalProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;
    using namespace ParamID;

    // PREAMP
    auto* pre = cards.emplace_back (std::make_unique<Card> ("PREAMP", 1)).get();
    pre->addKnob (make<Knob> (s, input, "Entrada", "Ganancia de entrada. Ajústala hasta que el medidor COMP marque 3-6 dB en las partes fuertes."));
    pre->addKnob (make<Knob> (s, tube, "Tube", "Saturación de válvula: añade calidez y densidad."));
    pre->addKnob (make<Knob> (s, air, "Aire", "Brillo en los agudos altos para que la voz respire."));
    pre->addWide (make<Choice> (s, airFreq, "Frecuencia del Aire"));

    // EQ
    auto* eq = cards.emplace_back (std::make_unique<Card> ("EQ", 1)).get();
    eq->addWide (make<Choice> (s, hpf, "Corte de graves (24 dB/oct): quita ruido, golpes y pops."));
    eq->addKnob (make<Knob> (s, mud, "Lodo", "Quita la zona de 340 Hz que hace sonar la voz a caja o a habitación."));
    eq->addKnob (make<Knob> (s, body, "Cuerpo", "Graves de la voz (190 Hz): más peso o más fina.", true));
    eq->addKnob (make<Knob> (s, presence, "Presencia", "3.2 kHz: empuja la voz al frente de la mezcla o la suaviza.", true));

    // DYN
    auto* dyn = cards.emplace_back (std::make_unique<Card> ("DYN", 2)).get();
    dyn->addKnob (make<Knob> (s, comp, "Comp", "Cuánto se comprime. El volumen se compensa solo."));
    dyn->addKnob (make<Knob> (s, deess, "De-esser", "Baja las eses y las tes sin tocar el resto."));
    dyn->addWide (make<Choice> (s, compMode, "Clean: suave y uniforme. Punch: rápido y agresivo, para trap."));
    dyn->addKnob (make<Knob> (s, tape, "Tape", "Saturación de cinta: pega la voz y redondea los picos."));
    dyn->addKnob (make<Knob> (s, deessFreq, "Eses Hz", "Dónde están las eses de tu voz (normalmente 5-8 kHz)."));
    dyn->addWide (make<Toggle> (s, gateOn, "Puerta", "Corta el ruido de fondo entre frases."));
    dyn->addKnob (make<Knob> (s, gateThr, "Umbral", "Por debajo de este nivel la puerta se cierra."));

    // REVERB
    auto* rev = cards.emplace_back (std::make_unique<Card> ("REVERB", 2)).get();
    rev->addWide (make<Toggle> (s, revOn, "Reverb", "Activa la reverb."));
    rev->addWide (make<Choice> (s, revType, "Room: corta. Plate: brillante, clásica en voces. Hall: grande."));
    rev->addKnob (make<Knob> (s, revSend, "Envío", "Cantidad de reverb."));
    rev->addKnob (make<Knob> (s, revSize, "Tamaño", "Duración de la cola."));
    rev->addKnob (make<Knob> (s, revTone, "Tono", "Oscura o brillante."));
    rev->addKnob (make<Knob> (s, revDuck, "Duck", "Baja la reverb mientras cantas y la sube en los huecos: voz clara y espacio."));

    // DELAY
    auto* dly = cards.emplace_back (std::make_unique<Card> ("DELAY", 2)).get();
    dly->addWide (make<Toggle> (s, dlyOn, "Delay", "Activa el eco, sincronizado al BPM del proyecto."));
    dly->addWide (make<Choice> (s, dlyDiv, "Tiempo del eco en figuras musicales."));
    dly->addWide (make<Toggle> (s, dlyPing, "Ping-pong", "El eco rebota entre izquierda y derecha."));
    dly->addKnob (make<Knob> (s, dlySend, "Envío", "Cantidad de eco."));
    dly->addKnob (make<Knob> (s, dlyFb, "Repetic.", "Cuántas veces se repite."));
    dly->addKnob (make<Knob> (s, dlyTone, "Tono", "Ecos oscuros (tipo cinta) o brillantes."));
    dly->addKnob (make<Knob> (s, dlyDuck, "Duck", "Baja el eco mientras cantas."));

    // FLAVOR
    auto* fl = cards.emplace_back (std::make_unique<Card> ("FLAVOR", 1)).get();
    fl->addWide (make<Choice> (s, flavorMode, "Saturación: distorsión con carácter. Teléfono: voz de radio."));
    fl->addKnob (make<Knob> (s, flavorDrive, "Drive", "Intensidad del efecto."));
    fl->addKnob (make<Knob> (s, flavorMix, "Mezcla", "Cuánto efecto se mezcla con la voz."));
    fl->addKnob (make<Knob> (s, width, "Ancho", "Doblador estéreo: abre la voz a los lados."));
    fl->addWide (make<Toggle> (s, mono, "Mono", "Suma todo a mono (para comprobar la mezcla o voces centradas)."));

    // SALIDA
    auto* out = cards.emplace_back (std::make_unique<Card> ("SALIDA", 1)).get();
    out->addWide (make<Toggle> (s, autoGain, "Auto nivel", "Iguala el volumen de salida al de entrada: compara con bypass sin engañarte."));
    out->addKnob (make<Knob> (s, output, "Salida", "Volumen final."));
    out->addWide (make<Toggle> (s, limOn, "Limitador", "Evita que la voz pase del techo."));
    out->addKnob (make<Knob> (s, ceiling, "Techo", "Nivel máximo de salida."));

    for (auto& c : cards) addAndMakeVisible (*c);

    // Presets
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTooltip (juce::String::fromUTF8 ("Presets de fábrica. Elige uno y ajusta a tu voz."));
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0 && idx != proc.getCurrentProgram())
            proc.setCurrentProgram (idx);
    };
    prevButton.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); };
    nextButton.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);
    refreshPresetBox();

    proc.onPresetChanged = [safe = juce::Component::SafePointer<C33VocalEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->refreshPresetBox(); });
    };

    setSize (1040, 540);
    startTimerHz (30);
}

C33VocalEditor::~C33VocalEditor()
{
    proc.onPresetChanged = nullptr;
    stopTimer();
    setLookAndFeel (nullptr);
}

void C33VocalEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
}

void C33VocalEditor::timerCallback()
{
    inLevel = proc.meterIn.load();
    outLevel = proc.meterOut.load();
    compGr = proc.meterComp.load();
    deessGr = proc.meterDeess.load();
    limGr = proc.meterLim.load();
    autoDb = proc.meterAuto.load();
    repaint (meterArea);
}

void C33VocalEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // patrón de fondo muy sutil
    for (int ix = 0; ix < 6; ++ix)
        drawSeedOfLife (g, { 120.0f + (float) ix * 190.0f, (float) getHeight() - 40.0f }, 60.0f, gold.withAlpha (0.025f), 1.0f);

    // logo
    drawSeedOfLife (g, { 40.0f, 42.0f }, 9.0f, gold, 1.2f);
    g.setColour (text);
    g.setFont (font (26.0f, true));
    g.drawText ("C33", 76, 18, 80, 30, juce::Justification::centredLeft);
    g.setColour (gold);
    g.setFont (font (13.0f, true));
    g.drawText ("V O C A L", 77, 46, 120, 16, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (font (11.0f));
    g.drawText ("v0.1", 150, 26, 40, 16, juce::Justification::centredLeft);

    drawMeters (g);
}

void C33VocalEditor::drawMeters (juce::Graphics& g)
{
    auto r = meterArea;
    g.setFont (font (11.0f, true));

    // Niveles de entrada y salida (barras horizontales)
    auto levelBar = [&] (const juce::String& name, float peak, juce::Rectangle<int> row)
    {
        g.setColour (textDim);
        g.drawText (name, row.removeFromLeft (34), juce::Justification::centredLeft);
        auto bar = row.reduced (0, 4).toFloat();
        g.setColour (track);
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1.5f ? juce::Colour (0xffd9534f) : gold);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac), 3.0f);
    };

    auto left = r.removeFromLeft (200);
    levelBar ("IN", inLevel, left.removeFromTop (left.getHeight() / 2));
    levelBar ("OUT", outLevel, left);

    r.removeFromLeft (16);

    // Reducciones de ganancia
    auto grText = [&] (const juce::String& name, float db, juce::Rectangle<int> cell, bool signedValue = false)
    {
        g.setColour (textDim);
        g.drawText (name, cell.removeFromTop (cell.getHeight() / 2), juce::Justification::centred);
        g.setColour (std::fabs (db) > 0.05f ? gold : textDim);
        const juce::String v = signedValue ? ((db >= 0 ? "+" : "") + juce::String (db, 1))
                                           : (db > 0.05f ? "-" + juce::String (db, 1) : juce::String ("0.0"));
        g.drawText (v + " dB", cell, juce::Justification::centred);
    };
    const int cw = r.getWidth() / 4;
    grText ("COMP", compGr, r.removeFromLeft (cw));
    grText ("DE-ESS", deessGr, r.removeFromLeft (cw));
    grText ("LIM", limGr, r.removeFromLeft (cw));
    grText ("AUTO", autoDb, r, true);
}

void C33VocalEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (84).reduced (16, 14);

    header.removeFromLeft (200);
    auto presetArea = header.removeFromLeft (300).withSizeKeepingCentre (300, 32);
    prevButton.setBounds (presetArea.removeFromLeft (32));
    nextButton.setBounds (presetArea.removeFromRight (32));
    presetBox.setBounds (presetArea.reduced (6, 0));

    header.removeFromLeft (24);
    meterArea = header;

    auto body = r.reduced (16, 0).withTrimmedBottom (16);
    const int widths[] = { 112, 112, 172, 162, 172, 112, 112 };
    const int gap = 8;
    for (size_t i = 0; i < cards.size(); ++i)
    {
        cards[i]->setBounds (body.removeFromLeft (widths[i]));
        body.removeFromLeft (gap);
    }
}

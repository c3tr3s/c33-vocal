#include "PluginEditor.h"

using namespace c33ui;
namespace P = ParamID;

namespace
{
    constexpr int kKnobW = 108, kKnobH = 128;

    // Coloca componentes en fila, centrados
    void row (juce::Rectangle<int> area, std::initializer_list<std::pair<juce::Component*, int>> items, int gap = 14)
    {
        int total = 0;
        for (auto& it : items) total += it.second;
        total += gap * ((int) items.size() - 1);
        int x = area.getX() + std::max (0, (area.getWidth() - total) / 2);
        for (auto& it : items)
        {
            const int h = (dynamic_cast<Knob*> (it.first) != nullptr) ? kKnobH : 36;
            it.first->setBounds (x, area.getCentreY() - h / 2, it.second, h);
            x += it.second + gap;
        }
    }
}

//==============================================================================
ModuleView::ModuleView (C33VocalProcessor& p, const char* t, const char* d, juce::Colour a, const char* powerParam)
    : proc (p), title (utf8 (t)), description (utf8 (d)), accent (a)
{
    if (powerParam != nullptr)
        power = add<Toggle> (proc.apvts, powerParam, "Encendido", "Enciende o apaga este módulo para comparar.", accent);
}

void ModuleView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (accent.withAlpha (0.35f));
    g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.2f);

    // franja de color arriba
    juce::Path stripe;
    stripe.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), 6.0f, 3.0f, 3.0f, true, true, false, false);
    g.setColour (accent);
    g.fillPath (stripe);

    auto head = getLocalBounds().removeFromTop (60).reduced (22, 10);
    g.setColour (accent);
    g.setFont (font (22.0f, true));
    g.drawText (title, head.removeFromLeft (170), juce::Justification::centredLeft);
    g.setColour (col::textDim.brighter (0.25f));
    g.setFont (font (13.5f));
    g.drawText (description, head.withTrimmedRight (170), juce::Justification::centredLeft);

    g.setFont (font (12.0f, true));
    for (auto& c : captions)
    {
        g.setColour (col::textDim);
        g.drawText (c.text, c.r, juce::Justification::centred);
    }
}

void ModuleView::resized()
{
    captions.clear();
    if (power != nullptr) power->setBounds (getWidth() - 22 - 150, 16, 150, 30);
    layout (getLocalBounds().withTrimmedTop (62).reduced (18, 0).withTrimmedBottom (16));
}

//==============================================================================
namespace
{
class PreampView final : public ModuleView
{
public:
    explicit PreampView (C33VocalProcessor& p)
        : ModuleView (p, "PREAMP", "Pone tu voz al nivel correcto y le da calidez de válvula.", col::pre, P::preOn)
    {
        meter = add<BigMeter> (proc, BigMeter::Kind::Input);
        curve = add<TubeCurve> (proc);
        input = add<Knob> (proc.apvts, P::input, "Entrada", "Sube o baja el volumen que entra al plugin.", col::pre);
        tube = add<Knob> (proc.apvts, P::tube, "Tube", "Saturación suave de válvula: calidez y densidad.", col::pre);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        meter->setBounds (b.removeFromTop (120));
        b.removeFromTop (14);
        auto right = b.removeFromRight (360);
        curve->setBounds (b);
        auto steps = right.removeFromBottom (110).reduced (16, 0);
        caption (steps.removeFromTop (34), "1. Canta tu parte más fuerte");
        caption (steps.removeFromTop (34), "2. Gira ENTRADA hasta la zona ideal");
        caption (steps.removeFromTop (34), "3. Añade Tube al gusto");
        row (right, { { input, kKnobW + 20 }, { tube, kKnobW + 20 } }, 30);
    }
    BigMeter* meter; TubeCurve* curve; Knob* input; Knob* tube;
};

class EqView final : public ModuleView
{
public:
    explicit EqView (C33VocalProcessor& p)
        : ModuleView (p, "EQ", "Esculpe el tono: limpia graves, quita lodo y da brillo. Arrastra los puntos.", col::eq, P::eqOn)
    {
        spectrum = add<SpectrumEq> (proc);
        hpf = add<Segmented> (proc.apvts, P::hpf, "1 · Corte de graves: quita ruido, golpes y pops del micro.", col::bandHpf);
        body = add<Knob> (proc.apvts, P::body, "Cuerpo", "2 · Graves de la voz (190 Hz): más peso o más fina.", col::bandBody, true);
        mud = add<Knob> (proc.apvts, P::mud, "Lodo", "3 · Quita el sonido a caja o a habitación (340 Hz).", col::bandMud);
        pres = add<Knob> (proc.apvts, P::presence, "Presencia", "4 · Empuja la voz al frente de la mezcla (3.2 kHz).", col::bandPres, true);
        air = add<Knob> (proc.apvts, P::air, "Aire", "5 · Brillo arriba para que la voz respire.", col::bandAir);
        airFreq = add<Segmented> (proc.apvts, P::airFreq, "Frecuencia del Aire", col::bandAir, juce::StringArray { "8k", "12k", "16k" });
        body->setDotColour (col::bandBody); mud->setDotColour (col::bandMud); pres->setDotColour (col::bandPres); air->setDotColour (col::bandAir);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        spectrum->setBounds (b.removeFromTop (b.getHeight() - 150));
        b.removeFromTop (10);
        auto left = b.removeFromLeft (310);
        caption (left.removeFromTop (30).withTrimmedTop (14), "1 · CORTE DE GRAVES");
        hpf->setBounds (left.removeFromTop (40).reduced (0, 2));
        auto right = b.removeFromRight (180);
        caption (right.removeFromTop (30).withTrimmedTop (14), "FRECUENCIA DEL AIRE");
        airFreq->setBounds (right.removeFromTop (40).reduced (0, 2));
        row (b, { { body, kKnobW }, { mud, kKnobW }, { pres, kKnobW }, { air, kKnobW } }, 18);
    }
    SpectrumEq* spectrum; Segmented* hpf; Segmented* airFreq; Knob* body; Knob* mud; Knob* pres; Knob* air;
};

class DynView final : public ModuleView
{
public:
    explicit DynView (C33VocalProcessor& p)
        : ModuleView (p, "DYN", "Controla el volumen de la voz: estable, sin eses y con cuerpo de cinta.", col::dyn, P::dynOn)
    {
        history = add<DynamicsHistory> (proc);
        curve = add<CompressorCurve> (proc);
        comp = add<Knob> (proc.apvts, P::comp, "Comp", "Cuánto se comprime. El volumen se compensa solo.", col::dyn);
        mode = add<Segmented> (proc.apvts, P::compMode, "Clean: suave y uniforme. Punch: rápido y agresivo, ideal para trap.", col::dyn);
        deess = add<Knob> (proc.apvts, P::deess, "De-esser", "Baja las eses y las tes (franja cian en el gráfico).", col::eq);
        essHz = add<Knob> (proc.apvts, P::deessFreq, "Eses Hz", "Dónde están las eses de tu voz (normalmente 5-8 kHz).", col::eq);
        tape = add<Knob> (proc.apvts, P::tape, "Tape", "Saturación de cinta: pega la voz y redondea los picos.", col::dyn);
        gate = add<Toggle> (proc.apvts, P::gateOn, "Puerta", "Corta el ruido de fondo entre frases.", col::dyn);
        gateThr = add<Knob> (proc.apvts, P::gateThr, "Umbral", "Por debajo de este nivel la puerta se cierra.", col::dyn);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        auto top = b.removeFromTop (b.getHeight() - 160);
        curve->setBounds (top.removeFromRight (top.getHeight()));
        top.removeFromRight (12);
        history->setBounds (top);
        b.removeFromTop (12);

        auto compArea = b.removeFromLeft (330);
        auto modeCol = compArea.removeFromRight (180);
        comp->setBounds (compArea.withSizeKeepingCentre (kKnobW + 20, kKnobH));
        caption (modeCol.removeFromTop (44).withTrimmedTop (22), "MODO");
        mode->setBounds (modeCol.removeFromTop (40).reduced (0, 2));

        auto gateArea = b.removeFromRight (250);
        auto gcol = gateArea.removeFromLeft (120);
        gate->setBounds (gcol.withSizeKeepingCentre (112, 32));
        gateThr->setBounds (gateArea.withSizeKeepingCentre (kKnobW, kKnobH));
        row (b, { { deess, kKnobW }, { essHz, kKnobW }, { tape, kKnobW } }, 10);
    }
    DynamicsHistory* history; CompressorCurve* curve; Knob* comp; Segmented* mode; Knob* deess; Knob* essHz; Knob* tape; Toggle* gate; Knob* gateThr;
};

class SpaceView final : public ModuleView
{
public:
    explicit SpaceView (C33VocalProcessor& p)
        : ModuleView (p, "SPACE", "Pone la voz en una sala y le añade ecos al tempo. Duck: se apartan mientras cantas.", col::space)
    {
        revShape = add<ReverbShape> (proc);
        revOn = add<Toggle> (proc.apvts, P::revOn, "Reverb", "Activa la reverb.", col::space);
        revType = add<Segmented> (proc.apvts, P::revType, "Room: corta. Plate: brillante, clásica en voces. Hall: grande.", col::space);
        revSend = add<Knob> (proc.apvts, P::revSend, "Cantidad", "Cuánta reverb.", col::space);
        revSize = add<Knob> (proc.apvts, P::revSize, "Tamaño", "Duración de la cola.", col::space);
        revTone = add<Knob> (proc.apvts, P::revTone, "Tono", "Oscura o brillante.", col::space);
        revDuck = add<Knob> (proc.apvts, P::revDuck, "Duck", "Baja la reverb mientras cantas y la sube en los huecos.", col::space);

        dlyTaps = add<DelayTaps> (proc);
        dlyOn = add<Toggle> (proc.apvts, P::dlyOn, "Delay", "Activa el eco, sincronizado al BPM del proyecto.", col::space);
        dlyPing = add<Toggle> (proc.apvts, P::dlyPing, "Ping-pong", "El eco rebota entre izquierda y derecha.", col::space);
        dlyDiv = add<Segmented> (proc.apvts, P::dlyDiv, "Cada cuánto se repite el eco, en figuras musicales.", col::space);
        dlySend = add<Knob> (proc.apvts, P::dlySend, "Cantidad", "Cuánto eco.", col::space);
        dlyFb = add<Knob> (proc.apvts, P::dlyFb, "Repetic.", "Cuántas veces se repite.", col::space);
        dlyTone = add<Knob> (proc.apvts, P::dlyTone, "Tono", "Ecos oscuros (tipo cinta) o brillantes.", col::space);
        dlyDuck = add<Knob> (proc.apvts, P::dlyDuck, "Duck", "Baja el eco mientras cantas.", col::space);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        auto left = b.removeFromLeft (b.getWidth() / 2 - 8);
        b.removeFromLeft (16);
        auto right = b;

        auto half = [&] (juce::Rectangle<int> r, Visual* vis, std::initializer_list<std::pair<juce::Component*, int>> bar,
                         Knob* k1, Knob* k2, Knob* k3, Knob* k4)
        {
            vis->setBounds (r.removeFromTop (r.getHeight() - 190));
            r.removeFromTop (10);
            row (r.removeFromTop (40), bar, 10);
            row (r, { { k1, kKnobW - 8 }, { k2, kKnobW - 8 }, { k3, kKnobW - 8 }, { k4, kKnobW - 8 } }, 8);
        };
        half (left, revShape, { { revOn, 120 }, { revType, 250 } }, revSend, revSize, revTone, revDuck);
        half (right, dlyTaps, { { dlyOn, 108 }, { dlyDiv, 250 }, { dlyPing, 130 } }, dlySend, dlyFb, dlyTone, dlyDuck);
    }
    ReverbShape* revShape; Toggle* revOn; Segmented* revType; Knob* revSend; Knob* revSize; Knob* revTone; Knob* revDuck;
    DelayTaps* dlyTaps; Toggle* dlyOn; Toggle* dlyPing; Segmented* dlyDiv; Knob* dlySend; Knob* dlyFb; Knob* dlyTone; Knob* dlyDuck;
};

class FlavorView final : public ModuleView
{
public:
    explicit FlavorView (C33VocalProcessor& p)
        : ModuleView (p, "FLAVOR", "Color y ancho: distorsión, voz de teléfono y doblador estéreo.", col::flavor)
    {
        sat = add<SaturationCurve> (proc);
        mode = add<Segmented> (proc.apvts, P::flavorMode, "Elige el efecto de color.", col::flavor);
        drive = add<Knob> (proc.apvts, P::flavorDrive, "Drive", "Intensidad del efecto.", col::flavor);
        mix = add<Knob> (proc.apvts, P::flavorMix, "Mezcla", "Cuánto efecto se mezcla con la voz.", col::flavor);
        field = add<StereoField> (proc);
        width = add<Knob> (proc.apvts, P::width, "Ancho", "Doblador estéreo: abre la voz a los lados.", col::flavor);
        mono = add<Toggle> (proc.apvts, P::mono, "Mono", "Suma todo a mono (para comprobar la mezcla).", col::flavor);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        auto left = b.removeFromLeft (b.getWidth() * 3 / 5);
        b.removeFromLeft (16);
        sat->setBounds (left.removeFromTop (left.getHeight() - 190));
        left.removeFromTop (10);
        row (left.removeFromTop (40), { { mode, 330 } });
        row (left, { { drive, kKnobW + 10 }, { mix, kKnobW + 10 } }, 40);

        field->setBounds (b.removeFromTop (b.getHeight() - 190));
        b.removeFromTop (10);
        b.removeFromTop (40);
        row (b, { { width, kKnobW + 10 }, { mono, 110 } }, 30);
    }
    SaturationCurve* sat; Segmented* mode; Knob* drive; Knob* mix; StereoField* field; Knob* width; Toggle* mono;
};

class OutView final : public ModuleView
{
public:
    explicit OutView (C33VocalProcessor& p)
        : ModuleView (p, "SALIDA", "Volumen final y protección: la voz nunca pasa del techo.", col::out)
    {
        meter = add<BigMeter> (proc, BigMeter::Kind::Output);
        autoGain = add<Toggle> (proc.apvts, P::autoGain, "Auto nivel", "Iguala el volumen de salida al de entrada: compara con bypass sin engañarte.", col::out);
        output = add<Knob> (proc.apvts, P::output, "Salida", "Volumen final.", col::out);
        lim = add<Toggle> (proc.apvts, P::limOn, "Limitador", "Evita que la voz pase del techo.", col::out);
        ceiling = add<Knob> (proc.apvts, P::ceiling, "Techo", "Nivel máximo de salida.", col::out);
    }
    juce::Rectangle<int> infoArea;
    void paintOverChildren (juce::Graphics& g) override
    {
        auto r = infoArea;
        auto cell = [&] (juce::Rectangle<int> c, const juce::String& name, const juce::String& value, const juce::String& hint)
        {
            g.setColour (col::panel2); g.fillRoundedRectangle (c.toFloat(), 10.0f);
            c.reduce (16, 10);
            g.setColour (col::textDim); g.setFont (font (12.0f, true)); g.drawText (name, c.removeFromTop (18), juce::Justification::centredLeft);
            g.setColour (col::out); g.setFont (font (30.0f, true)); g.drawText (value, c.removeFromTop (40), juce::Justification::centredLeft);
            g.setColour (col::textDim); g.setFont (font (12.0f)); g.drawFittedText (hint, c, juce::Justification::topLeft, 2);
        };
        const float a = proc.meterAuto.load(), l = proc.meterLim.load();
        cell (r.removeFromLeft (r.getWidth() / 2 - 8), "AUTO NIVEL", (a >= 0 ? "+" : "") + juce::String (a, 1) + " dB",
              utf8 ("Lo que el plugin compensa para que suene igual de fuerte que sin él."));
        r.removeFromLeft (16);
        cell (r, "LIMITADOR", "-" + juce::String (l, 1) + " dB", utf8 ("Cuánto baja ahora mismo para no pasar del techo."));
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        meter->setBounds (b.removeFromTop (120));
        b.removeFromTop (16);
        infoArea = b.removeFromLeft (b.getWidth() / 2).withTrimmedBottom (b.getHeight() > 170 ? b.getHeight() - 170 : 0);
        b.removeFromLeft (20);
        auto c1 = b.removeFromLeft (b.getWidth() / 2), c2 = b;
        autoGain->setBounds (c1.removeFromTop (40).withSizeKeepingCentre (150, 32));
        output->setBounds (c1.removeFromTop (kKnobH + 10).withSizeKeepingCentre (kKnobW + 20, kKnobH));
        lim->setBounds (c2.removeFromTop (40).withSizeKeepingCentre (150, 32));
        ceiling->setBounds (c2.removeFromTop (kKnobH + 10).withSizeKeepingCentre (kKnobW + 20, kKnobH));
    }
    BigMeter* meter; Toggle* autoGain; Knob* output; Toggle* lim; Knob* ceiling;
};
}

//==============================================================================
juce::Rectangle<float> ChainStrip::blockRect (int i) const
{
    const float gap = 26.0f;
    const float w = ((float) getWidth() - gap * 5.0f) / 6.0f;
    return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
}

juce::Rectangle<float> ChainStrip::powerRect (int i) const
{
    const auto b = blockRect (i);
    return { b.getRight() - 30.0f, b.getY() + 10.0f, 20.0f, 20.0f };
}

void ChainStrip::refresh()
{
    auto& s = proc.apvts;
    auto f = [&] (const char* id) { return s.getRawParameterValue (id)->load(); };
    const juce::StringArray hpfNames { "sin corte", "60 Hz", "80 Hz", "100 Hz", "120 Hz", "150 Hz" };
    const juce::StringArray revNames { "Room", "Plate", "Hall" }, divNames { "1/4", "1/8", "1/8.", "1/16", "1/4.", "1/2" };
    const juce::StringArray flavNames { "Off", utf8 ("Saturación"), utf8 ("Teléfono") };

    const float inDb = juce::Decibels::gainToDecibels (proc.meterIn.load(), -60.0f);
    blocks[0] = { "PREAMP", col::pre, inDb > -59.0f ? "Pico " + juce::String (juce::roundToInt (inDb)) + " dB" : utf8 ("Esperando voz"), f (P::preOn) > 0.5f };
    blocks[1] = { "EQ", col::eq, "Corte " + hpfNames[juce::roundToInt (f (P::hpf))], f (P::eqOn) > 0.5f };
    blocks[2] = { "DYN", col::dyn, "Comp -" + juce::String (proc.meterComp.load(), 1) + " dB", f (P::dynOn) > 0.5f };
    const bool rev = f (P::revOn) > 0.5f, dly = f (P::dlyOn) > 0.5f;
    juce::String sp = (rev ? revNames[juce::roundToInt (f (P::revType))] : juce::String()) + (rev && dly ? " + " : "")
                      + (dly ? "Eco " + divNames[juce::roundToInt (f (P::dlyDiv))] : juce::String());
    blocks[3] = { "SPACE", col::space, sp.isEmpty() ? juce::String ("Seca") : sp, rev || dly };
    const int fm = juce::roundToInt (f (P::flavorMode));
    blocks[4] = { "FLAVOR", col::flavor, flavNames[fm] + " · Ancho " + juce::String (juce::roundToInt (f (P::width) * 100)) + "%", fm > 0 || f (P::width) > 0.01f };
    blocks[5] = { "SALIDA", col::out, "Lim -" + juce::String (proc.meterLim.load(), 1) + " dB", f (P::limOn) > 0.5f };
    repaint();
}

void ChainStrip::paint (juce::Graphics& g)
{
    for (int i = 0; i < 6; ++i)
    {
        const auto& b = blocks[(size_t) i];
        const auto r = blockRect (i);
        const bool sel = i == selected, hot = i == hover;

        g.setColour (sel ? b.colour.withAlpha (0.22f) : (hot ? col::panel2.brighter (0.05f) : col::panel));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (sel ? b.colour : b.colour.withAlpha (b.on ? 0.45f : 0.18f));
        g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, sel ? 2.0f : 1.0f);

        // barra de color a la izquierda
        g.setColour (b.on ? b.colour : b.colour.withAlpha (0.25f));
        g.fillRoundedRectangle (r.getX() + 10.0f, r.getY() + 14.0f, 4.0f, r.getHeight() - 28.0f, 2.0f);

        auto text = r.withTrimmedLeft (24.0f).withTrimmedRight (34.0f);
        g.setColour (b.on ? col::text : col::textDim);
        g.setFont (font (15.0f, true));
        g.drawText (b.name, text.removeFromTop (r.getHeight() * 0.55f).withTrimmedTop (8.0f), juce::Justification::bottomLeft);
        g.setColour (b.on ? b.colour.brighter (0.2f) : col::textDim);
        g.setFont (font (11.5f, true));
        g.drawText (b.info, text.withTrimmedTop (4.0f), juce::Justification::topLeft);

        // botón de encendido
        const auto pr = powerRect (i);
        g.setColour (b.on ? b.colour : col::track);
        g.fillEllipse (pr);
        g.setColour (b.on ? col::bg : col::textDim);
        juce::Path pw;
        pw.addCentredArc (pr.getCentreX(), pr.getCentreY(), 5.0f, 5.0f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
        g.strokePath (pw, juce::PathStrokeType (1.6f));
        g.drawLine (pr.getCentreX(), pr.getCentreY() - 7.0f, pr.getCentreX(), pr.getCentreY() - 1.0f, 1.6f);

        // flecha al siguiente módulo
        if (i < 5)
        {
            const float ax = r.getRight() + 6.0f, ay = r.getCentreY();
            juce::Path arrow;
            arrow.startNewSubPath (ax, ay); arrow.lineTo (ax + 12.0f, ay);
            g.setColour (col::textDim.withAlpha (0.6f));
            g.strokePath (arrow, juce::PathStrokeType (1.5f));
            juce::Path head; head.addTriangle (ax + 14.0f, ay, ax + 8.0f, ay - 4.0f, ax + 8.0f, ay + 4.0f);
            g.fillPath (head);
        }
    }
}

void ChainStrip::togglePower (int i)
{
    auto& s = proc.apvts;
    auto setB = [&] (const char* id, bool v) { if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (v ? 1.0f : 0.0f); };
    auto getB = [&] (const char* id) { return s.getRawParameterValue (id)->load() > 0.5f; };
    switch (i)
    {
        case 0: setB (P::preOn, ! getB (P::preOn)); break;
        case 1: setB (P::eqOn, ! getB (P::eqOn)); break;
        case 2: setB (P::dynOn, ! getB (P::dynOn)); break;
        case 3: { const bool any = getB (P::revOn) || getB (P::dlyOn); setB (P::revOn, ! any); setB (P::dlyOn, ! any); break; }
        case 4:
        {
            auto* m = s.getParameter (P::flavorMode);
            const bool on = s.getRawParameterValue (P::flavorMode)->load() > 0.5f;
            m->setValueNotifyingHost (m->convertTo0to1 (on ? 0.0f : 1.0f));
            break;
        }
        case 5: setB (P::limOn, ! getB (P::limOn)); break;
        default: break;
    }
    refresh();
}

void ChainStrip::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 6; ++i)
    {
        if (powerRect (i).expanded (4.0f).contains (e.position)) { togglePower (i); return; }
        if (blockRect (i).contains (e.position)) { if (onSelect) onSelect (i); return; }
    }
}

void ChainStrip::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < 6; ++i) if (blockRect (i).contains (e.position)) h = i;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
C33VocalEditor::C33VocalEditor (C33VocalProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    views.push_back (std::make_unique<PreampView> (proc));
    views.push_back (std::make_unique<EqView> (proc));
    views.push_back (std::make_unique<DynView> (proc));
    views.push_back (std::make_unique<SpaceView> (proc));
    views.push_back (std::make_unique<FlavorView> (proc));
    views.push_back (std::make_unique<OutView> (proc));
    for (auto& v : views) addChildComponent (*v);

    chain.onSelect = [this] (int i) { showModule (i); };
    addAndMakeVisible (chain);

    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTooltip (utf8 ("Presets de fábrica: elige uno y ajusta a tu voz."));
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0 && idx != proc.getCurrentProgram()) proc.setCurrentProgram (idx);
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

    setSize (1120, 720);
    showModule (1);
    startTimerHz (30);
}

C33VocalEditor::~C33VocalEditor()
{
    proc.onPresetChanged = nullptr;
    stopTimer();
    setLookAndFeel (nullptr);
}

void C33VocalEditor::showModule (int index)
{
    current = juce::jlimit (0, (int) views.size() - 1, index);
    for (int i = 0; i < (int) views.size(); ++i) views[(size_t) i]->setVisible (i == current);
    chain.selected = current;
    chain.refresh();
    repaint();
}

void C33VocalEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
}

void C33VocalEditor::timerCallback()
{
    views[(size_t) current]->updateVisuals();
    if (current == 5) views[(size_t) current]->repaint();
    static int tick = 0;
    if (++tick % 3 == 0) chain.refresh();
}

void C33VocalEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    for (int ix = 0; ix < 7; ++ix)
        drawSeedOfLife (g, { 80.0f + (float) ix * 170.0f, (float) getHeight() - 30.0f }, 50.0f, col::gold.withAlpha (0.02f), 1.0f);

    drawSeedOfLife (g, { 42.0f, 36.0f }, 9.0f, col::gold, 1.2f);
    g.setColour (col::text);
    g.setFont (font (26.0f, true));
    g.drawText ("C33", 78, 12, 80, 30, juce::Justification::centredLeft);
    g.setColour (col::gold);
    g.setFont (font (12.0f, true));
    g.drawText ("V O C A L", 79, 40, 120, 16, juce::Justification::centredLeft);
    g.setColour (col::textDim);
    g.setFont (font (11.0f));
    g.drawText ("v0.2", 150, 20, 40, 16, juce::Justification::centredLeft);

    g.setColour (col::textDim);
    g.setFont (font (12.0f));
    g.drawText (utf8 ("Toca un módulo para editarlo · El botón redondo lo enciende o apaga · Doble clic en un control lo resetea"),
                getLocalBounds().removeFromBottom (24), juce::Justification::centred);
}

void C33VocalEditor::resized()
{
    auto r = getLocalBounds().reduced (16, 0);
    auto header = r.removeFromTop (72).reduced (0, 16);
    header.removeFromLeft (220);
    auto presetArea = header.removeFromLeft (380);
    prevButton.setBounds (presetArea.removeFromLeft (40));
    nextButton.setBounds (presetArea.removeFromRight (40));
    presetBox.setBounds (presetArea.reduced (8, 0));

    chain.setBounds (r.removeFromTop (78));
    r.removeFromTop (12);
    r.removeFromBottom (26);
    for (auto& v : views) v->setBounds (r);
}

#include "PluginEditor.h"
#include "ui/Studio.h"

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

    auto head = getLocalBounds().removeFromTop (62).reduced (22, 8);
    g.setColour (accent);
    g.setFont (font (22.0f, true));
    g.drawFittedText (title, head.removeFromLeft (150), juce::Justification::centredLeft, 1, 0.8f);
    if (power != nullptr) head.removeFromRight (150 + 22);     // nunca pisa el interruptor
    g.setColour (col::textDim.brighter (0.25f));
    g.setFont (font (13.5f));
    g.drawFittedText (description, head.withTrimmedLeft (10), juce::Justification::centredLeft, 2, 0.9f);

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
        : ModuleView (p, "CLEAN", "Arregla la toma antes de todo: nivel, sala y aspereza de un home studio.", col::pre, P::preOn)
    {
        meter = add<BigMeter> (proc, BigMeter::Kind::Input);
        clean = add<CleanMeters> (proc);
        input = add<Knob> (proc.apvts, P::input, "Entrada", "Sube o baja el volumen que entra al plugin.", col::pre);
        lev = add<Knob> (proc.apvts, P::leveler, "Nivelador", "Iguala el volumen de tu voz hacia -18 dBFS (como el Auto-Level de Nectar).", col::pre);
        tube = add<Knob> (proc.apvts, P::tube, "Tube", "Saturación suave de válvula: calidez y densidad.", col::pre);
        room = add<Knob> (proc.apvts, P::room, "Sala", "Quita el sonido a habitación sin tratar (180-350 Hz), solo cuando sobra.", col::bandMud);
        harsh = add<Knob> (proc.apvts, P::harsh, "Aspereza", "Suaviza la dureza de micros baratos (2,5-4,2 kHz), solo cuando aparece.", col::bandPres);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        meter->setBounds (b.removeFromTop (112));
        b.removeFromTop (12);
        clean->setBounds (b.removeFromLeft (440));
        b.removeFromLeft (16);
        auto r1 = b.removeFromTop (b.getHeight() / 2);
        row (r1, { { input, kKnobW }, { lev, kKnobW }, { tube, kKnobW } }, 30);
        row (b, { { room, kKnobW }, { harsh, kKnobW } }, 30);
    }
    BigMeter* meter; CleanMeters* clean; Knob* input; Knob* lev; Knob* tube; Knob* room; Knob* harsh;
};

class EqView final : public ModuleView
{
public:
    explicit EqView (C33VocalProcessor& p)
        : ModuleView (p, "EQ COLOR", "EQ de color de 10 bandas: da carácter y presencia. Lo quirúrgico, en tu Pro-Q.", col::eq, P::eqOn)
    {
        spectrum = add<SpectrumEq> (proc);
        hpf = add<Segmented> (proc.apvts, P::hpf, "Corte de graves en Hz (24 dB/oct): quita ruido, golpes y pops del micro.", col::bandHpf,
                              juce::StringArray { "Off", "60", "80", "100", "120", "150" });
        iron = add<Knob> (proc.apvts, P::iron, "Iron", "Saturación de transformador: densidad y armónicos, como un EQ de consola apretado.", col::eq);
        dPres = add<Knob> (proc.apvts, P::dynPres, "Presencia+", "Presencia a 3,5 kHz que solo sube cuando cantas.", col::bandPres);
        dAir = add<Knob> (proc.apvts, P::dynAir, "Aire+", "Aire arriba (12 kHz+) que solo sube cuando cantas: no levanta el ruido.", col::bandAir);
        const char* labels[10] = { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
        const char* tips[10] = { "Sub (estante): casi nunca en voz.", "Grave profundo.", "Calidez y peso.", "Cuerpo / caja: bájalo si suena a habitación.",
                                 "Nasal / boxy.", "Medios: presencia de la voz hablada.", "Mordida y claridad.", "Presencia: la voz delante del beat.",
                                 "Brillo y definición (cuidado con las eses).", "Aire (estante): brillo arriba, como Fresh Air." };
        for (int b = 0; b < 10; ++b)
            faders[(size_t) b] = add<Fader> (proc.apvts, P::eq[b], juce::String (labels[b]), tips[b], bandColour (b));
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        spectrum->setBounds (b.removeFromTop (b.getHeight() - 200));
        b.removeFromTop (8);
        auto left = b.removeFromLeft (330);
        caption (left.removeFromTop (26).withTrimmedTop (8), "CORTE DE GRAVES (Hz)");
        hpf->setBounds (left.removeFromTop (38).reduced (0, 2));
        left.removeFromTop (4);
        row (left, { { iron, 100 }, { dPres, 100 }, { dAir, 100 } }, 6);
        b.removeFromLeft (20);
        const int fw = b.getWidth() / 10;
        for (int i = 0; i < 10; ++i) faders[(size_t) i]->setBounds (b.getX() + i * fw, b.getY(), fw, b.getHeight());
    }
    SpectrumEq* spectrum; Segmented* hpf; Knob* iron; Knob* dPres; Knob* dAir;
    std::array<Fader*, 10> faders {};
};

class DynView final : public ModuleView
{
public:
    explicit DynView (C33VocalProcessor& p)
        : ModuleView (p, "DYN", "Compresor con control total + compresión paralela integrada, de-esser, cinta y puerta.", col::dyn, P::dynOn)
    {
        history = add<DynamicsHistory> (proc);
        curve = add<CompressorCurve> (proc);
        comp = add<Knob> (proc.apvts, P::comp, "Comp", "Cuánto se comprime (baja el umbral). El volumen se compensa solo.", col::dyn);
        mode = add<Segmented> (proc.apvts, P::compMode, "Clean: detecta el nivel medio, más natural. Punch: detecta picos, más agresivo.", col::dyn);
        ratio = add<Knob> (proc.apvts, P::ratio, "Ratio", "Cuánto aplasta por encima del umbral. 2-4: natural. 6+: muy controlado.", col::dyn);
        attack = add<Knob> (proc.apvts, P::attack, "Ataque", "Rápido (1-3 ms): controla picos. Lento (10-30 ms): deja pasar el golpe de la consonante.", col::dyn);
        release = add<Knob> (proc.apvts, P::release, "Release", "Lo que tarda en soltar. Corto: más energía. Largo: más suave.", col::dyn);
        parallel = add<Knob> (proc.apvts, P::parallel, "Paralelo", "Compresión paralela (Nueva York): sube los detalles y la densidad sin perder pegada.", col::dyn);
        opto = add<Knob> (proc.apvts, P::opto, "Opto", "Segunda etapa suave tipo LA-2A (15/150 ms, 2,5:1): pega la voz y le da cuerpo.", col::dyn);
        deess = add<Knob> (proc.apvts, P::deess, "De-esser", "Baja las eses y las tes (franja cian en el gráfico).", col::eq);
        essHz = add<Knob> (proc.apvts, P::deessFreq, "Eses Hz", "Dónde están las eses de tu voz (normalmente 5-8 kHz).", col::eq);
        tape = add<Knob> (proc.apvts, P::tape, "Tape", "Saturación de cinta: pega la voz y redondea los picos.", col::dyn);
        gate = add<Toggle> (proc.apvts, P::gateOn, "Puerta", "Corta el ruido de fondo entre frases.", col::dyn);
        gateThr = add<Knob> (proc.apvts, P::gateThr, "Umbral", "Por debajo de este nivel la puerta se cierra.", col::dyn);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        auto top = b.removeFromTop (b.getHeight() - 2 * kKnobH - 8);
        curve->setBounds (top.removeFromRight (top.getHeight()));
        top.removeFromRight (12);
        history->setBounds (top);
        b.removeFromTop (8);
        auto r1 = b.removeFromTop (kKnobH);
        auto modeArea = r1.removeFromLeft (170);
        mode->setBounds (modeArea.withSizeKeepingCentre (160, 36));
        row (r1, { { comp, kKnobW }, { ratio, kKnobW }, { attack, kKnobW }, { release, kKnobW }, { parallel, kKnobW }, { opto, kKnobW } }, 4);
        row (b, { { deess, kKnobW }, { essHz, kKnobW }, { tape, kKnobW }, { gate, 112 }, { gateThr, kKnobW } }, 18);
    }
    DynamicsHistory* history; CompressorCurve* curve; Knob* comp; Segmented* mode; Knob* ratio; Knob* attack; Knob* release; Knob* parallel; Knob* opto;
    Knob* deess; Knob* essHz; Knob* tape; Toggle* gate; Knob* gateThr;
};

class SpaceView final : public ModuleView
{
public:
    explicit SpaceView (C33VocalProcessor& p)
        : ModuleView (p, "SPACE", "Reverb y eco al tempo. Duck: se apartan mientras cantas y florecen en los huecos (estilo ROA).", col::space)
    {
        revShape = add<ReverbShape> (proc);
        revOn = add<Toggle> (proc.apvts, P::revOn, "Reverb", "Activa la reverb.", col::space);
        revType = add<Segmented> (proc.apvts, P::revType, "Room: corta. Plate: brillante. Hall: grande. Espacial: enorme y envolvente (ROA).", col::space);
        revSend = add<Knob> (proc.apvts, P::revSend, "Cantidad", "Cuánta reverb.", col::space);
        revSize = add<Knob> (proc.apvts, P::revSize, "Tamaño", "Duración de la cola.", col::space);
        revTone = add<Knob> (proc.apvts, P::revTone, "Tono", "Oscura (los agudos se apagan antes) o brillante.", col::space);
        revLow = add<Knob> (proc.apvts, P::revLowCut, "Low cut", "Quita graves solo de la reverb para que no embarre.", col::space);
        revHigh = add<Knob> (proc.apvts, P::revHighCut, "High cut", "Quita agudos solo de la reverb: más oscura y lejana.", col::space);
        revDuck = add<Knob> (proc.apvts, P::revDuck, "Duck", "Cuánto baja la reverb mientras cantas (sidechain de la voz).", col::space);
        duckRel = add<Knob> (proc.apvts, P::duckRelease, "Vuelta", "Lo que tarda la reverb en volver a subir al callarte.", col::space);

        dlyTaps = add<DelayTaps> (proc);
        dlyOn = add<Toggle> (proc.apvts, P::dlyOn, "Delay", "Activa el eco, sincronizado al BPM del proyecto.", col::space);
        dlyPing = add<Toggle> (proc.apvts, P::dlyPing, "Ping-pong", "El eco rebota entre izquierda y derecha.", col::space);
        dlyDiv = add<Segmented> (proc.apvts, P::dlyDiv, "Cada cuánto se repite el eco, en figuras musicales.", col::space);
        dlySend = add<Knob> (proc.apvts, P::dlySend, "Cantidad", "Cuánto eco.", col::space);
        dlyFb = add<Knob> (proc.apvts, P::dlyFb, "Repetic.", "Cuántas veces se repite.", col::space);
        dlyTone = add<Knob> (proc.apvts, P::dlyTone, "Tono", "Ecos oscuros (tipo cinta) o brillantes.", col::space);
        dlyDuck = add<Knob> (proc.apvts, P::dlyDuck, "Duck", "Baja el eco mientras cantas.", col::space);
        dlyToRev = add<Knob> (proc.apvts, P::dlyToRev, "A reverb", "Manda los ecos a la reverb: más profundidad y sensación de coro.", col::space);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        auto left = b.removeFromLeft (b.getWidth() * 3 / 5 - 8);
        b.removeFromLeft (16);
        auto right = b;
        const int kw = 84;

        revShape->setBounds (left.removeFromTop (left.getHeight() - 186));
        left.removeFromTop (10);
        row (left.removeFromTop (40), { { revOn, 120 }, { revType, 380 } }, 12);
        row (left, { { revSend, kw }, { revSize, kw }, { revTone, kw }, { revLow, kw }, { revHigh, kw }, { revDuck, kw }, { duckRel, kw } }, 2);

        dlyTaps->setBounds (right.removeFromTop (right.getHeight() - 186));
        right.removeFromTop (10);
        auto bar = right.removeFromTop (40);
        dlyOn->setBounds (bar.removeFromLeft (100).reduced (0, 2));
        bar.removeFromLeft (6);
        dlyPing->setBounds (bar.removeFromRight (124).reduced (0, 2));
        bar.removeFromRight (6);
        dlyDiv->setBounds (bar.reduced (0, 2));
        row (right, { { dlySend, kw }, { dlyFb, kw }, { dlyTone, kw }, { dlyDuck, kw }, { dlyToRev, kw } }, 0);
    }
    ReverbShape* revShape; Toggle* revOn; Segmented* revType; Knob* revSend; Knob* revSize; Knob* revTone; Knob* revLow; Knob* revHigh; Knob* revDuck; Knob* duckRel;
    DelayTaps* dlyTaps; Toggle* dlyOn; Toggle* dlyPing; Segmented* dlyDiv; Knob* dlySend; Knob* dlyFb; Knob* dlyTone; Knob* dlyDuck; Knob* dlyToRev;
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

class DobleView final : public ModuleView
{
public:
    explicit DobleView (C33VocalProcessor& p)
        : ModuleView (p, "DOBLADOR", "Dos voces de apoyo a los lados con otros formantes y detune: coros gordos tipo Timbaland.", col::doubler)
    {
        visual = add<DoublerVisual> (proc);
        on = add<Toggle> (proc.apvts, P::dblOn, "Doblador", "Enciende el doblador: añade dos voces de apoyo (izquierda y derecha) detrás de la tuya. Mete 46 ms de latencia que FL compensa.", col::doubler);
        oct = add<Segmented> (proc.apvts, P::dblOctave, "Tono de los dobles. Igual: el mismo que tu voz. -1 oct: una octava más grave. +1 oct: una octava más aguda.", col::doubler);
        formant = add<Knob> (proc.apvts, P::dblFormant, "Formante", "Tamaño de la garganta sin cambiar la nota. Negativo = voz más grande y grave (tipo Timbaland). Positivo = más fina. Doble clic: 0.", col::doubler, true);
        detune = add<Knob> (proc.apvts, P::dblDetune, "Detune", "Separación de afinación entre las dos voces: una sube y la otra baja esta cantidad (en centésimas de semitono). Más = coro más ancho.", col::doubler);
        mix = add<Knob> (proc.apvts, P::dblMix, "Mezcla", "Volumen de las dos voces dobladas respecto a tu voz.", col::doubler);
        delay = add<Knob> (proc.apvts, P::dblDelay, "Retardo", "Cuánto después de tu voz entran los dobles (0-40 ms). Poco: pegados a ti. Mucho: coro más suelto.", col::doubler);
        low = add<Knob> (proc.apvts, P::dblLowCut, "Low cut", "Quita graves solo de los dobles para que no embarren tu voz principal.", col::doubler);
        high = add<Knob> (proc.apvts, P::dblHighCut, "High cut", "Quita agudos solo de los dobles: coros más oscuros y más atrás.", col::doubler);
    }
private:
    void layout (juce::Rectangle<int> b) override
    {
        auto controls = b.removeFromBottom (kKnobH);
        b.removeFromBottom (8);
        auto bar = b.removeFromBottom (40);
        auto note = b.removeFromBottom (24);
        b.removeFromBottom (6);
        visual->setBounds (b);
        caption (note, "Añade 46 ms de latencia mientras está encendido (FL la compensa). Para grabar, apágalo.");
        row (bar, { { on, 160 }, { oct, 300 } }, 24);
        row (controls, { { formant, kKnobW }, { detune, kKnobW }, { mix, kKnobW }, { delay, kKnobW }, { low, kKnobW }, { high, kKnobW } }, 28);
    }
    DoublerVisual* visual; Toggle* on; Segmented* oct; Knob* formant; Knob* detune; Knob* mix; Knob* delay; Knob* low; Knob* high;
};

class FxView final : public ModuleView
{
public:
    explicit FxView (C33VocalProcessor& p)
        : ModuleView (p, "FX STUDIO", "Pre-reverb a medida: captura una frase, moldéala y arrástrala a la playlist como audio.", col::studio)
    {
        studio = add<StudioPanel> (proc);
    }
private:
    void layout (juce::Rectangle<int> b) override { studio->setBounds (b); }
    StudioPanel* studio;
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
        meter->setBounds (b.removeFromTop (180));
        b.removeFromTop (20);
        // bloque inferior centrado en la altura que queda
        auto lower = b.withSizeKeepingCentre (b.getWidth(), std::min (b.getHeight(), 210));
        infoArea = lower.removeFromLeft (lower.getWidth() / 2);
        infoArea = infoArea.withSizeKeepingCentre (infoArea.getWidth(), 160);
        lower.removeFromLeft (20);
        auto c1 = lower.removeFromLeft (lower.getWidth() / 2), c2 = lower;
        autoGain->setBounds (c1.removeFromTop (44).withSizeKeepingCentre (150, 32));
        output->setBounds (c1.removeFromTop (kKnobH + 10).withSizeKeepingCentre (kKnobW + 20, kKnobH));
        lim->setBounds (c2.removeFromTop (44).withSizeKeepingCentre (150, 32));
        ceiling->setBounds (c2.removeFromTop (kKnobH + 10).withSizeKeepingCentre (kKnobW + 20, kKnobH));
    }
    BigMeter* meter; Toggle* autoGain; Knob* output; Toggle* lim; Knob* ceiling;
};
}

//==============================================================================
namespace
{
    struct ModuleStyle { const char* name; juce::Colour colour; };
    ModuleStyle styleOf (ModuleId m)
    {
        switch (m)
        {
            case ModuleId::Clean:  return { "CLEAN",  col::pre };
            case ModuleId::Eq:     return { "EQ",     col::eq };
            case ModuleId::Dyn:    return { "DYN",    col::dyn };
            case ModuleId::Flavor: return { "FLAVOR", col::flavor };
            case ModuleId::Doble:  return { "DOBLE",  col::doubler };
            case ModuleId::Space:  return { "SPACE",  col::space };
            case ModuleId::Studio: return { "STUDIO", col::studio };
            case ModuleId::Salida: return { "SALIDA", col::out };
            default: break;
        }
        return { "", col::gold };
    }
    constexpr float kChainGap = 18.0f;
}

juce::Rectangle<float> ChainStrip::blockRect (int i) const
{
    const float w = ((float) getWidth() - kChainGap * (float) (kNumModules - 1)) / (float) kNumModules;
    return { (float) i * (w + kChainGap), 0.0f, w, (float) getHeight() };
}

juce::Rectangle<float> ChainStrip::powerRect (int i) const
{
    const auto b = blockRect (i);
    return { b.getRight() - 28.0f, b.getY() + 9.0f, 18.0f, 18.0f };
}

void ChainStrip::refresh()
{
    auto& s = proc.apvts;
    auto f = [&] (const char* id) { return s.getRawParameterValue (id)->load(); };
    auto choices = [&] (const char* id) -> juce::StringArray
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id))) return c->choices;
        return {};
    };
    auto choice = [&] (const char* id) { const auto n = choices (id); return n[juce::jlimit (0, std::max (0, n.size() - 1), juce::roundToInt (f (id)))]; };
    auto setBlock = [&] (ModuleId m, const juce::String& info, bool on)
    {
        const auto st = styleOf (m);
        blocks[(size_t) toIndex (m)] = { st.name, st.colour, info, on };
    };

    const float inDb = juce::Decibels::gainToDecibels (proc.meterIn.load(), -60.0f);
    setBlock (ModuleId::Clean, inDb > -59.0f ? "Pico " + juce::String (juce::roundToInt (inDb)) + " dB" : utf8 ("Esperando voz"), f (P::preOn) > 0.5f);

    int bandsOn = 0; for (int b = 0; b < 10; ++b) bandsOn += std::fabs (f (P::eq[b])) > 0.05f;
    setBlock (ModuleId::Eq, juce::String (bandsOn) + " bandas", f (P::eqOn) > 0.5f);

    setBlock (ModuleId::Dyn, "Comp -" + juce::String (proc.meterComp.load(), 1) + " dB", f (P::dynOn) > 0.5f);

    const int fm = juce::roundToInt (f (P::flavorMode));
    setBlock (ModuleId::Flavor, choice (P::flavorMode) + " · " + juce::String (juce::roundToInt (f (P::width) * 100)) + "%", fm > 0 || f (P::width) > 0.01f);

    const float fo = f (P::dblFormant);
    juce::String fs = juce::String (fo, 1);
    if (fs.endsWith (".0")) fs = fs.dropLastCharacters (2);
    if (fo > 0.05f) fs = "+" + fs;
    setBlock (ModuleId::Doble, "Formante " + fs + " · " + juce::String (juce::roundToInt (f (P::dblMix) * 100)) + "%", f (P::dblOn) > 0.5f);

    const bool rev = f (P::revOn) > 0.5f, dly = f (P::dlyOn) > 0.5f;
    const juce::String sp = (rev ? choice (P::revType) : juce::String()) + (rev && dly ? " + " : "") + (dly ? choice (P::dlyDiv) : juce::String());
    setBlock (ModuleId::Space, sp.isEmpty() ? juce::String ("Seca") : sp, rev || dly);

    const int cs = proc.captureState.load();
    const juce::String capInfo = cs == C33VocalProcessor::capArmed ? utf8 ("Preparado")
                               : cs == C33VocalProcessor::capRecording ? utf8 ("● Capturando")
                               : cs == C33VocalProcessor::capDone ? utf8 ("Captura lista") : utf8 ("Pre-reverb");
    setBlock (ModuleId::Studio, capInfo, cs != C33VocalProcessor::capIdle);

    setBlock (ModuleId::Salida, "Lim -" + juce::String (proc.meterLim.load(), 1) + " dB", f (P::limOn) > 0.5f);
    repaint();
}

void ChainStrip::paint (juce::Graphics& g)
{
    for (int i = 0; i < kNumModules; ++i)
    {
        const auto& b = blocks[(size_t) i];
        const auto r = blockRect (i);
        const bool sel = i == toIndex (selected), hot = i == hover;

        g.setColour (sel ? b.colour.withAlpha (0.22f) : (hot ? col::panel2.brighter (0.05f) : col::panel));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (sel ? b.colour : b.colour.withAlpha (b.on ? 0.45f : 0.18f));
        g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, sel ? 2.0f : 1.0f);

        // barra de color a la izquierda
        g.setColour (b.on ? b.colour : b.colour.withAlpha (0.25f));
        g.fillRoundedRectangle (r.getX() + 9.0f, r.getY() + 14.0f, 4.0f, r.getHeight() - 28.0f, 2.0f);

        const float tx = r.getX() + 21.0f;
        const auto nameR = juce::Rectangle<float> (tx, r.getY() + 8.0f, r.getRight() - 34.0f - tx, 22.0f);
        const auto infoR = juce::Rectangle<float> (tx, r.getY() + 34.0f, r.getRight() - 8.0f - tx, 28.0f);
        g.setColour (b.on ? col::text : col::textDim);
        g.setFont (font (15.0f, true));
        g.drawFittedText (b.name, nameR.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (b.on ? b.colour.brighter (0.2f) : col::textDim);
        g.setFont (font (11.5f, true));
        g.drawFittedText (b.info, infoR.toNearestInt(), juce::Justification::topLeft, 2, 0.75f);

        // botón de encendido
        const auto pr = powerRect (i);
        g.setColour (b.on ? b.colour : col::track);
        g.fillEllipse (pr);
        g.setColour (b.on ? col::bg : col::textDim);
        juce::Path pw;
        pw.addCentredArc (pr.getCentreX(), pr.getCentreY(), 4.6f, 4.6f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
        g.strokePath (pw, juce::PathStrokeType (1.5f));
        g.drawLine (pr.getCentreX(), pr.getCentreY() - 6.5f, pr.getCentreX(), pr.getCentreY() - 1.0f, 1.5f);

        // flecha al siguiente módulo
        if (i < kNumModules - 1)
        {
            const float ax = r.getRight() + 3.0f, ay = r.getCentreY();
            juce::Path arrow;
            arrow.startNewSubPath (ax, ay); arrow.lineTo (ax + 9.0f, ay);
            g.setColour (col::textDim.withAlpha (0.6f));
            g.strokePath (arrow, juce::PathStrokeType (1.5f));
            juce::Path head; head.addTriangle (ax + 12.0f, ay, ax + 7.0f, ay - 3.5f, ax + 7.0f, ay + 3.5f);
            g.fillPath (head);
        }
    }
}

void ChainStrip::togglePower (ModuleId m)
{
    auto& s = proc.apvts;
    auto setB = [&] (const char* id, bool v) { if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (v ? 1.0f : 0.0f); };
    auto getB = [&] (const char* id) { return s.getRawParameterValue (id)->load() > 0.5f; };
    switch (m)
    {
        case ModuleId::Clean:  setB (P::preOn, ! getB (P::preOn)); break;
        case ModuleId::Eq:     setB (P::eqOn, ! getB (P::eqOn)); break;
        case ModuleId::Dyn:    setB (P::dynOn, ! getB (P::dynOn)); break;
        case ModuleId::Flavor:
        {
            auto* mp = s.getParameter (P::flavorMode);
            const bool on = s.getRawParameterValue (P::flavorMode)->load() > 0.5f;
            mp->setValueNotifyingHost (mp->convertTo0to1 (on ? 0.0f : 1.0f));
            break;
        }
        case ModuleId::Doble:  setB (P::dblOn, ! getB (P::dblOn)); break;
        case ModuleId::Space:  { const bool any = getB (P::revOn) || getB (P::dlyOn); setB (P::revOn, ! any); setB (P::dlyOn, ! any); break; }
        case ModuleId::Studio: if (onSelect) onSelect (m); return;   // la captura se maneja dentro de su vista
        case ModuleId::Salida: setB (P::limOn, ! getB (P::limOn)); break;
        default: break;
    }
    refresh();
}

void ChainStrip::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < kNumModules; ++i)
    {
        if (powerRect (i).expanded (4.0f).contains (e.position)) { togglePower (moduleAt (i)); return; }
        if (blockRect (i).contains (e.position)) { if (onSelect) onSelect (moduleAt (i)); return; }
    }
}

void ChainStrip::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < kNumModules; ++i) if (blockRect (i).contains (e.position)) h = i;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
MacroStrip::MacroStrip (C33VocalProcessor& p)
{
    struct Def { const char* id; const char* name; const char* caption; const char* tip; juce::Colour colour; };
    const Def defs[] = {
        { P::mClean,   "CLEAN",   "limpieza", "Limpieza de la toma. 50 = el preset tal cual. A la izquierda, más crudo; a la derecha, más limpio (menos sala, aspereza y ruido). Doble clic: vuelve a 50.", col::pre },
        { P::mWarmth,  "WARMTH",  "calidez",  "Calidez y cuerpo analógico. 50 = el preset tal cual. A la izquierda, más neutro y brillante; a la derecha, más cálido y grueso. Doble clic: vuelve a 50.", col::warm },
        { P::mPunch,   "PUNCH",   "pegada",   "Pegada de la compresión. 50 = el preset tal cual. A la izquierda, más suave; a la derecha, más agresivo y delante (trap). Doble clic: vuelve a 50.", col::dyn },
        { P::mFormant, "FORMANT", "coros",    "Cantidad de coros dobladores. 50 = el preset tal cual. A la izquierda, menos (en 0 se apagan); a la derecha, coros más gordos tipo Timbaland. Doble clic: vuelve a 50.", col::doubler },
        { P::mSpace,   "SPACE",   "espacio",  "Cuánta reverb y eco. 50 = el preset tal cual. A la izquierda, más seco; a la derecha, más espacio. Doble clic: vuelve a 50.", col::space },
        { P::mDucking, "DUCKING", "se aparta", "Cuánto se apartan la reverb y el eco mientras cantas. 50 = el preset tal cual. A la izquierda, nada; a la derecha, más marcado (estilo ROA). Doble clic: vuelve a 50.", col::gold },
    };
    for (auto& d : defs)
    {
        knobs.push_back (std::make_unique<MacroKnob> (p.apvts, d.id, d.name, d.caption, d.tip, d.colour));
        addAndMakeVisible (*knobs.back());
    }
}

void MacroStrip::resized()
{
    const int gap = 8, n = (int) knobs.size();
    const int w = (getWidth() - gap * (n - 1)) / n;
    for (int i = 0; i < n; ++i) knobs[(size_t) i]->setBounds (i * (w + gap), 0, w, getHeight());
}

//==============================================================================
EditorBody::EditorBody (C33VocalProcessor& p, PresetManager& pm)
    : proc (p), presetBar (p, pm), macros (p), chain (p)
{
    views[(size_t) toIndex (ModuleId::Clean)]  = std::make_unique<PreampView> (proc);
    views[(size_t) toIndex (ModuleId::Eq)]     = std::make_unique<EqView> (proc);
    views[(size_t) toIndex (ModuleId::Dyn)]    = std::make_unique<DynView> (proc);
    views[(size_t) toIndex (ModuleId::Flavor)] = std::make_unique<FlavorView> (proc);
    views[(size_t) toIndex (ModuleId::Doble)]  = std::make_unique<DobleView> (proc);
    views[(size_t) toIndex (ModuleId::Space)]  = std::make_unique<SpaceView> (proc);
    views[(size_t) toIndex (ModuleId::Studio)] = std::make_unique<FxView> (proc);
    views[(size_t) toIndex (ModuleId::Salida)] = std::make_unique<OutView> (proc);
    for (auto& v : views) addChildComponent (*v);

    chain.onSelect = [this] (ModuleId m) { showModule (m); };
    addAndMakeVisible (chain);
    addAndMakeVisible (macros);
    addAndMakeVisible (presetBar);
    setSize (kBaseW, kBaseH);
    showModule (ModuleId::Eq);
}

void EditorBody::showModule (ModuleId m)
{
    current = moduleAt (juce::jlimit (0, kNumModules - 1, toIndex (m)));
    for (int i = 0; i < kNumModules; ++i) views[(size_t) i]->setVisible (i == toIndex (current));
    chain.selected = current;
    chain.refresh();
    repaint();
}

void EditorBody::tick()
{
    auto& v = *views[(size_t) toIndex (current)];
    v.updateVisuals();
    if (current == ModuleId::Studio) v.repaint();
    if (++tickCount % 3 == 0) chain.refresh();
}

void EditorBody::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    for (int ix = 0; ix < 7; ++ix)
        drawSeedOfLife (g, { 80.0f + (float) ix * 170.0f, (float) getHeight() - 30.0f }, 50.0f, col::gold.withAlpha (0.02f), 1.0f);

    drawSeedOfLife (g, { 42.0f, 33.0f }, 9.0f, col::gold, 1.2f);
    g.setColour (col::text);
    g.setFont (font (26.0f, true));
    g.drawText ("C33", 78, 9, 70, 30, juce::Justification::centredLeft);
    g.setColour (col::gold);
    g.setFont (font (12.0f, true));
    g.drawText ("V O C A L", 79, 37, 100, 16, juce::Justification::centredLeft);
#ifdef JucePlugin_VersionString
    const juce::String version = "v" JucePlugin_VersionString;
#else
    const juce::String version = "dev";
#endif
    g.setColour (col::textDim);
    g.setFont (font (11.0f));
    g.drawText (version, 150, 16, 60, 16, juce::Justification::centredLeft);

    g.setColour (col::textDim);
    g.setFont (font (12.0f));
    g.drawText (utf8 ("Toca un módulo para editarlo · El botón redondo lo enciende o apaga · Doble clic en un control lo resetea"),
                getLocalBounds().removeFromBottom (24), juce::Justification::centred);
}

void EditorBody::resized()
{
    auto r = getLocalBounds().reduced (16, 0);
    auto header = r.removeFromTop (66);
    header.removeFromLeft (232);
    presetBar.setBounds (header.removeFromLeft (660).withSizeKeepingCentre (660, 36));

    macros.setBounds (r.removeFromTop (88));
    r.removeFromTop (8);
    chain.setBounds (r.removeFromTop (70));
    r.removeFromTop (10);
    r.removeFromBottom (26);
    for (auto& v : views) v->setBounds (r);
}

//==============================================================================
C33VocalEditor::C33VocalEditor (C33VocalProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    body = std::make_unique<c33ui::EditorBody> (proc, presetManager);
    scaled = std::make_unique<c33ui::ScaledContent> (*body, c33ui::EditorBody::kBaseW, c33ui::EditorBody::kBaseH);
    addAndMakeVisible (*scaled);
    c33ui::ScaledContent::setupEditor (*this, *scaled);   // tamaño, límites 0.7x-1.6x y proporción fija

    proc.onPresetChanged = [safe = juce::Component::SafePointer<C33VocalEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr && safe->body != nullptr) safe->body->refreshPresets(); });
    };
    startTimerHz (30);
}

C33VocalEditor::~C33VocalEditor()
{
    proc.onPresetChanged = nullptr;
    stopTimer();
    scaled.reset();
    body.reset();
    setLookAndFeel (nullptr);
}

void C33VocalEditor::paint (juce::Graphics& g) { g.fillAll (c33ui::col::bg); }

void C33VocalEditor::resized()
{
    if (scaled != nullptr) scaled->setBounds (getLocalBounds());
}

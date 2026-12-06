#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using juce::NormalisableRange;

namespace
{
    juce::AudioParameterFloatAttributes pctAttr()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; });
    }
    juce::AudioParameterFloatAttributes bipolarAttr()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                const int x = juce::roundToInt (v * 100.0f);
                return (x > 0 ? "+" : "") + juce::String (x);
            });
    }
    juce::AudioParameterFloatAttributes dbAttr()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; });
    }
    juce::AudioParameterFloatAttributes hzAttrSmall()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("Hz")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; });
    }
    juce::AudioParameterFloatAttributes hzAttr()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("Hz")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v / 1000.0f, 1) + " kHz"; });
    }

    float getF (const juce::AudioProcessorValueTreeState& s, const char* id) { return s.getRawParameterValue (id)->load(); }
    int   getI (const juce::AudioProcessorValueTreeState& s, const char* id) { return juce::roundToInt (getF (s, id)); }
    bool  getB (const juce::AudioProcessorValueTreeState& s, const char* id) { return getF (s, id) > 0.5f; }
}

juce::AudioProcessorValueTreeState::ParameterLayout C33VocalProcessor::createLayout()
{
    using namespace ParamID;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const c33::Params d;   // valores por defecto
    auto v = [] (const char* id) { return juce::ParameterID { id, 1 }; };
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };

    l.add (std::make_unique<APB> (v (preOn), "Preamp on", d.preOn));
    l.add (std::make_unique<APB> (v (eqOn), "EQ on", d.eqOn));
    l.add (std::make_unique<APB> (v (dynOn), "Dyn on", d.dynOn));
    // PREAMP
    l.add (std::make_unique<APF> (v (input), "Entrada", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), d.inputDb, dbAttr()));
    l.add (std::make_unique<APF> (v (tube), "Tube", NormalisableRange<float> (0.0f, 1.0f), d.tube, pctAttr()));
    l.add (std::make_unique<APF> (v (leveler), "Nivelador", NormalisableRange<float> (0.0f, 1.0f), d.leveler, pctAttr()));
    l.add (std::make_unique<APF> (v (room), "Sala", NormalisableRange<float> (0.0f, 1.0f), d.room, pctAttr()));
    l.add (std::make_unique<APF> (v (harsh), "Aspereza", NormalisableRange<float> (0.0f, 1.0f), d.harsh, pctAttr()));
    // EQ
    l.add (std::make_unique<APC> (v (hpf), "Corte graves", juce::StringArray { "Off", "60 Hz", "80 Hz", "100 Hz", "120 Hz", "150 Hz" }, d.hpf));
    {
        const char* names[10] = { "EQ 31 Hz", "EQ 63 Hz", "EQ 125 Hz", "EQ 250 Hz", "EQ 500 Hz", "EQ 1 kHz", "EQ 2 kHz", "EQ 4 kHz", "EQ 8 kHz", "EQ 16 kHz" };
        auto eqAttr = juce::AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float x, int) { return (x > 0.05f ? "+" : "") + juce::String (x, 1); });
        for (int b = 0; b < 10; ++b)
            l.add (std::make_unique<APF> (v (eq[b]), names[b], NormalisableRange<float> (-12.0f, 12.0f, 0.5f), d.eq[(size_t) b], eqAttr));
    }
    l.add (std::make_unique<APF> (v (iron), "Iron", NormalisableRange<float> (0.0f, 1.0f), d.iron, pctAttr()));
    l.add (std::make_unique<APF> (v (dynPres), "Presencia dinamica", NormalisableRange<float> (0.0f, 8.0f, 0.1f), d.dynPres, dbAttr()));
    l.add (std::make_unique<APF> (v (dynAir), "Aire dinamico", NormalisableRange<float> (0.0f, 10.0f, 0.1f), d.dynAir, dbAttr()));
    // DYN
    l.add (std::make_unique<APF> (v (comp), "Comp", NormalisableRange<float> (0.0f, 1.0f), d.comp, pctAttr()));
    l.add (std::make_unique<APC> (v (compMode), "Modo comp", juce::StringArray { "Clean", "Punch" }, d.compMode));
    l.add (std::make_unique<APF> (v (deess), "De-esser", NormalisableRange<float> (0.0f, 1.0f), d.deess, pctAttr()));
    l.add (std::make_unique<APF> (v (deessFreq), "De-esser Hz", NormalisableRange<float> (3000.0f, 11000.0f, 10.0f, 0.6f), d.deessFreq, hzAttr()));
    l.add (std::make_unique<APF> (v (tape), "Tape", NormalisableRange<float> (0.0f, 1.0f), d.tape, pctAttr()));
    {
        auto msAttr = juce::AudioParameterFloatAttributes().withLabel ("ms")
            .withStringFromValueFunction ([] (float x, int) { return x < 10.0f ? juce::String (x, 1) + " ms" : juce::String (juce::roundToInt (x)) + " ms"; });
        l.add (std::make_unique<APF> (v (ratio), "Ratio", NormalisableRange<float> (1.0f, 20.0f, 0.1f, 0.45f), d.ratio,
               juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (x, 1) + ":1"; })));
        l.add (std::make_unique<APF> (v (attack), "Ataque", NormalisableRange<float> (0.1f, 100.0f, 0.1f, 0.35f), d.attackMs, msAttr));
        l.add (std::make_unique<APF> (v (release), "Release", NormalisableRange<float> (10.0f, 1000.0f, 1.0f, 0.4f), d.releaseMs, msAttr));
        l.add (std::make_unique<APF> (v (parallel), "Paralelo", NormalisableRange<float> (0.0f, 1.0f), d.parallel, pctAttr()));
        l.add (std::make_unique<APF> (v (opto), "Opto", NormalisableRange<float> (0.0f, 1.0f), d.opto, pctAttr()));
    }
    l.add (std::make_unique<APB> (v (gateOn), "Puerta", d.gateOn));
    l.add (std::make_unique<APF> (v (gateThr), "Umbral puerta", NormalisableRange<float> (-80.0f, -20.0f, 0.5f), d.gateThrDb, dbAttr()));
    // FLAVOR
    l.add (std::make_unique<APC> (v (flavorMode), "Flavor", juce::StringArray { "Off", U ("Saturación"), U ("Teléfono") }, d.flavorMode));
    l.add (std::make_unique<APF> (v (flavorDrive), "Drive", NormalisableRange<float> (0.0f, 1.0f), d.flavorDrive, pctAttr()));
    l.add (std::make_unique<APF> (v (flavorMix), "Mezcla", NormalisableRange<float> (0.0f, 1.0f), d.flavorMix, pctAttr()));
    l.add (std::make_unique<APF> (v (width), "Ancho", NormalisableRange<float> (0.0f, 1.0f), d.width, pctAttr()));
    l.add (std::make_unique<APB> (v (mono), "Mono", d.mono));
    // DOBLADOR
    l.add (std::make_unique<APB> (v (dblOn), "Doblador", d.dblOn));
    l.add (std::make_unique<APF> (v (dblFormant), "Formante", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), d.dblFormant,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return (x > 0.05f ? "+" : "") + juce::String (x, 1) + " st"; })));
    l.add (std::make_unique<APF> (v (dblDetune), "Detune", NormalisableRange<float> (0.0f, 25.0f, 0.1f), d.dblDetune,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (x, 1) + " ct"; })));
    l.add (std::make_unique<APC> (v (dblOctave), "Octava doblador", juce::StringArray { "Igual", "-1 oct", "+1 oct" }, d.dblOctave));
    l.add (std::make_unique<APF> (v (dblLowCut), "Doblador low cut", NormalisableRange<float> (40.0f, 1500.0f, 1.0f, 0.4f), d.dblLowCut, hzAttrSmall()));
    l.add (std::make_unique<APF> (v (dblHighCut), "Doblador high cut", NormalisableRange<float> (1500.0f, 20000.0f, 10.0f, 0.4f), d.dblHighCut, hzAttr()));
    l.add (std::make_unique<APF> (v (dblMix), "Doblador mezcla", NormalisableRange<float> (0.0f, 1.0f), d.dblMix, pctAttr()));
    l.add (std::make_unique<APF> (v (dblDelay), "Doblador retardo", NormalisableRange<float> (0.0f, 40.0f, 0.1f), d.dblDelayMs,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (x, 1) + " ms"; })));
    // MACROS
    for (auto [id, name] : { std::pair<const char*, const char*> { mClean, "Macro Clean" }, { mWarmth, "Macro Warmth" }, { mPunch, "Macro Punch" },
                             { mFormant, "Macro Formant" }, { mSpace, "Macro Space" }, { mDucking, "Macro Ducking" } })
        l.add (std::make_unique<APF> (v (id), name, NormalisableRange<float> (0.0f, 1.0f), 0.5f,
               juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (juce::roundToInt (x * 100.0f)); })));
    // FX STUDIO
    l.add (std::make_unique<APC> (v (stSpace), "Studio espacio", juce::StringArray { "Plate", "Hall", "Espacial" }, 2));
    l.add (std::make_unique<APF> (v (stRise), "Studio subida", NormalisableRange<float> (0.3f, 4.0f, 0.05f), 1.5f,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (x, 2) + " s"; })));
    l.add (std::make_unique<APF> (v (stTone), "Studio tono", NormalisableRange<float> (0.0f, 1.0f), 0.4f, pctAttr()));
    l.add (std::make_unique<APF> (v (stLowCut), "Studio low cut", NormalisableRange<float> (40.0f, 1500.0f, 1.0f, 0.4f), 300.0f, hzAttrSmall()));
    l.add (std::make_unique<APF> (v (stHighCut), "Studio high cut", NormalisableRange<float> (1500.0f, 20000.0f, 10.0f, 0.4f), 8000.0f, hzAttr()));
    l.add (std::make_unique<APB> (v (stCut), "Studio cortar en la voz", true));
    // SPACE
    l.add (std::make_unique<APB> (v (revOn), "Reverb", d.revOn));
    l.add (std::make_unique<APC> (v (revType), "Tipo reverb", juce::StringArray { "Room", "Plate", "Hall", "Espacial" }, d.revType));
    l.add (std::make_unique<APF> (v (revSend), U ("Envío reverb"), NormalisableRange<float> (0.0f, 1.0f), d.revSend, pctAttr()));
    l.add (std::make_unique<APF> (v (revSize), U ("Tamaño"), NormalisableRange<float> (0.0f, 1.0f), d.revSize, pctAttr()));
    l.add (std::make_unique<APF> (v (revTone), "Tono reverb", NormalisableRange<float> (0.0f, 1.0f), d.revTone, pctAttr()));
    l.add (std::make_unique<APF> (v (revDuck), "Duck reverb", NormalisableRange<float> (0.0f, 1.0f), d.revDuck, pctAttr()));
    l.add (std::make_unique<APF> (v (revLowCut), "Reverb low cut", NormalisableRange<float> (40.0f, 1500.0f, 1.0f, 0.4f), d.revLowCut, hzAttrSmall()));
    l.add (std::make_unique<APF> (v (revHighCut), "Reverb high cut", NormalisableRange<float> (1500.0f, 20000.0f, 10.0f, 0.4f), d.revHighCut, hzAttr()));
    l.add (std::make_unique<APF> (v (duckRelease), "Duck vuelta", NormalisableRange<float> (50.0f, 2000.0f, 1.0f, 0.45f), d.duckRelease,
           juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (juce::roundToInt (x)) + " ms"; })));
    l.add (std::make_unique<APB> (v (dlyOn), "Delay", d.dlyOn));
    l.add (std::make_unique<APC> (v (dlyDiv), "Tiempo delay", juce::StringArray { "1/4", "1/8", "1/8 .", "1/16", "1/4 .", "1/2" }, d.dlyDiv));
    l.add (std::make_unique<APF> (v (dlySend), U ("Envío delay"), NormalisableRange<float> (0.0f, 1.0f), d.dlySend, pctAttr()));
    l.add (std::make_unique<APF> (v (dlyFb), "Repeticiones", NormalisableRange<float> (0.0f, 0.9f), d.dlyFb, pctAttr()));
    l.add (std::make_unique<APF> (v (dlyTone), "Tono delay", NormalisableRange<float> (0.0f, 1.0f), d.dlyTone, pctAttr()));
    l.add (std::make_unique<APF> (v (dlyDuck), "Duck delay", NormalisableRange<float> (0.0f, 1.0f), d.dlyDuck, pctAttr()));
    l.add (std::make_unique<APB> (v (dlyPing), "Ping-pong", d.dlyPing));
    l.add (std::make_unique<APF> (v (dlyToRev), "Delay a reverb", NormalisableRange<float> (0.0f, 1.0f), d.dlyToRev, pctAttr()));
    // SALIDA
    l.add (std::make_unique<APB> (v (limOn), "Limitador", d.limOn));
    l.add (std::make_unique<APF> (v (ceiling), "Techo", NormalisableRange<float> (-6.0f, 0.0f, 0.1f), d.ceilingDb, dbAttr()));
    l.add (std::make_unique<APF> (v (output), "Salida", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), d.outputDb, dbAttr()));
    l.add (std::make_unique<APB> (v (autoGain), "Auto nivel", d.autoGain));
    l.add (std::make_unique<APB> (v (bypass), "Bypass", false));
    return l;
}

C33VocalProcessor::C33VocalProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "C33Vocal", createLayout()),
      presets (c33::factoryPresets())
{
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (ParamID::bypass));
}

bool C33VocalProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void C33VocalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    chain.prepare (sampleRate, samplesPerBlock);
    {   // primer bloque vacío para fijar la latencia según los parámetros actuales
        float a[16] {}, b[16] {};
        chain.process (a, b, 16, readParams(), 120.0);
    }
    reportedLatency = chain.getLatencySamples();
    setLatencySamples (reportedLatency);
    for (auto& d : dryDelay) d.prepare (chain.getMaxLatencySamples() + 8);
    dryL.assign ((size_t) kMaxChunk, 0.0f);
    captureState = capIdle; captureLength = 0; previewPos = -1; previewLength = 0;
    captureBuffer.assign ((size_t) (sampleRate * 60.0), 0.0f);
    previewL.assign ((size_t) (sampleRate * 70.0), 0.0f);
    previewR.assign ((size_t) (sampleRate * 70.0), 0.0f);
    dryR.assign ((size_t) kMaxChunk, 0.0f);
    wetRamp = {};
}

c33::Params C33VocalProcessor::readParams() const
{
    using namespace ParamID;
    c33::Params p;
    p.preOn = getB (apvts, preOn); p.eqOn = getB (apvts, eqOn); p.dynOn = getB (apvts, dynOn);
    p.inputDb = getF (apvts, input); p.tube = getF (apvts, tube);
    p.leveler = getF (apvts, leveler); p.room = getF (apvts, room); p.harsh = getF (apvts, harsh);
    p.dynPres = getF (apvts, dynPres); p.dynAir = getF (apvts, dynAir); p.opto = getF (apvts, opto);
    p.hpf = getI (apvts, hpf); p.iron = getF (apvts, iron);
    for (int b = 0; b < 10; ++b) p.eq[(size_t) b] = getF (apvts, eq[b]);
    p.ratio = getF (apvts, ratio); p.attackMs = getF (apvts, attack); p.releaseMs = getF (apvts, release); p.parallel = getF (apvts, parallel);
    p.dblOn = getB (apvts, dblOn); p.dblFormant = getF (apvts, dblFormant); p.dblDetune = getF (apvts, dblDetune); p.dblOctave = getI (apvts, dblOctave);
    p.dblLowCut = getF (apvts, dblLowCut); p.dblHighCut = getF (apvts, dblHighCut); p.dblMix = getF (apvts, dblMix); p.dblDelayMs = getF (apvts, dblDelay);
    p.revLowCut = getF (apvts, revLowCut); p.revHighCut = getF (apvts, revHighCut); p.duckRelease = getF (apvts, duckRelease); p.dlyToRev = getF (apvts, dlyToRev);
    p.comp = getF (apvts, comp); p.compMode = getI (apvts, compMode); p.deess = getF (apvts, deess); p.deessFreq = getF (apvts, deessFreq);
    p.tape = getF (apvts, tape); p.gateOn = getB (apvts, gateOn); p.gateThrDb = getF (apvts, gateThr);
    p.flavorMode = getI (apvts, flavorMode); p.flavorDrive = getF (apvts, flavorDrive); p.flavorMix = getF (apvts, flavorMix);
    p.width = getF (apvts, width); p.mono = getB (apvts, mono);
    p.revOn = getB (apvts, revOn); p.revType = getI (apvts, revType); p.revSend = getF (apvts, revSend); p.revSize = getF (apvts, revSize);
    p.revTone = getF (apvts, revTone); p.revDuck = getF (apvts, revDuck);
    p.dlyOn = getB (apvts, dlyOn); p.dlyDiv = getI (apvts, dlyDiv); p.dlySend = getF (apvts, dlySend); p.dlyFb = getF (apvts, dlyFb);
    p.dlyTone = getF (apvts, dlyTone); p.dlyDuck = getF (apvts, dlyDuck); p.dlyPing = getB (apvts, dlyPing);
    p.limOn = getB (apvts, limOn); p.ceilingDb = getF (apvts, ceiling); p.outputDb = getF (apvts, output); p.autoGain = getB (apvts, autoGain);
    c33::Macros m;
    m.clean = getF (apvts, mClean); m.warmth = getF (apvts, mWarmth); m.punch = getF (apvts, mPunch);
    m.formant = getF (apvts, mFormant); m.space = getF (apvts, mSpace); m.ducking = getF (apvts, mDucking);
    return c33::applyMacros (p, m);
}

void C33VocalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    // Entrada mono: duplica al canal derecho
    if (numIn == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    for (int ch = std::max (numIn, 2); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
    if (buffer.getNumChannels() < 2) return;

    double bpm = 120.0;
    bool playing = false;
    juce::Optional<double> ppq;
    int beatsPerBar = 4;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            ppq = pos->getPpqPosition();
            if (auto ts = pos->getTimeSignature()) beatsPerBar = std::max (1, ts->numerator * 4 / std::max (1, ts->denominator));
        }

    // FX Studio: captura de la entrada mientras FL reproduce
    {
        const int st = captureState.load();
        if (st == capArmed && playing)
        {
            captureHasPpq = ppq.hasValue();
            captureStartPpq = ppq.hasValue() ? *ppq : 0.0;
            captureBpm = bpm; captureBeatsPerBar = beatsPerBar;
            captureLength = 0;
            captureState = capRecording;
        }
        if (captureState.load() == capRecording)
        {
            if (! playing) captureState = capDone;
            else
            {
                int len = captureLength.load();
                const int room = (int) captureBuffer.size() - len;
                const int k = std::min (room, n);
                const float* inL = buffer.getReadPointer (0);
                const float* inR = buffer.getReadPointer (1);
                for (int i = 0; i < k; ++i) captureBuffer[(size_t) (len + i)] = 0.5f * (inL[i] + inR[i]);
                captureLength = len + k;
                if (k < n) captureState = capDone;
            }
        }
    }
    currentBpm.store (bpm);

    const auto params = readParams();
    const bool bypassed = bypassParam != nullptr && bypassParam->get();
    const int lat = chain.getLatencySamples();

    // Procesa en trozos de como mucho kMaxChunk muestras (sin reservar memoria en el hilo de audio)
    for (int start = 0; start < n; start += kMaxChunk)
    {
        const int len = std::min (kMaxChunk, n - start);
        auto* L = buffer.getWritePointer (0, start);
        auto* R = buffer.getWritePointer (1, start);

        // Visuales: entrada (mono)
        for (int i = 0; i < len; ++i) dryL[(size_t) i] = 0.5f * (L[i] + R[i]);
        tapPre.push (dryL.data(), len);

        // Señal seca retrasada lo mismo que la cadena (bypass sin saltos)
        for (int i = 0; i < len; ++i)
        {
            dryDelay[0].push (L[i]); dryDelay[1].push (R[i]);
            dryL[(size_t) i] = dryDelay[0].readInt (lat + 1);
            dryR[(size_t) i] = dryDelay[1].readInt (lat + 1);
        }

        chain.process (L, R, len, params, bpm);

        wetRamp.setTarget (bypassed ? 0.0f : 1.0f, len);
        for (int i = 0; i < len; ++i)
        {
            const float w = wetRamp.next();
            L[i] = dryL[(size_t) i] + w * (L[i] - dryL[(size_t) i]);
            R[i] = dryR[(size_t) i] + w * (R[i] - dryR[(size_t) i]);
        }
        tapPostL.push (L, len);
        tapPostR.push (R, len);
    }

    // Escucha previa del render del FX Studio (la interfaz nunca escribe mientras previewInUse)
    if (! previewWriting.load())
    {
        previewInUse = true;
        if (! previewWriting.load())
        {
            int pos = previewPos.load();
            const int len = std::min (previewLength.load(), (int) previewL.size());
            if (pos >= 0)
            {
                auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1);
                for (int i = 0; i < n && pos < len; ++i, ++pos) { L[i] += previewL[(size_t) pos]; R[i] += previewR[(size_t) pos]; }
                int expected = previewPos.load();
                if (expected >= 0) previewPos.compare_exchange_strong (expected, pos >= len ? -1 : pos);
            }
        }
        previewInUse = false;
    }

    // si la latencia cambia, se avisa a FL (en el hilo de mensajes)
    if (chain.getLatencySamples() != reportedLatency)
    {
        reportedLatency = chain.getLatencySamples();
        pendingLatency.store (reportedLatency);
        triggerAsyncUpdate();
    }

    const auto& m = chain.getMeters();
    auto peakHold = [] (std::atomic<float>& a, float v) { a.store (std::max (v, a.load() * 0.9f)); };
    peakHold (meterIn, m.inPeak);
    peakHold (meterOut, m.outPeak);
    meterComp.store (m.compGr);
    meterDeess.store (m.deessGr);
    meterLim.store (m.limGr);
    meterAuto.store (m.autoGainDb);
    meterGate.store (m.gateOpen);
    meterParallel.store (m.parallelGr);
    meterDuck.store (m.duckDb);
    peakHold (meterDoubler, m.doublerPeak);
    meterOpto.store (m.optoGr); meterLeveler.store (m.levelerDb); meterRoom.store (m.roomGr); meterHarsh.store (m.harshGr);
}

//==============================================================================
void C33VocalProcessor::applyPreset (const c33::Params& p)
{
    using namespace ParamID;
    auto set = [this] (const char* id, float value)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    set (preOn, p.preOn ? 1.0f : 0.0f); set (eqOn, p.eqOn ? 1.0f : 0.0f); set (dynOn, p.dynOn ? 1.0f : 0.0f);
    set (input, p.inputDb); set (tube, p.tube);
    set (leveler, p.leveler); set (room, p.room); set (harsh, p.harsh);
    set (dynPres, p.dynPres); set (dynAir, p.dynAir); set (opto, p.opto);
    set (hpf, (float) p.hpf); set (iron, p.iron);
    for (int b = 0; b < 10; ++b) set (eq[b], p.eq[(size_t) b]);
    set (ratio, p.ratio); set (attack, p.attackMs); set (release, p.releaseMs); set (parallel, p.parallel);
    set (dblOn, p.dblOn ? 1.0f : 0.0f); set (dblFormant, p.dblFormant); set (dblDetune, p.dblDetune); set (dblOctave, (float) p.dblOctave);
    set (dblLowCut, p.dblLowCut); set (dblHighCut, p.dblHighCut); set (dblMix, p.dblMix); set (dblDelay, p.dblDelayMs);
    for (auto* id : { mClean, mWarmth, mPunch, mFormant, mSpace, mDucking }) set (id, 0.5f);
    set (revLowCut, p.revLowCut); set (revHighCut, p.revHighCut); set (duckRelease, p.duckRelease); set (dlyToRev, p.dlyToRev);
    set (comp, p.comp); set (compMode, (float) p.compMode); set (deess, p.deess); set (deessFreq, p.deessFreq);
    set (tape, p.tape); set (gateOn, p.gateOn ? 1.0f : 0.0f); set (gateThr, p.gateThrDb);
    set (flavorMode, (float) p.flavorMode); set (flavorDrive, p.flavorDrive); set (flavorMix, p.flavorMix);
    set (width, p.width); set (mono, p.mono ? 1.0f : 0.0f);
    set (revOn, p.revOn ? 1.0f : 0.0f); set (revType, (float) p.revType); set (revSend, p.revSend);
    set (revSize, p.revSize); set (revTone, p.revTone); set (revDuck, p.revDuck);
    set (dlyOn, p.dlyOn ? 1.0f : 0.0f); set (dlyDiv, (float) p.dlyDiv); set (dlySend, p.dlySend);
    set (dlyFb, p.dlyFb); set (dlyTone, p.dlyTone); set (dlyDuck, p.dlyDuck); set (dlyPing, p.dlyPing ? 1.0f : 0.0f);
    set (limOn, p.limOn ? 1.0f : 0.0f); set (ceiling, p.ceilingDb); set (output, p.outputDb); set (autoGain, p.autoGain ? 1.0f : 0.0f);
}

void C33VocalProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    currentPreset = index;
    applyPreset (presets[(size_t) index].p);
    if (onPresetChanged) onPresetChanged();
}

const juce::String C33VocalProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return {};
    return juce::String::fromUTF8 (presets[(size_t) index].name.c_str());
}

void C33VocalProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void C33VocalProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset = (int) tree.getProperty ("preset", 0);
            apvts.replaceState (tree);
            if (onPresetChanged) onPresetChanged();
        }
}

juce::AudioProcessorEditor* C33VocalProcessor::createEditor()
{
    return new C33VocalEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new C33VocalProcessor();
}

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
    l.add (std::make_unique<APF> (v (air), "Aire", NormalisableRange<float> (0.0f, 1.0f), d.air, pctAttr()));
    l.add (std::make_unique<APC> (v (airFreq), "Aire Hz", juce::StringArray { "8 kHz", "12 kHz", "16 kHz" }, d.airFreq));
    // EQ
    l.add (std::make_unique<APC> (v (hpf), "Corte graves", juce::StringArray { "Off", "60 Hz", "80 Hz", "100 Hz", "120 Hz", "150 Hz" }, d.hpf));
    l.add (std::make_unique<APF> (v (mud), "Lodo", NormalisableRange<float> (0.0f, 1.0f), d.mud, pctAttr()));
    l.add (std::make_unique<APF> (v (body), "Cuerpo", NormalisableRange<float> (-1.0f, 1.0f), d.body, bipolarAttr()));
    l.add (std::make_unique<APF> (v (presence), "Presencia", NormalisableRange<float> (-1.0f, 1.0f), d.presence, bipolarAttr()));
    // DYN
    l.add (std::make_unique<APF> (v (comp), "Comp", NormalisableRange<float> (0.0f, 1.0f), d.comp, pctAttr()));
    l.add (std::make_unique<APC> (v (compMode), "Modo comp", juce::StringArray { "Clean", "Punch" }, d.compMode));
    l.add (std::make_unique<APF> (v (deess), "De-esser", NormalisableRange<float> (0.0f, 1.0f), d.deess, pctAttr()));
    l.add (std::make_unique<APF> (v (deessFreq), "De-esser Hz", NormalisableRange<float> (3000.0f, 11000.0f, 10.0f, 0.6f), d.deessFreq, hzAttr()));
    l.add (std::make_unique<APF> (v (tape), "Tape", NormalisableRange<float> (0.0f, 1.0f), d.tape, pctAttr()));
    l.add (std::make_unique<APB> (v (gateOn), "Puerta", d.gateOn));
    l.add (std::make_unique<APF> (v (gateThr), "Umbral puerta", NormalisableRange<float> (-80.0f, -20.0f, 0.5f), d.gateThrDb, dbAttr()));
    // FLAVOR
    l.add (std::make_unique<APC> (v (flavorMode), "Flavor", juce::StringArray { "Off", U ("Saturación"), U ("Teléfono") }, d.flavorMode));
    l.add (std::make_unique<APF> (v (flavorDrive), "Drive", NormalisableRange<float> (0.0f, 1.0f), d.flavorDrive, pctAttr()));
    l.add (std::make_unique<APF> (v (flavorMix), "Mezcla", NormalisableRange<float> (0.0f, 1.0f), d.flavorMix, pctAttr()));
    l.add (std::make_unique<APF> (v (width), "Ancho", NormalisableRange<float> (0.0f, 1.0f), d.width, pctAttr()));
    l.add (std::make_unique<APB> (v (mono), "Mono", d.mono));
    // SPACE
    l.add (std::make_unique<APB> (v (revOn), "Reverb", d.revOn));
    l.add (std::make_unique<APC> (v (revType), "Tipo reverb", juce::StringArray { "Room", "Plate", "Hall" }, d.revType));
    l.add (std::make_unique<APF> (v (revSend), U ("Envío reverb"), NormalisableRange<float> (0.0f, 1.0f), d.revSend, pctAttr()));
    l.add (std::make_unique<APF> (v (revSize), U ("Tamaño"), NormalisableRange<float> (0.0f, 1.0f), d.revSize, pctAttr()));
    l.add (std::make_unique<APF> (v (revTone), "Tono reverb", NormalisableRange<float> (0.0f, 1.0f), d.revTone, pctAttr()));
    l.add (std::make_unique<APF> (v (revDuck), "Duck reverb", NormalisableRange<float> (0.0f, 1.0f), d.revDuck, pctAttr()));
    l.add (std::make_unique<APB> (v (dlyOn), "Delay", d.dlyOn));
    l.add (std::make_unique<APC> (v (dlyDiv), "Tiempo delay", juce::StringArray { "1/4", "1/8", "1/8 .", "1/16", "1/4 .", "1/2" }, d.dlyDiv));
    l.add (std::make_unique<APF> (v (dlySend), U ("Envío delay"), NormalisableRange<float> (0.0f, 1.0f), d.dlySend, pctAttr()));
    l.add (std::make_unique<APF> (v (dlyFb), "Repeticiones", NormalisableRange<float> (0.0f, 0.9f), d.dlyFb, pctAttr()));
    l.add (std::make_unique<APF> (v (dlyTone), "Tono delay", NormalisableRange<float> (0.0f, 1.0f), d.dlyTone, pctAttr()));
    l.add (std::make_unique<APF> (v (dlyDuck), "Duck delay", NormalisableRange<float> (0.0f, 1.0f), d.dlyDuck, pctAttr()));
    l.add (std::make_unique<APB> (v (dlyPing), "Ping-pong", d.dlyPing));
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
    setLatencySamples (chain.getLatencySamples());
    for (auto& d : dryDelay) d.prepare (chain.getLatencySamples() + 8);
    dryL.assign ((size_t) kMaxChunk, 0.0f);
    dryR.assign ((size_t) kMaxChunk, 0.0f);
    wetRamp = {};
}

c33::Params C33VocalProcessor::readParams() const
{
    using namespace ParamID;
    c33::Params p;
    p.preOn = getB (apvts, preOn); p.eqOn = getB (apvts, eqOn); p.dynOn = getB (apvts, dynOn);
    p.inputDb = getF (apvts, input); p.tube = getF (apvts, tube); p.air = getF (apvts, air); p.airFreq = getI (apvts, airFreq);
    p.hpf = getI (apvts, hpf); p.mud = getF (apvts, mud); p.body = getF (apvts, body); p.presence = getF (apvts, presence);
    p.comp = getF (apvts, comp); p.compMode = getI (apvts, compMode); p.deess = getF (apvts, deess); p.deessFreq = getF (apvts, deessFreq);
    p.tape = getF (apvts, tape); p.gateOn = getB (apvts, gateOn); p.gateThrDb = getF (apvts, gateThr);
    p.flavorMode = getI (apvts, flavorMode); p.flavorDrive = getF (apvts, flavorDrive); p.flavorMix = getF (apvts, flavorMix);
    p.width = getF (apvts, width); p.mono = getB (apvts, mono);
    p.revOn = getB (apvts, revOn); p.revType = getI (apvts, revType); p.revSend = getF (apvts, revSend); p.revSize = getF (apvts, revSize);
    p.revTone = getF (apvts, revTone); p.revDuck = getF (apvts, revDuck);
    p.dlyOn = getB (apvts, dlyOn); p.dlyDiv = getI (apvts, dlyDiv); p.dlySend = getF (apvts, dlySend); p.dlyFb = getF (apvts, dlyFb);
    p.dlyTone = getF (apvts, dlyTone); p.dlyDuck = getF (apvts, dlyDuck); p.dlyPing = getB (apvts, dlyPing);
    p.limOn = getB (apvts, limOn); p.ceilingDb = getF (apvts, ceiling); p.outputDb = getF (apvts, output); p.autoGain = getB (apvts, autoGain);
    return p;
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
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;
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

    const auto& m = chain.getMeters();
    auto peakHold = [] (std::atomic<float>& a, float v) { a.store (std::max (v, a.load() * 0.9f)); };
    peakHold (meterIn, m.inPeak);
    peakHold (meterOut, m.outPeak);
    meterComp.store (m.compGr);
    meterDeess.store (m.deessGr);
    meterLim.store (m.limGr);
    meterAuto.store (m.autoGainDb);
    meterGate.store (m.gateOpen);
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
    set (input, p.inputDb); set (tube, p.tube); set (air, p.air); set (airFreq, (float) p.airFreq);
    set (hpf, (float) p.hpf); set (mud, p.mud); set (body, p.body); set (presence, p.presence);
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

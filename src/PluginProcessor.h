#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Presets.h"
#include "dsp/Macros.h"
#include <atomic>
#include <unordered_map>

// Copia del audio para los visuales (escribe el hilo de audio, lee la interfaz)
class AudioTap
{
public:
    static constexpr int size = 8192;                 // potencia de 2
    AudioTap() : data (new std::atomic<float>[size]) { for (int i = 0; i < size; ++i) data[i].store (0.0f); }
    void push (const float* x, int n)
    {
        int w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) { data[w].store (x[i], std::memory_order_relaxed); w = (w + 1) & (size - 1); }
        writePos.store (w, std::memory_order_release);
    }
    // copia las últimas n muestras (n <= size)
    void readLatest (float* out, int n) const
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) out[i] = data[(w - n + i) & (size - 1)].load (std::memory_order_relaxed);
    }
private:
    std::unique_ptr<std::atomic<float>[]> data;
    std::atomic<int> writePos { 0 };
};

namespace ParamID
{
    inline constexpr auto preOn = "preOn", eqOn = "eqOn", dynOn = "dynOn";
    // PREAMP
    inline constexpr auto input = "input", tube = "tube", leveler = "leveler", room = "room", harsh = "harsh";
    // EQ
    inline constexpr auto hpf = "hpf", iron = "iron", dynPres = "dynPres", dynAir = "dynAir";
    inline constexpr const char* eq[10] = { "eq31", "eq63", "eq125", "eq250", "eq500", "eq1k", "eq2k", "eq4k", "eq8k", "eq16k" };
    // DYN
    inline constexpr auto comp = "comp", compMode = "compMode", deess = "deess", deessFreq = "deessFreq",
                          tape = "tape", gateOn = "gateOn", gateThr = "gateThr",
                          ratio = "ratio", attack = "attack", release = "release", parallel = "parallel", opto = "opto";
    // FLAVOR
    inline constexpr auto flavorMode = "flavorMode", flavorDrive = "flavorDrive", flavorMix = "flavorMix",
                          width = "width", mono = "mono";
    // DOBLADOR de formantes
    inline constexpr auto dblOn = "dblOn", dblFormant = "dblFormant", dblDetune = "dblDetune", dblOctave = "dblOctave",
                          dblLowCut = "dblLowCut", dblHighCut = "dblHighCut", dblMix = "dblMix", dblDelay = "dblDelay";
    // MACROS (0.5 = preset tal cual)
    inline constexpr auto mClean = "mClean", mWarmth = "mWarmth", mPunch = "mPunch", mFormant = "mFormant",
                          mSpace = "mSpace", mDucking = "mDucking";
    // FX Studio (render de pre-reverb)
    inline constexpr auto stSpace = "stSpace", stRise = "stRise", stTone = "stTone", stLowCut = "stLowCut", stHighCut = "stHighCut", stCut = "stCut";
    // SPACE
    inline constexpr auto revOn = "revOn", revType = "revType", revSend = "revSend", revSize = "revSize",
                          revTone = "revTone", revDuck = "revDuck", revLowCut = "revLowCut", revHighCut = "revHighCut",
                          duckRelease = "duckRelease", dlyToRev = "dlyToRev";
    inline constexpr auto dlyOn = "dlyOn", dlyDiv = "dlyDiv", dlySend = "dlySend", dlyFb = "dlyFb",
                          dlyTone = "dlyTone", dlyDuck = "dlyDuck", dlyPing = "dlyPing";
    // SALIDA
    inline constexpr auto limOn = "limOn", ceiling = "ceiling", output = "output", autoGain = "autoGain",
                          bypass = "bypass";
}

class C33VocalProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    C33VocalProcessor();
    ~C33VocalProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "C33 Vocal"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioParameterBool* getBypassParameter() const override { return bypassParam; }

    juce::AudioProcessorValueTreeState apvts;

    // Medidores para la interfaz (escritos en el hilo de audio)
    AudioTap tapPre, tapPostL, tapPostR;
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<float> meterGate { 1.0f }, meterParallel { 0.0f }, meterDuck { 0.0f }, meterOpto { 0.0f },
                       meterLeveler { 0.0f }, meterRoom { 0.0f }, meterHarsh { 0.0f }, meterDoubler { 0.0f };

    // FX Studio: captura de la voz sincronizada con la reproducción de FL
    enum CaptureState { capIdle = 0, capArmed = 1, capRecording = 2, capDone = 3 };
    std::atomic<int> captureState { capIdle }, captureLength { 0 };
    std::vector<float> captureBuffer;            // mono; solo se lee desde la interfaz cuando está en capDone
    double captureStartPpq = 0.0, captureBpm = 120.0; int captureBeatsPerBar = 4; bool captureHasPpq = false;
    void armCapture()   { captureLength = 0; captureState = capArmed; }
    void stopCapture()  { const int s = captureState.load(); if (s == capRecording) captureState = capDone; else if (s == capArmed) captureState = capIdle; }

    // Escucha previa del render (la interfaz escribe el buffer solo con la escucha parada)
    // Protocolo: la interfaz llama a beginPreviewWrite() (espera a que el audio suelte el buffer),
    // escribe previewL/R y llama a endPreviewWrite (len) para empezar a sonar. stopPreview() para.
    std::vector<float> previewL, previewR;
    std::atomic<int> previewLength { 0 }, previewPos { -1 };
    std::atomic<bool> previewWriting { false }, previewInUse { false };
    bool beginPreviewWrite()
    {
        previewWriting = true;
        for (int k = 0; k < 200 && previewInUse.load(); ++k) juce::Thread::sleep (1);
        previewPos = -1;
        if (previewInUse.load()) { previewWriting = false; return false; }
        return true;
    }
    void endPreviewWrite (int len) { previewLength = len; previewPos = 0; previewWriting = false; }
    void stopPreview() { previewWriting = true; for (int k = 0; k < 200 && previewInUse.load(); ++k) juce::Thread::sleep (1); previewPos = -1; previewWriting = false; }
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f }, meterComp { 0.0f }, meterDeess { 0.0f },
                       meterLim { 0.0f }, meterAuto { 0.0f };

    // Para la interfaz: notifica cuando cambia el preset
    std::function<void()> onPresetChanged;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override { setLatencySamples (pendingLatency.load()); }
    std::atomic<int> pendingLatency { 0 };
    int reportedLatency = -1;
    c33::Params readParams() const;
    float pf (const char* id) const;
    int   pi (const char* id) const { return juce::roundToInt (pf (id)); }
    bool  pb (const char* id) const { return pf (id) > 0.5f; }
    mutable std::unordered_map<const void*, std::atomic<float>*> paramPtrs;
    mutable bool fillingParamCache = false;
    void applyPreset (const c33::Params& p);

    std::vector<c33::Preset> presets;
    int currentPreset = 0;
    c33::VocalChain chain;
    static constexpr int kMaxChunk = 2048;
    c33::DelayLine dryDelay[2];
    std::vector<float> dryL, dryR;
    c33::GainRamp wetRamp;
    juce::AudioParameterBool* bypassParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (C33VocalProcessor)
};

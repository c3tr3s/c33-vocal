#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Presets.h"
#include <atomic>

namespace ParamID
{
    // PREAMP
    inline constexpr auto input = "input", tube = "tube", air = "air", airFreq = "airFreq";
    // EQ
    inline constexpr auto hpf = "hpf", mud = "mud", body = "body", presence = "presence";
    // DYN
    inline constexpr auto comp = "comp", compMode = "compMode", deess = "deess", deessFreq = "deessFreq",
                          tape = "tape", gateOn = "gateOn", gateThr = "gateThr";
    // FLAVOR
    inline constexpr auto flavorMode = "flavorMode", flavorDrive = "flavorDrive", flavorMix = "flavorMix",
                          width = "width", mono = "mono";
    // SPACE
    inline constexpr auto revOn = "revOn", revType = "revType", revSend = "revSend", revSize = "revSize",
                          revTone = "revTone", revDuck = "revDuck";
    inline constexpr auto dlyOn = "dlyOn", dlyDiv = "dlyDiv", dlySend = "dlySend", dlyFb = "dlyFb",
                          dlyTone = "dlyTone", dlyDuck = "dlyDuck", dlyPing = "dlyPing";
    // SALIDA
    inline constexpr auto limOn = "limOn", ceiling = "ceiling", output = "output", autoGain = "autoGain",
                          bypass = "bypass";
}

class C33VocalProcessor final : public juce::AudioProcessor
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
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f }, meterComp { 0.0f }, meterDeess { 0.0f },
                       meterLim { 0.0f }, meterAuto { 0.0f };

    // Para la interfaz: notifica cuando cambia el preset
    std::function<void()> onPresetChanged;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    c33::Params readParams() const;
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

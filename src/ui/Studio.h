// C33 Vocal — FX Studio: capturar un trozo de voz, moldear la pre-reverb y arrastrarla a la playlist de FL
#pragma once
#include "Components.h"
#include "../PluginProcessor.h"
#include "../dsp/PreReverbRender.h"

namespace c33ui
{
class StudioPanel final : public juce::Component, private juce::Timer
{
public:
    explicit StudioPanel (C33VocalProcessor&);
    ~StudioPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String statusText() const;

    // forma de onda con selección
    class Wave final : public juce::Component
    {
    public:
        explicit Wave (StudioPanel& o) : owner (o) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
    private:
        double sampleAtX (float x) const;
        float xAtSample (double s) const;
        void rebuildPeaks();               // picos por píxel: solo cuando cambia captura, clip o tamaño
        StudioPanel& owner;
        std::vector<float> capPeaks, clipPeaks;   // máximo |x| por columna (clipPeaks < 0: sin clip en esa columna)
        float capMax = 1.0e-6f;
        int peaksWidth = -1; unsigned peaksVersion = ~0u;
        int dragMode = 0;          // 1 borde izq, 2 borde der, 3 nueva selección
        long long anchor = 0;
    };

    // asa para arrastrar el WAV a FL
    class DragHandle final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit DragHandle (StudioPanel& o) : owner (o) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
    private:
        StudioPanel& owner;
        bool dragging = false;
    };

private:
    friend class Wave;
    friend class DragHandle;
    void timerCallback() override;
    void loadCapture();
    void render();
    juce::File writeWav();
    juce::String placementText() const;
    float settingsHash() const;

    C33VocalProcessor& proc;
    juce::TextButton captureButton, stopButton, listenButton, folderButton;
    Wave wave { *this };
    DragHandle handle { *this };
    std::unique_ptr<Segmented> space;
    std::unique_ptr<Knob> rise, tone, lowCut, highCut;
    std::unique_ptr<Toggle> cut;

    std::vector<float> cap;
    double sr = 48000.0, startPpq = 0.0, bpm = 120.0; int beatsPerBar = 4; bool hasPpq = false;
    long long selA = 0, selB = 0;
    c33::PreReverbClip clip;
    long long padSamples = 0;
    unsigned dataVersion = 0;            // sube cuando cambia la captura o el render (invalida los picos)
    float lastHash = -1.0f; int renderCountdown = -1;
    int lastState = -1;
    juce::Rectangle<int> infoArea;
};
}

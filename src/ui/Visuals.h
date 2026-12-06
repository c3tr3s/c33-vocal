// C33 Vocal — visualizaciones: lo que hace cada módulo, a la vista
#pragma once
#include "Components.h"
#include "../PluginProcessor.h"
#include <array>
#include <complex>

namespace c33ui
{
// Base: todos los visuales se refrescan desde el temporizador del editor
class Visual : public juce::Component
{
public:
    explicit Visual (C33VocalProcessor& p) : proc (p) {}
    virtual void update() {}
protected:
    float param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    int   paramI (const char* id) const { return juce::roundToInt (param (id)); }
    bool  paramB (const char* id) const { return param (id) > 0.5f; }
    void  drawFrame (juce::Graphics&, juce::Colour accent);
    C33VocalProcessor& proc;
};

//==============================================================================
// Analizador de espectro + curva de EQ con nodos arrastrables (estilo Pro-Q)
class SpectrumEq final : public Visual
{
public:
    explicit SpectrumEq (C33VocalProcessor&);
    void update() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    static constexpr int order = 12, fftSize = 1 << order, numBins = fftSize / 2;
    struct Node { juce::String name; const char* param; juce::Colour colour; double hz; float db; };

    void computeSpectrum (AudioTap& tapA, AudioTap* tapB, std::vector<float>& smoothed);
    std::array<Node, 10> nodes() const;
    float xForHz (double hz) const;
    double hzForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    float yForSpectrum (float db) const;
    void ensureCurve();   // recalcula la curva de EQ solo si cambió un parámetro, la frecuencia de muestreo o el ancho
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedBottom (14.0f); }

    std::vector<float> window, fftBuf, otherBuf, preDb, postDb, curveDb;
    std::array<float, 14> curveKey {};
    std::vector<std::complex<float>> cbuf;
    int hover = -1, dragging = -1;
};

//==============================================================================
// Historial de nivel con reducción de ganancia (estilo compresor moderno)
class DynamicsHistory final : public Visual
{
public:
    using Visual::Visual;
    void update() override;
    void paint (juce::Graphics&) override;
private:
    static constexpr int N = 240;
    std::array<float, N> inDb = filled (-60.0f), outDb = filled (-60.0f), grDb {}, essDb {};
    int head = 0;
    static std::array<float, N> filled (float v) { std::array<float, N> a; a.fill (v); return a; }
};

// Curva de transferencia del compresor
class CompressorCurve final : public Visual
{
public:
    using Visual::Visual;
    void update() override { level = juce::Decibels::gainToDecibels (proc.meterIn.load(), -60.0f); repaint(); }
    void paint (juce::Graphics&) override;
private:
    float level = -60.0f;
};

//==============================================================================
// Forma de la cola de reverb
class ReverbShape final : public Visual
{
public:
    using Visual::Visual;
    void update() override { repaint(); }
    void paint (juce::Graphics&) override;
};

// Ecos del delay sobre la rejilla de tempo
class DelayTaps final : public Visual
{
public:
    using Visual::Visual;
    void update() override { repaint(); }
    void paint (juce::Graphics&) override;
};

//==============================================================================
// Curva de saturación / respuesta del teléfono
class SaturationCurve final : public Visual
{
public:
    using Visual::Visual;
    void update() override { repaint(); }
    void paint (juce::Graphics&) override;
};

// Campo estéreo (goniómetro)
class StereoField final : public Visual
{
public:
    using Visual::Visual;
    void update() override;
    void paint (juce::Graphics&) override;
private:
    static constexpr int N = 1024;
    std::array<float, N> l {}, r {};
    float correlation = 1.0f;
};

//==============================================================================
// Medidor grande con zona ideal (entrada) o con techo (salida)
class BigMeter final : public Visual
{
public:
    enum class Kind { Input, Output };
    BigMeter (C33VocalProcessor& p, Kind k) : Visual (p), kind (k) {}
    void update() override;
    void paint (juce::Graphics&) override;
private:
    Kind kind;
    float level = -60.0f, hold = -60.0f; int holdCounter = 0;
};

// Medidores del módulo CLEAN: nivelador, sala y aspereza
class CleanMeters final : public Visual
{
public:
    using Visual::Visual;
    void update() override;
    void paint (juce::Graphics&) override;
private:
    float lev = 0.0f, room = 0.0f, harsh = 0.0f;
};

// Colores de las 10 bandas del EQ de color (de cálidos a fríos)
juce::Colour bandColour (int band);

//==============================================================================
// Doblador: voz seca al centro, dos voces L/R con su detune, envolvente de formantes antes/después y nivel
class DoublerVisual final : public Visual
{
public:
    using Visual::Visual;
    void update() override;
    void paint (juce::Graphics&) override;
private:
    float level = -60.0f, hold = -60.0f; int holdCounter = 0;
};
}

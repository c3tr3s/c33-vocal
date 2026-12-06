// C33 Vocal — editor redimensionable manteniendo el diseño en un tamaño base.
//
// CÓMO CONECTARLO en un AudioProcessorEditor:
//   1. Mueve el contenido actual del editor a un Component ("Body") que se dibuja y coloca
//      para el tamaño base (p. ej. 1120 x 780); el editor ya no pinta ni coloca nada por sí mismo.
//   2. En el editor, declara en este orden:  Body body;  c33ui::ScaledContent scaled { body, 1120, 780 };
//   3. En el constructor del editor:
//          addAndMakeVisible (scaled);
//          c33ui::ScaledContent::setupEditor (*this, scaled);   // sustituye a setSize(...)
//   4. En resized():  scaled.setBounds (getLocalBounds());
//   Los tooltips y los popups funcionan con la transformación. No llames a setSize ni setResizable en otro sitio.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

namespace c33ui
{
class ScaledContent final : public juce::Component, private juce::Timer
{
public:
    static constexpr float kMinScale = 0.7f, kMaxScale = 1.6f;

    ScaledContent (juce::Component& contentToScale, int baseWidth, int baseHeight)
        : content (contentToScale), baseW (baseWidth), baseH (baseHeight)
    {
        setInterceptsMouseClicks (false, true);
        content.setBounds (0, 0, baseW, baseH);
        addAndMakeVisible (content);
    }

    ~ScaledContent() override { if (dirty) saveScale (scale); }

    float getScale() const { return scale; }
    int getBaseWidth() const  { return baseW; }
    int getBaseHeight() const { return baseH; }

    void resized() override
    {
        const float s = juce::jlimit (kMinScale, kMaxScale,
                                      juce::jmin ((float) getWidth() / (float) baseW, (float) getHeight() / (float) baseH));
        content.setBounds (0, 0, baseW, baseH);
        content.setTransform (juce::AffineTransform::scale (s));
        if (std::abs (s - scale) > 1.0e-4f) { scale = s; dirty = true; startTimer (600); }  // guarda al soltar
    }

    // Configura el editor: redimensionable, proporción fija, límites 0.7x–1.6x y último tamaño recordado.
    static void setupEditor (juce::AudioProcessorEditor& editor, ScaledContent& sc)
    {
        editor.setResizable (true, true);
        editor.setResizeLimits (juce::roundToInt ((float) sc.baseW * kMinScale), juce::roundToInt ((float) sc.baseH * kMinScale),
                                juce::roundToInt ((float) sc.baseW * kMaxScale), juce::roundToInt ((float) sc.baseH * kMaxScale));
        if (auto* c = editor.getConstrainer())
            c->setFixedAspectRatio ((double) sc.baseW / (double) sc.baseH);

        const float s = juce::jlimit (kMinScale, kMaxScale, loadScale());
        editor.setSize (juce::roundToInt ((float) sc.baseW * s), juce::roundToInt ((float) sc.baseH * s));
    }

    // Persistencia en Documents/C33 Vocal/settings.xml
    static float loadScale()
    {
        auto props = openSettings();
        return props != nullptr ? (float) props->getDoubleValue ("editorScale", 1.0) : 1.0f;
    }
    static void saveScale (float s)
    {
        if (auto props = openSettings())
        {
            props->setValue ("editorScale", (double) s);
            props->saveIfNeeded();
        }
    }

private:
    static std::unique_ptr<juce::PropertiesFile> openSettings()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("C33 Vocal");
        if (! dir.isDirectory() && ! dir.createDirectory()) return nullptr;
        juce::PropertiesFile::Options o;
        o.millisecondsBeforeSaving = 0;
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        return std::make_unique<juce::PropertiesFile> (dir.getChildFile ("settings.xml"), o);
    }

    void timerCallback() override { stopTimer(); if (dirty) { dirty = false; saveScale (scale); } }

    juce::Component& content;
    int baseW, baseH;
    float scale = 1.0f;
    bool dirty = false;
};
}

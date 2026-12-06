// C33 Vocal — tema visual y controles básicos
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace c33ui
{
namespace col
{
    inline const juce::Colour bg       { 0xff0c0c0f };
    inline const juce::Colour panel    { 0xff15151b };
    inline const juce::Colour panel2   { 0xff1c1c24 };
    inline const juce::Colour edge     { 0xff2a2a34 };
    inline const juce::Colour grid     { 0xff23232b };
    inline const juce::Colour text     { 0xffeeebe4 };
    inline const juce::Colour textDim  { 0xff8f8b84 };
    inline const juce::Colour track    { 0xff2a2a33 };
    inline const juce::Colour gold     { 0xffd4af55 };
    inline const juce::Colour red      { 0xffff5a5a };

    // un color por módulo
    inline const juce::Colour pre      { 0xffff8a3d };
    inline const juce::Colour eq       { 0xff35c9f2 };
    inline const juce::Colour dyn      { 0xffff4f8b };
    inline const juce::Colour space    { 0xff9b7bff };
    inline const juce::Colour flavor   { 0xff6fe08a };
    inline const juce::Colour out      { 0xffe8c25a };
    inline const juce::Colour doubler  { 0xffe85dd0 };   // DOBLE (magenta)
    inline const juce::Colour studio   { 0xff4fd6c8 };   // STUDIO (turquesa)
    inline const juce::Colour warm     { 0xffffb02e };   // macro WARMTH (ámbar)

    // bandas del EQ
    inline const juce::Colour bandHpf  { 0xff8f8b84 };
    inline const juce::Colour bandMud  { 0xffff7a59 };
    inline const juce::Colour bandBody { 0xfff5c542 };
    inline const juce::Colour bandPres { 0xff35c9f2 };
    inline const juce::Colour bandAir  { 0xffb48cff };
}

juce::Font font (float h, bool bold = false);
juce::String utf8 (const char* s);

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (14.0f, true); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};

// Knob grande con nombre, valor y color del módulo
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const char* name, const char* tip,
          juce::Colour accent, bool bipolar = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String name;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// Macro compacta: mando bipolar (50 = preset tal cual) con nombre, frase corta y valor
class MacroKnob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MacroKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const char* name, const char* caption,
               const char* tip, juce::Colour accent);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String name, caption;
    juce::Colour accent;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// Fader vertical con cero en el centro (EQ de color)
class Fader final : public juce::Component
{
public:
    Fader (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, const char* tip, juce::Colour accent);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// Interruptor tipo píldora
class Toggle final : public juce::Component
{
public:
    Toggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const char* name, const char* tip, juce::Colour accent);
    void resized() override { button.setBounds (getLocalBounds()); }
    juce::ToggleButton button;
private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

// Botones segmentados para un parámetro de elección (más claro que un desplegable)
class Segmented final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Segmented (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const char* tip, juce::Colour accent,
               juce::StringArray labels = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
private:
    int indexAt (juce::Point<int>) const;
    juce::StringArray labels;
    juce::Colour accent;
    int selected = 0, hover = -1;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// Semilla de la vida (logo C33)
void drawSeedOfLife (juce::Graphics&, juce::Point<float> c, float r, juce::Colour, float thickness);
}

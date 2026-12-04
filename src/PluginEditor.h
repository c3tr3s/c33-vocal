#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace c33ui
{
    // Paleta C33: negro, grafito y oro
    inline const juce::Colour bg       { 0xff0b0b0d };
    inline const juce::Colour card     { 0xff141418 };
    inline const juce::Colour cardEdge { 0xff2a2a31 };
    inline const juce::Colour gold     { 0xffc9a54c };
    inline const juce::Colour goldDim  { 0xff6e5a2a };
    inline const juce::Colour text     { 0xffe9e6df };
    inline const juce::Colour textDim  { 0xff8c887f };
    inline const juce::Colour track    { 0xff2b2b31 };

    class LookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getLabelFont (juce::Label&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    };

    // Knob con nombre arriba y valor abajo
    class Knob final : public juce::Component
    {
    public:
        Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* name,
              const char* tip, bool bipolar = false);
        void resized() override;
        juce::Slider slider;
    private:
        juce::Label label;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };

    class Choice final : public juce::Component
    {
    public:
        Choice (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* tip);
        void resized() override { box.setBounds (getLocalBounds().reduced (2, 3)); }
        juce::ComboBox box;
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    class Toggle final : public juce::Component
    {
    public:
        Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const char* name, const char* tip);
        void resized() override { button.setBounds (getLocalBounds().reduced (2, 3)); }
        juce::ToggleButton button;
    private:
        juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
    };

    // Tarjeta de módulo: título + controles en rejilla de N columnas
    class Card final : public juce::Component
    {
    public:
        Card (const juce::String& t, int cols) : title (t), columns (cols) {}
        void addKnob (Knob* k)     { addAndMakeVisible (k); items.push_back ({ k, false }); }
        void addWide (juce::Component* c) { addAndMakeVisible (c); items.push_back ({ c, true }); }
        void paint (juce::Graphics&) override;
        void resized() override;
    private:
        struct Item { juce::Component* c; bool wide; };
        juce::String title;
        int columns;
        std::vector<Item> items;
    };
}

class C33VocalEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit C33VocalEditor (C33VocalProcessor&);
    ~C33VocalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void drawMeters (juce::Graphics&);

    C33VocalProcessor& proc;
    c33ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<c33ui::Card>> cards;

    juce::Rectangle<int> meterArea;
    float inLevel = 0, outLevel = 0, compGr = 0, deessGr = 0, limGr = 0, autoDb = 0;

    template <typename T, typename... Args>
    T* make (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto* raw = c.get();
        owned.push_back (std::move (c));
        return raw;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (C33VocalEditor)
};

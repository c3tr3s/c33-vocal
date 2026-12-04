#pragma once

#include "PluginProcessor.h"
#include "ui/Components.h"
#include "ui/Visuals.h"

namespace c33ui
{
// Vista grande de un módulo: cabecera con color, descripción, visuales y controles
class ModuleView : public juce::Component
{
public:
    ModuleView (C33VocalProcessor& p, const char* title, const char* description, juce::Colour accent, const char* powerParam = nullptr);
    void paint (juce::Graphics&) override;
    void resized() override;
    void updateVisuals() { for (auto* v : visuals) if (v->isVisible() && isVisible()) v->update(); }
    juce::Colour getAccent() const { return accent; }

protected:
    virtual void layout (juce::Rectangle<int> body) = 0;

    template <typename T, typename... Args>
    T* add (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto* raw = c.get();
        addAndMakeVisible (*raw);
        owned.push_back (std::move (c));
        if constexpr (std::is_base_of_v<Visual, T>) visuals.push_back (raw);
        return raw;
    }
    void caption (juce::Rectangle<int> r, const char* text) { captions.push_back ({ r, utf8 (text) }); }

    C33VocalProcessor& proc;
    juce::String title, description;
    juce::Colour accent;
    Toggle* power = nullptr;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Visual*> visuals;
    struct Caption { juce::Rectangle<int> r; juce::String text; };
    std::vector<Caption> captions;
};

// Cadena de módulos arriba: se ve el orden de la señal y se elige qué editar
class ChainStrip final : public juce::Component
{
public:
    struct Block { juce::String name; juce::Colour colour; juce::String info; bool on = true; };
    explicit ChainStrip (C33VocalProcessor& p) : proc (p) {}
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    std::function<void (int)> onSelect;
    int selected = 1;
private:
    juce::Rectangle<float> blockRect (int i) const;
    juce::Rectangle<float> powerRect (int i) const;
    void togglePower (int i);
    C33VocalProcessor& proc;
    std::array<Block, 7> blocks;
    int hover = -1;
};
}

class C33VocalEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit C33VocalEditor (C33VocalProcessor&);
    ~C33VocalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showModule (int index);

private:
    void timerCallback() override;
    void refreshPresetBox();

    C33VocalProcessor& proc;
    c33ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    c33ui::ChainStrip chain { proc };
    std::vector<std::unique_ptr<c33ui::ModuleView>> views;
    int current = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (C33VocalEditor)
};

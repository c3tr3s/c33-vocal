#pragma once

#include "PluginProcessor.h"
#include "PresetManager.h"
#include "ui/Components.h"
#include "ui/Visuals.h"
#include "ui/PresetBar.h"
#include "ui/Scaler.h"

namespace c33ui
{
// Orden de la cadena. Todo (bloques, vistas, interruptores) se indexa con esto: añadir un módulo
// aquí obliga a tocar los sitios que lo necesitan (los arrays crecen solos).
enum class ModuleId { Clean, Eq, Dyn, Flavor, Doble, Space, Studio, Salida, Count };
inline constexpr int kNumModules = (int) ModuleId::Count;
constexpr int toIndex (ModuleId m) { return (int) m; }
constexpr ModuleId moduleAt (int i) { return (ModuleId) i; }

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
    std::function<void (ModuleId)> onSelect;
    ModuleId selected = ModuleId::Eq;
private:
    juce::Rectangle<float> blockRect (int i) const;
    juce::Rectangle<float> powerRect (int i) const;
    void togglePower (ModuleId m);
    C33VocalProcessor& proc;
    std::array<Block, (size_t) kNumModules> blocks;
    int hover = -1;
};

// Fila de las 6 macros
class MacroStrip final : public juce::Component
{
public:
    explicit MacroStrip (C33VocalProcessor& p);
    void resized() override;
private:
    std::vector<std::unique_ptr<MacroKnob>> knobs;
};

// Todo el contenido del editor, dibujado y colocado para el tamaño base (ver Scaler.h)
class EditorBody final : public juce::Component
{
public:
    static constexpr int kBaseW = 1120, kBaseH = 800;
    EditorBody (C33VocalProcessor&, PresetManager&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showModule (ModuleId);
    void tick();                                   // 30 Hz, desde el temporizador del editor
    void refreshPresets() { presetBar.refresh(); }
private:
    C33VocalProcessor& proc;
    PresetBar presetBar;
    MacroStrip macros;
    ChainStrip chain;
    std::array<std::unique_ptr<ModuleView>, (size_t) kNumModules> views;
    ModuleId current = ModuleId::Eq;
    int tickCount = 0;
};
}

class C33VocalEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit C33VocalEditor (C33VocalProcessor&);
    ~C33VocalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showModule (c33ui::ModuleId m) { body->showModule (m); }

private:
    void timerCallback() override { body->tick(); }

    C33VocalProcessor& proc;
    c33ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };
    PresetManager presetManager { proc };
    // se crean tras setLookAndFeel (los controles toman el aspecto al construirse)
    std::unique_ptr<c33ui::EditorBody> body;
    std::unique_ptr<c33ui::ScaledContent> scaled;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (C33VocalEditor)
};

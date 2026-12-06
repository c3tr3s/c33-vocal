// C33 Vocal — barra de presets: [<] [desplegable] [>] [Guardar] [Borrar] [A|B] [A→B]
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PresetManager.h"

class C33VocalProcessor;

namespace c33ui
{
class PresetBar final : public juce::Component, private juce::Timer
{
public:
    PresetBar (C33VocalProcessor&, PresetManager&);
    ~PresetBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                 // reconstruye el desplegable (llamar si cambia el programa desde fuera)

private:
    class FlatButton;
    class ABToggle;

    void timerCallback() override;
    void rebuildCombo();
    void comboChanged();
    void step (int dir);
    void askSave();
    void doSave (const juce::String& name);
    void askDelete();
    void updateState();

    C33VocalProcessor& proc;
    PresetManager& mgr;

    std::unique_ptr<FlatButton> prev, next, save, del, copyAB;
    std::unique_ptr<ABToggle> ab;
    juce::ComboBox combo;
    juce::StringArray userNames;
    bool modified = false;
    juce::String lastKey;
};
}

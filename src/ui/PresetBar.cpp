#include "PresetBar.h"
#include "Components.h"
#include "../PluginProcessor.h"

namespace c33ui
{
namespace
{
constexpr int kFactoryBase = 1000, kUserBase = 2000;

juce::MessageBoxOptions confirmOptions (juce::MessageBoxIconType icon, const juce::String& title, const juce::String& msg,
                                        const juce::String& okText, juce::Component* assoc)
{
    return juce::MessageBoxOptions().withIconType (icon).withTitle (title).withMessage (msg)
               .withButton (okText, 1).withButton ("Cancelar", 0).withAssociatedComponent (assoc);
}
}

//==============================================================================
class PresetBar::FlatButton final : public juce::TextButton
{
public:
    explicit FlatButton (const juce::String& t, float fs = 14.0f) : juce::TextButton (t), fontSize (fs) {}
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float a = isEnabled() ? 1.0f : 0.4f;
        g.setColour ((down ? col::gold.withAlpha (0.3f) : (over ? col::panel2.brighter (0.15f) : col::panel2)).withMultipliedAlpha (a));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (col::edge.brighter (0.3f).withMultipliedAlpha (a));
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
        g.setColour (col::gold.withMultipliedAlpha (a));
        g.setFont (font (fontSize, true));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
    }
private:
    float fontSize;
};

class PresetBar::ABToggle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onSelect;
    int active = 0;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (col::panel2);
        g.fillRoundedRectangle (r, 8.0f);
        for (int i = 0; i < 2; ++i)
        {
            auto seg = r.withWidth (r.getWidth() * 0.5f).translated ((float) i * r.getWidth() * 0.5f, 0.0f).reduced (3.0f);
            const bool on = (i == active);
            if (on) { g.setColour (col::gold); g.fillRoundedRectangle (seg, 6.0f); }
            else if (hover == i) { g.setColour (col::gold.withAlpha (0.15f)); g.fillRoundedRectangle (seg, 6.0f); }
            g.setColour (on ? col::bg : col::textDim);
            g.setFont (font (14.0f, true));
            g.drawText (i == 0 ? "A" : "B", seg.toNearestInt(), juce::Justification::centred);
        }
        g.setColour (col::edge.brighter (0.3f));
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = e.x < getWidth() / 2 ? 0 : 1;
        if (onSelect) onSelect (i);
    }
    void mouseMove (const juce::MouseEvent& e) override { setHover (e.x < getWidth() / 2 ? 0 : 1); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
private:
    void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
    int hover = -1;
};

//==============================================================================
PresetBar::PresetBar (C33VocalProcessor& p, PresetManager& m) : proc (p), mgr (m)
{
    prev   = std::make_unique<FlatButton> ("<", 16.0f);
    next   = std::make_unique<FlatButton> (">", 16.0f);
    save   = std::make_unique<FlatButton> ("Guardar");
    del    = std::make_unique<FlatButton> ("Borrar");
    copyAB = std::make_unique<FlatButton> (utf8 ("A\xE2\x86\x92" "B"));
    ab     = std::make_unique<ABToggle>();

    prev->setTooltip (utf8 ("Preset anterior"));
    next->setTooltip (utf8 ("Preset siguiente"));
    save->setTooltip (utf8 ("Guarda tu ajuste actual como preset propio (en Documentos/C33 Vocal/Presets)."));
    del->setTooltip (utf8 ("Borra el preset propio seleccionado. Los de fábrica no se pueden borrar."));
    copyAB->setTooltip (utf8 ("Copia el ajuste actual a la otra ranura (A o B) para comparar variaciones."));
    ab->setTooltip (utf8 ("Compara dos ajustes: A y B guardan su propio estado. Al cambiar de ranura se carga el otro."));
    combo.setTooltip (utf8 ("Presets de fábrica y tus presets. Si cambias algo aparece un punto dorado (modificado)."));
    combo.setJustificationType (juce::Justification::centred);

    prev->onClick = [this] { step (-1); };
    next->onClick = [this] { step (1); };
    save->onClick = [this] { askSave(); };
    del->onClick  = [this] { askDelete(); };
    copyAB->onClick = [this] { mgr.copyActiveToOther(); updateState(); };
    ab->onSelect = [this] (int s) { mgr.selectSlot (s); refresh(); };
    combo.onChange = [this] { comboChanged(); };

    for (juce::Component* c : { (juce::Component*) prev.get(), (juce::Component*) next.get(), (juce::Component*) save.get(),
                                (juce::Component*) del.get(), (juce::Component*) copyAB.get(), (juce::Component*) ab.get(),
                                (juce::Component*) &combo })
        addAndMakeVisible (c);

    setSize (640, 40);
    refresh();
    startTimerHz (4);
}

PresetBar::~PresetBar() { stopTimer(); }

void PresetBar::resized()
{
    auto r = getLocalBounds();
    const int gap = 6;
    prev->setBounds (r.removeFromLeft (32));  r.removeFromLeft (gap);
    copyAB->setBounds (r.removeFromRight (52)); r.removeFromRight (gap);
    ab->setBounds (r.removeFromRight (64));     r.removeFromRight (gap);
    del->setBounds (r.removeFromRight (64));    r.removeFromRight (gap);
    save->setBounds (r.removeFromRight (74));   r.removeFromRight (gap);
    next->setBounds (r.removeFromRight (32));   r.removeFromRight (gap);
    combo.setBounds (r);
}

void PresetBar::paint (juce::Graphics& g)
{
    if (modified)
    {
        // punto dorado dentro del desplegable, a la izquierda
        const auto b = combo.getBounds();
        g.setColour (col::gold);
        g.fillEllipse ((float) b.getX() + 10.0f, (float) b.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setFont (font (10.0f));
        g.setColour (col::textDim);
        g.drawText ("modificado", b.withTrimmedLeft (22).withTrimmedRight (30), juce::Justification::centredLeft);
    }
}

//==============================================================================
void PresetBar::rebuildCombo()
{
    combo.clear (juce::dontSendNotification);
    combo.addSectionHeading (utf8 ("Fábrica"));
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        combo.addItem (proc.getProgramName (i), kFactoryBase + i);

    userNames = mgr.getUserPresetNames();
    combo.addSectionHeading ("Mis presets");
    if (userNames.isEmpty())
        combo.addItem (utf8 ("(vacío: pulsa Guardar)"), 1), combo.setItemEnabled (1, false);
    for (int i = 0; i < userNames.size(); ++i)
        combo.addItem (userNames[i], kUserBase + i);
}

void PresetBar::refresh()
{
    mgr.syncWithProcessor();
    rebuildCombo();
    updateState();
}

void PresetBar::updateState()
{
    modified = mgr.isModified();
    int id = 0;
    if (mgr.isFactory()) id = kFactoryBase + mgr.getFactoryIndex();
    else { const int i = userNames.indexOf (mgr.getUserName()); if (i >= 0) id = kUserBase + i; }
    combo.setSelectedId (id, juce::dontSendNotification);
    del->setEnabled (! mgr.isFactory() && userNames.contains (mgr.getUserName()));
    ab->active = mgr.getActiveSlot();
    ab->repaint();
    repaint();
}

void PresetBar::timerCallback()
{
    mgr.syncWithProcessor();
    // ¿cambió la lista de presets de usuario, el nombre o el estado?
    const auto names = mgr.getUserPresetNames();
    const juce::String key = names.joinIntoString ("|") + "#" + juce::String (mgr.isFactory() ? mgr.getFactoryIndex() : -1)
                           + "#" + mgr.getUserName() + "#" + juce::String (mgr.getActiveSlot()) + "#" + juce::String ((int) mgr.isModified());
    if (key == lastKey) return;
    lastKey = key;
    if (names != userNames) rebuildCombo();
    updateState();
}

void PresetBar::comboChanged()
{
    const int id = combo.getSelectedId();
    if (id >= kUserBase)
    {
        const int i = id - kUserBase;
        if (juce::isPositiveAndBelow (i, userNames.size())) mgr.loadUserPreset (userNames[i]);
    }
    else if (id >= kFactoryBase)
        mgr.loadFactoryPreset (id - kFactoryBase);
    updateState();
}

void PresetBar::step (int dir)
{
    // Recorre fábrica y luego mis presets como una sola lista
    const int nf = proc.getNumPrograms();
    userNames = mgr.getUserPresetNames();
    const int total = nf + userNames.size();
    if (total <= 0) return;

    int cur = mgr.isFactory() ? mgr.getFactoryIndex() : nf + juce::jmax (0, userNames.indexOf (mgr.getUserName()));
    cur = (cur + dir + total) % total;
    if (cur < nf) mgr.loadFactoryPreset (cur);
    else mgr.loadUserPreset (userNames[cur - nf]);
    refresh();
}

//==============================================================================
void PresetBar::askSave()
{
    auto* w = new juce::AlertWindow (utf8 ("Guardar preset"), utf8 ("Nombre del preset:"), juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", mgr.isFactory() ? juce::String() : mgr.getUserName());
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto name = PresetManager::sanitizeName (w->getTextEditorContents ("name"));
        if (name.isEmpty()) return;

        if (safe->mgr.userPresetExists (name))
        {
            juce::AlertWindow::showAsync (confirmOptions (
                juce::MessageBoxIconType::QuestionIcon, utf8 ("Sobrescribir"),
                utf8 ("Ya existe un preset llamado \"") + name + utf8 ("\". ¿Quieres sobrescribirlo?"),
                "Sobrescribir", safe.getComponent()),
                [safe, name] (int r) { if (r == 1 && safe != nullptr) safe->doSave (name); });
        }
        else
            safe->doSave (name);
    }), true);
}

void PresetBar::doSave (const juce::String& name)
{
    if (! mgr.saveUserPreset (name))
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Guardar preset")
                                          .withMessage (utf8 ("No se pudo guardar el preset. Revisa la carpeta Documentos/C33 Vocal/Presets."))
                                          .withButton ("OK", 1).withAssociatedComponent (this), nullptr);
    refresh();
}

void PresetBar::askDelete()
{
    if (mgr.isFactory()) return;
    const auto name = mgr.getUserName();
    juce::Component::SafePointer<PresetBar> safe (this);
    juce::AlertWindow::showAsync (confirmOptions (
        juce::MessageBoxIconType::WarningIcon, utf8 ("Borrar preset"),
        utf8 ("¿Borrar el preset \"") + name + utf8 ("\"? No se puede deshacer."),
        "Borrar", this),
        [safe, name] (int r) { if (r == 1 && safe != nullptr) { safe->mgr.deleteUserPreset (name); safe->refresh(); } });
}
}

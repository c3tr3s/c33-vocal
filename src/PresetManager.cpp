#include "PresetManager.h"
#include "PluginProcessor.h"

PresetManager::PresetManager (C33VocalProcessor& p) : proc (p)
{
    currentIsFactory = true;
    factoryIndex = juce::jmax (0, proc.getCurrentProgram());
    captureBaseline();
}

//==============================================================================
juce::File PresetManager::getUserFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("C33 Vocal").getChildFile ("Presets");
    if (! dir.isDirectory()) dir.createDirectory();
    return dir;
}

juce::String PresetManager::sanitizeName (const juce::String& n)
{
    auto s = juce::File::createLegalFileName (n.trim()).trim();
    while (s.startsWithChar ('.')) s = s.substring (1);
    return s.substring (0, 64).trim();
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return getUserFolder().getChildFile (sanitizeName (name) + ".c33preset");
}

juce::StringArray PresetManager::getUserPresetNames() const
{
    juce::StringArray names;
    for (auto& f : getUserFolder().findChildFiles (juce::File::findFiles, false, "*.c33preset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    const auto n = sanitizeName (name);
    return n.isNotEmpty() && fileFor (n).existsAsFile();
}

//==============================================================================
std::vector<float> PresetManager::snapshot() const
{
    std::vector<float> v;
    auto* byp = proc.getBypassParameter();
    for (auto* p : proc.getParameters())
        if (p != byp) v.push_back (p->getValue());
    return v;
}

bool PresetManager::isModified() const
{
    const auto now = snapshot();
    if (now.size() != baseline.size()) return true;
    for (size_t i = 0; i < now.size(); ++i)
        if (std::abs (now[i] - baseline[i]) > 1.0e-4f) return true;
    return false;
}

void PresetManager::applyState (const juce::ValueTree& tree)
{
    // Parámetros ausentes en el preset vuelven a su valor por defecto.
    auto* byp = proc.getBypassParameter();
    for (auto* p : proc.getParameters())
    {
        if (p == byp) continue;
        auto* r = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (r == nullptr) continue;

        float norm = r->getDefaultValue();
        for (int i = 0; i < tree.getNumChildren(); ++i)
        {
            auto c = tree.getChild (i);
            if (c.getProperty ("id").toString() == r->getParameterID() && c.hasProperty ("value"))
            {
                norm = r->convertTo0to1 ((float) c.getProperty ("value"));
                break;
            }
        }
        r->beginChangeGesture();
        r->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
        r->endChangeGesture();
    }
}

//==============================================================================
bool PresetManager::saveUserPreset (const juce::String& name)
{
    const auto clean = sanitizeName (name);
    if (clean.isEmpty()) return false;

    auto xml = proc.apvts.copyState().createXml();
    if (xml == nullptr) return false;
    if (! fileFor (clean).replaceWithText (xml->toString())) return false;

    currentIsFactory = false;
    userName = clean;
    captureBaseline();
    return true;
}

bool PresetManager::loadUserPreset (const juce::String& name)
{
    const auto f = fileFor (name);
    if (! f.existsAsFile()) return false;
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (proc.apvts.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid()) return false;

    applyState (tree);
    currentIsFactory = false;
    userName = sanitizeName (name);
    captureBaseline();
    return true;
}

bool PresetManager::deleteUserPreset (const juce::String& name)
{
    const auto f = fileFor (name);
    if (! f.existsAsFile()) return false;
    const bool ok = f.deleteFile();
    if (ok && ! currentIsFactory && userName == sanitizeName (name))
    {
        // El preset borrado era el actual: pasa a ser "sin nombre" (modificado respecto de la fábrica)
        currentIsFactory = true;
        factoryIndex = juce::jmax (0, proc.getCurrentProgram());
        userName = {};
    }
    return ok;
}

void PresetManager::loadFactoryPreset (int index)
{
    proc.setCurrentProgram (index);
    currentIsFactory = true;
    factoryIndex = proc.getCurrentProgram();
    userName = {};
    captureBaseline();
}

juce::String PresetManager::getCurrentName() const
{
    return currentIsFactory ? proc.getProgramName (factoryIndex) : userName;
}

void PresetManager::syncWithProcessor()
{
    if (currentIsFactory && proc.getCurrentProgram() != factoryIndex)
    {
        factoryIndex = proc.getCurrentProgram();
        captureBaseline();
    }
}

//==============================================================================
PresetManager::Slot PresetManager::makeSlotFromCurrent() const
{
    Slot s;
    s.state = proc.apvts.copyState();
    s.isFactory = currentIsFactory;
    s.factoryIdx = factoryIndex;
    s.user = userName;
    s.baseline = baseline;
    return s;
}

void PresetManager::restoreSlot (const Slot& s)
{
    applyState (s.state);
    currentIsFactory = s.isFactory;
    factoryIndex = s.factoryIdx;
    userName = s.user;
    baseline = s.baseline;
}

void PresetManager::selectSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot) return;

    slots[(size_t) activeSlot] = makeSlotFromCurrent();
    activeSlot = slot;

    auto& target = slots[(size_t) slot];
    if (target.state.isValid())
        restoreSlot (target);
    else
        target = makeSlotFromCurrent();   // ranura vacía: arranca igual que la actual
}

void PresetManager::copyActiveToOther()
{
    slots[(size_t) (1 - activeSlot)] = makeSlotFromCurrent();
    slots[(size_t) activeSlot] = makeSlotFromCurrent();
}

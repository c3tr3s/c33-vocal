// C33 Vocal — gestor de presets de usuario, seguimiento de "modificado" y comparación A/B.
// Solo hilo de mensajes (interfaz). Nunca toca el hilo de audio: los parámetros se cambian
// con setValueNotifyingHost, igual que lo haría el usuario moviendo un control.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>

class C33VocalProcessor;

class PresetManager
{
public:
    explicit PresetManager (C33VocalProcessor&);

    // Carpeta Documents/C33 Vocal/Presets (se crea si no existe)
    juce::File getUserFolder() const;

    // Presets de usuario
    juce::StringArray getUserPresetNames() const;
    bool userPresetExists (const juce::String& name) const;
    bool saveUserPreset (const juce::String& name);   // sobrescribe si existe
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);

    // Presets de fábrica (llama a processor.setCurrentProgram y fija la referencia de "modificado")
    void loadFactoryPreset (int index);

    // Preset actual
    bool isFactory() const { return currentIsFactory; }
    int getFactoryIndex() const { return factoryIndex; }
    const juce::String& getUserName() const { return userName; }
    juce::String getCurrentName() const;     // nombre visible
    bool isModified() const;                 // ¿cambió algún parámetro desde la última carga?

    // Si el host/estado cambió el programa por fuera, resincroniza (llamar desde el timer de la interfaz)
    void syncWithProcessor();

    // Comparación A/B (dos ranuras en memoria)
    int getActiveSlot() const { return activeSlot; }
    void selectSlot (int slot);              // guarda el estado actual en la ranura activa y carga la otra
    void copyActiveToOther();                // copia el estado actual a la ranura inactiva

    static juce::String sanitizeName (const juce::String&);

private:
    struct Slot
    {
        juce::ValueTree state;               // inválido = vacío (se copia el estado actual al entrar)
        bool isFactory = true;
        int factoryIdx = 0;
        juce::String user;
        std::vector<float> baseline;
    };

    std::vector<float> snapshot() const;
    void captureBaseline() { baseline = snapshot(); }
    void applyState (const juce::ValueTree&);
    juce::File fileFor (const juce::String& name) const;
    Slot makeSlotFromCurrent() const;
    void restoreSlot (const Slot&);

    C33VocalProcessor& proc;
    bool currentIsFactory = true;
    int factoryIndex = 0;
    juce::String userName;
    std::vector<float> baseline;
    std::array<Slot, 2> slots;
    int activeSlot = 0;
};

// C33 Vocal — presets de fábrica (v0.1, punto de partida para ajustar a oído)
#pragma once
#include "VocalChain.h"
#include <string>
#include <vector>

namespace c33
{
struct Preset { std::string name; Params p; };

inline std::vector<Preset> factoryPresets()
{
    std::vector<Preset> list;

    { // Voz principal de trap: clara, al frente, con plate corta y eco a negras
        Params p;
        p.tube = 0.25f; p.air = 0.45f; p.airFreq = 1;
        p.hpf = 2; p.mud = 0.4f; p.body = 0.1f; p.presence = 0.35f;
        p.comp = 0.5f; p.compMode = 0; p.deess = 0.45f; p.deessFreq = 6500.0f; p.tape = 0.25f;
        p.width = 0.12f;
        p.revOn = true; p.revType = 1; p.revSend = 0.42f; p.revSize = 0.4f; p.revTone = 0.5f; p.revDuck = 0.5f;
        p.dlyOn = true; p.dlyDiv = 0; p.dlySend = 0.36f; p.dlyFb = 0.28f; p.dlyTone = 0.45f; p.dlyDuck = 0.7f;
        list.push_back ({ "Lead", p });
    }
    { // Adlibs: finos, más agresivos, abiertos a los lados y con ping-pong
        Params p;
        p.tube = 0.2f; p.air = 0.5f; p.airFreq = 1;
        p.hpf = 5; p.mud = 0.5f; p.body = -0.35f; p.presence = 0.5f;
        p.comp = 0.65f; p.compMode = 1; p.deess = 0.4f; p.deessFreq = 6500.0f; p.tape = 0.35f;
        p.flavorMode = 1; p.flavorDrive = 0.35f; p.flavorMix = 0.3f;
        p.width = 0.6f;
        p.revOn = true; p.revType = 0; p.revSend = 0.4f; p.revSize = 0.3f; p.revTone = 0.55f; p.revDuck = 0.3f;
        p.dlyOn = true; p.dlyDiv = 1; p.dlySend = 0.45f; p.dlyFb = 0.35f; p.dlyTone = 0.5f; p.dlyDuck = 0.5f; p.dlyPing = true;
        p.outputDb = -2.0f;
        list.push_back ({ "Adlibs", p });
    }
    { // Coros: anchos, suaves y detrás de la voz principal
        Params p;
        p.tube = 0.1f; p.air = 0.55f; p.airFreq = 2;
        p.hpf = 4; p.mud = 0.6f; p.body = -0.2f; p.presence = 0.1f;
        p.comp = 0.6f; p.compMode = 0; p.deess = 0.6f; p.deessFreq = 6000.0f; p.tape = 0.2f;
        p.width = 0.9f;
        p.revOn = true; p.revType = 2; p.revSend = 0.55f; p.revSize = 0.6f; p.revTone = 0.4f; p.revDuck = 0.2f;
        p.dlyOn = true; p.dlyDiv = 4; p.dlySend = 0.3f; p.dlyFb = 0.25f; p.dlyTone = 0.4f; p.dlyDuck = 0.4f; p.dlyPing = true;
        p.outputDb = -4.0f;
        list.push_back ({ "Coros", p });
    }
    { // C33 Sound: oscuro y crudo, con más color y un eco con puntillo
        Params p;
        p.tube = 0.4f; p.air = 0.5f; p.airFreq = 2;
        p.hpf = 3; p.mud = 0.5f; p.body = 0.2f; p.presence = 0.45f;
        p.comp = 0.7f; p.compMode = 1; p.deess = 0.5f; p.deessFreq = 6800.0f; p.tape = 0.45f;
        p.flavorMode = 1; p.flavorDrive = 0.2f; p.flavorMix = 0.25f;
        p.width = 0.25f;
        p.revOn = true; p.revType = 1; p.revSend = 0.38f; p.revSize = 0.55f; p.revTone = 0.35f; p.revDuck = 0.6f;
        p.dlyOn = true; p.dlyDiv = 2; p.dlySend = 0.4f; p.dlyFb = 0.4f; p.dlyTone = 0.35f; p.dlyDuck = 0.75f; p.dlyPing = true;
        list.push_back ({ "C33 Sound", p });
    }
    { // Teléfono / radio para intros y puentes
        Params p;
        p.hpf = 5; p.comp = 0.6f; p.compMode = 1; p.deess = 0.3f;
        p.flavorMode = 2; p.flavorDrive = 0.5f; p.flavorMix = 1.0f;
        p.revOn = true; p.revType = 0; p.revSend = 0.3f; p.revSize = 0.25f; p.revTone = 0.4f; p.revDuck = 0.3f;
        p.dlyOn = true; p.dlyDiv = 1; p.dlySend = 0.4f; p.dlyFb = 0.3f; p.dlyTone = 0.3f; p.dlyDuck = 0.5f; p.dlyPing = true;
        list.push_back ({ "Teléfono", p });
    }
    { // Limpio: todo neutro para empezar desde cero
        Params p;
        p.hpf = 2;
        list.push_back ({ "Limpio", p });
    }
    return list;
}
} // namespace c33

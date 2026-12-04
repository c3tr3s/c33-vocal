// C33 Vocal — presets de fábrica.
// v0.3: ajustados con el análisis de la cadena de C33 (más brillo arriba, ~6 dB de control
// de dinámica, cola de reverb de ~2.3 s, sin doblador por defecto).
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
    using EQ = std::array<float, map::colorBands>;
    //                31   63   125   250   500   1k   2k   4k   8k   16k

    Params lead;
    lead.tube = 0.15f; lead.hpf = 2;
    lead.eq = EQ { 0, 0, 1.5f, -1.5f, -1.0f, 0, 1.0f, 3.0f, 5.0f, 8.0f };
    lead.iron = 0.25f;
    lead.comp = 0.35f; lead.compMode = 0; lead.ratio = 3.0f; lead.attackMs = 10.0f; lead.releaseMs = 120.0f; lead.parallel = 0.3f;
    lead.deess = 0.3f; lead.deessFreq = 6500.0f; lead.tape = 0.15f;
    lead.revOn = true; lead.revType = 1; lead.revSend = 0.38f; lead.revSize = 0.8f; lead.revTone = 0.5f; lead.revDuck = 0.5f;
    lead.dlyOn = true; lead.dlyDiv = 0; lead.dlySend = 0.3f; lead.dlyFb = 0.25f; lead.dlyTone = 0.45f; lead.dlyDuck = 0.7f;
    list.push_back ({ "Lead", lead });

    { Params p = lead;   // Adlibs: finos, agresivos, a los lados
        p.hpf = 5; p.eq = EQ { 0, 0, -2.0f, -2.0f, 0, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f };
        p.comp = 0.5f; p.compMode = 1; p.ratio = 4.0f; p.attackMs = 3.0f; p.releaseMs = 70.0f; p.parallel = 0.2f;
        p.flavorMode = 1; p.flavorDrive = 0.3f; p.flavorMix = 0.25f; p.width = 0.5f;
        p.revType = 0; p.revSend = 0.4f; p.revSize = 0.4f;
        p.dlyDiv = 1; p.dlySend = 0.45f; p.dlyFb = 0.35f; p.dlyPing = true;
        p.outputDb = -2.0f;
        list.push_back ({ "Adlibs", p }); }

    { Params p = lead;   // Coros: anchos, suaves, detrás
        p.hpf = 4; p.eq = EQ { 0, 0, 0, -2.0f, -1.0f, 0, 0, 1.0f, 3.0f, 6.0f };
        p.comp = 0.45f; p.parallel = 0.0f; p.deess = 0.45f; p.width = 0.8f;
        p.revType = 2; p.revSend = 0.55f; p.revSize = 0.6f; p.revTone = 0.4f; p.revDuck = 0.2f;
        p.dlyDiv = 4; p.dlySend = 0.3f; p.dlyPing = true;
        p.outputDb = -4.0f;
        list.push_back ({ "Coros", p }); }

    { Params p = lead;   // C33 Sound: más color, paralelo fuerte y throw de delay
        p.tube = 0.3f; p.iron = 0.45f; p.eq = EQ { 0, 0, 2.0f, -2.0f, 0, -1.0f, 2.0f, 4.0f, 4.0f, 5.0f };
        p.comp = 0.45f; p.compMode = 1; p.ratio = 4.0f; p.attackMs = 5.0f; p.releaseMs = 90.0f; p.parallel = 0.45f;
        p.tape = 0.35f; p.revSize = 0.7f; p.revTone = 0.35f;
        p.dlyDiv = 2; p.dlySend = 0.35f; p.dlyFb = 0.35f; p.dlyTone = 0.35f; p.dlyPing = true;
        p.throwOn = true; p.throwType = 0; p.throwAmount = 0.5f;
        list.push_back ({ "C33 Sound", p }); }

    { Params p = lead;   // Intro con pre-reverb
        p.preRevOn = true; p.preRevAmount = 0.6f; p.preRevLength = 2; p.preRevTone = 0.45f;
        p.revType = 2; p.revSend = 0.45f; p.revSize = 0.7f;
        list.push_back ({ "Pre-reverb intro", p }); }

    { Params p = lead;   // Throw de delay al acabar cada frase
        p.dlyOn = false; p.throwOn = true; p.throwType = 0; p.throwAmount = 0.6f; p.throwSens = 0.5f; p.dlyFb = 0.35f;
        list.push_back ({ "Throw delay", p }); }

    { Params p = lead;   // Throw de reverb espacial al acabar cada frase
        p.revSend = 0.2f; p.throwOn = true; p.throwType = 1; p.throwAmount = 0.6f; p.throwSens = 0.5f;
        list.push_back ({ "Throw reverb", p }); }

    { Params p;          // Teléfono / radio
        p.hpf = 5; p.comp = 0.5f; p.compMode = 1; p.ratio = 4.0f; p.attackMs = 3.0f; p.releaseMs = 80.0f;
        p.flavorMode = 2; p.flavorDrive = 0.5f; p.flavorMix = 1.0f;
        p.revOn = true; p.revType = 0; p.revSend = 0.3f; p.revSize = 0.25f; p.revTone = 0.4f; p.revDuck = 0.3f;
        p.dlyOn = true; p.dlyDiv = 1; p.dlySend = 0.4f; p.dlyFb = 0.3f; p.dlyTone = 0.3f; p.dlyDuck = 0.5f; p.dlyPing = true;
        list.push_back ({ "Teléfono", p }); }

    { Params p; p.hpf = 2;   // Limpio
        list.push_back ({ "Limpio", p }); }

    return list;
}
} // namespace c33

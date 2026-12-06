// C33 Vocal — presets de fábrica.
// v0.3/0.4: ajustados con el análisis de la cadena de C33 (más brillo arriba, ~6 dB de control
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
    lead.leveler = 0.6f; lead.room = 0.4f; lead.harsh = 0.35f; lead.opto = 0.35f; lead.dynPres = 2.0f; lead.dynAir = 3.0f;
    lead.eq = EQ { 0, 0, 1.5f, -1.5f, -1.0f, 0, 1.0f, 3.0f, 5.0f, 8.0f };
    lead.iron = 0.25f;
    lead.comp = 0.35f; lead.compMode = 0; lead.ratio = 3.0f; lead.attackMs = 10.0f; lead.releaseMs = 120.0f; lead.parallel = 0.3f;
    lead.deess = 0.3f; lead.deessFreq = 6500.0f; lead.tape = 0.15f;
    lead.revOn = true; lead.revType = 1; lead.revSend = 0.3f; lead.revSize = 0.8f; lead.revTone = 0.5f; lead.revDuck = 0.5f;
    lead.dlyOn = true; lead.dlyDiv = 0; lead.dlySend = 0.3f; lead.dlyFb = 0.25f; lead.dlyTone = 0.45f; lead.dlyDuck = 0.7f;
    list.push_back ({ "Lead", lead });

    { Params p = lead;   // Trap / Detroit agresivo: FET rápido, más mordida, eco corto
        p.compMode = 1; p.comp = 0.5f; p.ratio = 4.0f; p.attackMs = 2.0f; p.releaseMs = 50.0f; p.parallel = 0.4f; p.opto = 0.25f;
        p.harsh = 0.25f; p.dynPres = 3.0f; p.dynAir = 3.0f; p.tape = 0.3f;
        p.eq = EQ { 0, 0, 1.0f, -2.0f, -1.0f, 0, 2.0f, 3.5f, 4.0f, 6.0f };
        p.revType = 0; p.revSend = 0.25f; p.revSize = 0.35f;
        p.dlyDiv = 1; p.dlySend = 0.3f; p.dlyFb = 0.2f; p.dlyPing = true;
        list.push_back ({ "Trap / Detroit", p }); }

    { Params p = lead;   // R&B cálido y sedoso: opto más presente, iron y tube, plate larga
        p.tube = 0.3f; p.iron = 0.4f; p.comp = 0.3f; p.ratio = 2.5f; p.attackMs = 15.0f; p.releaseMs = 150.0f; p.parallel = 0.2f; p.opto = 0.6f;
        p.harsh = 0.5f; p.dynPres = 1.5f; p.dynAir = 4.0f; p.deess = 0.4f;
        p.eq = EQ { 0, 0, 2.0f, -1.0f, -1.5f, 0, 0.5f, 2.0f, 3.0f, 6.0f };
        p.revType = 1; p.revSend = 0.35f; p.revSize = 0.9f; p.revTone = 0.45f;
        p.dlyDiv = 2; p.dlySend = 0.25f; p.dlyFb = 0.3f; p.dlyToRev = 0.3f;
        list.push_back ({ "R&B Warm", p }); }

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
        p.dblOn = true; p.dblFormant = -2.0f; p.dblDetune = 12.0f; p.dblMix = 0.45f; p.dblDelayMs = 20.0f;
        p.revType = 2; p.revSend = 0.42f; p.revSize = 0.6f; p.revTone = 0.4f; p.revDuck = 0.2f;
        p.dlyDiv = 4; p.dlySend = 0.3f; p.dlyPing = true;
        p.outputDb = -4.0f;
        list.push_back ({ "Coros", p }); }

    { Params p = lead;   // C33 Sound: más color, paralelo fuerte y throw de delay
        p.tube = 0.3f; p.iron = 0.45f; p.eq = EQ { 0, 0, 2.0f, -2.0f, 0, -1.0f, 2.0f, 4.0f, 4.0f, 5.0f };
        p.comp = 0.45f; p.compMode = 1; p.ratio = 4.0f; p.attackMs = 5.0f; p.releaseMs = 90.0f; p.parallel = 0.45f;
        p.tape = 0.35f; p.revSize = 0.7f; p.revTone = 0.35f;
        p.dlyDiv = 2; p.dlySend = 0.35f; p.dlyFb = 0.35f; p.dlyTone = 0.35f; p.dlyPing = true;
        list.push_back ({ "C33 Sound", p }); }

    { Params p = lead;   // ROA espacial: reverb enorme y oscura que florece en los huecos
        p.revType = 3; p.revSend = 0.55f; p.revSize = 0.65f; p.revTone = 0.35f;
        p.revLowCut = 350.0f; p.revHighCut = 7000.0f; p.revDuck = 0.85f; p.duckRelease = 600.0f;
        p.dlyOn = true; p.dlyDiv = 1; p.dlySend = 0.3f; p.dlyFb = 0.15f; p.dlyTone = 0.4f; p.dlyDuck = 0.6f; p.dlyPing = true; p.dlyToRev = 0.45f;
        list.push_back ({ "ROA Atmospheric", p }); }

    { Params p = lead;   // Timbaland: coros gordos con formantes graves y una octava abajo por debajo
        p.dblOn = true; p.dblOctave = 1; p.dblFormant = 3.0f; p.dblDetune = 10.0f; p.dblMix = 0.4f; p.dblDelayMs = 8.0f;
        p.dblLowCut = 90.0f; p.dblHighCut = 6000.0f;
        p.iron = 0.4f; p.tube = 0.3f; p.parallel = 0.4f; p.width = 0.3f;
        p.revType = 1; p.revSend = 0.25f; p.dlyDiv = 1; p.dlySend = 0.25f;
        list.push_back ({ "Timbaland Thick", p }); }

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

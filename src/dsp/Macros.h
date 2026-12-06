// C33 Vocal — macros: seis mandos grandes que moldean toda la cadena sin tocar cada rueda.
//
// Regla general: 0.5 = el preset tal cual (devuelve una copia idéntica, sin tocar ni un bit).
//   - Por debajo de 0.5 el valor del preset se interpola hacia un objetivo "mínimo".
//   - Por encima de 0.5 se interpola hacia un objetivo "máximo".
// Si el preset ya está más allá del objetivo (p. ej. tube = 0.9 y objetivo máximo 0.6) el objetivo
// pasa a ser el propio valor del preset, así cada curva es monótona y nunca da saltos.
// Un preset con valor 0 sí puede subirse con la macro (el objetivo máximo es absoluto, no relativo).
// Todo se recorta a los rangos que acepta el procesador (PluginProcessor::createLayout).
//
//  CLEAN   (0 = crudo, 1 = limpieza fuerte)
//          room 0..0.9, harsh 0..0.9, deess 0..0.8, leveler 0..0.9; si la puerta está activa,
//          su umbral sube de -70 dB a -38 dB.
//  WARMTH  (0 = neutro/brillante, 1 = cálido, grueso, analógico)
//          tube 0..0.6, iron 0..0.8, tape 0..0.6, opto 0..0.8, y una inclinación suave del EQ de color
//          (dB sumados a las bandas, con w = -1..+1): 125 Hz +2, 250 Hz +1.5, 500 Hz +1,
//          4 kHz -1, 8 kHz -2, 16 kHz -3 (a 0 se invierte: menos graves-medios y más aire).
//  PUNCH   (0 = suave, 1 = trap/Detroit agresivo; no cambia compMode)
//          comp 0.15..0.8, ratio 1.8..8, ataque 30..1.5 ms (más rápido = más punch), release 250..40 ms,
//          paralelo 0..0.8, presencia dinámica 0..6 dB.
//  FORMANT (0 = sin doblador, 1 = doblador grueso estilo Timbaland)
//          Arriba: enciende el doblador, dblMix sube hasta 0.6 (parte de 0 si estaba apagado),
//          dblFormant baja hasta -4 st (más grueso) y dblDetune sube hasta 16 cents.
//          Abajo: dblMix baja a 0 (se apaga en 0) y dblDetune a 3 cents.
//  SPACE   (0 = seco, 1 = enorme)
//          revSend 0..0.8, dlySend 0..0.7 (si estaban apagados parten de 0 y se encienden al subir),
//          revSize 0.15..1, dlyToRev 0..0.5.
//  DUCKING (0 = sin ducking, 1 = ducking máximo estilo ROA)
//          revDuck 0..1, dlyDuck 0..1, duckRelease 100..1200 ms (cola que vuelve más despacio).
#pragma once
#include "VocalChain.h"
#include <algorithm>
#include <cmath>

namespace c33
{
struct Macros { float clean = 0.5f, warmth = 0.5f, punch = 0.5f, formant = 0.5f, space = 0.5f, ducking = 0.5f; };

namespace macrodetail
{
inline float clampM (float m) { return std::isfinite (m) ? std::clamp (m, 0.0f, 1.0f) : 0.5f; }

// Interpola desde v hacia el objetivo de m = 0 o de m = 1. La dirección sale de atZero < atOne.
inline float shape (float v, float m, float atZero, float atOne)
{
    const bool up = atZero <= atOne;
    if (m < 0.5f)
    {
        const float tgt = up ? std::min (v, atZero) : std::max (v, atZero);
        return v + (tgt - v) * ((0.5f - m) * 2.0f);
    }
    if (m > 0.5f)
    {
        const float tgt = up ? std::max (v, atOne) : std::min (v, atOne);
        return v + (tgt - v) * ((m - 0.5f) * 2.0f);
    }
    return v;
}
inline float c01 (float v) { return std::clamp (v, 0.0f, 1.0f); }
}

inline Params applyMacros (const Params& p, const Macros& mIn)
{
    using namespace macrodetail;
    Params o = p;
    const float clean = clampM (mIn.clean), warmth = clampM (mIn.warmth), punch = clampM (mIn.punch);
    const float formant = clampM (mIn.formant), space = clampM (mIn.space), ducking = clampM (mIn.ducking);

    if (clean != 0.5f)
    {
        o.room    = c01 (shape (p.room,    clean, 0.0f, 0.9f));
        o.harsh   = c01 (shape (p.harsh,   clean, 0.0f, 0.9f));
        o.deess   = c01 (shape (p.deess,   clean, 0.0f, 0.8f));
        o.leveler = c01 (shape (p.leveler, clean, 0.0f, 0.9f));
        if (p.gateOn) o.gateThrDb = std::clamp (shape (p.gateThrDb, clean, -70.0f, -38.0f), -80.0f, -20.0f);
    }

    if (warmth != 0.5f)
    {
        o.tube = c01 (shape (p.tube, warmth, 0.0f, 0.6f));
        o.iron = c01 (shape (p.iron, warmth, 0.0f, 0.8f));
        o.tape = c01 (shape (p.tape, warmth, 0.0f, 0.6f));
        o.opto = c01 (shape (p.opto, warmth, 0.0f, 0.8f));
        const float w = (warmth - 0.5f) * 2.0f;                       // -1..+1
        const float tilt[map::colorBands] = { 0, 0, 2.0f, 1.5f, 1.0f, 0, 0, -1.0f, -2.0f, -3.0f };
        for (int i = 0; i < map::colorBands; ++i)
            o.eq[(size_t) i] = std::clamp (p.eq[(size_t) i] + tilt[i] * w, -12.0f, 12.0f);
    }

    if (punch != 0.5f)
    {
        o.comp      = c01 (shape (p.comp, punch, 0.15f, 0.8f));
        o.ratio     = std::clamp (shape (p.ratio, punch, 1.8f, 8.0f), 1.0f, 20.0f);
        o.attackMs  = std::clamp (shape (p.attackMs, punch, 30.0f, 1.5f), 0.1f, 100.0f);
        o.releaseMs = std::clamp (shape (p.releaseMs, punch, 250.0f, 40.0f), 10.0f, 1000.0f);
        o.parallel  = c01 (shape (p.parallel, punch, 0.0f, 0.8f));
        o.dynPres   = std::clamp (shape (p.dynPres, punch, 0.0f, 6.0f), 0.0f, 8.0f);
    }

    if (formant != 0.5f)
    {
        const float base = p.dblOn ? p.dblMix : 0.0f;                 // mezcla efectiva
        if (formant > 0.5f)
        {
            o.dblOn = true;
            o.dblMix = c01 (shape (base, formant, 0.0f, 0.6f));
            o.dblFormant = std::clamp (shape (p.dblFormant, formant, 12.0f, -4.0f), -12.0f, 12.0f);
            o.dblDetune = std::clamp (shape (p.dblDetune, formant, 3.0f, 16.0f), 0.0f, 25.0f);
        }
        else
        {
            o.dblMix = c01 (shape (base, formant, 0.0f, 0.6f));
            o.dblDetune = std::clamp (shape (p.dblDetune, formant, 3.0f, 16.0f), 0.0f, 25.0f);
            if (o.dblMix <= 0.0f) o.dblOn = false;
            if (!p.dblOn) { o.dblOn = false; o.dblMix = p.dblMix; }   // ya estaba apagado: nada que bajar
        }
    }

    if (space != 0.5f)
    {
        const float rs = p.revOn ? p.revSend : 0.0f, ds = p.dlyOn ? p.dlySend : 0.0f;
        o.revSize  = c01 (shape (p.revSize, space, 0.15f, 1.0f));
        o.dlyToRev = c01 (shape (p.dlyToRev, space, 0.0f, 0.5f));
        if (space > 0.5f)
        {
            o.revOn = true; o.dlyOn = true;
            o.revSend = c01 (shape (rs, space, 0.0f, 0.8f));
            o.dlySend = c01 (shape (ds, space, 0.0f, 0.7f));
        }
        else
        {
            if (p.revOn) o.revSend = c01 (shape (rs, space, 0.0f, 0.8f));
            if (p.dlyOn) o.dlySend = c01 (shape (ds, space, 0.0f, 0.7f));
        }
    }

    if (ducking != 0.5f)
    {
        o.revDuck = c01 (shape (p.revDuck, ducking, 0.0f, 1.0f));
        o.dlyDuck = c01 (shape (p.dlyDuck, ducking, 0.0f, 1.0f));
        o.duckRelease = std::clamp (shape (p.duckRelease, ducking, 100.0f, 1200.0f), 50.0f, 2000.0f);
    }
    return o;
}
} // namespace c33

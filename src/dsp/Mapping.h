// C33 Vocal — conversión de parámetros a valores reales.
// La usan el DSP y la interfaz, para que lo que se dibuja sea exactamente lo que suena.
#pragma once
#include <algorithm>
#include <cmath>

namespace c33::map
{
    // EQ (frecuencias fijas de cada banda)
    constexpr double mudHz = 340.0, mudQ = 1.1;
    constexpr double bodyHz = 190.0, bodyQ = 0.7071;
    constexpr double presHz = 3200.0, presQ = 0.9;
    constexpr double airQ = 0.6;

    inline double hpfHz (int idx)
    {
        const double f[6] = { 0.0, 60.0, 80.0, 100.0, 120.0, 150.0 };
        return f[std::clamp (idx, 0, 5)];
    }
    inline double airHz (int idx)
    {
        const double f[3] = { 8000.0, 12000.0, 16000.0 };
        return f[std::clamp (idx, 0, 2)];
    }
    inline float mudDb (float mud)        { return -8.0f * std::clamp (mud, 0.0f, 1.0f); }
    inline float bodyDb (float body)      { return 6.0f * std::clamp (body, -1.0f, 1.0f); }
    inline float presDb (float pres)      { pres = std::clamp (pres, -1.0f, 1.0f); return pres >= 0.0f ? 8.0f * pres : 6.0f * pres; }
    inline float airDb (float air)        { return 9.0f * std::clamp (air, 0.0f, 1.0f); }

    // inversas (para arrastrar los nodos del EQ)
    inline float mudFromDb (float db)     { return std::clamp (-db / 8.0f, 0.0f, 1.0f); }
    inline float bodyFromDb (float db)    { return std::clamp (db / 6.0f, -1.0f, 1.0f); }
    inline float presFromDb (float db)    { return std::clamp (db >= 0.0f ? db / 8.0f : db / 6.0f, -1.0f, 1.0f); }
    inline float airFromDb (float db)     { return std::clamp (db / 9.0f, 0.0f, 1.0f); }

    // Compresor
    inline float compThreshold (float amount) { return -10.0f - 30.0f * std::clamp (amount, 0.0f, 1.0f); }
    inline float compRatio (int mode)         { return mode == 1 ? 5.0f : 3.0f; }

    // Reverb: 0 Room, 1 Plate, 2 Hall, 3 Espacial (enorme, estilo ROA)
    inline float reverbRt60 (int type, float size)
    {
        const float rtMin[4] = { 0.35f, 0.8f, 1.3f, 3.0f }, rtMax[4] = { 1.3f, 2.6f, 4.2f, 8.0f };
        const int t = std::clamp (type, 0, 3);
        return rtMin[t] + (rtMax[t] - rtMin[t]) * std::clamp (size, 0.0f, 1.0f);
    }
    inline float reverbPredelayMs (int type)
    {
        const float ms[4] = { 8.0f, 18.0f, 32.0f, 45.0f };
        return ms[std::clamp (type, 0, 3)];
    }

    // Delay: 0 1/4, 1 1/8, 2 1/8., 3 1/16, 4 1/4., 5 1/2
    inline double delaySeconds (double bpm, int division)
    {
        const double beats[6] = { 1.0, 0.5, 0.75, 0.25, 1.5, 2.0 };
        bpm = std::clamp (bpm > 1.0 ? bpm : 120.0, 40.0, 300.0);
        return std::min (beats[std::clamp (division, 0, 5)] * 60.0 / bpm, 2.0);
    }
}

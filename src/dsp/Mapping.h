// C33 Vocal — conversión de parámetros a valores reales.
// La usan el DSP y la interfaz, para que lo que se dibuja sea exactamente lo que suena.
#pragma once
#include <algorithm>
#include <cmath>

namespace c33::map
{
    inline double hpfHz (int idx)
    {
        const double f[6] = { 0.0, 60.0, 80.0, 100.0, 120.0, 150.0 };
        return f[std::clamp (idx, 0, 5)];
    }

    // Compresor
    inline float compThreshold (float amount) { return -10.0f - 30.0f * std::clamp (amount, 0.0f, 1.0f); }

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

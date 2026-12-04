// C33 Vocal — FX Studio: render de pre-reverb fuera de tiempo real.
// Técnica clásica: se da la vuelta al trozo de voz, se pasa por la reverb y se vuelve a girar.
// El resultado es una reverb que "sube" y desemboca justo en la entrada de la frase.
#pragma once
#include "Space.h"
#include "Mapping.h"

namespace c33
{
struct PreReverbSettings
{
    int space = 2;              // 0 Plate, 1 Hall, 2 Espacial
    float riseSeconds = 1.5f;   // cuánto antes empieza a subir
    float tone = 0.4f;          // amortiguamiento interno
    float lowCut = 300.0f, highCut = 8000.0f;
    bool cutAtOnset = true;     // termina justo cuando entra la voz
};

struct PreReverbClip
{
    std::vector<float> L, R;
    long long startOffset = 0;  // dónde empieza el clip respecto al inicio de la captura (puede ser negativo)
    bool empty() const { return L.empty(); }
};

// Primer punto donde empieza a sonar la voz (para proponer la selección inicial)
inline long long findOnset (const std::vector<float>& x, double sr, long long from = 0)
{
    float peak = 0.0f;
    for (float v : x) peak = std::max (peak, std::fabs (v));
    if (peak <= 0.0f) return -1;
    EnvelopeFollower env; env.prepare (sr, 1.0, 40.0);
    const float thr = peak * 0.03f;     // -30 dB respecto al pico
    for (long long i = 0; i < (long long) x.size(); ++i)
    {
        const float e = env.process (x[(size_t) i]);
        if (i >= from && e > thr) return std::max (0LL, i - (long long) (0.03 * sr));
    }
    return -1;
}

// Final de la frase que empieza en `onset` (silencio de más de 0.25 s)
inline long long findPhraseEnd (const std::vector<float>& x, double sr, long long onset)
{
    float peak = 0.0f;
    for (float v : x) peak = std::max (peak, std::fabs (v));
    EnvelopeFollower env; env.prepare (sr, 1.0, 60.0);
    const float thr = peak * 0.05f;
    const long long gap = (long long) (0.25 * sr);
    long long lastAbove = onset;
    for (long long i = onset; i < (long long) x.size(); ++i)
    {
        if (env.process (x[(size_t) i]) > thr) lastAbove = i;
        else if (i - lastAbove > gap) return lastAbove;
    }
    return (long long) x.size();
}

inline PreReverbClip renderPreReverb (const std::vector<float>& x, double sr, long long a, long long b, const PreReverbSettings& s)
{
    PreReverbClip clip;
    a = std::clamp (a, 0LL, (long long) x.size());
    b = std::clamp (b, a, (long long) x.size());
    if (b - a < (long long) (0.05 * sr)) return clip;

    const long long tail = (long long) (std::clamp (s.riseSeconds, 0.3f, 6.0f) * sr);
    const long long seg = b - a;
    const long long total = seg + tail;

    // reverb dimensionada para que su cola ocupe la subida pedida
    const int type = s.space == 0 ? 1 : (s.space == 1 ? 2 : 3);
    const float rtMin = map::reverbRt60 (type, 0.0f), rtMax = map::reverbRt60 (type, 1.0f);
    const float wantRt = s.riseSeconds * 1.3f;
    const float size = clamp01 ((wantRt - rtMin) / std::max (0.01f, rtMax - rtMin));

    Reverb rev;
    rev.prepare (sr);
    rev.setParams (type, size, s.tone, s.lowCut, s.highCut);

    std::vector<float> wl ((size_t) total), wr ((size_t) total);
    for (long long n = 0; n < total; ++n)
    {
        const float in = n < seg ? x[(size_t) (b - 1 - n)] : 0.0f;   // voz al revés
        float l, r;
        rev.process (in, l, r);
        wl[(size_t) n] = l; wr[(size_t) n] = r;
    }
    // se vuelve a girar: el clip empieza `tail` antes de la frase y acaba al final de la selección
    std::reverse (wl.begin(), wl.end());
    std::reverse (wr.begin(), wr.end());
    clip.startOffset = a - tail;

    long long len = total;
    if (s.cutAtOnset)
    {
        const long long fade = (long long) (0.015 * sr);
        len = std::min (total, tail + fade);
        for (long long i = 0; i < fade && tail + i < len; ++i)
        {
            const float g = 1.0f - (float) i / (float) fade;
            wl[(size_t) (tail + i)] *= g; wr[(size_t) (tail + i)] *= g;
        }
    }
    wl.resize ((size_t) len); wr.resize ((size_t) len);

    // fundido de entrada y normalización a -3 dBFS
    const long long fin = std::min (len, (long long) (0.05 * sr));
    for (long long i = 0; i < fin; ++i) { const float g = (float) i / (float) fin; wl[(size_t) i] *= g; wr[(size_t) i] *= g; }
    float pk = 1.0e-9f;
    for (long long i = 0; i < len; ++i) pk = std::max (pk, std::max (std::fabs (wl[(size_t) i]), std::fabs (wr[(size_t) i])));
    const float norm = 0.708f / pk;
    for (long long i = 0; i < len; ++i) { wl[(size_t) i] *= norm; wr[(size_t) i] *= norm; }

    clip.L = std::move (wl); clip.R = std::move (wr);
    return clip;
}
} // namespace c33

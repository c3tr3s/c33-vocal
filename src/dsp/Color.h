// C33 Vocal — EQ de color estilo gráfico de 10 bandas con Q proporcional (inspirado en los EQ de consola tipo 560)
// + "Iron": saturación de transformador suave
#pragma once
#include "Basics.h"
#include <array>

namespace c33
{
namespace map
{
    constexpr int colorBands = 10;
    inline double colorHz (int band)
    {
        const double f[colorBands] = { 31.0, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };
        return f[std::clamp (band, 0, colorBands - 1)];
    }
    // Q proporcional: con poca ganancia la banda es ancha y suave; con mucha, más estrecha
    inline double colorQ (float gainDb) { return 0.55 + 0.17 * std::fabs (gainDb); }
    inline BiquadCoeffs colorCoeffs (int band, float gainDb, double sr)
    {
        // la banda de 16k actúa como estante (aire) para que sea útil en voz
        if (band == colorBands - 1)
            return makeBiquad (FilterType::HighShelf, sr, 10000.0, 0.6, gainDb);
        if (band == 0)
            return makeBiquad (FilterType::LowShelf, sr, 45.0, 0.6, gainDb);
        return makeBiquad (FilterType::Peak, sr, colorHz (band), colorQ (gainDb), gainDb);
    }
}

class ColorEq
{
public:
    void prepare (double sampleRate) { sr = sampleRate; for (auto& s : smooth) s.initialised = false; reset(); ironLevel.prepare (sr); }
    void reset() { for (auto& b : bands) b.reset(); sat.reset(); dc.prepare (sr); }

    void update (const std::array<float, map::colorBands>& gainsDb, float ironAmount, int n)
    {
        for (int i = 0; i < map::colorBands; ++i)
        {
            const float g = smooth[(size_t) i].next (std::clamp (gainsDb[(size_t) i], -12.0f, 12.0f), n, sr, 30.0);
            active[(size_t) i] = std::fabs (g) > 0.01f;
            if (active[(size_t) i]) bands[(size_t) i].set (map::colorCoeffs (i, g, sr));
        }
        iron = clamp01 (ironAmount);
    }

    inline void process (float& l, float& r)
    {
        for (int i = 0; i < map::colorBands; ++i)
            if (active[(size_t) i]) { l = bands[(size_t) i].process (l, 0); r = bands[(size_t) i].process (r, 1); }

        if (iron > 0.001f)
        {
            // transformador: algo de 2º y 3er armónico, más en los graves que en los agudos
            const float d = 1.0f + 3.0f * iron;
            const float wl = dc.process (sat.process (d * l + 0.06f * iron, 0) / d, 0);
            const float wr = dc.process (sat.process (d * r + 0.06f * iron, 1) / d, 1);
            const float g = ironLevel.gain (0.5f * (l + r), 0.5f * (wl + wr));
            l += 0.7f * iron * (wl * g - l);
            r += 0.7f * iron * (wr * g - r);
        }
    }

private:
    double sr = 48000.0;
    std::array<Biquad, map::colorBands> bands;
    std::array<BlockSmoother, map::colorBands> smooth;
    std::array<bool, map::colorBands> active {};
    TanhAA sat;
    DcBlocker dc;
    AutoLevel ironLevel;
    float iron = 0.0f;
};
} // namespace c33

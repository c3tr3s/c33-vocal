// C33 Vocal — bloques básicos de DSP (sin dependencias de JUCE)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace c33
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float clamp01 (float v)   { return std::clamp (v, 0.0f, 1.0f); }

// Versiones rápidas para el bucle por muestra (log2/exp2 por polinomio, sin llamadas a libm).
// Error: < 0.001 dB en gainToDb y < 0.002 dB en dbToGain, muy por debajo de lo audible.
// Las versiones exactas de arriba se siguen usando a ritmo de bloque.
inline float fastLog2 (float x)
{
    std::uint32_t b; std::memcpy (&b, &x, sizeof b);
    const float e = (float) ((int) ((b >> 23) & 255u) - 127);
    b = (b & 0x007fffffu) | 0x3f800000u;                       // mantisa en [1, 2)
    float m; std::memcpy (&m, &b, sizeof m);
    const float p = -2.4967738f + m * (4.0283728f + m * (-2.0810602f + m * (0.62881573f + m * -0.079150366f)));
    return e + p;
}
inline float fastExp2 (float x)
{
    x = std::clamp (x, -126.0f, 126.0f);
    const float fl = std::floor (x);
    const float f = x - fl;
    const float p = 0.99981196f + f * (0.69683858f + f * (0.22412644f + f * 0.07901994f));
    std::uint32_t b = (std::uint32_t) ((int) fl + 127) << 23;
    float s; std::memcpy (&s, &b, sizeof s);
    return s * p;
}
inline float fastGainToDb (float g) { return 6.0205999f * fastLog2 (std::max (g, 1.0e-9f)); }
inline float fastDbToGain (float db) { return fastExp2 (db * 0.16609640f); }

// Coeficiente de un filtro de un polo para una constante de tiempo en ms
inline float timeCoef (double sampleRate, double ms)
{
    return (float) std::exp (-1.0 / (std::max (ms, 0.01) * 0.001 * sampleRate));
}

//==============================================================================
// Biquad (fórmulas RBJ), forma transpuesta II, estado en double, 2 canales
enum class FilterType { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf };

struct BiquadCoeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

inline BiquadCoeffs makeBiquad (FilterType t, double sr, double f, double q, double gainDb = 0.0)
{
    f = std::clamp (f, 10.0, sr * 0.45);
    q = std::max (q, 0.05);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * f / sr, cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * q);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

    switch (t)
    {
        case FilterType::LowPass:
            b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FilterType::HighPass:
            b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FilterType::BandPass:
            b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FilterType::Peak:
            b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
        case FilterType::LowShelf:
        {
            const double sq = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sq);
            a0 = (A + 1) + (A - 1) * cw + sq;       a1 = -2 * ((A - 1) + (A + 1) * cw);     a2 = (A + 1) + (A - 1) * cw - sq;
            break;
        }
        case FilterType::HighShelf:
        {
            const double sq = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sq);
            a0 = (A + 1) - (A - 1) * cw + sq;       a1 = 2 * ((A - 1) - (A + 1) * cw);      a2 = (A + 1) - (A - 1) * cw - sq;
            break;
        }
    }
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

struct Biquad
{
    BiquadCoeffs c;
    double z1[2] {}, z2[2] {};

    void set (const BiquadCoeffs& n) { c = n; }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }

    inline float process (float x, int ch)
    {
        const double y = c.b0 * x + z1[ch];
        z1[ch] = c.b1 * x - c.a1 * y + z2[ch];
        z2[ch] = c.b2 * x - c.a2 * y;
        return (float) y;
    }
};

//==============================================================================
// Suavizado por bloque de parámetros (evita "zipper" al girar knobs)
struct BlockSmoother
{
    float cur = 0.0f, target = 0.0f;
    bool initialised = false;

    float next (float newTarget, int numSamples, double sr, double tauMs = 40.0)
    {
        target = newTarget;
        if (! initialised) { cur = target; initialised = true; return cur; }
        const float k = 1.0f - (float) std::exp (-numSamples / (tauMs * 0.001 * sr));
        cur += (target - cur) * k;
        if (std::fabs (target - cur) < 1.0e-4f) cur = target;
        return cur;
    }
};

// Rampa lineal por muestra para ganancias
struct GainRamp
{
    float cur = 1.0f, step = 0.0f;
    bool initialised = false;

    void setTarget (float t, int numSamples)
    {
        if (! initialised) { cur = t; step = 0.0f; initialised = true; return; }
        step = (t - cur) / (float) std::max (numSamples, 1);
    }
    inline float next() { cur += step; return cur; }
};

// Seguidor de envolvente de pico (ataque/release)
struct EnvelopeFollower
{
    float att = 0.0f, rel = 0.0f, env = 0.0f;

    void prepare (double sr, double attMs, double relMs) { att = timeCoef (sr, attMs); rel = timeCoef (sr, relMs); env = 0.0f; }
    inline float process (float x)
    {
        const float a = std::fabs (x);
        const float c = a > env ? att : rel;
        env = a + c * (env - a);
        return env;
    }
};

// Bloqueador de DC
struct DcBlocker
{
    float x1[2] {}, y1[2] {}, R = 0.9995f;
    void prepare (double sr) { R = 1.0f - (float) (2.0 * kPi * 8.0 / sr); x1[0] = x1[1] = y1[0] = y1[1] = 0.0f; }
    inline float process (float x, int ch)
    {
        const float y = x - x1[ch] + R * y1[ch];
        x1[ch] = x; y1[ch] = y;
        return y;
    }
};

// Línea de retardo con lectura fraccional (interpolación lineal)
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, writePos = 0;

    void prepare (int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); writePos = 0; }
    inline void push (float x) { buf[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }

    // retardo en muestras (>= 1) respecto a la última muestra escrita
    inline float read (float delay) const
    {
        const float d = std::clamp (delay, 1.0f, (float) mask - 2.0f);
        const int i = (int) d;
        const float frac = d - (float) i;
        const float a = buf[(size_t) ((writePos - i) & mask)];
        const float b = buf[(size_t) ((writePos - i - 1) & mask)];
        return a + (b - a) * frac;
    }
    inline float readInt (int delay) const { return buf[(size_t) ((writePos - delay) & mask)]; }
};

//==============================================================================
// Saturación tanh con anti-aliasing de primer orden (ADAA)
struct TanhAA
{
    double x1[2] {}, f1[2] {};

    static inline double logCosh (double x)
    {
        const double ax = std::fabs (x);
        return ax + std::log1p (std::exp (-2.0 * ax)) - 0.69314718055994530942;
    }
    void reset() { x1[0] = x1[1] = f1[0] = f1[1] = 0.0; }

    inline float process (float xin, int ch)
    {
        const double x = xin;
        const double f = logCosh (x);
        const double dx = x - x1[ch];
        double y;
        if (std::fabs (dx) < 1.0e-5) y = std::tanh (0.5 * (x + x1[ch]));
        else                         y = (f - f1[ch]) / dx;
        x1[ch] = x; f1[ch] = f;
        return (float) y;
    }
};

// Ganancia automática lenta para que un efecto de color no cambie el volumen
struct AutoLevel
{
    float inPow = 1.0e-6f, outPow = 1.0e-6f, coef = 0.0f;
    void prepare (double sr) { coef = timeCoef (sr, 300.0); inPow = outPow = 1.0e-6f; }
    inline float gain (float in, float out)
    {
        inPow  = in  * in  + coef * (inPow  - in  * in);
        outPow = out * out + coef * (outPow - out * out);
        return std::clamp (std::sqrt ((inPow + 1.0e-9f) / (outPow + 1.0e-9f)), 0.1f, 4.0f);
    }
};
} // namespace c33

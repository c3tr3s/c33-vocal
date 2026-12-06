// C33 Vocal — espacio: reverb FDN, delay sincronizado y doblador estéreo
#pragma once
#include "Basics.h"
#include "Mapping.h"
#include <array>

namespace c33
{
//==============================================================================
// Allpass de difusión (Schroeder)
struct Allpass
{
    DelayLine dl; int d = 100; float g = 0.6f;
    void prepare (int samples, float gain) { d = std::max (samples, 2); g = gain; dl.prepare (d + 4); }
    void reset() { dl.reset(); }
    inline float process (float x)
    {
        const float delayed = dl.readInt (d);
        const float v = x + g * delayed;
        dl.push (v);
        return delayed - g * v;
    }
};

//==============================================================================
// Oscilador seno por fasor giratorio (una rotación 2x2 por muestra en vez de std::sin).
// Se renormaliza cada 256 muestras para que la amplitud no derive.
struct Phasor
{
    float c = 1.0f, s = 0.0f, rc = 1.0f, rs = 0.0f;
    void set (float phase, float inc) { c = std::cos (phase); s = std::sin (phase); rc = std::cos (inc); rs = std::sin (inc); }
    inline float next()
    {
        const float ns = s * rc + c * rs;
        c = c * rc - s * rs; s = ns;
        return s;
    }
    void renormalise() { const float k = 1.0f / std::sqrt (c * c + s * s); c *= k; s *= k; }
};

//==============================================================================
// Reverb FDN de 8 líneas con matriz de Householder
// Tipos: 0 = Room, 1 = Plate, 2 = Hall, 3 = Espacial (enorme, estilo ROA)
struct Reverb
{
    static constexpr int N = 8;
    double sr = 48000.0;
    std::array<DelayLine, N> lines;
    std::array<float, N> lenSamples {}, gains {}, damp {}, dampState {};
    std::array<Allpass, 4> diffusers;
    DelayLine pre;
    Biquad wetHP, wetLP;
    std::array<Phasor, N> mod;
    int modTick = 0;

    int type = 1; float size = 0.5f, tone = 0.5f, lowCut = 220.0f, highCut = 9000.0f;
    float modDepth = 6.0f;
    float preDelaySamples = 0.0f;
    bool dirty = true;

    static constexpr float baseMs[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };

    void prepare (double s)
    {
        sr = s;
        for (auto& l : lines) l.prepare ((int) (0.2 * sr));
        pre.prepare ((int) (0.1 * sr));
        const float apMs[4] = { 4.7f, 6.1f, 8.9f, 12.3f };
        for (int i = 0; i < 4; ++i) diffusers[(size_t) i].prepare ((int) (apMs[i] * 0.001 * sr), 0.62f);
        // línea i: fase inicial i * 0.785 rad, frecuencia 0.37 Hz * (1 + 0.13 i)
        const float modInc = (float) (2.0 * kPi * 0.37 / sr);
        for (int i = 0; i < N; ++i) mod[(size_t) i].set ((float) i * 0.785f, modInc * (1.0f + 0.13f * (float) i));
        modTick = 0;
        dirty = true;
        reset();
    }
    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& d : diffusers) d.reset();
        pre.reset(); wetHP.reset(); wetLP.reset();
        dampState.fill (0.0f);
    }

    void setParams (int newType, float newSize, float newTone, float newLowCut = 220.0f, float newHighCut = 9000.0f)
    {
        if (newType != type || std::fabs (newSize - size) > 1.0e-3f || std::fabs (newTone - tone) > 1.0e-3f
            || std::fabs (newLowCut - lowCut) > 0.5f || std::fabs (newHighCut - highCut) > 0.5f)
        {
            type = newType; size = newSize; tone = newTone; lowCut = newLowCut; highCut = newHighCut; dirty = true;
        }
    }

    void update()
    {
        dirty = false;
        const float scale[4] = { 0.55f, 0.8f, 1.35f, 1.8f };
        const int t = std::clamp (type, 0, 3);
        modDepth = t == 3 ? 14.0f : 6.0f;
        const float rt60 = map::reverbRt60 (t, size);
        preDelaySamples = (float) (map::reverbPredelayMs (t) * 0.001 * sr);

        // tono: cuánto más rápido se apagan los agudos que los graves (amortiguamiento de Jot).
        // oscuro: los agudos duran un 20 % del tiempo; brillante: un 85 %.
        const float rtHigh = rt60 * (0.2f + 0.65f * tone);
        for (int i = 0; i < N; ++i)
        {
            lenSamples[(size_t) i] = (float) (baseMs[i] * scale[t] * 0.001 * sr);
            gains[(size_t) i] = std::pow (10.0f, -3.0f * lenSamples[(size_t) i] / (rt60 * (float) sr));
            const float gHigh = std::pow (10.0f, -3.0f * lenSamples[(size_t) i] / (rtHigh * (float) sr));
            const float ratio = std::clamp (gHigh / gains[(size_t) i], 0.01f, 1.0f);
            damp[(size_t) i] = (1.0f - ratio) / (1.0f + ratio);   // filtro de un polo: ganancia 1 en graves, `ratio` en Nyquist
        }
        wetHP.set (makeBiquad (FilterType::HighPass, sr, std::clamp ((double) lowCut, 40.0, 2000.0), 0.7071));
        wetLP.set (makeBiquad (FilterType::LowPass, sr, std::clamp ((double) highCut, 1500.0, 20000.0), 0.7071));
    }

    inline void process (float in, float& outL, float& outR)
    {
        if (dirty) update();

        pre.push (in);
        float x = pre.read (std::max (preDelaySamples, 1.0f));
        for (auto& d : diffusers) x = d.process (x);

        std::array<float, N> y {};
        float sum = 0.0f;
        const bool renorm = (++modTick & 255) == 0;
        for (int i = 0; i < N; ++i)
        {
            // modulación lenta para evitar sonido metálico
            const float m = modDepth * mod[(size_t) i].next();
            if (renorm) mod[(size_t) i].renormalise();
            float v = lines[(size_t) i].read (lenSamples[(size_t) i] + m);
            // amortiguamiento (paso bajo de un polo dentro del bucle)
            dampState[(size_t) i] = v + damp[(size_t) i] * (dampState[(size_t) i] - v);
            v = dampState[(size_t) i] * gains[(size_t) i];
            y[(size_t) i] = v;
            sum += v;
        }
        const float h = sum * (2.0f / (float) N);
        for (int i = 0; i < N; ++i)
            lines[(size_t) i].push (y[(size_t) i] - h + x * ((i & 1) ? -0.35f : 0.35f));

        float l = (y[0] - y[2] + y[4] - y[6]) * 0.7f;
        float r = (y[1] - y[3] + y[5] - y[7]) * 0.7f;
        l = wetLP.process (wetHP.process (l, 0), 0);
        r = wetLP.process (wetHP.process (r, 1), 1);
        outL = l; outR = r;
    }
};

//==============================================================================
// Delay estéreo sincronizado al tempo con filtro y saturación en la realimentación
struct TempoDelay
{
    double sr = 48000.0;
    DelayLine dl[2];
    Biquad fbHP, fbLP;
    float timeSamples = 24000.0f, currentTime = 24000.0f, slew = 0.0f;
    float feedback = 0.3f, tone = 0.5f;
    bool pingPong = false;
    float fbState[2] {};
    bool filtersReady = false;

    void prepare (double s)
    {
        sr = s;
        filtersReady = false;
        dl[0].prepare ((int) (2.2 * sr)); dl[1].prepare ((int) (2.2 * sr));
        slew = (float) (1.0 / (0.08 * sr));
        reset();
    }
    void reset() { dl[0].reset(); dl[1].reset(); fbHP.reset(); fbLP.reset(); fbState[0] = fbState[1] = 0.0f; currentTime = timeSamples; }

    void setParams (double bpm, int division, float fb, float newTone, bool pp)
    {
        // 0: 1/4, 1: 1/8, 2: 1/8 con puntillo, 3: 1/16, 4: 1/4 con puntillo, 5: 1/2
        setTime (map::delaySeconds (bpm, division), fb, newTone, pp);
    }

    void setTime (double secs, float fb, float newTone, bool pp)
    {
        timeSamples = (float) (std::min (secs, 2.0) * sr);
        feedback = std::clamp (fb, 0.0f, 0.92f);
        pingPong = pp;
        if (std::fabs (newTone - tone) > 1.0e-3f || ! filtersReady)
        {
            tone = newTone;
            updateFilters();
        }
    }
    void updateFilters()
    {
        fbHP.set (makeBiquad (FilterType::HighPass, sr, 280.0, 0.7071));
        fbLP.set (makeBiquad (FilterType::LowPass, sr, 1800.0 * std::pow (5.5, (double) tone), 0.7071));
        filtersReady = true;
    }

    inline void process (float in, float& outL, float& outR)
    {
        // desliza el tiempo suavemente si cambia el tempo
        const float diff = timeSamples - currentTime;
        currentTime += std::clamp (diff, -currentTime * slew, currentTime * slew);

        const float dL = dl[0].read (currentTime);
        const float dR = dl[1].read (currentTime);

        float fL = fbLP.process (fbHP.process (dL, 0), 0);
        float fR = fbLP.process (fbHP.process (dR, 1), 1);
        fL = std::tanh (fL * 1.2f) / 1.2f;
        fR = std::tanh (fR * 1.2f) / 1.2f;

        if (pingPong)
        {
            dl[0].push (in + feedback * fR);
            dl[1].push (feedback * fL);
        }
        else
        {
            dl[0].push (in + feedback * fL);
            dl[1].push (in + feedback * fR);
        }
        outL = dL; outR = dR;
    }
};

//==============================================================================
// Voces de ancho: dos voces con retardo corto modulado, una a cada lado (control ANCHO).
// No confundir con BackingDoubler (Formant.h), el doblador de formantes.
struct WidthVoices
{
    double sr = 48000.0;
    DelayLine dl;
    Phasor lfoL, lfoR;
    int tick = 0;

    void prepare (double s)
    {
        sr = s;
        dl.prepare ((int) (0.05 * sr));
        lfoL.set (0.0f, (float) (2.0 * kPi * 0.21 / sr));
        lfoR.set (1.7f, (float) (2.0 * kPi * 0.17 / sr));
        tick = 0;
        reset();
    }
    void reset() { dl.reset(); }

    // Con el ancho a 0 solo se alimenta la línea de retardo (sin lecturas ni LFO), así al subir el ancho
    // las voces ya tienen audio y no hay chasquido.
    inline void push (float in) { dl.push (in); }

    inline void process (float in, float& vL, float& vR)
    {
        dl.push (in);
        const float a = lfoL.next(), b = lfoR.next();
        if ((++tick & 255) == 0) { lfoL.renormalise(); lfoR.renormalise(); }
        const float ms = (float) (0.001 * sr);
        vL = dl.read ((11.0f + 1.2f * a) * ms);
        vR = dl.read ((17.0f + 1.5f * b) * ms);
    }
};
} // namespace c33

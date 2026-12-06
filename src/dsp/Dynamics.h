// C33 Vocal — dinámica: compresor, de-esser, puerta y limitador
#pragma once
#include "Basics.h"

namespace c33
{
//==============================================================================
// Compresor feed-forward en dB con rodilla suave (enlace estéreo)
struct Compressor
{
    double sr = 48000.0;
    float thr = -18.0f, ratio = 3.0f, knee = 6.0f, makeup = 0.0f;
    float aA = 0.0f, aR = 0.0f, yL = 0.0f, rms = 0.0f, rmsCoef = 0.0f;
    bool rmsMode = true;
    float grDb = 0.0f;   // reducción actual (dB, positiva)

    void prepare (double s) { sr = s; rmsCoef = timeCoef (sr, 6.0); setTimes (10.0f, 120.0f); reset(); }
    void reset() { yL = 0.0f; rms = 0.0f; grDb = 0.0f; }
    void setTimes (float attMs, float relMs) { aA = timeCoef (sr, attMs); aR = timeCoef (sr, relMs); }

    inline float staticReduction (float xDb) const
    {
        const float over = xDb - thr;
        if (2.0f * over < -knee) return 0.0f;
        if (2.0f * std::fabs (over) <= knee)
        {
            const float t = over + knee * 0.5f;
            return (1.0f - 1.0f / ratio) * t * t / (2.0f * knee);
        }
        return over * (1.0f - 1.0f / ratio);
    }

    // detector = max(|L|,|R|). Devuelve la ganancia lineal a aplicar
    inline float process (float detector)
    {
        // log/exp por polinomio (Basics.h); en modo RMS el nivel en dB sale directo de la potencia (sin sqrt)
        float lvlDb;
        if (rmsMode)
        {
            rms = detector * detector + rmsCoef * (rms - detector * detector);
            lvlDb = 3.0102999f * fastLog2 (std::max (2.0f * rms, 1.0e-18f));
        }
        else
            lvlDb = fastGainToDb (detector);
        const float xL = staticReduction (lvlDb);
        const float c = xL > yL ? aA : aR;
        yL = xL + c * (yL - xL);
        grDb = yL;
        return fastDbToGain (makeup - yL);
    }
};

//==============================================================================
// De-esser de banda partida con detección relativa (no depende del volumen)
struct DeEsser
{
    double sr = 48000.0;
    Biquad splitLP, detectHP;
    EnvelopeFollower envHigh, envFull;
    float smoothGr = 0.0f, grAtt = 0.0f, grRel = 0.0f;
    float amount = 0.0f, freq = 6500.0f;
    float grDb = 0.0f;

    void prepare (double s)
    {
        sr = s;
        envHigh.prepare (sr, 0.5, 40.0);
        envFull.prepare (sr, 0.5, 40.0);
        grAtt = timeCoef (sr, 1.0);
        grRel = timeCoef (sr, 50.0);
        setFreq (freq);
        reset();
    }
    void reset() { splitLP.reset(); detectHP.reset(); smoothGr = 0.0f; grDb = 0.0f; }

    void setFreq (float f)
    {
        freq = f;
        splitLP.set (makeBiquad (FilterType::LowPass, sr, f * 0.85, 0.7071));
        detectHP.set (makeBiquad (FilterType::HighPass, sr, f, 0.7071));
    }

    inline void process (float& l, float& r)
    {
        if (amount <= 0.001f) { grDb = 0.0f; return; }

        const float mono = 0.5f * (l + r);
        const float hi = envHigh.process (detectHP.process (mono, 0));
        const float full = envFull.process (mono);

        // Las eses tienen tanta energía arriba como en total; las vocales, mucha menos.
        // Solo se calcula el logaritmo cuando hay señal (> -55 dB); log/exp por polinomio (Basics.h).
        const float thresh = -4.0f - 10.0f * amount;        // de -4 a -14 dB
        const float maxRed = 4.0f + 10.0f * amount;         // de 4 a 14 dB
        float target = 0.0f;
        if (full > 0.0017782794f)                           // -55 dB
        {
            const float relDb = 6.0205999f * fastLog2 (std::max (hi, 1.0e-9f) / full);
            if (relDb > thresh)
                target = std::min ((relDb - thresh) * (1.0f + 2.0f * amount), maxRed);
        }

        const float c = target > smoothGr ? grAtt : grRel;
        smoothGr = target + c * (smoothGr - target);
        grDb = smoothGr;

        const float g = fastDbToGain (-smoothGr);
        const float lowL = splitLP.process (l, 0);
        const float lowR = splitLP.process (r, 1);
        l = lowL + g * (l - lowL);
        r = lowR + g * (r - lowR);
    }
};

//==============================================================================
// Puerta / expansor con histéresis y hold
struct Gate
{
    double sr = 48000.0;
    EnvelopeFollower env;
    float gain = 1.0f, attC = 0.0f, relC = 0.0f, thresholdDb = -50.0f, rangeDb = -30.0f;
    int holdSamples = 0, holdCounter = 0;
    bool open = true;
    // umbrales en lineal (se recalculan solo si cambian): sin logaritmos por muestra
    float cachedThrDb = 1.0e9f, cachedRangeDb = 1.0e9f, thrOpen = 0.0f, thrClose = 0.0f, rangeLin = 1.0f;

    void prepare (double s)
    {
        sr = s;
        cachedThrDb = cachedRangeDb = 1.0e9f;
        env.prepare (sr, 0.3, 60.0);
        attC = timeCoef (sr, 1.0);
        relC = timeCoef (sr, 120.0);
        holdSamples = (int) (0.04 * sr);
        reset();
    }
    void reset() { gain = 1.0f; open = true; holdCounter = 0; env.env = 0.0f; }

    inline float process (float detector)
    {
        if (thresholdDb != cachedThrDb) { cachedThrDb = thresholdDb; thrOpen = dbToGain (thresholdDb); thrClose = dbToGain (thresholdDb - 4.0f); }
        if (rangeDb != cachedRangeDb)   { cachedRangeDb = rangeDb; rangeLin = dbToGain (rangeDb); }
        const float lvl = env.process (detector);
        if (lvl > thrOpen) { open = true; holdCounter = holdSamples; }
        else if (lvl < thrClose)
        {
            if (holdCounter > 0) --holdCounter;
            else open = false;
        }
        const float target = open ? 1.0f : rangeLin;
        const float c = target > gain ? attC : relC;
        gain = target + c * (gain - target);
        return gain;
    }
};

//==============================================================================
// Limitador con lookahead: mínimo deslizante + media móvil + release.
// Nunca supera el techo (con recorte final de seguridad).
struct Limiter
{
    double sr = 48000.0;
    int L = 64;                       // ventana de lookahead
    DelayLine dl[2];
    std::vector<float> minVal; std::vector<long long> minIdx;   // cola monótona
    int qHead = 0, qTail = 0, qCap = 0;
    std::vector<float> avgBuf; int avgPos = 0; double avgSum = 0.0;
    long long n = 0;
    float released = 1.0f, relCoef = 0.0f, ceiling = 0.891f;
    float grDb = 0.0f;

    int getLatency() const { return L - 1; }

    void prepare (double s)
    {
        sr = s;
        L = std::max (8, (int) std::round (0.0015 * sr));
        dl[0].prepare (L + 8); dl[1].prepare (L + 8);
        qCap = L + 4;
        minVal.assign ((size_t) qCap, 1.0f); minIdx.assign ((size_t) qCap, 0LL);
        avgBuf.assign ((size_t) L, 1.0f);
        relCoef = timeCoef (sr, 80.0);
        reset();
    }
    void reset()
    {
        dl[0].reset(); dl[1].reset();
        qHead = qTail = 0; n = 0;
        std::fill (avgBuf.begin(), avgBuf.end(), 1.0f);
        avgSum = (double) L; avgPos = 0; released = 1.0f; grDb = 0.0f;
    }

    inline void process (float& l, float& r, bool enabled)
    {
        const float peak = std::max (std::fabs (l), std::fabs (r));
        const float req = (enabled && peak > ceiling) ? ceiling / peak : 1.0f;

        // mínimo de la ventana [n-L+1, n]
        while (qTail != qHead && minVal[(size_t) ((qTail - 1 + qCap) % qCap)] >= req)
            qTail = (qTail - 1 + qCap) % qCap;
        minVal[(size_t) qTail] = req; minIdx[(size_t) qTail] = n;
        qTail = (qTail + 1) % qCap;
        const long long oldest = n - L + 1;
        while (qHead != qTail && minIdx[(size_t) qHead] < oldest)
            qHead = (qHead + 1) % qCap;
        const float held = minVal[(size_t) qHead];

        // media móvil de L muestras
        avgSum += (double) held - (double) avgBuf[(size_t) avgPos];
        avgBuf[(size_t) avgPos] = held;
        avgPos = (avgPos + 1) % L;
        const float avg = (float) (avgSum / (double) L);

        released = avg < released ? avg : avg + relCoef * (released - avg);
        ++n;

        dl[0].push (l); dl[1].push (r);
        // readInt(1) es la muestra recién escrita, así que readInt(L) = retardo de L-1 muestras
        l = dl[0].readInt (L);
        r = dl[1].readInt (L);

        l *= released; r *= released;
        if (enabled)
        {
            l = std::clamp (l, -ceiling, ceiling);
            r = std::clamp (r, -ceiling, ceiling);
        }
        grDb = -fastGainToDb (released);
    }
};
} // namespace c33

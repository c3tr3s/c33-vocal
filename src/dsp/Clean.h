// C33 Vocal — módulo CLEAN: nivelador automático y bandas dinámicas (sala, aspereza, presencia, aire)
#pragma once
#include "Basics.h"

namespace c33
{
//==============================================================================
// Nivelador: lleva el nivel medio de la voz hacia -18 dBFS antes de comprimir (como Auto-Level de Nectar).
// Solo se ajusta cuando hay voz; en los silencios mantiene la última ganancia.
class AutoLeveler
{
public:
    void prepare (double sr)
    {
        msCoef = timeCoef (sr, 250.0);
        gainCoef = timeCoef (sr, 120.0);
        reset();
    }
    void reset() { ms = 0.0f; gainDb = 0.0f; smoothDb = 0.0f; tick = 0; }

    // El nivel (250 ms) cambia muy despacio: el logaritmo del objetivo se calcula solo cada 16 muestras
    // y la comparación con el umbral de voz (-50 dB) se hace en lineal. El suavizado sigue siendo por muestra.
    float process (float l, float r, float amount)
    {
        const float x = 0.5f * (l * l + r * r);
        ms = x + msCoef * (ms - x);
        if ((tick++ & 15) == 0 && ms > kVoiceMs)
            gainDb = std::clamp (-18.0f - 10.0f * std::log10 (ms + 1.0e-12f), -12.0f, 12.0f);
        const float target = gainDb * clamp01 (amount);
        smoothDb = target + gainCoef * (smoothDb - target);
        return fastDbToGain (smoothDb);
    }
    float getGainDb() const { return smoothDb; }

private:
    static constexpr float kVoiceMs = 1.0e-5f - 1.0e-12f;   // -50 dB de potencia media
    float ms = 0.0f, msCoef = 0.0f, gainCoef = 0.0f, gainDb = 0.0f, smoothDb = 0.0f;
    unsigned tick = 0;
};

//==============================================================================
// Banda dinámica: atenúa una zona solo cuando sobresale respecto al resto de la voz.
// Detección relativa (banda vs total), así no depende del volumen de grabación.
// y = x + (g - 1) · bandpass(x)  → un "peak" con ganancia g que cambia muestra a muestra.
class DynamicBand
{
public:
    void prepare (double sampleRate, double hz, double q, float baseThresholdDb)
    {
        sr = sampleRate;
        bp.set (makeBiquad (FilterType::BandPass, sr, hz, q));
        det.set (makeBiquad (FilterType::BandPass, sr, hz, q));
        envBand.prepare (sr, 4.0, 90.0);
        envFull.prepare (sr, 4.0, 90.0);
        grAtt = timeCoef (sr, 6.0); grRel = timeCoef (sr, 120.0);
        baseThr = baseThresholdDb;
        reset();
    }
    void reset() { bp.reset(); det.reset(); gr = 0.0f; }

    inline void process (float& l, float& r, float amount)
    {
        const float a = clamp01 (amount);
        const float mono = 0.5f * (l + r);
        const float eb = envBand.process (det.process (mono, 0));
        const float ef = envFull.process (mono);
        float target = 0.0f;
        if (a > 0.001f && ef > 1.0e-4f)
        {
            const float rel = 6.0205999f * fastLog2 (std::max (eb, 1.0e-9f) / ef);   // dB(banda) - dB(total)
            const float thr = baseThr - 6.0f * a;
            target = std::min (std::max (0.0f, (rel - thr) * (0.6f + 0.8f * a)), 3.0f + 9.0f * a);
        }
        const float c = target > gr ? grAtt : grRel;
        gr = target + c * (gr - target);
        const float g = fastDbToGain (-gr) - 1.0f;
        l += g * bp.process (l, 0);
        r += g * bp.process (r, 1);
    }
    float getReductionDb() const { return gr; }

private:
    double sr = 48000.0;
    Biquad bp, det;
    EnvelopeFollower envBand, envFull;
    float gr = 0.0f, grAtt = 0.0f, grRel = 0.0f, baseThr = -6.0f;
};

//==============================================================================
// Presencia y aire que solo suben cuando hay voz: no levantan el ruido de fondo en los silencios
class VoiceGatedBoost
{
public:
    void prepare (double sr)
    {
        pres.set (makeBiquad (FilterType::BandPass, sr, 3500.0, 0.9));
        air.set (makeBiquad (FilterType::HighPass, sr, 12000.0, 0.6));
        env.prepare (sr, 8.0, 180.0);
        reset();
    }
    void reset() { pres.reset(); air.reset(); }

    inline void process (float& l, float& r, float presDb, float airDb)
    {
        const float ev = env.process (0.5f * (l + r));
        // 0 en silencio (< -48 dB), 1 con voz (> -30 dB); por debajo de -48 dB no hace falta el logaritmo
        const float voice = ev > 0.0039810717f ? clamp01 ((fastGainToDb (ev) + 48.0f) / 18.0f) : 0.0f;
        if (presDb > 0.01f)
        {
            const float g = fastDbToGain (presDb * voice) - 1.0f;
            l += g * pres.process (l, 0); r += g * pres.process (r, 1);
        }
        if (airDb > 0.01f)
        {
            const float g = fastDbToGain (airDb * voice) - 1.0f;
            l += g * air.process (l, 0); r += g * air.process (r, 1);
        }
    }

private:
    Biquad pres, air;
    EnvelopeFollower env;
};
} // namespace c33

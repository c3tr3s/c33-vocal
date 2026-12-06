// C33 Vocal — doblador de coros con cambio de formantes (sin dependencias de JUCE)
// Motor: Signalsmith Stretch (MIT) -> https://github.com/Signalsmith-Audio/signalsmith-stretch
// Necesita ademas signalsmith-linear (MIT) para la STFT/FFT. Rutas de include (no se copian al repo):
//   <deps>/signalsmith-stretch/include   y   <deps>/linear/include
#pragma once
#include "Basics.h"
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace c33
{
struct DoublerSettings
{
    float formantSemitones = 0;    // -12..+12, mueve formantes manteniendo el tono
    float detuneCents = 8;         // 0..25: voz izquierda +detune, derecha -detune
    int   octave = 0;              // 0 mismo tono, 1 = una octava abajo, 2 = una octava arriba (ambas voces)
    float lowCutHz = 150, highCutHz = 9000;   // filtros solo sobre las voces dobladas
    float delayMs = 15;            // retardo extra de los dobles respecto a la voz seca, 0..40
};

class BackingDoubler
{
public:
    static constexpr float kMaxDelayMs = 40.0f;

    // TODA la reserva de memoria ocurre aqui (y en el constructor de Stretch dentro de configure()).
    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        maxBlock = std::max (maxBlockSize, 1);

        // Bloque/intervalo de la STFT. Compromiso calidad/latencia:
        //  - bloque ~ 46 ms (presetDefault usa 120 ms, presetCheaper 100 ms): con f0 de voz masculina
        //    de ~100 Hz caben ~4.6 periodos en la ventana, suficiente para que los picos armonicos
        //    se resuelvan y el desplazamiento no suene a "robot". Por debajo de ~35 ms se pierden
        //    graves (octava abajo) y la estimacion de formantes se vuelve inestable.
        //  - intervalo = bloque/4 (como los presets): solape del 75 %, bueno para coros densos.
        //  - Es un doblador: el desfase/flanging leve de la STFT corta suma al efecto "gordo".
        //  - splitComputation = false: el reparto de carga anade un intervalo extra de latencia.
        blockSamples    = std::max (256, (int) std::lround (sampleRate * 0.046));
        intervalSamples = std::max (64,  blockSamples / 4);
        for (int v = 0; v < 2; ++v)
        {
            stretch[v] = std::make_unique<Stretch> (12345L + v);
            stretch[v]->configure (1, blockSamples, intervalSamples, false);
        }
        latency = stretch[0]->inputLatency() + stretch[0]->outputLatency();

        // trozos internos: un intervalo (los parametros se actualizan una vez por trozo)
        chunk = std::min (intervalSamples, std::max (maxBlock, 1));
        chunk = std::max (chunk, 1);
        inBuf.assign ((size_t) chunk, 0.0f);
        outBuf[0].assign ((size_t) chunk, 0.0f);
        outBuf[1].assign ((size_t) chunk, 0.0f);

        for (auto& d : delay) d.prepare ((int) std::ceil (sampleRate * (kMaxDelayMs + 5.0) * 0.001) + 8);
        reset();
    }

    void reset()
    {
        for (auto& s : stretch) if (s) s->reset();
        for (auto& d : delay) d.reset();
        for (auto& f : hp) f.reset();
        for (auto& f : lp) f.reset();
        smFormant = {}; smDetune = {}; smDelay = {}; smLow = {}; smHigh = {};
        curDelay = 0.0f;
        lastLow = lastHigh = -1.0f;
        lastTransL = lastTransR = lastFormant = 1.0e9f;
    }

    // Latencia (muestras) de la ruta doblada ANTES del retardo extra delayMs.
    int getLatencySamples() const { return latency; }

    // entrada mono -> salida estereo solo "wet" (dobles, sin seco)
    void process (const float* monoIn, float* wetL, float* wetR, int n, const DoublerSettings& s)
    {
        int pos = 0;
        while (pos < n)
        {
            const int m = std::min (chunk, n - pos);
            processChunk (monoIn + pos, wetL + pos, wetR + pos, m, s);
            pos += m;
        }
    }

private:
    using Stretch = signalsmith::stretch::SignalsmithStretch<float>;

    void processChunk (const float* in, float* outL, float* outR, int m, const DoublerSettings& s)
    {
        // --- parametros suavizados por trozo (evita saltos de tono/formante) ---
        const float formant = smFormant.next (std::clamp (s.formantSemitones, -12.0f, 12.0f), m, sr, 60.0);
        const float detune  = smDetune.next  (std::clamp (s.detuneCents, 0.0f, 25.0f), m, sr, 60.0);
        const float delayT  = smDelay.next   (std::clamp (s.delayMs, 0.0f, kMaxDelayMs), m, sr, 40.0);
        const float lowHz   = smLow.next  (std::clamp (s.lowCutHz, 20.0f, 2000.0f), m, sr, 30.0);
        const float highHz  = smHigh.next (std::clamp (s.highCutHz, 1000.0f, 20000.0f), m, sr, 30.0);

        const float octShift = s.octave == 1 ? -12.0f : (s.octave == 2 ? 12.0f : 0.0f);
        const float semiL = octShift + detune * 0.01f;
        const float semiR = octShift - detune * 0.01f;

        // compensatePitch = true: los formantes se quedan donde estaban pese al cambio de tono;
        // formantSemitones se aplica encima de eso.
        if (std::fabs (semiL - lastTransL) > 1.0e-4f || std::fabs (formant - lastFormant) > 1.0e-4f
            || std::fabs (semiR - lastTransR) > 1.0e-4f)
        {
            stretch[0]->setTransposeSemitones (semiL);
            stretch[1]->setTransposeSemitones (semiR);
            for (auto& st : stretch) st->setFormantSemitones (formant, true);
            lastTransL = semiL; lastTransR = semiR; lastFormant = formant;
        }
        if (std::fabs (lowHz - lastLow) > 0.01f)   { const auto c = makeBiquad (FilterType::HighPass, sr, lowHz, 0.7071);  hp[0].set (c); hp[1].set (c); lastLow = lowHz; }
        if (std::fabs (highHz - lastHigh) > 0.01f) { const auto c = makeBiquad (FilterType::LowPass,  sr, highHz, 0.7071); lp[0].set (c); lp[1].set (c); lastHigh = highHz; }

        // --- Stretch: una voz por instancia, entrada = salida (tiempo real) ---
        std::copy (in, in + m, inBuf.begin());
        float* inPtr[1]  = { inBuf.data() };
        for (int v = 0; v < 2; ++v)
        {
            float* outPtr[1] = { outBuf[v].data() };
            stretch[v]->process (inPtr, m, outPtr, m);
        }

        // --- filtros + retardo extra (rampa lineal por muestra del retardo) ---
        const float targetDelay = (float) (delayT * 0.001 * sr);
        const float dStep = (targetDelay - curDelay) / (float) m;
        float* outs[2] = { outL, outR };
        for (int v = 0; v < 2; ++v)
        {
            float d = curDelay;
            for (int i = 0; i < m; ++i)
            {
                float x = hp[v].process (outBuf[v][(size_t) i], v);
                x = lp[v].process (x, v);
                delay[v].push (x);
                d += dStep;
                outs[v][i] = delay[v].read (d + 1.0f);   // tras push, read(1) = muestra actual (retardo 0)
            }
        }
        curDelay = targetDelay;
    }

    double sr = 48000.0;
    int maxBlock = 512, blockSamples = 2048, intervalSamples = 512, chunk = 512, latency = 0;
    std::unique_ptr<Stretch> stretch[2];
    std::vector<float> inBuf, outBuf[2];
    DelayLine delay[2];
    Biquad hp[2], lp[2];   // un Biquad por voz (cada uno usa su canal de estado v)
    BlockSmoother smFormant, smDetune, smDelay, smLow, smHigh;
    float curDelay = 0.0f, lastLow = -1.0f, lastHigh = -1.0f;
    float lastTransL = 1.0e9f, lastTransR = 1.0e9f, lastFormant = 1.0e9f;
};
} // namespace c33

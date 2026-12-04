// C33 Vocal — la cadena completa
// Entrada → Preamp (Tube) → Corte de graves → Puerta → EQ de color (10 bandas + Iron)
// → Compresor (+ paralelo) → De-esser → Tape → Color FX → Ancho estéreo → Auto nivel
// → [Pre-reverb con lookahead] → envíos de Reverb, Delay y Throw → Mono → Limitador → Salida
#pragma once
#include "Basics.h"
#include "Dynamics.h"
#include "Space.h"
#include "Mapping.h"
#include "Color.h"
#include "Convolver.h"
#include "Throw.h"

namespace c33
{
struct Params
{
    bool preOn = true, eqOn = true, dynOn = true;   // encendido por módulo
    // PREAMP
    float inputDb = 0.0f, tube = 0.0f;
    // EQ DE COLOR
    int hpf = 2;                                                        // 0 off, 60, 80, 100, 120, 150
    std::array<float, map::colorBands> eq {};                           // dB por banda (31 Hz ... 16 kHz)
    float iron = 0.0f;
    // DYN
    float comp = 0.0f; int compMode = 0;                                // 0 Clean (RMS), 1 Punch (pico)
    float ratio = 3.0f, attackMs = 10.0f, releaseMs = 120.0f, parallel = 0.0f;
    float deess = 0.0f, deessFreq = 6500.0f, tape = 0.0f;
    bool gateOn = false; float gateThrDb = -50.0f;
    // FLAVOR
    int flavorMode = 0; float flavorDrive = 0.3f, flavorMix = 0.0f;     // 0 Off, 1 Saturación, 2 Teléfono
    float width = 0.0f; bool mono = false;
    bool preRevOn = false; float preRevAmount = 0.4f; int preRevLength = 1; float preRevTone = 0.5f;
    bool throwOn = false; int throwType = 0; float throwAmount = 0.5f, throwSens = 0.5f;
    // SPACE
    bool revOn = false; int revType = 1; float revSend = 0.2f, revSize = 0.5f, revTone = 0.5f, revDuck = 0.4f;
    bool dlyOn = false; int dlyDiv = 0; float dlySend = 0.15f, dlyFb = 0.3f, dlyTone = 0.5f, dlyDuck = 0.5f; bool dlyPing = false;
    // SALIDA
    bool limOn = true; float ceilingDb = -1.0f, outputDb = 0.0f;
    bool autoGain = true;     // iguala el volumen de salida al de entrada para comparar con justicia
};

struct Meters
{
    float inPeak = 0.0f, outPeak = 0.0f, compGr = 0.0f, deessGr = 0.0f, limGr = 0.0f, gateOpen = 1.0f, autoGainDb = 0.0f;
    float parallelGr = 0.0f, preRevPeak = 0.0f, throwPeak = 0.0f; int throwCount = 0; bool phraseActive = false;
};

class VocalChain
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        (void) maxBlock;
        comp.prepare (sr); parComp.prepare (sr); deesser.prepare (sr); gate.prepare (sr); limiter.prepare (sr);
        colorEq.prepare (sr); preRev.prepare (sr); phraseThrow.prepare (sr);
        lookL.prepare (preRev.getLatency() + 8); lookR.prepare (preRev.getLatency() + 8);
        reverb.prepare (sr); delay.prepare (sr); doubler.prepare (sr);
        dc.prepare (sr);
        flavorLevel.prepare (sr);
        duckEnv.prepare (sr, 8.0, 280.0);
        agMeasure = timeCoef (sr, 1200.0);
        agSmooth = timeCoef (sr, 400.0);
        reset();
    }

    void reset()
    {
        for (auto* b : { &hpf1, &hpf2, &tapeLP, &phHP1, &phHP2, &phLP1, &phLP2 }) b->reset();
        comp.reset(); parComp.reset(); deesser.reset(); gate.reset(); limiter.reset();
        colorEq.reset(); preRev.reset(); phraseThrow.reset(); lookL.reset(); lookR.reset();
        reverb.reset(); delay.reset(); doubler.reset();
        tubeSat.reset(); tapeSat.reset(); flavSat.reset();
        for (auto* s : { &sTube, &sTape, &sPar })
            s->initialised = false;
        lastHpf = -1; lastDeessFreq = -1.0f; lastFlavorMode = -1;
        agIn = agOut = 0.0f; agGain = 1.0f; agTarget = 1.0f;
    }

    int getLatencySamples() const { return limiter.getLatency() + (preRevActive ? preRev.getLatency() : 0); }
    int getMaxLatencySamples() const { return limiter.getLatency() + preRev.getLatency(); }
    const Meters& getMeters() const { return meters; }

    void process (float* L, float* R, int n, const Params& p, double bpm)
    {
        if (n <= 0) return;
        updateBlock (p, n, bpm);

        float inPk = 0.0f, outPk = 0.0f, gateMin = 1.0f;
        preRevPk = 0.0f; throwPk = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            const float ig = inGain.next();
            l *= ig; r *= ig;
            const float inL = l, inR = r;
            inPk = std::max (inPk, std::max (std::fabs (l), std::fabs (r)));

            // PREAMP: tube asimétrico (armónicos pares) mezclado en paralelo
            if (p.preOn && tubeAmt > 0.001f)
            {
                const float d = 1.0f + 2.5f * tubeAmt;
                const float bias = 0.18f;
                const float wl = (tubeSat.process (d * l + bias, 0) - std::tanh (bias)) / d;
                const float wr = (tubeSat.process (d * r + bias, 1) - std::tanh (bias)) / d;
                l += tubeAmt * 0.7f * (wl - l);
                r += tubeAmt * 0.7f * (wr - r);
            }
            l = dc.process (l, 0); r = dc.process (r, 1);

            // HPF de 24 dB/oct
            if (p.eqOn && hpfOn) { l = hpf2.process (hpf1.process (l, 0), 0); r = hpf2.process (hpf1.process (r, 1), 1); }

            // Puerta
            if (p.dynOn && p.gateOn)
            {
                const float g = gate.process (std::max (std::fabs (l), std::fabs (r)));
                gateMin = std::min (gateMin, g);
                l *= g; r *= g;
            }

            // EQ de color
            if (p.eqOn) colorEq.process (l, r);

            // Compresor + compresión paralela (estilo Nueva York)
            if (p.dynOn && (compOn || parAmt > 0.001f))
            {
                const float det = std::max (std::fabs (l), std::fabs (r));
                float pl = 0.0f, pr = 0.0f;
                if (parAmt > 0.001f)
                {
                    const float pg = parComp.process (det) * parMakeup;
                    pl = l * pg; pr = r * pg;
                }
                if (compOn)
                {
                    const float g = comp.process (det);
                    l *= g; r *= g;
                }
                l += parAmt * pl; r += parAmt * pr;
            }

            // De-esser
            if (p.dynOn) deesser.process (l, r);

            // Tape: saturación suave + leve pérdida de agudos, en paralelo
            if (p.dynOn && tapeAmt > 0.001f)
            {
                const float d = 1.0f + 2.5f * tapeAmt;
                const float wl = tapeLP.process (tapeSat.process (d * l, 0) / d, 0);
                const float wr = tapeLP.process (tapeSat.process (d * r, 1) / d, 1);
                l += tapeAmt * (wl - l);
                r += tapeAmt * (wr - r);
            }

            // FLAVOR
            if (flavorActive)
            {
                float wl, wr;
                if (flavorMode == 2)
                {
                    wl = phLP2.process (phLP1.process (phHP2.process (phHP1.process (l, 0), 0), 0), 0);
                    wr = phLP2.process (phLP1.process (phHP2.process (phHP1.process (r, 1), 1), 1), 1);
                    wl = flavSat.process (flavDrive * wl, 0);
                    wr = flavSat.process (flavDrive * wr, 1);
                }
                else
                {
                    wl = flavSat.process (flavDrive * l, 0);
                    wr = flavSat.process (flavDrive * r, 1);
                }
                const float g = flavorLevel.gain (0.5f * (l + r), 0.5f * (wl + wr));
                wl *= g; wr *= g;
                l += flavorMixV * (wl - l);
                r += flavorMixV * (wr - r);
            }

            // Ancho estéreo: solo se añade "lado" (L-R) a partir del doblador.
            // En mono el lado desaparece, así que no hay fase ni efecto flanger al sumar.
            {
                float vL, vR;
                doubler.process (0.5f * (l + r), vL, vR);
                const float side = 0.6f * widthV * (vL - vR);
                l += side; r -= side;
            }

            // Auto nivel: compensa lo que la cadena sube o baja respecto a la entrada
            {
                const float im = 0.5f * (inL * inL + inR * inR), om = 0.5f * (l * l + r * r);
                agIn = im + agMeasure * (agIn - im);
                agOut = om + agMeasure * (agOut - om);
                if (p.autoGain)
                {
                    if (agIn > 1.0e-5f && agOut > 1.0e-7f)            // solo cuando hay voz (> -50 dB)
                        agTarget = std::clamp (std::sqrt (agIn / agOut), 0.5f, 2.0f);   // como mucho ±6 dB
                }
                else agTarget = 1.0f;
                agGain = agTarget + agSmooth * (agGain - agTarget);
                l *= agGain; r *= agGain;
            }

            // Pre-reverb: la voz se retrasa (lookahead) y la reverb invertida crece antes de cada frase
            float prL = 0.0f, prR = 0.0f;
            if (preRevActive)
            {
                preRev.process (0.5f * (l + r) * preRevGain, prL, prR);
                lookL.push (l); lookR.push (r);
                l = lookL.readInt (preRev.getLatency() + 1);
                r = lookR.readInt (preRev.getLatency() + 1);
                preRevPk = std::max (preRevPk, std::max (std::fabs (prL), std::fabs (prR)));
            }

            // Envíos con ducking (la voz seca baja los efectos mientras suena)
            const float dryMono = 0.5f * (l + r);
            const float envDb = gainToDb (duckEnv.process (dryMono));
            const float duckAmount = clamp01 ((envDb + 45.0f) / 30.0f);

            if (revActive)
            {
                float rl, rr;
                reverb.process (dryMono * revGain, rl, rr);
                const float dg = dbToGain (-15.0f * revDuckV * duckAmount);
                l += rl * dg; r += rr * dg;
            }
            if (dlyActive)
            {
                float dlL, dlR;
                delay.process (dryMono * dlyGain, dlL, dlR);
                const float dg = dbToGain (-18.0f * dlyDuckV * duckAmount);
                l += dlL * dg; r += dlR * dg;
            }

            if (throwActive)
            {
                float tl, tr;
                phraseThrow.process (dryMono, tl, tr);
                l += tl; r += tr;
                throwPk = std::max (throwPk, std::max (std::fabs (tl), std::fabs (tr)));
            }
            l += prL; r += prR;

            if (p.mono) { const float m = 0.5f * (l + r); l = m; r = m; }

            const float og = outGain.next();
            l *= og; r *= og;

            limiter.process (l, r, p.limOn);

            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; reset(); }
            L[i] = l; R[i] = r;
            outPk = std::max (outPk, std::max (std::fabs (l), std::fabs (r)));
        }

        meters.inPeak = inPk; meters.outPeak = outPk;
        meters.compGr = (p.dynOn && compOn) ? comp.grDb : 0.0f;
        meters.deessGr = p.dynOn ? deesser.grDb : 0.0f;
        meters.limGr = p.limOn ? limiter.grDb : 0.0f;
        meters.gateOpen = (p.dynOn && p.gateOn) ? gateMin : 1.0f;
        meters.autoGainDb = gainToDb (agGain);
        meters.parallelGr = (p.dynOn && parAmt > 0.001f) ? parComp.grDb : 0.0f;
        meters.preRevPeak = preRevPk; meters.throwPeak = throwPk;
        meters.throwCount = phraseThrow.getTriggerCount(); meters.phraseActive = phraseThrow.isPhraseActive();
    }

private:
    void updateBlock (const Params& p, int n, double bpm)
    {
        inGain.setTarget (dbToGain (std::clamp (p.inputDb, -24.0f, 24.0f)), n);
        outGain.setTarget (dbToGain (std::clamp (p.outputDb, -24.0f, 12.0f)), n);
        limiter.ceiling = dbToGain (std::clamp (p.ceilingDb, -12.0f, 0.0f));

        tubeAmt = sTube.next (clamp01 (p.tube), n, sr);
        tapeAmt = sTape.next (clamp01 (p.tape), n, sr);

        // HPF
        hpfOn = p.hpf > 0;
        if (p.hpf != lastHpf)
        {
            const double f = map::hpfHz (p.hpf);
            if (f > 0.0)
            {
                hpf1.set (makeBiquad (FilterType::HighPass, sr, f, 0.5412));
                hpf2.set (makeBiquad (FilterType::HighPass, sr, f, 1.3066));
            }
            lastHpf = p.hpf;
        }

        // EQ de color
        colorEq.update (p.eq, p.iron, n);

        // Compresor principal
        compOn = p.comp > 0.001f;
        comp.thr = map::compThreshold (clamp01 (p.comp));
        comp.ratio = std::clamp (p.ratio, 1.0f, 20.0f);
        comp.rmsMode = p.compMode == 0;
        comp.setTimes (std::clamp (p.attackMs, 0.1f, 100.0f), std::clamp (p.releaseMs, 10.0f, 1000.0f));
        comp.knee = 6.0f;
        comp.makeup = 0.5f * (-comp.thr - 10.0f) * (1.0f - 1.0f / comp.ratio);

        // Compresión paralela: muy aplastada y mezclada por debajo
        parAmt = sPar.next (clamp01 (p.parallel), n, sr);
        parComp.thr = -36.0f; parComp.ratio = 10.0f; parComp.knee = 3.0f; parComp.rmsMode = false;
        parComp.setTimes (1.0f, 90.0f);
        parComp.makeup = 0.0f;
        parMakeup = dbToGain (12.0f);

        // De-esser
        deesser.amount = clamp01 (p.deess);
        if (std::fabs (p.deessFreq - lastDeessFreq) > 1.0f) { deesser.setFreq (std::clamp (p.deessFreq, 3000.0f, 11000.0f)); lastDeessFreq = p.deessFreq; }

        // Puerta
        gate.thresholdDb = std::clamp (p.gateThrDb, -80.0f, -10.0f);

        // Tape LP (más tape = algo más oscuro)
        tapeLP.set (makeBiquad (FilterType::LowPass, sr, 18000.0 - 6000.0 * tapeAmt, 0.7071));

        // FLAVOR
        flavorMode = p.flavorMode;
        flavorMixV = clamp01 (p.flavorMix);
        flavorActive = flavorMode > 0 && flavorMixV > 0.001f;
        flavDrive = flavorMode == 2 ? 1.0f + 8.0f * clamp01 (p.flavorDrive) : 1.0f + 14.0f * clamp01 (p.flavorDrive);
        if (flavorMode != lastFlavorMode)
        {
            phHP1.set (makeBiquad (FilterType::HighPass, sr, 420.0, 0.7071));
            phHP2.set (makeBiquad (FilterType::HighPass, sr, 420.0, 0.7071));
            phLP1.set (makeBiquad (FilterType::LowPass, sr, 3200.0, 0.7071));
            phLP2.set (makeBiquad (FilterType::LowPass, sr, 3200.0, 0.7071));
            lastFlavorMode = flavorMode;
        }
        widthV = clamp01 (p.width);

        // SPACE
        revActive = p.revOn;
        revGain = p.revSend * p.revSend * 1.6f;
        revDuckV = clamp01 (p.revDuck);
        reverb.setParams (p.revType, clamp01 (p.revSize), clamp01 (p.revTone));

        // FX de voz
        preRevActive = p.preRevOn;
        preRevGain = p.preRevAmount * p.preRevAmount * 2.0f;
        preRev.setParams (p.preRevLength, clamp01 (p.preRevTone));
        throwActive = p.throwOn;
        phraseThrow.setParams (p.throwType, p.throwAmount, p.throwSens, bpm, p.dlyDiv, std::max (0.25f, p.dlyFb), clamp01 (p.dlyTone));

        dlyActive = p.dlyOn;
        dlyGain = p.dlySend * p.dlySend * 1.2f;
        dlyDuckV = clamp01 (p.dlyDuck);
        delay.setParams (bpm, p.dlyDiv, p.dlyFb, clamp01 (p.dlyTone), p.dlyPing);
    }

    double sr = 48000.0;
    Biquad hpf1, hpf2, tapeLP, phHP1, phHP2, phLP1, phLP2;
    Compressor comp, parComp; DeEsser deesser; Gate gate; Limiter limiter;
    ColorEq colorEq; PreReverb preRev; PhraseThrow phraseThrow; DelayLine lookL, lookR;
    Reverb reverb; TempoDelay delay; Doubler doubler;
    DcBlocker dc;
    TanhAA tubeSat, tapeSat, flavSat;
    AutoLevel flavorLevel;
    EnvelopeFollower duckEnv;
    GainRamp inGain, outGain;
    BlockSmoother sTube, sTape, sPar;

    int lastHpf = -1, lastFlavorMode = -1, flavorMode = 0;
    float lastDeessFreq = -1.0f;
    bool hpfOn = false, compOn = false, flavorActive = false, revActive = false, dlyActive = false;
    float tubeAmt = 0, tapeAmt = 0, flavDrive = 1, flavorMixV = 0, widthV = 0;
    float revGain = 0, revDuckV = 0, dlyGain = 0, dlyDuckV = 0;
    bool preRevActive = false, throwActive = false;
    float parAmt = 0, parMakeup = 1, preRevGain = 0, preRevPk = 0, throwPk = 0;
    float agIn = 0, agOut = 0, agGain = 1, agTarget = 1, agMeasure = 0, agSmooth = 0;
    Meters meters;
};
} // namespace c33

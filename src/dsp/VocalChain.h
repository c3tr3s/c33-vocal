// C33 Vocal — la cadena completa
// Entrada → Preamp (Tube) → HPF → Puerta → EQ (Lodo, Cuerpo, Presencia) → Compresor
// → De-esser → Tape → Aire → Flavor → Doblador → envíos de Reverb y Delay (con ducking)
// → Mono opcional → Limitador → Salida
#pragma once
#include "Basics.h"
#include "Dynamics.h"
#include "Space.h"
#include "Mapping.h"

namespace c33
{
struct Params
{
    bool preOn = true, eqOn = true, dynOn = true;   // encendido por módulo
    // PREAMP
    float inputDb = 0.0f, tube = 0.0f, air = 0.0f; int airFreq = 1;    // 0: 8k, 1: 12k, 2: 16k
    // EQ
    int hpf = 2;                                                        // 0 off, 60, 80, 100, 120, 150
    float mud = 0.0f, body = 0.0f, presence = 0.0f;                     // body y presence en -1..1
    // DYN
    float comp = 0.0f; int compMode = 0;                                // 0 Clean, 1 Punch
    float deess = 0.0f, deessFreq = 6500.0f, tape = 0.0f;
    bool gateOn = false; float gateThrDb = -50.0f;
    // FLAVOR
    int flavorMode = 0; float flavorDrive = 0.3f, flavorMix = 0.0f;     // 0 Off, 1 Saturación, 2 Teléfono
    float width = 0.0f; bool mono = false;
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
};

class VocalChain
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        (void) maxBlock;
        comp.prepare (sr); deesser.prepare (sr); gate.prepare (sr); limiter.prepare (sr);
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
        for (auto* b : { &hpf1, &hpf2, &mudF, &bodyF, &presF, &airF, &tapeLP, &phHP1, &phHP2, &phLP1, &phLP2 }) b->reset();
        comp.reset(); deesser.reset(); gate.reset(); limiter.reset();
        reverb.reset(); delay.reset(); doubler.reset();
        tubeSat.reset(); tapeSat.reset(); flavSat.reset();
        for (auto* s : { &sMud, &sBody, &sPres, &sAir, &sTube, &sTape })
            s->initialised = false;
        lastHpf = -1; lastAirFreq = -1; lastDeessFreq = -1.0f; lastFlavorMode = -1;
        agIn = agOut = 0.0f; agGain = 1.0f; agTarget = 1.0f;
    }

    int getLatencySamples() const { return limiter.getLatency(); }
    const Meters& getMeters() const { return meters; }

    void process (float* L, float* R, int n, const Params& p, double bpm)
    {
        if (n <= 0) return;
        updateBlock (p, n, bpm);

        float inPk = 0.0f, outPk = 0.0f, gateMin = 1.0f;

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

            // EQ
            if (p.eqOn)
            {
                l = presF.process (bodyF.process (mudF.process (l, 0), 0), 0);
                r = presF.process (bodyF.process (mudF.process (r, 1), 1), 1);
            }

            // Compresor
            if (p.dynOn && compOn)
            {
                const float g = comp.process (std::max (std::fabs (l), std::fabs (r)));
                l *= g; r *= g;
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

            // Aire
            if (p.eqOn) { l = airF.process (l, 0); r = airF.process (r, 1); }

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

            // Doblador / ancho
            const float w = widthV;
            if (w > 0.001f)
            {
                float vL, vR;
                doubler.process (0.5f * (l + r), vL, vR);
                const float norm = 1.0f / (1.0f + 0.3f * w);
                l = (l + 0.75f * w * vL) * norm;
                r = (r + 0.75f * w * vR) * norm;
            }
            else
            {
                float vL, vR; doubler.process (0.5f * (l + r), vL, vR);   // mantiene la línea viva
            }

            // Auto nivel: compensa lo que la cadena sube o baja respecto a la entrada
            {
                const float im = 0.5f * (inL * inL + inR * inR), om = 0.5f * (l * l + r * r);
                agIn = im + agMeasure * (agIn - im);
                agOut = om + agMeasure * (agOut - om);
                if (p.autoGain)
                {
                    if (agIn > 1.0e-5f && agOut > 1.0e-7f)            // solo cuando hay voz (> -50 dB)
                        agTarget = std::clamp (std::sqrt (agIn / agOut), 0.25f, 4.0f);
                }
                else agTarget = 1.0f;
                agGain = agTarget + agSmooth * (agGain - agTarget);
                l *= agGain; r *= agGain;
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

        // EQ (ganancias suavizadas por bloque)
        const float mudDb  = map::mudDb (sMud.next (clamp01 (p.mud), n, sr));
        const float bodyDb = map::bodyDb (sBody.next (std::clamp (p.body, -1.0f, 1.0f), n, sr));
        const float presDb = map::presDb (sPres.next (std::clamp (p.presence, -1.0f, 1.0f), n, sr));
        mudF.set (makeBiquad (FilterType::Peak, sr, map::mudHz, map::mudQ, mudDb));
        bodyF.set (makeBiquad (FilterType::LowShelf, sr, map::bodyHz, map::bodyQ, bodyDb));
        presF.set (makeBiquad (FilterType::Peak, sr, map::presHz, map::presQ, presDb));

        const float airDb = map::airDb (sAir.next (clamp01 (p.air), n, sr));
        airF.set (makeBiquad (FilterType::HighShelf, sr, map::airHz (p.airFreq), map::airQ, airDb));

        // Compresor
        compOn = p.comp > 0.001f;
        const float a = clamp01 (p.comp);
        comp.thr = map::compThreshold (a);
        if (p.compMode == 1) { comp.ratio = 5.0f; comp.rmsMode = false; comp.setTimes (2.0f, 70.0f); }
        else                 { comp.ratio = 3.0f; comp.rmsMode = true;  comp.setTimes (8.0f, 140.0f); }
        comp.knee = 6.0f;
        comp.makeup = 0.55f * (-comp.thr - 10.0f) * (1.0f - 1.0f / comp.ratio);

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

        dlyActive = p.dlyOn;
        dlyGain = p.dlySend * p.dlySend * 1.2f;
        dlyDuckV = clamp01 (p.dlyDuck);
        delay.setParams (bpm, p.dlyDiv, p.dlyFb, clamp01 (p.dlyTone), p.dlyPing);
    }

    double sr = 48000.0;
    Biquad hpf1, hpf2, mudF, bodyF, presF, airF, tapeLP, phHP1, phHP2, phLP1, phLP2;
    Compressor comp; DeEsser deesser; Gate gate; Limiter limiter;
    Reverb reverb; TempoDelay delay; Doubler doubler;
    DcBlocker dc;
    TanhAA tubeSat, tapeSat, flavSat;
    AutoLevel flavorLevel;
    EnvelopeFollower duckEnv;
    GainRamp inGain, outGain;
    BlockSmoother sMud, sBody, sPres, sAir, sTube, sTape;

    int lastHpf = -1, lastAirFreq = -1, lastFlavorMode = -1, flavorMode = 0;
    float lastDeessFreq = -1.0f;
    bool hpfOn = false, compOn = false, flavorActive = false, revActive = false, dlyActive = false;
    float tubeAmt = 0, tapeAmt = 0, flavDrive = 1, flavorMixV = 0, widthV = 0;
    float revGain = 0, revDuckV = 0, dlyGain = 0, dlyDuckV = 0;
    float agIn = 0, agOut = 0, agGain = 1, agTarget = 1, agMeasure = 0, agSmooth = 0;
    Meters meters;
};
} // namespace c33

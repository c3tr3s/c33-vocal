// C33 Vocal — la cadena completa
// Entrada → Preamp (Tube) → Corte de graves → Puerta → EQ de color (10 bandas + Iron)
// → Compresor (+ paralelo) → De-esser → Tape → Color FX → Ancho estéreo → Doblador de formantes → Auto nivel
// → envíos de Reverb y Delay (duck tipo sidechain, delay → reverb) → Mono → Limitador → Salida
#pragma once
#include "Basics.h"
#include "Dynamics.h"
#include "Space.h"
#include "Mapping.h"
#include "Color.h"
#include "Clean.h"
#include "Formant.h"

namespace c33
{
struct Params
{
    bool preOn = true, eqOn = true, dynOn = true;   // encendido por módulo
    // PREAMP / CLEAN
    float inputDb = 0.0f, tube = 0.0f;
    float leveler = 0.0f, room = 0.0f, harsh = 0.0f;                   // 0..1
    // EQ DE COLOR
    int hpf = 2;                                                        // 0 off, 60, 80, 100, 120, 150
    std::array<float, map::colorBands> eq {};                           // dB por banda (31 Hz ... 16 kHz)
    float iron = 0.0f;
    float dynPres = 0.0f, dynAir = 0.0f;                                // dB que suben solo con voz
    // DYN
    float comp = 0.0f; int compMode = 0;                                // 0 Clean (RMS), 1 Punch (pico)
    float ratio = 3.0f, attackMs = 10.0f, releaseMs = 120.0f, parallel = 0.0f;
    float opto = 0.0f;                                                  // 2ª etapa tipo opto (glue)
    float deess = 0.0f, deessFreq = 6500.0f, tape = 0.0f;
    bool gateOn = false; float gateThrDb = -50.0f;
    // FLAVOR
    int flavorMode = 0; float flavorDrive = 0.3f, flavorMix = 0.0f;     // 0 Off, 1 Saturación, 2 Teléfono
    float width = 0.0f; bool mono = false;
    // DOBLADOR (formantes, estilo Timbaland / Little AlterBoy)
    bool dblOn = false; float dblFormant = 0.0f, dblDetune = 8.0f; int dblOctave = 0;   // octava: 0 igual, 1 -12, 2 +12
    float dblLowCut = 150.0f, dblHighCut = 9000.0f, dblMix = 0.35f, dblDelayMs = 15.0f;
    // SPACE
    bool revOn = false; int revType = 1; float revSend = 0.2f, revSize = 0.5f, revTone = 0.5f, revDuck = 0.4f;
    float revLowCut = 220.0f, revHighCut = 9000.0f, duckRelease = 300.0f, dlyToRev = 0.0f;
    bool dlyOn = false; int dlyDiv = 0; float dlySend = 0.15f, dlyFb = 0.3f, dlyTone = 0.5f, dlyDuck = 0.5f; bool dlyPing = false;
    // SALIDA
    bool limOn = true; float ceilingDb = -1.0f, outputDb = 0.0f;
    bool autoGain = true;     // iguala el volumen de salida al de entrada para comparar con justicia
};

struct Meters
{
    float inPeak = 0.0f, outPeak = 0.0f, compGr = 0.0f, deessGr = 0.0f, limGr = 0.0f, gateOpen = 1.0f, autoGainDb = 0.0f;
    float parallelGr = 0.0f, duckDb = 0.0f, optoGr = 0.0f, levelerDb = 0.0f, roomGr = 0.0f, harshGr = 0.0f, doublerPeak = 0.0f;
};

class VocalChain
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        (void) maxBlock;
        dbl.prepare (sr, kChunk);
        switchFadeLen = std::max (64, (int) (0.012 * sr));
        dblDryL.prepare (dbl.getLatencySamples() + 8); dblDryR.prepare (dbl.getLatencySamples() + 8);
        for (auto* v : { &sInL, &sInR, &sMono, &sWL, &sWR }) v->assign ((size_t) kChunk, 0.0f);
        comp.prepare (sr); parComp.prepare (sr); deesser.prepare (sr); gate.prepare (sr); limiter.prepare (sr);
        colorEq.prepare (sr); optoComp.prepare (sr); leveler.prepare (sr);
        roomBand.prepare (sr, 250.0, 1.0, -3.0f); harshBand.prepare (sr, 3300.0, 1.4, -10.0f); voiceBoost.prepare (sr);
        reverb.prepare (sr); delay.prepare (sr); widthVoices.prepare (sr);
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
        colorEq.reset(); optoComp.reset(); leveler.reset(); roomBand.reset(); harshBand.reset(); voiceBoost.reset();
        dbl.reset(); dblDryL.reset(); dblDryR.reset(); dblMixRamp = {};
        reverb.reset(); delay.reset(); widthVoices.reset();
        tubeSat.reset(); tapeSat.reset(); flavSat.reset();
        for (auto* s : { &sTube, &sTape, &sPar })
            s->initialised = false;
        lastHpf = -1; lastDeessFreq = -1.0f; lastFlavorMode = -1; lastDuckRel = -1.0f;
        agIn = agOut = 0.0f; agGain = 1.0f; agTarget = 1.0f;
    }

    int getLatencySamples() const { return limiter.getLatency() + (dblActive ? dbl.getLatencySamples() : 0); }
    int getMaxLatencySamples() const { return limiter.getLatency() + dbl.getLatencySamples(); }
    const Meters& getMeters() const { return meters; }

    void process (float* L, float* R, int n, const Params& p, double bpm)
    {
        if (n <= 0) return;
        inPk = 0.0f; outPk = 0.0f; gateMin = 1.0f; dblPk = 0.0f;
        for (int start = 0; start < n; start += kChunk)
            processChunk (L + start, R + start, std::min (kChunk, n - start), p, bpm);

        meters.inPeak = inPk; meters.outPeak = outPk;
        meters.doublerPeak = dblPk;
        meters.compGr = (p.dynOn && compOn) ? comp.grDb : 0.0f;
        meters.deessGr = p.dynOn ? deesser.grDb : 0.0f;
        meters.limGr = p.limOn ? limiter.grDb : 0.0f;
        meters.gateOpen = (p.dynOn && p.gateOn) ? gateMin : 1.0f;
        meters.autoGainDb = gainToDb (agGain);
        meters.parallelGr = (p.dynOn && parAmt > 0.001f) ? parComp.grDb : 0.0f;
        meters.duckDb = 24.0f * revDuckV * duckNow;
        meters.optoGr = (p.dynOn && optoOn) ? optoComp.grDb : 0.0f;
        meters.levelerDb = (p.preOn && p.leveler > 0.001f) ? leveler.getGainDb() : 0.0f;
        meters.roomGr = (p.preOn && p.room > 0.001f) ? roomBand.getReductionDb() : 0.0f;
        meters.harshGr = (p.preOn && p.harsh > 0.001f) ? harshBand.getReductionDb() : 0.0f;
    }

private:
    void processChunk (float* L, float* R, int n, const Params& p, double bpm)
    {
        updateBlock (p, n, bpm);

        // ---- Pasada 1: de la entrada al ancho estéreo (muestra a muestra) ----
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            const float ig = inGain.next();
            l *= ig; r *= ig;
            const float inL = l, inR = r;

            // CLEAN: nivelador automático hacia -18 dBFS
            if (p.preOn && p.leveler > 0.001f)
            {
                const float lg = leveler.process (l, r, p.leveler);
                l *= lg; r *= lg;
            }
            inPk = std::max (inPk, std::max (std::fabs (l), std::fabs (r)));

            // PREAMP: tube asimétrico (armónicos pares) mezclado en paralelo
            if (p.preOn && tubeAmt > 0.001f)
            {
                const float d = 1.0f + 2.5f * tubeAmt;
                const float wl = (tubeSat.process (d * l + kTubeBias, 0) - kTubeBiasTanh) / d;
                const float wr = (tubeSat.process (d * r + kTubeBias, 1) - kTubeBiasTanh) / d;
                l += tubeAmt * 0.7f * (wl - l);
                r += tubeAmt * 0.7f * (wr - r);
            }
            l = dc.process (l, 0); r = dc.process (r, 1);

            // HPF de 24 dB/oct
            if (p.eqOn && hpfOn) { l = hpf2.process (hpf1.process (l, 0), 0); r = hpf2.process (hpf1.process (r, 1), 1); }

            // CLEAN: sala (180-350 Hz) y aspereza (2.5-4.2 kHz) dinámicas
            if (p.preOn)
            {
                if (p.room > 0.001f)  roomBand.process (l, r, p.room);
                if (p.harsh > 0.001f) harshBand.process (l, r, p.harsh);
            }

            // Puerta
            if (p.dynOn && p.gateOn)
            {
                const float g = gate.process (std::max (std::fabs (l), std::fabs (r)));
                gateMin = std::min (gateMin, g);
                l *= g; r *= g;
            }

            // EQ de color
            if (p.eqOn)
            {
                colorEq.process (l, r);
                voiceBoost.process (l, r, std::clamp (p.dynPres, 0.0f, 8.0f), std::clamp (p.dynAir, 0.0f, 10.0f));
            }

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
            // Opto: segunda etapa suave que "pega" la voz
            if (p.dynOn && optoOn)
            {
                const float g = optoComp.process (std::max (std::fabs (l), std::fabs (r)));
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
            if (widthV > 0.0f)
            {
                float vL, vR;
                widthVoices.process (0.5f * (l + r), vL, vR);
                const float side = 0.6f * widthV * (vL - vR);
                l += side; r -= side;
            }
            else
                widthVoices.push (0.5f * (l + r));
            L[i] = l; R[i] = r;
            sInL[(size_t) i] = inL; sInR[(size_t) i] = inR;
        }

        // ---- Doblador de formantes (por bloques) ----
        // La voz seca se retrasa la latencia del motor (D) para quedar alineada con los dobles;
        // los dobles llevan además su "Retardo" (delayMs). La línea seca se alimenta siempre, y al
        // encender/apagar se hace un fundido corto para tapar el salto de latencia.
        if (p.dblOn != dblActive) switchFade = 0;
        dblActive = p.dblOn;
        dblMixRamp.setTarget (p.dblOn ? clamp01 (p.dblMix) : 0.0f, n);
        if (p.dblOn)
        {
            DoublerSettings ds;
            ds.formantSemitones = std::clamp (p.dblFormant, -12.0f, 12.0f);
            ds.detuneCents = std::clamp (p.dblDetune, 0.0f, 25.0f);
            ds.octave = std::clamp (p.dblOctave, 0, 2);
            ds.lowCutHz = std::clamp (p.dblLowCut, 40.0f, 1500.0f);
            ds.highCutHz = std::clamp (p.dblHighCut, 1500.0f, 20000.0f);
            ds.delayMs = std::clamp (p.dblDelayMs, 0.0f, 40.0f);
            for (int i = 0; i < n; ++i) sMono[(size_t) i] = 0.5f * (L[i] + R[i]);
            dbl.process (sMono.data(), sWL.data(), sWR.data(), n, ds);
            const int D = dbl.getLatencySamples();
            for (int i = 0; i < n; ++i)
            {
                dblDryL.push (L[i]); dblDryR.push (R[i]);
                const float m = dblMixRamp.next();
                const float wl = m * sWL[(size_t) i], wr = m * sWR[(size_t) i];
                dblPk = std::max (dblPk, std::max (std::fabs (wl), std::fabs (wr)));
                L[i] = dblDryL.readInt (D + 1) + wl;
                R[i] = dblDryR.readInt (D + 1) + wr;
            }
        }
        else
        {
            for (int i = 0; i < n; ++i) { dblDryL.push (L[i]); dblDryR.push (R[i]); }
        }
        if (switchFade < switchFadeLen)
            for (int i = 0; i < n && switchFade < switchFadeLen; ++i, ++switchFade)
            {
                const float g = (float) switchFade / (float) switchFadeLen;
                L[i] *= g; R[i] *= g;
            }

        // ---- Pasada 2: auto nivel, envíos, salida ----
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            const float inL = sInL[(size_t) i], inR = sInR[(size_t) i];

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

            // Envíos con ducking (la voz seca baja los efectos mientras suena)
            const float dryMono = 0.5f * (l + r);
            // 0 en silencio (< -45 dB), 1 con la voz fuerte (> -20 dB); sin logaritmo por debajo de -45 dB
            const float duckEnvLin = duckEnv.process (dryMono);
            const float duckAmount = duckEnvLin > 0.0056234133f ? clamp01 ((fastGainToDb (duckEnvLin) + 45.0f) / 25.0f) : 0.0f;
            duckNow = duckAmount;
            float dlL = 0.0f, dlR = 0.0f;
            if (dlyActive)
            {
                delay.process (dryMono * dlyGain, dlL, dlR);
                const float dg = fastDbToGain (-18.0f * dlyDuckV * duckAmount);
                dlL *= dg; dlR *= dg;
            }

            if (revActive)
            {
                float rl, rr;
                reverb.process (dryMono * revGain + 0.5f * (dlL + dlR) * dlyToRevV, rl, rr);
                const float dg = fastDbToGain (-24.0f * revDuckV * duckAmount);
                l += rl * dg; r += rr * dg;
            }
            l += dlL; r += dlR;

            if (p.mono) { const float m = 0.5f * (l + r); l = m; r = m; }

            const float og = outGain.next();
            l *= og; r *= og;

            limiter.process (l, r, p.limOn);

            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; reset(); }
            L[i] = l; R[i] = r;
            outPk = std::max (outPk, std::max (std::fabs (l), std::fabs (r)));
        }

    }

    void updateBlock (const Params& p, int n, double bpm)
    {
        inGain.setTarget (dbToGain (std::clamp (p.inputDb, -24.0f, 24.0f)), n);
        outGain.setTarget (dbToGain (std::clamp (p.outputDb, -24.0f, 12.0f)), n);
        limiter.ceiling = dbToGain (std::clamp (p.ceilingDb, -6.0f, 0.0f));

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

        // Opto: 15/150 ms, 2.5:1, RMS
        optoOn = p.opto > 0.001f;
        optoComp.thr = -12.0f - 18.0f * clamp01 (p.opto); optoComp.ratio = 2.5f; optoComp.knee = 8.0f; optoComp.rmsMode = true;
        optoComp.setTimes (15.0f, 150.0f);
        optoComp.makeup = 0.5f * (-optoComp.thr - 12.0f) * (1.0f - 1.0f / 2.5f);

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
        gate.thresholdDb = std::clamp (p.gateThrDb, -80.0f, -20.0f);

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
        revGain = p.revSend * p.revSend * 3.0f;
        revDuckV = clamp01 (p.revDuck);
        reverb.setParams (p.revType, clamp01 (p.revSize), clamp01 (p.revTone), p.revLowCut, p.revHighCut);
        dlyToRevV = clamp01 (p.dlyToRev);
        if (std::fabs (p.duckRelease - lastDuckRel) > 1.0f)
        {
            duckEnv.rel = timeCoef (sr, std::clamp (p.duckRelease, 50.0f, 2000.0f));
            lastDuckRel = p.duckRelease;
        }

        dlyActive = p.dlyOn;
        dlyGain = p.dlySend * p.dlySend * 1.2f;
        dlyDuckV = clamp01 (p.dlyDuck);
        delay.setParams (bpm, p.dlyDiv, p.dlyFb, clamp01 (p.dlyTone), p.dlyPing);
    }

    double sr = 48000.0;
    static constexpr float kTubeBias = 0.18f;
    float kTubeBiasTanh = std::tanh (kTubeBias);   // constante: se calcula una sola vez
    Biquad hpf1, hpf2, tapeLP, phHP1, phHP2, phLP1, phLP2;
    Compressor comp, parComp; DeEsser deesser; Gate gate; Limiter limiter;
    static constexpr int kChunk = 512;
    BackingDoubler dbl; DelayLine dblDryL, dblDryR; GainRamp dblMixRamp;
    std::vector<float> sInL, sInR, sMono, sWL, sWR;
    bool dblActive = false;
    int switchFade = 1 << 30, switchFadeLen = 512;
    float inPk = 0.0f, outPk = 0.0f, gateMin = 1.0f, dblPk = 0.0f;
    ColorEq colorEq; Compressor optoComp; AutoLeveler leveler; DynamicBand roomBand, harshBand; VoiceGatedBoost voiceBoost;
    bool optoOn = false;
    Reverb reverb; TempoDelay delay; WidthVoices widthVoices;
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
    float parAmt = 0, parMakeup = 1, dlyToRevV = 0, lastDuckRel = -1, duckNow = 0;
    float agIn = 0, agOut = 0, agGain = 1, agTarget = 1, agMeasure = 0, agSmooth = 0;
    Meters meters;
};
} // namespace c33

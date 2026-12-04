// C33 Vocal — throw automático: al acabar una frase, la última palabra se manda
// a un delay o a una reverb grande, como cuando se automatiza un envío a mano.
#pragma once
#include "Basics.h"
#include "Space.h"
#include "Mapping.h"

namespace c33
{
class PhraseThrow
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ring.prepare ((int) (2.6 * sr));
        env.prepare (sr, 4.0, 50.0);
        delay.prepare (sr);
        reverb.prepare (sr);
        reverb.setParams (2, 0.75f, 0.45f);
        endGap = (long long) (0.18 * sr);
        minPhrase = (long long) (0.40 * sr);
        wordLen = (long long) (0.30 * sr);
        fade = (long long) (0.012 * sr);
        peakDecay = (float) (6.0 / sr);
        reset();
    }

    void reset()
    {
        ring.reset(); delay.reset(); reverb.reset();
        n = 0; active = false; peakDb = -90.0f; gateStart = gateEnd = -1; count = 0;
    }

    // type: 0 delay, 1 reverb, 2 los dos
    void setParams (int newType, float newAmount, float sensitivity, double bpm, int division, float fb, float tone)
    {
        type = std::clamp (newType, 0, 2);
        amount = clamp01 (newAmount);
        sens = clamp01 (sensitivity);
        // sensibilidad alta = basta un silencio más corto para considerar que la frase acabó
        endGap = (long long) ((0.36 - 0.16 * sens) * sr);
        // tiempo del primer eco: múltiplo del tiempo de delay que deje sitio para detectar el final
        const double base = map::delaySeconds (bpm, division);
        const double minT = (double) wordLen / sr + 0.36 + 0.02;   // cabe el silencio más largo
        double t = base;
        while (t < minT) t += base;
        echoSamples = (long long) std::min (t * sr, 2.4 * sr);
        delay.setTime ((double) echoSamples / sr, fb, tone, true);
    }

    int getTriggerCount() const { return count; }
    bool isPhraseActive() const { return active; }

    inline void process (float dryMono, float& outL, float& outR)
    {
        ring.push (dryMono);
        const float eDb = gainToDb (env.process (dryMono));
        peakDb = std::max (eDb, peakDb - peakDecay);
        const float thr = std::max (-55.0f, peakDb - 20.0f);

        if (eDb > thr)
        {
            if (! active) { active = true; phraseStart = n; }
            lastAbove = n;
        }
        else if (active && n - lastAbove > endGap)
        {
            active = false;
            if (lastAbove - phraseStart > minPhrase)
            {
                // programa la repetición de la última palabra
                gateStart = lastAbove - wordLen + echoSamples;
                gateEnd = lastAbove + echoSamples;
                ++count;
            }
        }

        float g = 0.0f;
        if (n >= gateStart && n <= gateEnd)
        {
            const float a = (float) std::min (n - gateStart, gateEnd - n);
            g = std::min (1.0f, a / (float) fade);
        }
        const float replay = g > 0.0f ? g * ring.readInt ((int) echoSamples + 1) : 0.0f;
        ++n;

        outL = outR = 0.0f;
        if (type == 0 || type == 2)
        {
            float dl, dr;
            delay.process (replay, dl, dr);
            outL += 0.9f * replay + dl;       // primer eco en el centro, luego rebota
            outR += 0.9f * replay + dr;
        }
        if (type == 1 || type == 2)
        {
            float rl, rr;
            reverb.process (replay * 1.4f, rl, rr);
            outL += rl; outR += rr;
        }
        const float a = amount * amount * 1.3f;
        outL *= a; outR *= a;
    }

private:
    double sr = 48000.0;
    DelayLine ring;
    EnvelopeFollower env;
    TempoDelay delay;
    Reverb reverb;
    long long n = 0, phraseStart = 0, lastAbove = 0, gateStart = -1, gateEnd = -1;
    long long endGap = 0, minPhrase = 0, wordLen = 0, fade = 1, echoSamples = 24000;
    bool active = false;
    float peakDb = -90.0f, peakDecay = 0.0f, amount = 0.0f, sens = 0.5f;
    int type = 0, count = 0;
};
} // namespace c33

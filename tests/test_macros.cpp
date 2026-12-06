// Pruebas de las macros (Macros.h): identidad a 0.5, rangos, monotonía y cadena completa.
#include "../src/dsp/Presets.h"
#include "../src/dsp/Macros.h"
#include <cstdio>
#include <random>
#include <functional>

using namespace c33;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("  FALLO: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static float peakOf (const std::vector<float>& x) { float p = 0; for (float v : x) p = std::max (p, std::fabs (v)); return p; }

static std::vector<float> makeVoice (double sr, double seconds)
{
    std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 1.0f);
    const size_t n = (size_t) (sr * seconds);
    std::vector<float> sig (n);
    Biquad f1, f2, f3, sHP;
    f1.set (makeBiquad (FilterType::BandPass, sr, 700, 4)); f2.set (makeBiquad (FilterType::BandPass, sr, 1200, 5));
    f3.set (makeBiquad (FilterType::BandPass, sr, 2600, 6)); sHP.set (makeBiquad (FilterType::HighPass, sr, 5500, 0.7));
    double phase = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        phase += (165.0 + 25.0 * std::sin (2 * kPi * 0.5 * t)) / sr; if (phase >= 1) phase -= 1;
        const float pulse = (float) (phase < 0.4 ? std::sin (kPi * phase / 0.4) : 0.0) - 0.25f;
        const double syl = std::fmod (t, 0.5);
        float env = (float) (syl < 0.32 ? std::sin (kPi * syl / 0.32) : 0.0);
        env *= (float) (0.55 + 0.45 * std::sin (2 * kPi * 0.21 * t));
        float s = (syl > 0.36 && syl < 0.46 && ((int) (t / 0.5)) % 2 == 0) ? sHP.process (nd (rng), 0) * 0.35f : 0.0f;
        sig[i] = 0.9f * env * (f1.process (pulse, 0) + 0.6f * f2.process (pulse, 0) + 0.35f * f3.process (pulse, 0)) + s + 0.0008f * nd (rng);
    }
    const float pk = peakOf (sig);
    for (auto& x : sig) x *= 0.5f / pk;
    return sig;
}

static bool same (const Params& a, const Params& b)
{
    return a.preOn == b.preOn && a.eqOn == b.eqOn && a.dynOn == b.dynOn && a.inputDb == b.inputDb && a.tube == b.tube
        && a.leveler == b.leveler && a.room == b.room && a.harsh == b.harsh && a.hpf == b.hpf && a.eq == b.eq && a.iron == b.iron
        && a.dynPres == b.dynPres && a.dynAir == b.dynAir && a.comp == b.comp && a.compMode == b.compMode && a.ratio == b.ratio
        && a.attackMs == b.attackMs && a.releaseMs == b.releaseMs && a.parallel == b.parallel && a.opto == b.opto
        && a.deess == b.deess && a.deessFreq == b.deessFreq && a.tape == b.tape && a.gateOn == b.gateOn && a.gateThrDb == b.gateThrDb
        && a.flavorMode == b.flavorMode && a.flavorDrive == b.flavorDrive && a.flavorMix == b.flavorMix && a.width == b.width && a.mono == b.mono
        && a.dblOn == b.dblOn && a.dblFormant == b.dblFormant && a.dblDetune == b.dblDetune && a.dblOctave == b.dblOctave
        && a.dblLowCut == b.dblLowCut && a.dblHighCut == b.dblHighCut && a.dblMix == b.dblMix && a.dblDelayMs == b.dblDelayMs
        && a.revOn == b.revOn && a.revType == b.revType && a.revSend == b.revSend && a.revSize == b.revSize && a.revTone == b.revTone
        && a.revDuck == b.revDuck && a.revLowCut == b.revLowCut && a.revHighCut == b.revHighCut && a.duckRelease == b.duckRelease
        && a.dlyToRev == b.dlyToRev && a.dlyOn == b.dlyOn && a.dlyDiv == b.dlyDiv && a.dlySend == b.dlySend && a.dlyFb == b.dlyFb
        && a.dlyTone == b.dlyTone && a.dlyDuck == b.dlyDuck && a.dlyPing == b.dlyPing && a.limOn == b.limOn && a.ceilingDb == b.ceilingDb
        && a.outputDb == b.outputDb && a.autoGain == b.autoGain;
}

// Rangos del procesador (createLayout)
static bool inR (float v, float lo, float hi) { return std::isfinite (v) && v >= lo && v <= hi; }
static bool valid (const Params& p)
{
    bool ok = inR (p.tube, 0, 1) && inR (p.leveler, 0, 1) && inR (p.room, 0, 1) && inR (p.harsh, 0, 1) && inR (p.iron, 0, 1)
        && inR (p.dynPres, 0, 8) && inR (p.dynAir, 0, 10) && inR (p.comp, 0, 1) && inR (p.ratio, 1, 20) && inR (p.attackMs, 0.1f, 100)
        && inR (p.releaseMs, 10, 1000) && inR (p.parallel, 0, 1) && inR (p.opto, 0, 1) && inR (p.deess, 0, 1) && inR (p.tape, 0, 1)
        && inR (p.gateThrDb, -80, -20) && inR (p.dblFormant, -12, 12) && inR (p.dblDetune, 0, 25) && inR (p.dblMix, 0, 1)
        && inR (p.dblLowCut, 40, 1500) && inR (p.dblHighCut, 1500, 20000) && inR (p.dblDelayMs, 0, 40)
        && inR (p.revSend, 0, 1) && inR (p.revSize, 0, 1) && inR (p.revDuck, 0, 1) && inR (p.duckRelease, 50, 2000)
        && inR (p.dlyToRev, 0, 1) && inR (p.dlySend, 0, 1) && inR (p.dlyDuck, 0, 1);
    for (float e : p.eq) ok &= inR (e, -12, 12);
    return ok;
}

using Setter = std::function<void (Macros&, float)>;
struct MacroDef { const char* name; Setter set; };
struct Field { const char* name; std::function<float (const Params&)> get; int dir; };   // +1 sube, -1 baja con la macro

int main()
{
    auto presets = factoryPresets();
    std::vector<MacroDef> defs = {
        { "clean",   [] (Macros& m, float v) { m.clean = v; } },   { "warmth",  [] (Macros& m, float v) { m.warmth = v; } },
        { "punch",   [] (Macros& m, float v) { m.punch = v; } },   { "formant", [] (Macros& m, float v) { m.formant = v; } },
        { "space",   [] (Macros& m, float v) { m.space = v; } },   { "ducking", [] (Macros& m, float v) { m.ducking = v; } } };

    std::vector<std::vector<Field>> fields (6);
    fields[0] = { { "room", [] (auto& p) { return p.room; }, +1 }, { "harsh", [] (auto& p) { return p.harsh; }, +1 },
                  { "deess", [] (auto& p) { return p.deess; }, +1 }, { "leveler", [] (auto& p) { return p.leveler; }, +1 } };
    fields[1] = { { "tube", [] (auto& p) { return p.tube; }, +1 }, { "iron", [] (auto& p) { return p.iron; }, +1 },
                  { "tape", [] (auto& p) { return p.tape; }, +1 }, { "opto", [] (auto& p) { return p.opto; }, +1 },
                  { "eq125", [] (auto& p) { return p.eq[2]; }, +1 }, { "eq250", [] (auto& p) { return p.eq[3]; }, +1 },
                  { "eq4k", [] (auto& p) { return p.eq[7]; }, -1 }, { "eq8k", [] (auto& p) { return p.eq[8]; }, -1 },
                  { "eq16k", [] (auto& p) { return p.eq[9]; }, -1 } };
    fields[2] = { { "comp", [] (auto& p) { return p.comp; }, +1 }, { "ratio", [] (auto& p) { return p.ratio; }, +1 },
                  { "attack", [] (auto& p) { return p.attackMs; }, -1 }, { "release", [] (auto& p) { return p.releaseMs; }, -1 },
                  { "parallel", [] (auto& p) { return p.parallel; }, +1 }, { "dynPres", [] (auto& p) { return p.dynPres; }, +1 } };
    fields[3] = { { "dblMixEff", [] (auto& p) { return p.dblOn ? p.dblMix : 0.0f; }, +1 },
                  { "dblFormant", [] (auto& p) { return p.dblFormant; }, -1 }, { "dblDetune", [] (auto& p) { return p.dblDetune; }, +1 } };
    fields[4] = { { "revSendEff", [] (auto& p) { return p.revOn ? p.revSend : 0.0f; }, +1 },
                  { "dlySendEff", [] (auto& p) { return p.dlyOn ? p.dlySend : 0.0f; }, +1 },
                  { "revSize", [] (auto& p) { return p.revSize; }, +1 }, { "dlyToRev", [] (auto& p) { return p.dlyToRev; }, +1 } };
    fields[5] = { { "revDuck", [] (auto& p) { return p.revDuck; }, +1 }, { "dlyDuck", [] (auto& p) { return p.dlyDuck; }, +1 },
                  { "duckRelease", [] (auto& p) { return p.duckRelease; }, +1 } };

    std::printf ("[1] identidad a 0.5, rangos y monotonia (%zu presets)\n", presets.size());
    for (auto& pr : presets)
    {
        CHECK (valid (pr.p), "%s: preset original fuera de rango", pr.name.c_str());
        CHECK (same (applyMacros (pr.p, Macros {}), pr.p), "%s: macros a 0.5 cambian el preset", pr.name.c_str());
        for (size_t d = 0; d < defs.size(); ++d)
        {
            Macros one; defs[d].set (one, 0.5f);
            CHECK (same (applyMacros (pr.p, one), pr.p), "%s/%s a 0.5 no es identidad", pr.name.c_str(), defs[d].name);
            for (float v : { 0.0f, 1.0f })
            {
                Macros m; defs[d].set (m, v);
                CHECK (valid (applyMacros (pr.p, m)), "%s/%s=%.0f fuera de rango", pr.name.c_str(), defs[d].name, v);
            }
            for (auto& f : fields[d])
            {
                float prev = 0; bool first = true;
                for (int s = 0; s <= 20; ++s)
                {
                    Macros m; defs[d].set (m, 0.05f * (float) s);
                    const float cur = f.get (applyMacros (pr.p, m));
                    if (!first) CHECK (f.dir * (cur - prev) >= -1e-5f, "%s/%s/%s no monotono en %.2f (%.4f -> %.4f)", pr.name.c_str(), defs[d].name, f.name, 0.05f * (float) s, prev, cur);
                    prev = cur; first = false;
                }
            }
        }
        Macros all0 { 0, 0, 0, 0, 0, 0 }, all1 { 1, 1, 1, 1, 1, 1 };
        CHECK (valid (applyMacros (pr.p, all0)) && valid (applyMacros (pr.p, all1)), "%s: todas a 0/1 fuera de rango", pr.name.c_str());
    }

    std::printf ("[2] cadena completa con todas las macros a 0 y a 1\n");
    const double sr = 48000.0;
    const auto voice = makeVoice (sr, 8.0);
    for (auto& pr : presets)
        for (float v : { 0.0f, 1.0f })
        {
            const Params p = applyMacros (pr.p, Macros { v, v, v, v, v, v });
            VocalChain ch; ch.prepare (sr, 512);
            std::vector<float> L = voice, R = voice;
            for (size_t pos = 0; pos < L.size(); pos += 512)
                ch.process (L.data() + pos, R.data() + pos, (int) std::min<size_t> (512, L.size() - pos), p, 140.0);
            bool fin = true; for (size_t i = 0; i < L.size(); ++i) fin &= std::isfinite (L[i]) && std::isfinite (R[i]);
            const float pk = std::max (peakOf (L), peakOf (R));
            CHECK (fin, "%s macros=%.0f: no finito", pr.name.c_str(), v);
            CHECK (pk <= dbToGain (p.ceilingDb) + 1e-4f, "%s macros=%.0f: pico %.4f > techo", pr.name.c_str(), v, pk);
            if (pr.name == "Lead") std::printf ("  Lead macros=%.0f pico %.2f dBFS\n", v, gainToDb (pk));
        }

    std::printf ("[3] tabla Lead (cada macro sola a 0 / 0.5 / 1)\n");
    const Params& lead = presets[0].p;
    for (size_t d = 0; d < defs.size(); ++d)
    {
        std::printf ("  %s\n", defs[d].name);
        for (auto& f : fields[d])
        {
            float x[3]; int k = 0;
            for (float v : { 0.0f, 0.5f, 1.0f }) { Macros m; defs[d].set (m, v); x[k++] = f.get (applyMacros (lead, m)); }
            std::printf ("    %-12s %8.3f %8.3f %8.3f\n", f.name, x[0], x[1], x[2]);
        }
    }

    std::printf (failures ? "FALLOS: %d\n" : "TODO OK\n", failures);
    return failures ? 1 : 0;
}

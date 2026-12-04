// Pruebas offline de la cadena DSP de C33 Vocal (sin JUCE)
#include "../src/dsp/Presets.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <xmmintrin.h>
#include <pmmintrin.h>

using namespace c33;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("  FALLO: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static double rmsDb (const std::vector<float>& x, size_t a = 0, size_t b = 0)
{
    if (b == 0 || b > x.size()) b = x.size();
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10.0 * std::log10 (s / std::max<double> (1.0, (double) (b - a)) + 1e-20);
}
static float peakOf (const std::vector<float>& x) { float p = 0; for (float v : x) p = std::max (p, std::fabs (v)); return p; }

// Voz sintética: pulso glotal + formantes + sílabas + eses periódicas
struct SynthVoice { std::vector<float> sig; std::vector<char> isS; };
static SynthVoice makeVoice (double sr, double seconds, unsigned seed = 1)
{
    std::mt19937 rng (seed); std::normal_distribution<float> nd (0.0f, 1.0f);
    const size_t n = (size_t) (sr * seconds);
    SynthVoice v; v.sig.assign (n, 0.0f); v.isS.assign (n, 0);
    Biquad f1, f2, f3, sHP;
    f1.set (makeBiquad (FilterType::BandPass, sr, 700, 4)); f2.set (makeBiquad (FilterType::BandPass, sr, 1200, 5));
    f3.set (makeBiquad (FilterType::BandPass, sr, 2600, 6)); sHP.set (makeBiquad (FilterType::HighPass, sr, 5500, 0.7));
    double phase = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        const double f0 = 165.0 + 25.0 * std::sin (2 * kPi * 0.5 * t) + 4.0 * std::sin (2 * kPi * 5.5 * t);
        phase += f0 / sr; if (phase >= 1) phase -= 1;
        const float pulse = (float) (phase < 0.4 ? std::sin (kPi * phase / 0.4) : 0.0) - 0.25f;
        const double syl = std::fmod (t, 0.5);                  // sílaba cada 0.5 s
        float env = (float) (syl < 0.32 ? std::sin (kPi * syl / 0.32) : 0.0);
        env *= (float) (0.55 + 0.45 * std::sin (2 * kPi * 0.21 * t));     // frases más fuertes y más flojas
        const bool inS = syl > 0.36 && syl < 0.46 && ((int) (t / 0.5)) % 2 == 0;
        float s = 0.0f;
        if (inS) { s = sHP.process (nd (rng), 0) * 0.35f; v.isS[i] = 1; }
        const float voiced = f1.process (pulse, 0) * 1.0f + f2.process (pulse, 0) * 0.6f + f3.process (pulse, 0) * 0.35f;
        v.sig[i] = 0.9f * env * voiced + s + 0.0008f * nd (rng);  // ruido de fondo ~ -62 dB
    }
    // normaliza a pico -6 dBFS
    const float pk = peakOf (v.sig);
    for (auto& x : v.sig) x *= 0.5f / pk;
    return v;
}

static void run (VocalChain& ch, const Params& p, std::vector<float>& L, std::vector<float>& R, double bpm, int block, bool randomBlocks = false)
{
    std::mt19937 rng (7);
    std::uniform_int_distribution<int> bd (1, block);
    size_t pos = 0;
    while (pos < L.size())
    {
        int n = randomBlocks ? bd (rng) : block;
        n = (int) std::min<size_t> ((size_t) n, L.size() - pos);
        ch.process (L.data() + pos, R.data() + pos, n, p, bpm);
        pos += (size_t) n;
    }
}

int main()
{
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON);
    _MM_SET_DENORMALS_ZERO_MODE (_MM_DENORMALS_ZERO_ON);

    auto presets = factoryPresets();

    // 1. Todos los presets, varias frecuencias y bloques
    std::printf ("[1] Presets: estabilidad, techo y nivel\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto voice = makeVoice (sr, 8.0);
        for (auto& pr : presets)
            for (int rb = 0; rb < 2; ++rb)
            {
                VocalChain ch; ch.prepare (sr, 1024);
                std::vector<float> L = voice.sig, R = voice.sig;
                run (ch, pr.p, L, R, 140.0, rb ? 777 : 512, rb == 1);
                bool finite = true; for (size_t i = 0; i < L.size(); ++i) finite &= std::isfinite (L[i]) && std::isfinite (R[i]);
                const float ceil = dbToGain (pr.p.ceilingDb);
                const float pk = std::max (peakOf (L), peakOf (R));
                const double gain = rmsDb (L) - rmsDb (voice.sig);
                if (rb == 0 && sr == 48000.0)
                    std::printf ("  %-10s pico %.2f dBFS  cambio de nivel %+.1f dB\n", pr.name.c_str(), gainToDb (pk), gain);
                CHECK (finite, "%s @%.0f: valores no finitos", pr.name.c_str(), sr);
                CHECK (pk <= ceil + 1e-4f, "%s @%.0f: pico %.4f supera techo %.4f", pr.name.c_str(), sr, pk, ceil);
                CHECK (gain > -12.0 && gain < 12.0, "%s @%.0f: cambio de nivel raro %.1f dB", pr.name.c_str(), sr, gain);
            }
    }

    const double sr = 48000.0;

    // 2. Limitador con +12 dB de seno
    std::printf ("[2] Limitador\n");
    {
        Params p; p.hpf = 0; p.inputDb = 12.0f; p.ceilingDb = -1.0f;
        VocalChain ch; ch.prepare (sr, 512);
        std::vector<float> L (48000), R (48000);
        for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = 0.9f * (float) std::sin (2 * kPi * 220.0 * (double) i / sr);
        run (ch, p, L, R, 120, 256);
        const float pk = std::max (peakOf (L), peakOf (R));
        std::printf ("  pico con +12 dB de entrada: %.3f dBFS\n", gainToDb (pk));
        CHECK (pk <= dbToGain (-1.0f) + 1e-4f, "el limitador deja pasar %.4f", pk);
        // distorsión: el limitador no debe recortar casi nunca (lo hace la ganancia)
        int clipped = 0; for (float v : L) clipped += std::fabs (v) >= dbToGain (-1.0f) - 1e-6f;
        std::printf ("  muestras tocando el techo: %d de %zu\n", clipped, L.size());
    }

    // 3. De-esser
    std::printf ("[3] De-esser\n");
    {
        auto voice = makeVoice (sr, 6.0, 3);
        auto measure = [&] (float amount, double& sDb, double& vDb)
        {
            Params p; p.hpf = 0; p.deess = amount; p.limOn = false; p.autoGain = false;
            VocalChain ch; ch.prepare (sr, 512);
            std::vector<float> L = voice.sig, R = voice.sig;
            run (ch, p, L, R, 120, 512);
            const int lat = ch.getLatencySamples();
            double sS = 0, sV = 0; size_t nS = 0, nV = 0;
            for (size_t i = 0; i + (size_t) lat < L.size(); ++i)
            {
                const float y = L[i + (size_t) lat];
                if (voice.isS[i]) { sS += y * y; ++nS; } else if (std::fabs (voice.sig[i]) > 0.02f) { sV += y * y; ++nV; }
            }
            sDb = 10 * std::log10 (sS / (double) nS); vDb = 10 * std::log10 (sV / (double) nV);
        };
        double s0, v0, s1, v1;
        measure (0.0f, s0, v0); measure (0.7f, s1, v1);
        std::printf ("  eses: %.1f dB  vocales: %.1f dB\n", s1 - s0, v1 - v0);
        CHECK (s1 - s0 < -3.0, "el de-esser no baja las eses (%.1f dB)", s1 - s0);
        CHECK (std::fabs (v1 - v0) < 1.5, "el de-esser toca demasiado las vocales (%.1f dB)", v1 - v0);
    }

    // 4. Compresor: reduce el rango dinámico
    std::printf ("[4] Compresor\n");
    {
        auto voice = makeVoice (sr, 8.0, 5);
        auto rangeAfter = [&] (float comp, int mode)
        {
            Params p; p.hpf = 0; p.comp = comp; p.compMode = mode; p.limOn = false; p.autoGain = false;
            VocalChain ch; ch.prepare (sr, 512);
            std::vector<float> L = voice.sig, R = voice.sig;
            run (ch, p, L, R, 120, 512);
            // diferencia entre las frases fuertes y flojas (ventanas de 0.25 s)
            std::vector<double> w;
            for (size_t a = 0; a + 12000 < L.size(); a += 12000) { const double d = rmsDb (L, a, a + 12000); if (d > -50) w.push_back (d); }
            std::sort (w.begin(), w.end());
            return w[w.size() * 9 / 10] - w[w.size() / 10];
        };
        const double r0 = rangeAfter (0, 0), rc = rangeAfter (0.7f, 0), rp = rangeAfter (0.7f, 1);
        std::printf ("  rango: sin comp %.1f dB, Clean %.1f dB, Punch %.1f dB\n", r0, rc, rp);
        CHECK (rc < r0 - 1.5 && rp < r0 - 1.5, "el compresor no reduce el rango");
    }

    // 5. Reverb: cola que decae y no explota
    std::printf ("[5] Reverb\n");
    for (int type = 0; type < 3; ++type)
    {
        Params p; p.hpf = 0; p.limOn = false; p.revOn = true; p.revType = type; p.revSend = 1.0f; p.revSize = 1.0f; p.revTone = 1.0f; p.revDuck = 0;
        VocalChain ch; ch.prepare (sr, 512);
        std::vector<float> L ((size_t) (sr * 10), 0.0f), R = L; L[100] = R[100] = 0.5f;
        run (ch, p, L, R, 120, 512);
        const double early = rmsDb (L, 0, (size_t) (sr * 0.5)), late = rmsDb (L, (size_t) (sr * 8), (size_t) (sr * 10));
        std::printf ("  tipo %d: primeros 0.5 s %.1f dB, de 8 a 10 s %.1f dB\n", type, early, late);
        CHECK (late < early - 55.0, "la reverb tipo %d no decae", type);
        CHECK (peakOf (L) < 2.0f, "la reverb tipo %d explota", type);
    }

    // 6. Delay con feedback máximo: estable
    std::printf ("[6] Delay\n");
    {
        Params p; p.hpf = 0; p.limOn = false; p.dlyOn = true; p.dlySend = 1.0f; p.dlyFb = 0.92f; p.dlyPing = true; p.dlyDuck = 0;
        VocalChain ch; ch.prepare (sr, 512);
        auto voice = makeVoice (sr, 2.0);
        std::vector<float> L ((size_t) (sr * 30), 0.0f); std::copy (voice.sig.begin(), voice.sig.end(), L.begin());
        std::vector<float> R = L;
        run (ch, p, L, R, 95, 512);
        const float pk = std::max (peakOf (L), peakOf (R));
        std::printf ("  pico en 30 s con feedback 0.92: %.2f\n", pk);
        CHECK (pk < 3.0f && std::isfinite (pk), "el delay es inestable");
        // ping-pong: el canal derecho debe tener eco
        CHECK (rmsDb (R, (size_t) (sr * 3), (size_t) (sr * 6)) > -60, "ping-pong sin eco en R");
    }

    // 7. Latencia
    std::printf ("[7] Latencia\n");
    {
        Params p; p.hpf = 0;
        VocalChain ch; ch.prepare (sr, 512);
        std::vector<float> L (4096, 0.0f), R = L; L[1000] = R[1000] = 0.5f;
        run (ch, p, L, R, 120, 512);
        size_t idx = 0; for (size_t i = 0; i < L.size(); ++i) if (std::fabs (L[i]) > std::fabs (L[idx])) idx = i;
        std::printf ("  latencia declarada %d, medida %zu\n", ch.getLatencySamples(), idx - 1000);
        CHECK ((int) (idx - 1000) == ch.getLatencySamples(), "latencia mal declarada");
    }

    // 8. Mono
    std::printf ("[8] Mono\n");
    {
        Params p = presets[2].p; p.mono = true;
        VocalChain ch; ch.prepare (sr, 512);
        auto v = makeVoice (sr, 3.0); std::vector<float> L = v.sig, R = v.sig;
        run (ch, p, L, R, 120, 512);
        double d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max (d, (double) std::fabs (L[i] - R[i]));
        CHECK (d < 1e-6, "mono no es mono (%.6f)", d);
        Params q = presets[2].p; VocalChain c2; c2.prepare (sr, 512);
        std::vector<float> L2 = v.sig, R2 = v.sig; run (c2, q, L2, R2, 120, 512);
        double corrNum = 0, a = 0, b = 0; for (size_t i = 0; i < L2.size(); ++i) { corrNum += L2[i] * R2[i]; a += L2[i] * L2[i]; b += R2[i] * R2[i]; }
        std::printf ("  correlación L/R en Coros (ancho 0.9): %.2f\n", corrNum / std::sqrt (a * b));
    }

    // 9. CPU
    std::printf ("[9] CPU\n");
    {
        auto v = makeVoice (sr, 60.0);
        VocalChain ch; ch.prepare (sr, 512);
        std::vector<float> L = v.sig, R = v.sig;
        const auto t0 = std::chrono::steady_clock::now();
        run (ch, presets[3].p, L, R, 140, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  60 s de audio en %.2f s (%.1f %% de un núcleo)\n", secs, 100.0 * secs / 60.0);
        CHECK (secs < 6.0, "demasiada CPU");
    }

    // 10. Silencio después de la voz: termina en silencio
    std::printf ("[10] Cola y silencio\n");
    {
        VocalChain ch; ch.prepare (sr, 512);
        auto v = makeVoice (sr, 2.0);
        std::vector<float> L ((size_t) (sr * 20), 0.0f); std::copy (v.sig.begin(), v.sig.end(), L.begin()); std::vector<float> R = L;
        Params p = presets[0].p;
        run (ch, p, L, R, 140, 512);
        std::printf ("  nivel de 18 a 20 s: %.1f dB\n", rmsDb (L, (size_t) (sr * 18)));
        CHECK (rmsDb (L, (size_t) (sr * 18)) < -80, "la cola no se apaga");
    }


    // 11. EQ de color: la ganancia en el centro de cada banda es la pedida
    std::printf ("[11] EQ de color\n");
    {
        for (int band : { 2, 4, 6, 7 })
        {
            Params p; p.hpf = 0; p.limOn = false; p.autoGain = false; p.eq[(size_t) band] = 6.0f;
            VocalChain ch; ch.prepare (sr, 512);
            const double f = map::colorHz (band);
            std::vector<float> L (48000), R;
            for (size_t i = 0; i < L.size(); ++i) L[i] = 0.1f * (float) std::sin (2 * kPi * f * (double) i / sr);
            R = L; auto in = L;
            run (ch, p, L, R, 120, 512);
            const double g = rmsDb (L, 24000, 48000) - rmsDb (in, 24000, 48000);
            std::printf ("  %6.0f Hz +6 dB -> %+.2f dB\n", f, g);
            CHECK (std::fabs (g - 6.0) < 0.6, "banda %d mal (%.2f dB)", band, g);
        }
    }

    // 12. Pre-reverb: aparece energía ANTES de la frase y la latencia es la declarada
    std::printf ("[12] Pre-reverb\n");
    {
        Params p; p.hpf = 0; p.limOn = false; p.autoGain = false; p.preRevOn = true; p.preRevAmount = 0.8f; p.preRevLength = 2;
        VocalChain ch; ch.prepare (sr, 512);
        auto v = makeVoice (sr, 1.0);
        std::vector<float> L ((size_t) (sr * 5), 0.0f);
        const size_t onset = (size_t) (sr * 2);
        std::copy (v.sig.begin(), v.sig.end(), L.begin() + (long) onset);
        std::vector<float> R = L;
        run (ch, p, L, R, 120, 512);
        const int lat = ch.getLatencySamples();
        const size_t outOnset = onset + (size_t) lat;
        const double before = rmsDb (L, outOnset - (size_t) (0.3 * sr), outOnset - 200);
        const double way = rmsDb (L, outOnset - (size_t) (1.6 * sr), outOnset - (size_t) (1.3 * sr));
        const double voice = rmsDb (L, outOnset, outOnset + (size_t) (0.3 * sr));
        std::printf ("  latencia %d muestras (%.2f s)\n  0.3 s antes de la frase: %.1f dB  | 1.5 s antes: %.1f dB  | voz: %.1f dB\n",
                     lat, lat / sr, before, way, voice);
        CHECK (before > way + 20.0, "la pre-reverb no crece antes de la frase");
        CHECK (before < voice, "la pre-reverb tapa la voz");
        p.preRevOn = false; VocalChain c2; c2.prepare (sr, 512); std::vector<float> a (1024), b (1024); c2.process (a.data(), b.data(), 1024, p, 120);
        CHECK (c2.getLatencySamples() == 71, "latencia sin pre-reverb incorrecta");
    }

    // 13. Throw: se dispara una vez por frase, nunca en mitad
    std::printf ("[13] Throw\n");
    {
        Params p; p.hpf = 0; p.autoGain = false; p.throwOn = true; p.throwType = 2; p.throwAmount = 0.8f;
        VocalChain ch; ch.prepare (sr, 512);
        // 3 frases de 2 s separadas por 1.5 s de silencio
        std::vector<float> L ((size_t) (sr * 12), 0.0f);
        for (int ph = 0; ph < 3; ++ph) { auto v = makeVoice (sr, 2.0, 10 + (unsigned) ph); std::copy (v.sig.begin(), v.sig.end(), L.begin() + (long) (sr * (0.5 + 3.5 * ph))); }
        std::vector<float> R = L, dry = L;
        int counts[3] = {}; size_t pos = 0;
        while (pos < L.size()) { int n = (int) std::min<size_t> (512, L.size() - pos); ch.process (L.data() + pos, R.data() + pos, n, p, 120); pos += (size_t) n;
            for (int k = 0; k < 3; ++k) if (pos > (size_t) (sr * (2.5 + 3.5 * k + 1.0)) && counts[k] == 0) counts[k] = ch.getMeters().throwCount; }
        std::printf ("  disparos tras cada frase: %d, %d, %d\n", counts[0], counts[1], counts[2]);
        CHECK (counts[0] == 1 && counts[1] == 2 && counts[2] == 3, "el throw no se dispara una vez por frase");
        // en el silencio tras la frase hay eco
        const double gapWithThrow = rmsDb (L, (size_t) (sr * 2.8), (size_t) (sr * 3.8));
        std::printf ("  nivel en el hueco tras la 1a frase: %.1f dB\n", gapWithThrow);
        CHECK (gapWithThrow > -50.0, "no se oye el throw");
    }

    // 14. CPU con todo encendido
    std::printf ("[14] CPU con pre-reverb y throw\n");
    {
        auto v = makeVoice (sr, 30.0);
        Params p = presets[3].p; p.preRevOn = true; p.throwOn = true; p.throwType = 2;
        VocalChain ch; ch.prepare (sr, 512);
        std::vector<float> L = v.sig, R = v.sig;
        const auto t0 = std::chrono::steady_clock::now();
        run (ch, p, L, R, 140, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  30 s de audio en %.2f s (%.1f %% de un núcleo)\n", secs, 100.0 * secs / 30.0);
        CHECK (secs < 6.0, "demasiada CPU");
    }

    std::printf (failures == 0 ? "\nTODO OK\n" : "\n%d FALLOS\n", failures);
    return failures == 0 ? 0 : 1;
}

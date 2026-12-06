// Pruebas offline del BackingDoubler (src/dsp/Formant.h)
// g++ -std=c++17 -O2 -I/home/claude/deps/signalsmith-stretch/include -I/home/claude/deps/linear/include \
//     -o build-test/test_formant tests/test_formant.cpp && ./build-test/test_formant
#include "../src/dsp/Formant.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>

// contador de reservas de memoria (para comprobar que process() no reserva)
static long g_allocs = 0;
void* operator new (std::size_t n) { ++g_allocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using namespace c33;
static int g_fail = 0;
static void check (bool ok, const char* what, const char* detail = "")
{
    std::printf ("  [%s] %s %s\n", ok ? "OK" : "FALLO", what, detail);
    if (! ok) ++g_fail;
}

// Voz sintetica: diente de sierra + 3 formantes (bandpass) + envolvente silabica opcional
struct Voice
{
    double sr, f0, phase = 0.0;
    bool syllables;
    Biquad bp[3];
    double t = 0.0;
    Voice (double sr_, double f0_, bool syl) : sr (sr_), f0 (f0_), syllables (syl)
    {
        const double fr[3] = { 700, 1200, 2600 }, q[3] = { 5, 7, 9 };
        for (int i = 0; i < 3; ++i) bp[i].set (makeBiquad (FilterType::BandPass, sr, fr[i], q[i]));
    }
    float next()
    {
        phase += f0 / sr; if (phase >= 1.0) phase -= 1.0;
        const float saw = (float) (2.0 * phase - 1.0);
        float y = 0;
        for (int i = 0; i < 3; ++i) y += bp[i].process (saw, 0) * (i == 0 ? 3.0f : i == 1 ? 2.0f : 1.5f);
        float env = 1.0f;
        if (syllables) { env = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * 3.5 * t)); env = 0.05f + 0.95f * env * env; }
        t += 1.0 / sr;
        return 0.5f * y * env;
    }
};

static std::vector<float> synth (double sr, double f0, double seconds, bool syl)
{
    Voice v (sr, f0, syl);
    std::vector<float> x ((size_t) (seconds * sr));
    for (auto& s : x) s = v.next();
    return x;
}

struct Out { std::vector<float> L, R; };
static Out run (const std::vector<float>& in, double sr, const DoublerSettings& s, int fixedBlock = 512, bool randomBlocks = false, bool countAllocs = false)
{
    BackingDoubler d;
    d.prepare (sr, 1024);
    Out o; o.L.assign (in.size(), 0.0f); o.R.assign (in.size(), 0.0f);
    std::mt19937 rng (42);
    std::uniform_int_distribution<int> dist (1, 1024);
    const long a0 = g_allocs;
    size_t pos = 0;
    while (pos < in.size())
    {
        int n = randomBlocks ? dist (rng) : fixedBlock;
        n = (int) std::min<size_t> ((size_t) n, in.size() - pos);
        d.process (in.data() + pos, o.L.data() + pos, o.R.data() + pos, n, s);
        pos += (size_t) n;
    }
    if (countAllocs) { char b[96]; std::snprintf (b, sizeof b, "(reservas durante process: %ld)", g_allocs - a0); check (g_allocs == a0, "process() sin reservas de memoria", b); }
    return o;
}

// f0 por autocorrelacion normalizada con interpolacion parabolica, sobre [from, from+len)
static double estimateF0 (const std::vector<float>& x, size_t from, size_t len, double sr, double fmin, double fmax)
{
    const int lmin = (int) (sr / fmax), lmax = (int) (sr / fmin);
    std::vector<double> r ((size_t) lmax + 2, 0.0);
    double e0 = 0;
    for (size_t i = 0; i < len; ++i) e0 += (double) x[from + i] * x[from + i];
    for (int l = lmin - 1; l <= lmax + 1; ++l)
    {
        double acc = 0, e1 = 0;
        for (size_t i = 0; i + (size_t) l < len; ++i) { acc += (double) x[from + i] * x[from + i + (size_t) l]; e1 += (double) x[from + i + (size_t) l] * x[from + i + (size_t) l]; }
        r[(size_t) l] = acc / std::sqrt (e0 * e1 + 1e-30);
    }
    double best = -2; int bl = lmin;
    for (int l = lmin; l <= lmax; ++l) if (r[(size_t) l] > best) { best = r[(size_t) l]; bl = l; }
    // evita el salto de octava: si el submultiplo tiene casi la misma correlacion, elegirlo
    for (int div = 4; div >= 2; --div)
    {
        const int c = (int) std::lround ((double) bl / div);
        if (c < lmin) continue;
        double lb = -2; int bc = c;
        for (int l = std::max (lmin, c - 3); l <= std::min (lmax, c + 3); ++l) if (r[(size_t) l] > lb) { lb = r[(size_t) l]; bc = l; }
        if (lb > 0.9 * best) { bl = bc; break; }
    }
    const double a = r[(size_t) bl - 1], b = r[(size_t) bl], c = r[(size_t) bl + 1];
    const double den = a - 2 * b + c;
    const double off = std::fabs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
    return sr / ((double) bl + off);
}

static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2 * kPi / (double) len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1);
            for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; }
        }
    }
}

static double spectralCentroid (const std::vector<float>& x, size_t from, size_t len, double sr)
{
    const size_t N = 4096;
    std::vector<double> mag (N / 2, 0.0);
    for (size_t pos = from; pos + N <= from + len; pos += N / 2)
    {
        std::vector<std::complex<double>> a (N);
        for (size_t i = 0; i < N; ++i) a[i] = x[pos + i] * (0.5 - 0.5 * std::cos (2 * kPi * (double) i / N));
        fft (a);
        for (size_t k = 0; k < N / 2; ++k) mag[k] += std::norm (a[k]);
    }
    double num = 0, den = 0;
    for (size_t k = 1; k < N / 2; ++k) { const double f = (double) k * sr / N; num += f * mag[k]; den += mag[k]; }
    return num / den;
}

// f0 preciso: pico espectral del armonico h (FFT 2^17 con ventana Hann + interpolacion parabolica del log)
static double estimateF0Spectral (const std::vector<float>& x, size_t from, double sr, double approxF0, int h)
{
    const size_t N = 131072;
    std::vector<std::complex<double>> a (N);
    for (size_t i = 0; i < N; ++i) a[i] = x[from + i] * (0.5 - 0.5 * std::cos (2 * kPi * (double) i / N));
    fft (a);
    const double binHz = sr / (double) N, centre = approxF0 * h;
    const size_t k0 = (size_t) ((centre * 0.97) / binHz), k1 = (size_t) ((centre * 1.03) / binHz);
    size_t kb = k0; double best = -1;
    for (size_t k = k0; k <= k1; ++k) if (std::abs (a[k]) > best) { best = std::abs (a[k]); kb = k; }
    const double la = std::log (std::abs (a[kb - 1]) + 1e-20), lb = std::log (std::abs (a[kb]) + 1e-20), lc = std::log (std::abs (a[kb + 1]) + 1e-20);
    const double off = 0.5 * (la - lc) / (la - 2 * lb + lc);
    return ((double) kb + off) * binHz / h;
}

static bool finiteAll (const Out& o)
{
    for (size_t i = 0; i < o.L.size(); ++i) if (! std::isfinite (o.L[i]) || ! std::isfinite (o.R[i]) || std::fabs (o.L[i]) > 20 || std::fabs (o.R[i]) > 20) return false;
    return true;
}

int main()
{
    // ---------------------------------------------------------------- 1. estabilidad numerica
    std::printf ("1) NaN/inf/explosion, 10 s, bloques aleatorios 1..1024\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto x = synth (sr, 165, 10, true);
        DoublerSettings s; s.formantSemitones = 4; s.detuneCents = 20; s.octave = 0;
        auto o = run (x, sr, s, 512, true, sr == 48000.0);
        double peak = 0; for (float v : o.L) peak = std::max (peak, (double) std::fabs (v));
        char b[96]; std::snprintf (b, sizeof b, "sr=%.0f pico=%.3f", sr, peak);
        check (finiteAll (o) && peak > 0.01, "salida finita y no nula", b);
        // cambios bruscos de ajustes durante el proceso
        DoublerSettings s2 = s; s2.octave = 1; s2.formantSemitones = -10; s2.delayMs = 40; s2.lowCutHz = 400; s2.highCutHz = 5000;
        BackingDoubler d; d.prepare (sr, 1024);
        std::vector<float> l (700), r (700); bool ok = true;
        for (size_t p = 0; p + 700 <= x.size(); p += 700)
        {
            d.process (x.data() + p, l.data(), r.data(), 700, ((p / 700) / 20) % 2 ? s2 : s);
            for (int i = 0; i < 700; ++i) if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (r[(size_t) i]) || std::fabs (l[(size_t) i]) > 20) ok = false;
        }
        check (ok, "ajustes cambiando bruscamente: salida finita");
    }

    const double sr = 48000.0;
    // ---------------------------------------------------------------- 2. tono conservado con formantes
    std::printf ("2) tono conservado con formante -6 / +6 st (detune 0)\n");
    {
        const double f0 = 165.0;
        auto x = synth (sr, f0, 4, false);
        for (float fs : { -6.0f, 6.0f })
        {
            DoublerSettings s; s.formantSemitones = fs; s.detuneCents = 0; s.delayMs = 0; s.lowCutHz = 40; s.highCutHz = 18000;
            auto o = run (x, sr, s);
            const double fL = estimateF0 (o.L, (size_t) (2.0 * sr), (size_t) (1.0 * sr), sr, 70, 500);
            const double err = 100.0 * (fL / f0 - 1.0);
            char b[96]; std::snprintf (b, sizeof b, "formante %+.0f st: f0=%.2f Hz (entrada %.1f) error %.3f %%", fs, fL, f0, err);
            check (std::fabs (err) < 1.0, "f0 dentro de +-1 %", b);
        }
    }
    // ---------------------------------------------------------------- 3. detune
    std::printf ("3) detune +-15 cents sobre tono 200 Hz\n");
    {
        const double f0 = 200.0;
        auto x = synth (sr, f0, 5, false);
        DoublerSettings s; s.formantSemitones = 0; s.detuneCents = 15; s.delayMs = 0; s.lowCutHz = 40; s.highCutHz = 18000;
        auto o = run (x, sr, s);
        // media sobre los armonicos 3,6,9,12 (el motor tiene ~+-4 cents de imprecision por armonico)
        double cL = 0, cR = 0;
        for (int h : { 3, 6, 9, 12 })
        {
            cL += 1200.0 * std::log2 (estimateF0Spectral (o.L, (size_t) (2.0 * sr), sr, f0, h) / f0) / 4.0;
            cR += 1200.0 * std::log2 (estimateF0Spectral (o.R, (size_t) (2.0 * sr), sr, f0, h) / f0) / 4.0;
        }
        char b[128]; std::snprintf (b, sizeof b, "izq=%+.1f cents der=%+.1f cents (objetivo +-15)", cL, cR);
        check (std::fabs (cL - 15.0) < 4.0 && std::fabs (cR + 15.0) < 4.0, "voces a +15 / -15 cents (+-4, media de armonicos)", b);
    }
    // ---------------------------------------------------------------- 4. octava
    std::printf ("4) octava abajo / arriba\n");
    {
        const double f0 = 200.0;
        auto x = synth (sr, f0, 4, false);
        for (int oct : { 1, 2 })
        {
            DoublerSettings s; s.octave = oct; s.detuneCents = 0; s.delayMs = 0; s.lowCutHz = 40; s.highCutHz = 18000;
            auto o = run (x, sr, s);
            const double exp = oct == 1 ? f0 / 2 : f0 * 2;
            const double fL = estimateF0 (o.L, (size_t) (2.0 * sr), (size_t) (1.5 * sr), sr, exp * 0.7, exp * 1.4);
            char b[96]; std::snprintf (b, sizeof b, "octava=%d: f0=%.2f Hz esperado %.1f", oct, fL, exp);
            check (std::fabs (fL / exp - 1.0) < 0.01, oct == 1 ? "octava abajo = f0/2" : "octava arriba = f0*2", b);
        }
    }
    // ---------------------------------------------------------------- 5. centroide
    std::printf ("5) el formante mueve la envolvente espectral\n");
    {
        auto x = synth (sr, 165, 4, false);
        double cen[2]; int k = 0;
        for (float fs : { -6.0f, 6.0f })
        {
            DoublerSettings s; s.formantSemitones = fs; s.detuneCents = 0; s.delayMs = 0; s.lowCutHz = 40; s.highCutHz = 18000;
            auto o = run (x, sr, s);
            cen[k++] = spectralCentroid (o.L, (size_t) (1.5 * sr), (size_t) (2.0 * sr), sr);
        }
        char b[96]; std::snprintf (b, sizeof b, "centroide -6 st = %.0f Hz, +6 st = %.0f Hz", cen[0], cen[1]);
        check (cen[0] < cen[1] * 0.9, "centroide(-6) < centroide(+6)", b);
    }
    // ---------------------------------------------------------------- 6. latencia
    std::printf ("6) latencia medida vs getLatencySamples()\n");
    for (double sr2 : { 44100.0, 48000.0, 96000.0 })
    {
        auto x = synth (sr2, 165, 4, true);
        BackingDoubler d; d.prepare (sr2, 512);
        DoublerSettings s; s.formantSemitones = 0; s.detuneCents = 0; s.delayMs = 0; s.lowCutHz = 20; s.highCutHz = 20000;
        auto o = run (x, sr2, s);
        // envolventes (|x| suavizada ~25 Hz) y correlacion cruzada: robusto frente a la periodicidad del tono
        auto env = [&] (const std::vector<float>& v) { std::vector<double> e (v.size()); double z = 0, k = 1.0 - std::exp (-2 * kPi * 25.0 / sr2);
            for (size_t i = 0; i < v.size(); ++i) { z += k * (std::fabs (v[i]) - z); e[i] = z; } return e; };
        const auto ei = env (x), eo = env (o.L);
        const size_t from = (size_t) (1.0 * sr2), len = (size_t) (2.0 * sr2);
        const int maxLag = (int) (0.15 * sr2);
        double best = -1e30; int bl = 0;
        for (int l = 0; l < maxLag; ++l)
        {
            double acc = 0;
            for (size_t i = 0; i < len; i += 2) acc += ei[from + i] * eo[from + i + (size_t) l];
            if (acc > best) { best = acc; bl = l; }
        }
        const int rep = d.getLatencySamples();
        char b[128]; std::snprintf (b, sizeof b, "sr=%.0f medida=%d (%.1f ms) reportada=%d (%.1f ms)", sr2, bl, 1000.0 * bl / sr2, rep, 1000.0 * rep / sr2);
        check (std::fabs (bl - rep) <= 0.004 * sr2, "diferencia <= 4 ms", b);
    }
    // ---------------------------------------------------------------- 7. CPU
    std::printf ("7) CPU: 30 s a 48 kHz, bloque 512\n");
    {
        auto x = synth (sr, 165, 30, true);
        DoublerSettings s; s.formantSemitones = 3; s.detuneCents = 12;
        const auto t0 = std::chrono::steady_clock::now();
        auto o = run (x, sr, s, 512, false, true);
        const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        char b[96]; std::snprintf (b, sizeof b, "%.3f s de calculo para 30 s de audio = %.2f %% de un nucleo", dt, 100.0 * dt / 30.0);
        check (dt / 30.0 < 0.25, "CPU < 25 % de un nucleo", b);
    }
    std::printf (g_fail == 0 ? "\nTODO OK\n" : "\n%d FALLOS\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}

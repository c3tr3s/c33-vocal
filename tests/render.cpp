// Procesa un archivo RAW float32 estéreo con un preset: render <in.raw> <out.raw> <sr> <preset> [bpm]
// <preset> puede ser el índice (0, 1, ...) o el nombre (mayúsculas/minúsculas da igual, vale un trozo: "roa", "coros").
// Compilar con: g++ -std=c++17 -O2 -I<signalsmith-stretch>/include -I<linear>/include tests/render.cpp -o render
#include "../src/dsp/Presets.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif
using namespace c33;

static std::string lower (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

// Devuelve el índice del preset, o -1 si no existe
static int findPreset (const std::vector<Preset>& list, const char* arg)
{
    const std::string a = lower (arg);
    bool digits = ! a.empty();
    for (char c : a) digits &= std::isdigit ((unsigned char) c) != 0;
    if (digits) { const int i = std::atoi (arg); return i < (int) list.size() ? i : -1; }
    for (size_t i = 0; i < list.size(); ++i) if (lower (list[i].name) == a) return (int) i;          // nombre exacto
    for (size_t i = 0; i < list.size(); ++i) if (lower (list[i].name).find (a) != std::string::npos) return (int) i;   // trozo del nombre
    return -1;
}

int main (int argc, char** argv)
{
   #if defined(__SSE__) || defined(_M_X64)
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON);
   #endif
    if (argc < 5) { std::fprintf (stderr, "uso: render <in.raw> <out.raw> <sr> <preset: índice o nombre> [bpm]\n"); return 1; }
    const double sr = std::atof (argv[3]); const double bpm = argc > 5 ? std::atof (argv[5]) : 140.0;

    auto ps = factoryPresets();
    const int preset = findPreset (ps, argv[4]);
    if (preset < 0)
    {
        std::fprintf (stderr, "preset \"%s\" no encontrado. Disponibles:\n", argv[4]);
        for (size_t i = 0; i < ps.size(); ++i) std::fprintf (stderr, "  %zu: %s\n", i, ps[i].name.c_str());
        return 1;
    }

    FILE* f = std::fopen (argv[1], "rb");
    if (! f) { std::fprintf (stderr, "no se puede abrir %s\n", argv[1]); return 1; }
    std::fseek (f, 0, SEEK_END); const long bytes = std::ftell (f); std::fseek (f, 0, SEEK_SET);
    const size_t frames = (size_t) bytes / 8; std::vector<float> inter (frames * 2);
    const size_t got = std::fread (inter.data(), 4, frames * 2, f); std::fclose (f);
    if (got != frames * 2) { std::fprintf (stderr, "lectura incompleta de %s\n", argv[1]); return 1; }

    // añade 4 s de silencio para oír las colas
    const size_t total = frames + (size_t) (4 * sr);
    std::vector<float> L (total, 0.0f), R (total, 0.0f);
    for (size_t i = 0; i < frames; ++i) { L[i] = inter[2 * i]; R[i] = inter[2 * i + 1]; }

    const Params p = ps[(size_t) preset].p;
    VocalChain ch; ch.prepare (sr, 512);
    int lat = 0;
    for (size_t pos = 0; pos < total; pos += 512)
    {
        const int n = (int) std::min<size_t> (512, total - pos);
        ch.process (L.data() + pos, R.data() + pos, n, p, bpm);
        lat = ch.getLatencySamples();
    }
    std::vector<float> out (total * 2);
    for (size_t i = 0; i < total; ++i) { const size_t j = std::min (total - 1, i + (size_t) lat); out[2 * i] = L[j]; out[2 * i + 1] = R[j]; }

    f = std::fopen (argv[2], "wb");
    if (! f) { std::fprintf (stderr, "no se puede escribir %s\n", argv[2]); return 1; }
    std::fwrite (out.data(), 4, out.size(), f); std::fclose (f);
    std::fprintf (stderr, "%s: latencia %d\n", ps[(size_t) preset].name.c_str(), lat);
    return 0;
}

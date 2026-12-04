// Procesa un archivo RAW float32 estéreo con un preset: render <in.raw> <out.raw> <sr> <preset> [bpm]
#include "../src/dsp/Presets.h"
#include <cstdio>
#include <cstring>
#include <xmmintrin.h>
using namespace c33;
int main (int argc, char** argv)
{
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON);
    if (argc < 5) return 1;
    const double sr = atof (argv[3]); const int preset = atoi (argv[4]); const double bpm = argc > 5 ? atof (argv[5]) : 140.0;
    FILE* f = fopen (argv[1], "rb"); fseek (f, 0, SEEK_END); long bytes = ftell (f); fseek (f, 0, SEEK_SET);
    const size_t frames = (size_t) bytes / 8; std::vector<float> inter (frames * 2); fread (inter.data(), 4, frames * 2, f); fclose (f);
    // añade 4 s de silencio para oír las colas
    const size_t total = frames + (size_t) (4 * sr);
    std::vector<float> L (total, 0.0f), R (total, 0.0f);
    for (size_t i = 0; i < frames; ++i) { L[i] = inter[2 * i]; R[i] = inter[2 * i + 1]; }
    auto ps = factoryPresets(); Params p = ps[(size_t) preset].p;
    VocalChain ch; ch.prepare (sr, 512);
    int lat = 0; int maxThrow = 0;
    for (size_t pos = 0; pos < total; pos += 512) { int n = (int) std::min<size_t> (512, total - pos); ch.process (L.data() + pos, R.data() + pos, n, p, bpm); lat = ch.getLatencySamples(); maxThrow = ch.getMeters().throwCount; }
    std::vector<float> out (total * 2);
    for (size_t i = 0; i < total; ++i) { const size_t j = std::min (total - 1, i + (size_t) lat); out[2 * i] = L[j]; out[2 * i + 1] = R[j]; }
    f = fopen (argv[2], "wb"); fwrite (out.data(), 4, out.size(), f); fclose (f);
    fprintf (stderr, "%s: latencia %d, throws %d\n", ps[(size_t) preset].name.c_str(), lat, maxThrow);
}

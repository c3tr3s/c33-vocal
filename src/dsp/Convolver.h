// C33 Vocal — FFT, convolución por particiones y pre-reverb (reverb al revés)
#pragma once
#include "Basics.h"
#include <complex>
#include <random>
#include <array>

namespace c33
{
//==============================================================================
// FFT compleja radix-2 con tablas precalculadas
class Fft
{
public:
    void prepare (int size)
    {
        n = size;
        rev.assign ((size_t) n, 0);
        for (int i = 0, j = 0; i < n; ++i)
        {
            rev[(size_t) i] = j;
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
        }
        tw.resize ((size_t) n / 2);
        for (int k = 0; k < n / 2; ++k)
            tw[(size_t) k] = std::polar (1.0f, (float) (-2.0 * kPi * k / n));
    }
    int size() const { return n; }

    void forward (std::complex<float>* a) const { run (a, false); }
    void inverse (std::complex<float>* a) const
    {
        run (a, true);
        const float s = 1.0f / (float) n;
        for (int i = 0; i < n; ++i) a[i] *= s;
    }

private:
    void run (std::complex<float>* a, bool inv) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap (a[i], a[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < len / 2; ++k)
                {
                    auto w = tw[(size_t) (k * step)];
                    if (inv) w = std::conj (w);
                    const auto u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                }
        }
    }
    int n = 0;
    std::vector<int> rev;
    std::vector<std::complex<float>> tw;
};

//==============================================================================
// Convolución uniforme por particiones (overlap-save). Latencia = blockSize.
class PartitionedConvolver
{
public:
    static constexpr int defaultBlock = 1024;

    void prepare (const std::vector<float>& ir, int blockSize = defaultBlock)
    {
        B = blockSize;
        fft.prepare (2 * B);
        numParts = std::max (1, (int) ((ir.size() + B - 1) / B));
        H.assign ((size_t) numParts * 2 * B, {});
        std::vector<std::complex<float>> tmp ((size_t) 2 * B);
        for (int p = 0; p < numParts; ++p)
        {
            std::fill (tmp.begin(), tmp.end(), std::complex<float> {});
            for (int i = 0; i < B; ++i)
            {
                const size_t idx = (size_t) (p * B + i);
                if (idx < ir.size()) tmp[(size_t) i] = ir[idx];
            }
            fft.forward (tmp.data());
            std::copy (tmp.begin(), tmp.end(), H.begin() + (long) p * 2 * B);
        }
        fdl.assign ((size_t) numParts * 2 * B, {});
        inBuf.assign ((size_t) 2 * B, 0.0f);
        outBuf.assign ((size_t) B, 0.0f);
        work.assign ((size_t) 2 * B, {});
        acc.assign ((size_t) 2 * B, {});
        fdlPos = 0; fill = 0;
    }

    void reset()
    {
        std::fill (fdl.begin(), fdl.end(), std::complex<float> {});
        std::fill (inBuf.begin(), inBuf.end(), 0.0f);
        std::fill (outBuf.begin(), outBuf.end(), 0.0f);
        fill = 0;
    }

    // una muestra dentro, una muestra fuera (retrasada B muestras)
    inline float process (float x)
    {
        const float y = outBuf[(size_t) fill];
        inBuf[(size_t) (B + fill)] = x;
        if (++fill == B) { processBlock(); fill = 0; }
        return y;
    }

private:
    void processBlock()
    {
        for (int i = 0; i < 2 * B; ++i) work[(size_t) i] = inBuf[(size_t) i];
        fft.forward (work.data());
        fdlPos = (fdlPos + numParts - 1) % numParts;
        std::copy (work.begin(), work.end(), fdl.begin() + (long) fdlPos * 2 * B);

        std::fill (acc.begin(), acc.end(), std::complex<float> {});
        for (int p = 0; p < numParts; ++p)
        {
            const auto* X = fdl.data() + (size_t) ((fdlPos + p) % numParts) * 2 * B;
            const auto* h = H.data() + (size_t) p * 2 * B;
            for (int k = 0; k <= B; ++k) acc[(size_t) k] += X[k] * h[k];   // espectro hermítico: basta la mitad
        }
        for (int k = 1; k < B; ++k) acc[(size_t) (2 * B - k)] = std::conj (acc[(size_t) k]);
        fft.inverse (acc.data());
        for (int i = 0; i < B; ++i) outBuf[(size_t) i] = acc[(size_t) (B + i)].real();
        std::copy (inBuf.begin() + B, inBuf.end(), inBuf.begin());
    }

    Fft fft;
    int B = defaultBlock, numParts = 1, fdlPos = 0, fill = 0;
    std::vector<std::complex<float>> H, fdl, work, acc;
    std::vector<float> inBuf, outBuf;
};

//==============================================================================
// Pre-reverb: la reverb "crece" justo antes de cada frase.
// Funciona mirando al futuro: el plugin retrasa la voz `lookahead` y la reverb
// se calcula con una respuesta al impulso invertida en el tiempo.
class PreReverb
{
public:
    static constexpr double lookaheadSeconds = 1.0;
    static constexpr int numLengths = 3;          // corta, media, larga

    // Se calcula todo aquí (fuera del audio): nunca se reserva memoria al procesar
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        K = (int) (lookaheadSeconds * sr);
        const float lengths[numLengths] = { 0.0f, 0.45f, 1.0f };
        for (int i = 0; i < numLengths; ++i) buildIr (i, lengths[i]);
        lpL.reset(); lpR.reset();
        lastTone = -1.0f;
    }
    int getLatency() const { return K + PartitionedConvolver::defaultBlock; }

    void setParams (int lengthIndex, float tone)
    {
        lengthIdx = std::clamp (lengthIndex, 0, numLengths - 1);
        if (std::fabs (tone - lastTone) > 1.0e-3f)
        {
            lastTone = tone;
            const auto c = makeBiquad (FilterType::LowPass, sr, 2200.0 * std::pow (5.0, (double) tone), 0.7071);
            lpL.set (c); lpR.set (c);
        }
    }

    void reset() { for (auto& c : convL) c.reset(); for (auto& c : convR) c.reset(); lpL.reset(); lpR.reset(); }

    inline void process (float in, float& outL, float& outR)
    {
        // las tres longitudes corren a la vez para poder cambiar sin cortes raros
        float l = 0.0f, r = 0.0f;
        for (int i = 0; i < numLengths; ++i)
        {
            const float a = convL[(size_t) i].process (in), b = convR[(size_t) i].process (in);
            if (i == lengthIdx) { l = a; r = b; }
        }
        outL = lpL.process (l, 0);
        outR = lpR.process (r, 1);
    }

private:
    void buildIr (int slot, float length)
    {
        const double tau = (0.07 + 0.33 * length) * sr;       // cuánto antes empieza a crecer
        std::mt19937 rng (33 + (unsigned) slot);
        std::normal_distribution<float> nd (0.0f, 1.0f);
        Biquad hp; hp.set (makeBiquad (FilterType::HighPass, sr, 250.0, 0.7071));
        std::vector<float> irL ((size_t) K + 1), irR ((size_t) K + 1);
        double energy = 0.0;
        for (int k = 0; k <= K; ++k)
        {
            // g(k): peso del audio que llegará dentro de k muestras: máximo justo antes de la frase
            const double g = std::exp (-(double) k / tau) * std::min (1.0, (double) k / (0.004 * sr));
            irL[(size_t) (K - k)] = (float) g * hp.process (nd (rng), 0);
            irR[(size_t) (K - k)] = (float) g * hp.process (nd (rng), 1);
            energy += g * g;
        }
        const float norm = (float) (0.9 / std::sqrt (std::max (energy, 1e-9)));
        for (auto& v : irL) v *= norm;
        for (auto& v : irR) v *= norm;
        convL[(size_t) slot].prepare (irL);
        convR[(size_t) slot].prepare (irR);
    }

    double sr = 48000.0;
    int K = 48000, lengthIdx = 1;
    float lastTone = -1.0f;
    std::array<PartitionedConvolver, numLengths> convL, convR;
    Biquad lpL, lpR;
};
} // namespace c33

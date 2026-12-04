// Prueba del plugin real (procesador + interfaz) sin DAW
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include "../src/dsp/Basics.h"
#include <random>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    int failures = 0;
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto* p = dynamic_cast<C33VocalProcessor*> (proc.get());
    proc->setPlayConfigDetails (2, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    std::printf ("latencia: %d, presets: %d\n", proc->getLatencySamples(), proc->getNumPrograms());

    juce::AudioBuffer<float> buf (2, 4096);
    juce::MidiBuffer midi;
    for (int prog = 0; prog < proc->getNumPrograms(); ++prog)
    {
        proc->setCurrentProgram (prog);
        double phase = 0; float pk = 0;
        for (int blk = 0; blk < 100; ++blk)
        {
            const int n = (blk % 3 == 0) ? 4096 : 333;   // bloques grandes y raros
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i) { phase += 220.0 / 48000.0; const float v = 0.4f * (float) std::sin (2 * juce::MathConstants<double>::pi * phase); buf.setSample (0, i, v); buf.setSample (1, i, v); }
            proc->processBlock (buf, midi);
            pk = std::max (pk, buf.getMagnitude (0, n));
        }
        std::printf ("  %-10s pico %.2f dB\n", proc->getProgramName (prog).toRawUTF8(), juce::Decibels::gainToDecibels (pk));
        if (! std::isfinite (pk) || pk > 0.92f) { ++failures; std::printf ("  FALLO en preset %d\n", prog); }
    }

    // Guardar y recuperar estado
    proc->setCurrentProgram (5);
    juce::MemoryBlock state; proc->getStateInformation (state);
    proc->setCurrentProgram (8);
    proc->setStateInformation (state.getData(), (int) state.getSize());
    const float comp = p->apvts.getRawParameterValue ("comp")->load();
    std::printf ("estado recuperado: preset %d, comp %.2f\n", proc->getCurrentProgram(), comp);
    if (proc->getCurrentProgram() != 5 || std::fabs (comp - 0.45f) > 0.01f) { ++failures; std::printf ("  FALLO en el estado\n"); }

    // Bypass: salida = entrada retrasada
    if (auto* bp = proc->getBypassParameter()) bp->setValueNotifyingHost (1.0f);
    for (int k = 0; k < 4; ++k) { buf.setSize (2, 512); buf.clear(); buf.setSample (0, 100, 0.5f); buf.setSample (1, 100, 0.5f); proc->processBlock (buf, midi); }
    buf.setSize (2, 512); buf.clear(); buf.setSample (0, 100, 0.5f); buf.setSample (1, 100, 0.5f);
    proc->processBlock (buf, midi);
    const float at = buf.getSample (0, 100 + proc->getLatencySamples());
    std::printf ("bypass: impulso en la posición de latencia = %.3f\n", at);
    if (std::fabs (at - 0.5f) > 1e-4f) { ++failures; std::printf ("  FALLO en bypass\n"); }

    // Interfaz: una captura por módulo, con voz sintética sonando
    {
        if (auto* bp = proc->getBypassParameter()) bp->setValueNotifyingHost (0.0f);
        proc->setCurrentProgram (0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditorAndMakeActive());
        auto* editor = dynamic_cast<C33VocalEditor*> (ed.get());
        juce::File dir (argc > 1 ? argv[1] : ".");
        std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, 1.0f);
        c33::Biquad f1, f2, f3, sh;
        f1.set (c33::makeBiquad (c33::FilterType::BandPass, 48000, 700, 4));
        f2.set (c33::makeBiquad (c33::FilterType::BandPass, 48000, 1200, 5));
        f3.set (c33::makeBiquad (c33::FilterType::BandPass, 48000, 2600, 6));
        sh.set (c33::makeBiquad (c33::FilterType::HighPass, 48000, 5500, 0.7));
        double phase = 0, t = 0;
        auto feed = [&] (int n)
        {
            buf.setSize (2, n);
            for (int i = 0; i < n; ++i, t += 1.0 / 48000.0)
            {
                const double f0 = 170 + 25 * std::sin (2 * 3.14159 * 0.5 * t);
                phase += f0 / 48000.0; if (phase >= 1) phase -= 1;
                const float pulse = (float) (phase < 0.4 ? std::sin (3.14159 * phase / 0.4) : 0.0) - 0.25f;
                const double syl = std::fmod (t, 0.5);
                float env = (float) (syl < 0.32 ? std::sin (3.14159 * syl / 0.32) : 0.0) * (float) (0.6 + 0.4 * std::sin (2 * 3.14159 * 0.3 * t));
                float s = (syl > 0.36 && syl < 0.44) ? sh.process (nd (rng), 0) * 0.15f : 0.0f;
                const float v = 0.35f * env * (f1.process (pulse, 0) + 0.6f * f2.process (pulse, 0) + 0.35f * f3.process (pulse, 0)) + s;
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            proc->processBlock (buf, midi);
        };
        const char* names[] = { "preamp", "eq", "dyn", "flavor", "space", "fx", "salida" };
        for (int m = 0; m < 7; ++m)
        {
            if (m == 5)
            {
                // simula una captura: 1 compás de silencio y una frase
                buf.setSize (2, 48000 * 4);
                const size_t total = (size_t) (48000 * 4);
                std::fill (p->captureBuffer.begin(), p->captureBuffer.begin() + (long) total, 0.0f);
                for (int k = 0; k < 40; ++k) { feed (1600); for (int i = 0; i < 1600; ++i) p->captureBuffer[(size_t) (48000 * 1.7) + (size_t) (k * 1600 + i)] = buf.getSample (0, i); }
                p->captureHasPpq = true; p->captureStartPpq = 64.0; p->captureBpm = 120.0; p->captureBeatsPerBar = 4;
                p->captureLength = (int) total; p->captureState = C33VocalProcessor::capDone;
            }
            editor->showModule (m);
            for (int k = 0; k < 90; ++k) { feed (1600); juce::MessageManager::getInstance()->runDispatchLoopUntil (34); }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto out = dir.getChildFile (juce::String ("ui_") + names[m] + ".png");
            out.deleteFile();
            juce::FileOutputStream fos (out);
            juce::PNGImageFormat png; png.writeImageToStream (img, fos);
        }
        std::printf ("capturas de la interfaz en %s\n", dir.getFullPathName().toRawUTF8());
    }
    std::printf (failures == 0 ? "HOST OK\n" : "%d FALLOS\n", failures);
    return failures;
}

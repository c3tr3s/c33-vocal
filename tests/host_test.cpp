// Prueba del plugin real (procesador + interfaz) sin DAW
#include "../src/PluginProcessor.h"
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
    proc->setCurrentProgram (3);
    juce::MemoryBlock state; proc->getStateInformation (state);
    proc->setCurrentProgram (5);
    proc->setStateInformation (state.getData(), (int) state.getSize());
    const float comp = p->apvts.getRawParameterValue ("comp")->load();
    std::printf ("estado recuperado: preset %d, comp %.2f\n", proc->getCurrentProgram(), comp);
    if (proc->getCurrentProgram() != 3 || std::fabs (comp - 0.7f) > 0.01f) { ++failures; std::printf ("  FALLO en el estado\n"); }

    // Bypass: salida = entrada retrasada
    if (auto* bp = proc->getBypassParameter()) bp->setValueNotifyingHost (1.0f);
    for (int k = 0; k < 4; ++k) { buf.setSize (2, 512); buf.clear(); buf.setSample (0, 100, 0.5f); buf.setSample (1, 100, 0.5f); proc->processBlock (buf, midi); }
    buf.setSize (2, 512); buf.clear(); buf.setSample (0, 100, 0.5f); buf.setSample (1, 100, 0.5f);
    proc->processBlock (buf, midi);
    const float at = buf.getSample (0, 100 + proc->getLatencySamples());
    std::printf ("bypass: impulso en la posición de latencia = %.3f\n", at);
    if (std::fabs (at - 0.5f) > 1e-4f) { ++failures; std::printf ("  FALLO en bypass\n"); }

    // Interfaz: captura a PNG
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditorAndMakeActive());
        proc->setCurrentProgram (0);
        p->meterIn = 0.4f; p->meterOut = 0.6f; p->meterComp = 4.2f; p->meterDeess = 2.1f; p->meterAuto = 2.8f;
        for (int k = 0; k < 20; ++k) juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
        juce::File out (argc > 1 ? argv[1] : "ui.png");
        out.deleteFile();
        juce::FileOutputStream fos (out);
        juce::PNGImageFormat png; png.writeImageToStream (img, fos);
        std::printf ("interfaz %dx%d guardada en %s\n", ed->getWidth(), ed->getHeight(), out.getFullPathName().toRawUTF8());
    }
    std::printf (failures == 0 ? "HOST OK\n" : "%d FALLOS\n", failures);
    return failures;
}

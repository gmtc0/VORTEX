// Prueba de integracion del plugin + captura de la interfaz (solo desarrollo).
#include "../Source/PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

static int fails = 0;
#define EXPECT(c, msg) do { if (! (c)) { ++fails; std::printf ("FAIL: %s\n", msg); } else std::printf ("ok: %s\n", msg); } while (0)

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? argv[1] : ".");

    VortexProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    // --- cadena
    EXPECT (p.getOrder().size() == 3, "preset por defecto: 3 modulos");
    p.moveModule (0, 2);
    auto o = p.getOrder();
    EXPECT (o[0] == 1 && o[1] == 2 && o[2] == 0, "reordenar GRAIN al final");
    const int dup = p.duplicateModule (1);
    EXPECT (dup == 3 && p.getOrder().size() == 4 && p.getOrder()[1] == 3, "duplicar inserta justo despues");
    EXPECT (p.slotType (dup) == p.slotType (1), "el duplicado conserva el tipo");
    p.removeModule (dup);
    EXPECT (p.getOrder().size() == 3 && p.slotType (dup) == 0, "quitar modulo");
    for (int i = 0; i < 10; ++i) p.addModule (vortex::Fracture);
    EXPECT (p.getOrder().size() == 8, "limite de 8 modulos");

    // --- estado: guardar y restaurar
    p.loadFactoryPreset (3);
    p.moveModule (0, 1);
    const auto before = p.getOrder();
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    VortexProcessor q;
    q.setPlayConfigDetails (2, 2, 48000.0, 512);
    q.prepareToPlay (48000.0, 512);
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    EXPECT (q.getOrder() == before, "el orden de la cadena sobrevive al guardar/cargar proyecto");
    EXPECT (q.slotType (0) == p.slotType (0) && q.slotType (1) == p.slotType (1), "los tipos sobreviven");
    EXPECT (q.currentPresetName == p.currentPresetName, "nombre de preset");

    // --- presets de usuario
    EXPECT (p.saveUserPreset ("Test Preset"), "guardar preset de usuario");
    p.loadFactoryPreset (1);
    const auto files = p.listUserPresets();
    EXPECT (files.size() >= 1 && p.loadUserPreset (files[0]), "cargar preset de usuario");
    EXPECT (p.getOrder() == before, "preset de usuario restaura la cadena");
    for (auto& f : files) f.deleteFile();

    // --- audio real a traves del processor, en estereo y mono, con bloques raros
    p.loadFactoryPreset (1);
    for (int ch : { 2, 1 })
    {
        VortexProcessor pr;
        pr.setPlayConfigDetails (ch, ch, 44100.0, 777);
        pr.prepareToPlay (44100.0, 777);
        juce::AudioBuffer<float> buf (ch, 777);
        juce::MidiBuffer midi;
        bool bad = false; float peak = 0, energy = 0;
        for (int b = 0; b < 200; ++b)
        {
            for (int c = 0; c < ch; ++c)
                for (int i = 0; i < 777; ++i)
                    buf.setSample (c, i, 0.5f * std::sin ((float) (b * 777 + i) * 0.05f));
            pr.processBlock (buf, midi);
            for (int c = 0; c < ch; ++c)
                for (int i = 0; i < 777; ++i)
                {
                    const float v = buf.getSample (c, i);
                    if (! std::isfinite (v)) bad = true;
                    peak = std::max (peak, std::abs (v)); energy += v * v;
                }
        }
        std::printf ("  canales=%d peak=%.3f energia=%.1f\n", ch, peak, energy);
        EXPECT (! bad && peak <= 1.0f && energy > 1.0f, ch == 2 ? "processBlock estereo" : "processBlock mono");
    }

    // --- captura de la interfaz
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (1080, 700);
    auto pump = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (150);  };
    // alimentar el visualizador con audio
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 200; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float s = 0.6f * std::sin ((float) (b * 512 + i) * 0.04f) * (((b / 10) % 2) ? 1.0f : 0.4f);
            buf.setSample (0, i, s); buf.setSample (1, i, s * 0.9f);
        }
        p.processBlock (buf, midi);
        if (b % 5 == 0) pump();
    }
    pump();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    juce::FileOutputStream fo (outDir.getChildFile ("vortex_gui.png"));
    fo.setPosition (0); fo.truncate();
    png.writeImageToStream (img, fo);
    std::printf ("%s\n", fails == 0 ? "INTEGRACION OK" : "HAY FALLOS");
    ed.reset();
    return fails;
}

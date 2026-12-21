// VORTEX - presets de fabrica (C++ puro). Cada preset es una cadena de modulos.
#pragma once
#include "VortexParams.h"
#include <vector>

namespace vortex
{
struct PresetSlot { int type; float mix; float p[kParamsPerModule]; };

struct FactoryPreset
{
    const char* name;
    const char* category;
    float dryWet;
    int sync; // indice en syncName()
    int count;
    PresetSlot slots[kMaxSlots];
};

// helpers para escribir los presets de forma legible
constexpr float ms (int i) { return ((float) i + 0.5f) / (float) kNumMorphStates; } // estado de MORPH
constexpr float sp (int i) { return ((float) i + 0.5f) / (float) kNumSplits; }      // subdivision
constexpr float pat (int i) { return ((float) i + 0.5f) / (float) kNumPatterns; }   // patron

inline const std::vector<FactoryPreset>& factoryPresets()
{
    // MORPH estados: 0 Clean 1 OctUp 2 OctDn 3 FifthUp 4 Reverse 5 Glass 6 DarkCloud 7 Smear
    // SPLIT indices: 0:1 1:2 2:3 3:4 4:6 5:8 6:16
    // PATTERN: 0 Stutter 1 Reverse 2 Shuffle 3 PingPong 4 Scramble
    static const std::vector<FactoryPreset> presets = {
        { "Init", "CREATIVE", 1.0f, 3, 1,
          { { Grain, 1.0f, { 0.45f, 0.55f, 0.35f, 0.20f, 0.70f } } } },

        { "Astral Collapse", "CINEMATIC", 0.85f, 3, 3,
          { { Grain,  1.0f, { 0.40f, 0.60f, 0.30f, 0.30f, 0.80f } },
            { Portal, 1.0f, { 0.60f, 0.70f, 0.60f, 0.40f, 0.35f } },
            { Morph,  1.0f, { 0.70f, ms (0), ms (1), 0.45f, 0.35f } } } },

        { "Black Hole", "ATMOSPHERE", 1.0f, 3, 2,
          { { Portal, 1.0f, { 0.90f, 0.25f, 0.90f, 0.60f, 0.50f } },
            { Morph,  1.0f, { 0.85f, ms (0), ms (6), 0.70f, 0.30f } } } },

        { "Digital Collapse", "GLITCH", 1.0f, 4, 2,
          { { Fracture, 1.0f, { 1.00f, sp (5), 0.60f, 0.10f, pat (4) } },
            { Grain,    0.7f, { 0.10f, 0.80f, 0.20f, 0.70f, 0.30f } } } },

        { "Infinite Portal", "TRANSITIONS", 1.0f, 3, 2,
          { { Portal, 1.0f, { 0.80f, 0.70f, 0.85f, 0.50f, 0.60f } },
            { Portal, 0.8f, { 0.50f, 0.50f, 0.50f, 0.20f, 0.40f } } } },

        { "Liquid Dreams", "ATMOSPHERE", 0.9f, 3, 2,
          { { Grain, 1.0f, { 0.55f, 0.70f, 0.40f, 0.50f, 0.90f } },
            { Morph, 1.0f, { 0.60f, ms (0), ms (7), 0.60f, 0.50f } } } },

        { "Crystal Voice", "VOCAL", 0.8f, 3, 2,
          { { Morph, 1.0f, { 0.70f, ms (0), ms (5), 0.35f, 0.40f } },
            { Grain, 0.6f, { 0.20f, 0.80f, 0.10f, 0.35f, 0.80f } } } },

        { "Time Fracture", "DRUMS", 1.0f, 4, 2,
          { { Fracture, 1.0f, { 0.80f, sp (3), 0.40f, 0.25f, pat (2) } },
            { Portal,   0.5f, { 0.50f, 0.60f, 0.40f, 0.30f, 0.30f } } } },

        { "Neon Rain", "SPATIAL", 0.9f, 3, 2,
          { { Grain,    1.0f, { 0.15f, 0.90f, 0.50f, 0.90f, 0.60f } },
            { Fracture, 0.7f, { 0.50f, sp (1), 0.90f, 0.30f, pat (3) } } } },

        { "Lost Dimension", "EXPERIMENTAL", 1.0f, 3, 3,
          { { Portal, 1.0f, { 0.70f, 0.50f, 0.90f, 0.70f, 0.70f } },
            { Morph,  1.0f, { 0.90f, ms (2), ms (4), 0.50f, 0.60f } },
            { Grain,  0.8f, { 0.70f, 0.40f, 0.60f, 0.60f, 0.80f } } } },

        { "Octave Shimmer", "SYNTHS", 0.7f, 3, 1,
          { { Morph, 1.0f, { 0.80f, ms (0), ms (5), 0.30f, 0.30f } } } },

        { "Reverse Bloom", "TRANSITIONS", 0.85f, 3, 2,
          { { Morph,  1.0f, { 1.00f, ms (0), ms (4), 0.50f, 0.20f } },
            { Portal, 0.7f, { 0.60f, 0.80f, 0.70f, 0.10f, 0.45f } } } },
    };
    return presets;
}
} // namespace vortex

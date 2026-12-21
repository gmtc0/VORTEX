// VORTEX - definiciones compartidas entre el motor DSP y la interfaz.
// C++ estandar puro (sin JUCE) para poder probar el motor por separado.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace vortex
{
constexpr int kMaxSlots = 8;        // modulos maximos en la cadena
constexpr int kParamsPerModule = 5; // los 5 controles de cada modulo

enum ModuleType
{
    Empty = 0,
    Grain = 1,
    Portal = 2,
    Morph = 3,
    Fracture = 4,
    NumModuleTypes
};

enum Quality { Eco = 0, Normal = 1, High = 2 };

// ---------------------------------------------------------------- nombres
inline const char* moduleName (int t)
{
    switch (t) { case Grain: return "GRAIN"; case Portal: return "PORTAL";
                 case Morph: return "MORPH"; case Fracture: return "FRACTURE";
                 default: return "EMPTY"; }
}

inline const char* moduleTagline (int t)
{
    switch (t) { case Grain: return "Descompone. Reconstruye.";
                 case Portal: return "Cruza otras dimensiones.";
                 case Morph: return "Transforma tu audio.";
                 case Fracture: return "Rompe el tiempo.";
                 default: return ""; }
}

inline const char* paramLabel (int type, int i)
{
    static const char* g[] = { "SIZE", "DENSITY", "POSITION", "RANDOM", "OVERLAP" };
    static const char* p[] = { "DEPTH", "OPENING", "SIZE", "TRANSITION", "RESONANCE" };
    static const char* m[] = { "MORPH", "SOURCE", "DESTINATION", "SMOOTH", "VARIATION" };
    static const char* f[] = { "FRACTURE", "SPLIT", "SCATTER", "REBUILD", "PATTERN" };
    static const char* e[] = { "-", "-", "-", "-", "-" };
    switch (type) { case Grain: return g[i]; case Portal: return p[i];
                    case Morph: return m[i]; case Fracture: return f[i]; default: return e[i]; }
}

// ---------------------------------------------------------------- Valores por defecto (0..1)
inline void defaultParams (int type, float* p)
{
    static const float g[5] = { 0.45f, 0.55f, 0.35f, 0.20f, 0.70f };
    static const float po[5] = { 0.55f, 0.60f, 0.50f, 0.35f, 0.35f };
    static const float m[5] = { 0.50f, 0.00f, 0.30f, 0.40f, 0.25f };
    static const float f[5] = { 0.70f, 0.35f, 0.30f, 0.20f, 0.00f };
    const float* s = (type == Grain ? g : type == Portal ? po : type == Morph ? m : f);
    for (int i = 0; i < 5; ++i) p[i] = s[i];
}

// ---------------------------------------------------------------- mapeos 0..1 -> unidades reales
inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }
inline float expMap (float v, float lo, float hi) { return lo * std::pow (hi / lo, v); }

// GRAIN
inline float grainSizeMs (float v)    { return expMap (v, 5.0f, 500.0f); }
inline float grainDensity (float v)   { return expMap (v, 2.0f, 120.0f); }   // granos / s
inline float grainPositionMs (float v){ return v * v * 2000.0f; }            // hasta 2 s atras
inline float grainFadeFrac (float v)  { return 0.05f + 0.45f * v; }          // suavidad de la ventana

// PORTAL
inline float portalDelayMs (float v)  { return 50.0f + v * 950.0f; }
inline float portalCutoffHz (float v) { return expMap (v, 300.0f, 16000.0f); }
inline float portalLenMs (float v)    { return expMap (v, 100.0f, 1200.0f); }
inline float portalGlideSt (float v)  { return v * 12.0f; }
inline float portalFeedback (float v) { return v * 0.88f; }

// MORPH
struct MorphState { const char* name; float semis; float reverse; float sizeMul; float cutoff; };
constexpr int kNumMorphStates = 8;
inline const MorphState& morphState (int i)
{
    static const MorphState s[kNumMorphStates] = {
        { "Clean",      0.0f, 0.0f, 1.0f, 18000.0f },
        { "Octave Up", 12.0f, 0.0f, 0.8f, 18000.0f },
        { "Octave Dn",-12.0f, 0.0f, 1.2f, 12000.0f },
        { "Fifth Up",   7.0f, 0.0f, 1.0f, 18000.0f },
        { "Reverse",    0.0f, 1.0f, 1.3f, 16000.0f },
        { "Glass",     19.0f, 0.0f, 0.6f, 18000.0f },
        { "Dark Cloud",-5.0f, 0.0f, 2.2f,  1800.0f },
        { "Smear",      0.0f, 0.5f, 3.0f,  7000.0f } };
    return s[std::max (0, std::min (kNumMorphStates - 1, i))];
}
inline int morphStateIndex (float v) { return std::min (kNumMorphStates - 1, (int) (v * kNumMorphStates)); }
inline float morphSmoothMs (float v)  { return 5.0f + v * v * 3000.0f; }

// FRACTURE
constexpr int kNumSplits = 7;
inline int fractureSplit (float v)
{
    static const int s[kNumSplits] = { 1, 2, 3, 4, 6, 8, 16 };
    return s[std::min (kNumSplits - 1, (int) (v * kNumSplits))];
}
constexpr int kNumPatterns = 5;
inline const char* fracturePatternName (int i)
{
    static const char* n[kNumPatterns] = { "Stutter", "Reverse", "Shuffle", "Ping-Pong", "Scramble" };
    return n[std::max (0, std::min (kNumPatterns - 1, i))];
}
inline int fracturePattern (float v) { return std::min (kNumPatterns - 1, (int) (v * kNumPatterns)); }

// ---------------------------------------------------------------- Sync global
constexpr int kNumSyncModes = 6;
inline const char* syncName (int i)
{
    static const char* n[kNumSyncModes] = { "Free", "1/2", "1/4", "1/8", "1/16", "1/32" };
    return n[std::max (0, std::min (kNumSyncModes - 1, i))];
}
// duracion de la division en pulsos de negra (0 = libre)
inline double syncBeats (int i)
{
    static const double b[kNumSyncModes] = { 0.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
    return b[std::max (0, std::min (kNumSyncModes - 1, i))];
}

// ---------------------------------------------------------------- texto de los valores
inline std::string fmt (const char* f, double a, double b = 0.0)
{
    char buf[64];
    std::snprintf (buf, sizeof (buf), f, a, b);
    return buf;
}

inline std::string paramText (int type, int i, float v)
{
    const int pct = (int) std::lround (v * 100.0f);
    switch (type)
    {
        case Grain:
            switch (i) {
                case 0: return fmt ("%.0f ms", grainSizeMs (v));
                case 1: return fmt ("%.0f /s", grainDensity (v));
                case 2: return fmt ("%.0f ms", grainPositionMs (v));
                default: return std::to_string (pct) + "%"; }
        case Portal:
            switch (i) {
                case 0: return fmt ("%.0f ms", portalDelayMs (v));
                case 1: return fmt ("%.0f Hz", portalCutoffHz (v));
                case 2: return fmt ("%.0f ms", portalLenMs (v));
                case 3: return fmt ("%.1f st", portalGlideSt (v));
                default: return std::to_string (pct) + "%"; }
        case Morph:
            switch (i) {
                case 1: case 2: return morphState (morphStateIndex (v)).name;
                case 3: return fmt ("%.0f ms", morphSmoothMs (v));
                default: return std::to_string (pct) + "%"; }
        case Fracture:
            switch (i) {
                case 1: return "1/" + std::to_string (fractureSplit (v));
                case 4: return fracturePatternName (fracturePattern (v));
                default: return std::to_string (pct) + "%"; }
        default: break;
    }
    return std::to_string (pct) + "%";
}

// ---------------------------------------------------------------- estructuras que viajan al motor
struct SlotParams
{
    int type = Empty;
    bool bypass = false;
    float mix = 1.0f;
    float p[kParamsPerModule] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
};

struct ChainConfig
{
    int count = 0;                // modulos activos en la cadena
    int order[kMaxSlots] = {};    // order[k] = indice de slot en la posicion k
    SlotParams slots[kMaxSlots];
};

struct GlobalParams
{
    float inputDb = 0.0f, outputDb = 0.0f, dryWet = 1.0f;
    int quality = Normal;
    int sync = 3; // 1/8
};

struct Transport
{
    double bpm = 120.0;
    double ppq = 0.0;
    bool playing = false;
    bool ppqValid = false;
};
} // namespace vortex

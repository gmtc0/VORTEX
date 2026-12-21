// VORTEX - motor DSP. C++ estandar puro (sin JUCE).
#pragma once
#include "VortexParams.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace vortex
{
constexpr int kChunk = 512;      // el motor procesa en trozos de este tamano
constexpr int kMaxVoices = 64;   // granos simultaneos por modulo (maximo)

// Generador aleatorio rapido y reproducible (sin asignaciones de memoria).
struct Rng
{
    uint32_t s = 0x1234567u;
    void seed (uint32_t v) { s = v ? v : 0x9E3779B9u; }
    uint32_t nextU() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float next01() { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }
    float nextBi() { return next01() * 2.0f - 1.0f; }
};

// Datos que el motor publica (sin bloqueos) para que el visualizador muestre
// lo que realmente esta pasando en el audio.
struct VisualTap
{
    static constexpr int kScope = 1024;
    std::array<std::atomic<float>, kScope> scope;
    std::atomic<int> scopeWrite { 0 };
    std::atomic<uint32_t> grainCount { 0 };
    std::atomic<float> lastPan { 0.0f }, lastPitch { 0.0f }, lastSize { 0.0f };
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f };

    VisualTap() { for (auto& s : scope) s.store (0.0f, std::memory_order_relaxed); }
};

// Un modulo de la cadena. Cada slot tiene su propio buffer circular y puede
// comportarse como GRAIN, PORTAL, MORPH o FRACTURE segun SlotParams::type.
class ModuleSlot
{
public:
    void prepare (double sampleRate);
    void reset();
    void goIdle() { idle = true; mixSm = 0.0f; }
    // Procesa "in place" L/R (n <= kChunk muestras).
    void process (float* L, float* R, int n, const SlotParams& sp, const GlobalParams& gp,
                  const Transport& tp, VisualTap* tap, uint32_t salt);

private:
    struct GrainVoice
    {
        bool active = false;
        double pos = 0.0, inc = 1.0, incMul = 1.0;
        int age = 0, len = 1, fadeLen = 1;
        float gL = 1.0f, gR = 1.0f, amp = 1.0f;
    };

    void resetState();
    bool spawn (double delay, int len, double ratio, bool reverse, double endRatio,
                float fadeFrac, float pan, float amp, int maxVoices, VisualTap* tap);
    void renderGrains (int maxVoices, float& outL, float& outR);
    void processGrain (const SlotParams&, const GlobalParams&, int n, const float* L, const float* R,
                       VisualTap*);
    void processPortal (const SlotParams&, const GlobalParams&, int n, const float* L, const float* R,
                        VisualTap*);
    void processMorph (const SlotParams&, const GlobalParams&, int n, const float* L, const float* R,
                       VisualTap*);
    void processFracture (const SlotParams&, const GlobalParams&, const Transport&, int n,
                          const float* L, const float* R, uint32_t salt);
    void beginSlice (int offset);
    void startSub();

    inline void writeInput (float l, float r)
    {
        bufL[(size_t) (wc & mask)] = l;
        bufR[(size_t) (wc & mask)] = r;
        ++wc;
    }

    double sr = 48000.0;
    int bufLen = 0;
    int64_t mask = 0, wc = 0; // wc = muestras escritas; la ultima es wc-1
    std::vector<float> bufL, bufR, wetL, wetR;
    int lastType = -1;
    bool idle = true;
    float mixSm = 0.0f;
    Rng rng;

    // granos
    std::array<GrainVoice, kMaxVoices> voices;
    double spawnTimer = 0.0;

    // portal
    std::vector<float> combL, combR;
    int combPosL = 0, combPosR = 0, combLenL = 1, combLenR = 1;
    float combDampL = 0.0f, combDampR = 0.0f, lpL = 0.0f, lpR = 0.0f;

    // morph
    float morphSm = 0.0f;

    // fracture
    int curSliceLen = 0, sliceCounter = 0, subLen = 1, subCounter = 0, subIndex = 0, nSub = 1;
    int64_t sliceIdx = 0, sliceW0 = 0, stutterStart = 0, fragPos = 0;
    int fragInc = 1;
    bool fractured = false, fragActive = false, hostSynced = false;
    float fragGL = 1.0f, fragGR = 1.0f, liveGain = 1.0f, liveTarget = 1.0f;
    uint32_t seedSalt = 0;
    // parametros de fracture vigentes
    float fAmt = 0.0f, fScatter = 0.0f, fRebuild = 0.0f;
    int fPattern = 0, fSplit = 1;
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate);
    void reset();
    void process (float* L, float* R, int n, const ChainConfig& chain, const GlobalParams& gp,
                  const Transport& tp);

    VisualTap tap;

private:
    void processChunk (float* L, float* R, int n, const ChainConfig&, const GlobalParams&, const Transport&);

    double sr = 48000.0;
    std::array<std::unique_ptr<ModuleSlot>, kMaxSlots> slots;
    std::array<float, kChunk> dryL {}, dryR {};
    float inSm = 1.0f, outSm = 1.0f, wetSm = 1.0f;
    int scopeDecim = 0;
    float scopeAcc = 0.0f;
};
} // namespace vortex

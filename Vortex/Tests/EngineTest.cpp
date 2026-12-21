// Test offline del motor VORTEX: sin NaN, sin clipping duro, sin silencio inesperado,
// y renderiza WAVs de demostracion de los presets de fabrica.
#include "../Source/FactoryPresets.h"
#include "../Source/VortexEngine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <random>
#include <vector>

using namespace vortex;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

// Senal de prueba: bombo + sintetizador + ruido corto, estereo.
static void makeTestSignal (std::vector<float>& L, std::vector<float>& R, double sr, double seconds)
{
    const size_t n = (size_t) (sr * seconds);
    L.assign (n, 0.0f); R.assign (n, 0.0f);
    std::mt19937 rng (42);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        const double beat = std::fmod (t, 0.5);               // 120 bpm
        const float kick = (float) (std::sin (2 * M_PI * (50.0 + 120.0 * std::exp (-beat * 30.0)) * beat) * std::exp (-beat * 8.0));
        const float lead = (float) (0.25 * std::sin (2 * M_PI * 440.0 * t) * (std::fmod (t, 2.0) < 1.0 ? 1.0 : 0.0)
                                    + 0.15 * std::sin (2 * M_PI * 659.25 * t) * (std::fmod (t, 2.0) >= 1.0 ? 1.0 : 0.0));
        const float hat = (std::fmod (t + 0.25, 0.5) < 0.03) ? 0.2f * u (rng) : 0.0f;
        L[i] = 0.7f * kick + lead + hat;
        R[i] = 0.7f * kick + 0.9f * lead + hat * 0.8f;
    }
}

static void writeWav (const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    std::ofstream f (path, std::ios::binary);
    const uint32_t frames = (uint32_t) L.size(), dataBytes = frames * 4, riff = 36 + dataBytes, fmtLen = 16, rate = (uint32_t) sr, byteRate = rate * 4;
    const uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    f.write ("RIFF", 4); f.write ((const char*) &riff, 4); f.write ("WAVEfmt ", 8);
    f.write ((const char*) &fmtLen, 4); f.write ((const char*) &pcm, 2); f.write ((const char*) &ch, 2);
    f.write ((const char*) &rate, 4); f.write ((const char*) &byteRate, 4); f.write ((const char*) &align, 2);
    f.write ((const char*) &bits, 2); f.write ("data", 4); f.write ((const char*) &dataBytes, 4);
    for (size_t i = 0; i < L.size(); ++i)
    {
        const int16_t a = (int16_t) (std::max (-1.0f, std::min (1.0f, L[i])) * 32767.0f);
        const int16_t b = (int16_t) (std::max (-1.0f, std::min (1.0f, R[i])) * 32767.0f);
        f.write ((const char*) &a, 2); f.write ((const char*) &b, 2);
    }
}

struct Stats { double rms = 0, peak = 0; bool bad = false; };
static Stats measure (const std::vector<float>& L, const std::vector<float>& R, size_t from = 0)
{
    Stats s; double acc = 0;
    for (size_t i = from; i < L.size(); ++i)
    {
        if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) s.bad = true;
        s.peak = std::max ({ s.peak, (double) std::fabs (L[i]), (double) std::fabs (R[i]) });
        acc += 0.5 * (L[i] * L[i] + R[i] * R[i]);
    }
    s.rms = std::sqrt (acc / (double) std::max<size_t> (1, L.size() - from));
    return s;
}

static ChainConfig chainFromPreset (const FactoryPreset& fp)
{
    ChainConfig c;
    c.count = fp.count;
    for (int i = 0; i < fp.count; ++i)
    {
        c.order[i] = i;
        c.slots[i].type = fp.slots[i].type;
        c.slots[i].mix = fp.slots[i].mix;
        for (int k = 0; k < 5; ++k) c.slots[i].p[k] = fp.slots[i].p[k];
    }
    return c;
}

static void render (std::vector<float>& L, std::vector<float>& R, double sr, const ChainConfig& cfg, GlobalParams gp,
                    bool withTransport, int blockSize)
{
    Engine e; e.prepare (sr);
    Transport tp; tp.bpm = 120.0; tp.playing = withTransport; tp.ppqValid = withTransport;
    size_t pos = 0;
    while (pos < L.size())
    {
        const int n = (int) std::min<size_t> ((size_t) blockSize, L.size() - pos);
        tp.ppq = (double) pos / sr * 2.0; // 120 bpm = 2 negras/s
        e.process (L.data() + pos, R.data() + pos, n, cfg, gp, tp);
        pos += (size_t) n;
    }
}

int main (int argc, char** argv)
{
    const char* outDir = argc > 1 ? argv[1] : ".";
    const double sr = 48000.0;
    std::vector<float> inL, inR;
    makeTestSignal (inL, inR, sr, 8.0);
    const Stats inStats = measure (inL, inR);
    std::printf ("Entrada: rms %.3f peak %.3f\n", inStats.rms, inStats.peak);

    // 1) cada modulo por separado, en varios tamanos de bloque (incluye 1 y 4096)
    for (int type = Grain; type <= Fracture; ++type)
    {
        for (int bs : { 1, 64, 480, 1000, 4096 })
        {
            auto L = inL, R = inR;
            ChainConfig c; c.count = 1; c.order[0] = 0; c.slots[0].type = type; c.slots[0].mix = 1.0f;
            defaultParams (type, c.slots[0].p);
            const size_t len = bs == 1 ? 48000 : L.size(); // bloque de 1 es lento: solo 1 s
            L.resize (len); R.resize (len);
            render (L, R, sr, c, GlobalParams {}, true, bs);
            const Stats s = measure (L, R, 24000);
            CHECK (! s.bad, "%s bs=%d produjo NaN/inf", moduleName (type), bs);
            CHECK (s.peak <= 1.0001, "%s bs=%d peak %.3f > 1", moduleName (type), bs, s.peak);
            CHECK (s.rms > 0.01, "%s bs=%d casi silencio (rms %.4f)", moduleName (type), bs, s.rms);
            if (bs == 480)
                std::printf ("%-9s rms %.3f peak %.3f\n", moduleName (type), s.rms, s.peak);
        }
    }

    // 2) presets de fabrica -> WAV + comprobaciones
    for (const auto& fp : factoryPresets())
    {
        auto L = inL, R = inR;
        GlobalParams gp; gp.dryWet = fp.dryWet; gp.sync = fp.sync; gp.quality = High;
        render (L, R, sr, chainFromPreset (fp), gp, true, 512);
        const Stats s = measure (L, R, 24000);
        std::printf ("preset %-18s rms %.3f peak %.3f\n", fp.name, s.rms, s.peak);
        CHECK (! s.bad, "preset %s NaN", fp.name);
        CHECK (s.peak <= 1.0001, "preset %s clip %.3f", fp.name, s.peak);
        CHECK (s.rms > 0.01 && s.rms < 0.9, "preset %s nivel raro %.3f", fp.name, s.rms);
        std::string name = std::string (outDir) + "/vortex_" + fp.name + ".wav";
        for (auto& ch : name) if (ch == ' ') ch = '_';
        writeWav (name.c_str(), L, R, (int) sr);
    }
    // entrada de referencia
    writeWav ((std::string (outDir) + "/vortex_00_entrada.wav").c_str(), inL, inR, (int) sr);

    // 3) el orden importa: PORTAL->MORPH != MORPH->PORTAL
    {
        ChainConfig a, b;
        a.count = b.count = 2;
        a.slots[0].type = Portal; b.slots[0].type = Morph;
        a.slots[1].type = Morph;  b.slots[1].type = Portal;
        for (int i = 0; i < 2; ++i) { defaultParams (a.slots[i].type, a.slots[i].p); defaultParams (b.slots[i].type, b.slots[i].p); }
        a.slots[1].p[0] = b.slots[0].p[0] = 0.9f;
        a.order[0] = 0; a.order[1] = 1; b.order[0] = 0; b.order[1] = 1;
        auto La = inL, Ra = inR, Lb = inL, Rb = inR;
        render (La, Ra, sr, a, GlobalParams {}, true, 512);
        render (Lb, Rb, sr, b, GlobalParams {}, true, 512);
        double diff = 0;
        for (size_t i = 0; i < La.size(); ++i) diff += std::fabs (La[i] - Lb[i]);
        std::printf ("diferencia por orden de cadena: %.1f\n", diff);
        CHECK (diff > 100.0, "el orden de la cadena no cambia el sonido");
    }


    // 3b) MORPH Clean -> Octave Up debe mover una senal de 440 Hz hacia 880 Hz
    {
        auto goertzel = [] (const std::vector<float>& x, size_t from, double f, double fs)
        {
            const double w = 2.0 * M_PI * f / fs, coeff = 2.0 * std::cos (w);
            double s1 = 0, s2 = 0;
            for (size_t i = from; i < x.size(); ++i) { const double s = x[i] + coeff * s1 - s2; s2 = s1; s1 = s; }
            return std::sqrt (s1 * s1 + s2 * s2 - coeff * s1 * s2) / (double) (x.size() - from);
        };
        std::vector<float> L ((size_t) (sr * 3)), R;
        for (size_t i = 0; i < L.size(); ++i) L[i] = 0.5f * (float) std::sin (2.0 * M_PI * 440.0 * (double) i / sr);
        R = L;
        ChainConfig c; c.count = 1; c.order[0] = 0; c.slots[0].type = Morph; c.slots[0].mix = 1.0f;
        c.slots[0].p[0] = 1.0f; c.slots[0].p[1] = ms (0); c.slots[0].p[2] = ms (1); c.slots[0].p[3] = 0.0f; c.slots[0].p[4] = 0.0f;
        render (L, R, sr, c, GlobalParams {}, false, 512);
        const double a440 = goertzel (L, 48000, 440.0, sr), a880 = goertzel (L, 48000, 880.0, sr);
        std::printf ("morph octave-up: 440Hz=%.4f 880Hz=%.4f\n", a440, a880);
        CHECK (a880 > 4.0 * a440, "MORPH Octave Up no sube una octava");
    }

    // 3c) FRACTURE al 0 % deja pasar la senal sin tocarla
    {
        auto L = inL, R = inR;
        ChainConfig c; c.count = 1; c.order[0] = 0; c.slots[0].type = Fracture; c.slots[0].mix = 1.0f;
        defaultParams (Fracture, c.slots[0].p); c.slots[0].p[0] = 0.0f;
        render (L, R, sr, c, GlobalParams {}, true, 300);
        double diff = 0;
        for (size_t i = 48000; i < L.size(); ++i)
            if (std::fabs (inL[i]) < 0.79f) diff = std::max (diff, (double) std::fabs (L[i] - inL[i]));
        CHECK (diff < 1.0e-4, "FRACTURE 0%% no es transparente (dif %.5f)", diff);
    }

    // 3d) FRACTURE al 100 % cambia el audio de verdad
    {
        auto L = inL, R = inR;
        ChainConfig c; c.count = 1; c.order[0] = 0; c.slots[0].type = Fracture; c.slots[0].mix = 1.0f;
        defaultParams (Fracture, c.slots[0].p); c.slots[0].p[0] = 1.0f; c.slots[0].p[3] = 0.0f; c.slots[0].p[4] = 0.5f;
        render (L, R, sr, c, GlobalParams {}, true, 512);
        double diff = 0;
        for (size_t i = 48000; i < L.size(); ++i) diff += std::fabs (L[i] - inL[i]);
        std::printf ("fracture 100%%: diferencia %.0f\n", diff);
        CHECK (diff > 500.0, "FRACTURE 100%% no modifica el audio");
    }

    // 4) con dry/wet = 0 la salida debe ser la entrada (el limitador suave solo actua >0.8)
    {
        auto L = inL, R = inR;
        ChainConfig c = chainFromPreset (factoryPresets()[3]);
        GlobalParams gp; gp.dryWet = 0.0f;
        render (L, R, sr, c, gp, true, 512);
        double diff = 0;
        for (size_t i = 48000; i < L.size(); ++i)
            if (std::fabs (inL[i]) < 0.79f) diff = std::max (diff, (double) std::fabs (L[i] - inL[i]));
        CHECK (diff < 1.0e-4, "dry/wet=0 no es transparente (dif %.5f)", diff);
    }

    // 5) fuzz: parametros aleatorios, cadenas aleatorias, bloques aleatorios, con y sin transporte
    {
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        for (int round = 0; round < 40; ++round)
        {
            Engine e; e.prepare (round % 2 ? 44100.0 : 96000.0);
            const double fsr = round % 2 ? 44100.0 : 96000.0;
            Transport tp; tp.bpm = 40.0 + 200.0 * u (rng); tp.playing = round % 3 != 0; tp.ppqValid = tp.playing;
            double ppq = 100.0 * u (rng);
            for (int blk = 0; blk < 120; ++blk)
            {
                ChainConfig c; c.count = 1 + (int) (u (rng) * 7.99f);
                int perm[kMaxSlots]; for (int i = 0; i < kMaxSlots; ++i) perm[i] = i;
                std::shuffle (perm, perm + kMaxSlots, rng);
                for (int i = 0; i < kMaxSlots; ++i)
                {
                    c.order[i] = perm[i];
                    SlotParams& s = c.slots[i];
                    s.type = (int) (u (rng) * 5.0f) % 5; s.bypass = u (rng) < 0.1f; s.mix = u (rng);
                    for (int k = 0; k < 5; ++k) s.p[k] = u (rng) < 0.2f ? (u (rng) < 0.5f ? 0.0f : 1.0f) : u (rng);
                }
                GlobalParams gp; gp.inputDb = -24 + 48 * u (rng); gp.outputDb = -24 + 36 * u (rng);
                gp.dryWet = u (rng); gp.quality = (int) (u (rng) * 2.99f); gp.sync = (int) (u (rng) * 5.99f);
                const int n = 1 + (int) (u (rng) * 1500.0f);
                std::vector<float> L ((size_t) n), R ((size_t) n);
                for (int i = 0; i < n; ++i) { L[(size_t) i] = 0.9f * (u (rng) * 2 - 1); R[(size_t) i] = 0.9f * (u (rng) * 2 - 1); }
                tp.ppq = ppq;
                e.process (L.data(), R.data(), n, c, gp, tp);
                ppq += (double) n / fsr * tp.bpm / 60.0;
                const Stats s = measure (L, R);
                CHECK (! s.bad, "fuzz round %d blk %d NaN", round, blk);
                CHECK (s.peak <= 1.0001, "fuzz round %d blk %d peak %.3f", round, blk, s.peak);
                if (s.bad || s.peak > 1.0001) break;
            }
        }
        std::printf ("fuzz terminado\n");
    }

    std::printf (failures == 0 ? "\nTODAS LAS PRUEBAS OK\n" : "\n%d FALLOS\n", failures);
    return failures == 0 ? 0 : 1;
}

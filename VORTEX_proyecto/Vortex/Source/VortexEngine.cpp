#include "VortexEngine.h"
#include <cstring>

namespace vortex
{
namespace
{
constexpr int kFadeN = 256;
const std::array<float, kFadeN + 1>& fadeTable()
{
    static const auto t = []
    {
        std::array<float, kFadeN + 1> a {};
        for (int i = 0; i <= kFadeN; ++i)
            a[(size_t) i] = 0.5f - 0.5f * std::cos (3.14159265358979f * (float) i / (float) kFadeN);
        return a;
    }();
    return t;
}

inline float onePoleCoef (double fc, double sr)
{
    fc = std::max (10.0, std::min (fc, sr * 0.45));
    return (float) (1.0 - std::exp (-6.283185307179586 * fc / sr));
}

inline int maxVoicesFor (int quality)
{
    return quality == Eco ? 16 : (quality == High ? kMaxVoices : 32);
}

inline float softLimit (float x)
{
    const float a = std::fabs (x);
    if (a < 0.8f) return x;
    const float s = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f);
    return x < 0.0f ? -s : s;
}
} // namespace

// =========================================================================== ModuleSlot
void ModuleSlot::prepare (double sampleRate)
{
    sr = sampleRate;
    int len = 1;
    while ((double) len < sr * 4.0 + 8192.0) len <<= 1;
    bufLen = len;
    mask = len - 1;
    bufL.assign ((size_t) len, 0.0f);
    bufR.assign ((size_t) len, 0.0f);
    wetL.assign ((size_t) kChunk, 0.0f);
    wetR.assign ((size_t) kChunk, 0.0f);
    const int combMax = (int) (0.08 * sr) + 8;
    combL.assign ((size_t) combMax, 0.0f);
    combR.assign ((size_t) combMax, 0.0f);
    combLenL = std::max (8, (int) (0.0313 * sr));
    combLenR = std::max (8, (int) (0.0379 * sr));
    fadeTable();
    resetState();
    lastType = -1;
    idle = true;
}

void ModuleSlot::reset() { resetState(); lastType = -1; idle = true; }

void ModuleSlot::resetState()
{
    std::fill (bufL.begin(), bufL.end(), 0.0f);
    std::fill (bufR.begin(), bufR.end(), 0.0f);
    std::fill (combL.begin(), combL.end(), 0.0f);
    std::fill (combR.begin(), combR.end(), 0.0f);
    for (auto& v : voices) v.active = false;
    wc = 0;
    spawnTimer = 0.0;
    combPosL = combPosR = 0;
    combDampL = combDampR = lpL = lpR = 0.0f;
    morphSm = 0.0f;
    curSliceLen = sliceCounter = subCounter = subIndex = 0;
    subLen = 1; nSub = 1;
    sliceIdx = -1;
    fractured = fragActive = hostSynced = false;
    liveGain = liveTarget = 1.0f;
    rng.seed (0xC0FFEEu + seedSalt * 7919u);
}

bool ModuleSlot::spawn (double delay, int len, double ratio, bool reverse, double endRatio,
                        float fadeFrac, float pan, float amp, int maxVoices, VisualTap* tap)
{
    int slot = -1;
    for (int i = 0; i < maxVoices; ++i)
        if (! voices[(size_t) i].active) { slot = i; break; }
    if (slot < 0) return false;

    const double margin = 16.0;
    const double maxRatio = std::max (ratio, endRatio);
    const double safeLen = (double) bufLen - 64.0;
    double d = std::max (delay, margin);
    double L = (double) std::max (32, len);

    if (! reverse)
    {
        d = std::min (d, safeLen);
        if (maxRatio > 1.0) L = std::min (L, (d - margin) / (maxRatio - 1.0));
        d = std::max (d, L * (maxRatio - 1.0) + margin);
    }
    else
    {
        if (d + L * maxRatio > safeLen) d = margin;
        L = std::min (L, (safeLen - d) / maxRatio);
    }
    const int lenI = std::max (32, (int) L);

    GrainVoice& g = voices[(size_t) slot];
    g.active = true;
    g.pos = (double) (wc - 1) - d;
    g.inc = reverse ? -ratio : ratio;
    g.incMul = (std::fabs (endRatio - ratio) < 1.0e-9) ? 1.0 : std::pow (endRatio / ratio, 1.0 / (double) lenI);
    g.age = 0;
    g.len = lenI;
    g.fadeLen = std::max (1, (int) ((float) lenI * fadeFrac));
    g.gL = std::min (1.0f, 1.0f - pan);
    g.gR = std::min (1.0f, 1.0f + pan);
    g.amp = amp;

    if (tap != nullptr)
    {
        tap->lastPan.store (pan, std::memory_order_relaxed);
        tap->lastPitch.store ((float) std::log2 (ratio), std::memory_order_relaxed);
        tap->lastSize.store ((float) lenI / (float) sr, std::memory_order_relaxed);
        tap->grainCount.fetch_add (1, std::memory_order_relaxed);
    }
    return true;
}

void ModuleSlot::renderGrains (int maxVoices, float& outL, float& outR)
{
    const auto& tab = fadeTable();
    float aL = 0.0f, aR = 0.0f;
    for (int vi = 0; vi < maxVoices; ++vi)
    {
        GrainVoice& g = voices[(size_t) vi];
        if (! g.active) continue;

        const int64_t i0 = (int64_t) std::floor (g.pos);
        const float fr = (float) (g.pos - (double) i0);
        const size_t a0 = (size_t) (i0 & mask), a1 = (size_t) ((i0 + 1) & mask);
        const float sL = bufL[a0] + fr * (bufL[a1] - bufL[a0]);
        const float sR = bufR[a0] + fr * (bufR[a1] - bufR[a0]);

        float w = 1.0f;
        if (g.age < g.fadeLen)
            w = tab[(size_t) ((float) g.age / (float) g.fadeLen * (float) kFadeN)];
        else if (g.age >= g.len - g.fadeLen)
            w = tab[(size_t) std::max (0.0f, (float) (g.len - g.age) / (float) g.fadeLen * (float) kFadeN)];

        aL += sL * w * g.gL * g.amp;
        aR += sR * w * g.gR * g.amp;

        g.pos += g.inc;
        g.inc *= g.incMul;
        if (++g.age >= g.len) g.active = false;
    }
    outL = aL;
    outR = aR;
}

// ----------------------------------------------------------------------- GRAIN
void ModuleSlot::processGrain (const SlotParams& sp, const GlobalParams& gp, int n, const float* L,
                               const float* R, VisualTap* tap)
{
    const int maxV = maxVoicesFor (gp.quality);
    const double sizeS = grainSizeMs (sp.p[0]) * 0.001 * sr;
    const double dens = grainDensity (sp.p[1]);
    const double interval = sr / dens;
    const double delayBase = grainPositionMs (sp.p[2]) * 0.001 * sr;
    const float random = sp.p[3];
    const float fadeFrac = grainFadeFrac (sp.p[4]);
    const double cw = std::max (1.0, dens * (sizeS / sr) * (1.0 - fadeFrac));
    const float norm = lerpf ((float) (1.0 / cw), (float) (1.0 / std::sqrt (cw)), random);

    for (int i = 0; i < n; ++i)
    {
        writeInput (L[i], R[i]);
        spawnTimer -= 1.0;
        if (spawnTimer <= 0.0)
        {
            const int len = (int) (sizeS * (1.0 + 0.5 * random * rng.nextBi()));
            const double delay = delayBase + (double) random * 0.6 * sr * rng.next01();
            spawn (delay, len, 1.0, false, 1.0, fadeFrac, random * rng.nextBi(), norm, maxV, tap);
            spawnTimer += std::max (1.0, interval * (1.0 + 0.8 * random * rng.nextBi()));
        }
        renderGrains (maxV, wetL[(size_t) i], wetR[(size_t) i]);
    }
}

// ----------------------------------------------------------------------- PORTAL
void ModuleSlot::processPortal (const SlotParams& sp, const GlobalParams& gp, int n, const float* L,
                                const float* R, VisualTap* tap)
{
    const int maxV = maxVoicesFor (gp.quality);
    const double len = portalLenMs (sp.p[2]) * 0.001 * sr;
    const double interval = len / 3.0;
    const double delayBase = portalDelayMs (sp.p[0]) * 0.001 * sr;
    const float depth = sp.p[0];
    const double glide = portalGlideSt (sp.p[3]);
    const float fb = portalFeedback (sp.p[4]);
    const float lpCoef = onePoleCoef (portalCutoffHz (sp.p[1]), sr);
    const float openGain = lerpf (0.55f, 1.0f, sp.p[1]);
    const float outScale = 1.15f * openGain * (1.0f - 0.6f * fb);

    for (int i = 0; i < n; ++i)
    {
        writeInput (L[i], R[i]);
        spawnTimer -= 1.0;
        if (spawnTimer <= 0.0)
        {
            const int glen = (int) (len * (1.0 + 0.15 * rng.nextBi()));
            const double delay = delayBase * (1.0 + 0.3 * rng.nextBi());
            const double r0 = std::pow (2.0, (rng.next01() < 0.5f ? 1.0 : -1.0) * glide / 12.0);
            spawn (delay, glen, r0, true, 1.0, 0.5f, depth * rng.nextBi(), 1.0f, maxV, tap);
            spawnTimer += std::max (1.0, interval * (1.0 + 0.2 * rng.nextBi()));
        }
        float cl, cr;
        renderGrains (maxV, cl, cr);

        lpL += lpCoef * (cl - lpL);
        lpR += lpCoef * (cr - lpR);

        // resonancia: peine con realimentacion y amortiguacion
        const float yl = combL[(size_t) combPosL], yr = combR[(size_t) combPosR];
        combDampL += 0.45f * (yl - combDampL);
        combDampR += 0.45f * (yr - combDampR);
        const float nl = lpL + fb * std::tanh (combDampL);
        const float nr = lpR + fb * std::tanh (combDampR);
        combL[(size_t) combPosL] = nl;
        combR[(size_t) combPosR] = nr;
        if (++combPosL >= combLenL) combPosL = 0;
        if (++combPosR >= combLenR) combPosR = 0;

        wetL[(size_t) i] = nl * outScale;
        wetR[(size_t) i] = nr * outScale;
    }
}

// ----------------------------------------------------------------------- MORPH
void ModuleSlot::processMorph (const SlotParams& sp, const GlobalParams& gp, int n, const float* L,
                               const float* R, VisualTap* tap)
{
    const int maxV = maxVoicesFor (gp.quality);
    const MorphState& src = morphState (morphStateIndex (sp.p[1]));
    const MorphState& dst = morphState (morphStateIndex (sp.p[2]));
    const float target = sp.p[0];
    const float var = sp.p[4];
    const float smCoef = (float) (1.0 - std::exp (-1.0 / (morphSmoothMs (sp.p[3]) * 0.001 * sr)));
    const double baseLen = 0.090 * sr;

    for (int i = 0; i < n; ++i)
    {
        writeInput (L[i], R[i]);
        morphSm += smCoef * (target - morphSm);

        spawnTimer -= 1.0;
        if (spawnTimer <= 0.0)
        {
            const float mg = std::max (0.0f, std::min (1.0f, morphSm + var * 0.6f * rng.nextBi()));
            const double st = (double) lerpf (src.semis, dst.semis, mg);
            const double ratio = std::pow (2.0, st / 12.0);
            const bool rev = rng.next01() < lerpf (src.reverse, dst.reverse, mg);
            const double sizeMul = std::pow ((double) (dst.sizeMul / src.sizeMul), (double) mg) * src.sizeMul;
            const int len = (int) (baseLen * sizeMul);
            const double delay = rev ? 0.030 * sr : 0.040 * sr;
            spawn (delay, len, ratio, rev, ratio, 0.5f, var * 0.5f * rng.nextBi(), 0.5f, maxV, tap);
            spawnTimer += std::max (1.0, (baseLen * sizeMul) * 0.25 * (1.0 + 0.1 * rng.nextBi()));
        }
        float cl, cr;
        renderGrains (maxV, cl, cr);

        // filtro suavizado entre los dos estados
        const double cutoff = std::pow ((double) (dst.cutoff / src.cutoff), (double) morphSm) * src.cutoff;
        const float c = onePoleCoef (cutoff, sr);
        lpL += c * (cl - lpL);
        lpR += c * (cr - lpR);
        wetL[(size_t) i] = lpL;
        wetR[(size_t) i] = lpR;
    }
}

// ----------------------------------------------------------------------- FRACTURE
void ModuleSlot::beginSlice (int offset)
{
    sliceCounter = std::max (0, offset);
    rng.seed ((uint32_t) (sliceIdx * 2654435761ULL) ^ (seedSalt * 40503u) ^ 0xA5A5A5u);
    fractured = rng.next01() < fAmt;

    nSub = std::max (1, std::min (fSplit, curSliceLen / 64));
    subLen = std::max (32, curSliceLen / nSub);
    subIndex = std::min (nSub - 1, sliceCounter / subLen);
    subCounter = sliceCounter - subIndex * subLen;
    sliceW0 = wc - sliceCounter;
    stutterStart = sliceW0 - subLen;
    liveTarget = fractured ? fRebuild * 0.6f : 1.0f;
    fragActive = false;
    if (fractured) startSub();
}

void ModuleSlot::startSub()
{
    int k = 0;
    bool rev = false, gate = true;
    switch (fPattern)
    {
        case 0: k = 0; break;
        case 1: k = nSub - 1 - subIndex; rev = true; break;
        case 2: k = std::min (nSub - 1, (int) (rng.next01() * (float) nSub)); break;
        case 3: k = subIndex; rev = (subIndex & 1) != 0; break;
        default:
            k = std::min (nSub - 1, (int) (rng.next01() * (float) nSub));
            rev = rng.next01() < 0.5f;
            gate = rng.next01() > 0.25f;
            break;
    }
    int64_t s0 = (fPattern == 0) ? stutterStart : sliceW0 - curSliceLen + (int64_t) k * subLen;
    s0 -= (int64_t) (rng.next01() * fScatter * 2.0f * (float) curSliceLen);

    const int64_t hi = wc - subLen - 4;
    const int64_t lo = wc + subLen - bufLen + 8;
    s0 = std::max (lo, std::min (hi, s0));

    fragPos = rev ? s0 + subLen - 1 : s0;
    fragInc = rev ? -1 : 1;
    fragActive = gate;
    const float pan = fScatter * rng.nextBi();
    fragGL = std::min (1.0f, 1.0f - pan);
    fragGR = std::min (1.0f, 1.0f + pan);
}

void ModuleSlot::processFracture (const SlotParams& sp, const GlobalParams& gp, const Transport& tp, int n,
                                  const float* L, const float* R, uint32_t salt)
{
    seedSalt = salt;
    fAmt = sp.p[0];
    fSplit = fractureSplit (sp.p[1]);
    fScatter = sp.p[2];
    fRebuild = sp.p[3];
    fPattern = fracturePattern (sp.p[4]);

    const double beats = syncBeats (gp.sync);
    const double bpm = tp.bpm > 20.0 ? tp.bpm : 120.0;
    int sliceLen;
    bool locked = false;
    if (beats <= 0.0)
        sliceLen = (int) (0.25 * sr);
    else
    {
        const double sl = beats * 60.0 / bpm * sr;
        locked = sl <= 1.4 * sr;
        sliceLen = (int) std::max (256.0, std::min (sl, 1.4 * sr));
    }
    if (sliceLen != curSliceLen)
    {
        curSliceLen = sliceLen;
        if (sliceCounter >= sliceLen) sliceCounter = 0;
        beginSlice (sliceCounter);
    }

    if (locked && tp.playing && tp.ppqValid)
    {
        const double ph = tp.ppq / beats;
        const double fl = std::floor (ph);
        const int expected = std::min (sliceLen - 1, (int) ((ph - fl) * sliceLen));
        const int64_t idx = (int64_t) fl;
        if (idx != sliceIdx || ! hostSynced)
        {
            sliceIdx = idx;
            beginSlice (expected);
            hostSynced = true;
        }
        else if (std::abs (expected - sliceCounter) > 8)
        {
            sliceCounter = expected;
            subCounter = std::max (0, sliceCounter - subIndex * subLen);
        }
    }
    else
        hostSynced = false;

    const float liveCoef = onePoleCoef (1.0 / (2.0 * 3.14159265 * 0.003), sr);
    const int fadeS = std::max (1, std::min ((int) (0.002 * sr), subLen / 4));

    for (int i = 0; i < n; ++i)
    {
        writeInput (L[i], R[i]);

        if (sliceCounter >= curSliceLen)
        {
            ++sliceIdx;
            beginSlice (0);
        }
        else if (subCounter >= subLen && subIndex < nSub - 1)
        {
            ++subIndex;
            subCounter = 0;
            if (fractured) startSub();
        }

        float fl = 0.0f, fr = 0.0f;
        if (fractured && fragActive)
        {
            const int toEnd = subLen - subCounter;
            const float env = (float) std::max (0, std::min (std::min (subCounter, toEnd), fadeS)) / (float) fadeS;
            const size_t a = (size_t) (fragPos & mask);
            fl = bufL[a] * env * fragGL;
            fr = bufR[a] * env * fragGR;
            fragPos += fragInc;
        }
        liveGain += liveCoef * (liveTarget - liveGain);
        wetL[(size_t) i] = L[i] * liveGain + fl;
        wetR[(size_t) i] = R[i] * liveGain + fr;
        ++sliceCounter;
        ++subCounter;
    }
}

// ----------------------------------------------------------------------- entrada comun
void ModuleSlot::process (float* L, float* R, int n, const SlotParams& sp, const GlobalParams& gp,
                          const Transport& tp, VisualTap* tap, uint32_t salt)
{
    const float target = sp.bypass ? 0.0f : sp.mix;
    if (target <= 0.0f && mixSm < 1.0e-4f)
    {
        mixSm = 0.0f;
        idle = true;
        return;
    }
    if (idle || sp.type != lastType)
    {
        seedSalt = salt;
        resetState();
        lastType = sp.type;
        idle = false;
    }

    switch (sp.type)
    {
        case Grain:    processGrain (sp, gp, n, L, R, tap); break;
        case Portal:   processPortal (sp, gp, n, L, R, tap); break;
        case Morph:    processMorph (sp, gp, n, L, R, tap); break;
        case Fracture: processFracture (sp, gp, tp, n, L, R, salt); break;
        default: return;
    }

    const float coef = onePoleCoef (1.0 / (2.0 * 3.14159265 * 0.008), sr);
    for (int i = 0; i < n; ++i)
    {
        mixSm += coef * (target - mixSm);
        L[i] = L[i] * (1.0f - mixSm) + wetL[(size_t) i] * mixSm;
        R[i] = R[i] * (1.0f - mixSm) + wetR[(size_t) i] * mixSm;
    }
}

// =========================================================================== Engine
Engine::Engine()
{
    for (auto& s : slots) s = std::make_unique<ModuleSlot>();
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& s : slots) s->prepare (sr);
    inSm = outSm = wetSm = 1.0f;
}

void Engine::reset()
{
    for (auto& s : slots) s->reset();
}

void Engine::process (float* L, float* R, int n, const ChainConfig& chain, const GlobalParams& gp,
                      const Transport& tp)
{
    Transport t = tp;
    int done = 0;
    while (done < n)
    {
        const int c = std::min (kChunk, n - done);
        processChunk (L + done, R + done, c, chain, gp, t);
        if (t.playing && t.ppqValid) t.ppq += (double) c / sr * t.bpm / 60.0;
        done += c;
    }
}

void Engine::processChunk (float* L, float* R, int n, const ChainConfig& chain, const GlobalParams& gp,
                           const Transport& tp)
{
    const float inT = std::pow (10.0f, gp.inputDb / 20.0f);
    const float outT = std::pow (10.0f, gp.outputDb / 20.0f);
    const float coef = onePoleCoef (1.0 / (2.0 * 3.14159265 * 0.01), sr);

    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        inSm += coef * (inT - inSm);
        L[i] *= inSm;
        R[i] *= inSm;
        dryL[(size_t) i] = L[i];
        dryR[(size_t) i] = R[i];
        inPeak = std::max (inPeak, std::max (std::fabs (L[i]), std::fabs (R[i])));
    }

    bool used[kMaxSlots] = {};
    for (int k = 0; k < chain.count; ++k)
    {
        const int si = chain.order[k];
        if (si < 0 || si >= kMaxSlots || used[si]) continue;
        const SlotParams& sp = chain.slots[si];
        if (sp.type == Empty) continue;
        used[si] = true;
        slots[(size_t) si]->process (L, R, n, sp, gp, tp, &tap, (uint32_t) si + 1u);
    }
    for (int si = 0; si < kMaxSlots; ++si)
        if (! used[si]) slots[(size_t) si]->goIdle();

    float outPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        wetSm += coef * (gp.dryWet - wetSm);
        outSm += coef * (outT - outSm);
        float l = (dryL[(size_t) i] * (1.0f - wetSm) + L[i] * wetSm) * outSm;
        float r = (dryR[(size_t) i] * (1.0f - wetSm) + R[i] * wetSm) * outSm;
        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        l = softLimit (l);
        r = softLimit (r);
        L[i] = l;
        R[i] = r;
        outPeak = std::max (outPeak, std::max (std::fabs (l), std::fabs (r)));

        scopeAcc += 0.5f * (l + r);
        if (++scopeDecim >= 8)
        {
            const int w = tap.scopeWrite.load (std::memory_order_relaxed);
            tap.scope[(size_t) (w % VisualTap::kScope)].store (scopeAcc * 0.125f, std::memory_order_relaxed);
            tap.scopeWrite.store (w + 1, std::memory_order_release);
            scopeDecim = 0;
            scopeAcc = 0.0f;
        }
    }
    tap.inLevel.store (inPeak, std::memory_order_relaxed);
    tap.outLevel.store (outPeak, std::memory_order_relaxed);
}
} // namespace vortex

#pragma once
// The complete signal path, free of any plugin framework. VST3, AU, Standalone and the tests all run this class.
#include "../DSP/Space/SpaceEngine.h"
#include "../DSP/Spectral/SpectralEngine.h"
#include "../DSP/Fragments/FragmentsEngine.h"
#include "../DSP/NegativeSpace/NegativeSpace.h"
#include "../Monitoring/Meters.h"

namespace xahax
{
struct StereoDelay
{
    DelayLine d[2];
    void prepare (int n) { d[0].prepare (n); d[1].prepare (n); }
    void clear() noexcept { d[0].clear(); d[1].clear(); }
    void process (const float* iL, const float* iR, float* oL, float* oR, int n, int delay) noexcept
    {
        for (int i = 0; i < n; ++i) { d[0].push (iL[i]); d[1].push (iR[i]); oL[i] = d[0].tap (delay); oR[i] = d[1].tap (delay); }
    }
};

class SilenceCore
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        space.prepare (sr); spectral.prepare (sr); fragments.prepare (sr); negative.prepare (sr); meters.prepare (sr);
        dry.prepare (SpectralEngine::kMaxFft); specDry.prepare (SpectralEngine::kMaxFft);
        for (auto& c : comp) c.prepare (SpectralEngine::kMaxFft);
        fbLen = (int) (0.18 * sr); fb.prepare (fbLen + kChunk); gov.prepare (sr);
        for (int c = 0; c < 2; ++c) { fbHp[c].set (true, 90, 0.707f, sr); fbLp[c].set (false, 7500, 0.707f, sr); }
        smoothK = 1.f - std::exp (-(float) (kChunk / (0.02 * sr)));
        reset();
    }
    void reset() noexcept
    {
        space.reset(); spectral.reset(); fragments.reset(); negative.reset(); evolution.reset(); time.reset();
        dry.clear(); specDry.clear(); fb.clear(); gov.reset(); for (auto& c : comp) c.clear();
        for (int c = 0; c < 2; ++c) { fbHp[c].reset(); fbLp[c].reset(); }
        primed = false; duck = 1; rng.seed (1);
    }
    // Latency for a given set of values; Spectral adds one FFT frame whenever it is switched on, in every routing mode.
    static int latencyFor (const Values& v) noexcept { return v[kFxOn] > 0.5f ? SpectralEngine::sizeFor ((int) v[kFxFft]) : 0; }

    // Processes in place. L and R may be the same signal for mono use, but must be separate buffers.
    void process (float* L, float* R, int n, const Patch& patch, const Transport& tr) noexcept
    {
        for (int i = 0; i < n; i += kChunk)
            chunk (L + i, R + i, std::min (kChunk, n - i), patch, tr, (double) i / sr * tr.bpm / 60.0);
    }

    Meters meters; NegativeSpace negative; Evolution evolution; TimeDesigner time;
    std::array<std::atomic<float>, 64> live {};        // effective normalised values, for the GUI
    std::atomic<bool> rearm { false };                 // set when a preset loads: frozen engines capture again
    std::atomic<int> faults { 0 };                     // non-finite blocks caught (stays 0 in a healthy build)

private:
    struct Config { bool on[3]; int mode, order, fft;
        bool operator== (const Config& o) const noexcept { return on[0] == o.on[0] && on[1] == o.on[1] && on[2] == o.on[2] && mode == o.mode && order == o.order && fft == o.fft; } };

    static Config configOf (const Values& v) noexcept
    {
        return { { v[kSpOn] > .5f, v[kFxOn] > .5f, v[kFrOn] > .5f }, (int) v[kRtMode], (int) v[kRtOrder], (int) v[kFxFft] };
    }
    void apply (const Config& c) noexcept
    {
        if (c.fft != cfg.fft || c.on[1] != cfg.on[1] || ! primed) { spectral.setSize (c.fft); specDry.clear(); dry.clear(); for (auto& x : comp) x.clear(); }
        if (c.on[0] && ! cfg.on[0]) space.reset();
        if (c.on[2] && ! cfg.on[2]) fragments.reset();
        if (c.mode != cfg.mode || c.order != cfg.order) for (auto& x : comp) x.clear();
        fb.clear(); cfg = c;
    }

    void chunk (float* L, float* R, int n, const Patch& patch, const Transport& tr, double ppqOff) noexcept
    {
        const Values& v = patch.v; const auto seed = (uint32_t) v[kRnSeed] + 1u; const double sec = n / sr;

        if (rearm.exchange (false, std::memory_order_relaxed)) { spectral.rearm(); fragments.rearm(); }

        // 1. Modulation, in normalised units, always clamped to the parameter's own range, then smoothed.
        evolution.advance (sec, v, tr.bpm); time.advance (sec, v, tr);
        for (int p = 0; p < 64 && p < kNumParams; ++p)
        {
            float t = toNorm (p, v[(size_t) p]);
            if (params()[(size_t) p].mod)
            {
                if ((patch.evoTargets & bit (p)) && v[kEvAmount] > 0.f) t += evolution.offset (p, v, seed);
                if (patch.timeTargets & bit (p)) t += time.level * v[kTdAmount];
                t = clamp01 (t);
            }
            auto& e = eff[(size_t) p]; e = primed ? e + smoothK * (t - e) : t;
            if (std::fabs (t - e) < 1.0e-5f) e = t;
            live[(size_t) p].store (e, std::memory_order_relaxed);
        }
        const auto val = [&] (int p) { return fromNorm (p, eff[(size_t) p]); };

        // 2. Structural changes (switching, order, FFT size) happen at the bottom of a short fade, never mid-signal.
        const Config want = configOf (v);
        if (! primed) { apply (want); std::fill (std::begin (mixNow), std::end (mixNow), 1.f); gIn = dbToGain (v[kOutInput]); gOut = dbToGain (v[kOutGain]); gMix = v[kOutMix]; fbNow = 0; rng.seed (seed); primed = true; }
        float duckTo = 1.f;
        if (! (want == cfg)) { duckTo = 0.f; if (duck <= 0.f) { apply (want); duckTo = 1.f; } }
        const float dStep = 1.f / (0.008f * (float) sr);

        // 3. Input.
        const float gi = dbToGain (v[kOutInput]), inv = 1.f / (float) n;
        if (! allFinite (L, n) || ! allFinite (R, n)) { std::fill_n (L, n, 0.f); std::fill_n (R, n, 0.f); }
        for (int i = 0; i < n; ++i) { const float g = gIn + (gi - gIn) * inv * (float) (i + 1); L[i] *= g; R[i] *= g; }
        gIn = gi; meters.level (meters.in, L, R, n, sr);
        const int lat = cfg.on[1] ? spectral.latency() : 0;
        float dL[kChunk], dR[kChunk]; dry.process (L, R, dL, dR, n, lat);

        // 4. Chain feedback: 180 ms delay, band-limited, bounded, and governed so it always decays.
        const float fbTo = val (kRtFeedback), fall = LoopGovernor::fallFor (4.f + 26.f * fbTo * fbTo, sr);
        for (int i = 0; i < n; ++i)
        {
            float g = fbNow + (fbTo - fbNow) * inv * (float) (i + 1);
            const float a = fbLp[0].tick (fbHp[0].tick (fb.d[0].tap (fbLen - 1 - i))), b = fbLp[1].tick (fbHp[1].tick (fb.d[1].tap (fbLen - 1 - i)));
            g *= gov.tick (std::max (std::fabs (L[i]), std::fabs (R[i])), std::max (std::fabs (a), std::fabs (b)), fall);
            L[i] += softBound (a) * g; R[i] += softBound (b) * g;
        }
        fbNow = fbTo;

        // 5. Engines.
        static constexpr int orders[6][3] = { {0,1,2}, {0,2,1}, {1,0,2}, {1,2,0}, {2,0,1}, {2,1,0} };
        const int* o = orders[cfg.order]; const float blend = val (kRtBlend);
        const SpaceParams sp { val (kSpDepth), val (kSpDecay), val (kSpDiff), val (kSpCollapse), val (kSpChar), val (kSpMove) };
        const SpectralParams fx { val (kFxBlur), val (kFxShift), val (kFxDissolve), val (kFxDensity), val (kFxDelay), val (kFxFrzDecay), v[kFxFreeze] > .5f, v[kFxFrzMode] > .5f };
        const FragmentsParams fr { val (kFrSize), val (kFrDensity), val (kFrScatter), val (kFrPitch), val (kFrReverse), val (kFrFeedback), v[kFrFreeze] > .5f };
        const float mixTo[3] = { v[kSpByp] > .5f ? 0.f : val (kSpMix), v[kFxByp] > .5f ? 0.f : val (kFxMix), v[kFrByp] > .5f ? 0.f : val (kFrMix) };
        const auto run = [&] (int e, float* x, float* y)
        {
            if (! cfg.on[e]) return;
            float a[kChunk], b[kChunk];
            if (e == 1) specDry.process (x, y, a, b, n, lat); else { std::copy_n (x, n, a); std::copy_n (y, n, b); }
            if (e == 0) space.process (x, y, n, sp, seed); else if (e == 1) spectral.process (x, y, n, fx, seed); else fragments.process (x, y, n, fr, rng);
            if (! allFinite (x, n) || ! allFinite (y, n))      // last line of defence: restart the engine, never pass it on
            {
                std::fill_n (x, n, 0.f); std::fill_n (y, n, 0.f); faults.fetch_add (1);
                if (e == 0) space.reset(); else if (e == 1) spectral.reset(); else fragments.reset();
            }
            for (int i = 0; i < n; ++i)
            {
                const float m = mixNow[e] + (mixTo[e] - mixNow[e]) * inv * (float) (i + 1);
                x[i] = lerp (a[i], x[i], m); y[i] = lerp (b[i], y[i], m);
            }
            mixNow[e] = mixTo[e];
        };
        // Runs several engines on the same input, time-aligned, with the given weights.
        const auto parallel = [&] (const int* list, const float* weight, int count)
        {
            float iL[kChunk], iR[kChunk]; std::copy_n (L, n, iL); std::copy_n (R, n, iR);
            bool specHere = false; float total = 0;
            for (int j = 0; j < count; ++j) if (cfg.on[list[j]]) { total += weight[j]; specHere |= list[j] == 1; }
            if (total <= 1.0e-4f) total = 0;
            const float g = total > 0 ? 1.f / std::pow (std::max (1.f, total), 0.75f) : 0.f;
            bool any = false; std::fill_n (L, n, 0.f); std::fill_n (R, n, 0.f);
            for (int j = 0; j < count; ++j)
            {
                const int e = list[j]; if (! cfg.on[e]) continue;
                float x[kChunk], y[kChunk]; std::copy_n (iL, n, x); std::copy_n (iR, n, y); run (e, x, y);
                if (specHere && e != 1) comp[e].process (x, y, x, y, n, lat);
                for (int i = 0; i < n; ++i) { L[i] += x[i] * weight[j] * g; R[i] += y[i] * weight[j] * g; }
                any = true;
            }
            if (! any) { std::copy_n (iL, n, L); std::copy_n (iR, n, R); }
        };
        if (cfg.mode == 0) for (int j = 0; j < 3; ++j) run (o[j], L, R);
        else if (cfg.mode == 1) { const float w[3] = { 1.f, blend, blend }; parallel (o, w, 3); }
        else
        {
            run (o[0], L, R);
            // If only one of the two parallel engines is on, it takes the whole signal.
            const bool both = cfg.on[o[1]] && cfg.on[o[2]];
            const float w[2] = { both ? std::cos (blend * 0.5f * kPi) : 1.f, both ? std::sin (blend * 0.5f * kPi) : 1.f }; parallel (o + 1, w, 2);
        }
        for (int i = 0; i < n; ++i) { fb.d[0].push (L[i]); fb.d[1].push (R[i]); }

        // 6. Global mix, Negative Space, output.
        const int mon = (int) v[kOutMonitor];
        const float mTo = mon == 1 ? 0.f : (mon == 2 ? 1.f : v[kOutMix]), go = dbToGain (v[kOutGain]);
        for (int i = 0; i < n; ++i)
        {
            const float t = inv * (float) (i + 1), m = gMix + (mTo - gMix) * t;
            L[i] = lerp (dL[i], L[i], m); R[i] = lerp (dR[i], R[i], m);
        }
        gMix = mTo;
        if (mon != 1) negative.process (L, R, n, v, patch.steps, tr, ppqOff, seed);
        const bool protect = v[kOutProtect] > .5f; bool over = false;
        for (int i = 0; i < n; ++i)
        {
            duck = duckTo > duck ? std::min (duckTo, duck + dStep) : std::max (duckTo, duck - dStep);
            const float g = (gOut + (go - gOut) * inv * (float) (i + 1)) * duck;
            float a = L[i] * g, b = R[i] * g; over |= std::fabs (a) > 1.f || std::fabs (b) > 1.f;
            if (protect) { a = ceiling (a); b = ceiling (b); }
            L[i] = a; R[i] = b;
        }
        gOut = go; if (over) meters.clipped.store (true, std::memory_order_relaxed);
        meters.output (L, R, n);
    }
    static float ceiling (float x) noexcept      // transparent below -1.9 dBFS, never exceeds 0 dBFS
    {
        const float a = std::fabs (x); if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f); return x < 0 ? -y : y;
    }

    double sr = 48000; SpaceEngine space; SpectralEngine spectral; FragmentsEngine fragments;
    StereoDelay dry, specDry, comp[3], fb; LoopGovernor gov; Biquad fbHp[2], fbLp[2]; int fbLen = 0; Rng rng;
    std::array<float, 64> eff {}; float mixNow[3] { 1, 1, 1 }, gIn = 1, gOut = 1, gMix = 1, fbNow = 0, duck = 1, smoothK = 1;
    Config cfg { { false, false, false }, 0, 0, 2 }; bool primed = false;
};
} // namespace xahax

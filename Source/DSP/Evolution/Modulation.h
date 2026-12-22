#pragma once
// EVOLUTION and the TIME DESIGNER. Both only offset normalised parameter values; neither touches audio.
#include "../../Parameters/Params.h"

namespace xahax
{
struct Transport { double bpm = 120.0, ppq = 0.0; bool playing = false, valid = false; };

class Evolution
{
public:
    void reset() noexcept { phase = 0; }
    void advance (double seconds, const Values& v, double bpm) noexcept
    {
        const bool r = v[kEvReset] > 0.5f; if (r && ! lastReset) phase = 0; lastReset = r;
        if (v[kEvFreeze] > 0.5f) return;
        double hz = v[kEvSpeed];
        if (v[kEvSync] > 0.5f)      // nearest power-of-two multiple of one cycle per bar
        {
            const double bar = bpm / 240.0; hz = bar * std::exp2 (std::round (std::log2 (hz / bar)));
        }
        phase += hz * seconds;
    }
    // Offset for one parameter, in normalised units. Randomness travels from a pure cycle, through smooth
    // non-repeating noise, to a slow mutation that drifts far from the start.
    float offset (int p, const Values& v, uint32_t seed) const noexcept
    {
        const float r = v[kEvRandom]; const auto lane = 100u + (uint32_t) p;
        const float cyc = std::sin (2.f * kPi * (float) std::fmod (phase + hash01 (seed, lane), 1.0));
        const float noi = smoothNoise (seed, lane, phase * 1.7 + 0.37 * p);
        const float mut = clampBi (1.5f * smoothNoise (seed, lane + 500u, phase * 0.23 + 0.71 * p) + 0.35f * noi);
        float m = r < 0.5f ? lerp (cyc, noi, 2.f * r) : lerp (noi, mut, 2.f * r - 1.f);
        const int dir = (int) v[kEvDir];
        if (dir == 0) m = -0.5f - 0.5f * m; else if (dir == 2) m = 0.5f + 0.5f * m;
        return m * 0.5f * v[kEvAmount];
    }
    double phase = 0;
private:
    static float clampBi (float x) noexcept { return x < -1.f ? -1.f : (x > 1.f ? 1.f : x); }
    bool lastReset = false;
};

class TimeDesigner
{
public:
    static constexpr float kKnee = 0.35f;   // level where Dissolution ends and Release begins
    void reset() noexcept { t = 0; running = false; level = 0; }
    void advance (double seconds, const Values& v, const Transport& tr) noexcept
    {
        const bool g = v[kTdTrigger] > 0.5f;
        if ((g && ! lastTrig) || (v[kTdSync] > 0.5f && tr.playing && ! lastPlay)) { t = 0; running = true; }
        lastTrig = g; lastPlay = tr.playing;
        const bool loop = v[kTdLoop] > 0.5f;
        if (loop && ! running) { running = true; t = 0; }
        if (! running) { level = 0; return; }
        double s[4] = { v[kTdAttack], v[kTdHold], v[kTdDissolve], v[kTdRelease] };
        if (v[kTdSync] > 0.5f)
        {
            const double q = 60.0 / std::max (20.0, tr.bpm) * 0.25;
            for (auto& x : s) x = std::max (1.0, std::round (x / q)) * q;
        }
        t += seconds;
        const double total = s[0] + s[1] + s[2] + s[3];
        if (t >= total) { if (loop) t = std::fmod (t, total); else { running = false; level = 0; return; } }
        const int c = (int) v[kTdCurve]; double x = t;
        if (x < s[0]) { level = shape ((float) (x / s[0]), c); return; }  x -= s[0];
        if (x < s[1]) { level = 1.f; return; }                            x -= s[1];
        if (x < s[2]) { level = lerp (1.f, kKnee, shape ((float) (x / s[2]), c)); return; } x -= s[2];
        level = lerp (kKnee, 0.f, shape ((float) std::min (1.0, x / s[3]), c));
    }
    static float shape (float x, int curve) noexcept
    {
        switch (curve) { case 1: return x * x * x; case 2: { const float y = 1.f - x; return 1.f - y * y * y; }
                         case 3: return x * x * (3.f - 2.f * x); default: return x; }
    }
    float level = 0;
private:
    double t = 0; bool running = false, lastTrig = false, lastPlay = false;
};
} // namespace xahax

#pragma once
// NEGATIVE SPACE: a 16-step sequencer that opens gaps in the output. An active step is a gap.
#include "../Evolution/Modulation.h"
#include <atomic>

namespace xahax
{
class NegativeSpace
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept { pos = 0; ramp = 0; depth = 0; current = 0; stepIndex.store (-1); }

    void process (float* L, float* R, int n, const Values& v, const Pattern& pat, const Transport& tr, double ppqOffset, uint32_t seed) noexcept
    {
        static constexpr double perBeat[6] = { 1, 2, 3, 4, 6, 8 };
        const bool sync = v[kNsSync] > 0.5f;
        const double spb = perBeat[(int) v[kNsDiv]];
        const double inc = (sync ? tr.bpm / 60.0 * spb : (double) v[kNsRate]) / sr;
        if (sync && tr.valid && tr.playing) pos = (tr.ppq + ppqOffset) * spb;
        const int length = std::max (1, (int) v[kNsLen]);
        const float rate = 1.f / (0.001f * v[kNsFade] * (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const double fl = std::floor (pos); const auto abs = (int64_t) fl;
            const int st = (int) (((abs % length) + length) % length);
            const float frac = (float) (pos - fl);
            const Step& s = pat[(size_t) st];
            bool gap = false;
            if (s.on && frac < v[kNsGap] * s.gate)
                gap = hash01 (seed, 700u, (uint32_t) st) <= v[kNsDensity]                       // thins the pattern, always the same steps
                   && hash01 (seed, 800u, (uint32_t) abs) < s.prob * v[kNsProb] + 1.0e-6f;      // re-rolled on every pass
            if (gap) depth = v[kNsAmount] * (s.accent ? 1.f : 0.8f);
            ramp = gap ? std::min (1.f, ramp + rate) : std::max (0.f, ramp - rate);
            const float shaped = ramp * ramp * (3.f - 2.f * ramp);
            current += 0.02f * (depth - current);                                              // accent changes never step
            const float g = 1.f - shaped * std::min (1.f, current);
            L[i] *= g; R[i] *= g; pos += inc;
            if (i == n - 1) stepIndex.store (st, std::memory_order_relaxed);
        }
    }
    std::atomic<int> stepIndex { -1 };
private:
    double sr = 48000, pos = 0; float ramp = 0, depth = 0, current = 0;
};
} // namespace xahax

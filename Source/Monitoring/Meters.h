#pragma once
#include "../Core/Common.h"
#include <atomic>

namespace xahax
{
// Lock-free level data: written by the audio thread, read by the GUI.
struct Meters
{
    std::atomic<float> in[2] {}, out[2] {}, correlation { 0.f }, peak { 0.f };
    std::atomic<bool> clipped { false };

    void prepare (double sampleRate) noexcept { sr = sampleRate; ll = rr = lr = 0; }
    static void level (std::atomic<float>* dst, const float* L, const float* R, int n, double sr) noexcept
    {
        const float fall = std::exp (-(float) n / (float) (0.3 * sr));
        const float* c[2] = { L, R };
        for (int k = 0; k < 2; ++k)
        {
            float m = 0; for (int i = 0; i < n; ++i) m = std::max (m, std::fabs (c[k][i]));
            dst[k].store (std::max (m, dst[k].load (std::memory_order_relaxed) * fall), std::memory_order_relaxed);
        }
    }
    void output (const float* L, const float* R, int n) noexcept
    {
        level (out, L, R, n, sr);
        const float k = 1.f - std::exp (-1.f / (float) (0.15 * sr));
        for (int i = 0; i < n; ++i) { ll += k * (L[i] * L[i] - ll); rr += k * (R[i] * R[i] - rr); lr += k * (L[i] * R[i] - lr); }
        const float d = std::sqrt (std::max (0.f, ll * rr));
        correlation.store (d > 1.0e-8f ? std::max (-1.f, std::min (1.f, lr / d)) : 0.f, std::memory_order_relaxed);
        const float p = std::max (out[0].load (std::memory_order_relaxed), out[1].load (std::memory_order_relaxed));
        if (p > peak.load (std::memory_order_relaxed)) peak.store (p, std::memory_order_relaxed);
    }
    double sr = 48000; float ll = 0, rr = 0, lr = 0;
};
} // namespace xahax

#pragma once
// Shared, JUCE-free building blocks. Nothing here allocates outside prepare().
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace xahax
{
constexpr float kPi = 3.14159265358979323846f;
constexpr int kChunk = 32;          // control-rate block: modulation is evaluated once per chunk
constexpr double kMaxSampleRate = 192000.0;

inline float clamp01 (float x) noexcept { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline float dbToGain (float db) noexcept { return std::pow (10.f, db * 0.05f); }

// Stateless integer hash: the base of every reproducible random decision.
inline uint32_t hash32 (uint32_t a, uint32_t b = 0, uint32_t c = 0) noexcept
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}
inline float hash01 (uint32_t a, uint32_t b = 0, uint32_t c = 0) noexcept
{
    return (float) (hash32 (a, b, c) >> 8) * (1.f / 16777216.f);
}

// Smooth value noise in [-1, 1]; continuous first derivative, so it never jumps.
inline float smoothNoise (uint32_t seed, uint32_t lane, double x) noexcept
{
    const double f = std::floor (x);
    const float t = (float) (x - f);
    const auto i = (uint32_t) (int64_t) f;
    const float a = hash01 (seed, lane, i), b = hash01 (seed, lane, i + 1u);
    return 2.f * lerp (a, b, t * t * (3.f - 2.f * t)) - 1.f;
}

struct Rng
{
    uint32_t s = 0x1234567u;
    void seed (uint32_t v) noexcept { s = hash32 (v, 77u) | 1u; }
    uint32_t next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() noexcept { return (float) (next() >> 8) * (1.f / 16777216.f); }
    float bi() noexcept { return uni() * 2.f - 1.f; }
};

struct OnePole   // per-sample parameter smoother
{
    float v = 0.f, k = 1.f;
    void setTime (float ms, double sr) noexcept { k = 1.f - std::exp (-1.f / (float) (0.001 * ms * sr)); }
    void snap (float x) noexcept { v = x; }
    float next (float target) noexcept { v += (target - v) * k; return v; }
};

struct DelayLine
{
    std::vector<float> b; int mask = 0, w = 0;
    void prepare (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 4) n <<= 1;
        b.assign ((size_t) n, 0.f); mask = n - 1; w = 0;
    }
    void clear() noexcept { std::fill (b.begin(), b.end(), 0.f); }
    void push (float x) noexcept { w = (w + 1) & mask; b[(size_t) w] = x; }
    float tap (int d) const noexcept { return b[(size_t) ((w - d) & mask)]; }   // d = 0 is the newest sample
    float read (float d) const noexcept
    {
        const int i = (int) d; const float f = d - (float) i;
        return lerp (tap (i), tap (i + 1), f);
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() noexcept { z1 = z2 = 0; }
    void set (bool highpass, float fc, float q, double sr) noexcept
    {
        const float w = 2.f * kPi * std::min (fc / (float) sr, 0.49f), c = std::cos (w), al = std::sin (w) / (2.f * q);
        const float a0 = 1.f + al;
        if (highpass) { b0 = b2 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; }
        else          { b0 = b2 = (1.f - c) * 0.5f / a0; b1 =  (1.f - c) / a0; }
        a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
    }
    float tick (float x) noexcept
    {
        const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y;
    }
};

struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.9995f;
    void prepare (double sr) noexcept { r = 1.f - 2.f * kPi * 8.f / (float) sr; reset(); }
    void reset() noexcept { x1 = y1 = 0; }
    float tick (float x) noexcept { y1 = x - x1 + r * y1; x1 = x; return y1; }
};

// Linear below +-1, smoothly bounded at +-1.5. Used only inside feedback loops.
inline float softBound (float x) noexcept
{
    const float a = std::fabs (x);
    if (a <= 1.f) return x;
    const float y = 1.f + 0.5f * std::tanh ((a - 1.f) * 2.f);
    return x < 0 ? -y : y;
}

// Keeps a feedback loop from regenerating. The returned signal may never be louder than a ceiling that follows the
// loop's input and then falls 60 dB in `t60` seconds, so every loop dies away whatever sits inside it.
struct LoopGovernor
{
    float eIn = 0, eFb = 0, top = 0, g = 1, rel = 0; double sr = 48000;
    void prepare (double s) noexcept { sr = s; rel = 1.f - std::exp (-1.f / (float) (0.12 * sr)); reset(); }
    void reset() noexcept { eIn = eFb = top = 0; g = 1; }
    static float fallFor (float t60, double sr) noexcept { return std::pow (10.f, -3.f / (t60 * (float) sr)); }
    float tick (float input, float returned, float fall) noexcept
    {
        const float a = std::fabs (input), b = std::fabs (returned);
        eIn = std::max (a, eIn - rel * eIn); eFb = std::max (b, eFb - rel * eFb);
        top = std::max (1.2f * eIn, top * fall);
        g += 0.01f * (std::min (1.f, top / (eFb + 1.0e-9f)) - g);
        return g;
    }
};

inline bool allFinite (const float* x, int n) noexcept
{
    float s = 0.f;                      // NaN and infinity both survive x * 0
    for (int i = 0; i < n; ++i) s += x[i] * 0.f;
    return ! (s < 0.f || s > 0.f) && ! std::isnan (s);
}

// In-place radix-2 complex FFT with tables for one size. Forward is unscaled; inverse is unscaled too.
class Fft
{
public:
    using C = std::complex<float>;
    void prepare (int size)
    {
        n = size; tw.resize ((size_t) n / 2); rev.resize ((size_t) n);
        for (int i = 0; i < n / 2; ++i)
        {
            const double a = -2.0 * 3.14159265358979323846 * i / n;
            tw[(size_t) i] = { (float) std::cos (a), (float) std::sin (a) };
        }
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    void run (C* x, bool inverse) const noexcept
    {
        for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) std::swap (x[i], x[j]); }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const C t = tw[(size_t) (k * step)];
                    const float wr = t.real(), wi = inverse ? -t.imag() : t.imag();
                    const C b = x[i + k + half];
                    const float br = b.real() * wr - b.imag() * wi, bi = b.real() * wi + b.imag() * wr;
                    const C a = x[i + k];
                    x[i + k]        = { a.real() + br, a.imag() + bi };
                    x[i + k + half] = { a.real() - br, a.imag() - bi };
                }
        }
    }
private:
    int n = 0; std::vector<C> tw; std::vector<int> rev;
};
} // namespace xahax

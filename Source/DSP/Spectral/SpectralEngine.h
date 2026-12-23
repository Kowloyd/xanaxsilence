#pragma once
// SPECTRAL: STFT processor (sqrt-Hann analysis and synthesis windows, 75 % overlap, perfect reconstruction).
// Latency is exactly one FFT frame. All memory for the largest frame and highest sample rate is reserved in prepare().
#include "../../Core/Common.h"

namespace xahax
{
struct SpectralParams { float blur, shiftHz, dissolve, density, delayMs, freezeDecay; bool freeze, decayMode; };

class SpectralEngine
{
    using C = std::complex<float>;
public:
    static constexpr int kMaxFft = 8192;
    static constexpr int sizeFor (int choice) noexcept { return 512 << choice; }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < 5; ++i)
        {
            const int n = sizeFor (i); fft[i].prepare (n); win[i].resize ((size_t) n);
            for (int j = 0; j < n; ++j)
                win[i][(size_t) j] = std::sqrt (0.5f - 0.5f * std::cos (2.f * kPi * (float) j / (float) n));
        }
        const size_t maxBins = kMaxFft / 2 + 1;
        z.assign (kMaxFft, {});
        for (int c = 0; c < 2; ++c)
        {
            in[c].assign (kMaxFft, 0.f); out[c].assign (kMaxFft, 0.f);
            hist[c].assign ((size_t) (2 * 1.5 * sr) + 6 * maxBins + 4096, {});
            for (auto* v : { &x[c], &y[c], &prev[c], &phase[c], &inc[c] }) v->assign (maxBins, {});
            for (auto* v : { &smear[c], &frozen[c], &gain[c], &mag[c] }) v->assign (maxBins, 0.f);
        }
        prefix.assign (maxBins + 1, 0.f); tmp.assign (maxBins, 0.f);
        for (int i = 0; i < 1024; ++i) unit[(size_t) i] = std::polar (1.f, 2.f * kPi * (float) i / 1024.f);
        setSize (choice);
    }

    void setSize (int c) noexcept
    {
        choice = c; N = sizeFor (c); hop = N / 4; bins = N / 2 + 1;
        frames = std::max (2, (int) (hist[0].size() / (size_t) bins));
        reset();
    }
    void rearm() noexcept { captured = false; loudFrames = 0; topEnergy = 0; }     // take a fresh capture although Freeze stays on
    int latency() const noexcept { return N; }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (in[c].begin(), in[c].end(), 0.f); std::fill (out[c].begin(), out[c].end(), 0.f);
            std::fill (hist[c].begin(), hist[c].end(), C {}); std::fill (prev[c].begin(), prev[c].end(), C {});
            std::fill (smear[c].begin(), smear[c].end(), 0.f); std::fill (frozen[c].begin(), frozen[c].end(), 0.f);
            std::fill (gain[c].begin(), gain[c].end(), 1.f);
        }
        pos = count = 0; frame = 0; freezeMix = 0; captured = false; loudFrames = 0; topEnergy = 0; shiftPhase = 0; rng.seed (99);
    }

    void process (float* L, float* R, int n, const SpectralParams& p, uint32_t seed) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            in[0][(size_t) pos] = L[i]; in[1][(size_t) pos] = R[i];
            L[i] = out[0][(size_t) pos]; R[i] = out[1][(size_t) pos];
            out[0][(size_t) pos] = out[1][(size_t) pos] = 0.f;
            pos = (pos + 1) & (N - 1);
            if (++count >= hop) { count = 0; runFrame (p, seed); }
        }
    }
    bool isHolding() const noexcept { return captured; }

private:
    void localAverage (const float* m, int radius) noexcept    // tmp[k] = mean of m around k
    {
        prefix[0] = 0; for (int k = 0; k < bins; ++k) prefix[(size_t) k + 1] = prefix[(size_t) k] + m[k];
        for (int k = 0; k < bins; ++k)
        {
            const int a = std::max (0, k - radius), b = std::min (bins, k + radius + 1);
            tmp[(size_t) k] = std::max (0.f, prefix[(size_t) b] - prefix[(size_t) a]) / (float) (b - a);
        }
    }

    void runFrame (const SpectralParams& p, uint32_t seed) noexcept
    {
        const auto& w = win[choice];
        for (int i = 0; i < N; ++i)
        {
            const size_t j = (size_t) ((pos + i) & (N - 1));
            z[(size_t) i] = { in[0][j] * w[(size_t) i], in[1][j] * w[(size_t) i] };
        }
        fft[choice].run (z.data(), false);          // both channels in one complex transform
        for (int k = 0; k < bins; ++k)
        {
            const C a = z[(size_t) k], b = std::conj (z[(size_t) ((N - k) & (N - 1))]);
            const C d = a - b;
            x[0][(size_t) k] = 0.5f * (a + b); x[1][(size_t) k] = { 0.5f * d.imag(), -0.5f * d.real() };
        }
        ++frame;
        const float hopSec = (float) (hop / sr);
        const int slot = (int) (frame % frames);

        // Frequency displacement: whole-bin move, with the exact shift carried by the frame-to-frame phase.
        const bool shifting = std::fabs (p.shiftHz) > 0.4f;
        const int kb = shifting ? (int) std::lround (p.shiftHz * (float) N / (float) sr) : 0;
        if (shifting) shiftPhase = std::remainder (shiftPhase + 2.0 * 3.14159265358979 * p.shiftHz * hopSec, 2.0 * 3.14159265358979);
        else shiftPhase *= 0.8;
        const C rot = std::polar (1.f, (float) shiftPhase);

        float energy = 0;
        for (int c = 0; c < 2; ++c)
        {
            auto* H = hist[c].data();
            std::copy_n (x[c].data(), bins, H + (size_t) slot * (size_t) bins);
            const float dFrames = std::min ((float) (frames - 2), p.delayMs * 0.001f / hopSec);
            for (int k = 0; k < bins; ++k)
            {
                // Spectral delay: about three bands per octave, each arriving at its own time.
                const int src = k - kb;
                if (src < 0 || src >= bins) { y[c][(size_t) k] = {}; continue; }
                int dly = 0;
                if (dFrames >= 0.5f) dly = (int) (dFrames * hash01 (seed, 210u, (uint32_t) (3.f * std::log2 ((float) src * (float) sr / (float) N + 20.f))));
                int s = slot - dly; if (s < 0) s += frames;
                y[c][(size_t) k] = H[(size_t) s * (size_t) bins + (size_t) src] * rot;
            }
            for (int k = 0; k < bins; ++k) { mag[c][(size_t) k] = std::sqrt (std::norm (y[c][(size_t) k])); energy += std::norm (y[c][(size_t) k]); }
        }

        // Blur: magnitudes smear over time and neighbouring bins while phases lose their order.
        const bool blurring = p.blur > 0.001f;
        const float tc = blurring ? 1.f - std::exp (-hopSec / (0.004f + 3.f * p.blur * p.blur)) : 1.f;
        const int radius = blurring ? (int) (p.blur * p.blur * (float) bins * 0.02f) : 0;
        const int spread = (int) (std::min (1.f, p.blur * 1.4f) * 512.f);
        const uint32_t frameSeed = rng.next();
        for (int c = 0; c < 2; ++c)
        {
            auto& sm = smear[c]; auto& m = mag[c];
            for (int k = 0; k < bins; ++k) sm[(size_t) k] += tc * (m[(size_t) k] - sm[(size_t) k]);
            if (! blurring) continue;
            const float* srcMag = sm.data();
            if (radius > 0) { localAverage (sm.data(), radius); srcMag = tmp.data(); }
            const float comp = 1.f + 0.6f * std::min (1.f, p.blur * 1.4f);
            for (int k = 0; k < bins; ++k)
            {
                const float old = m[(size_t) k], nm = srcMag[k] * comp;
                const uint32_t h = hash32 (frameSeed, (uint32_t) k);
                const C u = old > 1.0e-7f ? y[c][(size_t) k] / old : unit[h & 1023u];
                const int off = spread > 0 ? (int) (h >> 10) % (2 * spread + 1) - spread : 0;
                y[c][(size_t) k] = u * unit[(size_t) (off & 1023)] * nm; m[(size_t) k] = nm;
            }
        }

        // Freeze. If it is switched on over silence it stays armed until there is something to capture.
        const bool loud = energy > 1.0e-5f * (float) N * (float) N * 0.01f;
        loudFrames = loud ? loudFrames + 1 : 0;
        topEnergy = loud ? std::max (topEnergy, energy) : 0.f;
        // After silence, wait for the note to bloom: capture once it starts to fall, or after 0.9 s.
        const bool settled = loudFrames >= 6 && ((float) loudFrames * hopSec > 0.9f || energy < 0.5f * topEnergy);
        if (! p.freeze) captured = false;
        else if (! captured && settled)
        {
            captured = true;
            for (int c = 0; c < 2; ++c) for (int k = 0; k < bins; ++k)
            {
                const C cur = y[c][(size_t) k], old = prev[c][(size_t) k];
                const float a = std::abs (cur); const C adv = cur * std::conj (old); const float b = std::abs (adv);
                frozen[c][(size_t) k] = std::max (a, smear[c][(size_t) k]);
                phase[c][(size_t) k] = a > 1.0e-9f ? cur / a : C { 1.f, 0.f };
                inc[c][(size_t) k] = b > 1.0e-12f ? adv / b : unit[(size_t) ((k * 256) & 1023)];
            }
        }
        for (int c = 0; c < 2; ++c) std::copy_n (y[c].data(), bins, prev[c].data());
        freezeMix += (1.f - std::exp (-hopSec / 0.05f)) * ((captured ? 1.f : 0.f) - freezeMix);
        if (freezeMix < 1.0e-4f && ! captured) freezeMix = 0;
        if (freezeMix > 0.f)
            for (int c = 0; c < 2; ++c) for (int k = 0; k < bins; ++k)
            {
                auto& ph = phase[c][(size_t) k];
                const int jit = (int) (hash32 (frameSeed, 7000u + (uint32_t) k) % 13u) - 6;
                ph *= inc[c][(size_t) k] * unit[(size_t) (jit & 1023)];
                ph *= 1.5f - 0.5f * std::norm (ph);             // keeps the phasor on the unit circle
                auto& f = frozen[c][(size_t) k];
                if (captured && p.decayMode) f *= std::exp (-hopSec / (p.freezeDecay * (0.12f + 0.5f * hash01 (seed, 300u, (uint32_t) k))));
                y[c][(size_t) k] = y[c][(size_t) k] * (1.f - freezeMix) + ph * (f * freezeMix);
                mag[c][(size_t) k] = std::sqrt (std::norm (y[c][(size_t) k]));
            }

        // Density keeps only what stands above its surroundings; Dissolve lets bins die one by one, quiet ones first.
        const float gk = 1.f - std::exp (-hopSec / 0.045f);
        const double era = (double) frame * hopSec / 1.7;
        for (int c = 0; c < 2; ++c)
        {
            const bool shaping = p.density < 0.999f || p.dissolve > 0.001f;
            if (shaping) localAverage (mag[c].data(), 10 + bins / 200);
            const float thr = (1.f - p.density) * 3.4f, makeup = 1.f + 0.8f * (1.f - p.density), edge = p.dissolve * 1.1f - 0.1f;
            for (int k = 0; k < bins; ++k)
            {
                float t = 1.f;
                if (shaping)
                {
                    const float r = mag[c][(size_t) k] / (tmp[(size_t) k] + 1.0e-9f);
                    t = clamp01 ((r - thr) / 0.35f + 1.f) * makeup;
                    if (p.dissolve > 0.001f)
                    {
                        const float life = 0.5f + 0.5f * smoothNoise (seed, 5000u + (uint32_t) k, era + hash01 (seed, 6000u, (uint32_t) k));
                        t *= clamp01 ((0.7f * life + 0.3f * r / (1.f + r) - edge) / 0.1f);
                    }
                }
                auto& g = gain[c][(size_t) k]; g += gk * (t - g);
                y[c][(size_t) k] *= g;
            }
            y[c][0] = { y[c][0].real(), 0.f }; y[c][(size_t) bins - 1] = { y[c][(size_t) bins - 1].real(), 0.f };
        }

        for (int k = 0; k < bins; ++k)
        {
            const C l = y[0][(size_t) k], r = y[1][(size_t) k];
            z[(size_t) k] = { l.real() - r.imag(), l.imag() + r.real() };
            if (k > 0 && k < N / 2) z[(size_t) (N - k)] = { l.real() + r.imag(), r.real() - l.imag() };
        }
        fft[choice].run (z.data(), true);
        const float sc = 0.5f / (float) N;
        for (int i = 0; i < N; ++i)
        {
            const size_t j = (size_t) ((pos + i) & (N - 1));
            out[0][j] += z[(size_t) i].real() * w[(size_t) i] * sc;
            out[1][j] += z[(size_t) i].imag() * w[(size_t) i] * sc;
        }
    }

    double sr = 48000, shiftPhase = 0; int choice = 2, N = 2048, hop = 512, bins = 1025, frames = 2, pos = 0, count = 0, loudFrames = 0;
    int64_t frame = 0; float freezeMix = 0, topEnergy = 0; bool captured = false; Rng rng;
    Fft fft[5]; std::vector<float> win[5], in[2], out[2], smear[2], frozen[2], gain[2], mag[2], prefix, tmp;
    std::vector<C> z, hist[2], x[2], y[2], prev[2], phase[2], inc[2];
    std::array<C, 1024> unit {};
};
} // namespace xahax

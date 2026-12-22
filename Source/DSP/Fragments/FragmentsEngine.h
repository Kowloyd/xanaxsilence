#pragma once
// FRAGMENTS: granular engine with 64 pre-allocated voices reading a circular stereo buffer.
#include "../../Core/Common.h"

namespace xahax
{
struct FragmentsParams { float sizeMs, density, scatter, pitch, reverse, feedback; bool freeze; };

class FragmentsEngine
{
public:
    static constexpr int kVoices = 64;

    void prepare (double sampleRate)
    {
        sr = sampleRate; int n = 1; while (n < (int) (8.5 * sr)) n <<= 1;
        len = n; mask = n - 1;
        for (auto& lv : buf) for (auto& c : lv) c.assign ((size_t) n, 0.f);
        // Two band-limited copies of the buffer keep upward transposition free of aliasing (8th-order Butterworth).
        static constexpr float q[4] = { 0.5098f, 0.6013f, 0.9f, 2.5629f };
        for (int l = 0; l < 2; ++l) for (int c = 0; c < 2; ++c) for (int i = 0; i < 4; ++i)
            aa[l][c][i].set (false, (float) sr * (l == 0 ? 0.215f : 0.105f), q[i], sr);
        for (auto& d : dc) d.prepare (sr);
        gov.prepare (sr);
        fbs.setTime (30, sr); norm.setTime (60, sr);
        reset();
    }
    void reset() noexcept
    {
        for (auto& lv : buf) for (auto& c : lv) std::fill (c.begin(), c.end(), 0.f);
        for (auto& l : aa) for (auto& c : l) for (auto& b : c) b.reset();
        for (auto& d : dc) d.reset();
        for (auto& g : grains) g.active = false;
        gov.reset(); w = 0; filled = loud = 0; nextGrain = 0; fbL = fbR = 0; writeGain = 1; norm.snap (1.f);
    }
    void rearm() noexcept { loud = 0; }      // refill the buffer although Freeze stays on

    void process (float* L, float* R, int n, const FragmentsParams& p, Rng& rng) noexcept
    {
        const float rate = std::pow (2.f, p.pitch / 12.f);
        const float size = std::max (32.f, p.sizeMs * 0.001f * (float) sr);
        const float dens = std::min (p.density, 0.9f * (float) kVoices * (float) sr / size);
        const float overlap = dens * size / (float) sr;
        // Coherent grains add linearly, scattered ones add in power; the gain follows that.
        const float coherent = std::max (1.f, 0.5f * overlap), loose = std::max (1.f, std::sqrt (0.6f * overlap));
        const float nTarget = 1.f / lerp (coherent, loose, clamp01 (p.scatter * 3.f + std::fabs (p.pitch) * 0.2f));
        // The buffer only freezes once it holds at least half a second of sound.
        const bool frozenNow = p.freeze && loud > (int64_t) (0.5 * sr);
        const float fall = LoopGovernor::fallFor (3.f + 22.f * p.feedback * p.feedback, sr);
        const float wStep = 1.f / (0.01f * (float) sr);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            if (frozenNow) writeGain = std::max (0.f, writeGain - wStep);
            else if (writeGain < 1.f) { if (writeGain <= 0.f) { filled = loud = 0; } writeGain = std::min (1.f, writeGain + wStep); }
            if (writeGain > 0.f)
            {
                const float fb = fbs.next (p.feedback) * gov.tick (std::max (std::fabs (inL), std::fabs (inR)), std::max (std::fabs (fbL), std::fabs (fbR)), fall);
                float sL = (inL + dc[0].tick (softBound (fbL)) * fb) * writeGain, sR = (inR + dc[1].tick (softBound (fbR)) * fb) * writeGain;
                w = (w + 1) & mask;
                buf[0][0][(size_t) w] = sL; buf[0][1][(size_t) w] = sR;
                for (int l = 0; l < 2; ++l)
                {
                    float a = sL, b = sR;
                    for (int s = 0; s < 4; ++s) { a = aa[l][0][s].tick (a); b = aa[l][1][s].tick (b); }
                    buf[l + 1][0][(size_t) w] = a; buf[l + 1][1][(size_t) w] = b;
                }
                ++filled;
                if (std::fabs (inL) + std::fabs (inR) > 1.0e-3f) ++loud;
            }

            if (--nextGrain <= 0.f)
            {
                spawn (p, size, rate, writeGain < 1.f, rng);
                // Scatter also loosens the clock: at zero the grains form an exact rhythm.
                nextGrain += std::max (1.f, (float) sr / dens * (1.f + 0.95f * p.scatter * rng.bi()));
            }

            float oL = 0, oR = 0;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                const float e = 0.5f - 0.5f * g.c;              // Hann envelope from a recursive cosine
                const float c = g.c * g.cw - g.s * g.sw; g.s = g.s * g.cw + g.c * g.sw; g.c = c;
                const int64_t ip = (int64_t) std::floor (g.pos); const float f = (float) (g.pos - (double) ip);
                oL += e * g.gL * hermite (buf[g.level][0].data(), ip, f);
                oR += e * g.gR * hermite (buf[g.level][1].data(), ip, f);
                g.pos += g.step;
                if (--g.left <= 0) g.active = false;
            }
            const float ng = norm.next (nTarget);
            oL *= ng; oR *= ng; fbL = oL; fbR = oR; L[i] = oL; R[i] = oR;
        }
    }

private:
    struct Grain { bool active = false; int left = 0, level = 0; double pos = 0, step = 1; float c = 1, s = 0, cw = 1, sw = 0, gL = 1, gR = 1; };

    float hermite (const float* b, int64_t i, float f) const noexcept
    {
        const float a = b[(size_t) ((i - 1) & mask)], c = b[(size_t) (i & mask)], d = b[(size_t) ((i + 1) & mask)], e = b[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (d - a), c2 = a - 2.5f * c + 2.f * d - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (c - d);
        return ((c3 * f + c2) * f + c1) * f + c;
    }
    void spawn (const FragmentsParams& p, float size, float rate, bool still, Rng& rng) noexcept
    {
        const float rSize = rng.bi(), rRev = rng.uni(), rPos = rng.uni(), rPan = rng.bi(), rAmp = rng.uni();
        Grain* g = nullptr; for (auto& q : grains) if (! q.active) { g = &q; break; }
        if (g == nullptr) return;
        const float dur = std::max (32.f, size * (1.f + 0.5f * p.scatter * rSize));
        const bool rev = rRev < p.reverse;
        const double travel = (double) dur * rate;
        // Legal start delays: the read head must never meet the moving (or stopped) write head.
        const double lo = 4.0 + (rev ? 0.0 : (still ? travel : std::max (0.0, travel - dur)));
        const double avail = (double) std::min<int64_t> (filled, len - 8);
        const double hi = avail - 4.0 - (rev ? travel + (still ? 0.0 : dur) : (still ? 0.0 : std::max (0.0, dur - travel)));
        if (hi <= lo) return;
        const double reach = (still ? 1.0 : (double) p.scatter * p.scatter) * 3.0 * sr;
        const double back = std::min (hi, lo + rPos * reach);
        g->active = true; g->left = (int) dur; g->step = rev ? -rate : rate; g->pos = (double) w - back + (double) len;
        g->level = rate <= 1.04f ? 0 : (rate <= 2.02f ? 1 : 2);
        const float wv = 2.f * kPi / dur; g->c = 1; g->s = 0; g->cw = std::cos (wv); g->sw = std::sin (wv);
        const float pan = rPan * p.scatter, amp = 1.f - 0.6f * p.scatter * rAmp;
        g->gL = amp * std::sqrt (1.f - pan); g->gR = amp * std::sqrt (1.f + pan);
    }

    double sr = 48000; int len = 0, mask = 0, w = 0; int64_t filled = 0, loud = 0;
    std::vector<float> buf[3][2]; Biquad aa[2][2][4]; DcBlock dc[2];
    std::array<Grain, kVoices> grains; float nextGrain = 0, fbL = 0, fbR = 0, writeGain = 1; OnePole fbs, norm; LoopGovernor gov;
};
} // namespace xahax

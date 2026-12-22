#pragma once
// SPACE: morphing early reflections -> all-pass diffusion -> 8-line feedback delay network,
// followed by irregular rotation and a dynamic collapse stage. See Documentation/DSP.md.
#include "../../Core/Common.h"

namespace xahax
{
struct SpaceParams { float depth, decay, diffusion, collapse, character, movement; };

class SpaceEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate; k = (float) (sr / 1000.0);
        for (auto& d : early) d.prepare ((int) (130 * k));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4; ++i) ap[c][i].prepare ((int) (apMs[i] * 1.2f * k) + 8);
        for (int i = 0; i < 8; ++i) line[i].prepare ((int) (lineMs[i] * k) + 200 + (int) (2 * k));
        for (auto* s : { &depth, &diff, &coll, &move, &chr }) s->setTime (25.f, sr);
        atk = 1.f - std::exp (-1.f / (2.f * k)); rel = 1.f - std::exp (-1.f / (70.f * k));
        reset();
    }
    void reset() noexcept
    {
        for (auto& d : early) d.clear();
        for (auto& c : ap) for (auto& d : c) d.clear();
        for (auto& d : line) d.clear();
        std::fill (std::begin (lp), std::end (lp), 0.f); std::fill (std::begin (hp), std::end (hp), 0.f);
        envIn = envWet = 0; tailGain = 1; primed = false;
    }

    void process (float* L, float* R, int n, const SpaceParams& p, uint32_t seed) noexcept
    {
        if (! primed)
        {
            depth.snap (p.depth); diff.snap (p.diffusion); coll.snap (p.collapse); move.snap (p.movement); chr.snap (p.character);
            std::fill (std::begin (wander), std::end (wander), 0.f);
            angle = tilt = 0; primed = true;
        }
        // Control-rate work. Collapse also shortens the decay: the room shrinks instead of only narrowing.
        time += n / sr;
        const double sp = time * (0.35 + 3.0 * p.movement);
        const float rt = std::max (0.03f, p.decay * (1.f - 0.85f * p.collapse));
        float g[8], damp, wTarget[8];
        for (int i = 0; i < 8; ++i)
        {
            g[i] = std::pow (10.f, -3.f * lineMs[i] * 0.001f / rt);
            wTarget[i] = p.movement * k * 0.55f * (1.f + smoothNoise (seed, 40u + (uint32_t) i, sp * 0.7));
        }
        damp = 1.f - std::exp (-2.f * kPi * std::min (0.45f, lerp (2600.f, 14000.f, p.character) / (float) sr));
        const float hpk = 1.f - std::exp (-2.f * kPi * lerp (30.f, 240.f, p.character) / (float) sr);
        const float aTarget = p.movement * 0.95f * smoothNoise (seed, 60u, sp);
        const float tTarget = p.movement * 0.6f * smoothNoise (seed, 61u, sp * 1.63 + 9.1);
        const float inv = 1.f / (float) n;
        float wStep[8]; for (int i = 0; i < 8; ++i) wStep[i] = (wTarget[i] - wander[i]) * inv;
        const float aStep = (aTarget - angle) * inv, tStep = (tTarget - tilt) * inv;

        for (int s = 0; s < n; ++s)
        {
            const float d = depth.next (p.depth), df = diff.next (p.diffusion), co = coll.next (p.collapse),
                        ch = chr.next (p.character);
            move.next (p.movement);
            const float inL = L[s], inR = R[s];
            early[0].push (inL); early[1].push (inR);

            // Early reflections: tap times glide between an orderly room and an irregular, metallic cluster.
            float e[2] = { 0, 0 };
            for (int j = 0; j < 8; ++j)
            {
                const float gt = tapGain[j] * (((j & 1) != 0) ? lerp (1.f, -1.f, ch) : 1.f);
                e[0] += gt * early[0].read (k * lerp (tapA[j], tapB[j], ch));
                e[1] += gt * early[1].read (k * lerp (tapA[j] * 1.071f, tapB[7 - j] * 0.93f, ch));
            }
            float x[2] = { inL * 0.45f + e[0] * 0.55f, inR * 0.45f + e[1] * 0.55f };
            const float ac = 0.74f * df;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 4; ++i)
                {
                    auto& a = ap[c][i];
                    const int len = (int) (apMs[i] * (c ? 1.09f : 1.f) * k);
                    const float z = a.tap (len - 1), y = z - ac * x[c];
                    a.push (x[c] + ac * y); x[c] = y;
                }

            // Feedback delay network with a Householder matrix (lossless), so stability depends only on g < 1.
            float o[8], sum = 0;
            for (int i = 0; i < 8; ++i)
            {
                wander[i] += wStep[i];
                const float v = line[i].read (lineMs[i] * k + wander[i]);
                lp[i] += damp * (v - lp[i]);
                hp[i] += hpk * (lp[i] - hp[i]);
                o[i] = g[i] * (lp[i] - hp[i]); sum += o[i];
            }
            sum *= 0.25f;
            for (int i = 0; i < 8; ++i) line[i].push (o[i] - sum + x[i & 1] * 0.5f);
            const float lateL = 0.62f * (o[0] - o[2] + o[4] + o[6] * 0.7f + o[1] * 0.3f);
            const float lateR = 0.62f * (o[1] - o[3] + o[5] + o[7] * 0.7f - o[0] * 0.3f);
            const float eg = 0.9f - 0.45f * df, lg = 0.35f + 0.65f * df;
            float wL = eg * e[0] + lg * lateL, wR = eg * e[1] + lg * lateR;

            // Collapse, part 1: when the source stops, the room is pulled away (anechoic-like).
            const float ai = std::max (std::fabs (inL), std::fabs (inR)), aw = std::max (std::fabs (wL), std::fabs (wR));
            envIn  += (ai > envIn  ? atk : rel) * (ai - envIn);
            envWet += (aw > envWet ? atk : rel) * (aw - envWet);
            float ratio = std::min (1.f, 1.6f * envIn / (envWet + 1.0e-6f)); ratio *= ratio;
            tailGain += rel * (lerp (1.f, ratio, co) - tailGain);
            wL *= tailGain; wR *= tailGain;

            // Movement: asymmetric tilt plus rotation of the whole image.
            angle += aStep; tilt += tStep;
            wL *= 1.f + tilt; wR *= 1.f - tilt;
            const float q = d * 0.5f * kPi;
            const float dir = std::max (std::cos (q), co * d), wet = std::sin (q);
            float yL = inL * dir + wL * wet, yR = inR * dir + wR * wet;
            const float th = angle * d, c0 = 1.f - 0.5f * th * th + th * th * th * th / 24.f, s0 = th - th * th * th / 6.f;
            const float rL = yL * c0 - yR * s0, rR = yL * s0 + yR * c0;

            // Collapse, part 2: the side signal contracts toward the centre.
            const float w1 = 1.f - co, width = 1.f - d * (1.f - w1 * std::sqrt (w1));
            const float mid = 0.5f * (rL + rR), side = 0.5f * (rL - rR) * width;
            L[s] = mid + side; R[s] = mid - side;
        }
    }

private:
    static constexpr float tapA[8] = { 7.1f, 11.9f, 17.3f, 23.9f, 31.1f, 40.7f, 52.3f, 66.1f };
    static constexpr float tapB[8] = { 1.3f, 2.9f, 9.7f, 11.2f, 38.9f, 41.3f, 77.7f, 101.9f };
    static constexpr float tapGain[8] = { 0.52f, 0.44f, 0.40f, 0.33f, 0.29f, 0.24f, 0.20f, 0.16f };
    static constexpr float apMs[4] = { 2.31f, 3.61f, 5.77f, 8.93f };
    static constexpr float lineMs[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.7f, 67.3f, 73.1f };
    double sr = 48000, time = 0; float k = 48;
    DelayLine early[2], ap[2][4], line[8];
    float lp[8] {}, hp[8] {}, wander[8] {}, angle = 0, tilt = 0, envIn = 0, envWet = 0, tailGain = 1, atk = 0, rel = 0;
    OnePole depth, diff, coll, move, chr;
    bool primed = false;
};
} // namespace xahax

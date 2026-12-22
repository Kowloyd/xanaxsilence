#pragma once
// Random and Mutation. Pure function of (reference patch, mode, amount, seed, locks): the same seed gives the same result.
#include "Params.h"

namespace xahax
{
enum class RandomMode { Controlled, Experimental, Extreme, Mutation };

inline Patch randomise (const Patch& ref, RandomMode mode, float amount, uint32_t seed,
                        bool includeRouting, uint32_t groupMask = 0xffffffffu)
{
    Patch out = ref;
    const float a = clamp01 (amount);
    const auto allowed = [&] (int p)
    {
        const auto& d = params()[(size_t) p];
        if (! d.rnd || (ref.locks & bit (p)) != 0 || (groupMask & (1u << (int) d.group)) == 0) return false;
        return d.group != Group::Routing || includeRouting;
    };
    const float reach  = mode == RandomMode::Controlled ? 0.14f : mode == RandomMode::Experimental ? 0.55f
                       : mode == RandomMode::Extreme ? 1.f : 0.3f;
    const float chance = mode == RandomMode::Controlled ? 0.8f : mode == RandomMode::Experimental ? 0.75f
                       : mode == RandomMode::Extreme ? 1.f : 0.45f;

    for (int p = 0; p < kNumParams; ++p)
    {
        if (! allowed (p)) continue;
        const auto& d = params()[(size_t) p];
        const uint32_t up = (uint32_t) p, m = (uint32_t) mode;
        const float pick = hash01 (seed, up, 11u + m), r = hash01 (seed, up, 31u + m);
        if (pick > chance) continue;

        if (d.kind == Kind::Bool || d.kind == Kind::Choice)
        {
            // Discrete switches only move in the two adventurous modes.
            if ((mode == RandomMode::Experimental || mode == RandomMode::Extreme) && hash01 (seed, up, 51u) < 0.5f * a)
                out.v[(size_t) p] = fromNorm (p, r);
            continue;
        }
        const float n0 = toNorm (p, ref.v[(size_t) p]);
        float n = mode == RandomMode::Extreme ? lerp (n0, r, a) : n0 + (2.f * r - 1.f) * reach * a;
        if (n < 0.f) n = -n;                      // reflect at the edges rather than piling up on them
        if (n > 1.f) n = 2.f - n;
        out.v[(size_t) p] = fromNorm (p, n);
    }

    // Boundaries that keep a random patch audible and its feedback loops well inside the stable region.
    const auto limit = [&] (int p, float lo, float hi)
    {
        if (allowed (p)) out.v[(size_t) p] = std::min (hi, std::max (lo, out.v[(size_t) p]));
    };
    limit (kFrFeedback, 0, 0.75f);  limit (kRtFeedback, 0, 0.6f);
    limit (kFxDissolve, 0, 0.8f);   limit (kFxDensity, 0.12f, 1);
    limit (kNsAmount, 0, 0.95f);
    limit (kSpMix, 0.35f, 1); limit (kFxMix, 0.35f, 1); limit (kFrMix, 0.35f, 1);
    if (out.v[kSpOn] < 0.5f && out.v[kFxOn] < 0.5f && out.v[kFrOn] < 0.5f)
        for (int p : { kFrOn, kFxOn, kSpOn }) if (allowed (p)) { out.v[(size_t) p] = 1; break; }
    return out;
}

inline Pattern randomPattern (uint32_t seed)
{
    Pattern s {};
    const float fill = 0.25f + 0.4f * hash01 (seed, 900u);
    for (uint32_t i = 0; i < 16; ++i)
    {
        s[i].on = hash01 (seed, 901u, i) < fill;
        s[i].prob = hash01 (seed, 902u, i) < 0.6f ? 1.f : 0.4f + 0.5f * hash01 (seed, 903u, i);
        s[i].gate = 0.35f + 0.65f * hash01 (seed, 904u, i);
        s[i].accent = hash01 (seed, 905u, i) < 0.25f;
    }
    s[hash32 (seed, 906u) & 15u].on = true;
    return s;
}
inline Pattern rotatePattern (const Pattern& s, int by, int length)
{
    Pattern o = s;
    for (int i = 0; i < length; ++i) o[(size_t) (((i + by) % length + length) % length)] = s[(size_t) i];
    return o;
}
} // namespace xahax

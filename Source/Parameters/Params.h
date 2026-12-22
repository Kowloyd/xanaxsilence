#pragma once
// The single source of truth for every parameter. DSP, plugin host, presets, randomiser and GUI all read this table.
#include "../Core/Common.h"
#include <cstring>

namespace xahax
{
enum class Group { Space, Spectral, Fragments, Negative, Evolution, Routing, Time, Random, Output, Count };
enum class Kind  { Lin, Log, Cubic, Int, Bool, Choice };

struct ParamDef
{
    const char* id; const char* name; Group group; Kind kind;
    float min, max, def; const char* unit; const char* choices;
    bool mod;   // can be a target of Evolution / Time Designer
    bool rnd;   // can be changed by Random / Mutation
};

//  enum        id            name               group      kind    min     max     default unit  choices  mod    rnd
#define XAHAX_PARAMS(P) \
 P(SpDepth,    "sp_depth",    "Space Depth",     Space,     Lin,    0,      1,      0.5f,   "%",  "",      true,  true ) \
 P(SpDecay,    "sp_decay",    "Decay",           Space,     Log,    0.05f,  20,     1.8f,   "s",  "",      true,  true ) \
 P(SpDiff,     "sp_diff",     "Diffusion",       Space,     Lin,    0,      1,      0.6f,   "%",  "",      true,  true ) \
 P(SpCollapse, "sp_collapse", "Collapse",        Space,     Lin,    0,      1,      0,      "%",  "",      true,  true ) \
 P(SpChar,     "sp_char",     "Reflection Character", Space,Lin,    0,      1,      0.3f,   "%",  "",      true,  true ) \
 P(SpMove,     "sp_move",     "Stereo Movement", Space,     Lin,    0,      1,      0.1f,   "%",  "",      true,  true ) \
 P(SpMix,      "sp_mix",      "Space Mix",       Space,     Lin,    0,      1,      1,      "%",  "",      true,  true ) \
 P(SpOn,       "sp_on",       "Space On",        Space,     Bool,   0,      1,      1,      "",   "",      false, true ) \
 P(SpByp,      "sp_byp",      "Space Bypass",    Space,     Bool,   0,      1,      0,      "",   "",      false, false) \
 P(FxBlur,     "fx_blur",     "Blur",            Spectral,  Lin,    0,      1,      0,      "%",  "",      true,  true ) \
 P(FxShift,    "fx_shift",    "Shift",           Spectral,  Cubic,  -2000,  2000,   0,      "Hz", "",      true,  true ) \
 P(FxDissolve, "fx_dissolve", "Dissolve",        Spectral,  Lin,    0,      1,      0,      "%",  "",      true,  true ) \
 P(FxDensity,  "fx_density",  "Spectral Density",Spectral,  Lin,    0,      1,      1,      "%",  "",      true,  true ) \
 P(FxDelay,    "fx_delay",    "Spectral Delay",  Spectral,  Lin,    0,      1500,   0,      "ms", "",      true,  true ) \
 P(FxFrzDecay, "fx_frzdecay", "Freeze Decay",    Spectral,  Log,    0.3f,   30,     6,      "s",  "",      true,  true ) \
 P(FxMix,      "fx_mix",      "Spectral Mix",    Spectral,  Lin,    0,      1,      1,      "%",  "",      true,  true ) \
 P(FxFreeze,   "fx_freeze",   "Spectral Freeze", Spectral,  Bool,   0,      1,      0,      "",   "",      false, false) \
 P(FxFrzMode,  "fx_frzmode",  "Freeze Mode",     Spectral,  Choice, 0,      1,      0,      "",   "Snapshot|Capture & Decay", false, true ) \
 P(FxFft,      "fx_fft",      "FFT Size",        Spectral,  Choice, 0,      4,      2,      "",   "512|1024|2048|4096|8192", false, false) \
 P(FxOn,       "fx_on",       "Spectral On",     Spectral,  Bool,   0,      1,      1,      "",   "",      false, true ) \
 P(FxByp,      "fx_byp",      "Spectral Bypass", Spectral,  Bool,   0,      1,      0,      "",   "",      false, false) \
 P(FrSize,     "fr_size",     "Grain Size",      Fragments, Log,    5,      1000,   120,    "ms", "",      true,  true ) \
 P(FrDensity,  "fr_density",  "Grain Density",   Fragments, Log,    0.5f,   150,    18,     "/s", "",      true,  true ) \
 P(FrScatter,  "fr_scatter",  "Scatter",         Fragments, Lin,    0,      1,      0.25f,  "%",  "",      true,  true ) \
 P(FrPitch,    "fr_pitch",    "Pitch",           Fragments, Lin,    -24,    24,     0,      "st", "",      true,  true ) \
 P(FrReverse,  "fr_reverse",  "Reverse",         Fragments, Lin,    0,      1,      0,      "%",  "",      true,  true ) \
 P(FrFeedback, "fr_feedback", "Grain Feedback",  Fragments, Lin,    0,      0.95f,  0.1f,   "%",  "",      true,  true ) \
 P(FrMix,      "fr_mix",      "Fragments Mix",   Fragments, Lin,    0,      1,      0.5f,   "%",  "",      true,  true ) \
 P(FrFreeze,   "fr_freeze",   "Freeze Buffer",   Fragments, Bool,   0,      1,      0,      "",   "",      false, false) \
 P(FrOn,       "fr_on",       "Fragments On",    Fragments, Bool,   0,      1,      1,      "",   "",      false, true ) \
 P(FrByp,      "fr_byp",      "Fragments Bypass",Fragments, Bool,   0,      1,      0,      "",   "",      false, false) \
 P(NsAmount,   "ns_amount",   "Gap Amount",      Negative,  Lin,    0,      1,      0,      "%",  "",      false, true ) \
 P(NsGap,      "ns_gap",      "Gap Length",      Negative,  Lin,    0.02f,  1,      0.6f,   "%",  "",      false, true ) \
 P(NsDensity,  "ns_density",  "Gap Density",     Negative,  Lin,    0,      1,      1,      "%",  "",      false, true ) \
 P(NsProb,     "ns_prob",     "Gap Probability", Negative,  Lin,    0,      1,      1,      "%",  "",      false, true ) \
 P(NsFade,     "ns_fade",     "Gap Fade",        Negative,  Log,    1,      200,    8,      "ms", "",      false, true ) \
 P(NsSync,     "ns_sync",     "Gap Tempo Sync",  Negative,  Bool,   0,      1,      1,      "",   "",      false, false) \
 P(NsDiv,      "ns_div",      "Step Division",   Negative,  Choice, 0,      5,      3,      "",   "1/4|1/8|1/8T|1/16|1/16T|1/32", false, true ) \
 P(NsRate,     "ns_rate",     "Free Step Rate",  Negative,  Log,    0.25f,  32,     6,      "/s", "",      false, true ) \
 P(NsLen,      "ns_len",      "Pattern Length",  Negative,  Int,    1,      16,     16,     "",   "",      false, true ) \
 P(EvAmount,   "ev_amount",   "Evolution Amount",Evolution, Lin,    0,      1,      0,      "%",  "",      false, true ) \
 P(EvSpeed,    "ev_speed",    "Evolution Speed", Evolution, Log,    0.005f, 5,      0.1f,   "Hz", "",      false, true ) \
 P(EvRandom,   "ev_random",   "Randomness",      Evolution, Lin,    0,      1,      0.5f,   "%",  "",      false, true ) \
 P(EvDir,      "ev_dir",      "Direction",       Evolution, Choice, 0,      2,      1,      "",   "Down|Both|Up", false, true ) \
 P(EvSync,     "ev_sync",     "Evolution Sync",  Evolution, Bool,   0,      1,      0,      "",   "",      false, false) \
 P(EvFreeze,   "ev_freeze",   "Evolution Freeze",Evolution, Bool,   0,      1,      0,      "",   "",      false, false) \
 P(EvReset,    "ev_reset",    "Evolution Reset", Evolution, Bool,   0,      1,      0,      "",   "",      false, false) \
 P(RtMode,     "rt_mode",     "Routing",         Routing,   Choice, 0,      2,      0,      "",   "Serial|Parallel|Hybrid", false, true ) \
 P(RtOrder,    "rt_order",    "Engine Order",    Routing,   Choice, 0,      5,      0,      "",   "Space > Spectral > Fragments|Space > Fragments > Spectral|Spectral > Space > Fragments|Spectral > Fragments > Space|Fragments > Space > Spectral|Fragments > Spectral > Space", false, true ) \
 P(RtBlend,    "rt_blend",    "Parallel Blend",  Routing,   Lin,    0,      1,      0.5f,   "%",  "",      false, true ) \
 P(RtFeedback, "rt_feedback", "Chain Feedback",  Routing,   Lin,    0,      0.9f,   0,      "%",  "",      false, true ) \
 P(TdAmount,   "td_amount",   "Time Amount",     Time,      Lin,    -1,     1,      0,      "%",  "",      false, false) \
 P(TdAttack,   "td_attack",   "Attack",          Time,      Log,    0.01f,  30,     2,      "s",  "",      false, false) \
 P(TdHold,     "td_hold",     "Hold",            Time,      Log,    0.01f,  30,     1,      "s",  "",      false, false) \
 P(TdDissolve, "td_diss",     "Dissolution",     Time,      Log,    0.01f,  30,     4,      "s",  "",      false, false) \
 P(TdRelease,  "td_release",  "Release",         Time,      Log,    0.01f,  30,     3,      "s",  "",      false, false) \
 P(TdCurve,    "td_curve",    "Curve",           Time,      Choice, 0,      3,      3,      "",   "Linear|Exponential|Logarithmic|S-Curve", false, false) \
 P(TdLoop,     "td_loop",     "Loop",            Time,      Bool,   0,      1,      0,      "",   "",      false, false) \
 P(TdSync,     "td_sync",     "Time Sync",       Time,      Bool,   0,      1,      0,      "",   "",      false, false) \
 P(TdTrigger,  "td_trigger",  "Trigger",         Time,      Bool,   0,      1,      0,      "",   "",      false, false) \
 P(RnMode,     "rn_mode",     "Random Mode",     Random,    Choice, 0,      3,      1,      "",   "Controlled|Experimental|Extreme|Mutation", false, false) \
 P(RnAmount,   "rn_amount",   "Random Amount",   Random,    Lin,    0,      1,      0.7f,   "%",  "",      false, false) \
 P(RnMutate,   "rn_mutate",   "Mutation Amount", Random,    Lin,    0,      1,      0.35f,  "%",  "",      false, false) \
 P(RnSeed,     "rn_seed",     "Seed",            Random,    Int,    0,      9999,   1,      "",   "",      false, false) \
 P(RnHold,     "rn_hold",     "Hold Seed",       Random,    Bool,   0,      1,      0,      "",   "",      false, false) \
 P(RnRouting,  "rn_routing",  "Randomise Routing",Random,   Bool,   0,      1,      0,      "",   "",      false, false) \
 P(OutInput,   "out_in",      "Input Gain",      Output,    Lin,    -24,    24,     0,      "dB", "",      false, false) \
 P(OutGain,    "out_gain",    "Output Gain",     Output,    Lin,    -24,    24,     0,      "dB", "",      false, false) \
 P(OutMix,     "out_mix",     "Global Mix",      Output,    Lin,    0,      1,      1,      "%",  "",      false, false) \
 P(OutMonitor, "out_monitor", "Monitor",         Output,    Choice, 0,      2,      0,      "",   "Mix|Dry|Processed", false, false) \
 P(OutProtect, "out_protect", "Clip Protection", Output,    Bool,   0,      1,      1,      "",   "",      false, false)

enum ParamIndex : int
{
   #define P(e, ...) k##e,
    XAHAX_PARAMS (P)
   #undef P
    kNumParams
};

inline const std::array<ParamDef, kNumParams>& params() noexcept
{
    static const std::array<ParamDef, kNumParams> t {{
       #define P(e, id, name, g, k, mn, mx, df, unit, ch, mod, rnd) ParamDef { id, name, Group::g, Kind::k, (float) (mn), (float) (mx), (float) (df), unit, ch, mod, rnd },
        XAHAX_PARAMS (P)
       #undef P
    }};
    return t;
}

// Everything lockable sits below index 64, so locks and modulation targets are plain 64-bit masks.
static_assert (kRnMode <= 64);
constexpr uint64_t bit (int p) noexcept { return p < 64 ? (uint64_t) 1 << p : 0; }

inline float toNorm (int p, float v) noexcept
{
    const auto& d = params()[(size_t) p];
    v = std::min (d.max, std::max (d.min, v));
    if (d.kind == Kind::Log)   return std::log (v / d.min) / std::log (d.max / d.min);
    if (d.kind == Kind::Cubic) return 0.5f + 0.5f * std::cbrt (v / d.max);
    return (v - d.min) / (d.max - d.min);
}
inline float fromNorm (int p, float n) noexcept
{
    const auto& d = params()[(size_t) p];
    n = clamp01 (n);
    if (d.kind == Kind::Log)   return d.min * std::pow (d.max / d.min, n);
    if (d.kind == Kind::Cubic) { const float x = 2.f * n - 1.f; return d.max * x * x * x; }
    const float v = d.min + n * (d.max - d.min);
    return d.kind == Kind::Lin ? v : std::round (v);
}
inline int findParam (const char* id) noexcept
{
    for (int i = 0; i < kNumParams; ++i) if (std::strcmp (params()[(size_t) i].id, id) == 0) return i;
    return -1;
}

using Values = std::array<float, kNumParams>;   // plain (not normalised) values
inline Values defaultValues() noexcept
{
    Values v {}; for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[(size_t) i].def; return v;
}

struct Step { bool on = false, accent = false; float prob = 1.f, gate = 1.f; };
using Pattern = std::array<Step, 16>;

// A complete sound: what a preset stores and what A/B compares.
struct Patch
{
    Values v = defaultValues();
    Pattern steps {};
    uint64_t evoTargets = 0, timeTargets = 0, locks = 0;
};
} // namespace xahax

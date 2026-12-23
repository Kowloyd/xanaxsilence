#pragma once
// 80 factory presets as readable text. Unlisted parameters keep their defaults.
//   eng   engines that are on: s = Space, x = Spectral, g = Fragments
//   evo / time   modulation targets      steps   . off, x gap, X accented gap
//   gates / probs   one digit per step, 1..9 (9 = full)
#include "../Parameters/Params.h"
#include <string>

namespace xahax
{
struct FactoryPreset { const char* category; const char* name; const char* data; };

inline constexpr FactoryPreset kFactory[] = {
// ---- Spatial Collapse (12)
{"Spatial Collapse","Room Closing In","eng=s sp_depth=.85 sp_decay=5 sp_diff=.7 sp_collapse=.05 sp_char=.2 sp_move=.05 td_amount=.95 td_attack=6 td_hold=2 td_diss=3 td_release=2 td_curve=1 td_loop=1 time=sp_collapse"},
{"Spatial Collapse","Anechoic Chair","eng=s sp_depth=1 sp_decay=.12 sp_diff=.1 sp_collapse=.92 sp_char=.15 sp_move=0 out_gain=-1"},
{"Spatial Collapse","Leaning Corridor","eng=s sp_depth=.75 sp_decay=2.2 sp_diff=.25 sp_collapse=.25 sp_char=.75 sp_move=.8 out_gain=2"},
{"Spatial Collapse","Hangar To Shoebox","eng=s sp_depth=.9 sp_decay=14 sp_diff=.9 sp_collapse=.2 sp_char=.35 sp_move=.15 ev_amount=.9 ev_speed=.07 ev_random=.1 evo=sp_collapse,sp_decay"},
{"Spatial Collapse","Tin Walls","eng=s sp_depth=.8 sp_decay=.6 sp_diff=.02 sp_collapse=.1 sp_char=1 sp_move=.25"},
{"Spatial Collapse","Mono Gravity","eng=sx sp_depth=1 sp_decay=3.5 sp_diff=.8 sp_collapse=.7 sp_char=.1 sp_move=.3 fx_blur=.35 fx_mix=.6 rt_order=2 out_gain=5"},
{"Spatial Collapse","Staircase Falling","eng=sg sp_depth=.7 sp_decay=1.4 sp_diff=.15 sp_collapse=.4 sp_char=.6 fr_size=70 fr_density=9 fr_scatter=.05 fr_pitch=-5 fr_feedback=.7 fr_mix=.55 rt_order=4 out_gain=7.5"},
{"Spatial Collapse","Swallowed Tail","eng=s sp_depth=.95 sp_decay=9 sp_diff=1 sp_collapse=.5 sp_char=.55 sp_move=.1 ns_amount=.9 ns_gap=.8 ns_fade=60 ns_div=1 steps=...x...x...x..xX out_gain=3"},
{"Spatial Collapse","Two Rooms Arguing","eng=s sp_depth=.8 sp_decay=1.1 sp_diff=.45 sp_char=.5 sp_move=.35 ev_amount=1 ev_speed=.45 ev_random=.35 evo=sp_char,sp_decay,sp_diff out_gain=3"},
{"Spatial Collapse","Floor Gives Way","eng=sx sp_depth=.85 sp_decay=6 sp_diff=.75 sp_char=.05 sp_move=.4 fx_shift=-140 fx_mix=.7 rt_feedback=.45 out_gain=4.5"},
{"Spatial Collapse","Paper Cathedral","eng=sx sp_depth=1 sp_decay=17 sp_diff=.95 sp_char=.9 sp_move=.2 fx_density=.45 fx_mix=.8 out_gain=-3"},
{"Spatial Collapse","Behind The Glass","eng=s sp_depth=.6 sp_decay=.35 sp_diff=.85 sp_collapse=.6 sp_char=0 sp_move=.55 out_gain=3.5"},
// ---- Spectral Worlds (12)
{"Spectral Worlds","Teal Horizon","eng=sx fx_blur=.55 fx_density=.8 sp_depth=.45 sp_decay=6 sp_diff=.8 rt_order=2 ev_amount=.35 ev_speed=.05 evo=fx_blur,sp_move out_gain=7.5"},
{"Spectral Worlds","Bell Metal","eng=x fx_shift=417 fx_density=.5 fx_blur=.05 out_gain=-3.5"},
{"Spectral Worlds","Octave Of Rust","eng=x fx_fft=1 fx_shift=-90 fx_dissolve=.25 fx_density=.65 fx_delay=120"},
{"Spectral Worlds","Prism Delay","eng=x fx_fft=3 fx_delay=900 fx_density=.9 out_gain=-1.5"},
{"Spectral Worlds","Skeleton Key","eng=x fx_fft=4 fx_density=.1 fx_blur=.12 out_gain=-3"},
{"Spectral Worlds","Barber Pole","eng=x fx_shift=14 rt_feedback=.82 fx_density=.95 out_gain=-3"},
{"Spectral Worlds","Fog Over Water","eng=x fx_fft=4 fx_blur=.95 fx_density=.95 out_gain=12.5"},
{"Spectral Worlds","Insect Radio","eng=x fx_fft=0 fx_shift=1350 fx_dissolve=.35 fx_density=.35 fx_mix=.85 out_gain=-1"},
{"Spectral Worlds","Glass Rain","eng=xg fx_fft=2 fx_delay=1400 fx_density=.3 fx_dissolve=.2 fr_size=45 fr_density=22 fr_scatter=.6 fr_pitch=12 fr_mix=.45 out_gain=1.5"},
{"Spectral Worlds","Undertow","eng=sx fx_shift=-420 fx_blur=.4 sp_depth=.6 sp_decay=4 sp_collapse=.3 rt_mode=1 rt_blend=.8 out_gain=5.5"},
{"Spectral Worlds","Harmonic Drift","eng=x fx_fft=3 fx_shift=0 fx_blur=.2 ev_amount=.3 ev_speed=.12 ev_random=.7 evo=fx_shift,fx_delay fx_delay=250 out_gain=2.5"},
{"Spectral Worlds","Voices In Pipe","eng=sx fx_fft=1 fx_blur=.3 fx_density=.55 fx_shift=65 sp_depth=.9 sp_decay=.5 sp_diff=0 sp_char=.95"},
// ---- Granular Fragments (12)
{"Granular Fragments","Dust Cloud","eng=g fr_size=60 fr_density=110 fr_scatter=.9 fr_mix=1 out_gain=3"},
{"Granular Fragments","Broken Clock","eng=g fr_size=55 fr_density=6 fr_scatter=0 fr_mix=1 fr_feedback=.3 out_gain=2"},
{"Granular Fragments","Isolated Particles","eng=sg fr_size=30 fr_density=2.2 fr_scatter=1 fr_mix=1 sp_depth=.5 sp_decay=5 rt_order=4 out_gain=9"},
{"Granular Fragments","Backwards Rain","eng=g fr_size=260 fr_density=14 fr_scatter=.55 fr_reverse=1 fr_mix=1 out_gain=1.5"},
{"Granular Fragments","Upper Shards","eng=g fr_size=80 fr_density=28 fr_scatter=.45 fr_pitch=19 fr_feedback=.4 fr_mix=.75 out_gain=3.5"},
{"Granular Fragments","Sub Boulders","eng=g fr_size=480 fr_density=5 fr_scatter=.3 fr_pitch=-19 fr_mix=.9 out_gain=2.5"},
{"Granular Fragments","Rising Swarm","eng=g fr_size=90 fr_density=35 fr_scatter=.35 fr_pitch=2 fr_feedback=.88 fr_mix=.8 out_gain=1"},
{"Granular Fragments","Stutter Gate","eng=g fr_size=95 fr_density=10.5 fr_scatter=0 fr_mix=1 ns_amount=1 ns_gap=.5 ns_div=3 steps=..x.x..x..X.x.xx fr_reverse=.2 out_gain=3.5"},
{"Granular Fragments","Half Remembered","eng=g fr_size=700 fr_density=3.5 fr_scatter=.85 fr_reverse=.5 fr_mix=.8 fr_feedback=.5 out_gain=4"},
{"Granular Fragments","Gravel Path","eng=sg fr_size=9 fr_density=140 fr_scatter=.7 fr_mix=1 sp_depth=.35 sp_decay=.4 sp_char=.8 out_gain=5"},
{"Granular Fragments","Tape In Pieces","eng=g fr_size=190 fr_density=12 fr_scatter=.4 fr_pitch=-2 fr_reverse=.3 fr_mix=1 ev_amount=.35 ev_speed=.6 ev_random=.6 evo=fr_pitch,fr_size out_gain=1.5"},
{"Granular Fragments","Fifths Canon","eng=xg fr_size=320 fr_density=9 fr_scatter=.2 fr_pitch=7 fr_feedback=.65 fr_mix=.6 fx_delay=500 fx_mix=.5 out_gain=5.5"},
// ---- Frozen Structures (10)
{"Frozen Structures","Ice Shelf","eng=sx fx_freeze=1 fx_fft=4 sp_depth=.5 sp_decay=9 sp_diff=.9 rt_order=2"},
{"Frozen Structures","Thaw","eng=x fx_freeze=1 fx_frzmode=1 fx_frzdecay=14 fx_fft=3 out_gain=8"},
{"Frozen Structures","Frozen Choir","eng=sxg fx_freeze=1 fx_fft=4 fx_blur=.25 fr_size=300 fr_density=16 fr_scatter=.5 fr_pitch=12 fr_mix=.4 sp_depth=.4 sp_decay=6 rt_order=3 out_gain=7.5"},
{"Frozen Structures","Specimen","eng=g fr_freeze=1 fr_size=140 fr_density=20 fr_scatter=.6 fr_mix=1 out_gain=-1.5"},
{"Frozen Structures","Glacier Calving","eng=xg fr_freeze=1 fr_size=850 fr_density=6 fr_scatter=.8 fr_pitch=-12 fr_mix=1 fx_density=.6 rt_order=5"},
{"Frozen Structures","Held Breath","eng=x fx_freeze=1 fx_fft=2 fx_mix=.7 fx_density=.4 out_gain=-1.5"},
{"Frozen Structures","Frost Flowers","eng=xg fx_freeze=1 fx_fft=3 fx_dissolve=.45 fr_size=40 fr_density=30 fr_scatter=.8 fr_pitch=24 fr_mix=.35 out_gain=3.5"},
{"Frozen Structures","Permafrost Pulse","eng=x fx_freeze=1 fx_fft=4 ns_amount=1 ns_gap=.7 ns_fade=25 ns_div=1 ns_len=7 steps=.x.xx.X out_gain=1.5"},
{"Frozen Structures","Amber","eng=xg fr_freeze=1 fr_size=420 fr_density=11 fr_scatter=.15 fr_reverse=.5 fr_mix=.85 fx_blur=.3 rt_mode=2 rt_order=5 out_gain=6.5"},
{"Frozen Structures","Breaking Point","eng=sx fx_freeze=1 fx_frzmode=1 fx_frzdecay=5 fx_shift=33 sp_depth=.75 sp_decay=3 sp_char=.9 sp_diff=.2 out_gain=8"},
// ---- Dissolution (10)
{"Dissolution","Last Light","eng=sx fx_dissolve=.05 fx_blur=.3 sp_depth=.5 sp_decay=7 td_amount=.8 td_attack=9 td_hold=1 td_diss=4 td_release=3 td_curve=3 td_loop=1 time=fx_dissolve out_gain=7"},
{"Dissolution","Salt In Water","eng=x fx_fft=3 fx_dissolve=.6 fx_blur=.15 out_gain=3.5"},
{"Dissolution","Moth Eaten","eng=x fx_fft=1 fx_dissolve=.7 fx_density=.9 out_gain=4"},
{"Dissolution","Evaporate","eng=sxg fx_dissolve=.4 fx_shift=55 rt_feedback=.6 sp_depth=.55 sp_decay=6 fr_size=150 fr_density=20 fr_scatter=.6 fr_pitch=12 fr_mix=.35 out_gain=6"},
{"Dissolution","Erosion Cycle","eng=x fx_fft=2 fx_dissolve=.45 fx_density=.6 ev_amount=.85 ev_speed=.25 ev_random=.05 evo=fx_dissolve,fx_density"},
{"Dissolution","Ash","eng=xg fx_dissolve=.5 fx_blur=.7 fr_size=20 fr_density=70 fr_scatter=1 fr_mix=.6 out_gain=17"},
{"Dissolution","Forgetting","eng=sxg fx_dissolve=.35 fx_delay=700 fr_size=500 fr_density=4 fr_scatter=.9 fr_reverse=.35 fr_mix=.7 sp_depth=.4 sp_decay=3 sp_collapse=.4 out_gain=8"},
{"Dissolution","Hole In The Sound","eng=x fx_dissolve=.2 ns_amount=1 ns_gap=1 ns_fade=90 ns_sync=0 ns_rate=1.6 ns_prob=.55 steps=xxxXxxxxxxXxxxxx out_gain=1.5"},
{"Dissolution","Thinning Air","eng=sx fx_fft=4 fx_density=.25 fx_dissolve=.3 sp_depth=.7 sp_decay=11 sp_diff=.9 sp_collapse=.15 out_gain=-4"},
{"Dissolution","Slow Subtraction","eng=x fx_fft=4 fx_dissolve=.3 fx_blur=.45 ev_amount=.7 ev_speed=.03 ev_random=1 ev_dir=2 evo=fx_dissolve out_gain=14"},
// ---- Cinematic Experiments (12)
{"Cinematic Experiments","Submarine Memory","eng=sx fx_shift=-60 fx_blur=.5 sp_depth=.8 sp_decay=10 sp_diff=.85 sp_char=0 sp_move=.3 rt_order=2 out_gain=7.5"},
{"Cinematic Experiments","The Door Below","eng=sxg fr_size=600 fr_density=6 fr_scatter=.5 fr_pitch=-24 fr_mix=.7 sp_depth=.7 sp_decay=8 sp_char=.1 fx_density=.7 rt_order=5 out_gain=6.5"},
{"Cinematic Experiments","Signal From Orbit","eng=xg fx_fft=1 fx_shift=780 fx_delay=300 fr_size=35 fr_density=8 fr_scatter=.7 fr_mix=.5 ns_amount=.9 ns_gap=.6 ns_div=3 steps=x..x.xx...x.X.x. probs=9595559999599955 out_gain=7.5"},
{"Cinematic Experiments","Strings Unravel","eng=sxg fx_blur=.25 fx_delay=400 fr_size=240 fr_density=18 fr_scatter=.5 fr_pitch=.3 fr_mix=.5 sp_depth=.5 sp_decay=5 rt_mode=1 rt_blend=.7 out_gain=2.5"},
{"Cinematic Experiments","Slow Approach","eng=sg fr_size=350 fr_density=12 fr_scatter=.4 fr_pitch=-12 fr_mix=.5 sp_depth=.9 sp_decay=12 td_amount=-.7 td_attack=10 td_hold=2 td_diss=6 td_release=2 td_loop=1 time=sp_depth,fr_mix"},
{"Cinematic Experiments","Empty Theatre","eng=s sp_depth=.65 sp_decay=3.2 sp_diff=.5 sp_char=.25 sp_move=.12 ns_amount=.7 ns_gap=.9 ns_fade=150 ns_div=0 ns_len=5 steps=..x.X out_gain=2.5"},
{"Cinematic Experiments","Time Lapse Clouds","eng=sxg fx_blur=.7 fr_size=800 fr_density=5 fr_scatter=.9 fr_mix=.6 sp_depth=.5 sp_decay=8 ev_amount=.5 ev_speed=.08 ev_random=.8 evo=fx_blur,fr_size,fr_scatter,sp_char out_gain=14"},
{"Cinematic Experiments","Reverse Procession","eng=sg fr_size=900 fr_density=3 fr_scatter=.1 fr_reverse=1 fr_mix=.8 sp_depth=.6 sp_decay=6 sp_diff=.8 rt_order=4 out_gain=4.5"},
{"Cinematic Experiments","Lighthouse","eng=sx sp_depth=.7 sp_decay=4 sp_move=1 sp_char=.4 fx_density=.6 ev_amount=.6 ev_speed=.2 ev_random=0 evo=fx_density,fx_mix out_gain=1.5"},
{"Cinematic Experiments","Crowd Becomes Sea","eng=sxg fx_blur=.85 fx_fft=3 fr_size=110 fr_density=60 fr_scatter=1 fr_mix=.7 sp_depth=.3 sp_decay=3 rt_mode=2 rt_order=4 rt_blend=.6 out_gain=10.5"},
{"Cinematic Experiments","Wreckage","eng=sxg fx_shift=-250 fx_density=.4 fr_size=160 fr_density=10 fr_scatter=.8 fr_pitch=-9 fr_reverse=.4 fr_feedback=.6 fr_mix=.6 sp_depth=.6 sp_decay=2 sp_char=1 sp_diff=.1 out_gain=4.5"},
{"Cinematic Experiments","Dream Correspondence","eng=sxg fx_delay=1200 fx_blur=.2 fr_size=280 fr_density=8 fr_scatter=.6 fr_pitch=12 fr_reverse=.6 fr_mix=.4 sp_depth=.55 sp_decay=7 sp_move=.5 rt_order=1 out_gain=4.5"},
// ---- Extreme Transformations (12)
{"Extreme Transformations","Total Erasure","eng=sxg fx_dissolve=.72 fx_density=.35 sp_depth=1 sp_decay=.2 sp_collapse=.8 fr_size=25 fr_density=12 fr_scatter=.8 fr_mix=.8 out_gain=11"},
{"Extreme Transformations","Feedback Organism","eng=sxg rt_feedback=.8 fx_shift=-31 fx_density=.6 fr_size=130 fr_density=25 fr_scatter=.5 fr_pitch=7 fr_feedback=.5 fr_mix=.5 sp_depth=.5 sp_decay=1.5 ev_amount=.5 ev_speed=.3 ev_random=.9 evo=fx_shift,fr_pitch,fr_size out_gain=2"},
{"Extreme Transformations","Digital Locusts","eng=xg fr_size=6 fr_density=150 fr_scatter=.3 fr_pitch=24 fr_mix=1 fx_fft=0 fx_shift=600 rt_order=5 out_gain=6"},
{"Extreme Transformations","Inverted World","eng=sxg fr_size=1000 fr_density=2.5 fr_scatter=.3 fr_reverse=1 fr_pitch=-12 fr_mix=1 fx_shift=900 fx_mix=.5 sp_depth=.8 sp_decay=5 sp_char=.8 out_gain=7.5"},
{"Extreme Transformations","Machine Prayer","eng=xg fr_size=18 fr_density=47 fr_scatter=0 fr_mix=1 fx_delay=600 fx_density=.5 out_gain=1.5"},
{"Extreme Transformations","Black Sun","eng=sxg fx_shift=-900 fx_blur=.6 fr_size=700 fr_density=8 fr_scatter=.7 fr_pitch=-24 fr_mix=.8 sp_depth=.9 sp_decay=18 sp_char=0 rt_mode=1 rt_blend=1 out_gain=4"},
{"Extreme Transformations","Shredded Silence","eng=g fr_size=40 fr_density=16 fr_scatter=.2 fr_mix=1 ns_amount=1 ns_gap=.85 ns_fade=2 ns_div=5 ns_prob=.7 steps=xxXx.xxXxx.xXxx. gates=9393669993396639 out_gain=3.5"},
{"Extreme Transformations","Collapsing Star","eng=sxg sp_depth=1 sp_decay=8 sp_collapse=0 fx_density=1 fr_size=400 fr_density=30 fr_scatter=.3 fr_mix=.6 td_amount=.9 td_attack=5 td_hold=.5 td_diss=1 td_release=2 td_curve=1 td_loop=1 time=sp_collapse,fx_shift,fr_pitch out_gain=7"},
{"Extreme Transformations","Mutant Signal","eng=sxg ev_amount=1 ev_speed=1.6 ev_random=1 evo=sp_char,sp_decay,fx_shift,fx_delay,fx_density,fr_size,fr_pitch,fr_density fr_mix=.7 fx_delay=300 fx_density=.6 sp_depth=.6 out_gain=3.5"},
{"Extreme Transformations","Nerve Endings","eng=sx fx_fft=0 fx_dissolve=.55 fx_shift=210 sp_depth=.9 sp_decay=.08 sp_diff=0 sp_char=1 sp_move=1 rt_feedback=.7 out_gain=4"},
{"Extreme Transformations","Particle Accelerator","eng=g fr_size=50 fr_density=90 fr_scatter=.15 fr_pitch=5 fr_feedback=.95 fr_mix=.9 td_amount=.6 td_attack=8 td_hold=.05 td_diss=.3 td_release=.3 td_curve=1 td_loop=1 time=fr_density,fr_pitch"},
{"Extreme Transformations","After The End","eng=sxg fx_freeze=1 fx_frzmode=1 fx_frzdecay=22 fx_dissolve=.3 fr_size=600 fr_density=4 fr_scatter=1 fr_reverse=.7 fr_pitch=-7 fr_mix=.6 sp_depth=.8 sp_decay=16 sp_collapse=.1 rt_order=3 out_gain=8"},
};
inline constexpr int kNumFactory = (int) (sizeof (kFactory) / sizeof (kFactory[0]));
static_assert (kNumFactory == 80);

// Message thread only. Returns false and names the culprit if the text contains anything unknown.
inline bool parsePatch (const char* text, Patch& out, std::string* error = nullptr)
{
    Patch p; std::string s (text); size_t i = 0;
    const auto mask = [&] (const std::string& list, uint64_t& m)
    {
        size_t a = 0;
        while (a <= list.size())
        {
            size_t b = list.find (',', a); if (b == std::string::npos) b = list.size();
            const int k = findParam (list.substr (a, b - a).c_str());
            if (k < 0 || ! params()[(size_t) k].mod) return false;
            m |= bit (k); a = b + 1;
        }
        return true;
    };
    while (i < s.size())
    {
        size_t e = s.find (' ', i); if (e == std::string::npos) e = s.size();
        const std::string tok = s.substr (i, e - i); i = e + 1; if (tok.empty()) continue;
        const size_t q = tok.find ('='); bool ok = q != std::string::npos;
        if (ok)
        {
            const std::string k = tok.substr (0, q), val = tok.substr (q + 1);
            if (k == "eng") { p.v[kSpOn] = val.find ('s') != std::string::npos; p.v[kFxOn] = val.find ('x') != std::string::npos; p.v[kFrOn] = val.find ('g') != std::string::npos; }
            else if (k == "evo") ok = mask (val, p.evoTargets);
            else if (k == "time") ok = mask (val, p.timeTargets);
            else if (k == "steps") for (size_t j = 0; j < 16 && j < val.size(); ++j) { p.steps[j].on = val[j] != '.'; p.steps[j].accent = val[j] == 'X'; }
            else if (k == "gates") for (size_t j = 0; j < 16 && j < val.size(); ++j) p.steps[j].gate = (float) (val[j] - '0') / 9.f;
            else if (k == "probs") for (size_t j = 0; j < 16 && j < val.size(); ++j) p.steps[j].prob = (float) (val[j] - '0') / 9.f;
            else
            {
                const int k2 = findParam (k.c_str()); ok = k2 >= 0;
                if (ok)
                {
                    // Locale-independent number parsing: hosts may run with a decimal comma.
                    double sign = 1, num = 0, frac = 0, scale = 1; bool dot = false;
                    for (char c : val) { if (c == '-') sign = -1; else if (c == '.') dot = true; else if (dot) { scale *= .1; frac += (c - '0') * scale; } else num = num * 10 + (c - '0'); }
                    const float x = (float) (sign * (num + frac)); const auto& d = params()[(size_t) k2];
                    ok = x >= d.min - 1.0e-6f && x <= d.max + 1.0e-6f; p.v[(size_t) k2] = x;
                }
            }
        }
        if (! ok) { if (error) *error = tok; return false; }
    }
    out = p; return true;
}
} // namespace xahax

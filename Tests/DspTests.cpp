// Framework-free DSP tests: silence, transparency, latency, stability, sample rates, block sizes, determinism, all presets, CPU.
#include "../Source/Routing/SilenceCore.h"
#include "../Source/Parameters/Randomizer.h"
#include "../Source/Presets/FactoryPresets.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
 static void ftz() { _mm_setcsr (_mm_getcsr() | 0x8040); }
#else
 static void ftz() {}
#endif
using namespace xahax;

// Counts heap use so the "no allocation while processing" rule is measured, not assumed.
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { ++gAllocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0)
{
    std::printf ("%s  %s  (%.5g, %.5g)\n", ok ? "PASS" : "FAIL", what, a, b); if (! ok) ++fails;
}
struct Buf { std::vector<float> L, R; Buf (size_t n = 0) : L (n), R (n) {} };

// Musical test signal: decaying detuned chords plus noise hits, wide stereo, peak around -6 dBFS.
static Buf music (double sr, double sec)
{
    const auto n = (size_t) (sr * sec); Buf b (n); Rng r; r.seed (5); float np = 0;
    static const double root[4] = { 110, 130.81, 98, 146.83 };
    for (size_t i = 0; i < n; ++i)
    {
        const double t = i / sr; const int bar = (int) (t / 0.5); const double u = t - bar * 0.5, env = std::exp (-u * 5); double l = 0, q = 0;
        for (int h = 1; h <= 5; ++h) for (int v = 0; v < 3; ++v)
        {
            const double f = root[bar & 3] * h * (v == 0 ? 1 : v == 1 ? 1.5 : 1.25);
            l += std::sin (6.283185307 * f * t) / h; q += std::sin (6.283185307 * f * 1.003 * t + 1) / h;
        }
        np = r.bi(); const double hit = std::exp (-u * 60) * 0.25;
        b.L[i] = (float) (l * 0.12 * env + np * hit); b.R[i] = (float) (q * 0.12 * env + r.bi() * hit);
    }
    return b;
}
static Buf render (const Patch& p, const Buf& in, double sr, int block, bool playing = true, SilenceCore* use = nullptr)
{
    std::unique_ptr<SilenceCore> own; if (! use) { own = std::make_unique<SilenceCore>(); own->prepare (sr); use = own.get(); }
    Buf b = in; Transport t; t.valid = t.playing = playing; t.bpm = 110;
    for (size_t i = 0; i < b.L.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, b.L.size() - i); t.ppq = i / sr * t.bpm / 60;
        use->process (b.L.data() + i, b.R.data() + i, n, p, t);
    }
    if (use->faults.load()) check (false, "engine produced non-finite audio", use->faults.load());
    return b;
}
static double rms (const std::vector<float>& x, size_t a = 0, size_t b = SIZE_MAX) { b = std::min (b, x.size()); double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double peak (const Buf& b) { double m = 0; for (auto* v : { &b.L, &b.R }) for (float x : *v) { if (! std::isfinite (x)) return 1e9; m = std::max (m, (double) std::fabs (x)); } return m; }
static Patch neutral() { Patch p; p.v[kSpOn] = p.v[kFxOn] = p.v[kFrOn] = 0; p.v[kOutProtect] = 0; return p; }

int main()
{
    ftz(); const double sr = 48000; const Buf m = music (sr, 6);
    { const Buf o = render (neutral(), m, sr, 256); double e = 0; for (size_t i = 0; i < o.L.size(); ++i) e = std::max (e, (double) std::fabs (o.L[i] - m.L[i])); check (e < 1e-6, "pass-through with all engines off", e); }

    for (int f = 0; f < 5; ++f)      // neutral STFT must return the input, delayed by exactly the reported latency
    {
        Patch p = neutral(); p.v[kFxOn] = 1; p.v[kFxFft] = (float) f; const int lat = SilenceCore::latencyFor (p.v);
        const Buf o = render (p, m, sr, 256); double e = 0; for (size_t i = (size_t) lat * 2; i < o.L.size(); ++i) e = std::max (e, (double) std::fabs (o.L[i] - m.L[i - (size_t) lat]));
        check (e < 1e-4, "spectral reconstruction, error at latency", e, lat);
        p.v[kOutMix] = 0.5f; const Buf h = render (p, m, sr, 100); e = 0; for (size_t i = (size_t) lat * 2; i < h.L.size(); ++i) e = std::max (e, (double) std::fabs (h.L[i] - m.L[i - (size_t) lat]));
        check (e < 1e-4, "global dry path is latency-aligned", e, lat);
    }
    { Patch p = neutral(); p.v[kFxOn] = p.v[kSpOn] = 1; p.v[kSpDepth] = 0; p.v[kSpMove] = 0; p.v[kRtMode] = 1; p.v[kRtBlend] = 1; const Buf o = render (p, m, sr, 256); const float g = 2.f / std::pow (2.f, .75f); double e = 0;
      for (size_t i = 8192; i < o.L.size(); ++i) e = std::max (e, (double) std::fabs (o.L[i] - g * m.L[i - 2048])); check (e < 2e-3, "parallel paths are latency-compensated", e); }

    // Frequency shift accuracy: 1000 Hz + 137 Hz
    { Buf s ((size_t) sr * 4); for (size_t i = 0; i < s.L.size(); ++i) s.L[i] = s.R[i] = 0.4f * (float) std::sin (6.283185307 * 1000 * i / sr);
      Patch p = neutral(); p.v[kFxOn] = 1; p.v[kFxShift] = 137; const Buf o = render (p, s, sr, 256);
      auto at = [&] (double f) { double a = 0, b = 0; const size_t n0 = 48000, n = 96000; for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / n); a += w * o.L[n0 + i] * std::cos (6.283185307 * f * i / sr); b += w * o.L[n0 + i] * std::sin (6.283185307 * f * i / sr); } return std::sqrt (a * a + b * b) * 4 / n; };
      check (at (1137) > 0.3 && at (1000) < 0.01, "spectral shift lands on 1137 Hz", at (1137), at (1000)); }
    // Pitch: +12 st turns 500 Hz into 1000 Hz; 15 kHz up an octave must not alias back into the band
    { Buf s ((size_t) sr * 4); for (size_t i = 0; i < s.L.size(); ++i) s.L[i] = s.R[i] = 0.4f * (float) std::sin (6.283185307 * 15000 * i / sr);
      Patch p = neutral(); p.v[kFrOn] = 1; p.v[kFrMix] = 1; p.v[kFrPitch] = 12; p.v[kFrFeedback] = 0; p.v[kFrScatter] = 0; const Buf o = render (p, s, sr, 256);
      check (rms (o.L, 48000) < 0.0063, "upward grains: alias of 15 kHz below -33 dB re input", 20 * std::log10 (rms (o.L, 48000) / 0.283 + 1e-12)); }

    // Freeze holds after the input stops; Capture & Decay fades
    for (int mode = 0; mode < 2; ++mode)
    {
        Buf s = m; for (size_t i = (size_t) (2 * sr); i < s.L.size(); ++i) s.L[i] = s.R[i] = 0;
        Patch p = neutral(); p.v[kFxOn] = p.v[kFxFreeze] = 1; p.v[kFxFrzMode] = (float) mode; p.v[kFxFrzDecay] = 2; const Buf o = render (p, s, sr, 256);
        const double a = rms (o.L, 110000, 130000), b = rms (o.L, 260000, 285000);
        check (mode == 0 ? (b > 0.6 * a && a > 0.01) : (b < 0.35 * a && a > 0.003), mode == 0 ? "snapshot freeze holds" : "capture & decay fades", a, b);
    }
    { Buf s = m; for (size_t i = (size_t) (2 * sr); i < s.L.size(); ++i) s.L[i] = s.R[i] = 0;
      Patch p = neutral(); p.v[kFrOn] = p.v[kFrFreeze] = 1; p.v[kFrMix] = 1; p.v[kFrFeedback] = 0; p.v[kFrScatter] = .6f; const Buf o = render (p, s, sr, 256); check (rms (o.L, 240000) > 0.01, "frozen grain buffer keeps playing", rms (o.L, 240000)); }
    // Space: decay and collapse do what they say
    { Buf s ((size_t) sr * 5); for (size_t i = 0; i < 2400; ++i) s.L[i] = m.L[i];
      auto tail = [&] (float dec, float col, double* side = nullptr) { Patch p = neutral(); p.v[kSpOn] = 1; p.v[kSpDepth] = 1; p.v[kSpDecay] = dec; p.v[kSpCollapse] = col; const Buf o = render (p, s, sr, 256);
          if (side) { double q = 0; for (size_t i = 0; i < o.L.size(); ++i) q += (o.L[i] - o.R[i]) * (o.L[i] - o.R[i]); *side = std::sqrt (q / (double) o.L.size()); } return rms (o.L, 48000, 96000); };
      double s0, s1; const double a = tail (.3f, 0), b = tail (8, 0, &s0), c = tail (8, 1, &s1);
      check (b > 100 * a, "decay lengthens the tail", a, b); check (c < 0.01 * b && s1 < 0.001 * s0, "collapse removes tail and width", c / b, s1 / s0); }
    // Negative Space
    { Buf s ((size_t) sr * 2); for (auto* v : { &s.L, &s.R }) std::fill (v->begin(), v->end(), 0.5f); Patch p = neutral(); p.v[kNsAmount] = 1; p.v[kNsGap] = .5f; for (auto& st : p.steps) st.on = st.accent = true;
      const Buf o = render (p, s, sr, 64); double lo = 1, hi = 0, jump = 0; for (size_t i = 24000; i < o.L.size(); ++i) { lo = std::min (lo, (double) o.L[i]); hi = std::max (hi, (double) o.L[i]); jump = std::max (jump, (double) std::fabs (o.L[i] - o.L[i - 1])); }
      check (lo < 0.001 && hi > 0.499 && jump < 0.005, "gaps open fully without steps", hi - lo, jump); }

    // Worst-case feedback, 60 s, then silence: bounded, and it decays
    { Buf s = music (sr, 60); for (size_t i = (size_t) (30 * sr); i < s.L.size(); ++i) s.L[i] = s.R[i] = 0;
      Patch p; p.v[kOutProtect] = 0; p.v[kRtFeedback] = .9f; p.v[kFrFeedback] = .95f; p.v[kFrMix] = 1; p.v[kSpDecay] = 20; p.v[kSpDepth] = 1; const Buf o = render (p, s, sr, 512);
      check (peak (o) < 12, "extreme feedback stays bounded (protection off)", peak (o)); const double a = rms (o.L, 31 * 48000, 33 * 48000), b = rms (o.L, 57 * 48000); check (b <= a * 1.05, "and does not grow after the input stops", a, b); }

    // Same seed, same sound; block size must not matter
    { Patch p; p.v[kEvAmount] = 1; p.v[kEvSpeed] = 1; p.evoTargets = bit (kFrPitch) | bit (kFxShift) | bit (kSpChar); const Buf a = render (p, m, sr, 256), b = render (p, m, sr, 256); check (a.L == b.L && a.R == b.R, "deterministic with a fixed seed"); 
      Patch q = randomise (p, RandomMode::Extreme, 1, 42, true), r = randomise (p, RandomMode::Extreme, 1, 42, true), t = randomise (p, RandomMode::Extreme, 1, 43, true); check (q.v == r.v && q.v != t.v, "random: same seed repeats, other seed differs");
      Patch l = p; for (int i = 0; i < 64; ++i) if (params()[(size_t) i].group == Group::Space) l.locks |= bit (i);
      q = randomise (l, RandomMode::Extreme, 1, 7, false); bool same = true, moved = false; for (int i = 0; i < kNumParams; ++i) { const auto g = params()[(size_t) i].group; if (g == Group::Space || g == Group::Routing || g == Group::Output) same &= q.v[(size_t) i] == p.v[(size_t) i]; if (g == Group::Spectral) moved |= q.v[(size_t) i] != p.v[(size_t) i]; }
      check (same && moved, "locks, routing and output survive randomising"); }

    // No allocation while processing, including structural switches
    { SilenceCore c; c.prepare (sr); Patch p; Transport t; float a[512] {}, b[512] {}; const long before = gAllocs.load(); for (int i = 0; i < 400; ++i) { p.v[kFxFft] = (float) (i / 40 % 5); p.v[kRtMode] = (float) (i / 25 % 3); p.v[kRtOrder] = (float) (i / 17 % 6); p.v[kSpOn] = (float) (i / 30 & 1); c.process (a, b, 512, p, t); } check (gAllocs.load() == before, "no heap allocation in the audio path", (double) (gAllocs.load() - before)); }
    // Silence stays silent
    { Buf z ((size_t) sr * 4); double worst = 0; for (auto& f : kFactory) { Patch p; std::string e; if (! parsePatch (f.data, p, &e)) { check (false, (std::string (f.name) + ": " + e).c_str()); continue; } worst = std::max (worst, peak (render (p, z, sr, 512))); } check (worst < 1e-5, "silence in, silence out for all presets", worst); }

    // Every sample rate, odd block sizes, random extreme patches
    for (double r : { 44100., 48000., 88200., 96000., 176400., 192000. })
    {
        const Buf s = music (r, 1.5); double worst = 0; SilenceCore c; c.prepare (r);
        for (uint32_t i = 0; i < 12; ++i) { Patch p = randomise (Patch(), RandomMode::Extreme, 1, i * 31 + 1, true); p.steps = randomPattern (i); p.v[kFxFft] = (float) (i % 5); worst = std::max (worst, peak (render (p, s, r, 1 + (int) (i * 97 % 1031), true, &c))); }
        check (worst <= 1.0, "random patches at sample rate, peak", r, worst);
    }

    // Presets: audible, bounded, and genuinely different from each other
    std::vector<std::array<double, 26>> feat; int quiet = 0, hot = 0; double cpuMax = 0; const char* cpuName = ""; const Buf s8 = music (sr, 8);
    for (auto& f : kFactory)
    {
        Patch p; parsePatch (f.data, p); const auto t0 = std::chrono::steady_clock::now(); const Buf o = render (p, s8, sr, 256);
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 8 * 100; if (cpu > cpuMax) { cpuMax = cpu; cpuName = f.name; }
        const double l = 20 * std::log10 (rms (o.L, 48000) / rms (s8.L, 48000) + 1e-9), pk = peak (o);
        if (l < -22) { ++quiet; std::printf ("      quiet %6.1f dB  %s\n", l, f.name); } if (l > 5 || pk > 1) { ++hot; std::printf ("      hot   %6.1f dB pk %.2f  %s\n", l, pk, f.name); }
        std::array<double, 26> v {}; static Fft fft; static bool ready = false; if (! ready) { fft.prepare (4096); ready = true; } std::vector<std::complex<float>> z (4096);
        for (size_t a = 48000; a + 4096 < o.L.size(); a += 4096)      // 16 log bands, 8 time slices, stereo width, crest
        {
            for (size_t i = 0; i < 4096; ++i) z[i] = o.L[a + i] * (0.5f - 0.5f * std::cos (6.2831853f * i / 4096)); fft.run (z.data(), false);
            double e = 0; for (int k = 2; k < 2048; ++k) { const double n = std::norm (z[(size_t) k]); v[(size_t) std::min (15., std::log2 (k / 2.) * 1.6)] += n; e += n; } v[16 + (a - 48000) * 8 / (o.L.size() - 48000)] += e;
        }
        double w = 0, q = 0; for (size_t i = 48000; i < o.L.size(); ++i) { w += std::pow (o.L[i] - o.R[i], 2); q += std::pow (o.L[i] + o.R[i], 2); }
        for (int i = 0; i < 24; ++i) v[(size_t) i] = 10 * std::log10 (v[(size_t) i] + 1e-6); v[24] = 10 * std::log10 (w / (q + 1e-9) + 1e-4); v[25] = 20 * std::log10 (pk / rms (o.L)); feat.push_back (v);
    }
    check (quiet == 0 && hot == 0, "all 80 presets have a usable level", quiet, hot);
    double near = 1e9; int na = 0, nb = 0; for (size_t a = 0; a < feat.size(); ++a) for (size_t b = 0; b < a; ++b) { double d = 0; for (size_t i = 0; i < 26; ++i) d += std::pow (feat[a][i] - feat[b][i], 2); d = std::sqrt (d / 26); if (d < near) { near = d; na = (int) a; nb = (int) b; } }
    std::printf ("      closest pair: %s / %s\n", kFactory[na].name, kFactory[nb].name); check (near > 1.0, "closest two presets still differ (dB rms over 26 features)", near);
    std::printf ("      heaviest preset: %s\n", cpuName); check (cpuMax < 60, "CPU, % of one core at 48 kHz", cpuMax);
    std::printf ("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}

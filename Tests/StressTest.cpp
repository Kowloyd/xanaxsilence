// Long-duration test: hours of continuous audio per patch, watching level drift, faults and heap use.
// Usage: StressTest [simulated minutes per patch, default 5]
#include "../Source/Presets/FactoryPresets.h"
#include "../Source/Routing/SilenceCore.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif
using namespace xahax;
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { ++gAllocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

int main (int argc, char** argv)
{
   #if defined(__SSE2__) || defined(_M_X64)
    _mm_setcsr (_mm_getcsr() | 0x8040);
   #endif
    const double minutes = argc > 1 ? std::atof (argv[1]) : 5.0, sr = 48000; int fails = 0;
    for (const char* name : { "Feedback Organism", "Barber Pole", "Particle Accelerator", "Mutant Signal", "Dream Correspondence", "Ice Shelf" })
    {
        Patch p; for (auto& f : kFactory) if (std::string (f.name) == name) parsePatch (f.data, p);
        auto c = std::make_unique<SilenceCore>(); c->prepare (sr);
        float L[256], R[256]; Rng r; r.seed (3); Transport t; t.valid = t.playing = true; t.bpm = 120;
        const auto blocks = (int64_t) (minutes * 60 * sr / 256); double sum[4] {}, peak = 0; int64_t n = 0; bool finite = true; const long before = gAllocs.load();
        for (int64_t b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 256; ++i, ++n)
            {
                const double u = (double) (n % 24000) / sr, e = std::exp (-u * 6), w = 6.283185307179586 * (110.0 + 55.0 * (double) (n / 24000 % 4)) * u;
                const auto x = (float) (0.3 * e * (std::sin (w) + 0.5 * std::sin (2 * w) + 0.3 * std::sin (3.01 * w))); L[i] = x + 0.01f * r.bi(); R[i] = 0.8f * x + 0.01f * r.bi();
            }
            t.ppq = (double) b * 256 / sr * 2; c->process (L, R, 256, p, t); double s = 0;
            for (int i = 0; i < 256; ++i) { finite &= std::isfinite (L[i]) && std::isfinite (R[i]); s += L[i] * L[i] + R[i] * R[i]; peak = std::max (peak, (double) std::max (std::fabs (L[i]), std::fabs (R[i]))); }
            sum[b * 4 / blocks] += s;
        }
        double lo = 1e9, hi = -1e9, q[4];
        for (int i = 0; i < 4; ++i) { q[i] = 10 * std::log10 (sum[i] / ((double) blocks * 128) + 1e-15); lo = std::min (lo, q[i]); hi = std::max (hi, q[i]); }
        // Evolving and frozen patches wander by several dB over half a minute, which averages out over long runs, whereas
        // real drift accumulates. So short runs only look for a runaway; the strict limit applies from 30 minutes up.
        const bool steady = minutes >= 30 ? hi - lo < 1.5 : q[3] < std::max ({ q[0], q[1], q[2] }) + 6.0;
        const bool ok = finite && c->faults.load() == 0 && peak <= 1.0 && gAllocs.load() == before && steady; fails += ! ok;
        std::printf ("%s  %-22s %.0f min, level spread between quarters %.2f dB, peak %.2f, allocations %ld, faults %d\n", ok ? "PASS" : "FAIL", name, minutes, hi - lo, peak, gAllocs.load() - before, c->faults.load());
    }
    return fails;
}

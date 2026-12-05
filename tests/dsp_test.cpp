// Asserts on src/Dsp.h (same checks as the Python prototype). Run: ctest -C Release
#include "../src/Dsp.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); ++failures; } } while (0)

constexpr double fs = 48000;

// "Plugin" at mix 0: 20 samples of latency + two all-pass sections (phase distortion, flat magnitude).
static std::vector<float> allpassPlugin (const std::vector<float>& x)
{
    std::vector<double> s (x.size() + 20, 0.0);
    for (size_t i = 0; i < x.size(); ++i)
        s[i + 20] = x[i];
    for (double f0 : { 300.0, 3000.0 })
    {
        const double w = 2 * pl::pi * f0 / fs, c = std::cos (w), al = std::sin (w) / (2 * 0.707);
        const double b[3] = { 1 - al, -2 * c, 1 + al }, a[3] = { 1 + al, -2 * c, 1 - al };
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& v : s)
        {
            const double y = (b[0] * v + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2) / a[0];
            x2 = x1, x1 = v, y2 = y1, y1 = y, v = y;
        }
    }
    std::vector<float> y (x.size());
    for (size_t i = 0; i < y.size(); ++i)
        y[i] = (float) s[i];
    return y;
}

int main()
{
    const size_t nIr = 16384;

    // Sweep and Dirac give the same IR; the latency is found.
    auto xs = pl::logSweep (fs, std::pow (10, -18 / 20.0), nIr);
    auto h = pl::deconvolve (xs, allpassPlugin (xs), nIr);
    auto xd = pl::dirac (1.0, nIr);
    auto hd = pl::deconvolve (xd, allpassPlugin (xd), nIr);
    const double e = pl::bandErrorDb (h, hd, fs);
    CHECK (e < -40, "sweep vs dirac %.1f dB", e);
    const int L = pl::peakIndex (h);
    CHECK (L >= 20 && L < 40, "latency %d", L);

    // Mode B restores the square's crest factor and nulls against the input.
    const size_t n = (size_t) (2 * fs);
    auto sq = pl::square (n, fs);
    const size_t seg0 = (size_t) fs / 2, segN = (size_t) fs;
    const auto orig = pl::levels (sq.data() + seg0, segN);

    auto padded = sq;
    padded.resize (n + 100);
    const auto solo = allpassPlugin (padded);
    const auto soloLv = pl::levels (solo.data() + seg0 + (size_t) L, segN);
    CHECK (soloLv.crestDb > orig.crestDb + 1, "solo crest %.2f should rise", soloLv.crestDb);

    for (int mode : { pl::reverseIr, pl::phaseOnly, pl::fullInverse })
    {
        auto fir = pl::designFir (h, L, 8192, mode);
        auto pre = pl::convolve (sq, fir.g);
        pre.resize (pre.size() + 100);
        const auto y = allpassPlugin (pre);
        const float* al = y.data() + seg0 + (size_t) (L + fir.D);
        const auto lv = pl::levels (al, segN);
        const double nd = pl::nullDb (al, sq.data() + seg0, segN);
        CHECK (std::abs (lv.crestDb - orig.crestDb) < 0.1, "mode %d crest %.2f", mode, lv.crestDb);
        CHECK (nd < -40, "mode %d null %.1f dB", mode, nd);
    }

    // Transparent plugin -> correction is a pure delay.
    std::vector<double> delta (4096, 0.0);
    delta[0] = 1;
    auto id = pl::designFir (delta, 0, 4096, pl::phaseOnly);
    double rest = 0;
    for (size_t i = 0; i < id.g.size(); ++i)
        rest += i == (size_t) id.D ? 0 : id.g[i] * id.g[i];
    CHECK (std::abs (id.g[(size_t) id.D] - 1) < 1e-3 && rest < 1e-6, "identity g[D]=%f rest=%g", id.g[(size_t) id.D], rest);

    // -12 dB plugin: A keeps -12, B is unity, C boosts but only up to gmax (+6 dB).
    for (auto& v : delta)
        v *= 0.25;
    CHECK (std::abs (pl::designFir (delta, 0, 4096, pl::reverseIr).g[3584] - 0.25) < 1e-3, "A gain");
    CHECK (std::abs (pl::designFir (delta, 0, 4096, pl::phaseOnly).g[3584] - 1.0) < 1e-3, "B gain");
    auto c = pl::designFir (delta, 0, 4096, pl::fullInverse);
    CHECK (std::abs (c.g[3584] - std::pow (10, 6 / 20.0)) < 1e-3 && c.regularized[100], "C capped at +6 dB: %f", c.g[3584]);

    // 1 kHz sine at 0 dBFS reads -3.01 LUFS.
    std::vector<float> sine (n);
    for (size_t i = 0; i < n; ++i)
        sine[i] = (float) std::sin (2 * pl::pi * 1000 * (double) i / fs);
    const double lu = pl::lufs (sine.data() + seg0, segN, fs);
    CHECK (std::abs (lu + 3.01) < 0.1, "lufs %.2f", lu);

    std::printf (failures ? "%d failures\n" : "OK\n", failures);
    return failures ? 1 : 0;
}

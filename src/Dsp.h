// PhaseLock DSP, no JUCE: measurement, FIR design, metrics and curves. Mirrors prototype/phaselock_proto.py.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <random>
#include <vector>

namespace pl
{
using cd = std::complex<double>;
constexpr double pi = 3.14159265358979323846;

inline size_t nextPow2 (size_t n)
{
    size_t p = 1;
    while (p < n)
        p <<= 1;
    return p;
}

// In-place radix-2 FFT; a.size() must be a power of two. inverse divides by n.
inline void fft (std::vector<cd>& a, bool inverse)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = 2 * pi / (double) len * (inverse ? 1 : -1);
        std::vector<cd> w (len / 2);
        for (size_t k = 0; k < len / 2; ++k)
            w[k] = std::polar (1.0, ang * (double) k);
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k)
            {
                const cd u = a[i + k], v = a[i + k + len / 2] * w[k];
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
    }
    if (inverse)
        for (auto& v : a)
            v /= (double) n;
}

template <typename T>
std::vector<cd> spectrum (const std::vector<T>& x, size_t n)
{
    std::vector<cd> X (n);
    std::copy_n (x.begin(), std::min (n, x.size()), X.begin());
    fft (X, false);
    return X;
}

// Full linear convolution (size x + g - 1).
template <typename A, typename B>
std::vector<float> convolve (const std::vector<A>& x, const std::vector<B>& g)
{
    const size_t m = x.size() + g.size() - 1, n = nextPow2 (m);
    auto X = spectrum (x, n), G = spectrum (g, n);
    for (size_t k = 0; k < n; ++k)
        X[k] *= G[k];
    fft (X, true);
    std::vector<float> y (m);
    for (size_t i = 0; i < m; ++i)
        y[i] = (float) X[i].real();
    return y;
}

//==============================================================================
// Stimuli
inline std::vector<float> logSweep (double fs, double amp, size_t tail, double T = 2.0, double f1 = 10.0)
{
    const size_t n = (size_t) (T * fs);
    const double R = std::log (fs / 2 / f1);
    std::vector<float> x (n + tail, 0.0f);
    for (size_t i = 0; i < n; ++i)
        x[i] = (float) (amp * std::sin (2 * pi * f1 * T / R * (std::exp ((double) i / fs * R / T) - 1)));
    return x;
}

inline std::vector<float> dirac (double amp, size_t tail)
{
    std::vector<float> x (tail + 1, 0.0f);
    x[0] = (float) amp;
    return x;
}

inline std::vector<float> square (size_t n, double fs, double f = 100, double amp = 0.5)
{
    std::vector<float> x (n);
    for (size_t i = 0; i < n; ++i)
        x[i] = (float) (std::fmod ((double) i * f / fs, 1.0) < 0.5 ? amp : -amp);
    return x;
}

inline std::vector<float> pinkNoise (size_t n, unsigned seed = 1, double rmsOut = 0.1)
{
    const size_t m = nextPow2 (n);
    std::mt19937 rng (seed);
    std::normal_distribution<double> nd;
    std::vector<cd> X (m);
    for (auto& v : X)
        v = nd (rng);
    fft (X, false);
    X[0] = 0;
    for (size_t k = 1; k <= m / 2; ++k)
    {
        X[k] /= std::sqrt ((double) k);
        if (k < m / 2)
            X[m - k] = std::conj (X[k]);
    }
    fft (X, true);
    std::vector<float> x (n);
    double e = 0;
    for (size_t i = 0; i < n; ++i)
        e += X[i].real() * X[i].real();
    const double s = rmsOut / std::sqrt (e / (double) n);
    for (size_t i = 0; i < n; ++i)
        x[i] = (float) (X[i].real() * s);
    return x;
}

//==============================================================================
// Measurement analysis

// IR from stimulus x and response y (same length): H = Y·conj(X) / (|X|² + ε). First nIr samples.
inline std::vector<double> deconvolve (const std::vector<float>& x, const std::vector<float>& y, size_t nIr)
{
    const size_t n = nextPow2 (std::max (x.size(), y.size()));
    auto X = spectrum (x, n), Y = spectrum (y, n);
    double maxP = 0;
    for (auto& v : X)
        maxP = std::max (maxP, std::norm (v));
    for (size_t k = 0; k < n; ++k)
        Y[k] = Y[k] * std::conj (X[k]) / (std::norm (X[k]) + 1e-10 * maxP);
    fft (Y, true);
    std::vector<double> h (nIr);
    for (size_t i = 0; i < nIr && i < n; ++i)
        h[i] = Y[i].real();
    return h;
}

// Pure latency of an IR: its peak (= peak of the stimulus/response cross-correlation).
inline int peakIndex (const std::vector<double>& h)
{
    size_t best = 0;
    for (size_t i = 1; i < h.size(); ++i)
        if (std::abs (h[i]) > std::abs (h[best]))
            best = i;
    return (int) best;
}

// Relative difference of two IRs in [lo, hi] Hz, in dB (linearity, time variance, sweep vs Dirac).
inline double bandErrorDb (const std::vector<double>& a, const std::vector<double>& b, double fs, double lo = 20, double hi = 20000)
{
    const size_t n = nextPow2 (std::max (a.size(), b.size()));
    auto A = spectrum (a, n), B = spectrum (b, n);
    hi = std::min (hi, 0.45 * fs);
    double num = 0, den = 0;
    for (size_t k = 0; k <= n / 2; ++k)
    {
        const double f = (double) k * fs / (double) n;
        if (f >= lo && f <= hi)
        {
            num += std::norm (A[k] - B[k]);
            den += std::norm (B[k]);
        }
    }
    return 10 * std::log10 (std::max (num, 1e-300) / std::max (den, 1e-300));
}

inline double energyRatioDb (const std::vector<double>& a, const std::vector<double>& b)
{
    double ea = 1e-300, eb = 1e-300;
    for (double v : a)
        ea += v * v;
    for (double v : b)
        eb += v * v;
    return 10 * std::log10 (ea / eb);
}

//==============================================================================
// Correction FIR
enum Mode
{
    reverseIr,   // A: conj(H)                 -> total |H|², phase 0
    phaseOnly,   // B: conj(H)/|Hs|            -> total |H|,  phase 0
    fullInverse, // C: conj(H)/(|Hs|²+ε)       -> total flat, phase 0, |G| <= gmax
    off          // D: pure delay
};

struct Fir
{
    std::vector<float> g;          // N taps
    int D = 0;                     // latency the FIR adds
    size_t M = 0;                  // design grid (FFT size)
    std::vector<char> regularized; // bins 0..M/2 where ε > 0 (mode C)
};

// |H| smoothed over `frac` octave (power average), bins 0..K-1.
inline std::vector<double> smoothMag (const std::vector<cd>& H, size_t K, double frac)
{
    std::vector<double> c (K + 1, 0.0), out (K);
    for (size_t k = 0; k < K; ++k)
        c[k + 1] = c[k] + std::norm (H[k]);
    const double r = std::pow (2.0, frac / 2);
    for (size_t k = 0; k < K; ++k)
    {
        const size_t lo = std::min ((size_t) std::floor ((double) k / r), K - 1);
        const size_t hi = std::max (std::min ((size_t) std::ceil ((double) k * r) + 1, K), lo + 1);
        out[k] = std::sqrt ((c[hi] - c[lo]) / (double) (hi - lo));
    }
    return out;
}

// Pre-filter for IR h whose pure latency L is removed first, so only the excess phase is corrected.
inline Fir designFir (const std::vector<double>& h, int L, size_t N, int mode, double gmaxDb = 6, double frac = 1.0 / 6)
{
    Fir f;
    f.D = (int) (N - N / 8); // g is anticausal: delayed D, leaving N/8 for the causal tail
    f.g.assign (N, 0.0f);
    if (mode == off)
    {
        f.g[(size_t) f.D] = 1.0f;
        return f;
    }

    const size_t M = f.M = nextPow2 (std::max (h.size(), N)), K = M / 2 + 1;
    std::vector<cd> H (M);
    for (size_t i = 0; i < h.size(); ++i)
        H[(i + M - (size_t) L) % M] = h[i];
    fft (H, false);
    const auto Hs = smoothMag (H, K, frac);
    const double gmax = std::pow (10.0, gmaxDb / 20);
    f.regularized.assign (K, 0);

    std::vector<cd> G (M);
    for (size_t k = 0; k < K; ++k)
    {
        const double s = std::max (Hs[k], 1e-12);
        if (mode == reverseIr)
            G[k] = std::conj (H[k]);
        else if (mode == phaseOnly)
            G[k] = std::conj (H[k]) / s;
        else
        {
            const double eps = std::max (0.0, s / gmax - s * s);
            f.regularized[k] = eps > 0;
            G[k] = std::conj (H[k]) / (s * s + eps);
        }
        if (k > 0 && k < M / 2)
            G[M - k] = std::conj (G[k]);
    }
    fft (G, true);

    const double w = 0.1 * (double) (N - 1) / 2; // Tukey(0.1)
    for (size_t i = 0; i < N; ++i)
    {
        const double e = (double) std::min (i, N - 1 - i);
        const double win = e < w ? 0.5 * (1 - std::cos (pi * e / w)) : 1.0;
        f.g[i] = (float) (G[(i + M - (size_t) f.D) % M].real() * win);
    }
    return f;
}

//==============================================================================
// Metrics
struct Levels
{
    double peakDb, rmsDb, crestDb;
};

inline double toDb (double v) { return 20 * std::log10 (std::max (v, 1e-15)); }

inline Levels levels (const float* x, size_t n)
{
    double p = 0, e = 0;
    for (size_t i = 0; i < n; ++i)
    {
        p = std::max (p, (double) std::abs (x[i]));
        e += (double) x[i] * x[i];
    }
    const double r = std::sqrt (e / (double) std::max (n, (size_t) 1));
    return { toDb (p), toDb (r), toDb (p) - toDb (r) };
}

// Loudness: BS.1770 K-weighting, no gating (the test signals are stationary).
inline double lufs (const float* x, size_t n, double fs)
{
    auto biquad = [] (std::vector<double>& s, const double b[3], const double a[3])
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& v : s)
        {
            const double y = (b[0] * v + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2) / a[0];
            x2 = x1, x1 = v, y2 = y1, y1 = y, v = y;
        }
    };
    std::vector<double> s (x, x + n);
    { // high shelf +4 dB (RBJ form of the BS.1770 pre-filter, as in pyloudnorm)
        const double A = std::pow (10.0, 4.0 / 40), w = 2 * pi * 1500.0 / fs, c = std::cos (w), al = std::sin (w) / std::sqrt (2.0), q = 2 * std::sqrt (A) * al;
        const double b[3] = { A * ((A + 1) + (A - 1) * c + q), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - q) };
        const double a[3] = { (A + 1) - (A - 1) * c + q, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - q };
        biquad (s, b, a);
    }
    { // high pass @ 38 Hz
        const double w = 2 * pi * 38.13 / fs, c = std::cos (w), al = std::sin (w) / (2 * 0.5);
        const double b[3] = { (1 + c) / 2, -(1 + c), (1 + c) / 2 };
        const double a[3] = { 1 + al, -2 * c, 1 - al };
        biquad (s, b, a);
    }
    double e = 0;
    for (double v : s)
        e += v * v;
    return -0.691 + 10 * std::log10 (std::max (e / (double) std::max (n, (size_t) 1), 1e-30));
}

// Depth of (y·gain − ref) relative to ref, in dB.
inline double nullDb (const float* y, const float* ref, size_t n, double gain = 1)
{
    double d = 0, r = 1e-300;
    for (size_t i = 0; i < n; ++i)
    {
        d += std::pow (y[i] * gain - ref[i], 2);
        r += (double) ref[i] * ref[i];
    }
    return 10 * std::log10 (std::max (d, r * 1e-20) / r); // floor -200 dB
}

//==============================================================================
// Excess phase (deg) and group delay (ms) of h (optionally convolved with g), after removing `shift` samples.
inline void phaseCurves (const std::vector<double>& h, const std::vector<float>* g, int shift, double fs,
                         const std::vector<float>& freqs, std::vector<float>& phaseDeg, std::vector<float>& gdMs)
{
    const size_t n = nextPow2 (h.size() + (g ? g->size() : 0)), K = n / 2 + 1;
    auto H = spectrum (h, n);
    if (g)
    {
        auto G = spectrum (*g, n);
        for (size_t k = 0; k < n; ++k)
            H[k] *= G[k];
    }
    std::vector<double> ph (K);
    double prev = 0, offset = 0;
    for (size_t k = 0; k < K; ++k)
    {
        double p = std::arg (H[k]) + 2 * pi * (double) k * shift / (double) n;
        p = std::remainder (p, 2 * pi);
        if (k > 0)
        {
            const double d = p + offset - prev;
            offset -= 2 * pi * std::round (d / (2 * pi));
        }
        ph[k] = prev = p + offset;
    }
    phaseDeg.resize (freqs.size());
    gdMs.resize (freqs.size());
    for (size_t i = 0; i < freqs.size(); ++i)
    {
        const size_t k = std::clamp ((size_t) std::lround (freqs[i] * (double) n / fs), (size_t) 1, K - 2);
        phaseDeg[i] = (float) (ph[k] * 180 / pi);
        gdMs[i] = (float) (-(ph[k + 1] - ph[k - 1]) / (2 * 2 * pi * fs / (double) n) * 1000);
    }
}
} // namespace pl

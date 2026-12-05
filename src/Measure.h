// Background work on the "probe": a second instance of the child (same state, mix at 0), so the audio never stops.
//  Learn:   measures the IR per channel (2 passes at -18 dBFS + 1 at -30), latency, linearity and leakage.
//  Analyze: designs the FIR for the current settings, runs pink noise and a 100 Hz square through
//           FIR + probe to get the make-up gain, and builds the verification data.
#pragma once
#include "Dsp.h"
#include <juce_audio_processors/juce_audio_processors.h>

inline void prepareInstance (juce::AudioPluginInstance& p, double sr, int bs)
{
    p.enableAllBuses();
    if (auto* in = p.getBus (true, 0))
        in->setCurrentLayout (juce::AudioChannelSet::stereo());
    if (auto* out = p.getBus (false, 0))
        out->setCurrentLayout (juce::AudioChannelSet::stereo());
    p.setRateAndBufferSizeDetails (sr, bs);
    p.prepareToPlay (sr, bs);
}

// The child's dry/wet parameter, guessed by name; -1 if none.
inline int autoMixParam (juce::AudioProcessor& p)
{
    auto& ps = p.getParameters();
    for (auto* key : { "dry/wet", "dry wet", "mix", "wet", "blend", "amount", "depth" })
        for (int k = 0; k < ps.size(); ++k)
            if (ps[k]->getName (64).toLowerCase().contains (key))
                return k;
    return -1;
}

struct LearnResult
{
    double sampleRate = 0;
    int blockSize = 0;
    bool dirac = false;
    std::vector<double> ir[2]; // L->L, R->R
    int latencyMeasured[2] {};
    int latencyReported = 0;
    double nonlinearDb = -300, varianceDb = -300, leakDb = -300;

    static constexpr double threshold = -40, leakThreshold = -60;
    bool nonlinear() const { return nonlinearDb > threshold || varianceDb > threshold; }
    bool leaks() const { return leakDb > leakThreshold; }
    int latency() const { return std::min (latencyMeasured[0], latencyMeasured[1]); } // common to both channels
};

struct Settings
{
    int mode = pl::phaseOnly, length = 8192, gainMode = 0; // gainMode: 0 RMS, 1 peak, 2 LUFS
    double gmaxDb = 6;
    bool operator== (const Settings& o) const { return mode == o.mode && length == o.length && gainMode == o.gainMode && gmaxDb == o.gmaxDb; }
};

struct Analysis
{
    Settings settings;
    pl::Fir fir[2];
    double gainDb = 0;     // corrected chain make-up
    double soloGainDb = 0; // "plugin solo" make-up (level-matched A/B)
    // verification (square, channel L)
    std::vector<float> sqOrig, sqSolo, sqCorr; // 2 periods, raw
    pl::Levels lvOrig {}, lvSolo {}, lvCorr {};
    double nullSolo = 0, nullCorr = 0;
    std::vector<float> freqs, phasePlugin, phaseChain, gdPlugin, gdChain;
    std::vector<char> regularized; // per freq point
};

class Worker : public juce::Thread
{
public:
    static constexpr size_t irLength = 65536; // = the longest FIR
    using Done = std::function<void (std::shared_ptr<LearnResult>, std::shared_ptr<Analysis>)>;

    // learn == nullptr -> measure first. getSettings() is read when the analysis starts (latest UI values).
    Worker (juce::AudioPluginInstance& probe, std::shared_ptr<LearnResult> learned, bool useDirac,
            std::function<Settings()> getSettings, Done d)
        : Thread ("PhaseLock worker"), p (probe), r (std::move (learned)), dirac (useDirac),
          settings (std::move (getSettings)), done (std::move (d))
    {
    }

    ~Worker() override { stopThread (20000); }
    bool isLearning() const { return learning; }

    void run() override
    {
        if (r == nullptr)
        {
            learning = true;
            r = std::make_shared<LearnResult>();
            r->sampleRate = p.getSampleRate();
            r->blockSize = p.getBlockSize();
            r->dirac = dirac;
            r->latencyReported = p.getLatencySamples();
            learn();
            learning = false;
        }
        if (threadShouldExit())
            return;
        auto a = analyze (settings());
        if (! threadShouldExit())
            juce::MessageManager::callAsync ([d = done, rr = r, a] { d (rr, a); });
    }

private:
    juce::AudioPluginInstance& p;
    std::shared_ptr<LearnResult> r;
    bool dirac;
    std::function<Settings()> settings;
    Done done;
    std::atomic<bool> learning { false };

    double fs() const { return r->sampleRate; }

    // Plays in[0]/in[1] (an empty vector = silence) through the probe; returns both outputs.
    std::array<std::vector<float>, 2> play (const std::vector<float>& inL, const std::vector<float>& inR)
    {
        const size_t len = std::max (inL.size(), inR.size());
        const int block = r->blockSize;
        const int nch = std::max ({ 2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels() });
        juce::AudioBuffer<float> buf (nch, block);
        juce::MidiBuffer midi;
        p.reset();
        for (int i = 0; i < (int) fs() / 4; i += block) // flush the tail of the previous run
        {
            buf.clear();
            p.processBlock (buf, midi);
        }
        std::array<std::vector<float>, 2> y { std::vector<float> (len), std::vector<float> (len) };
        const std::vector<float>* in[2] = { &inL, &inR };
        for (size_t pos = 0; pos < len && ! threadShouldExit(); pos += (size_t) block)
        {
            const int n = (int) std::min ((size_t) block, len - pos);
            buf.clear();
            for (int c = 0; c < 2; ++c)
                if (pos < in[c]->size())
                    buf.copyFrom (c, 0, in[c]->data() + pos, (int) std::min ((size_t) n, in[c]->size() - pos));
            midi.clear();
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                std::copy_n (buf.getReadPointer (std::min (c, buf.getNumChannels() - 1)), n, y[(size_t) c].begin() + (long) pos);
        }
        return y;
    }

    std::vector<float> stimulus (double dB) const
    {
        const double amp = std::pow (10.0, dB / 20);
        return dirac ? pl::dirac (amp, irLength) : pl::logSweep (fs(), amp, irLength);
    }

    void learn()
    {
        const auto x18 = stimulus (-18), x30 = stimulus (-30);
        const std::vector<float> none;
        for (int ch = 0; ch < 2 && ! threadShouldExit(); ++ch)
        {
            auto run = [&] (const std::vector<float>& x) { return ch == 0 ? play (x, none) : play (none, x); };
            auto a = run (x18), b = run (x18), c = run (x30);
            if (threadShouldExit())
                return;
            const auto ha = pl::deconvolve (x18, a[(size_t) ch], irLength);
            const auto hb = pl::deconvolve (x18, b[(size_t) ch], irLength);
            const auto hc = pl::deconvolve (x30, c[(size_t) ch], irLength);
            const auto cross = pl::deconvolve (x18, a[(size_t) (1 - ch)], irLength);

            auto& h = r->ir[ch];
            h.resize (irLength);
            for (size_t i = 0; i < irLength; ++i)
                h[i] = 0.5 * (ha[i] + hb[i]);
            r->latencyMeasured[ch] = pl::peakIndex (h);
            r->varianceDb = std::max (r->varianceDb, pl::bandErrorDb (ha, hb, fs()));
            r->nonlinearDb = std::max (r->nonlinearDb, pl::bandErrorDb (hc, h, fs()));
            r->leakDb = std::max (r->leakDb, pl::energyRatioDb (cross, h));
        }
    }

    double level (const float* x, size_t n, int gainMode) const
    {
        const auto lv = pl::levels (x, n);
        return gainMode == 1 ? lv.peakDb : gainMode == 2 ? pl::lufs (x, n, fs()) : lv.rmsDb;
    }

    std::shared_ptr<Analysis> analyze (const Settings& s)
    {
        auto a = std::make_shared<Analysis>();
        a->settings = s;
        const int L = r->latency();
        for (int c = 0; c < 2; ++c)
            a->fir[c] = pl::designFir (r->ir[c], L, (size_t) s.length, s.mode, s.gmaxDb);
        const int D = a->fir[0].D;

        const size_t n = (size_t) (2 * fs()), seg0 = n / 4, segN = n / 2;
        const auto sq = pl::square (n, fs()), pink = pl::pinkNoise (n);
        std::vector<float> outSolo, outCorr; // square results, channel L, aligned
        double gain = 0, soloGain = 0;
        for (auto* x : { &pink, &sq })
        {
            auto preL = pl::convolve (*x, a->fir[0].g), preR = pl::convolve (*x, a->fir[1].g);
            preL.resize (preL.size() + (size_t) L);
            preR.resize (preR.size() + (size_t) L);
            auto corr = play (preL, preR)[0];
            auto xs = *x;
            xs.resize (n + (size_t) L);
            auto solo = play (xs, xs)[0];
            if (threadShouldExit())
                return a;
            const float* yc = corr.data() + L + D;
            const float* ys = solo.data() + L;
            const double ref = level (x->data() + seg0, segN, s.gainMode);
            gain += 0.5 * (ref - level (yc + seg0, segN, s.gainMode));
            soloGain += 0.5 * (ref - level (ys + seg0, segN, s.gainMode));
            if (x == &sq)
            {
                outCorr.assign (yc, yc + n);
                outSolo.assign (ys, ys + n);
            }
        }
        a->gainDb = gain;
        a->soloGainDb = soloGain;

        const size_t win = (size_t) (2 * fs() / 100);
        a->sqOrig.assign (sq.begin() + (long) seg0, sq.begin() + (long) (seg0 + win));
        a->sqSolo.assign (outSolo.begin() + (long) seg0, outSolo.begin() + (long) (seg0 + win));
        a->sqCorr.assign (outCorr.begin() + (long) seg0, outCorr.begin() + (long) (seg0 + win));
        a->lvOrig = pl::levels (sq.data() + seg0, segN);
        a->lvSolo = pl::levels (outSolo.data() + seg0, segN);
        a->lvCorr = pl::levels (outCorr.data() + seg0, segN);
        a->nullSolo = pl::nullDb (outSolo.data() + seg0, sq.data() + seg0, segN, std::pow (10.0, soloGain / 20));
        a->nullCorr = pl::nullDb (outCorr.data() + seg0, sq.data() + seg0, segN, std::pow (10.0, gain / 20));

        for (double f = 20; f <= std::min (20000.0, 0.45 * fs()); f *= std::pow (2.0, 1.0 / 24))
            a->freqs.push_back ((float) f);
        pl::phaseCurves (r->ir[0], nullptr, L, fs(), a->freqs, a->phasePlugin, a->gdPlugin);
        pl::phaseCurves (r->ir[0], &a->fir[0].g, L + D, fs(), a->freqs, a->phaseChain, a->gdChain);
        const auto& reg = a->fir[0].regularized;
        for (float f : a->freqs)
            a->regularized.push_back (reg.empty() ? 0 : reg[std::min (reg.size() - 1, (size_t) std::lround (f * (double) a->fir[0].M / fs()))]);
        return a;
    }
};

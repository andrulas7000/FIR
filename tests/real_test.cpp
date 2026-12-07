// End-to-end check with a real plugin, offline (same Worker as PhaseLock):
//   phaselock_real "<path.vst3>" [mix|none]
// Learns the plugin at 48 kHz / 512 with its mix at 0 (auto-detected, or "none" = leave as is),
// then analyses modes A-D and prints latency, linearity, gains, crest factors and null depths.
// Alignment is checked at the latency PhaseLock would report (L + D): a wrong latency ruins the null.
#include "../src/Measure.h"
#include <cstdio>

using namespace juce;

int main (int argc, char* argv[])
{
    if (argc < 2)
        return 2;
    ScopedJuceInitialiser_GUI init;
    AudioPluginFormatManager formats;
    addDefaultFormatsToManager (formats);

    OwnedArray<PluginDescription> found;
    for (auto* f : formats.getFormats())
        if (found.isEmpty())
            f->findAllTypesForFile (found, String::fromUTF8 (argv[1]));
    if (found.isEmpty())
        return std::printf ("no plugin in %s\n", argv[1]), 3;

    int pick = 0; // FIR_PICK=<name> chooses one plugin inside a shell (WaveShell)
    const auto want = SystemStats::getEnvironmentVariable ("FIR_PICK", {});
    for (int i = 0; i < found.size() && want.isNotEmpty(); ++i)
        if (want == "?")
            std::printf ("  %s\n", found[i]->name.toRawUTF8());
        else if (found[i]->name.equalsIgnoreCase (want))
            pick = i;
    if (want == "?")
        return 0;
    String err;
    auto p = formats.createPluginInstance (*found[pick], 48000, 512, err);
    if (p == nullptr)
        return std::printf ("load failed: %s\n", err.toRawUTF8()), 4;
    const int mix = argc > 2 && String (argv[2]) == "none" ? -1 : autoMixParam (*p);
    if (mix >= 0)
        p->getParameters()[mix]->setValue (0.0f);
    auto& ps = p->getParameters();
    for (int i = 3; i < argc; ++i) // "--list" or "Name=normalisedValue"
    {
        const String a = String::fromUTF8 (argv[i]);
        for (auto* q : ps)
            if (a == "--list")
                std::printf ("  [%s] = %.3f (%s)\n", q->getName (60).toRawUTF8(), q->getValue(), q->getCurrentValueAsText().toRawUTF8());
            else if (q->getName (60).equalsIgnoreCase (a.upToFirstOccurrenceOf ("=", false, false)))
            {
                q->setValue (a.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
                std::printf ("  set %s -> %s\n", q->getName (60).toRawUTF8(), q->getCurrentValueAsText().toRawUTF8());
            }
        if (a == "--list")
            return 0;
    }
    prepareInstance (*p, 48000, 512);
    std::printf ("== %s  (mix param: %s)\n", p->getName().toRawUTF8(),
                 mix >= 0 ? p->getParameters()[mix]->getName (40).toRawUTF8() : "none");

    std::shared_ptr<LearnResult> learned;
    for (int mode : { pl::off, pl::reverseIr, pl::phaseOnly, pl::fullInverse })
    {
        Settings s;
        s.length = SystemStats::getEnvironmentVariable ("FIR_N", String (s.length)).getIntValue(); // FIR length to test
        s.mode = mode;
        std::shared_ptr<Analysis> a;
        bool finished = false;
        Worker w (*p, learned, false, [s] { return s; }, [&] (auto r, auto an) { learned = r, a = an, finished = true; });
        w.startThread();
        while (! finished)
            MessageManager::getInstance()->runDispatchLoopUntil (50);

        if (mode == pl::off)
            std::printf ("latency reported %d, measured %d/%d | nonlinear %.1f dB, variance %.1f dB, leak %.1f dB%s\n",
                         learned->latencyReported, learned->latencyMeasured[0], learned->latencyMeasured[1], learned->nonlinearDb,
                         learned->varianceDb, learned->leakDb, learned->nonlinear() ? "  -> NOT LINEAR" : "");
        if (mode == pl::off)
            std::printf ("square 100 Hz  original crest %.2f dB | plugin solo crest %.2f dB, null %.1f dB (gain %+.2f)\n",
                         a->lvOrig.crestDb, a->lvSolo.crestDb, a->nullSolo, a->soloGainDb);
        std::printf ("  mode %c: crest %.2f dB, peak %.2f dBFS, null %.1f dB, gain %+.2f dB, total latency %d\n",
                     "ABCD"[mode], a->lvCorr.crestDb, a->lvCorr.peakDb, a->nullCorr, a->gainDb, learned->latency() + a->fir[0].D);
    }
    p->releaseResources();
    return 0;
}

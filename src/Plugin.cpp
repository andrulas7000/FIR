// PhaseLock: hosts one plugin ("the child") and puts a FIR in front of it that cancels the phase
// distortion the child adds at mix 0 %. See README.md and prototype/phaselock_proto.py.
#include "Measure.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

using namespace juce;

static constexpr int numMacros = 8;

// juce::String reads a plain const char* as ASCII: every literal with accents or symbols needs _u.
static String operator""_u (const char* s, size_t n) { return String::fromUTF8 (s, (int) n); }
static const StringArray modeNames { "A: Reverse IR", "B: Phase only", "C: Full inverse", "D: Off" };
static const StringArray lengthNames { "1024", "2048", "4096", "8192", "16384", "32768", "65536" };
static const StringArray gainModeNames { "RMS", "Pico", "LUFS" };

//==============================================================================
// Scans each plugin file in FIRScanner (next to our binary). A crash there only fails that file.
struct OutOfProcessScanner : KnownPluginList::CustomScanner
{
    bool findPluginTypesFor (AudioPluginFormat& format, OwnedArray<PluginDescription>& result, const String& fileOrId) override
    {
        auto exe = File::getSpecialLocation (File::currentExecutableFile)
                       .getSiblingFile (JUCE_WINDOWS ? "FIRScanner.exe" : "FIRScanner");
        if (! exe.existsAsFile())
        {
            // ponytail: in-process fallback when the scanner isn't installed; a crashing plugin then takes the host down.
            format.findAllTypesForFile (result, fileOrId);
            return true;
        }

        TemporaryFile out;
        ChildProcess p;
        if (! p.start (StringArray { exe.getFullPathName(), format.getName(), fileOrId, out.getFile().getFullPathName() }, 0))
            return false;

        for (int waited = 0; ! p.waitForProcessToFinish (100); waited += 100)
            if (shouldExit() || waited > 120000) // a plugin that hangs for 2 min counts as failed
            {
                p.kill();
                return false;
            }

        if (p.getExitCode() != 0)
            return false;

        if (auto xml = parseXML (out.getFile()))
            for (auto* e : xml->getChildIterator())
                if (auto d = std::make_unique<PluginDescription>(); d->loadFromXml (*e))
                    result.add (d.release());
        return true;
    }
};

// One per process, shared by every PhaseLock instance: formats and the saved plugin list.
struct Host : ChangeListener
{
    AudioPluginFormatManager formats;
    KnownPluginList list;
    ApplicationProperties props;

    Host()
    {
        addDefaultFormatsToManager (formats);
        PropertiesFile::Options o;
        o.applicationName = "FIR";
        o.folderName = "FIR";
        o.filenameSuffix = "settings";
        o.osxLibrarySubFolder = "Application Support";
        props.setStorageParameters (o);
        if (auto xml = props.getUserSettings()->getXmlValue ("pluginList"))
            list.recreateFromXml (*xml);
        list.setCustomScanner (std::make_unique<OutOfProcessScanner>());
        list.addChangeListener (this);
    }

    ~Host() override { list.removeChangeListener (this); }

    void changeListenerCallback (ChangeBroadcaster*) override
    {
        if (auto xml = list.createXml())
            props.getUserSettings()->setValue ("pluginList", xml.get());
        props.saveIfNeeded();
    }

    File deadMansPedal() { return props.getUserSettings()->getFile().getSiblingFile ("scan-in-progress.txt"); }
};

//==============================================================================
struct ChildWindow : DocumentWindow
{
    std::function<void()> onClose;

    ChildWindow (AudioProcessorEditor* ed, const String& name, std::function<void()> closeFn)
        : DocumentWindow (name, Colours::darkgrey, closeButton), onClose (std::move (closeFn))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (ed, true);
        setResizable (ed->isResizable(), false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override { onClose(); } // deletes this window
};

static String irToBase64 (const std::vector<double>& h)
{
    double peak = 0;
    for (double v : h)
        peak = jmax (peak, std::abs (v));
    size_t n = h.size();
    while (n > 1 && std::abs (h[n - 1]) < peak * 1e-7) // trims the silent tail to keep projects small
        --n;
    std::vector<float> f (n);
    for (size_t i = 0; i < n; ++i)
        f[i] = (float) h[i];
    return MemoryBlock (f.data(), f.size() * sizeof (float)).toBase64Encoding();
}

static std::vector<double> irFromBase64 (const String& s)
{
    MemoryBlock m;
    m.fromBase64Encoding (s);
    auto* f = static_cast<const float*> (m.getData());
    std::vector<double> h (Worker::irLength, 0.0);
    for (size_t i = 0; i < jmin (h.size(), m.getSize() / sizeof (float)); ++i)
        h[i] = f[i];
    return h;
}

//==============================================================================
class PhaseLock : public AudioProcessor, public ChangeBroadcaster, private AudioProcessorListener, private Timer
{
public:
    SharedResourcePointer<Host> host;
    AudioProcessorValueTreeState params { *this, nullptr, "PARAMS", makeLayout() };
    std::unique_ptr<AudioPluginInstance> child; // swapped only on the message thread, under childLock
    std::array<std::atomic<int>, numMacros> macroMap;    // macro -> child parameter index, -1 = none
    std::array<std::atomic<float>, numMacros> lastMacro; // last value sent; NaN forces a resend
    String loadError, learnError, relearnReason;
    int mixChoice = -2; // -2 auto, -1 "already at 0", else child parameter index
    bool useDirac = false;
    std::shared_ptr<LearnResult> learned;
    std::shared_ptr<Analysis> analysis;

    PhaseLock()
        : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo()).withOutput ("Out", AudioChannelSet::stereo()))
    {
        for (int i = 0; i < numMacros; ++i)
        {
            macroMap[(size_t) i] = -1;
            lastMacro[(size_t) i] = std::numeric_limits<float>::quiet_NaN();
            macros[(size_t) i] = params.getRawParameterValue ("macro" + String (i + 1));
        }
        startTimer (250);
    }

    ~PhaseLock() override
    {
        stopTimer();
        worker.reset(); // before the probe it uses
        probe.reset();
        childWindow.reset(); // the child's editor must die before the child
        if (child)
            child->removeListener (this);
    }

    static AudioProcessorValueTreeState::ParameterLayout makeLayout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        for (int i = 1; i <= numMacros; ++i)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { "macro" + String (i), 1 }, "Macro " + String (i), 0.0f, 1.0f, 0.0f));
        const auto fixed = AudioParameterChoiceAttributes().withAutomatable (false); // these change the FIR/latency
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", modeNames, 1, fixed));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "FIR length", lengthNames, 3, fixed));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "gainMode", 1 }, "Gain match", gainModeNames, 0, fixed));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gmax", 1 }, "Max boost (C)", NormalisableRange<float> (0.0f, 24.0f, 0.5f), 6.0f,
                                                      AudioParameterFloatAttributes().withAutomatable (false).withLabel ("dB")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "trim", 1 }, "Trim", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withLabel ("dB")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "ab", 1 }, "A/B plugin solo", false));
        return l;
    }

    Settings currentSettings() const
    {
        Settings s;
        s.mode = (int) params.getRawParameterValue ("mode")->load();
        s.length = 1024 << (int) params.getRawParameterValue ("length")->load();
        s.gainMode = (int) params.getRawParameterValue ("gainMode")->load();
        s.gmaxDb = params.getRawParameterValue ("gmax")->load();
        return s;
    }

    bool busy() const { return worker != nullptr; }
    bool learning() const { return worker != nullptr && worker->isLearning(); }
    int mixIndex() const { return mixChoice == -2 ? (child ? autoMixParam (*child) : -1) : mixChoice; }

    //==========================================================================
    bool loadChild (const PluginDescription& desc, const MemoryBlock& state = {})
    {
        jassert (MessageManager::getInstance()->isThisTheMessageThread());
        auto p = host->formats.createPluginInstance (desc, rate(), block(), loadError);
        if (p == nullptr)
        {
            sendChangeMessage();
            return false;
        }
        loadError.clear();
        if (state.getSize() > 0)
            p->setStateInformation (state.getData(), (int) state.getSize());
        prepareInstance (*p, rate(), block());
        p->addListener (this);

        childWindow.reset();
        worker.reset();
        probe.reset();
        learned.reset();
        analysis.reset();
        corrected = false;
        relearnReason.clear();
        learnError.clear();
        mixChoice = -2;
        {
            const ScopedLock sl (childLock);
            std::swap (child, p);
            sizeScratch();
        }
        if (p != nullptr)
        {
            p->removeListener (this);
            p->releaseResources();
        }
        for (int i = 0; i < numMacros; ++i)
            setMacro (i, -1);
        setLatencySamples (child->getLatencySamples());
        sendChangeMessage();
        return true;
    }

    void setMacro (int macro, int childParam)
    {
        macroMap[(size_t) macro] = childParam;
        lastMacro[(size_t) macro] = std::numeric_limits<float>::quiet_NaN();
    }

    void showChildEditor()
    {
        if (childWindow != nullptr)
            return childWindow->toFront (true);
        if (child != nullptr)
            if (auto* ed = child->createEditorAndMakeActive())
                childWindow = std::make_unique<ChildWindow> (ed, child->getName(), [this] { childWindow.reset(); });
    }

    // Measures a fresh copy of the child (current state, mix at 0) on the background thread.
    void learn()
    {
        if (child == nullptr || busy())
            return;
        worker.reset();
        probe = createProbe (rate(), block());
        if (probe == nullptr)
            return sendChangeMessage();
        snapshotParams();
        startWorker (nullptr);
    }

    String info() const
    {
        if (child == nullptr)
            return {};
        StringArray s;
        const double fs = learned ? learned->sampleRate : rate();
        auto ms = [fs] (int n) { return String (1000.0 * n / fs, 1) + " ms"; };
        if (learned)
            s.add ("Latencia del hijo: reportada " + String (learned->latencyReported) + " · medida "_u + String (learned->latencyMeasured[0])
                   + " / " + String (learned->latencyMeasured[1]) + " (L/R)");
        else
            s.add ("Latencia del hijo: reportada " + String (child->getLatencySamples()) + " · medida —"_u);
        const auto st = currentSettings();
        const int D = st.length - st.length / 8;
        s.add ("FIR " + String (st.length) + " taps: +" + String (D) + " muestras (" + ms (D) + ")"
               + (learned ? " · latencia total "_u + String (learned->latency() + D) + " (" + ms (learned->latency() + D) + ")" : String()));
        if (analysis)
            s.add ("Ganancia " + gainModeNames[analysis->settings.gainMode] + ": corregido " + String (analysis->gainDb, 2) + " dB · plugin solo "_u
                   + String (analysis->soloGainDb, 2) + " dB · ajuste fino "_u + String (params.getRawParameterValue ("trim")->load(), 1) + " dB");
        s.add ("Estado: " + status());
        return s.joinIntoString ("\n");
    }

    //==========================================================================
    void prepareToPlay (double sr, int bs) override
    {
        const dsp::ProcessSpec spec { sr, (uint32) bs, 2 };
        conv.prepare (spec);
        delay.prepare (spec);
        lastGain = 1.0f;
        const ScopedLock sl (childLock);
        if (child)
            prepareInstance (*child, sr, bs);
        sizeScratch();
        srChanged = learned != nullptr && sr != learned->sampleRate;
    }

    void releaseResources() override
    {
        const ScopedLock sl (childLock);
        if (child)
            child->releaseResources();
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == AudioChannelSet::stereo() && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
    }

    void processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi) override
    {
        ScopedNoDenormals noDenormals;
        const ScopedTryLock sl (childLock);
        const int n = buffer.getNumSamples();
        if (! sl.isLocked() || child == nullptr || n > scratch.getNumSamples())
            return; // pass-through while (re)loading

        auto& ps = child->getParameters();
        for (size_t i = 0; i < numMacros; ++i)
        {
            const int idx = macroMap[i];
            const float v = macros[i]->load();
            if (isPositiveAndBelow (idx, ps.size()) && ! (v == lastMacro[i].load()))
            {
                ps[idx]->setValue (v);
                lastMacro[i] = v;
            }
        }

        // Pre-filter: correction FIR, or a pure delay of the same length (mode D / A-B "plugin solo").
        const bool solo = *abParam > 0.5f || (int) modeParam->load() == pl::off;
        if (corrected)
        {
            dsp::AudioBlock<float> blk (buffer.getArrayOfWritePointers(), 2, (size_t) n);
            dsp::ProcessContextReplacing<float> ctx (blk);
            // ponytail: only the active path runs, so switching A/B glitches once; run both if that matters.
            if (solo)
            {
                delay.setDelay ((float) delayD.load());
                delay.process (ctx);
            }
            else
                conv.process (ctx);
        }

        // The child may want more than 2 channels (sidechain, surround): run it in a scratch buffer.
        AudioBuffer<float> io (scratch.getArrayOfWritePointers(), scratch.getNumChannels(), n);
        io.clear();
        for (int ch = 0; ch < 2; ++ch)
            io.copyFrom (ch, 0, buffer, ch, 0, n);
        child->processBlock (io, midi);
        for (int ch = 0; ch < 2; ++ch)
            buffer.copyFrom (ch, 0, io, jmin (ch, io.getNumChannels() - 1), 0, n);

        const float dB = (corrected ? (solo ? gainSolo.load() : gainCorr.load()) : 0.0f) + trimParam->load();
        const float g = Decibels::decibelsToGain (dB);
        buffer.applyGainRamp (0, n, lastGain, g);
        lastGain = g;
    }

    //==========================================================================
    void getStateInformation (MemoryBlock& dest) override
    {
        XmlElement root ("PHASELOCK");
        root.addChildElement (params.copyState().createXml().release());
        if (child != nullptr)
        {
            root.addChildElement (child->getPluginDescription().createXml().release());
            MemoryBlock m;
            child->getStateInformation (m);
            root.setAttribute ("childState", m.toBase64Encoding());
        }
        StringArray maps;
        for (auto& m : macroMap)
            maps.add (String (m.load()));
        root.setAttribute ("macros", maps.joinIntoString (","));
        root.setAttribute ("mixChoice", mixChoice);
        root.setAttribute ("dirac", useDirac);
        if (auto r = learned)
        {
            auto* e = root.createNewChildElement ("LEARN");
            e->setAttribute ("sr", r->sampleRate);
            e->setAttribute ("bs", r->blockSize);
            e->setAttribute ("dirac", r->dirac);
            e->setAttribute ("lat0", r->latencyMeasured[0]);
            e->setAttribute ("lat1", r->latencyMeasured[1]);
            e->setAttribute ("rep", r->latencyReported);
            e->setAttribute ("nl", r->nonlinearDb);
            e->setAttribute ("var", r->varianceDb);
            e->setAttribute ("leak", r->leakDb);
            e->setAttribute ("ir0", irToBase64 (r->ir[0]));
            e->setAttribute ("ir1", irToBase64 (r->ir[1]));
        }
        copyXmlToBinary (root, dest);
    }

    void setStateInformation (const void* data, int size) override
    {
        std::shared_ptr<XmlElement> xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName ("PHASELOCK"))
            return;
        if (auto* p = xml->getChildByName (params.state.getType()))
            params.replaceState (ValueTree::fromXml (*p));

        auto restore = [this, xml]
        {
            PluginDescription d;
            auto* e = xml->getChildByName ("PLUGIN");
            if (e == nullptr || ! d.loadFromXml (*e))
                return;
            MemoryBlock m;
            m.fromBase64Encoding (xml->getStringAttribute ("childState"));
            if (! loadChild (d, m))
                return;
            auto maps = StringArray::fromTokens (xml->getStringAttribute ("macros"), ",", "");
            for (int i = 0; i < jmin (numMacros, maps.size()); ++i)
                setMacro (i, maps[i].getIntValue());
            mixChoice = xml->getIntAttribute ("mixChoice", -2);
            useDirac = xml->getBoolAttribute ("dirac");

            if (auto* l = xml->getChildByName ("LEARN"))
            {
                auto r = std::make_shared<LearnResult>();
                r->sampleRate = l->getDoubleAttribute ("sr");
                r->blockSize = l->getIntAttribute ("bs");
                r->dirac = l->getBoolAttribute ("dirac");
                r->latencyMeasured[0] = l->getIntAttribute ("lat0");
                r->latencyMeasured[1] = l->getIntAttribute ("lat1");
                r->latencyReported = l->getIntAttribute ("rep");
                r->nonlinearDb = l->getDoubleAttribute ("nl");
                r->varianceDb = l->getDoubleAttribute ("var");
                r->leakDb = l->getDoubleAttribute ("leak");
                r->ir[0] = irFromBase64 (l->getStringAttribute ("ir0"));
                r->ir[1] = irFromBase64 (l->getStringAttribute ("ir1"));
                // Re-analyse (FIR, gain, verification) on a probe with the same state; no re-measuring.
                if ((probe = createProbe (r->sampleRate, r->blockSize)) != nullptr)
                {
                    learned = r;
                    snapshotParams();
                    srChanged = getSampleRate() > 0 && getSampleRate() != r->sampleRate;
                    startWorker (r);
                }
            }
            sendChangeMessage();
        };

        // Plugin instances must be created on the message thread.
        if (MessageManager::getInstance()->isThisTheMessageThread())
            restore();
        else
            MessageManager::callAsync ([alive = std::weak_ptr<int> (aliveToken), restore] { if (! alive.expired()) restore(); });
    }

    //==========================================================================
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return child ? child->getTailLengthSeconds() : 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}

private:
    std::array<std::atomic<float>*, numMacros> macros {};
    std::atomic<float>* modeParam = params.getRawParameterValue ("mode");
    std::atomic<float>* abParam = params.getRawParameterValue ("ab");
    std::atomic<float>* trimParam = params.getRawParameterValue ("trim");
    CriticalSection childLock;
    AudioBuffer<float> scratch;
    std::unique_ptr<ChildWindow> childWindow;
    std::unique_ptr<AudioPluginInstance> probe; // second instance, used only by the worker
    std::unique_ptr<Worker> worker;
    std::vector<float> paramSnapshot; // child parameters when learned, for the re-learn warning
    std::shared_ptr<int> aliveToken = std::make_shared<int>();
    int ticks = 0;

    // audio-side correction
    dsp::Convolution conv { dsp::Convolution::NonUniform { 1024 } }; // zero latency, partitioned
    dsp::DelayLine<float, dsp::DelayLineInterpolationTypes::None> delay { (int) Worker::irLength + 1 };
    std::atomic<bool> corrected { false }, srChanged { false };
    std::atomic<int> delayD { 0 };
    std::atomic<float> gainCorr { 0 }, gainSolo { 0 };
    float lastGain = 1.0f;

    double rate() const { return getSampleRate() > 0 ? getSampleRate() : 44100.0; }
    int block() const { return getBlockSize() > 0 ? getBlockSize() : 512; }

    void sizeScratch()
    {
        const int nch = child ? jmax (2, child->getTotalNumInputChannels(), child->getTotalNumOutputChannels()) : 2;
        scratch.setSize (nch, block());
    }

    std::unique_ptr<AudioPluginInstance> createProbe (double sr, int bs)
    {
        auto p = host->formats.createPluginInstance (child->getPluginDescription(), sr, bs, learnError);
        if (p == nullptr)
            return nullptr;
        MemoryBlock m;
        child->getStateInformation (m);
        p->setStateInformation (m.getData(), (int) m.getSize());
        if (const int mix = mixIndex(); isPositiveAndBelow (mix, p->getParameters().size()))
            p->getParameters()[mix]->setValue (0.0f);
        prepareInstance (*p, sr, bs);
        learnError.clear();
        return p;
    }

    void startWorker (std::shared_ptr<LearnResult> r)
    {
        worker = std::make_unique<Worker> (*probe, std::move (r), useDirac, [this] { return currentSettings(); },
                                           [this, alive = std::weak_ptr<int> (aliveToken)] (auto res, auto a)
                                           {
                                               if (! alive.expired())
                                                   workerDone (res, a);
                                           });
        worker->startThread();
        sendChangeMessage();
    }

    void workerDone (std::shared_ptr<LearnResult> r, std::shared_ptr<Analysis> a)
    {
        worker.reset();
        if (r != learned)
        {
            relearnReason.clear();
            srChanged = false;
        }
        learned = r;
        analysis = a;

        const int N = a->settings.length;
        AudioBuffer<float> ir (2, N);
        for (int c = 0; c < 2; ++c)
            ir.copyFrom (c, 0, a->fir[c].g.data(), N);
        conv.loadImpulseResponse (std::move (ir), rate(), dsp::Convolution::Stereo::yes, dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);
        delayD = a->fir[0].D;
        gainCorr = (float) a->gainDb;
        gainSolo = (float) a->soloGainDb;
        corrected = true;
        setLatencySamples (r->latency() + a->fir[0].D); // the host's PDC aligns the whole chain
        sendChangeMessage();
    }

    void snapshotParams()
    {
        paramSnapshot.clear();
        for (auto* p : child->getParameters())
            paramSnapshot.push_back (p->getValue());
    }

    String status() const
    {
        if (learning())
            return "midiendo…"_u;
        if (busy())
            return "analizando…"_u;
        if (learnError.isNotEmpty())
            return "error: " + learnError;
        if (learned == nullptr)
            return "sin medir: elige el parámetro de mix y pulsa Learn"_u;
        StringArray s;
        if (learned->nonlinear())
            s.add ("NO LINEAL / VARIANTE a mix 0 % (error " + String (jmax (learned->nonlinearDb, learned->varianceDb), 1) + " dB): la corrección no será exacta"_u);
        if (learned->leaks())
            s.add ("fuga L↔R "_u + String (learned->leakDb, 1) + " dB (¿M/S?): solo se corrige L→L y R→R"_u);
        if (relearnReason.isNotEmpty())
            s.add ("RE-LEARN: " + relearnReason);
        return s.isEmpty() ? "OK" : s.joinIntoString (" · "_u);
    }

    // Message thread: re-analyse when settings change; every 2 s check whether the measurement is stale.
    void timerCallback() override
    {
        if (learned && probe && ! busy() && ! (analysis && analysis->settings == currentSettings()))
            startWorker (learned);

        if (++ticks % 8 != 0 || ! learned || ! child)
            return;
        String why;
        if (srChanged)
            why = "cambió el sample rate"_u;
        else if (child->getLatencySamples() != learned->latencyReported)
            why = "la latencia del hijo cambió (¿calidad / oversampling?)"_u;
        else
        {
            auto& ps = child->getParameters();
            for (int k = 0; k < jmin (ps.size(), (int) paramSnapshot.size()); ++k)
            {
                bool skip = k == mixIndex();
                for (auto& m : macroMap)
                    skip |= m.load() == k;
                if (! skip && std::abs (ps[k]->getValue() - paramSnapshot[(size_t) k]) > 1e-4f)
                {
                    why = "cambió \""_u + ps[k]->getName (30) + "\" (re-learn si afecta la calidad / oversampling)";
                    break;
                }
            }
        }
        if (why != relearnReason)
        {
            relearnReason = why;
            sendChangeMessage();
        }
    }

    void audioProcessorChanged (AudioProcessor* p, const AudioProcessorListener::ChangeDetails& d) override
    {
        if (d.latencyChanged && ! corrected)
            setLatencySamples (p->getLatencySamples()); // until learned, PDC follows the child
    }

    void audioProcessorParameterChanged (AudioProcessor*, int, float) override {}

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhaseLock)
};

//==============================================================================
#include "Ui.h" // editor

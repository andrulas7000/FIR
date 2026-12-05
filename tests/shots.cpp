// Renders README screenshots of the real editor: phaselock_shots <outDir>
// Loads OTT and kHs 3-Band EQ as children, learns them and snapshots the editor to PNG.
#include "../src/Plugin.cpp"

static const char* vst3Dir = "C:\\Program Files\\Common Files\\VST3\\";

static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static PluginDescription describe (PhaseLock& p, const String& file)
{
    OwnedArray<PluginDescription> found;
    for (auto* f : p.host->formats.getFormats())
        if (found.isEmpty())
            f->findAllTypesForFile (found, vst3Dir + file);
    return found.isEmpty() ? PluginDescription() : *found[0];
}

static void learnAndWait (PhaseLock& p)
{
    p.learn();
    while (p.busy() || p.analysis == nullptr)
        pump (50);
    pump (400);
}

static void setParam (PhaseLock& p, const String& id, float plainValue)
{
    auto* prm = p.params.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

static void shot (Component& ed, const File& f)
{
    pump (400);
    f.deleteFile();
    FileOutputStream out (f);
    PNGImageFormat().writeImageToStream (ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.5f), out);
    std::printf ("wrote %s (%s)\n", f.getFullPathName().toRawUTF8(), out.getStatus().wasOk() ? "ok" : "FAILED");
}

int main (int argc, char* argv[])
{
    if (argc < 2)
        return 2;
    ScopedJuceInitialiser_GUI init;
    const File dir (String::fromUTF8 (argv[1]));
    dir.createDirectory();

    auto proc = std::make_unique<PhaseLock>();
    proc->setRateAndBufferSizeDetails (48000, 512);
    proc->prepareToPlay (48000, 512);

    const auto ott = describe (*proc, "OTT.vst3"), eq = describe (*proc, "Kilohearts\\kHs 3-Band EQ.vst3");
    for (auto* f : { "OTT.vst3", "Kilohearts\\kHs 3-Band EQ.vst3", "FabFilter\\FabFilter Pro-MB.vst3",
                     "FabFilter\\FabFilter Pro-L 2.vst3", "FabFilter\\FabFilter Saturn 2.vst3", "Free Clip 2.vst3" })
        proc->host->list.addType (describe (*proc, f));

    std::unique_ptr<AudioProcessorEditor> base (proc->createEditor());
    auto& ed = dynamic_cast<Editor&> (*base);
    ed.setVisible (true); // the plugin's own editor needs a window to draw into
    ed.addToDesktop (ComponentPeer::windowHasTitleBar);

    shot (ed, dir.getChildFile ("browser.png")); // empty state: PLUG-IN tab, browser open

    proc->loadChild (ott);
    pump (1500);
    if (SystemStats::getEnvironmentVariable ("FIR_HOLD", {}).isNotEmpty())
        pump (8000); // lets a real screen grab see the plugin's native window (snapshots can't)
    learnAndWait (*proc);
    ed.showTab (1);
    shot (ed, dir.getChildFile ("ott-modo-b.png"));

    proc->setMacro (0, autoMixParam (*proc->child));
    proc->setMacro (1, 1);
    proc->sendChangeMessage();
    pump (200);
    ed.showMacros (true);
    shot (ed, dir.getChildFile ("macros.png"));
    ed.showMacros (false);

    proc->loadChild (eq);
    for (auto* prm : proc->child->getParameters())
        if (prm->getName (20) == "Low" || prm->getName (20) == "High")
            prm->setValue (prm->getName (20) == "Low" ? 0.65f : 0.35f);
    setParam (*proc, "mode", (float) pl::fullInverse);
    setParam (*proc, "gmax", 3.0f); // below the EQ's -4.8 dB cut, so the regularised zone shows
    learnAndWait (*proc);
    ed.showView (1);
    shot (ed, dir.getChildFile ("eq-modo-c.png"));

    base.reset();
    proc.reset();
    return 0;
}

// Loads the BUILT RoboPitch.vst3 through JUCE's VST3 host - the same plugin
// interface FL Studio talks to - and exercises it like a DAW would.
//
//  HostCheck <path-to-RoboPitch.vst3>

#define NOMINMAX
#include <windows.h>
#include <JuceHeader.h>

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } else { std::cout << "  ok:   " << msg << "\n"; } } while (0)

static double peakFreq (const std::vector<float>& x, double sr)
{
    constexpr int order = 16, N = 1 << order;
    const int n = jmin ((int) x.size(), N);
    std::vector<float> buf ((size_t) N * 2, 0.0f);
    for (int i = 0; i < n; ++i)
        buf[(size_t) i] = x[x.size() - (size_t) n + (size_t) i] * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) (n - 1)));
    dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (buf.data());
    int best = 2;
    for (int i = 2; i < N / 2 - 1; ++i) if (buf[(size_t) i] > buf[(size_t) best]) best = i;
    const double a = std::log (buf[(size_t) best - 1] + 1e-12), b = std::log (buf[(size_t) best] + 1e-12), c = std::log (buf[(size_t) best + 1] + 1e-12);
    return ((double) best + 0.5 * (a - c) / (a - 2.0 * b + c)) * sr / N;
}

//==============================================================================
/** Feeds the plugin real-time audio from a background thread, like a DAW. */
struct FakeAudioThread : public Thread
{
    FakeAudioThread (AudioPluginInstance& p, double sampleRate, int blockSize)
        : Thread ("fake audio"), plugin (p), sr (sampleRate), block (blockSize) {}

    void run() override
    {
        AudioBuffer<float> buf (2, block);
        MidiBuffer midi;
        double ph1 = 0.0, ph2 = 0.0, t = 0.0;
        auto next = Time::getMillisecondCounterHiRes();
        while (! threadShouldExit())
        {
            for (int i = 0; i < block; ++i)
            {
                const float env = 0.6f + 0.4f * (float) std::sin (t * 3.0);
                const float s = silent ? 0.0f : env * (0.25f * (float) (ph1 / MathConstants<double>::pi - 1.0) + 0.3f * (float) std::sin (ph2));
                ph1 = std::fmod (ph1 + MathConstants<double>::twoPi * 146.8 / sr, MathConstants<double>::twoPi);
                ph2 += MathConstants<double>::twoPi * 293.7 / sr;
                t += 1.0 / sr;
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            const auto t0 = Time::getMillisecondCounterHiRes();
            plugin.processBlock (buf, midi);
            processMs += Time::getMillisecondCounterHiRes() - t0;
            ++blocks;
            next += 1000.0 * block / sr;
            const auto wait = next - Time::getMillisecondCounterHiRes();
            if (wait > 0) Thread::sleep ((int) wait);
        }
    }

    AudioPluginInstance& plugin;
    bool silent = SystemStats::getEnvironmentVariable ("SOAK_SILENT", {}).isNotEmpty();
    double sr;
    int block;
    std::atomic<double> processMs { 0.0 };
    std::atomic<int> blocks { 0 };
};

/** --soak <seconds> <vst3>: embeds the editor in a window with live audio and
    reports how much CPU the UI thread and the audio callback use. */
static int soak (const String& path, int seconds)
{
    AudioPluginFormatManager fm;
    fm.addFormat (std::make_unique<VST3PluginFormat>());
    OwnedArray<PluginDescription> found;
    fm.getFormat (0)->findAllTypesForFile (found, path);
    if (found.isEmpty()) { std::cout << "no plugin\n"; return 1; }

    const double sr = 48000.0;
    const int block = 256;
    String err;
    auto inst = fm.createPluginInstance (*found[0], sr, block, err);
    inst->setPlayConfigDetails (2, 2, sr, block);
    inst->prepareToPlay (sr, block);
    if (SystemStats::getEnvironmentVariable ("SOAK_PROGRAM", {}).isNotEmpty())
        inst->setCurrentProgram (SystemStats::getEnvironmentVariable ("SOAK_PROGRAM", "0").getIntValue());

    FakeAudioThread audio (*inst, sr, block);
    audio.startThread (Thread::Priority::highest);

    const bool noEditor = SystemStats::getEnvironmentVariable ("SOAK_NOEDITOR", {}).isNotEmpty();
    std::unique_ptr<AudioProcessorEditor> ed (noEditor ? nullptr : inst->createEditorAndMakeActive());
    DocumentWindow w ("RoboPitch soak", Colours::black, 0);
    w.setUsingNativeTitleBar (true);
    if (ed != nullptr) w.setContentNonOwned (ed.get(), true);
    else w.setSize (1120, 700);
    w.setTopLeftPosition (80, 80);
    w.setVisible (true);

    auto cpuMs = []
    {
        FILETIME c, e, k, u;
        GetProcessTimes (GetCurrentProcess(), &c, &e, &k, &u);
        auto toMs = [] (FILETIME f) { return (double) (((uint64) f.dwHighDateTime << 32) | f.dwLowDateTime) / 10000.0; };
        return toMs (k) + toMs (u);
    };

    // Optional: mimic a host that invalidates the whole plugin window every frame.
    struct Invalidator : public Timer
    {
        HWND top = nullptr;
        void timerCallback() override
        {
            EnumChildWindows (top, [] (HWND h, LPARAM) -> BOOL
            {
                char cls[64] = {};
                GetClassNameA (h, cls, 63);
                if (String (cls).startsWith ("JUCE_")) InvalidateRect (h, nullptr, FALSE);
                return TRUE;
            }, 0);
        }
    } invalidator;
    if (SystemStats::getEnvironmentVariable ("SOAK_INVALIDATE", {}).isNotEmpty())
    {
        invalidator.top = (HWND) w.getWindowHandle();
        invalidator.startTimerHz (60);
        std::cout << "  (host invalidates the plugin window at 60 Hz)\n";
    }

    MessageManager::getInstance()->runDispatchLoopUntil (jmax (1, SystemStats::getEnvironmentVariable ("SOAK_SETTLE", "2").getIntValue()) * 1000);   // settle
    const double cpu0 = cpuMs(), audio0 = audio.processMs.load();
    const auto wall0 = Time::getMillisecondCounterHiRes();
    MessageManager::getInstance()->runDispatchLoopUntil (seconds * 1000);
    const double wall = Time::getMillisecondCounterHiRes() - wall0;
    const double cpu = cpuMs() - cpu0, audioMs = audio.processMs.load() - audio0;

    std::cout << "  process total: " << String (cpu / wall * 100.0, 1) << "% of one core\n";
    std::cout << "  audio callback: " << String (audioMs / wall * 100.0, 2) << "% of one core ("
              << String (audioMs / jmax (1, audio.blocks.load()) * 1000.0, 1) << " us avg per " << block << "-sample block)\n";
    std::cout << "  => UI + everything else: " << String ((cpu - audioMs) / wall * 100.0, 1) << "% of one core\n";

    audio.stopThread (2000);
    if (ed != nullptr) w.clearContentComponent();
    ed.reset();
    return 0;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc >= 4 && String (argv[1]) == "--soak")
        return soak (String (argv[3]), String (argv[2]).getIntValue());
    if (argc < 2) { std::cout << "usage: HostCheck <RoboPitch.vst3> | --soak <seconds> <RoboPitch.vst3>\n"; return 2; }

    AudioPluginFormatManager fm;
    fm.addFormat (std::make_unique<VST3PluginFormat>());
    auto* vst3 = fm.getFormat (0);

    OwnedArray<PluginDescription> found;
    vst3->findAllTypesForFile (found, String (argv[1]));
    CHECK (found.size() == 1, "scan finds exactly one plugin in the bundle");
    if (found.isEmpty()) return 1;

    const auto& desc = *found[0];
    std::cout << "  name=" << desc.name << "  vendor=" << desc.manufacturerName << "  version=" << desc.version
              << "  category=" << desc.category << "  ins=" << desc.numInputChannels << " outs=" << desc.numOutputChannels << "\n";
    CHECK (desc.name == "Yellow Belly RoboPitch" && ! desc.isInstrument, "identifies as an effect called Yellow Belly RoboPitch");

    const double sr = 44100.0;
    const int block = 512;
    String err;
    auto inst = fm.createPluginInstance (desc, sr, block, err);
    CHECK (inst != nullptr, "instantiates" + (err.isNotEmpty() ? " (" + err + ")" : String()));
    if (inst == nullptr) return 1;

    // programs = factory presets as the host sees them
    StringArray names;
    for (int i = 0; i < inst->getNumPrograms(); ++i) names.add (inst->getProgramName (i));
    CHECK (inst->getNumPrograms() == 26, "host sees 26 programs: " + names.joinIntoString (", ").substring (0, 90) + "...");

    // parameters by name
    auto findParam = [&] (const String& name) -> AudioProcessorParameter*
    {
        for (auto* p : inst->getParameters()) if (p->getName (64) == name) return p;
        return nullptr;
    };
    auto* wheel = findParam ("Wheel");
    auto* autoP = findParam ("Automation");
    auto* glide = findParam ("Glide");
    auto* snap  = findParam ("Snap");
    CHECK (wheel && autoP && glide && snap, "core parameters visible to the host (" + String (inst->getParameters().size()) + " total)");
    if (! (wheel && autoP && glide && snap)) return 1;

    inst->setPlayConfigDetails (2, 2, sr, block);
    inst->prepareToPlay (sr, block);
    std::cout << "  latency reported: " << inst->getLatencySamples() << " samples\n";
    CHECK (inst->getLatencySamples() > 0, "reports latency for delay compensation");

    // +7 st through the wheel with automation off
    autoP->setValueNotifyingHost (0.0f);
    glide->setValueNotifyingHost (0.0f);
    snap->setValueNotifyingHost (0.0f);
    wheel->setValueNotifyingHost (wheel->getValueForText ("7"));
    std::cout << "  wheel text after set: " << wheel->getCurrentValueAsText() << "\n";

    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;
    std::vector<float> out;
    double ph = 0.0;
    bool finite = true;
    for (int b = 0; b < (int) (sr * 1.5 / block); ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const float s = 0.4f * (float) std::sin (ph);
            ph += MathConstants<double>::twoPi * 200.0 / sr;
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        inst->processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
        {
            const float v = buf.getSample (0, i);
            finite = finite && std::isfinite (v);
            out.push_back (v);
        }
    }
    const double f = peakFreq (out, sr);
    const double want = 200.0 * std::pow (2.0, 7.0 / 12.0);
    CHECK (finite, "output is finite");
    CHECK (std::abs (1200.0 * std::log2 (f / want)) < 5.0, "hosted +7 st: " + String (f, 2) + " Hz (want " + String (want, 2) + ")");

    // program change from the host
    inst->setCurrentProgram (12);
    CHECK (inst->getCurrentProgram() == 12, "host program change -> " + inst->getProgramName (inst->getCurrentProgram()));

    // state round trip into a fresh instance
    MemoryBlock state;
    inst->getStateInformation (state);
    auto inst2 = fm.createPluginInstance (desc, sr, block, err);
    inst2->setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (int i = 0; i < inst->getParameters().size(); ++i)
        same = same && std::abs (inst->getParameters()[i]->getValue() - inst2->getParameters()[i]->getValue()) < 1.0e-4f;
    CHECK (same, "project state restores into a new instance (" + String ((int) state.getSize()) + " bytes)");

    // editor opens in a real window and survives a couple of seconds of animation
    {
        std::unique_ptr<AudioProcessorEditor> ed (inst->createEditorAndMakeActive());
        CHECK (ed != nullptr, "editor created");
        if (ed != nullptr)
        {
            CHECK (ed->getWidth() == 1120 && ed->getHeight() == 734,
                   "editor opens at full size: " + String (ed->getWidth()) + "x" + String (ed->getHeight()));
            DocumentWindow w ("RoboPitch host check", Colours::black, 0);
            w.setUsingNativeTitleBar (true);
            w.setContentNonOwned (ed.get(), true);
            w.setTopLeftPosition (60, 60);
            w.setVisible (true);
            MessageManager::getInstance()->runDispatchLoopUntil (2500);
            w.clearContentComponent();
            CHECK (true, "editor ran 2.5 s in a window without crashing");
        }
    }

    // a project reopened from saved state opens its editor at the same size
    {
        MemoryBlock st2;
        inst->getStateInformation (st2);
        auto inst3 = fm.createPluginInstance (desc, sr, block, err);
        inst3->setStateInformation (st2.getData(), (int) st2.getSize());
        std::unique_ptr<AudioProcessorEditor> ed (inst3->createEditorAndMakeActive());
        CHECK (ed != nullptr && ed->getWidth() == 1120,
               "reopened project editor size: " + (ed ? String (ed->getWidth()) + "x" + String (ed->getHeight()) : String ("none")));
    }

    inst->releaseResources();
    std::cout << (failures == 0 ? "\nHOST CHECK PASSED\n" : "\nHOST CHECK FAILURES: " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}

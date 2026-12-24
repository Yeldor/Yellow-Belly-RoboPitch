// Offline harness for RoboPitch.
//  1. Pitch accuracy: feeds a sine through the processor and measures the output
//     frequency for several wheel settings and limits.
//  2. Step engine: checks the free-running pattern hits the right pitches.
//  3. State: save/restore round trip and every factory preset loads.
//  4. Snapshots: drives the editor with live audio and writes PNGs.
//
//  RoboPitchTest [snapshotDir]

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } else { std::cout << "  ok:   " << msg << "\n"; } } while (0)

static constexpr double sr = 48000.0;
static constexpr int block = 256;

// Spectral peak (Hann, zero-padded FFT, parabolic interpolation). Zero-crossing
// counting is biased for granular shifters because the grain crossfades add
// phase jumps; the ear hears the in-grain pitch, which is the spectral peak.
static double lastPurity = 0.0;
static double measureFreq (const float* x, int n)
{
    constexpr int order = 17, N = 1 << order;
    n = jmin (n, N);
    std::vector<float> buf ((size_t) N * 2, 0.0f);
    for (int i = 0; i < n; ++i)
        buf[(size_t) i] = x[i] * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) (n - 1)));
    dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (buf.data());

    const int lo = (int) (40.0 * N / sr), hi = (int) (4000.0 * N / sr);
    int best = lo;
    for (int i = lo; i <= hi; ++i) if (buf[(size_t) i] > buf[(size_t) best]) best = i;
    const double a = std::log (buf[(size_t) best - 1] + 1e-12), b = std::log (buf[(size_t) best] + 1e-12), c = std::log (buf[(size_t) best + 1] + 1e-12);
    const double delta = 0.5 * (a - c) / (a - 2.0 * b + c);
    const double f = ((double) best + delta) * sr / N;

    // purity: energy within +/-3% of the peak vs. 40 Hz .. 2.2x peak
    double inBand = 0.0, total = 0.0;
    const int top = jmin (N / 2 - 1, (int) (f * 2.2 * N / sr));
    for (int i = lo; i <= top; ++i)
    {
        const double e = (double) buf[(size_t) i] * buf[(size_t) i];
        total += e;
        if (std::abs ((double) i * sr / N - f) < f * 0.03) inBand += e;
    }
    lastPurity = total > 0.0 ? inBand / total : 0.0;
    return f;
}

static void render (RoboPitchProcessor& p, std::vector<float>& out, int numSamples, double freq, double& phase, int channels = 2)
{
    AudioBuffer<float> buf (channels, block);
    MidiBuffer midi;
    out.clear();
    for (int done = 0; done < numSamples; done += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const float s = 0.5f * (float) std::sin (phase);
            phase += MathConstants<double>::twoPi * freq / sr;
            for (int ch = 0; ch < channels; ++ch) buf.setSample (ch, i, s);
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i) out.push_back (buf.getSample (0, i));
    }
}

static double pitchOf (RoboPitchProcessor& p, double inFreq)
{
    std::vector<float> out;
    double phase = 0.0;
    render (p, out, (int) (sr * 0.6), inFreq, phase);             // settle (glide, unity fade)
    render (p, out, (int) (sr * 0.5), inFreq, phase);
    return measureFreq (out.data(), (int) out.size());
}

static void set (RoboPitchProcessor& p, const String& id, float v) { p.setParamPlain (id, v); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File snapDir = argc > 1 ? File (argv[1]) : File::getCurrentWorkingDirectory().getChildFile ("snapshots");

    //--------------------------------------------------------------------------
    std::cout << "[1] pitch accuracy (wheel only, automation off)\n";
    {
        RoboPitchProcessor p;
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
        p.loadFactoryPreset (16);   // Wheel Only
        set (p, ParamIDs::glide, 0.0f);
        set (p, ParamIDs::snap, 0.0f);   // free

        struct Case { float wheel; double expect; };
        for (auto c : { Case { 0.0f, 220.0 }, Case { 12.0f, 440.0 }, Case { -12.0f, 110.0 },
                        Case { 7.0f, 220.0 * std::pow (2.0, 7.0 / 12.0) }, Case { -5.0f, 220.0 * std::pow (2.0, -5.0 / 12.0) },
                        Case { 24.0f, 880.0 }, Case { 0.5f, 220.0 * std::pow (2.0, 0.5 / 12.0) } })
        {
            set (p, ParamIDs::wheel, c.wheel);
            const double f = pitchOf (p, 220.0);
            const double cents = 1200.0 * std::log2 (f / c.expect);
            CHECK (std::abs (cents) < 6.0, "wheel " + String (c.wheel, 1) + " st -> " + String (f, 2) + " Hz (want " + String (c.expect, 2) + ", " + String (cents, 2) + " cents, purity " + String (lastPurity * 100.0, 1) + "%)");
        }

        // limits clamp the wheel
        set (p, ParamIDs::low, -3.0f);
        set (p, ParamIDs::high, 5.0f);
        set (p, ParamIDs::wheel, 12.0f);
        double f = pitchOf (p, 220.0);
        CHECK (std::abs (1200.0 * std::log2 (f / (220.0 * std::pow (2.0, 5.0 / 12.0)))) < 6.0, "wheel +12 clamped to HI +5 -> " + String (f, 2) + " Hz");
        set (p, ParamIDs::wheel, -20.0f);
        f = pitchOf (p, 220.0);
        CHECK (std::abs (1200.0 * std::log2 (f / (220.0 * std::pow (2.0, -3.0 / 12.0)))) < 6.0, "wheel -20 clamped to LO -3 -> " + String (f, 2) + " Hz");

        // mono layout
        RoboPitchProcessor m;
        m.setPlayConfigDetails (1, 1, sr, block);
        m.prepareToPlay (sr, block);
        m.loadFactoryPreset (16);
        m.setParamPlain (ParamIDs::glide, 0.0f);
        m.setParamPlain (ParamIDs::wheel, 12.0f);
        std::vector<float> out; double ph = 0.0;
        render (m, out, (int) (sr * 0.6), 220.0, ph, 1);
        render (m, out, (int) (sr * 0.5), 220.0, ph, 1);
        f = measureFreq (out.data(), (int) out.size());
        CHECK (std::abs (f - 440.0) < 2.0, "mono bus +12 -> " + String (f, 2) + " Hz");
    }

    //--------------------------------------------------------------------------
    std::cout << "[2] step engine (free time)\n";
    {
        RoboPitchProcessor p;
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
        p.loadFactoryPreset (4);   // Octave Pogo: +12, -12
        set (p, ParamIDs::sync, 0.0f);
        set (p, ParamIDs::rateMs, 400.0f);
        set (p, ParamIDs::glide, 0.0f);

        // Render 4 steps; measure the second half of each step.
        std::vector<float> all; double phase = 0.0;
        render (p, all, (int) (sr * 1.6), 220.0, phase);
        const int stepLen = (int) (sr * 0.4);
        for (int s = 1; s < 4; ++s)
        {
            const int start = s * stepLen + stepLen / 2;
            const double f = measureFreq (all.data() + start, stepLen / 2 - 256);
            const double expect = (s % 2 == 0) ? 440.0 : 110.0;
            CHECK (std::abs (1200.0 * std::log2 (f / expect)) < 10.0, "step " + String (s + 1) + " -> " + String (f, 1) + " Hz (want " + String (expect, 0) + ")");
        }

        // UP pattern with semitone snap covers the range
        set (p, ParamIDs::mode, 1.0f);
        set (p, ParamIDs::steps, 3.0f);
        set (p, ParamIDs::low, 0.0f);
        set (p, ParamIDs::high, 12.0f);
        CHECK (std::abs (p.normToSemis (p.getStepNormForDisplay (0)) - 0.0f) < 0.01f, "UP step 1 = 0 st");
        CHECK (std::abs (p.normToSemis (p.getStepNormForDisplay (1)) - 6.0f) < 0.01f, "UP step 2 = +6 st");
        CHECK (std::abs (p.normToSemis (p.getStepNormForDisplay (2)) - 12.0f) < 0.01f, "UP step 3 = +12 st");

        // snapping
        CHECK (RoboPitchProcessor::limitAndSnap (5.6f, -12, 12, 1) == 6.0f, "SEMI snaps 5.6 -> 6");
        CHECK (RoboPitchProcessor::limitAndSnap (5.6f, -12, 12, 2) == 5.0f, "MAJOR snaps 5.6 -> 5");
        CHECK (RoboPitchProcessor::limitAndSnap (6.0f, -12, 12, 3) == 5.0f || RoboPitchProcessor::limitAndSnap (6.0f, -12, 12, 3) == 7.0f, "MINOR snaps 6 -> 5 or 7");
        CHECK (RoboPitchProcessor::limitAndSnap (9.0f, -12, 12, 6) == 12.0f, "OCTAVE snaps 9 -> 12");
        CHECK (RoboPitchProcessor::limitAndSnap (9.0f, -12, 10, 6) == 0.0f, "OCTAVE respects HI 10 -> 0");
        CHECK (RoboPitchProcessor::limitAndSnap (30.0f, -12, 12, 0) == 12.0f, "FREE clamps 30 -> 12");
    }

    //--------------------------------------------------------------------------
    std::cout << "[2b] glide shape (% of step), precision limits, intensity\n";
    {
        // two steps 0 -> +3 st, 400 ms each, glide = 50% of the step
        auto glideAt = [&] (float curve, double secondsIntoStep2)
        {
            RoboPitchProcessor p;
            p.setPlayConfigDetails (2, 2, sr, 16);
            p.prepareToPlay (sr, 16);
            p.loadFactoryPreset (0);
            set (p, ParamIDs::sync, 0.0f);      set (p, ParamIDs::rateMs, 400.0f);
            set (p, ParamIDs::steps, 2.0f);     set (p, ParamIDs::mode, 0.0f);
            set (p, ParamIDs::low, 0.0f);       set (p, ParamIDs::high, 3.0f);
            set (p, ParamIDs::snap, 0.0f);
            set (p, ParamIDs::glideSync, 1.0f); set (p, ParamIDs::glidePct, 50.0f);
            set (p, ParamIDs::glideCurve, curve);
            set (p, ParamIDs::step (0), 0.0f);  set (p, ParamIDs::step (1), 1.0f);
            AudioBuffer<float> buf (2, 16);
            MidiBuffer midi;
            const int target = (int) (sr * (0.4 + secondsIntoStep2));
            for (int done = 0; done < target; done += 16) { buf.clear(); p.processBlock (buf, midi); }
            return p.viz.pitch.load();
        };
        const float nat  = glideAt (0.0f, 0.1);      // 25% into the step = half-way through the glide
        const float snap = glideAt (-100.0f, 0.1);
        const float soft = glideAt (100.0f, 0.1);
        const float done = glideAt (-100.0f, 0.205);
        CHECK (std::abs (nat - 1.5f) < 0.06f,  "natural S-curve is half-way (+1.5) at 25% of the step: " + String (nat, 3));
        CHECK (snap < 0.3f,                    "SNAP curve has only crept up at 25% of the step: " + String (snap, 3));
        CHECK (soft > 2.6f,                    "SOFT curve is nearly there at 25% of the step: " + String (soft, 3));
        CHECK (std::abs (done - 3.0f) < 0.01f, "glide has landed on +3.00 just after 50% of the step: " + String (done, 3));
        CHECK (RoboPitchProcessor::glideShape (0.0f, -0.7f) == 0.0f && RoboPitchProcessor::glideShape (1.0f, 0.4f) == 1.0f,
               "glide curves start at 0 and end at 1");

        // precision range +0.10 .. +0.40 st with SEMI snap selected
        RoboPitchProcessor p;
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
        p.loadFactoryPreset (16);   // Wheel Only
        set (p, ParamIDs::glide, 0.0f);
        { std::vector<float> o; double ph = 0.0; render (p, o, (int) (sr * 0.3), 220.0, ph); }   // audio flowing at 0 st first
        set (p, ParamIDs::low, 0.10f);
        set (p, ParamIDs::high, 0.40f);
        set (p, ParamIDs::snap, 1.0f);   // SEMI - must step aside for this range
        CHECK (std::abs (p.getParamPlain (ParamIDs::low) - 0.10f) < 0.001f && std::abs (p.getParamPlain (ParamIDs::high) - 0.40f) < 0.001f,
               "limits hold 0.01 st values: LO " + p.apvts.getParameter (ParamIDs::low)->getCurrentValueAsText()
                   + ", HI " + p.apvts.getParameter (ParamIDs::high)->getCurrentValueAsText());
        set (p, ParamIDs::wheel, 0.25f);
        double f = pitchOf (p, 220.0);
        CHECK (std::abs (1200.0 * std::log2 (f / 220.0) - 25.0) < 1.0, "wheel +0.25 in a 0.10..0.40 range -> " + String (1200.0 * std::log2 (f / 220.0), 2) + " cents (want 25)");
        set (p, ParamIDs::wheel, 0.0f);
        f = pitchOf (p, 220.0);
        CHECK (std::abs (1200.0 * std::log2 (f / 220.0) - 10.0) < 1.0, "wheel 0 clamps up to LO +0.10 -> " + String (1200.0 * std::log2 (f / 220.0), 2) + " cents (want 10)");

        // intensity: +12 at 50% -> +6
        set (p, ParamIDs::low, -12.0f);
        set (p, ParamIDs::high, 12.0f);
        set (p, ParamIDs::snap, 0.0f);
        set (p, ParamIDs::wheel, 12.0f);
        set (p, ParamIDs::intensity, 50.0f);
        f = pitchOf (p, 220.0);
        CHECK (std::abs (1200.0 * std::log2 (f / 220.0) - 600.0) < 3.0, "INTENSITY 50% turns +12 st into " + String (1200.0 * std::log2 (f / 220.0) / 100.0, 2) + " st");
        set (p, ParamIDs::intensity, 25.0f);
        set (p, ParamIDs::low, -8.0f);
        f = pitchOf (p, 220.0);
        CHECK (std::abs (1200.0 * std::log2 (f / 220.0) - 300.0) < 3.0, "INTENSITY 25%: +12 st -> " + String (1200.0 * std::log2 (f / 220.0) / 100.0, 2) + " st");

        // a 1.0.0 project (no glide-mode parameter saved) keeps its ms glide
        MemoryBlock st;
        p.getStateInformation (st);
        auto xml = AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
        if (auto* gs = xml->getChildByAttribute ("id", ParamIDs::glideSync)) xml->removeChildElement (gs, true);
        MemoryBlock oldState;
        AudioProcessor::copyXmlToBinary (*xml, oldState);
        RoboPitchProcessor q;
        q.setStateInformation (oldState.getData(), (int) oldState.getSize());
        CHECK (q.getParamPlain (ParamIDs::glideSync) < 0.5f, "1.0.0 project loads in millisecond-glide mode");
    }

    //--------------------------------------------------------------------------
    std::cout << "[3] presets + state\n";
    {
        RoboPitchProcessor p;
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
        const auto& list = RoboPresets::all();
        CHECK (p.getNumPrograms() == (int) list.size(), String (list.size()) + " factory presets exposed as host programs");

        // every preset loads, renders finite audio, and they are all different
        StringArray signatures;
        bool allFinite = true;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.setCurrentProgram (i);
            std::vector<float> out; double ph = 0.0;
            render (p, out, (int) (sr * 0.3), 180.0, ph);
            for (float v : out) if (! std::isfinite (v) || std::abs (v) > 4.0f) { allFinite = false; break; }
            String sig;
            for (auto* param : p.getParameters()) sig << String (param->getValue(), 4) << ",";
            signatures.addIfNotAlreadyThere (sig);
        }
        CHECK (allFinite, "all presets render finite, sane audio");
        CHECK (signatures.size() == p.getNumPrograms(), "every preset has a unique parameter set (" + String (signatures.size()) + ")");

        p.setCurrentProgram (8);
        p.randomizeAll();
        MemoryBlock state;
        p.getStateInformation (state);
        std::vector<float> before;
        for (auto* param : p.getParameters()) before.push_back (param->getValue());

        RoboPitchProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        int k = 0;
        for (auto* param : q.getParameters()) same = same && std::abs (param->getValue() - before[(size_t) k++]) < 1.0e-5f;
        CHECK (same, "state round-trips all " + String (k) + " parameters");
        CHECK (q.isPresetDirty(), "randomised state is restored as modified");
        CHECK (q.getPresetName() == p.getPresetName(), "preset name restored: " + q.getPresetName());
    }

    //--------------------------------------------------------------------------
    std::cout << "[5] CPU (stereo, 48 kHz, 256-sample blocks)\n";
    {
        for (auto setup : { std::pair<int, const char*> { 18, "Stutter Climb (32nds, +/-12)" },
                            std::pair<int, const char*> { 6,  "Glitch Rain (random to +24)" },
                            std::pair<int, const char*> { 16, "Wheel +24 st, grain 15 ms (worst case)" },
                            std::pair<int, const char*> { 0,  "Init (no shift)" } })
        {
            RoboPitchProcessor p;
            p.setPlayConfigDetails (2, 2, sr, block);
            p.prepareToPlay (sr, block);
            p.setCurrentProgram (setup.first);
            if (setup.first == 16) { p.setParamPlain (ParamIDs::wheel, 24.0f); p.setParamPlain (ParamIDs::grain, 15.0f); }
            std::vector<float> out; double ph = 0.0;
            const double seconds = 20.0;
            const auto t0 = Time::getMillisecondCounterHiRes();
            render (p, out, (int) (sr * seconds), 196.0, ph);
            const double ms = Time::getMillisecondCounterHiRes() - t0;
            const double load = ms / (seconds * 1000.0) * 100.0;
            CHECK (load < 5.0, String (setup.second) + ": " + String (load, 2) + "% of one core (" + String (seconds * 1000.0 / ms, 0) + "x realtime)");
        }
    }

    //--------------------------------------------------------------------------
    std::cout << "[4] editor snapshots -> " << snapDir.getFullPathName() << "\n";
    {
        snapDir.createDirectory();
        struct Shot { int preset; float scale; const char* name; bool randomise; };
        for (auto shot : { Shot { 8, 1.0f, "robopitch_arp.png", false }, Shot { 6, 1.0f, "robopitch_glitch.png", false },
                           Shot { 12, 1.5f, "robopitch_hyperpop_150.png", false }, Shot { 0, 1.0f, "robopitch_dice.png", true },
                           Shot { 23, 1.0f, "robopitch_fine.png", false }, Shot { 25, 1.0f, "robopitch_intensity.png", false } })
        {
            RoboPitchProcessor p;
            p.setPlayConfigDetails (2, 2, sr, block);
            p.prepareToPlay (sr, block);
            p.setCurrentProgram (shot.preset);
            if (shot.randomise) p.randomizeAll();

            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* editor = dynamic_cast<RoboPitchEditor*> (ed.get());
            editor->setSize ((int) (RoboPitchEditor::baseW * shot.scale), (int) (RoboPitchEditor::fullH * shot.scale));

            // a chord-ish source: saw + sine, so the spectrum has some shape
            AudioBuffer<float> buf (2, block);
            MidiBuffer midi;
            double ph1 = 0.0, ph2 = 0.0, ts = 1.0;
            const int frames = 150;
            const int blocksPerFrame = (int) (sr / 60.0 / block) + 1;
            for (int f = 0; f < frames; ++f)
            {
                for (int b = 0; b < blocksPerFrame; ++b)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        const float saw = (float) (ph1 / MathConstants<double>::pi - 1.0);
                        const float env = 0.6f + 0.4f * (float) std::sin (ts * 3.0);
                        const float s = env * (0.25f * saw + 0.3f * (float) std::sin (ph2));
                        ph1 = std::fmod (ph1 + MathConstants<double>::twoPi * 146.8 / sr, MathConstants<double>::twoPi);
                        ph2 += MathConstants<double>::twoPi * 293.7 / sr;
                        buf.setSample (0, i, s);
                        buf.setSample (1, i, s);
                    }
                    p.processBlock (buf, midi);
                }
                ts += 1.0 / 60.0;
                editor->tick (ts);
            }
            const auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            auto file = snapDir.getChildFile (shot.name);
            file.deleteFile();
            FileOutputStream os (file);
            PNGImageFormat png;
            const bool ok = os.openedOk() && png.writeImageToStream (img, os);
            CHECK (ok, String ("wrote ") + shot.name + " (" + String (img.getWidth()) + "x" + String (img.getHeight()) + ")");
        }
    }

    //--------------------------------------------------------------------------
    std::cout << "[6] themes -> one snapshot each\n";
    {
        for (int t = 0; t < (int) Robo::themes().size(); ++t)
        {
            Robo::applyTheme (t);
            RoboPitchProcessor p;
            p.setPlayConfigDetails (2, 2, sr, block);
            p.prepareToPlay (sr, block);
            p.setCurrentProgram (9);   // Trap Vox Steps
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* editor = dynamic_cast<RoboPitchEditor*> (ed.get());
            AudioBuffer<float> buf (2, block);
            MidiBuffer midi;
            double ph1 = 0.0, ph2 = 0.0, ts = 1.0;
            for (int f = 0; f < 120; ++f)
            {
                for (int b = 0; b < (int) (sr / 60.0 / block) + 1; ++b)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        const float s = 0.6f * (0.25f * (float) (ph1 / MathConstants<double>::pi - 1.0) + 0.3f * (float) std::sin (ph2));
                        ph1 = std::fmod (ph1 + MathConstants<double>::twoPi * 146.8 / sr, MathConstants<double>::twoPi);
                        ph2 += MathConstants<double>::twoPi * 293.7 / sr;
                        buf.setSample (0, i, s); buf.setSample (1, i, s);
                    }
                    p.processBlock (buf, midi);
                }
                ts += 1.0 / 60.0;
                editor->tick (ts);
            }
            const auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            const auto name = "theme_" + String (Robo::themes()[(size_t) t].name).replaceCharacter (' ', '_').toLowerCase() + ".png";
            auto file = snapDir.getChildFile (name);
            file.deleteFile();
            FileOutputStream os (file);
            PNGImageFormat png;
            CHECK (os.openedOk() && png.writeImageToStream (img, os), "wrote " + name);
        }
        Robo::applyTheme (0);
    }

    std::cout << (failures == 0 ? "\nALL PASSED\n" : "\nFAILURES: " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}

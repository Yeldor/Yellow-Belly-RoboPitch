#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "PitchShifter.h"

//==============================================================================
namespace ParamIDs
{
    inline constexpr const char* wheel    = "wheel";
    inline constexpr const char* low      = "lowLimit";
    inline constexpr const char* high     = "highLimit";
    inline constexpr const char* autoOn   = "auto";
    inline constexpr const char* mode     = "mode";
    inline constexpr const char* steps    = "steps";
    inline constexpr const char* sync     = "sync";
    inline constexpr const char* division = "division";
    inline constexpr const char* rateMs   = "rateMs";
    inline constexpr const char* glide    = "glide";
    inline constexpr const char* snap     = "snap";
    inline constexpr const char* grain    = "grain";
    inline constexpr const char* mix      = "mix";
    inline constexpr const char* output   = "output";
    inline constexpr const char* spring   = "spring";
    inline constexpr const char* glideSync  = "glideSync";
    inline constexpr const char* glidePct   = "glidePct";
    inline constexpr const char* glideCurve = "glideCurve";
    inline constexpr const char* fine       = "fine";
    inline constexpr const char* intensity  = "intensity";

    inline juce::String step (int i) { return "step" + juce::String (i + 1); }
}

//==============================================================================
class RoboPitchProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::AsyncUpdater,
                           private juce::Timer
{
public:
    static constexpr int maxSteps = 32;
    static constexpr float pitchRange = 24.0f;

    RoboPitchProcessor();
    ~RoboPitchProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "RoboPitch"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.25; }

    //==========================================================================
    // Factory presets, exposed to the host as programs (FL lists them in the
    // plugin's preset menu) and to our own preset bar.
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    // Preset helpers (message thread)
    void loadFactoryPreset (int index);
    bool loadUserPreset (const juce::File& file);
    bool saveUserPreset (const juce::File& file);
    static juce::File getUserPresetFolder();
    juce::Array<juce::File> getUserPresets() const;

    juce::String getPresetName() const { return presetName; }
    bool isPresetUser() const noexcept { return presetIsUser; }
    bool isPresetDirty() const noexcept { return presetDirty.load(); }
    int  getPresetChangeCounter() const noexcept { return presetChangeCounter.load(); }

    // Randomizers (message thread)
    void randomizeSteps();
    void randomizeTiming();
    void randomizeRange();
    void randomizeAll();

    // Parameter helpers (message thread)
    void setParamPlain (const juce::String& id, float plainValue);
    float getParamPlain (const juce::String& id) const;

    /** Bipolar-safe ordered limits. */
    std::pair<float, float> getLimits() const;

    /** What step i is doing right now, as a 0..1 position between the limits
        (mode-aware: UP/DOWN/PING are generated, RAND shows the last roll). */
    float getStepNormForDisplay (int i) const;
    float normToSemis (float norm) const;
    float semisToNorm (float semis) const;

    /** Final pitch for a raw value after limiting + scale snapping. */
    static float limitAndSnap (float semis, float lo, float hi, int snapMode);

    /** Scale snapping only makes sense when the range holds at least two
        notes of the scale; narrower (precision) ranges fall back to FREE so
        e.g. +0.10 .. +0.40 st is not rounded to 0. */
    static int effectiveSnap (float lo, float hi, int snapMode);

    /** Glide curve, t in 0..1. curve -1 = slow build then snaps in at the end,
        0 = natural S-curve, +1 = leaves fast and settles softly. */
    static float glideShape (float t, float curve);

    static const juce::StringArray& divisionNames();
    static double divisionBeats (int index);
    static const juce::StringArray& modeNames();
    static const juce::StringArray& snapNames();

    //==========================================================================
    // Live data for the editor. Written by the audio thread, read by the UI.
    struct Viz
    {
        std::atomic<float> pitch { 0.0f };      // smoothed semitones actually applied
        std::atomic<float> target { 0.0f };     // where it is heading
        std::atomic<int>   step { 0 };
        std::atomic<int>   numSteps { 8 };
        std::atomic<int>   cycle { 0 };
        std::atomic<float> stepPhase { 0.0f };
        std::atomic<float> stepLenMs { 250.0f };
        std::atomic<float> inLevel { 0.0f };
        std::atomic<float> outLevel { 0.0f };
        std::atomic<bool>  playing { false };
        std::atomic<float> bpm { 120.0f };
        std::atomic<float> sampleRate { 44100.0f };
        std::atomic<int>   latency { 0 };
        std::atomic<float> quietSeconds { 999.0f };   // how long the input has been silent
        std::atomic<float> depth { 1.0f };            // INTENSITY, 0..1
        std::atomic<juce::uint32> blockCounter { 0 };  // lets the UI notice when the host stops calling us
        std::array<std::atomic<float>, maxSteps> randomNorm;
    } viz;

    struct ScopeColumn { float mn, mx, pitch; };
    juce::AbstractFifo scopeFifo { 2048 };
    std::vector<ScopeColumn> scopeData;

    /** Last editor width the user chose (persisted with the project). */
    std::atomic<int> editorWidth { 0 };

    /** Set while an editor is open; the audio thread skips feeding the
        scope / spectrum FIFOs when nobody is looking. */
    std::atomic<bool> editorOpen { false };

    static constexpr int specFifoSize = 32768;
    juce::AbstractFifo specFifo { specFifoSize };
    std::vector<float> specIn, specOut;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void applyStateTree (const juce::ValueTree& tree);
    void finishPresetLoad (const juce::String& name, bool isUser, int program);

    float stepNormFor (int idx, int n, int mode) const;

    // Raw parameter pointers (audio thread)
    std::atomic<float>* pWheel = nullptr;
    std::atomic<float>* pLow = nullptr;
    std::atomic<float>* pHigh = nullptr;
    std::atomic<float>* pAuto = nullptr;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pSteps = nullptr;
    std::atomic<float>* pSync = nullptr;
    std::atomic<float>* pDivision = nullptr;
    std::atomic<float>* pRateMs = nullptr;
    std::atomic<float>* pGlide = nullptr;
    std::atomic<float>* pSnap = nullptr;
    std::atomic<float>* pGrain = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pGlideSync = nullptr;
    std::atomic<float>* pGlidePct = nullptr;
    std::atomic<float>* pGlideCurve = nullptr;
    std::atomic<float>* pIntensity = nullptr;
    std::array<std::atomic<float>*, maxSteps> pStep {};

    // DSP state
    PitchShifter shifter;
    juce::AudioBuffer<float> dryBuffer;
    std::vector<float> ratioBuffer;
    double sr = 44100.0;
    double posSteps = 0.0;
    juce::int64 lastStepAbs = std::numeric_limits<juce::int64>::min();
    bool wasPlaying = false;
    float currentSemis = 0.0f;
    float transFrom = 0.0f, transTo = 0.0f;   // current glide: from -> to
    double transPos = 0.0, transLen = 0.0;    // samples into / length of the glide
    float lastRatioSemis = 0.0f, lastRatio = 1.0f;
    juce::int64 quietSamples = 0;
    float wheelSmoothed = 0.0f;
    float mixSmoothed = 1.0f, gainSmoothed = 1.0f;
    std::array<float, maxSteps> randomNormAudio {};
    juce::Random audioRandom;

    // Scope accumulation
    int scopeCountdown = 0, scopeSamplesPerColumn = 240;
    float scopeMin = 0.0f, scopeMax = 0.0f;

    // Presets
    int currentProgram = 0;
    juce::String presetName { "Init" };
    bool presetIsUser = false;
    std::atomic<bool> presetDirty { false };
    std::atomic<int> presetChangeCounter { 0 };
    std::atomic<bool> applyingPreset { false };
    juce::Random uiRandom;

    std::atomic<float> pendingLatencyGrain { 60.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoboPitchProcessor)
};

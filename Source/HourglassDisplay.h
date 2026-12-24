#pragma once

#include "PluginProcessor.h"
#include "RoboTheme.h"

//==============================================================================
/** The swiveling time glass.

    A wireframe hourglass that spins on a three-pillar stand. Its silhouette IS
    the spectrum: the top bulb is shaped by the INPUT spectrum and the bottom
    bulb by the OUTPUT spectrum, so you can watch the pitch shift move energy
    between the two. Sand drains top -> bottom once per pattern cycle and is
    tinted by the current pitch; at the end of a cycle the glass flips over.
    Stats (pitch, ratio, step, rate, levels) sit around it.

    Drag sideways to spin it, double-click to flip it by hand. */
class HourglassDisplay : public juce::Component
{
public:
    explicit HourglassDisplay (RoboPitchProcessor&);

    void tick (float dt, bool idle, bool heavyFrame);
    void paint (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int numBands = 42;

    void pullSpectrum();
    void analyse (const std::vector<float>& ring, std::array<float, numBands>& bands, bool trackPeak);
    float specAt (const std::array<float, numBands>& bands, float u) const;
    float radiusAt (float yNorm) const;

    RoboPitchProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ringIn, ringOut, fftData;
    int ringPos = 0;
    bool haveNewAudio = false;
    std::array<float, numBands> bandsIn {}, bandsOut {};
    float peakHz = 0.0f;

    // animation
    float time = 0.0f;
    float theta = 0.0f, spinVel = 0.6f;
    float flipT = -1.0f, flipDur = 0.7f;
    int lastCycle = 0, lastStep = -1;
    float stepPulse = 0.0f;
    float shownPitch = 0.0f;
    float progress = 0.0f;
    float inLevel = 0.0f, outLevel = 0.0f;
    float lastDragX = 0.0f;
    bool draggingSpin = false;
    bool lastFine = false;
    bool lastFinePainted = false;
    int candidateNote = -1, candidateFrames = 0, shownNote = -1;

    struct Grain { float x, y, vy; juce::Colour c; };
    std::vector<Grain> grains;
    float grainAccumulator = 0.0f;
    juce::Random rng;

    Robo::LayerCache staticLayer;
    Robo::SegmentReadout pitchReadout, ratioReadout, stepReadout;
    Robo::TextCache inTag, outTag, ofText, rateText, bpmText, peakLabel;

    // geometry (set in paint)
    float H = 100.0f, Rm = 60.0f;
};

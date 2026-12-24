#pragma once

#include "PluginProcessor.h"
#include "RoboTheme.h"

//==============================================================================
/** Scrolling live waveform of the output, painted in the colour of the pitch
    that was applied at each moment, with the pitch curve traced over it.

    Scroll to zoom time, click to freeze, hover to read the pitch at any point. */
class WaveScope : public juce::Component
{
public:
    explicit WaveScope (RoboPitchProcessor&);

    void tick (float dt, bool idle, bool heavyFrame);
    void paint (juce::Graphics&) override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Rectangle<float> plotArea() const;

    RoboPitchProcessor& proc;
    static constexpr int capacity = 4096;
    std::vector<RoboPitchProcessor::ScopeColumn> history;
    int writeIndex = 0, filled = 0;
    int zoom = 2;              // columns per pixel
    bool frozen = false;
    float displayGain = 1.0f;
    float hoverX = -1.0f;
    float time = 0.0f;
    Robo::LayerCache staticLayer, limitLayer;
    Robo::TextCache headerText;
    juce::int64 lastSignature = 0;
};

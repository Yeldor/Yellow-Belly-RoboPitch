#pragma once

#include "PluginProcessor.h"
#include "RoboTheme.h"

//==============================================================================
/** Step editor. Click-drag to draw pitches, right-click (or alt-click) to zero a
    step. Drawing while a generated pattern (UP/DOWN/PING/RAND) is active copies
    that pattern into SEQ first, so you edit what you hear. The pattern selector
    sits on the left. */
class StepSequencer : public juce::Component
{
public:
    explicit StepSequencer (RoboPitchProcessor&);

    void tick (float dt, bool idle);
    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    int stepAt (float x) const;
    float normAtY (float y) const;
    void ensureSeqMode();
    void drawAt (const juce::MouseEvent&, bool interpolate);

    RoboPitchProcessor& proc;
    juce::Rectangle<float> modeArea, barArea;
    std::array<float, RoboPitchProcessor::maxSteps> shown {};
    std::array<float, RoboPitchProcessor::maxSteps> flash {};
    int lastStep = -1;
    int hoverStep = -1, hoverMode = -1;
    int dragLastStep = -1;
    float dragLastNorm = 0.0f;
    bool dragZero = false;
    float time = 0.0f;
    Robo::LayerCache staticLayer;
    juce::int64 lastSignature = 0;
    float playhead = 0.0f;
};

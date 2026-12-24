#pragma once

#include "PluginProcessor.h"
#include "RoboTheme.h"

//==============================================================================
/** The big "variable wheel".

    - The geared rotor is servo-driven by the pitch actually being applied, so it
      turns by itself while the automation runs (with a little servo overshoot).
    - Grab the rotor and twist it to bend (the WHEEL parameter). With SPRING on
      it snaps home when you let go.
    - The glowing arc on the outer ring is the allowed range. Drag its LO / HI
      handles to set the limits; nothing ever goes past them.
    - Double-click the rotor or a handle to reset it; scroll to nudge. */
class PitchWheel : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PitchWheel (RoboPitchProcessor&);

    void tick (float dt, bool idle);
    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum class Target { none, rotor, low, high };

    float angleFor (float semis) const { return juce::jlimit (-range, range, semis) / range * juce::MathConstants<float>::pi * 0.75f; }
    float semisForPoint (juce::Point<float> p) const;
    juce::Point<float> handlePos (float semis) const;
    Target hitTest (juce::Point<float> p) const;

    void setParam (juce::RangedAudioParameter* p, float plain);

    RoboPitchProcessor& proc;
    juce::RangedAudioParameter* wheelParam;
    juce::RangedAudioParameter* lowParam;
    juce::RangedAudioParameter* highParam;
    juce::ToggleButton springButton { "SPRING" };
    juce::AudioProcessorValueTreeState::ButtonAttachment springAttach;
    juce::ToggleButton fineButton { "FINE" };
    juce::AudioProcessorValueTreeState::ButtonAttachment fineAttach;
    float range = RoboPitchProcessor::pitchRange;   // +/-24 st, or +/-1 st in FINE
    juce::int64 lastSignature = 0;

    juce::Point<float> centre;
    float ringR = 100.0f;

    Robo::LayerCache staticLayer, rotorLayer;
    Robo::SegmentReadout hubReadout;
    Robo::TextCache loText, hiText, semitonesText, footerText;

    // servo
    float rotorAngle = 0.0f, rotorVel = 0.0f;
    float shownPitch = 0.0f, shownTarget = 0.0f;
    int lastStep = -1;
    float stepFlash = 0.0f;
    float time = 0.0f;

    // interaction
    Target hover = Target::none, dragging = Target::none;
    float dragLastAngle = 0.0f, dragValue = 0.0f;
    bool springing = false;
    float springVel = 0.0f;
};

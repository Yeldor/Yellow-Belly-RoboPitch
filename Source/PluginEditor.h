#pragma once

#include "PluginProcessor.h"
#include "RoboTheme.h"
#include "PitchWheel.h"
#include "HourglassDisplay.h"
#include "WaveScope.h"
#include "StepSequencer.h"
#include "PresetBar.h"
#include "BrandBar.h"

//==============================================================================
/** Rotary knob with its name above and live value below. */
class RoboKnob : public juce::Component
{
public:
    RoboKnob (RoboPitchProcessor&, const juce::String& paramId, const juce::String& title,
              const juce::Colour& accent, const juce::String& tooltip, bool bipolar = false);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

private:
    juce::String title;
    const juce::Colour& accent;   // palette entry, follows the theme
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
/** Robot-head logo whose eyes follow the pitch and blink now and then. */
class RobotLogo : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RobotLogo (RoboPitchProcessor& p) : proc (p) { setOpaque (true); setTooltip ("About RoboPitch"); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    const juce::Image* backdrop = nullptr;   // the editor background, so the logo can be opaque
    void tick (float dt, bool idle);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
    std::function<void()> onClick;

private:
    RoboPitchProcessor& proc;
    float time = 0.0f, blink = 1.0f, nextBlink = 2.5f, pitch = 0.0f, pulse = 0.0f, scanAmount = 1.0f;
    juce::int64 lastSignature = 0;
    int lastStep = -1;
    Robo::LayerCache wordmark;
};

//==============================================================================
/** "THEME  Neon v" - opens the palette menu. */
class ThemeButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThemeButton() { setTooltip ("Colour theme (applies to every RoboPitch window)"); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
};

//==============================================================================
class SaveOverlay;
class AboutOverlay;

class RoboPitchEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int baseW = 1120, baseH = 700;                        // the instrument itself
    static constexpr int fullH = baseH + brandkit::BrandBar::height;         // with the brand strip under it

    explicit RoboPitchEditor (RoboPitchProcessor&);
    ~RoboPitchEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Advances every animation by one frame. Public so the offline test
        harness can drive the UI without a display. */
    void tick (double timestampSec);

private:
    class Content : public juce::Component
    {
    public:
        explicit Content (RoboPitchProcessor&);
        ~Content() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        void tick (float dt);

    private:
        friend class RoboPitchEditor;
        void buildBackground();
        void updateSwappedKnobs();
        void applyThemeChange();

        RoboPitchProcessor& proc;
        juce::Image background;

        RobotLogo logo;
        PresetBar presetBar;
        DiceButton diceSteps { "STEPS", Robo::amber };
        DiceButton diceTime  { "TIME",  Robo::cyan };
        DiceButton diceRange { "RANGE", Robo::mint };
        DiceButton diceAll   { "ALL",   Robo::magenta };

        PitchWheel wheel;
        HourglassDisplay hourglass;
        WaveScope scope;
        StepSequencer steps;

        juce::ToggleButton autoButton { "AUTO RUN" }, syncButton { "TEMPO SYNC" }, glideSyncButton { "GLIDE % STEP" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoAttach, syncAttach, glideSyncAttach;
        RoboKnob stepsKnob, divKnob, msKnob, glideKnob, glidePctKnob, curveKnob, grainKnob, mixKnob, outKnob, intensityKnob;
        juce::ComboBox snapBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> snapAttach;

        std::unique_ptr<SaveOverlay> saveOverlay;
        std::unique_ptr<AboutOverlay> aboutOverlay;

        juce::TooltipWindow tooltips { this, 700 };

        ThemeButton themeButton;
        int seenThemeVersion = 0;
        Robo::LayerCache chrome;
        Robo::TextCache statusTitle;
        std::array<Robo::TextCache, 3> statusLines;

        float statusTimer = 0.0f, noAudioFor = 0.0f;
        bool lastSync = true, lastGlideSync = true, idle = false;
        juce::uint32 lastBlockCounter = 0, frameCounter = 0;
        juce::String statusText;
    };

    RoboPitchProcessor& proc;
    RoboLookAndFeel laf;
    Content content;
    brandkit::BrandBar brand;
    juce::VBlankAttachment vblank;
    double lastTimestamp = 0.0, lastTick = 0.0;
    bool sizeIsUserChoice = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoboPitchEditor)
};

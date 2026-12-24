#pragma once

#include "PluginProcessor.h"
#include "RoboTheme.h"

//==============================================================================
/** Glowing chevron used for preset prev/next. */
class ChevronButton : public juce::Button
{
public:
    ChevronButton (bool pointsRight) : juce::Button (pointsRight ? "next" : "prev"), right (pointsRight) {}

    void paintButton (juce::Graphics& g, bool hover, bool down) override
    {
        using namespace Robo;
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (down ? cyan.withAlpha (0.25f) : hover ? panelHi : bg1);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (hover ? cyan.withAlpha (0.8f) : edgeHi);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.2f);
        juce::Path p;
        const auto c = r.getCentre();
        const float s = r.getHeight() * 0.16f, d = right ? 1.0f : -1.0f;
        p.startNewSubPath (c.x - s * 0.6f * d, c.y - s * 1.3f);
        p.lineTo (c.x + s * 0.6f * d, c.y);
        p.lineTo (c.x - s * 0.6f * d, c.y + s * 1.3f);
        glowStroke (g, p, cyan, 2.0f, hover ? 1.2f : 0.6f);
    }

private:
    bool right;
};

//==============================================================================
/** Randomizer button: a little die that tumbles when you hit it. */
class DiceButton : public juce::Button
{
public:
    DiceButton (const juce::String& label, const juce::Colour& accentColour)
        : juce::Button (label), accent (accentColour) { face = 1 + rng.nextInt (6); }

    void tick (float dt)
    {
        if (rollT >= 0.0f)
        {
            rollT += dt / 0.5f;
            faceTimer -= dt;
            if (faceTimer <= 0.0f) { face = 1 + rng.nextInt (6); faceTimer = 0.055f; }
            if (rollT >= 1.0f) rollT = -1.0f;
            repaint();
        }
    }

    void clicked() override { rollT = 0.0f; faceTimer = 0.0f; }

    void paintButton (juce::Graphics& g, bool hover, bool down) override
    {
        using namespace Robo;
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        juce::ColourGradient body (panelHi.brighter (hover ? 0.15f : 0.0f), r.getX(), r.getY(), bg1, r.getX(), r.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (accent.withAlpha (down ? 1.0f : hover ? 0.85f : 0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.2f);

        // the die
        const float ds = r.getHeight() * 0.56f;
        const juce::Point<float> dc (r.getX() + r.getHeight() * 0.5f + 2.0f, r.getCentreY());
        const float spin = rollT >= 0.0f ? std::sin (rollT * juce::MathConstants<float>::pi) * juce::MathConstants<float>::twoPi * (1.0f - rollT) : 0.0f;
        const float hop = rollT >= 0.0f ? -std::sin (rollT * juce::MathConstants<float>::pi) * 3.0f : 0.0f;

        {
            juce::Graphics::ScopedSaveState s (g);
            g.addTransform (juce::AffineTransform::rotation (spin, dc.x, dc.y).translated (0.0f, hop));
            const auto die = juce::Rectangle<float> (ds, ds).withCentre (dc);
            if (hover || rollT >= 0.0f) glowDot (g, dc, ds * 0.3f, accent, 0.35f);
            g.setColour (Robo::bg1);
            g.fillRoundedRectangle (die, ds * 0.22f);
            g.setColour (accent);
            g.drawRoundedRectangle (die, ds * 0.22f, 1.4f);

            auto dot = [&] (float fx, float fy)
            {
                g.fillEllipse (juce::Rectangle<float> (ds * 0.17f, ds * 0.17f)
                                 .withCentre ({ die.getX() + die.getWidth() * fx, die.getY() + die.getHeight() * fy }));
            };
            g.setColour (accent.brighter (0.3f));
            const float a = 0.27f, b = 0.5f, c = 0.73f;
            if (face == 1 || face == 3 || face == 5) dot (b, b);
            if (face >= 2) { dot (a, a); dot (c, c); }
            if (face >= 4) { dot (c, a); dot (a, c); }
            if (face == 6) { dot (a, b); dot (c, b); }
        }

        const auto labelArea = r.withTrimmedLeft (r.getHeight() * 0.95f + 2.0f).withTrimmedRight (4.0f);
        g.setFont (fitFont (font (12.0f, true, 0.12f), getButtonText(), labelArea.getWidth()));
        g.setColour (hover ? Robo::text : Robo::text.withAlpha (0.75f));
        g.drawText (getButtonText(), labelArea, juce::Justification::centredLeft);
    }

private:
    const juce::Colour& accent;   // palette entry, follows the theme
    juce::Random rng;
    int face = 1;
    float rollT = -1.0f, faceTimer = 0.0f;
};

//==============================================================================
/** Preset browser: prev / name (click for the full list) / next / save. */
class PresetBar : public juce::Component, public juce::TooltipClient
{
public:
    explicit PresetBar (RoboPitchProcessor&);

    void tick (float dt);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    juce::String getTooltip() override;

    std::function<void()> onSaveRequested;

private:
    struct Entry { bool user; int index; juce::File file; juce::String name; };
    juce::Array<Entry> entries() const;
    int currentEntry (const juce::Array<Entry>&) const;
    void load (const Entry&);
    void stepPreset (int delta);
    void showMenu();

    RoboPitchProcessor& proc;
    ChevronButton prevButton { false }, nextButton { true };
    juce::TextButton saveButton { "SAVE" };
    juce::Rectangle<int> nameArea;
    int seenCounter = -1;
    bool seenDirty = false;
    float flash = 0.0f;
};

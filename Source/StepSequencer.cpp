#include "StepSequencer.h"
#include "Presets.h"

using namespace juce;

static int numStepsOf (RoboPitchProcessor& p)
{
    return jlimit (1, RoboPitchProcessor::maxSteps, roundToInt (p.getParamPlain (ParamIDs::steps)));
}

StepSequencer::StepSequencer (RoboPitchProcessor& p) : proc (p)
{
    setOpaque (true);
    for (int i = 0; i < RoboPitchProcessor::maxSteps; ++i)
        shown[(size_t) i] = proc.getStepNormForDisplay (i);
}

void StepSequencer::resized()
{
    auto b = getLocalBounds().toFloat().reduced (12.0f);
    b.removeFromTop (22.0f);
    modeArea = b.removeFromLeft (78.0f);
    b.removeFromLeft (40.0f);   // value labels
    barArea = b.withTrimmedBottom (14.0f);
}

void StepSequencer::tick (float dt, bool idle)
{
    time += dt;
    const float k = 1.0f - std::exp (-dt * 18.0f);
    bool animating = false;
    for (int i = 0; i < RoboPitchProcessor::maxSteps; ++i)
    {
        const float t = proc.getStepNormForDisplay (i);
        auto& v = shown[(size_t) i];
        if (std::abs (t - v) > 0.0005f) { v += (t - v) * k; animating = true; }
        else v = t;
        if (flash[(size_t) i] > 0.0f) { flash[(size_t) i] = jmax (0.0f, flash[(size_t) i] - dt * 2.5f); animating = true; }
    }

    if (! idle)
    {
        const int step = proc.viz.step.load();
        if (step != lastStep)
        {
            lastStep = step;
            if (isPositiveAndBelow (step, RoboPitchProcessor::maxSteps)) flash[(size_t) step] = 1.0f;
        }
        playhead = (float) step + proc.viz.stepPhase.load();
    }

    // Repaint only when something visible changed (the playhead moves in
    // whole pixels, so quantise it to the bar area's width).
    const auto sig = Robo::keyOf ({ std::round (playhead * barArea.getWidth() / (float) numStepsOf (proc)), (double) hoverStep, (double) hoverMode,
                                    proc.getParamPlain (ParamIDs::mode), proc.getParamPlain (ParamIDs::snap), proc.getParamPlain (ParamIDs::low),
                                    proc.getParamPlain (ParamIDs::high), proc.getParamPlain (ParamIDs::steps), proc.getParamPlain (ParamIDs::autoOn),
                                    proc.getParamPlain (ParamIDs::glideSync), proc.getParamPlain (ParamIDs::glidePct), proc.getParamPlain (ParamIDs::glide),
                                    proc.getParamPlain (ParamIDs::glideCurve), proc.getParamPlain (ParamIDs::fine), (double) idle });
    if (animating || sig != lastSignature)
    {
        lastSignature = sig;
        repaint();
    }
}

//==============================================================================
int StepSequencer::stepAt (float x) const
{
    const int n = numStepsOf (proc);
    if (barArea.getWidth() <= 0.0f) return -1;
    return jlimit (0, n - 1, (int) ((x - barArea.getX()) / barArea.getWidth() * (float) n));
}

float StepSequencer::normAtY (float y) const
{
    return jlimit (0.0f, 1.0f, 1.0f - (y - barArea.getY()) / barArea.getHeight());
}

void StepSequencer::ensureSeqMode()
{
    const int mode = (int) proc.getParamPlain (ParamIDs::mode);
    if (mode == RoboPresets::SEQ) return;
    for (int i = 0; i < RoboPitchProcessor::maxSteps; ++i)
        proc.setParamPlain (ParamIDs::step (i), proc.getStepNormForDisplay (i));
    proc.setParamPlain (ParamIDs::mode, (float) RoboPresets::SEQ);
}

void StepSequencer::drawAt (const MouseEvent& e, bool interpolate)
{
    const int idx = stepAt (e.position.x);
    if (idx < 0) return;
    const float zeroNorm = proc.semisToNorm (0.0f);
    float norm = dragZero ? zeroNorm : normAtY (e.position.y);

    // Snap the drawn value so the bar lands exactly on a playable pitch.
    auto [lo, hi] = proc.getLimits();
    const int snapMode = RoboPitchProcessor::effectiveSnap (lo, hi, (int) proc.getParamPlain (ParamIDs::snap));
    if (! dragZero && ! e.mods.isShiftDown())
        norm = proc.semisToNorm (RoboPitchProcessor::limitAndSnap (proc.normToSemis (norm), lo, hi, snapMode));

    if (interpolate && dragLastStep >= 0 && dragLastStep != idx)
    {
        const int dir = idx > dragLastStep ? 1 : -1;
        for (int s = dragLastStep + dir; s != idx; s += dir)
        {
            const float t = (float) (s - dragLastStep) / (float) (idx - dragLastStep);
            proc.setParamPlain (ParamIDs::step (s), dragLastNorm + (norm - dragLastNorm) * t);
        }
    }
    proc.setParamPlain (ParamIDs::step (idx), norm);
    dragLastStep = idx;
    dragLastNorm = norm;
}

void StepSequencer::mouseMove (const MouseEvent& e)
{
    hoverStep = barArea.contains (e.position) ? stepAt (e.position.x) : -1;
    hoverMode = -1;
    if (modeArea.contains (e.position))
        hoverMode = jlimit (0, 4, (int) ((e.position.y - modeArea.getY()) / modeArea.getHeight() * 5.0f));
    setMouseCursor (hoverMode >= 0 ? MouseCursor::PointingHandCursor
                  : hoverStep >= 0 ? MouseCursor::CrosshairCursor : MouseCursor::NormalCursor);
}

void StepSequencer::mouseExit (const MouseEvent&) { hoverStep = hoverMode = -1; }

void StepSequencer::mouseDown (const MouseEvent& e)
{
    if (modeArea.contains (e.position))
    {
        const int m = jlimit (0, 4, (int) ((e.position.y - modeArea.getY()) / modeArea.getHeight() * 5.0f));
        proc.setParamPlain (ParamIDs::mode, (float) m);
        return;
    }
    if (! barArea.expanded (0.0f, 8.0f).contains (e.position)) return;

    ensureSeqMode();
    dragZero = e.mods.isRightButtonDown() || e.mods.isAltDown();
    dragLastStep = -1;
    drawAt (e, false);
}

void StepSequencer::mouseDrag (const MouseEvent& e)
{
    if (dragLastStep < 0) return;
    drawAt (e, true);
    hoverStep = stepAt (e.position.x);
}

void StepSequencer::mouseUp (const MouseEvent&)
{
    dragLastStep = -1;
    dragZero = false;
}

void StepSequencer::mouseDoubleClick (const MouseEvent& e)
{
    if (! barArea.contains (e.position)) return;
    ensureSeqMode();
    proc.setParamPlain (ParamIDs::step (stepAt (e.position.x)), proc.semisToNorm (0.0f));
}

//==============================================================================
void StepSequencer::paint (Graphics& g)
{
    using namespace Robo;
    const auto bounds = getLocalBounds().toFloat();
    const int n = numStepsOf (proc);
    const int mode = (int) proc.getParamPlain (ParamIDs::mode);
    auto [lo, hi] = proc.getLimits();
    const int snapMode = RoboPitchProcessor::effectiveSnap (lo, hi, (int) proc.getParamPlain (ParamIDs::snap));
    const bool centsView = proc.getParamPlain (ParamIDs::fine) > 0.5f || (hi - lo) < 2.0f;
    const float colourScale = proc.getParamPlain (ParamIDs::fine) > 0.5f ? RoboPitchProcessor::pitchRange : 1.0f;
    auto pitchColour = [colourScale] (float st) { return Robo::pitchColour (st * colourScale); };
    auto valueText = [centsView] (float v, int decimals)
    {
        if (centsView) return (v > 0.004f ? "+" : "") + String (roundToInt (v * 100.0f)) + String (CharPointer_UTF8 ("\xc2\xa2"));
        return (v > 0.004f ? "+" : "") + String (v, decimals);
    };
    const bool autoOn = proc.getParamPlain (ParamIDs::autoOn) > 0.5f;
    const int curStep = jlimit (0, n - 1, (int) playhead);
    const float phase = playhead - std::floor (playhead);
    const auto& area = barArea;
    auto yForSemis = [&] (float st) { return hi - lo < 0.001f ? area.getCentreY() : jmap (st, lo, hi, area.getBottom(), area.getY()); };
    const float zeroY = yForSemis (jlimit (lo, hi, 0.0f));
    const float slot = area.getWidth() / (float) n;
    const float gap = jlimit (1.5f, 6.0f, slot * 0.16f);

    staticLayer.draw (g, *this, getLocalBounds(),
                      keyOf ({ bounds.getWidth(), bounds.getHeight(), (double) n, (double) mode, (double) hoverMode, lo, hi, (double) snapMode, (double) centsView, colourScale }),
                      [&] (Graphics& sg)
    {
        sg.fillAll (bg0);
        drawPanel (sg, bounds.reduced (1.0f), 14.0f, amber);
        panelTitle (sg, bounds, "STEP AUTOMATION", amber);
        sg.setFont (font (10.0f, false, 0.12f));
        sg.setColour (textDim);
        sg.drawText ("DRAG TO DRAW   RIGHT-CLICK = 0   SHIFT = NO SNAP", bounds.withTrimmedTop (9.0f).withTrimmedRight (16.0f).withHeight (18.0f),
                     Justification::centredRight);

        // pattern selector
        const float bh = modeArea.getHeight() / 5.0f;
        for (int m = 0; m < 5; ++m)
        {
            auto r = Rectangle<float> (modeArea.getX(), modeArea.getY() + bh * (float) m, modeArea.getWidth(), bh).reduced (0.0f, 2.0f);
            const bool on = m == mode, hov = m == hoverMode;
            sg.setColour (on ? amber.withAlpha (0.18f) : (hov ? panelHi : bg1));
            sg.fillRoundedRectangle (r, 5.0f);
            sg.setColour (on ? amber : (hov ? edgeHi.brighter (0.3f) : edge));
            sg.drawRoundedRectangle (r, 5.0f, 1.0f);

            const auto gi = Rectangle<float> (r.getX() + 7.0f, r.getY() + 4.0f, 16.0f, r.getHeight() - 8.0f);
            Path glyph;
            switch (m)
            {
                case 0: for (int i = 0; i < 4; ++i) { const float hgt = gi.getHeight() * (0.3f + 0.7f * (float) ((i * 7 + 3) % 4) / 3.0f);
                            glyph.addRectangle (gi.getX() + (float) i * 4.0f, gi.getBottom() - hgt, 2.5f, hgt); } break;
                case 1: glyph.startNewSubPath (gi.getBottomLeft()); glyph.lineTo (gi.getTopRight()); break;
                case 2: glyph.startNewSubPath (gi.getTopLeft()); glyph.lineTo (gi.getBottomRight()); break;
                case 3: glyph.startNewSubPath (gi.getBottomLeft()); glyph.lineTo (gi.getCentreX(), gi.getY()); glyph.lineTo (gi.getBottomRight()); break;
                default: for (int i = 0; i < 5; ++i) glyph.addEllipse (gi.getX() + (float) ((i * 5) % 13), gi.getY() + (float) ((i * 7) % 9), 2.6f, 2.6f); break;
            }
            sg.setColour (on ? amber : textDim);
            if (m == 1 || m == 2 || m == 3) sg.strokePath (glyph, PathStrokeType (1.6f));
            else sg.fillPath (glyph);

            sg.setFont (font (11.5f, true, 0.15f));
            sg.setColour (on ? text : textDim);
            sg.drawText (RoboPitchProcessor::modeNames()[m], r.withTrimmedLeft (26.0f), Justification::centredLeft);
        }

        // plot + semitone grid (octaves brighter, scale tones a little brighter)
        sg.setColour (Robo::bg0.brighter (0.05f));
        sg.fillRoundedRectangle (area.expanded (4.0f, 4.0f), 6.0f);
        if (hi - lo < 2.0f)
        {
            // precision range: a line every 5 cents, brighter every 25
            for (int c = (int) std::ceil (lo * 20.0f); c <= (int) std::floor (hi * 20.0f); ++c)
            {
                sg.setColour (c % 5 == 0 ? grid.brighter (0.35f) : grid);
                sg.fillRect (area.getX(), std::floor (yForSemis ((float) c / 20.0f)), area.getWidth(), 1.0f);
            }
        }
        else if (hi - lo <= 48.0f)
        {
            for (int st = (int) std::ceil (lo); st <= (int) std::floor (hi); ++st)
            {
                const bool oct = st % 12 == 0;
                if (! oct && (hi - lo) > 30.0f && st % 2 != 0) continue;
                const bool inSet = RoboPitchProcessor::limitAndSnap ((float) st, lo, hi, snapMode) == (float) st;
                sg.setColour (oct ? edgeHi.withAlpha (0.9f) : (inSet ? grid.brighter (0.25f) : grid));
                sg.fillRect (area.getX(), std::floor (yForSemis ((float) st)), area.getWidth(), 1.0f);
            }
        }

        // value labels
        sg.setFont (mono (10.5f));
        sg.setColour (pitchColour (hi));
        sg.drawText (valueText (hi, std::abs (hi - std::round (hi)) < 0.005f ? 0 : 2), Rectangle<float> (area.getX() - 48.0f, area.getY() - 6.0f, 42.0f, 12.0f), Justification::centredRight);
        sg.setColour (pitchColour (lo));
        sg.drawText (valueText (lo, std::abs (lo - std::round (lo)) < 0.005f ? 0 : 2), Rectangle<float> (area.getX() - 48.0f, area.getBottom() - 6.0f, 42.0f, 12.0f), Justification::centredRight);
        if (lo < -0.5f && hi > 0.5f)
        {
            sg.setColour (text.withAlpha (0.7f));
            sg.drawText ("0", Rectangle<float> (area.getX() - 44.0f, zeroY - 6.0f, 36.0f, 12.0f), Justification::centredRight);
        }

        // step numbers
        sg.setFont (mono (9.5f));
        sg.setColour (textFaint.brighter (0.3f));
        for (int i = 0; i < n; ++i)
            if (n <= 16 || i % 4 == 0)
                sg.drawText (String (i + 1), Rectangle<float> (area.getX() + slot * (float) i + gap * 0.5f, area.getBottom() + 3.0f, slot - gap, 11.0f), Justification::centred);
    });

    // bars
    for (int i = 0; i < n; ++i)
    {
        const float x0 = area.getX() + slot * (float) i + gap * 0.5f;
        const float w = slot - gap;
        const float rawSemis = lo + jlimit (0.0f, 1.0f, shown[(size_t) i]) * (hi - lo);
        const float semis = RoboPitchProcessor::limitAndSnap (rawSemis, lo, hi, snapMode);
        const float y = yForSemis (semis);
        const bool current = i == curStep && autoOn;
        const Colour col = pitchColour (semis);

        auto bar = Rectangle<float>::leftTopRightBottom (x0, jmin (y, zeroY), x0 + w, jmax (y, zeroY));
        if (bar.getHeight() < 2.0f) bar = bar.withSizeKeepingCentre (w, 2.0f);

        const float glow = flash[(size_t) i];
        if (current)
        {
            ColourGradient grad (col.withAlpha (0.95f), x0, y, col.withAlpha (0.35f), x0, zeroY, false);
            g.setGradientFill (grad);
        }
        else
        {
            g.setColour (col.withAlpha (0.30f));
        }
        g.fillRect (bar);

        if (glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.25f * glow));
            g.fillRect (bar.expanded (3.0f));
        }

        // cap line at the value (plain fills - strokes cost far more in Direct2D)
        if (current)
        {
            g.setColour (col.withAlpha (0.25f));
            g.fillRect (Rectangle<float> (x0 - 2.0f, y - 4.0f, w + 4.0f, 8.0f));
            g.setColour (col.brighter (0.4f));
            g.fillRect (Rectangle<float> (x0, y - 1.5f, w, 3.0f));
        }
        else
        {
            g.setColour (col);
            g.fillRect (Rectangle<float> (x0, y - 1.0f, w, 2.0f));
        }

        // ghost of the un-snapped value
        if (std::abs (rawSemis - semis) > 0.05f)
        {
            g.setColour (Colours::white.withAlpha (0.25f));
            g.drawHorizontalLine ((int) yForSemis (rawSemis), x0 + 2.0f, x0 + w - 2.0f);
        }

        if (i == hoverStep)
        {
            g.setColour (Colours::white.withAlpha (0.06f));
            g.fillRect (Rectangle<float> (x0, area.getY(), w, area.getHeight()));
            const String t = valueText (semis, snapMode == RoboPresets::FREE ? 1 : 0);
            auto tag = Rectangle<float> (40.0f, 16.0f).withCentre ({ x0 + w * 0.5f, jmax (area.getY() + 8.0f, y - 14.0f) });
            g.setColour (bg0.withAlpha (0.9f));
            g.fillRoundedRectangle (tag, 4.0f);
            g.setColour (col);
            g.drawRoundedRectangle (tag, 4.0f, 1.0f);
            g.setFont (mono (10.5f));
            g.drawText (t, tag, Justification::centred);
        }

        // current step number lit (the rest live in the static layer)
        if (current && (n <= 16 || i % 4 == 0))
        {
            g.setFont (mono (9.5f));
            g.setColour (amber);
            g.drawText (String (i + 1), Rectangle<float> (x0, area.getBottom() + 3.0f, w, 11.0f), Justification::centred);
        }
    }

    // glide preview: the pitch path between steps, with the glide's length and curve
    if (autoOn && n > 1)
    {
        std::array<float, RoboPitchProcessor::maxSteps> vals {};
        for (int i = 0; i < n; ++i)
            vals[(size_t) i] = RoboPitchProcessor::limitAndSnap (lo + jlimit (0.0f, 1.0f, shown[(size_t) i]) * (hi - lo), lo, hi, snapMode);

        const bool pct = proc.getParamPlain (ParamIDs::glideSync) > 0.5f;
        const float frac = jlimit (0.0f, 1.0f, pct ? proc.getParamPlain (ParamIDs::glidePct) * 0.01f
                                                   : proc.getParamPlain (ParamIDs::glide) / jmax (1.0f, proc.viz.stepLenMs.load()));
        const float curve = proc.getParamPlain (ParamIDs::glideCurve) * 0.01f;
        Path path;
        for (int i = 0; i < n; ++i)
        {
            const float x0 = area.getX() + slot * (float) i;
            const float vPrev = vals[(size_t) ((i - 1 + n) % n)], vCur = vals[(size_t) i];
            if (i == 0) path.startNewSubPath (x0, yForSemis (vPrev));
            if (frac > 0.001f && std::abs (vCur - vPrev) > 0.0001f)
            {
                for (int s = 1; s <= 14; ++s)
                {
                    const float t = (float) s / 14.0f;
                    path.lineTo (x0 + slot * frac * t, yForSemis (vPrev + (vCur - vPrev) * RoboPitchProcessor::glideShape (t, curve)));
                }
            }
            else
            {
                path.lineTo (x0, yForSemis (vCur));
            }
            path.lineTo (x0 + slot, yForSemis (vCur));
        }
        g.setColour (Colours::white.withAlpha (0.6f));
        g.strokePath (path, PathStrokeType (1.3f));
    }

    // zero line
    g.setColour (Colours::white.withAlpha (0.22f));
    g.fillRect (area.getX(), std::floor (zeroY), area.getWidth(), 1.0f);

    // playhead sweep
    if (autoOn)
    {
        const float px = area.getX() + slot * ((float) curStep + phase);
        ColourGradient sweep (amber.withAlpha (0.0f), px - 40.0f, 0.0f, amber.withAlpha (0.22f), px, 0.0f, false);
        g.setGradientFill (sweep);
        g.fillRect (Rectangle<float> (px - 40.0f, area.getY(), 40.0f, area.getHeight()));
        g.setColour (amber.withAlpha (0.9f));
        g.fillRect (Rectangle<float> (px - 0.75f, area.getY() - 3.0f, 1.5f, area.getHeight() + 6.0f));
    }
    else
    {
        g.setColour (bg0.withAlpha (0.55f));
        g.fillRoundedRectangle (area.expanded (4.0f, 4.0f), 6.0f);
        g.setFont (font (14.0f, true, 0.3f));
        g.setColour (textDim);
        g.drawText ("AUTOMATION OFF  -  WHEEL ONLY", area, Justification::centred);
    }
}

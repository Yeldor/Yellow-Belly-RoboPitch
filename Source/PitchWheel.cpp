#include "PitchWheel.h"

using namespace juce;

PitchWheel::PitchWheel (RoboPitchProcessor& p)
    : proc (p),
      wheelParam (p.apvts.getParameter (ParamIDs::wheel)),
      lowParam (p.apvts.getParameter (ParamIDs::low)),
      highParam (p.apvts.getParameter (ParamIDs::high)),
      springAttach (p.apvts, ParamIDs::spring, springButton),
      fineAttach (p.apvts, ParamIDs::fine, fineButton)
{
    setOpaque (true);
    Robo::setAccent (springButton, Robo::mint);
    springButton.setTooltip ("Spring: the wheel snaps back to 0 when you let go");
    Robo::setAccent (fineButton, Robo::amber);
    fineButton.setTooltip ("Fine: zoom the wheel to +/-100 cents for precision tuning (limits in 1-cent steps)");
    fineButton.onClick = [this]
    {
        if (! fineButton.getToggleState()) return;
        // entering fine mode: pull everything into +/-1 st
        for (auto* id : { ParamIDs::low, ParamIDs::high, ParamIDs::wheel })
            proc.setParamPlain (id, jlimit (-1.0f, 1.0f, proc.getParamPlain (id)));
        if (std::abs (proc.getParamPlain (ParamIDs::high) - proc.getParamPlain (ParamIDs::low)) < 0.02f)
        {
            proc.setParamPlain (ParamIDs::low, -0.5f);
            proc.setParamPlain (ParamIDs::high, 0.5f);
        }
    };
    addAndMakeVisible (springButton);
    addAndMakeVisible (fineButton);
    springButton.setBufferedToImage (true);
    fineButton.setBufferedToImage (true);
    setTooltip ("Twist the rotor to bend. Drag the LO / HI handles on the ring to set the limits "
                "(Shift = 0.01 st steps). Double-click resets.");
}

void PitchWheel::resized()
{
    auto b = getLocalBounds().toFloat();
    centre = { b.getCentreX(), b.getY() + 34.0f + (b.getHeight() - 34.0f) * 0.5f };
    ringR = jmin (b.getWidth(), b.getHeight() - 34.0f) * 0.40f;
    springButton.setBounds (getWidth() - 92, getHeight() - 34, 80, 24);
    fineButton.setBounds (getWidth() - 178, getHeight() - 34, 80, 24);
}

//==============================================================================
void PitchWheel::tick (float dt, bool idle)
{
    time += dt;
    range = proc.getParamPlain (ParamIDs::fine) > 0.5f ? 1.0f : RoboPitchProcessor::pitchRange;

    // While idle (host stopped, no input) the rotor only follows the user.
    if (! idle || dragging != Target::none || springing)
    {
        shownPitch = proc.viz.pitch.load();
        shownTarget = proc.viz.target.load();
        const int step = proc.viz.step.load();
        if (step != lastStep) { lastStep = step; stepFlash = 1.0f; }
    }
    stepFlash = jmax (0.0f, stepFlash - dt * 3.5f);

    // Servo rotor: a slightly under-damped spring chasing the applied pitch.
    const float targetAngle = angleFor (shownPitch);
    const float k = 340.0f, c = 26.0f;
    const float h = jmin (dt, 1.0f / 30.0f);
    for (int i = 0; i < 4; ++i)
    {
        const float sub = h * 0.25f;
        rotorVel += (k * (targetAngle - rotorAngle) - c * rotorVel) * sub;
        rotorAngle += rotorVel * sub;
    }
    if (std::abs (targetAngle - rotorAngle) < 0.0005f && std::abs (rotorVel) < 0.001f)
    {
        rotorAngle = targetAngle;   // settle exactly so the dirty check can go quiet
        rotorVel = 0.0f;
    }

    // Spring-back after release
    if (springing && dragging == Target::none)
    {
        const float v = wheelParam->convertFrom0to1 (wheelParam->getValue());
        springVel += (-260.0f * v - 24.0f * springVel) * h;
        float next = v + springVel * h;
        if (std::abs (next) < 0.02f * range / 24.0f + 0.0005f && std::abs (springVel) < 0.5f * range / 24.0f + 0.01f)
        {
            springing = false;
            wheelParam->setValueNotifyingHost (wheelParam->convertTo0to1 (0.0f));
            wheelParam->endChangeGesture();
        }
        else
        {
            wheelParam->setValueNotifyingHost (wheelParam->convertTo0to1 (jlimit (-range, range, next)));
        }
    }

    // Repaint only when something visible changed.
    const auto sig = Robo::keyOf ({ std::round (rotorAngle * 2000.0f), std::round (shownPitch * 1000.0f), std::round (shownTarget * 1000.0f),
                                    std::round (stepFlash * 40.0f), (double) hover, (double) dragging, range, proc.viz.depth.load(),
                                    wheelParam->getValue(), lowParam->getValue(), highParam->getValue() });
    if (sig != lastSignature)
    {
        lastSignature = sig;
        repaint();
    }
}

//==============================================================================
float PitchWheel::semisForPoint (Point<float> p) const
{
    const float a = centre.getAngleToPoint (p);   // 0 = up, clockwise
    return jlimit (-range, range, a / (MathConstants<float>::pi * 0.75f) * range);
}

Point<float> PitchWheel::handlePos (float semis) const
{
    return centre.getPointOnCircumference (ringR + 2.0f, angleFor (semis));
}

PitchWheel::Target PitchWheel::hitTest (Point<float> p) const
{
    const float lo = lowParam->convertFrom0to1 (lowParam->getValue());
    const float hi = highParam->convertFrom0to1 (highParam->getValue());
    const float dLo = p.getDistanceFrom (handlePos (lo));
    const float dHi = p.getDistanceFrom (handlePos (hi));
    if (jmin (dLo, dHi) < 16.0f)
        return dLo < dHi ? Target::low : Target::high;

    const float d = p.getDistanceFrom (centre);
    if (d < ringR * 0.86f)
        return Target::rotor;
    return Target::none;
}

void PitchWheel::setParam (RangedAudioParameter* p, float plain)
{
    p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

//==============================================================================
void PitchWheel::mouseMove (const MouseEvent& e)
{
    hover = hitTest (e.position);
    setMouseCursor (hover == Target::none ? MouseCursor::NormalCursor
                  : hover == Target::rotor ? MouseCursor::DraggingHandCursor
                                           : MouseCursor::PointingHandCursor);
}

void PitchWheel::mouseExit (const MouseEvent&) { hover = Target::none; }

void PitchWheel::mouseDown (const MouseEvent& e)
{
    dragging = hitTest (e.position);
    if (dragging == Target::rotor)
    {
        if (springing) { springing = false; wheelParam->endChangeGesture(); }
        wheelParam->beginChangeGesture();
        dragLastAngle = centre.getAngleToPoint (e.position);
        dragValue = wheelParam->convertFrom0to1 (wheelParam->getValue());
        setMouseCursor (MouseCursor::DraggingHandCursor);
    }
    else if (dragging == Target::low)  lowParam->beginChangeGesture();
    else if (dragging == Target::high) highParam->beginChangeGesture();
}

void PitchWheel::mouseDrag (const MouseEvent& e)
{
    if (dragging == Target::rotor)
    {
        if (e.position.getDistanceFrom (centre) < 12.0f) return;   // angle is meaningless at the hub
        const float a = centre.getAngleToPoint (e.position);
        float delta = a - dragLastAngle;
        while (delta >  MathConstants<float>::pi) delta -= MathConstants<float>::twoPi;
        while (delta < -MathConstants<float>::pi) delta += MathConstants<float>::twoPi;
        dragLastAngle = a;

        const float slow = e.mods.isShiftDown() ? 0.25f : 1.0f;
        dragValue = jlimit (-range, range, dragValue + delta / (MathConstants<float>::pi * 0.75f) * range * slow);
        setParam (wheelParam, dragValue);
    }
    else if (dragging == Target::low || dragging == Target::high)
    {
        auto* p = dragging == Target::low ? lowParam : highParam;
        float v = semisForPoint (e.position);
        // 1-cent steps in FINE (or with Shift), 5-cent steps inside +/-1 st,
        // whole semitones elsewhere.
        if (range <= 1.0f || e.mods.isShiftDown()) v = std::round (v * 100.0f) / 100.0f;
        else if (std::abs (v) < 1.0f)              v = std::round (v * 20.0f) / 20.0f;
        else                                       v = std::round (v);
        setParam (p, v);
    }
}

void PitchWheel::mouseUp (const MouseEvent&)
{
    if (dragging == Target::rotor)
    {
        const bool spring = proc.getParamPlain (ParamIDs::spring) > 0.5f;
        if (spring && std::abs (wheelParam->convertFrom0to1 (wheelParam->getValue())) > 0.001f)
        {
            springing = true;   // gesture stays open until the spring settles
            springVel = 0.0f;
        }
        else
        {
            wheelParam->endChangeGesture();
        }
    }
    else if (dragging == Target::low)  lowParam->endChangeGesture();
    else if (dragging == Target::high) highParam->endChangeGesture();

    dragging = Target::none;
}

void PitchWheel::mouseDoubleClick (const MouseEvent& e)
{
    const bool fine = range <= 1.0f;
    switch (hitTest (e.position))
    {
        case Target::rotor: proc.setParamPlain (ParamIDs::wheel, 0.0f); break;
        case Target::low:   proc.setParamPlain (ParamIDs::low,  fine ? -0.5f : -12.0f); break;
        case Target::high:  proc.setParamPlain (ParamIDs::high, fine ?  0.5f :  12.0f); break;
        default: break;
    }
}

void PitchWheel::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const auto t = hitTest (e.position);
    const float dir = (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (dir == 0.0f) return;
    const float sign = dir > 0.0f ? 1.0f : -1.0f;
    const bool fine = range <= 1.0f;

    if (t == Target::low || t == Target::high)
    {
        const char* id = t == Target::low ? ParamIDs::low : ParamIDs::high;
        const float stepAmt = fine ? 0.01f : (e.mods.isShiftDown() ? 0.01f : 1.0f);
        proc.setParamPlain (id, jlimit (-range, range, proc.getParamPlain (id) + sign * stepAmt));
    }
    else if (t == Target::rotor)
    {
        const float stepAmt = fine ? 0.01f : (e.mods.isShiftDown() ? 0.1f : 1.0f);
        proc.setParamPlain (ParamIDs::wheel, jlimit (-range, range, proc.getParamPlain (ParamIDs::wheel) + sign * stepAmt));
    }
}

//==============================================================================
void PitchWheel::paint (Graphics& g)
{
    using namespace Robo;
    const auto bounds = getLocalBounds().toFloat();

    const float lo0 = lowParam->convertFrom0to1 (lowParam->getValue());
    const float hi0 = highParam->convertFrom0to1 (highParam->getValue());
    const float lo = jmin (lo0, hi0), hi = jmax (lo0, hi0);
    const float wheelV = wheelParam->convertFrom0to1 (wheelParam->getValue());
    const float R = ringR;
    const auto c = centre;
    const float a0 = angleFor (-range), a1 = angleFor (range);
    const bool fine = range <= 1.0f;
    const float depth = proc.viz.depth.load();
    // colours: in FINE mode spread +/-1 st over the whole palette
    auto colourFor = [&] (float st) { return pitchColour (st * RoboPitchProcessor::pitchRange / range); };
    auto limitText = [&] (float v)
    {
        if (fine) return (v > 0.004f ? "+" : "") + String (roundToInt (v * 100.0f)) + String (CharPointer_UTF8 ("\xc2\xa2"));
        const bool whole = std::abs (v - std::round (v)) < 0.005f;
        return (v > 0.004f ? "+" : "") + (whole ? String (roundToInt (v)) : String (v, 2));
    };
    const float rr = R * 0.74f;

    // ---- static layer: panel, scale, ticks, labels, range arc (changes with the limits)
    staticLayer.draw (g, *this, getLocalBounds(), keyOf ({ lo0, hi0, R, c.x, c.y, range, std::round (depth * 200.0f) }), [&] (Graphics& sg)
    {
        sg.fillAll (bg0);
        drawPanel (sg, bounds.reduced (1.0f), 14.0f, cyan);
        panelTitle (sg, bounds, "VARIABLE WHEEL", cyan);

        Path base;
        base.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true);
        sg.setColour (bg0);
        sg.strokePath (base, PathStrokeType (12.0f, PathStrokeType::curved, PathStrokeType::rounded));
        sg.setColour (edge);
        sg.strokePath (base, PathStrokeType (9.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // ticks: semitones normally, 5-cent steps in FINE
        for (int k = -24; k <= 24; ++k)
        {
            const float st = fine ? (float) k / 24.0f : (float) k;
            const float a = angleFor (st);
            const bool major = k % 12 == 0, mid = k % 6 == 0;
            const float len = major ? 13.0f : mid ? 8.0f : 4.0f;
            const bool inRange = st >= lo - 0.0001f && st <= hi + 0.0001f;
            sg.setColour (inRange ? colourFor (st).withAlpha (major ? 0.95f : 0.6f)
                                  : textFaint.withAlpha (major ? 0.9f : 0.6f));
            sg.drawLine (Line<float> (c.getPointOnCircumference (R + 9.0f, a), c.getPointOnCircumference (R + 9.0f + len, a)),
                         major ? 2.0f : 1.0f);
        }

        sg.setFont (font (12.0f, true));
        for (int k : { -24, -12, 0, 12, 24 })
        {
            const float st = fine ? (float) k / 24.0f : (float) k;
            if (std::abs (st - lo0) < range * 0.15f || std::abs (st - hi0) < range * 0.15f)
                continue;   // the handle tag shows this value
            const auto p = c.getPointOnCircumference (R + 33.0f, angleFor (st));
            sg.setColour (k == 0 ? text : textDim);
            sg.drawText (k == 0 ? String ("0") : limitText (st), Rectangle<float> (44.0f, 16.0f).withCentre (p), Justification::centred);
        }


        // allowed range, pitch-coloured. With INTENSITY below 100% the set
        // range dims and the range you actually hear glows inside it.
        auto rangeArc = [&] (float a, float b, float alpha)
        {
            const int segs = jmax (1, (int) std::ceil ((b - a) / range * 24.0f));
            for (int i = 0; i < segs; ++i)
            {
                const float s0 = a + (b - a) * (float) i / (float) segs;
                const float s1 = a + (b - a) * (float) (i + 1) / (float) segs;
                Path arc;
                arc.addCentredArc (c.x, c.y, R, R, 0.0f, angleFor (s0), angleFor (s1) + 0.004f, true);
                const Colour col = colourFor ((s0 + s1) * 0.5f);
                sg.setColour (col.withAlpha (0.12f * alpha));
                sg.strokePath (arc, PathStrokeType (20.0f, PathStrokeType::curved, PathStrokeType::butt));
                sg.setColour (col.withAlpha (0.25f * alpha));
                sg.strokePath (arc, PathStrokeType (11.0f, PathStrokeType::curved, PathStrokeType::butt));
                sg.setColour (col.withAlpha (alpha));
                sg.strokePath (arc, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::butt));
            }
        };
        if (depth > 0.999f)
        {
            rangeArc (lo, hi, 1.0f);
        }
        else
        {
            rangeArc (lo, hi, 0.28f);
            if (hi * depth - lo * depth > 0.0001f) rangeArc (lo * depth, hi * depth, 1.0f);
            else
            {
                const auto p = c.getPointOnCircumference (R, angleFor (0.0f));
                sg.setColour (text);
                sg.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (p));
            }
        }

        // fixed rotor shadow
        ColourGradient sh (Colours::black.withAlpha (0.75f), c.x, c.y + rr * 0.15f, Colours::transparentBlack, c.x, c.y + rr * 1.35f, true);
        sg.setGradientFill (sh);
        sg.fillEllipse (Rectangle<float> (rr * 2.7f, rr * 2.7f).withCentre (c.translated (0.0f, rr * 0.12f)));
    });

    // ---- halo ----------------------------------------------------------
    const Colour pc = colourFor (std::round (shownPitch / range * 48.0f) / 48.0f * range);
    {
        ColourGradient halo (pc.withAlpha (0.06f + 0.10f * stepFlash), c, pc.withAlpha (0.0f), c.translated (rr * 1.15f, 0.0f), true);
        g.setGradientFill (halo);
        g.fillEllipse (Rectangle<float> (rr * 2.3f, rr * 2.3f).withCentre (c));
    }

    // ---- rotor: pre-rendered once, then just rotated ---------------------
    {
        const float half = rr + 9.0f;
        const auto& img = rotorLayer.ensure (*this, Rectangle<int> (0, 0, (int) std::ceil (half * 2.0f), (int) std::ceil (half * 2.0f)),
                                             keyOf ({ rr }), [&] (Graphics& rg)
        {
            const Point<float> rc (half, half);
            Path teeth;
            const int nTeeth = 40;
            for (int i = 0; i < nTeeth; ++i)
            {
                const float a = MathConstants<float>::twoPi * (float) i / (float) nTeeth;
                const float w = MathConstants<float>::twoPi / (float) nTeeth * 0.28f;
                teeth.startNewSubPath (rc.getPointOnCircumference (rr - 1.0f, a - w * 1.3f));
                teeth.lineTo (rc.getPointOnCircumference (rr + 7.0f, a - w));
                teeth.lineTo (rc.getPointOnCircumference (rr + 7.0f, a + w));
                teeth.lineTo (rc.getPointOnCircumference (rr - 1.0f, a + w * 1.3f));
                teeth.closeSubPath();
            }
            rg.setColour (Robo::edge);
            rg.fillPath (teeth);
            rg.setColour (Robo::edgeHi.brighter (0.15f).withAlpha (0.7f));
            rg.strokePath (teeth, PathStrokeType (0.8f));

            ColourGradient disc (Robo::edgeHi.brighter (0.1f), rc.x - rr * 0.6f, rc.y - rr * 0.7f, Robo::bg1, rc.x + rr * 0.5f, rc.y + rr * 0.9f, true);
            rg.setGradientFill (disc);
            rg.fillEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (rc));

            for (int i = 0; i < 6; ++i)
            {
                const float r = rr * (0.42f + 0.09f * (float) i);
                rg.setColour (Colours::white.withAlpha (0.025f + 0.01f * (float) (i % 2)));
                rg.drawEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (rc), 1.0f);
            }

            Path slots;
            for (int i = 0; i < 5; ++i)
            {
                const float a = MathConstants<float>::twoPi * (float) i / 5.0f + MathConstants<float>::pi / 5.0f;
                Path slot;
                slot.addCentredArc (rc.x, rc.y, rr * 0.70f, rr * 0.70f, 0.0f, a - 0.36f, a + 0.36f, true);
                slot.addCentredArc (rc.x, rc.y, rr * 0.46f, rr * 0.46f, 0.0f, a + 0.30f, a - 0.30f, false);
                slot.closeSubPath();
                slots.addPath (slot);
            }
            rg.setColour (Robo::bg0);
            rg.fillPath (slots);
            rg.setColour (Colours::white.withAlpha (0.08f));
            rg.strokePath (slots, PathStrokeType (1.0f));

            rg.setColour (Colours::white.withAlpha (0.14f));
            rg.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (rc).reduced (0.5f), 1.2f);
        });

        const float s = rotorLayer.scale;
        g.drawImageTransformed (img, AffineTransform::translation (-(float) img.getWidth() * 0.5f, -(float) img.getHeight() * 0.5f)
                                                       .scaled (1.0f / s).rotated (rotorAngle).translated (c.x, c.y));

        const bool active = hover == Target::rotor || dragging == Target::rotor;
        if (active)
        {
            Path ring;
            ring.addEllipse (Rectangle<float> (rr * 2.0f + 4.0f, rr * 2.0f + 4.0f).withCentre (c));
            glowStroke (g, ring, cyan.withAlpha (0.6f), 1.0f, 0.7f);
        }

        // marker on the rotor rim (turns with it)
        Path marker;
        marker.startNewSubPath (c.getPointOnCircumference (rr * 0.80f, rotorAngle));
        marker.lineTo (c.getPointOnCircumference (rr * 0.97f, rotorAngle));
        glowStroke (g, marker, pc, 4.0f, 1.0f + stepFlash);
    }

    // ---- manual wheel offset marker -----------------------------------
    if (std::abs (wheelV) > 0.01f)
    {
        const auto p = c.getPointOnCircumference (R - 14.0f, angleFor (wheelV));
        Path diamond;
        diamond.addPolygon (p, 4, 5.0f, angleFor (wheelV));
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillPath (diamond);
        Path arc;
        arc.addCentredArc (c.x, c.y, R - 14.0f, R - 14.0f, 0.0f, 0.0f, angleFor (wheelV), true);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.strokePath (arc, PathStrokeType (1.5f));
    }

    // ---- target ghost + live needle ------------------------------------
    {
        const float at = angleFor (shownTarget);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawLine (Line<float> (c.getPointOnCircumference (R - 6.0f, at), c.getPointOnCircumference (R + 6.0f, at)), 2.0f);

        const float ap = angleFor (shownPitch);
        Path needle;
        needle.startNewSubPath (c.getPointOnCircumference (rr * 0.38f, ap));
        needle.lineTo (c.getPointOnCircumference (R + 4.0f, ap));
        glowStroke (g, needle, pc, 2.0f, 1.3f);
        glowDot (g, c.getPointOnCircumference (R, ap), 4.0f, pc);
    }

    // ---- limit handles ---------------------------------------------------
    auto drawHandle = [&] (float semis, const String& label, bool active, TextCache& tc)
    {
        const float a = angleFor (semis);
        const auto p = handlePos (semis);
        const Colour col = colourFor (semis);
        Path tri;
        const auto tip = c.getPointOnCircumference (R - 7.0f, a);
        const auto bl = c.getPointOnCircumference (R + 13.0f, a - 0.075f);
        const auto br = c.getPointOnCircumference (R + 13.0f, a + 0.075f);
        tri.addTriangle (tip, bl, br);
        if (active) glowDot (g, p, 7.0f, col, 0.6f);
        g.setColour (col.brighter (active ? 0.5f : 0.1f));
        g.fillPath (tri);
        g.setColour (Colours::white.withAlpha (active ? 0.9f : 0.5f));
        g.strokePath (tri, PathStrokeType (1.0f));

        const auto lp = c.getPointOnCircumference (R + 36.0f, a);
        auto box = Rectangle<float> (52.0f, 18.0f).withCentre (lp);
        box = box.constrainedWithin (getLocalBounds().toFloat().reduced (4.0f, 30.0f));
        g.setColour (bg0.withAlpha (0.85f));
        g.fillRoundedRectangle (box, 9.0f);
        g.setColour (col.withAlpha (active ? 1.0f : 0.6f));
        g.drawRoundedRectangle (box, 9.0f, 1.0f);
        tc.draw (g, *this, label + " " + limitText (semis), box,
                 font (11.0f, true, 0.05f), text, Justification::centred);
    };
    drawHandle (lo0, lo0 <= hi0 ? "LO" : "HI", hover == Target::low  || dragging == Target::low,  loText);
    drawHandle (hi0, lo0 <= hi0 ? "HI" : "LO", hover == Target::high || dragging == Target::high, hiText);

    // ---- hub with readout ----------------------------------------------
    {
        const float hr = rr * 0.40f;
        ColourGradient hub (Robo::panelHi, c.x, c.y - hr, Robo::bg0, c.x, c.y + hr, false);
        g.setGradientFill (hub);
        g.fillEllipse (Rectangle<float> (hr * 2.0f, hr * 2.0f).withCentre (c));
        g.setColour (pc.withAlpha (0.5f + 0.5f * stepFlash));
        g.drawEllipse (Rectangle<float> (hr * 2.0f, hr * 2.0f).withCentre (c), 1.5f);

        const String txt = fine ? signedSt (std::round (shownPitch * 100.0f), 0) : signedSt (shownPitch, 1);
        hubReadout.draw (g, *this, txt, Rectangle<float> (hr * 1.8f, hr * 0.62f).withCentre (c.translated (0.0f, -hr * 0.08f)),
                         colourFor (fine ? txt.getFloatValue() / 100.0f : txt.getFloatValue()), Justification::centred, 1.0f);
        semitonesText.draw (g, *this, fine ? "CENTS" : "SEMITONES", Rectangle<float> (hr * 2.0f, 12.0f).withCentre (c.translated (0.0f, hr * 0.52f)),
                            font (9.5f, true, 0.3f), textDim, Justification::centred);
    }

    // ---- footer: wheel value ------------------------------------------
    String footer = "WHEEL " + (fine ? limitText (wheelV) : signedSt (wheelV, 2));
    if (depth < 0.999f) footer << "   INT " << roundToInt (depth * 100.0f) << "%";
    footerText.draw (g, *this, footer, Rectangle<float> (14.0f, bounds.getBottom() - 32.0f, 170.0f, 20.0f),
                     mono (12.0f), std::abs (wheelV) > 0.01f ? text : textDim, Justification::centredLeft);
}


#include "WaveScope.h"

using namespace juce;

WaveScope::WaveScope (RoboPitchProcessor& p) : proc (p)
{
    setOpaque (true);
    history.assign ((size_t) capacity, { 0.0f, 0.0f, 0.0f });
    setMouseCursor (MouseCursor::CrosshairCursor);
}

Rectangle<float> WaveScope::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f).withTrimmedTop (26.0f).withTrimmedBottom (6.0f);
}

void WaveScope::tick (float dt, bool idle, bool heavyFrame)
{
    int pushed = 0;
    time += dt;
    auto& fifo = proc.scopeFifo;
    const int ready = fifo.getNumReady();
    if (ready > 0)
    {
        int s1, z1, s2, z2;
        fifo.prepareToRead (ready, s1, z1, s2, z2);
        if (! frozen)
        {
            auto push = [this] (const RoboPitchProcessor::ScopeColumn& c)
            {
                history[(size_t) writeIndex] = c;
                writeIndex = (writeIndex + 1) % capacity;
                filled = jmin (capacity, filled + 1);
            };
            for (int i = 0; i < z1; ++i) push (proc.scopeData[(size_t) (s1 + i)]);
            for (int i = 0; i < z2; ++i) push (proc.scopeData[(size_t) (s2 + i)]);
            pushed = z1 + z2;
        }
        fifo.finishedRead (z1 + z2);
    }

    // Repaint only when the picture changes: new audio (not while idle), the
    // hover readout, zoom/freeze, or the limits.
    auto [lo, hi] = proc.getLimits();
    const auto sig = Robo::keyOf ({ hoverX, (double) frozen, (double) zoom, lo, hi, proc.viz.depth.load(),
                                    proc.getParamPlain (ParamIDs::fine), (double) idle });
    if ((pushed > 0 && ! idle && heavyFrame) || sig != lastSignature)
    {
        lastSignature = sig;
        repaint();
    }
}

void WaveScope::mouseMove (const MouseEvent& e) { hoverX = e.position.x; }
void WaveScope::mouseExit (const MouseEvent&)   { hoverX = -1.0f; }
void WaveScope::mouseDown (const MouseEvent&)   { frozen = ! frozen; }

void WaveScope::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    const float d = w.deltaY != 0.0f ? w.deltaY : w.deltaX;
    if (d > 0.0f) zoom = jmax (1, zoom - 1);
    else if (d < 0.0f) zoom = jmin (8, zoom + 1);
}

//==============================================================================
void WaveScope::paint (Graphics& g)
{
    using namespace Robo;
    const auto bounds = getLocalBounds().toFloat();
    const auto area = plotArea();

    staticLayer.draw (g, *this, getLocalBounds(), Robo::keyOf ({ bounds.getWidth(), bounds.getHeight() }), [&] (Graphics& sg)
    {
        sg.fillAll (bg0);
        drawPanel (sg, bounds.reduced (1.0f), 14.0f, mint);
        panelTitle (sg, bounds, "LIVE WAVE", mint);
        sg.setColour (Robo::bg0.brighter (0.05f));
        sg.fillRoundedRectangle (area, 6.0f);
        sg.setColour (grid);
        for (int i = 1; i < 8; ++i)
            sg.fillRect (area.getX() + area.getWidth() * (float) i / 8.0f, area.getY(), 1.0f, area.getHeight());
        for (int i = 1; i < 4; ++i)
            sg.fillRect (area.getX(), area.getY() + area.getHeight() * (float) i / 4.0f, area.getWidth(), 1.0f);
        sg.setColour (Colours::white.withAlpha (0.08f));
        sg.fillRect (area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
        sg.setColour (edgeHi.withAlpha (0.6f));
        sg.drawRoundedRectangle (area, 6.0f, 1.0f);
    });

    const float colsPerSec = proc.viz.sampleRate.load() / (float) jmax (32, roundToInt (proc.viz.sampleRate.load() / 200.0f));
    const int pixels = (int) area.getWidth();
    const float spanSec = (float) (pixels * zoom) / jmax (1.0f, colsPerSec);

    headerText.draw (g, *this, (frozen ? String ("FROZEN  ") : String()) + String (spanSec, 1) + " s",
                     bounds.withTrimmedTop (9.0f).withTrimmedRight (16.0f).withHeight (18.0f), mono (10.5f), textDim, Justification::centredRight);
    if (! frozen && proc.viz.quietSeconds.load() < 1.0f)
    {
        const float blink = 0.5f + 0.5f * std::sin (time * 6.0f);
        glowDot (g, { bounds.getRight() - 16.0f - 62.0f, bounds.getY() + 18.0f }, 2.2f, hot.withAlpha (0.4f + 0.6f * blink), 0.6f);
    }


    // The trace shows what you hear, so the axis follows the limits scaled by INTENSITY.
    const bool fine = proc.getParamPlain (ParamIDs::fine) > 0.5f;
    const float colourScale = fine ? RoboPitchProcessor::pitchRange : 1.0f;
    auto pitchColour = [colourScale] (float st) { return Robo::pitchColour (st * colourScale); };
    auto [loSet, hiSet] = proc.getLimits();
    const float depth = proc.viz.depth.load();
    const float lo = loSet * depth, hi = hiSet * depth;
    const float axisPad = jmax (fine ? 0.03f : 0.5f, (hi - lo) * 0.12f);
    const float pLo = jmin (lo, 0.0f) - axisPad, pHi = jmax (hi, 0.0f) + axisPad;
    auto stText = [fine] (float v, int decimals)
    {
        if (fine) return (v > 0.004f ? "+" : "") + String (roundToInt (v * 100.0f)) + String (CharPointer_UTF8 ("\xc2\xa2"));
        return (v > 0.004f ? "+" : "") + String (v, decimals) + " st";
    };
    auto pitchY = [&] (float st) { return jmap (st, pLo, pHi, area.getBottom() - 6.0f, area.getY() + 6.0f); };

    // gather visible columns, newest at the right edge
    struct Px { float mn, mx, pitch; bool valid; };
    std::vector<Px> px ((size_t) jmax (1, pixels));
    float peak = 0.02f;
    for (int x = 0; x < pixels; ++x)
    {
        const int colsBack = (pixels - 1 - x) * zoom;
        Px v { 0.0f, 0.0f, 0.0f, false };
        float pitchSum = 0.0f;
        int count = 0;
        for (int k = 0; k < zoom; ++k)
        {
            const int back = colsBack + k;
            if (back >= filled) break;
            const auto& c = history[(size_t) ((writeIndex - 1 - back + capacity * 4) % capacity)];
            v.mn = count == 0 ? c.mn : jmin (v.mn, c.mn);
            v.mx = count == 0 ? c.mx : jmax (v.mx, c.mx);
            pitchSum += c.pitch;
            ++count;
        }
        if (count > 0) { v.pitch = pitchSum / (float) count; v.valid = true; peak = jmax (peak, std::abs (v.mn), std::abs (v.mx)); }
        px[(size_t) x] = v;
    }

    const float wantGain = 0.92f / peak;
    displayGain += (wantGain - displayGain) * (wantGain < displayGain ? 0.35f : 0.04f);
    const float midY = area.getCentreY();
    const float half = area.getHeight() * 0.5f - 4.0f;

    // waveform envelope filled with a pitch-coloured gradient
    Path env, upper;
    bool started = false;
    int firstValid = -1;
    for (int x = 0; x < pixels; ++x)
    {
        const auto& v = px[(size_t) x];
        if (! v.valid) continue;
        if (firstValid < 0) firstValid = x;
        const float yTop = midY - jlimit (-1.0f, 1.0f, v.mx * displayGain) * half;
        const Point<float> p (area.getX() + (float) x, yTop);
        if (! started) { env.startNewSubPath (p); upper.startNewSubPath (p); started = true; }
        else           { env.lineTo (p); upper.lineTo (p); }
    }
    if (started)
    {
        for (int x = pixels - 1; x >= firstValid; --x)
        {
            const auto& v = px[(size_t) x];
            if (! v.valid) continue;
            env.lineTo (area.getX() + (float) x, midY - jlimit (-1.0f, 1.0f, v.mn * displayGain) * half);
        }
        env.closeSubPath();

        ColourGradient grad (pitchColour (px[(size_t) firstValid].pitch), area.getX() + (float) firstValid, 0.0f,
                             pitchColour (px.back().pitch), area.getRight(), 0.0f, false);
        for (int x = firstValid; x < pixels; x += 6)
            grad.addColour (jlimit (0.0, 1.0, (double) (x - firstValid) / jmax (1.0, (double) (pixels - firstValid))),
                            pitchColour (px[(size_t) x].pitch));

        // soft glow pass
        g.setGradientFill (grad);
        g.setOpacity (0.25f);
        g.strokePath (env, PathStrokeType (4.0f));
        g.setOpacity (0.75f);
        g.fillPath (env);
        g.setOpacity (1.0f);
        g.strokePath (upper, PathStrokeType (1.2f));
    }


    // limit lines (cached: they only move with the limits)
    limitLayer.draw (g, *this, area.toNearestInt().expanded (0, 14), Robo::keyOf ({ lo, hi, area.getWidth(), area.getHeight(), (double) fine }), [&] (Graphics& lg)
    {
        for (auto [st, tag] : { std::pair<float, const char*> { hi, "HI" }, std::pair<float, const char*> { lo, "LO" } })
        {
            const float y = pitchY (st);
            const float dashes[] { 4.0f, 4.0f };
            Path l; l.startNewSubPath (area.getX(), y); l.lineTo (area.getRight(), y);
            Path d; PathStrokeType (1.0f).createDashedStroke (d, l, dashes, 2);
            lg.setColour (pitchColour (st).withAlpha (0.45f));
            lg.fillPath (d);
            lg.setFont (font (9.0f, true, 0.15f));
            lg.drawText (String (tag) + " " + stText (st, std::abs (st - std::round (st)) < 0.005f ? 0 : 2),
                         Rectangle<float> (area.getX() + 4.0f, y - 12.0f, 60.0f, 11.0f), Justification::centredLeft);
        }
    });

    // pitch trace
    Path trace;
    started = false;
    for (int x = 0; x < pixels; ++x)
    {
        const auto& v = px[(size_t) x];
        if (! v.valid) continue;
        const Point<float> p (area.getX() + (float) x, pitchY (v.pitch));
        if (! started) { trace.startNewSubPath (p); started = true; } else trace.lineTo (p);
    }
    if (started)
    {
        glowStroke (g, trace, Colours::white.withAlpha (0.9f), 1.4f, 0.7f);
        const float nowPitch = px.back().valid ? px.back().pitch : proc.viz.pitch.load();
        glowDot (g, { area.getRight() - 1.0f, pitchY (nowPitch) }, 3.5f, pitchColour (nowPitch));
    }

    // hover readout
    if (hoverX >= area.getX() && hoverX < area.getRight())
    {
        const int x = jlimit (0, pixels - 1, (int) (hoverX - area.getX()));
        const auto& v = px[(size_t) x];
        g.setColour (Colours::white.withAlpha (0.25f));
        g.drawVerticalLine ((int) hoverX, area.getY(), area.getBottom());
        if (v.valid)
        {
            const float secsAgo = (float) ((pixels - 1 - x) * zoom) / jmax (1.0f, colsPerSec);
            const String t = stText (v.pitch, 2) + "   -" + String (secsAgo, 2) + " s";
            auto box = Rectangle<float> (120.0f, 18.0f).withPosition (hoverX + 8.0f, area.getY() + 6.0f);
            if (box.getRight() > area.getRight()) box.setX (hoverX - 128.0f);
            g.setColour (bg0.withAlpha (0.9f));
            g.fillRoundedRectangle (box, 5.0f);
            g.setColour (pitchColour (v.pitch));
            g.drawRoundedRectangle (box, 5.0f, 1.0f);
            g.setFont (mono (10.5f));
            g.drawText (t, box, Justification::centred);
            glowDot (g, { hoverX, pitchY (v.pitch) }, 3.0f, pitchColour (v.pitch), 0.8f);
        }
    }

}

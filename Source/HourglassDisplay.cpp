#include "HourglassDisplay.h"

using namespace juce;

HourglassDisplay::HourglassDisplay (RoboPitchProcessor& p) : proc (p)
{
    setOpaque (true);
    ringIn.assign ((size_t) fftSize, 0.0f);
    ringOut.assign ((size_t) fftSize, 0.0f);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    grains.reserve (256);
    lastCycle = proc.viz.cycle.load();
    setMouseCursor (MouseCursor::LeftRightResizeCursor);
}

//==============================================================================
void HourglassDisplay::pullSpectrum()
{
    auto& fifo = proc.specFifo;
    const int ready = fifo.getNumReady();
    if (ready <= 0) return;

    // Only the newest fftSize samples matter; skip anything older.
    int s1, z1, s2, z2;
    if (ready > fftSize)
    {
        fifo.prepareToRead (ready - fftSize, s1, z1, s2, z2);
        fifo.finishedRead (z1 + z2);
    }

    fifo.prepareToRead (fifo.getNumReady(), s1, z1, s2, z2);
    auto copy = [&] (int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            ringIn[(size_t) ringPos]  = proc.specIn[(size_t) (start + i)];
            ringOut[(size_t) ringPos] = proc.specOut[(size_t) (start + i)];
            ringPos = (ringPos + 1) & (fftSize - 1);
        }
    };
    copy (s1, z1);
    copy (s2, z2);
    fifo.finishedRead (z1 + z2);
    haveNewAudio = (z1 + z2) > 0;
}

void HourglassDisplay::analyse (const std::vector<float>& ring, std::array<float, numBands>& bands, bool trackPeak)
{
    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = ring[(size_t) ((ringPos + i) & (fftSize - 1))];
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const float sr = jmax (8000.0f, proc.viz.sampleRate.load());
    const float binHz = sr / (float) fftSize;
    const float norm = 4.0f / (float) fftSize;

    for (int b = 0; b < numBands; ++b)
    {
        const float f0 = 40.0f * std::pow (400.0f, (float) b / (float) numBands);
        const float f1 = 40.0f * std::pow (400.0f, (float) (b + 1) / (float) numBands);
        int i0 = jlimit (1, fftSize / 2 - 1, (int) std::floor (f0 / binHz));
        int i1 = jlimit (i0, fftSize / 2 - 1, (int) std::ceil (f1 / binHz));
        float m = 0.0f;
        for (int i = i0; i <= i1; ++i) m = jmax (m, fftData[(size_t) i]);
        const float db = Decibels::gainToDecibels (m * norm, -120.0f);
        const float v = jlimit (0.0f, 1.0f, jmap (db, -78.0f, -6.0f, 0.0f, 1.0f));
        auto& o = bands[(size_t) b];
        o += (v - o) * (v > o ? 0.55f : 0.14f);
    }

    if (trackPeak)
    {
        int best = 1;
        for (int i = 2; i < fftSize / 2; ++i)
            if (fftData[(size_t) i] > fftData[(size_t) best]) best = i;
        const float db = Decibels::gainToDecibels (fftData[(size_t) best] * norm, -120.0f);
        const float hz = db > -60.0f ? (float) best * binHz : 0.0f;
        peakHz += (hz - peakHz) * (hz > 0.0f && peakHz > 0.0f ? 0.25f : 1.0f);
        if (peakHz > 0.0f) peakHz = std::round (peakHz / (peakHz >= 1000.0f ? 10.0f : 1.0f)) * (peakHz >= 1000.0f ? 10.0f : 1.0f);
    }
}

float HourglassDisplay::specAt (const std::array<float, numBands>& bands, float u) const
{
    // neck (u=0) = treble, cap (u=1) = bass
    const float pos = jlimit (0.0f, (float) (numBands - 1), jmap (u, 0.08f, 1.0f, (float) (numBands - 1), 0.0f));
    const int i = (int) pos;
    const int j = jmin (numBands - 1, i + 1);
    const float t = pos - (float) i;
    return bands[(size_t) i] + (bands[(size_t) j] - bands[(size_t) i]) * t;
}

float HourglassDisplay::radiusAt (float yNorm) const
{
    const float u = jlimit (0.0f, 1.0f, std::abs (yNorm));
    const float neck = 0.075f;
    float shape;
    if (u <= 0.62f) shape = std::pow (std::sin (u / 0.62f * MathConstants<float>::halfPi), 1.25f);
    else            shape = 1.0f - 0.2f * std::pow ((u - 0.62f) / 0.38f, 2.0f);
    const float base = neck + (1.0f - neck) * shape;

    const float spec = specAt (yNorm < 0.0f ? bandsIn : bandsOut, u);
    const float weight = jlimit (0.0f, 1.0f, (u - 0.06f) / 0.25f);
    return Rm * base * (0.86f + 0.30f * spec * weight);
}

//==============================================================================
void HourglassDisplay::tick (float dt, bool idle, bool heavyFrame)
{
    time += dt;
    pullSpectrum();

    // Spectrum: only analyse while something is playing; otherwise let it fade.
    bool spectrumMoving = false;
    if (haveNewAudio && ! idle)
    {
        analyse (ringIn, bandsIn, false);
        analyse (ringOut, bandsOut, true);
        spectrumMoving = true;
    }
    else
    {
        for (auto* bands : { &bandsIn, &bandsOut })
            for (auto& b : *bands)
            {
                if (b > 0.002f) { b *= 0.92f; spectrumMoving = true; }
                else b = 0.0f;
            }
    }
    haveNewAudio = false;

    const int n = jmax (1, proc.viz.numSteps.load());
    if (! idle)
    {
        shownPitch = proc.viz.pitch.load();
        const int step = proc.viz.step.load();
        const float phase = proc.viz.stepPhase.load();
        progress = jlimit (0.0f, 1.0f, ((float) step + phase) / (float) n);

        if (step != lastStep)
        {
            lastStep = step;
            stepPulse = 1.0f;
            spinVel = jmin (5.0f, spinVel + 0.35f);
        }

        const int cycle = proc.viz.cycle.load();
        if (cycle != lastCycle)
        {
            lastCycle = cycle;
            const float cycleSec = proc.viz.stepLenMs.load() * (float) n * 0.001f;
            // Flip end-over-end on slow cycles; fast ones just pulse (a glass that
            // is always mid-flip reads as noise).
            if (cycleSec > 1.2f && flipT < 0.0f)
            {
                flipT = 0.0f;
                flipDur = jmin (0.6f, cycleSec * 0.18f);
                grains.clear();
            }
            else
            {
                stepPulse = 1.0f;
            }
        }
    }
    stepPulse = jmax (0.0f, stepPulse - dt * 3.0f);

    inLevel  = jmax (proc.viz.inLevel.exchange (0.0f),  inLevel  * std::exp (-dt * 7.0f));
    outLevel = jmax (proc.viz.outLevel.exchange (0.0f), outLevel * std::exp (-dt * 7.0f));
    if (inLevel < 0.0005f) inLevel = 0.0f;
    if (outLevel < 0.0005f) outLevel = 0.0f;

    if (flipT >= 0.0f)
    {
        flipT += dt / flipDur;
        if (flipT >= 1.0f) flipT = -1.0f;
    }

    // The glass spins while there is something to show and coasts to a stop when idle.
    if (! draggingSpin)
    {
        if (idle)
        {
            spinVel *= std::exp (-dt * 3.0f);   // coast to a stop in ~2 s
            if (std::abs (spinVel) < 0.002f) spinVel = 0.0f;
        }
        else
        {
            spinVel += (0.55f - spinVel) * jmin (1.0f, dt * 0.9f);
        }
        theta += spinVel * dt;
    }

    // falling sand
    const float bottomSurface = (1.0f - jmax (0.02f, progress) * 0.85f);
    if (! idle && flipT < 0.0f && progress < 0.995f)
    {
        grainAccumulator += dt * (40.0f + 2000.0f / jmax (20.0f, proc.viz.stepLenMs.load()));
        while (grainAccumulator >= 1.0f && grains.size() < 90)
        {
            grainAccumulator -= 1.0f;
            grains.push_back ({ (rng.nextFloat() - 0.5f) * 0.05f, rng.nextFloat() * 0.02f,
                                0.2f + rng.nextFloat() * 0.3f, Robo::pitchColour (shownPitch) });
        }
    }
    for (auto& gr : grains)
    {
        gr.vy += dt * 6.0f;
        gr.y += gr.vy * dt;
        gr.x *= 0.995f;
    }
    grains.erase (std::remove_if (grains.begin(), grains.end(),
                                  [bottomSurface] (const Grain& gr) { return gr.y >= bottomSurface; }),
                  grains.end());

    const bool fine = proc.getParamPlain (ParamIDs::fine) > 0.5f;
    const bool moving = ! idle || spinVel != 0.0f || draggingSpin || flipT >= 0.0f || stepPulse > 0.0f
                     || ! grains.empty() || spectrumMoving || inLevel > 0.0f || outLevel > 0.0f || fine != lastFine;
    lastFine = fine;
    // The glass is ambient: it redraws on every other frame (15 fps), in step
    // with the scope so both land in the same presented frame.
    if (moving && (heavyFrame || fine != lastFinePainted))
    {
        lastFinePainted = fine;
        repaint();
    }
}

//==============================================================================
void HourglassDisplay::mouseDown (const MouseEvent& e)
{
    draggingSpin = true;
    lastDragX = e.position.x;
}

void HourglassDisplay::mouseDrag (const MouseEvent& e)
{
    const float dx = e.position.x - lastDragX;
    lastDragX = e.position.x;
    theta += dx * 0.02f;
    spinVel = jlimit (-12.0f, 12.0f, dx * 1.2f);
}

void HourglassDisplay::mouseUp (const MouseEvent&)
{
    draggingSpin = false;
}

void HourglassDisplay::mouseDoubleClick (const MouseEvent&)
{
    if (flipT < 0.0f) { flipT = 0.0f; flipDur = 0.7f; }
}

//==============================================================================
void HourglassDisplay::paint (Graphics& g)
{
    using namespace Robo;
    const auto bounds = getLocalBounds().toFloat();
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY() + 10.0f;
    H = (bounds.getHeight() - 150.0f) * 0.5f;
    Rm = jmin (bounds.getWidth() * 0.20f, H * 0.64f);
    const float pad = 16.0f;
    const float by = bounds.getBottom() - 52.0f;
    const float meterTop = 84.0f, meterBottom = bounds.getBottom() - 62.0f;

    // ---- static layer -----------------------------------------------------
    const bool fine = proc.getParamPlain (ParamIDs::fine) > 0.5f;
    staticLayer.draw (g, *this, getLocalBounds(), keyOf ({ bounds.getWidth(), bounds.getHeight(), (double) fine }), [&] (Graphics& sg)
    {
        sg.fillAll (bg0);
        drawPanel (sg, bounds.reduced (1.0f), 14.0f, magenta);
        panelTitle (sg, bounds, "TIME GLASS", magenta);
        sg.setFont (font (10.0f, false, 0.2f));
        sg.setColour (textDim);
        sg.drawText ("SPECTRUM  IN / OUT", bounds.withTrimmedTop (9.0f).withTrimmedRight (16.0f).withHeight (18.0f), Justification::centredRight);

        auto label = [&] (const String& t, float x, float y, Justification j)
        {
            sg.setFont (font (9.5f, true, 0.3f));
            sg.setColour (textDim);
            sg.drawText (t, Rectangle<float> (x, y, 96.0f, 12.0f), j);
        };
        label (fine ? "PITCH  CENTS" : "PITCH  ST", pad, 34.0f, Justification::centredLeft);
        label ("RATIO", bounds.getRight() - pad - 96.0f, 34.0f, Justification::centredRight);
        label ("STEP", pad, by, Justification::centredLeft);
        label ("RATE", bounds.getRight() - pad - 96.0f, by, Justification::centredRight);

        for (float x : { 7.0f, bounds.getRight() - 11.0f })
        {
            sg.setColour (bg0);
            sg.fillRoundedRectangle (Rectangle<float> (x, meterTop, 4.0f, meterBottom - meterTop).expanded (1.0f), 2.5f);
        }
        sg.setFont (font (8.5f, true, 0.2f));
        sg.setColour (textDim);
        sg.drawText ("IN",  Rectangle<float> (7.0f - 12.0f, meterBottom + 3.0f, 28.0f, 10.0f), Justification::centred);
        sg.drawText ("OUT", Rectangle<float> (bounds.getRight() - 11.0f - 12.0f, meterBottom + 3.0f, 28.0f, 10.0f), Justification::centred);
    });

    // Colours follow the displayed (rounded) pitch so cached readouts stay valid.
    const float pitchShown = fine ? std::round (shownPitch * 100.0f) * 0.01f : std::round (shownPitch * 10.0f) * 0.1f;
    const Colour pc = pitchColour (pitchShown * (fine ? RoboPitchProcessor::pitchRange : 1.0f));
    const Colour inCol = cyan;
    const float e = 0.21f + 0.03f * std::sin (time * 0.7f);

    // floor glow
    {
        ColourGradient floor (pc.withAlpha (0.18f + 0.15f * stepPulse), cx, cy + H + 14.0f,
                              pc.withAlpha (0.0f), cx + Rm * 2.0f, cy + H + 14.0f, true);
        g.setGradientFill (floor);
        g.fillEllipse (Rectangle<float> (Rm * 4.0f, Rm * 0.9f).withCentre ({ cx, cy + H + 14.0f }));
    }

    const bool flipping = flipT >= 0.0f;
    const float shownProgress = flipping ? 1.0f : progress;
    float rot = 0.0f;   // (a constant gentle sway forced a Direct2D flush every frame)
    if (flipping)
    {
        const float t = flipT;
        const float ease = t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow (-2.0f * t + 2.0f, 3.0f) * 0.5f;
        rot += MathConstants<float>::pi * ease;
    }

    {
        Graphics::ScopedSaveState save (g);
        if (rot != 0.0f)
            g.addTransform (AffineTransform::rotation (rot, cx, cy));

        const float Rp = Rm * 1.12f;
        const float plateY = H + 7.0f;

        auto pillar = [&] (float a, bool front)
        {
            const float ca = std::cos (a);
            if ((ca > 0.0f) != front) return;
            const float x = cx + Rp * 0.88f * std::sin (a);
            const float yTop = cy - plateY + Rp * 0.88f * e * ca;
            const float yBot = cy + plateY + Rp * 0.88f * e * ca;
            const float w = 5.0f + 1.5f * ca;
            const float light = 0.35f + 0.45f * (0.5f + 0.5f * ca);
            g.setColour (Robo::edgeHi.brighter (0.15f).withMultipliedBrightness (light * 1.4f).withAlpha (front ? 0.8f : 1.0f));
            g.fillRoundedRectangle (Rectangle<float> (x - w * 0.5f, yTop, w, yBot - yTop), w * 0.5f);
            if (front)
            {
                g.setColour (magenta.withAlpha (0.25f + 0.4f * stepPulse));
                g.fillRect (Rectangle<float> (x - 0.5f, yTop + 6.0f, 1.0f, yBot - yTop - 12.0f));
            }
        };

        auto plate = [&] (float y)
        {
            const float thick = 7.0f;
            Rectangle<float> face (Rp * 2.0f, Rp * 2.0f * e);
            face.setCentre (cx, cy + y);
            g.setColour (Robo::bg1);
            g.fillRect (face.getX(), face.getCentreY(), face.getWidth(), thick);
            g.fillEllipse (face.translated (0.0f, thick));
            ColourGradient top (Robo::edgeHi, face.getX(), face.getY(), Robo::panel, face.getRight(), face.getBottom(), false);
            g.setGradientFill (top);
            g.fillEllipse (face);
            g.setColour (pc.withAlpha (0.35f + 0.4f * stepPulse));
            g.drawEllipse (face, 1.2f);
        };

        for (int k = 0; k < 3; ++k) pillar (theta + MathConstants<float>::twoPi * (float) k / 3.0f, false);
        plate (plateY);

    // ---- radius table
        constexpr int NY = 48;
        std::array<float, NY + 1> ys {}, rs {};
        for (int i = 0; i <= NY; ++i)
        {
            ys[(size_t) i] = -1.0f + 2.0f * (float) i / (float) NY;
            rs[(size_t) i] = radiusAt (ys[(size_t) i]);
        }
        auto rAt = [&] (float yNorm)
        {
            const float pos = jlimit (0.0f, (float) NY, (yNorm + 1.0f) * 0.5f * (float) NY);
            const int i = jmin (NY - 1, (int) pos);
            const float t = pos - (float) i;
            return rs[(size_t) i] + (rs[(size_t) i + 1] - rs[(size_t) i]) * t;
        };

        // ---- glass tint
        {
            Path silhouette;
            silhouette.startNewSubPath (cx - rs[0], cy - H);
            for (int i = 1; i <= NY; ++i) silhouette.lineTo (cx - rs[(size_t) i], cy + ys[(size_t) i] * H);
            for (int i = NY; i >= 0; --i) silhouette.lineTo (cx + rs[(size_t) i], cy + ys[(size_t) i] * H);
            silhouette.closeSubPath();
            g.setColour (Colours::white.withAlpha (0.035f));
            g.fillPath (silhouette);
        }

    // ---- rings (back halves then front halves), one path per bulb and side
        const int ringsPerBulb = 7;
        Path backTop, backBot, frontTop, frontBot;
        float specTop = 0.0f, specBot = 0.0f;
        for (int bulb = 0; bulb < 2; ++bulb)
            for (int k = 0; k < ringsPerBulb; ++k)
            {
                const float u = (float) (k + 1) / (float) (ringsPerBulb + 1);
                const float y = bulb == 0 ? -u : u;
                const float r = rAt (y);
                (bulb == 0 ? backTop : backBot).addCentredArc (cx, cy + y * H, r, r * e, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
                (bulb == 0 ? frontTop : frontBot).addCentredArc (cx, cy + y * H, r, r * e, 0.0f, MathConstants<float>::halfPi, MathConstants<float>::pi * 1.5f, true);
                (bulb == 0 ? specTop : specBot) += specAt (bulb == 0 ? bandsIn : bandsOut, u) / (float) ringsPerBulb;
            }
        g.setColour (inCol.withAlpha (0.10f)); g.strokePath (backTop, PathStrokeType (1.0f));
        g.setColour (pc.withAlpha (0.10f));    g.strokePath (backBot, PathStrokeType (1.0f));

        // ---- meridians: back ones in one path, front ones in two brightness buckets
        const int meridians = 10;
        Path merBack, merFrontDim, merFrontBright;
        for (int k = 0; k < meridians; ++k)
        {
            const float phi = theta + MathConstants<float>::twoPi * (float) k / (float) meridians;
            const float ca = std::cos (phi), sa = std::sin (phi);
            Path& dest = ca <= 0.0f ? merBack : (ca > 0.6f ? merFrontBright : merFrontDim);
            for (int i = 0; i <= NY; ++i)
            {
                const float r = rs[(size_t) i];
                const Point<float> p (cx + r * sa, cy + ys[(size_t) i] * H + r * e * ca);
                if (i == 0) dest.startNewSubPath (p); else dest.lineTo (p);
            }
        }
        g.setColour (magenta.withAlpha (0.07f));
        g.strokePath (merBack, PathStrokeType (0.8f));

    // ---- sand
        auto sandBody = [&] (float yA, float yB, bool moundOnTop)
        {
            Path p;
            const int steps = 16;
            for (int i = 0; i <= steps; ++i)
            {
                const float y = yA + (yB - yA) * (float) i / (float) steps;
                const Point<float> pt (cx - rAt (y) * 0.9f, cy + y * H);
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            const float rb = rAt (yB) * 0.9f;
            p.addCentredArc (cx, cy + yB * H, rb, rb * e, 0.0f, MathConstants<float>::pi * 1.5f, MathConstants<float>::halfPi, false);
            for (int i = steps; i >= 0; --i)
            {
                const float y = yA + (yB - yA) * (float) i / (float) steps;
                p.lineTo (cx + rAt (y) * 0.9f, cy + y * H);
            }
            p.closeSubPath();

            ColourGradient sand (pc.brighter (0.35f).withAlpha (0.95f), cx, cy + yA * H,
                                 pc.darker (1.2f).withAlpha (0.95f), cx, cy + yB * H, false);
            g.setGradientFill (sand);
            g.fillPath (p);

            const float rs0 = rAt (yA) * 0.9f;
            Rectangle<float> surf (rs0 * 2.0f, rs0 * 2.0f * e);
            surf.setCentre (cx, cy + yA * H);
            g.setColour (pc.brighter (0.6f).withAlpha (0.9f));
            g.fillEllipse (surf);
            if (moundOnTop)
            {
                Path mound;
                const float mh = jmin (H * 0.12f, rs0 * 0.5f);
                mound.startNewSubPath (cx - rs0 * 0.55f, surf.getCentreY());
                mound.quadraticTo (cx, surf.getCentreY() - mh * 2.0f, cx + rs0 * 0.55f, surf.getCentreY());
                mound.closeSubPath();
                g.setColour (pc.brighter (0.3f));
                g.fillPath (mound);
            }
            else
            {
                g.setColour (pc.darker (0.8f).withAlpha (0.8f));
                g.fillEllipse (surf.withSizeKeepingCentre (rs0 * 0.5f, rs0 * 0.5f * e));
            }

            // twinkling grains, placed inside the body (no clip region needed)
            RectangleList<float> sparkles;
            Random sparkle (1234);
            for (int i = 0; i < 30; ++i)
            {
                const float y = yA + (yB - yA) * (0.1f + 0.85f * sparkle.nextFloat());
                const float x = cx + (sparkle.nextFloat() * 2.0f - 1.0f) * rAt (y) * 0.78f;
                const float speed = 2.0f + sparkle.nextFloat() * 4.0f;
                if (std::sin (time * speed + (float) i) > 0.35f)
                    sparkles.addWithoutMerging ({ x - 0.7f, cy + y * H - 0.7f, 1.4f, 1.4f });
            }
            g.setColour (Colours::white.withAlpha (0.35f));
            g.fillRectList (sparkles);
        };

        const float topFill = 1.0f - shownProgress, botFill = shownProgress;
        if (topFill > 0.015f) sandBody (-topFill * 0.85f, -0.02f, false);
        if (botFill > 0.015f) sandBody (1.0f - botFill * 0.85f, 0.97f, true);

        if (! flipping && topFill > 0.015f)
        {
            const float yEnd = cy + (1.0f - jmax (0.02f, botFill) * 0.85f) * H;
            g.setColour (pc.withAlpha (0.7f));
            g.fillRect (Rectangle<float> (cx - 0.8f, cy - 2.0f, 1.6f, yEnd - cy + 2.0f));
            RectangleList<float> grainRects;
            for (const auto& gr : grains)
                grainRects.addWithoutMerging ({ cx + gr.x * Rm - 0.9f, cy + gr.y * H - 0.9f, 1.8f, 1.8f });
            g.setColour (pc.brighter (0.3f));
            g.fillRectList (grainRects);
        }

    // ---- front rings & meridians
        g.setColour (inCol.withAlpha (0.18f + 0.45f * specTop)); g.strokePath (frontTop, PathStrokeType (1.1f));
        g.setColour (pc.withAlpha (0.18f + 0.45f * specBot));    g.strokePath (frontBot, PathStrokeType (1.1f));
        g.setColour (Colours::white.withAlpha (0.10f)); g.strokePath (merFrontDim, PathStrokeType (0.9f));
        g.setColour (Colours::white.withAlpha (0.20f)); g.strokePath (merFrontBright, PathStrokeType (0.9f));

    // ---- silhouette = the two spectrum curves
        {
            Path top, bot;
            const int mid = NY / 2;
            for (int side = -1; side <= 1; side += 2)
            {
                for (int i = 0; i <= mid; ++i)
                {
                    const Point<float> p (cx + (float) side * rs[(size_t) i], cy + ys[(size_t) i] * H);
                    if (i == 0) top.startNewSubPath (p); else top.lineTo (p);
                }
                for (int i = mid; i <= NY; ++i)
                {
                    const Point<float> p (cx + (float) side * rs[(size_t) i], cy + ys[(size_t) i] * H);
                    if (i == mid) bot.startNewSubPath (p); else bot.lineTo (p);
                }
            }
            glowStroke (g, top, inCol, 1.6f, 0.9f);
            glowStroke (g, bot, pc, 1.6f, 1.0f + stepPulse);

            Path streak;
            for (int i = 3; i <= NY - 3; ++i)
            {
                const Point<float> p (cx - rs[(size_t) i] * 0.62f, cy + ys[(size_t) i] * H);
                if (i == 3) streak.startNewSubPath (p); else streak.lineTo (p);
            }
            g.setColour (Colours::white.withAlpha (0.10f));
            g.strokePath (streak, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
        }

    plate (-plateY);
        for (int k = 0; k < 3; ++k) pillar (theta + MathConstants<float>::twoPi * (float) k / 3.0f, true);
    }

    // ---- bulb tags -------------------------------------------------------
    if (! flipping)
    {
        inTag.draw (g, *this, "IN", Rectangle<float> (cx + Rm * 1.42f, cy - H * 0.62f - 7.0f, 30.0f, 14.0f),
                    font (10.0f, true, 0.2f), inCol.withAlpha (0.8f), Justification::centredLeft);
        outTag.draw (g, *this, "OUT", Rectangle<float> (cx + Rm * 1.42f, cy + H * 0.55f - 7.0f, 30.0f, 14.0f),
                     font (10.0f, true, 0.2f), pc.withAlpha (0.9f), Justification::centredLeft);
    }

    // ---- readouts ----------------------------------------------------------
    const float ratio = std::exp2 (pitchShown / 12.0f);
    const int n = jmax (1, proc.viz.numSteps.load());
    const int step = proc.viz.step.load();

    pitchReadout.draw (g, *this, fine ? signedSt (pitchShown * 100.0f, 0) : signedSt (pitchShown, 1),
                       Rectangle<float> (pad, 49.0f, 90.0f, 22.0f), pc, Justification::centredLeft);
    ratioReadout.draw (g, *this, "x" + String (ratio, 2), Rectangle<float> (bounds.getRight() - pad - 96.0f, 49.0f, 96.0f, 22.0f),
                       text.withAlpha (0.85f), Justification::centredRight, 0.6f);
    stepReadout.draw (g, *this, String (step + 1).paddedLeft ('0', 2), Rectangle<float> (pad, by + 15.0f, 40.0f, 22.0f),
                      magenta, Justification::centredLeft);
    ofText.draw (g, *this, "/" + String (n), Rectangle<float> (pad + 40.0f, by + 22.0f, 40.0f, 16.0f), mono (13.0f), textDim, Justification::centredLeft);

    {
        const bool sync = proc.getParamPlain (ParamIDs::sync) > 0.5f;
        const String rate = sync ? RoboPitchProcessor::divisionNames()[(int) proc.getParamPlain (ParamIDs::division)]
                                 : String (roundToInt (proc.getParamPlain (ParamIDs::rateMs))) + " MS";
        rateText.draw (g, *this, rate, Rectangle<float> (bounds.getRight() - pad - 110.0f, by + 13.0f, 110.0f, 20.0f),
                       font (17.0f, true, 0.05f), text, Justification::centredRight);
        bpmText.draw (g, *this, String (proc.viz.bpm.load(), 1) + " BPM", Rectangle<float> (bounds.getRight() - pad - 110.0f, by + 33.0f, 110.0f, 14.0f),
                      mono (10.5f), textDim, Justification::centredRight);
    }

    // Dominant output pitch as a note name: more useful than raw Hz, and it
    // changes rarely enough to stay cached (re-shaping text every frame was ~2 ms).
    String peakText = "--";
    if (peakHz > 20.0f)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int midi = roundToInt (69.0f + 12.0f * std::log2 (peakHz / 440.0f));
        if (midi != candidateNote) { candidateNote = midi; candidateFrames = 0; }
        else if (++candidateFrames >= 4) shownNote = midi;   // must hold ~0.2 s: no flicker, no re-render storm
        if (shownNote > 0)
            peakText = String (names[shownNote % 12]) + String (shownNote / 12 - 1);
    }
    peakLabel.draw (g, *this, "PEAK " + peakText, Rectangle<float> (cx - 60.0f, bounds.getBottom() - 22.0f, 120.0f, 14.0f),
                    mono (10.5f), textDim, Justification::centred);

    // ---- level meters (tracks are in the static layer) ----------------------
    auto meter = [&] (float x, float level, Colour col)
    {
        const float db = Decibels::gainToDecibels (level, -60.0f);
        const float frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        if (frac <= 0.0f) return;
        const auto lit = Rectangle<float> (x, meterBottom - frac * (meterBottom - meterTop), 4.0f, frac * (meterBottom - meterTop));
        g.setColour (db > -3.0f ? hot : col);
        g.fillRoundedRectangle (lit, 2.0f);
    };
    meter (7.0f, inLevel, inCol);
    meter (bounds.getRight() - 11.0f, outLevel, pc);
}


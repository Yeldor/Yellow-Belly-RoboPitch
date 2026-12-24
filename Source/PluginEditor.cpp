#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

//==============================================================================
//  RoboKnob
//==============================================================================
RoboKnob::RoboKnob (RoboPitchProcessor& p, const String& paramId, const String& t, const Colour& a, const String& tip, bool bipolar)
    : title (t), accent (a)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityModeParameters (0.6, 1, 0.05, true, ModifierKeys::shiftModifier);
    Robo::setAccent (slider, accent);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setTooltip (tip);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramId, slider);
    if (auto* param = p.apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    slider.onValueChange = [this] { repaint(); };
    slider.onDragStart   = [this] { repaint(); };
    slider.onDragEnd     = [this] { repaint(); };
}

void RoboKnob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (14).withTrimmedBottom (16));
}

void RoboKnob::paint (Graphics& g)
{
    using namespace Robo;
    const bool active = slider.isMouseOverOrDragging();
    g.setFont (font (10.5f, true, 0.22f));
    g.setColour (active ? accent : textDim);
    g.drawText (title, getLocalBounds().removeFromTop (14), Justification::centred);

    g.setFont (font (12.5f, true, 0.04f));
    g.setColour (active ? text : text.withAlpha (0.8f));
    g.drawText (slider.getTextFromValue (slider.getValue()), getLocalBounds().removeFromBottom (16), Justification::centred);
}

//==============================================================================
//  RobotLogo
//==============================================================================
void RobotLogo::tick (float dt, bool idle)
{
    time += dt;
    if (! idle)
    {
        pitch += (proc.viz.pitch.load() - pitch) * jmin (1.0f, dt * 12.0f);
        const int step = proc.viz.step.load();
        if (step != lastStep) { lastStep = step; pulse = 1.0f; }
    }
    pulse = jmax (0.0f, pulse - dt * 3.0f);
    scanAmount = idle ? jmax (0.0f, scanAmount - dt * 2.0f) : jmin (1.0f, scanAmount + dt * 2.0f);

    nextBlink -= dt;
    if (nextBlink <= 0.0f) { blink = 0.0f; nextBlink = 2.5f + (float) Random::getSystemRandom().nextInt (3000) * 0.001f; }
    blink = jmin (1.0f, blink + dt * 7.0f);

    const auto sig = Robo::keyOf ({ std::round (pitch * 50.0f), std::round (pulse * 20.0f), std::round (blink * 20.0f),
                                    std::round (std::sin (time * 1.3f) * 2.0f * scanAmount * 4.0f) });
    if (sig != lastSignature) { lastSignature = sig; repaint(); }
}

void RobotLogo::paint (Graphics& g)
{
    using namespace Robo;
    if (backdrop != nullptr)
        g.drawImage (*backdrop, 0, 0, getWidth(), getHeight(), getX(), getY(), getWidth(), getHeight());
    else
        g.fillAll (bg0);
    const Colour pc = pitchColour (pitch);

    // antenna
    const Point<float> ball (27.0f, 6.0f);
    g.setColour (edgeHi);
    g.drawLine (27.0f, 8.0f, 27.0f, 14.0f, 2.0f);
    glowDot (g, ball, 2.6f + pulse * 0.8f, pc, 0.7f + pulse);

    // head
    auto head = Rectangle<float> (5.0f, 13.0f, 44.0f, 36.0f);
    ColourGradient metal (Robo::edgeHi.brighter (0.2f), head.getX(), head.getY(), Robo::bg1, head.getX(), head.getBottom(), false);
    g.setGradientFill (metal);
    g.fillRoundedRectangle (head, 9.0f);
    g.setColour (Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (head.reduced (0.5f), 9.0f, 1.0f);
    // ear bolts
    g.setColour (edgeHi);
    g.fillRoundedRectangle (Rectangle<float> (1.0f, 25.0f, 5.0f, 12.0f), 2.0f);
    g.fillRoundedRectangle (Rectangle<float> (48.0f, 25.0f, 5.0f, 12.0f), 2.0f);

    // visor
    auto visor = Rectangle<float> (10.0f, 20.0f, 34.0f, 14.0f);
    g.setColour (Robo::bg0);
    g.fillRoundedRectangle (visor, 6.0f);
    g.setColour (cyan.withAlpha (0.35f));
    g.drawRoundedRectangle (visor, 6.0f, 1.0f);

    // eyes look up/down with the pitch and scan sideways
    const float look = jlimit (-1.0f, 1.0f, pitch / 24.0f) * -3.0f;
    const float scan = std::sin (time * 1.3f) * 2.0f * scanAmount;
    const float eh = 7.0f * jmax (0.12f, blink);
    for (float ex : { 19.0f, 35.0f })
    {
        const Point<float> c (ex + scan, visor.getCentreY() + look * 0.6f);
        g.setColour (pc.withAlpha (0.25f));
        g.fillEllipse (Rectangle<float> (12.0f, eh + 5.0f).withCentre (c));
        g.setColour (pc);
        g.fillEllipse (Rectangle<float> (7.0f, eh).withCentre (c));
        g.setColour (Colours::white.withAlpha (0.8f * blink));
        g.fillEllipse (Rectangle<float> (2.0f, 2.0f).withCentre (c.translated (-1.2f, -1.2f)));
    }

    // mouth grill
    g.setColour (edgeHi.brighter (0.2f));
    for (int i = 0; i < 4; ++i)
        g.fillRoundedRectangle (Rectangle<float> (17.0f + (float) i * 5.5f, 39.0f, 3.0f, 5.0f + pulse * 2.0f * (float) ((i + lastStep) % 2)), 1.0f);

    // wordmark (static, cached)
    wordmark.draw (g, *this, Rectangle<int> (60, 0, getWidth() - 60, getHeight()), 1, [] (Graphics& wg)
    {
        const auto robo = font (31.0f, true, 0.10f);
        const float roboW = GlyphArrangement::getStringWidth (robo, "ROBO");
        wg.setFont (robo);
        wg.setColour (text);
        wg.drawText ("ROBO", Rectangle<float> (62.0f, 2.0f, roboW + 4.0f, 36.0f), Justification::centredLeft);

        ColourGradient word (cyan, 66.0f + roboW, 0.0f, magenta, 66.0f + roboW + 110.0f, 0.0f, false);
        wg.setGradientFill (word);
        wg.drawText ("PITCH", Rectangle<float> (66.0f + roboW, 2.0f, 140.0f, 36.0f), Justification::centredLeft);

        wg.setFont (font (9.5f, true, 0.38f));
        wg.setColour (textDim);
        wg.drawText ("STEP PITCH AUTOMATOR", Rectangle<float> (63.0f, 37.0f, 240.0f, 12.0f), Justification::centredLeft);
    });
}

//==============================================================================
//  Overlays
//==============================================================================
class SaveOverlay : public Component
{
public:
    SaveOverlay (RoboPitchProcessor& p) : proc (p)
    {
        nameEditor.setFont (Robo::font (18.0f, true));
        nameEditor.setJustification (Justification::centredLeft);
        nameEditor.setIndents (10, 6);
        nameEditor.onReturnKey = [this] { save(); };
        nameEditor.onEscapeKey = [this] { close(); };
        saveBtn.onClick = [this] { save(); };
        cancelBtn.onClick = [this] { close(); };
        Robo::setAccent (saveBtn, Robo::mint);
        Robo::setAccent (cancelBtn, Robo::hot);
        addAndMakeVisible (nameEditor);
        addAndMakeVisible (saveBtn);
        addAndMakeVisible (cancelBtn);
    }

    void open()
    {
        String name = proc.getPresetName();
        if (! proc.isPresetUser()) name = name + " (mine)";
        nameEditor.setText (name, false);
        nameEditor.selectAll();
        setVisible (true);
        toFront (true);
        nameEditor.grabKeyboardFocus();
    }

    void close() { setVisible (false); }

    void save()
    {
        const auto clean = File::createLegalFileName (nameEditor.getText().trim());
        if (clean.isEmpty()) return;
        const auto file = RoboPitchProcessor::getUserPresetFolder().getChildFile (clean + ".robopitch");
        status = proc.saveUserPreset (file) ? String() : "Could not write " + file.getFullPathName();
        if (status.isEmpty()) close(); else repaint();
    }

    Rectangle<float> card() const { return getLocalBounds().toFloat().withSizeKeepingCentre (440.0f, 190.0f); }

    void resized() override
    {
        const auto c = card().toNearestInt();
        nameEditor.setBounds (c.getX() + 24, c.getY() + 64, c.getWidth() - 48, 38);
        cancelBtn.setBounds (c.getRight() - 24 - 100, c.getBottom() - 52, 100, 32);
        saveBtn.setBounds (c.getRight() - 24 - 210, c.getBottom() - 52, 100, 32);
    }

    void paint (Graphics& g) override
    {
        using namespace Robo;
        g.fillAll (Colours::black.withAlpha (0.62f));
        const auto c = card();
        drawPanel (g, c, 14.0f, mint);
        g.setFont (font (15.0f, true, 0.25f));
        g.setColour (text);
        g.drawText ("SAVE PRESET", c.withTrimmedTop (18.0f).withHeight (20.0f).withTrimmedLeft (24.0f), Justification::centredLeft);
        g.setFont (font (11.0f));
        g.setColour (textDim);
        g.drawText (status.isNotEmpty() ? status : "Saved to Documents / RoboPitch / Presets (same name overwrites)",
                    c.withTrimmedTop (40.0f).withHeight (16.0f).withTrimmedLeft (24.0f), Justification::centredLeft);
    }

    void mouseDown (const MouseEvent& e) override { if (! card().contains (e.position)) close(); }

private:
    RoboPitchProcessor& proc;
    TextEditor nameEditor;
    TextButton saveBtn { "SAVE" }, cancelBtn { "CANCEL" };
    String status;
};

class AboutOverlay : public Component
{
public:
    void paint (Graphics& g) override
    {
        using namespace Robo;
        g.fillAll (Colours::black.withAlpha (0.66f));
        const auto c = getLocalBounds().toFloat().withSizeKeepingCentre (600.0f, 470.0f);
        drawPanel (g, c, 16.0f, magenta);

        auto r = c.reduced (30.0f, 24.0f);
        g.setFont (font (28.0f, true, 0.1f));
        ColourGradient word (cyan, r.getX(), 0.0f, magenta, r.getX() + 220.0f, 0.0f, false);
        g.setGradientFill (word);
        g.drawText ("ROBO PITCH", r.removeFromTop (34.0f), Justification::centredLeft);
        g.setFont (mono (12.0f));
        g.setColour (textDim);
        g.drawText ("v" RP_VERSION_STRING "   VST3 / AU / Standalone   Created by @trust2o1", r.removeFromTop (18.0f), Justification::centredLeft);
        r.removeFromTop (14.0f);

        const char* lines[] = {
            "VARIABLE WHEEL   twist the rotor to bend. Drag LO / HI on the ring to set the limits.",
            "                 Nothing (wheel or steps) ever goes past the limits. SPRING = snaps home.",
            "STEPS            draw pitches; right-click zeroes a step; SHIFT draws without snapping.",
            "PATTERN          SEQ = your drawing, UP / DOWN / PING ramp between the limits, RAND rolls.",
            "TIMING           TEMPO SYNC locks steps to the host grid; turn it off for milliseconds.",
            "GLIDE / CURVE    glide as a % of the step (or ms). CURVE: SNAP (creep, land late) ..",
            "                 NATURAL (S-curve) .. SOFT (leave fast, land gently).",
            "FINE / INTENSITY FINE zooms the wheel to +/-100 cents (limits in 1-cent steps).",
            "                 INTENSITY scales every shift and both limits.  GRAIN = shifter window.",
            "SNAP             quantise to semitones, a scale, fifths or octaves.",
            "DICE             STEPS / TIME / RANGE / ALL randomise that part. Mix and output stay put.",
            "TIME GLASS       top bulb = input spectrum, bottom = output. Sand = one pattern cycle.",
            "                 Drag it to spin, double-click to flip.  LIVE WAVE: click freezes, scroll zooms.",
        };
        g.setFont (mono (11.0f));
        for (auto* l : lines)
        {
            g.setColour (text.withAlpha (0.82f));
            g.drawText (l, r.removeFromTop (19.0f), Justification::centredLeft);
        }
        r.removeFromTop (10.0f);
        g.setFont (font (10.5f));
        g.setColour (textDim);
        g.drawFittedText ("Provided as-is, without warranty. Pitch-shifting can produce sudden loud output: test at low volume. "
                          "Latency of half the grain window is reported to the host for delay compensation.",
                          r.removeFromTop (34.0f).toNearestInt(), Justification::topLeft, 3);
        g.setColour (cyan.withAlpha (0.7f));
        g.drawText ("click anywhere to close", r, Justification::bottomRight);
    }

    void mouseDown (const MouseEvent&) override { setVisible (false); }
};

//==============================================================================
//  ThemeButton
//==============================================================================
void ThemeButton::paint (Graphics& g)
{
    using namespace Robo;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hover = isMouseOver();
    g.setColour (bg0);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (hover ? cyan.withAlpha (0.8f) : edgeHi);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    // five swatches of the current pitch palette
    const float sw = 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (Colour (pitchStops[i]));
        g.fillRect (Rectangle<float> (r.getX() + 6.0f + (float) i * (sw + 1.0f), r.getCentreY() - 3.0f, sw, 6.0f));
    }
    const auto nameArea = r.withTrimmedLeft (38.0f).withTrimmedRight (14.0f);
    const String name = themes()[(size_t) currentTheme()].name;
    g.setFont (fitFont (font (10.5f, true, 0.04f), name, nameArea.getWidth()));
    g.setColour (hover ? text : text.withAlpha (0.8f));
    g.drawText (name, nameArea, Justification::centredLeft, false);
    Path caret;
    const float cx = r.getRight() - 8.0f, cy = r.getCentreY();
    caret.startNewSubPath (cx - 3.0f, cy - 1.5f);
    caret.lineTo (cx, cy + 2.0f);
    caret.lineTo (cx + 3.0f, cy - 1.5f);
    g.setColour (cyan);
    g.strokePath (caret, PathStrokeType (1.3f));
}

void ThemeButton::mouseDown (const MouseEvent&)
{
    PopupMenu menu;
    menu.addSectionHeader ("THEME");
    const auto& list = Robo::themes();
    for (int i = 0; i < (int) list.size(); ++i)
        menu.addItem (i + 1, list[(size_t) i].name, true, i == Robo::currentTheme());
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this),
                        [] (int result) { if (result > 0) Robo::chooseTheme (result - 1); });
}

//==============================================================================
//  Content
//==============================================================================
RoboPitchEditor::Content::Content (RoboPitchProcessor& p)
    : proc ((Robo::loadSavedTheme(), p)), logo (p), presetBar (p), wheel (p), hourglass (p), scope (p), steps (p),
      stepsKnob (p, ParamIDs::steps,      "STEPS",     Robo::amber,   "Number of steps in the pattern"),
      divKnob   (p, ParamIDs::division,   "RATE",      Robo::cyan,    "Step length, locked to the host tempo"),
      msKnob    (p, ParamIDs::rateMs,     "RATE",      Robo::cyan,    "Step length in milliseconds (free time)"),
      glideKnob (p, ParamIDs::glide,      "GLIDE",     Robo::mint,    "Glide time in milliseconds"),
      glidePctKnob (p, ParamIDs::glidePct, "GLIDE",    Robo::mint,    "Glide length as a % of each step: 0 = hard snap, 50 = arrives half-way through the step"),
      curveKnob (p, ParamIDs::glideCurve, "CURVE",     Robo::mint,    "Glide shape: left = creeps then SNAPS in late, centre = NATURAL S-curve, right = leaves fast, lands SOFT", true),
      grainKnob (p, ParamIDs::grain,      "GRAIN",     Robo::magenta, "Shifter window. Small = tight and robotic, large = smooth"),
      mixKnob   (p, ParamIDs::mix,        "MIX",       Robo::cyan,    "Dry / wet (phase-aligned)"),
      outKnob   (p, ParamIDs::output,     "OUTPUT",    Robo::amber,   "Output level", true),
      intensityKnob (p, ParamIDs::intensity, "INTENSITY", Robo::hot,  "Master depth: scales every shift and both limits. Keeps a preset's shape, moves less.")
{
    setOpaque (true);

    for (auto* c : std::initializer_list<Component*> { &logo, &presetBar, &diceSteps, &diceTime, &diceRange, &diceAll,
                                                       &wheel, &hourglass, &scope, &steps, &autoButton, &syncButton, &glideSyncButton,
                                                       &stepsKnob, &divKnob, &msKnob, &glideKnob, &glidePctKnob, &curveKnob,
                                                       &grainKnob, &mixKnob, &outKnob, &intensityKnob, &snapBox, &themeButton })
        addAndMakeVisible (c);
    themeButton.setBufferedToImage (true);
    seenThemeVersion = Robo::themeVersion.load();

    // Everything except the little animated logo renders into its own cached
    // image: when a host invalidates the whole window (FL does, constantly),
    // a redraw is then just a handful of image copies instead of hundreds of
    // vector draws.
    for (auto* c : std::initializer_list<Component*> { &presetBar, &diceSteps, &diceTime, &diceRange, &diceAll,
                                                       &autoButton, &syncButton, &glideSyncButton,
                                                       &stepsKnob, &divKnob, &msKnob, &glideKnob, &glidePctKnob, &curveKnob,
                                                       &grainKnob, &mixKnob, &outKnob, &intensityKnob, &snapBox,
                                                       &wheel, &hourglass, &scope, &steps })
        c->setBufferedToImage (true);

    autoAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::autoOn, autoButton);
    syncAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::sync, syncButton);
    glideSyncAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::glideSync, glideSyncButton);
    Robo::setAccent (autoButton, Robo::amber);
    Robo::setAccent (syncButton, Robo::cyan);
    Robo::setAccent (glideSyncButton, Robo::mint);
    autoButton.setTooltip ("Run the step automation. Off = the wheel alone drives the pitch");
    syncButton.setTooltip ("Lock steps to the host tempo grid (off = milliseconds)");
    glideSyncButton.setTooltip ("Glide length follows the step length (% of step) instead of milliseconds");

    snapBox.addItemList (RoboPitchProcessor::snapNames(), 1);
    snapBox.setTooltip ("Quantise the pitch: semitones, a scale, fifths or octaves. Steps aside automatically "
                        "when the range is too small to hold two notes (precision ranges).");
    snapAttach = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::snap, snapBox);

    diceSteps.setTooltip ("Randomise the step pitches (within the limits and snap)");
    diceTime.setTooltip  ("Randomise step count, rate and glide");
    diceRange.setTooltip ("Randomise the low / high limits");
    diceAll.setTooltip   ("Randomise everything except mix, output and intensity");
    diceSteps.onClick = [this] { proc.randomizeSteps(); };
    diceTime.onClick  = [this] { proc.randomizeTiming(); };
    diceRange.onClick = [this] { proc.randomizeRange(); };
    diceAll.onClick   = [this] { proc.randomizeAll(); };

    saveOverlay = std::make_unique<SaveOverlay> (p);
    aboutOverlay = std::make_unique<AboutOverlay>();
    addChildComponent (*saveOverlay);
    addChildComponent (*aboutOverlay);
    presetBar.onSaveRequested = [this] { saveOverlay->open(); };
    logo.onClick = [this] { aboutOverlay->setVisible (true); aboutOverlay->toFront (false); };

    updateSwappedKnobs();

    setSize (RoboPitchEditor::baseW, RoboPitchEditor::baseH);
    buildBackground();
    logo.backdrop = &background;
}

RoboPitchEditor::Content::~Content() = default;

void RoboPitchEditor::Content::updateSwappedKnobs()
{
    lastSync = proc.getParamPlain (ParamIDs::sync) > 0.5f;
    divKnob.setVisible (lastSync);
    msKnob.setVisible (! lastSync);
    lastGlideSync = proc.getParamPlain (ParamIDs::glideSync) > 0.5f;
    glidePctKnob.setVisible (lastGlideSync);
    glideKnob.setVisible (! lastGlideSync);
}

void RoboPitchEditor::Content::resized()
{
    logo.setBounds (18, 6, 320, 52);
    presetBar.setBounds (348, 12, 394, 42);
    diceSteps.setBounds (756, 14, 84, 38);
    diceTime.setBounds  (844, 14, 84, 38);
    diceRange.setBounds (932, 14, 84, 38);
    diceAll.setBounds   (1020, 14, 86, 38);

    wheel.setBounds     (14, 70, 360, 360);
    hourglass.setBounds (382, 70, 356, 360);
    scope.setBounds     (746, 70, 360, 360);
    steps.setBounds     (14, 438, 1092, 134);

    // control deck: y 580 .. 692
    autoButton.setBounds      (26, 590, 124, 28);
    syncButton.setBounds      (26, 622, 124, 28);
    glideSyncButton.setBounds (26, 654, 124, 28);
    const int ky = 584, kw = 82, kh = 104;
    stepsKnob.setBounds    (162, ky, kw, kh);
    divKnob.setBounds      (244, ky, kw, kh);
    msKnob.setBounds       (244, ky, kw, kh);
    glideKnob.setBounds    (326, ky, kw, kh);
    glidePctKnob.setBounds (326, ky, kw, kh);
    curveKnob.setBounds    (408, ky, kw, kh);
    snapBox.setBounds      (502, 634, 104, 30);
    grainKnob.setBounds    (616, ky, kw, kh);
    mixKnob.setBounds      (698, ky, kw, kh);
    outKnob.setBounds      (780, ky, kw, kh);
    intensityKnob.setBounds (872, ky, 100, kh);
    themeButton.setBounds (988, 656, 110, 22);

    saveOverlay->setBounds (getLocalBounds());
    aboutOverlay->setBounds (getLocalBounds());
}

void RoboPitchEditor::Content::buildBackground()
{
    using namespace Robo;
    background = Image (Image::ARGB, RoboPitchEditor::baseW, RoboPitchEditor::baseH, true);
    Graphics g (background);
    const auto b = background.getBounds().toFloat();

    ColourGradient base (Robo::panelHi, b.getCentreX(), b.getY() - 120.0f, bg0, b.getCentreX(), b.getBottom() + 200.0f, true);
    g.setGradientFill (base);
    g.fillAll();

    // dot matrix texture
    for (int y = 4; y < RoboPitchEditor::baseH; y += 12)
        for (int x = 4 + ((y / 12) % 2) * 6; x < RoboPitchEditor::baseW; x += 12)
        {
            g.setColour (Colours::white.withAlpha (0.022f));
            g.fillRect ((float) x, (float) y, 1.2f, 1.2f);
        }

    // circuit traces
    Random r (77);
    g.setColour (cyan.withAlpha (0.035f));
    for (int i = 0; i < 26; ++i)
    {
        Path trace;
        float x = r.nextFloat() * b.getWidth(), y = r.nextFloat() * b.getHeight();
        trace.startNewSubPath (x, y);
        for (int k = 0; k < 4; ++k)
        {
            if (k % 2 == 0) x += (r.nextFloat() - 0.5f) * 260.0f; else y += (r.nextFloat() - 0.5f) * 160.0f;
            trace.lineTo (x, y);
        }
        g.strokePath (trace, PathStrokeType (1.0f));
        g.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }

    // vignette
    ColourGradient vig (Colours::transparentBlack, b.getCentreX(), b.getCentreY(), Colours::black.withAlpha (0.55f), 0.0f, 0.0f, true);
    g.setGradientFill (vig);
    g.fillAll();
}

void RoboPitchEditor::Content::paint (Graphics& g)
{
    using namespace Robo;

    // Everything static (backdrop, hairline, deck, separators, labels) is one cached layer.
    chrome.draw (g, *this, getLocalBounds(), 1, [this] (Graphics& cg)
    {
        cg.drawImageAt (background, 0, 0);

        ColourGradient hair (cyan.withAlpha (0.0f), 0.0f, 62.0f, magenta.withAlpha (0.0f), (float) getWidth(), 62.0f, false);
        hair.addColour (0.3, cyan.withAlpha (0.55f));
        hair.addColour (0.7, magenta.withAlpha (0.55f));
        cg.setGradientFill (hair);
        cg.fillRect (0.0f, 62.0f, (float) getWidth(), 1.0f);

        drawPanel (cg, Rectangle<float> (14.0f, 580.0f, 1092.0f, 112.0f), 14.0f, cyan);

        cg.setFont (font (10.5f, true, 0.22f));
        cg.setColour (textDim);
        cg.drawText ("SNAP", Rectangle<float> (502.0f, 610.0f, 104.0f, 14.0f), Justification::centred);

        cg.setColour (edge);
        for (float x : { 156.0f, 496.0f, 611.0f, 867.0f, 979.0f })
            cg.fillRect (x, 600.0f, 1.0f, 74.0f);
    });

    // status (only re-rendered when the text changes)
    const auto st = Rectangle<float> (988.0f, 598.0f, 110.0f, 80.0f);
    statusTitle.draw (g, *this, idle ? "IDLE" : "LIVE", st.withHeight (14.0f).withTrimmedLeft (14.0f),
                      font (10.0f, true, 0.25f), idle ? textDim : mint, Justification::centredLeft);
    glowDot (g, { st.getX() + 4.0f, st.getY() + 7.0f }, 2.6f, idle ? textFaint : mint, idle ? 0.2f : 0.9f);
    StringArray lines;
    lines.addLines (statusText);
    for (int i = 0; i < jmin (2, lines.size()); ++i)
        statusLines[(size_t) i].draw (g, *this, lines[i], st.withTrimmedTop (20.0f + 15.0f * (float) i).withHeight (15.0f),
                                      mono (10.5f), text.withAlpha (0.8f), Justification::centredLeft);
}

void RoboPitchEditor::Content::applyThemeChange()
{
    seenThemeVersion = Robo::themeVersion.load();
    if (auto* robo = dynamic_cast<RoboLookAndFeel*> (&getLookAndFeel()))
        robo->refreshColours();
    buildBackground();
    // buffered children only re-render when they themselves are repainted
    std::function<void (Component&)> repaintAll = [&] (Component& c)
    {
        c.repaint();
        for (auto* child : c.getChildren()) repaintAll (*child);
    };
    repaintAll (*this);
    if (auto* top = getParentComponent()) top->repaint();
}

void RoboPitchEditor::Content::tick (float dt)
{
    if (Robo::themeVersion.load() != seenThemeVersion)
        applyThemeChange();

    // Idle = host stopped and no input for a moment, or the host stopped
    // calling us altogether. The visuals then go still and cost nothing.
    const auto blocks = proc.viz.blockCounter.load();
    if (blocks != lastBlockCounter) { lastBlockCounter = blocks; noAudioFor = 0.0f; }
    else noAudioFor += dt;
    const bool nowIdle = noAudioFor > 0.5f || (! proc.viz.playing.load() && proc.viz.quietSeconds.load() > 1.5f);

    logo.tick (dt, nowIdle);
    presetBar.tick (dt);
    diceSteps.tick (dt); diceTime.tick (dt); diceRange.tick (dt); diceAll.tick (dt);
    wheel.tick (dt, nowIdle);
    const bool heavyFrame = (++frameCounter & 1) == 0;   // glass + scope at 15 fps, together
    hourglass.tick (dt, nowIdle, heavyFrame);
    scope.tick (dt, nowIdle, heavyFrame);
    steps.tick (dt, nowIdle);

    if ((proc.getParamPlain (ParamIDs::sync) > 0.5f) != lastSync
        || (proc.getParamPlain (ParamIDs::glideSync) > 0.5f) != lastGlideSync)
        updateSwappedKnobs();

    statusTimer -= dt;
    if (statusTimer <= 0.0f || nowIdle != idle)
    {
        statusTimer = 0.25f;
        const float latencyMs = (float) proc.viz.latency.load() / jmax (1.0f, proc.viz.sampleRate.load()) * 1000.0f;
        String s;
        s << String (proc.viz.bpm.load(), 1) << " BPM " << (proc.viz.playing.load() ? "PLAY" : "STOP") << "\n";
        s << "PDC " << String (latencyMs, 1) << " ms";
        if (s != statusText || nowIdle != idle)
        {
            statusText = s;
            idle = nowIdle;
            repaint (980, 592, 124, 94);
        }
    }
}

//==============================================================================
//  Editor
//==============================================================================
RoboPitchEditor::RoboPitchEditor (RoboPitchProcessor& p)
    : AudioProcessorEditor (p), proc (p), content (p),
      vblank (this, [this] (double ts) { tick (ts); })
{
    // Read the remembered size FIRST: setResizeLimits() below snaps the still
    // empty editor to the minimum size, and resized() would record that.
    const int savedW = proc.editorWidth.load();

    setOpaque (true);
    setLookAndFeel (&laf);
    addAndMakeVisible (content);
    addAndMakeVisible (brand);

    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.6), (int) (fullH * 0.6), (int) (baseW * 1.8), (int) (fullH * 1.8));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseW / (double) fullH);

    const int w = savedW > 0 ? jlimit ((int) (baseW * 0.6), (int) (baseW * 1.8), savedW) : baseW;
    setSize (w, roundToInt ((double) w * fullH / baseW));
    sizeIsUserChoice = true;
    proc.editorOpen.store (true);
}

RoboPitchEditor::~RoboPitchEditor()
{
    proc.editorOpen.store (false);
    setLookAndFeel (nullptr);
}

void RoboPitchEditor::paint (Graphics& g)
{
    g.fillAll (Robo::bg0);
}

void RoboPitchEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseW;
    content.setTransform (AffineTransform::scale (scale));
    content.setBounds (0, 0, baseW, baseH);
    brand.setTransform (AffineTransform::scale (scale));
    brand.setBounds (0, baseH, baseW, brandkit::BrandBar::height);
    if (sizeIsUserChoice)
        proc.editorWidth.store (getWidth());
}

void RoboPitchEditor::tick (double ts)
{
    // 30 fps cap. On top of that every panel only repaints when what it shows
    // has actually changed, and everything goes still when idle.
    constexpr double fps = 30.0;
    if (lastTick > 0.0 && ts - lastTick < 1.0 / (fps + 1.0))
        return;
    const float dt = lastTick > 0.0 ? (float) jlimit (0.0, 0.1, ts - lastTick) : 1.0f / 30.0f;
    lastTick = ts;
    content.tick (dt);
}

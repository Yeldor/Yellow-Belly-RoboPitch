#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

//==============================================================================
const StringArray& RoboPitchProcessor::divisionNames()
{
    static const StringArray names { "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8",
                                     "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/2D", "1 BAR", "2 BARS", "4 BARS" };
    return names;
}

double RoboPitchProcessor::divisionBeats (int index)
{
    static const double beats[] { 1.0 / 16.0, 1.0 / 12.0, 1.0 / 8.0, 1.0 / 6.0, 1.0 / 4.0, 3.0 / 8.0, 1.0 / 3.0, 1.0 / 2.0,
                                  3.0 / 4.0, 2.0 / 3.0, 1.0, 1.5, 2.0, 3.0, 4.0, 8.0, 16.0 };
    return beats[jlimit (0, (int) std::size (beats) - 1, index)];
}

const StringArray& RoboPitchProcessor::modeNames()
{
    static const StringArray names { "SEQ", "UP", "DOWN", "PING", "RAND" };
    return names;
}

const StringArray& RoboPitchProcessor::snapNames()
{
    static const StringArray names { "FREE", "SEMI", "MAJOR", "MINOR", "PENTA", "OCT+5", "OCTAVE" };
    return names;
}

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout RoboPitchProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto stText = [] (float v, int) { return (v > 0.004f ? "+" : "") + String (v, 2) + " st"; };
    auto stLim  = [] (float v, int)
    {
        const bool whole = std::abs (v - std::round (v)) < 0.005f;
        return (v > 0.004f ? "+" : "") + (whole ? String (roundToInt (v)) : String (v, 2)) + " st";
    };
    auto msText = [] (float v, int) { return v < 1000.0f ? String (v, v < 100.0f ? 1 : 0) + " ms" : String (v / 1000.0f, 2) + " s"; };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::wheel, 1 }, "Wheel",
        NormalisableRange<float> (-pitchRange, pitchRange, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction (stText)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::low, 1 }, "Low Limit",
        NormalisableRange<float> (-pitchRange, pitchRange, 0.01f), -12.0f,
        AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction (stLim)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::high, 1 }, "High Limit",
        NormalisableRange<float> (-pitchRange, pitchRange, 0.01f), 12.0f,
        AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction (stLim)));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::autoOn, 1 }, "Automation", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::mode, 1 }, "Pattern", modeNames(), 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::steps, 1 }, "Steps", 1, maxSteps, 8));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::sync, 1 }, "Tempo Sync", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::division, 1 }, "Step Length", divisionNames(), 7));

    NormalisableRange<float> rateRange (10.0f, 4000.0f, 0.1f);
    rateRange.setSkewForCentre (250.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::rateMs, 1 }, "Step Time",
        rateRange, 250.0f, AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));

    NormalisableRange<float> glideRange (0.0f, 2000.0f, 0.1f);
    glideRange.setSkewForCentre (120.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::glide, 1 }, "Glide",
        glideRange, 30.0f, AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::snap, 1 }, "Snap", snapNames(), 1));

    NormalisableRange<float> grainRange (15.0f, 200.0f, 0.1f);
    grainRange.setSkewForCentre (60.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::grain, 1 }, "Grain",
        grainRange, 60.0f, AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::output, 1 }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0.04f ? "+" : "") + String (v, 1) + " dB"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::spring, 1 }, "Wheel Spring", false));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::glideSync, 1 }, "Glide % of Step", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::glidePct, 1 }, "Glide Length",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + "% STEP"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::glideCurve, 1 }, "Glide Curve",
        NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int)
        {
            if (v < -0.5f) return String (roundToInt (-v)) + "% SNAP";
            if (v >  0.5f) return String (roundToInt (v)) + "% SOFT";
            return String ("NATURAL");
        })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::fine, 1 }, "Fine (cents) View", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::intensity, 1 }, "Intensity",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));

    for (int i = 0; i < maxSteps; ++i)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::step (i), 1 }, "Step " + String (i + 1),
            NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 0.5f));

    return layout;
}

//==============================================================================
RoboPitchProcessor::RoboPitchProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RoboPitch", createLayout())
{
    pWheel    = apvts.getRawParameterValue (ParamIDs::wheel);
    pLow      = apvts.getRawParameterValue (ParamIDs::low);
    pHigh     = apvts.getRawParameterValue (ParamIDs::high);
    pAuto     = apvts.getRawParameterValue (ParamIDs::autoOn);
    pMode     = apvts.getRawParameterValue (ParamIDs::mode);
    pSteps    = apvts.getRawParameterValue (ParamIDs::steps);
    pSync     = apvts.getRawParameterValue (ParamIDs::sync);
    pDivision = apvts.getRawParameterValue (ParamIDs::division);
    pRateMs   = apvts.getRawParameterValue (ParamIDs::rateMs);
    pGlide    = apvts.getRawParameterValue (ParamIDs::glide);
    pSnap     = apvts.getRawParameterValue (ParamIDs::snap);
    pGrain    = apvts.getRawParameterValue (ParamIDs::grain);
    pMix      = apvts.getRawParameterValue (ParamIDs::mix);
    pOutput   = apvts.getRawParameterValue (ParamIDs::output);
    pGlideSync  = apvts.getRawParameterValue (ParamIDs::glideSync);
    pGlidePct   = apvts.getRawParameterValue (ParamIDs::glidePct);
    pGlideCurve = apvts.getRawParameterValue (ParamIDs::glideCurve);
    pIntensity  = apvts.getRawParameterValue (ParamIDs::intensity);
    for (int i = 0; i < maxSteps; ++i)
        pStep[(size_t) i] = apvts.getRawParameterValue (ParamIDs::step (i));

    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p))
            apvts.addParameterListener (withId->paramID, this);

    scopeData.resize ((size_t) scopeFifo.getTotalSize());
    specIn.resize ((size_t) specFifoSize);
    specOut.resize ((size_t) specFifoSize);

    for (auto& r : viz.randomNorm) r.store (0.5f);
    randomNormAudio.fill (0.5f);
}

RoboPitchProcessor::~RoboPitchProcessor()
{
    cancelPendingUpdate();
    stopTimer();
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p))
            apvts.removeParameterListener (withId->paramID, this);
}

bool RoboPitchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

//==============================================================================
void RoboPitchProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int chans = jmax (1, getTotalNumOutputChannels());
    shifter.prepare (sr, chans);
    shifter.setWindowMs (pGrain->load());
    dryBuffer.setSize (chans, jmax (1, samplesPerBlock), false, true, false);
    ratioBuffer.assign ((size_t) jmax (1, samplesPerBlock), 1.0f);

    posSteps = 0.0;
    lastStepAbs = std::numeric_limits<int64>::min();
    wasPlaying = false;
    currentSemis = 0.0f;
    transFrom = transTo = 0.0f;
    transPos = transLen = 0.0;
    lastRatioSemis = 0.0f; lastRatio = 1.0f;
    quietSamples = 0;
    wheelSmoothed = pWheel->load();
    mixSmoothed = pMix->load() * 0.01f;
    gainSmoothed = Decibels::decibelsToGain (pOutput->load());

    scopeSamplesPerColumn = jmax (32, roundToInt (sr / 200.0));
    scopeCountdown = scopeSamplesPerColumn;
    scopeMin = scopeMax = 0.0f;

    viz.sampleRate.store ((float) sr);
    const int latency = shifter.getLatencyFor (pGrain->load());
    viz.latency.store (latency);
    setLatencySamples (latency);
}

//==============================================================================
float RoboPitchProcessor::stepNormFor (int idx, int n, int mode) const
{
    switch (mode)
    {
        case RoboPresets::UP:   return n > 1 ? (float) idx / (float) (n - 1) : 1.0f;
        case RoboPresets::DOWN: return n > 1 ? 1.0f - (float) idx / (float) (n - 1) : 0.0f;
        case RoboPresets::PING:
        {
            if (n < 2) return 0.5f;
            const float t = (float) idx / (float) n;
            return 1.0f - std::abs (2.0f * t - 1.0f);
        }
        case RoboPresets::RAND: return randomNormAudio[(size_t) idx];
        default:                return pStep[(size_t) idx]->load();
    }
}

float RoboPitchProcessor::limitAndSnap (float semis, float lo, float hi, int snapMode)
{
    const float clamped = jlimit (lo, hi, semis);
    if (snapMode == RoboPresets::FREE)
        return clamped;

    static constexpr bool major[12]  { 1,0,1,0,1,1,0,1,0,1,0,1 };
    static constexpr bool minor[12]  { 1,0,1,1,0,1,0,1,1,0,1,0 };
    static constexpr bool penta[12]  { 1,0,0,1,0,1,0,1,0,0,1,0 };
    static constexpr bool oct5[12]   { 1,0,0,0,0,0,0,1,0,0,0,0 };
    static constexpr bool octave[12] { 1,0,0,0,0,0,0,0,0,0,0,0 };

    const bool* set = nullptr;
    switch (snapMode)
    {
        case RoboPresets::MAJOR:  set = major;  break;
        case RoboPresets::MINOR:  set = minor;  break;
        case RoboPresets::PENTA:  set = penta;  break;
        case RoboPresets::OCT5:   set = oct5;   break;
        case RoboPresets::OCTAVE: set = octave; break;
        default: break;
    }

    if (set == nullptr)   // SEMI
    {
        const float r = std::round (clamped);
        if (r >= lo - 0.001f && r <= hi + 0.001f) return r;
        return clamped;
    }

    float best = clamped, bestDist = 1.0e9f;
    const int start = (int) std::floor (clamped) - 12, end = (int) std::ceil (clamped) + 12;
    for (int k = start; k <= end; ++k)
    {
        if ((float) k < lo - 0.001f || (float) k > hi + 0.001f) continue;
        if (! set[((k % 12) + 12) % 12]) continue;
        const float d = std::abs ((float) k - clamped);
        if (d < bestDist) { bestDist = d; best = (float) k; }
    }
    return best;
}

int RoboPitchProcessor::effectiveSnap (float lo, float hi, int snapMode)
{
    if (snapMode == RoboPresets::FREE) return snapMode;
    int members = 0;
    for (int k = (int) std::ceil (lo - 0.001f); k <= (int) std::floor (hi + 0.001f) && members < 2; ++k)
        if (limitAndSnap ((float) k, lo, hi, snapMode) == (float) k)
            ++members;
    return members >= 2 ? snapMode : (int) RoboPresets::FREE;
}

float RoboPitchProcessor::glideShape (float t, float curve)
{
    t = jlimit (0.0f, 1.0f, t);
    const float s = t * t * (3.0f - 2.0f * t);                       // natural S-curve
    if (curve < 0.0f)
    {
        const float e = t * t * t * t;                               // slow build, snaps in late
        return s + (e - s) * -curve;
    }
    const float u = 1.0f - t;
    const float e = 1.0f - u * u * u * u;                            // fast leave, soft landing
    return s + (e - s) * curve;
}

//==============================================================================
void RoboPitchProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);
    if (n <= 0) return;

    // Hosts may exceed the announced block size - grow rather than overrun.
    if ((int) ratioBuffer.size() < n)          ratioBuffer.resize ((size_t) n, 1.0f);
    if (dryBuffer.getNumSamples() < n || dryBuffer.getNumChannels() < numOut)
        dryBuffer.setSize (jmax (1, numOut), n, false, true, true);

    const int chans = jmin (numOut, buffer.getNumChannels());

    // ---- host transport --------------------------------------------------
    double bpm = 120.0;
    bool playing = false;
    Optional<double> ppq;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            ppq = pos->getPpqPosition();
        }
    bpm = jlimit (20.0, 999.0, bpm);

    // ---- parameters ------------------------------------------------------
    const float loRaw = pLow->load(), hiRaw = pHigh->load();
    const float lo = jmin (loRaw, hiRaw), hi = jmax (loRaw, hiRaw);
    const bool autoOn = pAuto->load() > 0.5f;
    const int mode = jlimit (0, 4, (int) pMode->load());
    const int N = jlimit (1, maxSteps, (int) std::round (pSteps->load()));
    const bool sync = pSync->load() > 0.5f;
    const double divBeats = divisionBeats ((int) pDivision->load());
    double stepSamples = sync ? (60.0 / bpm) * divBeats * sr
                              : (double) pRateMs->load() * 0.001 * sr;
    stepSamples = jmax (16.0, stepSamples);
    const double stepInc = 1.0 / stepSamples;

    // INTENSITY scales every shift AND both limits, so a preset keeps its
    // shape but moves less.
    const float depth = jlimit (0.0f, 1.0f, pIntensity->load() * 0.01f);
    const float effLo = lo * depth, effHi = hi * depth;

    // Glide: a shaped move from the current pitch to each new target, lasting
    // either a % of the step (tempo-relative) or a fixed time in ms.
    const bool glideIsPct = pGlideSync->load() > 0.5f;
    const double glideLen = glideIsPct ? (double) pGlidePct->load() * 0.01 * stepSamples
                                       : (double) pGlide->load() * 0.001 * sr;
    const float curve = jlimit (-1.0f, 1.0f, pGlideCurve->load() * 0.01f);
    // A jump starts a new glide; smaller continuous moves (a turning wheel)
    // are followed directly. Scaled to the range so cent-sized steps glide too.
    const float jumpThreshold = jlimit (0.002f, 0.1f, 0.02f * (effHi - effLo));

    const int snapMode = effectiveSnap (effLo, effHi, jlimit (0, 6, (int) pSnap->load()));
    const float wheelTarget = pWheel->load();
    const float wheelCoef = (float) (1.0 - std::exp (-1.0 / (0.012 * sr)));

    // Lock the grid to the host's bar position when synced and playing;
    // otherwise free-run (and restart when the transport starts).
    if (sync && playing && ppq.hasValue())
        posSteps = *ppq / divBeats;
    else if (playing && ! wasPlaying)
        posSteps = 0.0;
    wasPlaying = playing;

    shifter.setWindowMs (pGrain->load());

    // ---- input level -----------------------------------------------------
    float inPeak = 0.0f;
    for (int ch = 0; ch < chans; ++ch)
        inPeak = jmax (inPeak, buffer.getMagnitude (ch, 0, n));
    quietSamples = inPeak > 0.0003f ? 0 : quietSamples + n;   // -70 dB
    viz.quietSeconds.store ((float) ((double) quietSamples / sr));

    // ---- spectrum: input side (written together with output below) -------
    // Nobody looking -> don't bother feeding the visualisers.
    const bool feedUi = editorOpen.load (std::memory_order_relaxed);
    int s1 = 0, z1 = 0, s2 = 0, z2 = 0;
    if (feedUi)
        specFifo.prepareToWrite (n, s1, z1, s2, z2);
    const float chanScale = 1.0f / (float) jmax (1, chans);
    auto writeMono = [&] (std::vector<float>& dest, const AudioBuffer<float>& src)
    {
        for (int i = 0; i < z1; ++i)
        {
            float m = 0.0f;
            for (int ch = 0; ch < chans; ++ch) m += src.getSample (ch, i);
            dest[(size_t) (s1 + i)] = m * chanScale;
        }
        for (int i = 0; i < z2; ++i)
        {
            float m = 0.0f;
            for (int ch = 0; ch < chans; ++ch) m += src.getSample (ch, z1 + i);
            dest[(size_t) (s2 + i)] = m * chanScale;
        }
    };
    writeMono (specIn, buffer);

    // ---- automation: one pitch ratio per sample ---------------------------
    int idx = (int) ((((int64) std::floor (posSteps)) % N + N) % N);
    float target = currentSemis;
    float cacheRaw = 1.0e9f, cacheOut = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const auto stepAbs = (int64) std::floor (posSteps);
        if (stepAbs != lastStepAbs)
        {
            lastStepAbs = stepAbs;
            idx = (int) ((stepAbs % N + N) % N);
            if (mode == RoboPresets::RAND)
            {
                const float r = audioRandom.nextFloat();
                randomNormAudio[(size_t) idx] = r;
                viz.randomNorm[(size_t) idx].store (r);
            }
        }
        else if (idx >= N)
        {
            idx = (int) ((stepAbs % N + N) % N);
        }

        wheelSmoothed += (wheelTarget - wheelSmoothed) * wheelCoef;
        float raw = wheelSmoothed;
        if (autoOn)
            raw += lo + stepNormFor (idx, N, mode) * (hi - lo);
        raw *= depth;

        if (raw != cacheRaw)
        {
            cacheRaw = raw;
            cacheOut = limitAndSnap (raw, effLo, effHi, snapMode);
        }
        target = cacheOut;

        if (std::abs (target - transTo) > jumpThreshold)
        {
            transFrom = currentSemis;      // start from wherever we are now
            transTo = target;
            transPos = 0.0;
            transLen = glideLen;
        }
        else if (target != transTo)
        {
            const float d = target - transTo;   // continuous drift: carry the whole glide along
            transFrom += d;
            transTo += d;
        }

        if (transPos >= transLen)
        {
            currentSemis = transTo;
        }
        else
        {
            currentSemis = transFrom + (transTo - transFrom) * glideShape ((float) (transPos / transLen), curve);
            transPos += 1.0;
        }

        if (currentSemis != lastRatioSemis)
        {
            lastRatioSemis = currentSemis;
            lastRatio = std::exp2 (currentSemis * (1.0f / 12.0f));
        }
        ratioBuffer[(size_t) i] = lastRatio;
        posSteps += stepInc;
    }

    // ---- pitch shift -----------------------------------------------------
    const float mixTarget = pMix->load() * 0.01f;
    const bool needDry = mixTarget < 0.9999f || mixSmoothed < 0.9999f;
    shifter.process (buffer.getArrayOfWritePointers(), dryBuffer.getArrayOfWritePointers(),
                     chans, n, ratioBuffer.data(), needDry);

    // ---- mix + output + scope -------------------------------------------
    const float gainTarget = Decibels::decibelsToGain (pOutput->load());
    const float smoothCoef = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));
    float outPeak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        mixSmoothed  += (mixTarget  - mixSmoothed)  * smoothCoef;
        gainSmoothed += (gainTarget - gainSmoothed) * smoothCoef;

        float mono = 0.0f;
        for (int ch = 0; ch < chans; ++ch)
        {
            const float wet = buffer.getSample (ch, i);
            const float dry = dryBuffer.getSample (ch, i);
            const float out = (dry + (wet - dry) * mixSmoothed) * gainSmoothed;
            buffer.setSample (ch, i, out);
            mono += out;
        }
        mono *= chanScale;
        outPeak = jmax (outPeak, std::abs (mono));

        scopeMin = jmin (scopeMin, mono);
        scopeMax = jmax (scopeMax, mono);
        if (--scopeCountdown <= 0 && feedUi)
        {
            scopeCountdown = scopeSamplesPerColumn;
            int a1, b1, a2, b2;
            scopeFifo.prepareToWrite (1, a1, b1, a2, b2);
            if (b1 > 0)
            {
                scopeData[(size_t) a1] = { scopeMin, scopeMax, 12.0f * std::log2 (ratioBuffer[(size_t) i]) };
                scopeFifo.finishedWrite (1);
            }
            scopeMin = scopeMax = 0.0f;
        }
    }

    if (feedUi)
    {
        writeMono (specOut, buffer);
        specFifo.finishedWrite (z1 + z2);
    }

    // ---- publish state for the UI -----------------------------------------
    const auto stepAbsNow = (int64) std::floor (posSteps);
    viz.pitch.store (currentSemis);
    viz.target.store (target);
    viz.step.store ((int) ((stepAbsNow % N + N) % N));
    viz.numSteps.store (N);
    viz.cycle.store ((int) (stepAbsNow >= 0 ? stepAbsNow / N : (stepAbsNow - N + 1) / N));
    viz.stepPhase.store ((float) (posSteps - std::floor (posSteps)));
    viz.stepLenMs.store ((float) (stepSamples / sr * 1000.0));
    viz.playing.store (playing);
    viz.bpm.store ((float) bpm);
    viz.depth.store (depth);
    viz.blockCounter.fetch_add (1, std::memory_order_relaxed);

    auto bumpMax = [] (std::atomic<float>& a, float v)
    {
        float cur = a.load();
        while (v > cur && ! a.compare_exchange_weak (cur, v)) {}
    };
    bumpMax (viz.inLevel, inPeak);
    bumpMax (viz.outLevel, outPeak);
}

//==============================================================================
void RoboPitchProcessor::parameterChanged (const String& parameterID, float)
{
    if (! applyingPreset)
        presetDirty.store (true);

    if (parameterID == ParamIDs::grain)
        triggerAsyncUpdate();
}

void RoboPitchProcessor::handleAsyncUpdate()
{
    startTimer (300);   // debounce: knob drags would otherwise spam PDC changes
}

void RoboPitchProcessor::timerCallback()
{
    stopTimer();
    const int latency = shifter.getLatencyFor (pGrain->load());
    viz.latency.store (latency);
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

//==============================================================================
void RoboPitchProcessor::setParamPlain (const String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = p->convertTo0to1 (plainValue);
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }
}

float RoboPitchProcessor::getParamPlain (const String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id))
        return v->load();
    return 0.0f;
}

std::pair<float, float> RoboPitchProcessor::getLimits() const
{
    const float a = pLow->load(), b = pHigh->load();
    return { jmin (a, b), jmax (a, b) };
}

float RoboPitchProcessor::getStepNormForDisplay (int i) const
{
    const int n = jlimit (1, maxSteps, (int) std::round (pSteps->load()));
    const int mode = jlimit (0, 4, (int) pMode->load());
    i = jlimit (0, maxSteps - 1, i);
    if (mode == RoboPresets::RAND)
        return viz.randomNorm[(size_t) i].load();
    return stepNormFor (i, n, mode);
}

float RoboPitchProcessor::normToSemis (float norm) const
{
    auto [lo, hi] = getLimits();
    return lo + jlimit (0.0f, 1.0f, norm) * (hi - lo);
}

float RoboPitchProcessor::semisToNorm (float semis) const
{
    auto [lo, hi] = getLimits();
    if (hi - lo < 0.001f) return 0.5f;
    return jlimit (0.0f, 1.0f, (semis - lo) / (hi - lo));
}

//==============================================================================
//  Presets
//==============================================================================
int RoboPitchProcessor::getNumPrograms()
{
    return (int) RoboPresets::all().size();
}

const String RoboPitchProcessor::getProgramName (int index)
{
    const auto& list = RoboPresets::all();
    if (isPositiveAndBelow (index, (int) list.size()))
        return list[(size_t) index].name;
    return {};
}

void RoboPitchProcessor::setCurrentProgram (int index)
{
    if (isPositiveAndBelow (index, getNumPrograms()))
        loadFactoryPreset (index);
}

void RoboPitchProcessor::loadFactoryPreset (int index)
{
    const auto& list = RoboPresets::all();
    index = jlimit (0, (int) list.size() - 1, index);
    const auto& p = list[(size_t) index];

    applyingPreset = true;
    setParamPlain (ParamIDs::wheel,    p.wheel);
    setParamPlain (ParamIDs::low,      p.low);
    setParamPlain (ParamIDs::high,     p.high);
    setParamPlain (ParamIDs::autoOn,   p.autoOn ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::mode,     (float) p.mode);
    setParamPlain (ParamIDs::steps,    (float) p.steps);
    setParamPlain (ParamIDs::sync,     p.sync ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::division, (float) p.division);
    setParamPlain (ParamIDs::rateMs,   p.rateMs);
    setParamPlain (ParamIDs::glide,    p.glideMs);
    setParamPlain (ParamIDs::snap,     (float) p.snap);
    setParamPlain (ParamIDs::grain,    p.grainMs);
    setParamPlain (ParamIDs::mix,      p.mix);
    setParamPlain (ParamIDs::output,   p.outDb);
    setParamPlain (ParamIDs::spring,   p.spring ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::glideSync,  p.glideSync ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::glidePct,   p.glidePct);
    setParamPlain (ParamIDs::glideCurve, p.glideCurve);
    setParamPlain (ParamIDs::fine,       p.fine ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::intensity,  p.intensity);

    const float lo = jmin (p.low, p.high), hi = jmax (p.low, p.high);
    for (int i = 0; i < maxSteps; ++i)
    {
        const float semi = p.semis.empty() ? 0.0f : p.semis[(size_t) i % p.semis.size()];
        const float norm = hi - lo > 0.001f ? jlimit (0.0f, 1.0f, (semi - lo) / (hi - lo)) : 0.5f;
        setParamPlain (ParamIDs::step (i), norm);
    }
    applyingPreset = false;

    finishPresetLoad (p.name, false, index);
}

void RoboPitchProcessor::finishPresetLoad (const String& name, bool isUser, int program)
{
    presetName = name;
    presetIsUser = isUser;
    if (program >= 0) currentProgram = program;
    presetDirty.store (false);
    ++presetChangeCounter;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

File RoboPitchProcessor::getUserPresetFolder()
{
    return File::getSpecialLocation (File::userDocumentsDirectory)
              .getChildFile ("RoboPitch").getChildFile ("Presets");
}

Array<File> RoboPitchProcessor::getUserPresets() const
{
    auto files = getUserPresetFolder().findChildFiles (File::findFiles, false, "*.robopitch");
    files.sort();
    return files;
}

bool RoboPitchProcessor::saveUserPreset (const File& file)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
    std::unique_ptr<XmlElement> xml (state.createXml());
    if (xml == nullptr) return false;

    file.getParentDirectory().createDirectory();
    if (! xml->writeTo (file)) return false;

    finishPresetLoad (file.getFileNameWithoutExtension(), true, -1);
    return true;
}

bool RoboPitchProcessor::loadUserPreset (const File& file)
{
    auto xml = XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    applyStateTree (ValueTree::fromXml (*xml));
    finishPresetLoad (file.getFileNameWithoutExtension(), true, -1);
    return true;
}

void RoboPitchProcessor::applyStateTree (const ValueTree& tree)
{
    applyingPreset = true;
    apvts.replaceState (tree);
    applyingPreset = false;
}

//==============================================================================
//  Randomizers
//==============================================================================
void RoboPitchProcessor::randomizeSteps()
{
    auto [lo, hi] = getLimits();
    int snapMode = (int) getParamPlain (ParamIDs::snap);
    if (snapMode == RoboPresets::FREE) snapMode = RoboPresets::SEMI;   // keep the dice musical

    float prev = jlimit (lo, hi, 0.0f);
    for (int i = 0; i < maxSteps; ++i)
    {
        const float r = uiRandom.nextFloat();
        float semi;
        if (i > 0 && r < 0.22f)      semi = prev;
        else if (r < 0.38f)          semi = jlimit (lo, hi, 0.0f);
        else                         semi = lo + uiRandom.nextFloat() * (hi - lo);

        semi = limitAndSnap (semi, lo, hi, snapMode);
        prev = semi;
        setParamPlain (ParamIDs::step (i), semisToNorm (semi));
    }
    setParamPlain (ParamIDs::mode, (float) RoboPresets::SEQ);
}

void RoboPitchProcessor::randomizeTiming()
{
    static const int stepChoices[] { 2, 3, 4, 4, 6, 8, 8, 8, 12, 16, 16, 24, 32 };
    static const int divChoices[]  { RoboPresets::D32, RoboPresets::D16T, RoboPresets::D16, RoboPresets::D16,
                                     RoboPresets::D16D, RoboPresets::D8T, RoboPresets::D8, RoboPresets::D8,
                                     RoboPresets::D8D, RoboPresets::D4T, RoboPresets::D4, RoboPresets::D2 };

    auto pick = [this] (const int* arr, int size) { return arr[uiRandom.nextInt (size)]; };
    auto logRand = [this] (float a, float b) { return std::exp (std::log (a) + uiRandom.nextFloat() * (std::log (b) - std::log (a))); };

    setParamPlain (ParamIDs::steps, (float) pick (stepChoices, (int) std::size (stepChoices)));
    setParamPlain (ParamIDs::sync, uiRandom.nextFloat() < 0.8f ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::division, (float) pick (divChoices, (int) std::size (divChoices)));
    setParamPlain (ParamIDs::rateMs, logRand (30.0f, 900.0f));
    setParamPlain (ParamIDs::glide, uiRandom.nextFloat() < 0.45f ? uiRandom.nextFloat() * 15.0f : logRand (15.0f, 700.0f));
    setParamPlain (ParamIDs::glideSync, uiRandom.nextFloat() < 0.7f ? 1.0f : 0.0f);
    setParamPlain (ParamIDs::glidePct, uiRandom.nextFloat() < 0.3f ? uiRandom.nextFloat() * 8.0f : 10.0f + uiRandom.nextFloat() * 75.0f);
    const float c = uiRandom.nextFloat() * 2.0f - 1.0f;
    setParamPlain (ParamIDs::glideCurve, std::round (c * std::abs (c) * 100.0f));   // bias toward natural
}

void RoboPitchProcessor::randomizeRange()
{
    static const float lows[]  { -24, -12, -12, -7, -7, -5, -5, -3, -2, -1, 0 };
    static const float highs[] { 1, 2, 3, 5, 5, 7, 7, 12, 12, 19, 24 };
    float lo = lows[uiRandom.nextInt ((int) std::size (lows))];
    float hi = highs[uiRandom.nextInt ((int) std::size (highs))];
    if (hi - lo < 3.0f) hi = jmin (pitchRange, lo + 7.0f);
    setParamPlain (ParamIDs::low, lo);
    setParamPlain (ParamIDs::high, hi);
}

void RoboPitchProcessor::randomizeAll()
{
    randomizeRange();

    const float snapRoll = uiRandom.nextFloat();
    const int snapMode = snapRoll < 0.12f ? RoboPresets::FREE
                       : snapRoll < 0.45f ? RoboPresets::SEMI
                       : snapRoll < 0.60f ? RoboPresets::MAJOR
                       : snapRoll < 0.75f ? RoboPresets::MINOR
                       : snapRoll < 0.87f ? RoboPresets::PENTA
                       : snapRoll < 0.95f ? RoboPresets::OCT5
                                          : RoboPresets::OCTAVE;
    setParamPlain (ParamIDs::snap, (float) snapMode);

    randomizeTiming();
    setParamPlain (ParamIDs::grain, std::exp (std::log (18.0f) + uiRandom.nextFloat() * (std::log (160.0f) - std::log (18.0f))));
    randomizeSteps();

    const float modeRoll = uiRandom.nextFloat();
    const int mode = modeRoll < 0.45f ? RoboPresets::SEQ
                   : modeRoll < 0.57f ? RoboPresets::UP
                   : modeRoll < 0.69f ? RoboPresets::DOWN
                   : modeRoll < 0.82f ? RoboPresets::PING
                                      : RoboPresets::RAND;
    setParamPlain (ParamIDs::mode, (float) mode);
    setParamPlain (ParamIDs::autoOn, 1.0f);
}

//==============================================================================
void RoboPitchProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("presetUser", presetIsUser, nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("dirty", presetDirty.load(), nullptr);
    state.setProperty ("uiWidth", editorWidth.load(), nullptr);
    std::unique_ptr<XmlElement> xml (state.createXml());
    if (xml != nullptr)
        copyXmlToBinary (*xml, destData);
}

void RoboPitchProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    const auto tree = ValueTree::fromXml (*xml);
    const bool fromV100 = ! tree.getChildWithProperty ("id", ParamIDs::glideSync).isValid();
    applyStateTree (tree);
    if (fromV100)
    {
        // 1.0.0 projects: keep their millisecond glide and full intensity
        applyingPreset = true;
        setParamPlain (ParamIDs::glideSync, 0.0f);
        setParamPlain (ParamIDs::glideCurve, 50.0f);   // closest to the old exponential glide
        applyingPreset = false;
    }

    presetName = tree.getProperty ("presetName", "Init").toString();
    presetIsUser = (bool) tree.getProperty ("presetUser", false);
    currentProgram = jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    presetDirty.store ((bool) tree.getProperty ("dirty", false));
    editorWidth.store ((int) tree.getProperty ("uiWidth", 0));
    ++presetChangeCounter;
}

//==============================================================================
AudioProcessorEditor* RoboPitchProcessor::createEditor()
{
    return new RoboPitchEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RoboPitchProcessor();
}

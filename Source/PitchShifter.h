#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <vector>

//==============================================================================
/** Two-tap rotating-delay pitch shifter with waveform-aligned grain restarts.

    Each channel writes into a circular buffer. Two read taps sweep across a
    window of W samples, half a window apart, each faded with a Hann window so
    the pair always sums to unity gain. Sweeping the delay at (1 - ratio) per
    sample makes each tap read at `ratio` times the write speed.

    Changing the ratio only changes how fast the delay sweeps - it never jumps -
    so hard pitch steps are click-free, which is exactly what a step sequencer
    needs.

    The plain version of this design crossfades two taps that are out of phase
    with each other, which you hear as warble. Here, each time a tap restarts
    (at that instant its gain is exactly zero, so the jump is silent) its delay
    is nudged by up to +/- `search` samples to the offset whose waveform best
    matches the other tap (normalised cross-correlation on a mono sum). The
    crossfades then join in-phase. Stereo channels share the decision, so the
    image stays put.

    Near unity the taps would comb-filter each other, so the output fades to a
    clean copy at the centre delay - the same delay the dry path uses, which is
    what gets reported to the host as latency. */
class PitchShifter
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        search = juce::jmax (8, (int) std::lround (0.008 * sr));
        corrLen = juce::jmax (16, (int) std::lround (0.008 * sr));

        const int needed = (int) std::ceil (sr * 0.40) + 16;   // window + search + correlation span
        size = 1;
        while (size < needed) size <<= 1;
        mask = size - 1;

        buffers.assign ((size_t) juce::jmax (1, numChannels), std::vector<float> ((size_t) size, 0.0f));
        monoBuf.assign ((size_t) size, 0.0f);
        decBuf.assign ((size_t) (size / 4), 0.0f);
        decMask = size / 4 - 1;
        decLen = juce::jmax (8, corrLen / 4);
        windowTarget = 0.06 * sr;
        reset();
    }

    void reset()
    {
        for (auto& b : buffers) std::fill (b.begin(), b.end(), 0.0f);
        std::fill (monoBuf.begin(), monoBuf.end(), 0.0f);
        std::fill (decBuf.begin(), decBuf.end(), 0.0f);
        decAccum = 0.0f;
        writePos = 0;
        phase = 0.0;
        prevP0 = 0.0; prevP1 = 0.5;
        offset0 = offset1 = 0.0;
        wasShifting = false;
        unityMix = 1.0f;
        windowSmoothed = windowTarget;
    }

    /** Grain window in ms. Larger = smoother pads, smaller = tighter transients. */
    void setWindowMs (float ms)
    {
        windowTarget = juce::jlimit (8.0, 220.0, (double) ms) * 0.001 * sr;
        if (windowSmoothed <= 0.0) windowSmoothed = windowTarget;
    }

    /** Latency of the aligned path (what we report to the host for PDC). */
    int getLatencyFor (float windowMs) const noexcept
    {
        const double W = juce::jlimit (8.0, 220.0, (double) windowMs) * 0.001 * sr;
        return (int) std::lround (base() + 0.5 * W);
    }

    /** In-place processing. ratio[] holds one pitch ratio per sample. dryOut
        receives the input delayed by the shifter's centre delay, so the mix
        knob blends two phase-aligned signals. */
    void process (float* const* channels, float* const* dryOut, int numChannels, int numSamples, const float* ratio,
                  bool needDry = true)
    {
        const int chans = juce::jmin (numChannels, (int) buffers.size());
        const double windowCoef = 1.0 - std::exp (-1.0 / (0.05 * sr));   // 50 ms glide on window changes
        const float unityCoef = (float) (1.0 - std::exp (-1.0 / (0.012 * sr)));
        const float monoScale = 1.0f / (float) juce::jmax (1, chans);
        const double b0 = base();

        for (int i = 0; i < numSamples; ++i)
        {
            windowSmoothed += (windowTarget - windowSmoothed) * windowCoef;
            const double W = windowSmoothed;

            // write the new frame first so every read below can see it
            float mono = 0.0f;
            for (int ch = 0; ch < chans; ++ch)
            {
                const float x = channels[ch][i];
                buffers[(size_t) ch][(size_t) writePos] = x;
                mono += x;
            }
            mono *= monoScale;
            monoBuf[(size_t) writePos] = mono;

            // 4x decimated copy (boxcar) for the cheap coarse alignment search
            decAccum += mono;
            if ((writePos & 3) == 3)
            {
                decBuf[(size_t) ((writePos >> 2) & decMask)] = decAccum * 0.25f;
                decAccum = 0.0f;
            }

            const double r = (double) ratio[i];
            phase += (1.0 - r) / W;
            phase -= std::floor (phase);

            const double p0 = phase;
            const double p1 = (phase + 0.5) - std::floor (phase + 0.5);

            // When shifting starts (coming from 0 st), line both taps up with
            // the clean signal that is playing right now: the hand-over is
            // seamless and tiny (cent-sized) shifts don't drift in phase.
            const bool shifting = std::abs (r - 1.0) > 0.0008;
            if (shifting && ! wasShifting)
            {
                const double dU = b0 + 0.5 * W;
                offset0 = bestOffset (b0 + p0 * W, dU);
                offset1 = bestOffset (b0 + p1 * W, dU);
            }
            wasShifting = shifting;

            // A tap restarts when its phase wraps; its gain is zero right there,
            // so we can re-pick its offset to line up with the other tap.
            if (std::abs (p0 - prevP0) > 0.5)
                offset0 = bestOffset (b0 + p0 * W, b0 + p1 * W + offset1);
            if (std::abs (p1 - prevP1) > 0.5)
                offset1 = bestOffset (b0 + p1 * W, b0 + p0 * W + offset0);
            prevP0 = p0;
            prevP1 = p1;

            const double d0 = b0 + p0 * W + offset0;
            const double d1 = b0 + p1 * W + offset1;
            const float g0 = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * p0));
            const float g1 = 1.0f - g0;   // Hann pair, exactly complementary
            const double dUnity = b0 + 0.5 * W;

            // Fade to the clean delayed copy when the shift is (near) zero
            const float wantUnity = std::abs (r - 1.0) > 0.0008 ? 0.0f : 1.0f;
            unityMix += (wantUnity - unityMix) * unityCoef;

            const bool useAligned = needDry || unityMix > 0.0005f;
            for (int ch = 0; ch < chans; ++ch)
            {
                const auto& buf = buffers[(size_t) ch];
                const float aligned = useAligned ? read (buf, dUnity) : 0.0f;
                float shifted;
                if (unityMix > 0.9995f)
                {
                    shifted = aligned;   // no shift: skip the two grain taps entirely
                }
                else
                {
                    shifted = g0 * read (buf, d0) + g1 * read (buf, d1);
                    if (unityMix > 0.0005f)
                        shifted += (aligned - shifted) * unityMix;
                }

                channels[ch][i] = shifted;
                dryOut[ch][i] = aligned;
            }

            writePos = (writePos + 1) & mask;
        }
    }

private:
    /** Minimum delay: 2 samples for the Hermite read plus room for a full
        negative search offset. */
    double base() const noexcept { return 2.0 + (double) search; }

    /** Picks the offset in [-search, search] that makes a tap restarting at
        `nominalDelay` read the same waveform as the tap at `otherDelay`. */
    double bestOffset (double nominalDelay, double otherDelay) const
    {
        const int other = (int) std::lround (otherDelay);
        const int nominal = (int) std::lround (nominalDelay);

        // Full-rate score (used only for the final refine).
        auto score = [&] (int offset)
        {
            const int a0 = writePos - other;
            const int b0i = writePos - (nominal + offset);
            float dot = 0.0f, ea = 0.0f, eb = 0.0f;
            for (int j = 0; j < corrLen; j += 2)
            {
                const float a = monoBuf[(size_t) ((a0 - j) & mask)];
                const float b = monoBuf[(size_t) ((b0i - j) & mask)];
                dot += a * b; ea += a * a; eb += b * b;
            }
            return dot / std::sqrt (ea * eb + 1.0e-12f);
        };

        // Coarse pass on the 4x decimated signal: one candidate per 4 samples
        // and a quarter of the correlation length - about 16x cheaper than a
        // full-rate search. Indices step back one block so they never touch
        // the block that is still being accumulated.
        const int aIdx = (((writePos - other) & mask) >> 2) - 1;
        auto coarse = [&] (int offset)
        {
            const int bIdx = (((writePos - (nominal + offset)) & mask) >> 2) - 1;
            float dot = 0.0f, ea = 0.0f, eb = 0.0f;
            for (int j = 0; j < decLen; ++j)
            {
                const float a = decBuf[(size_t) ((aIdx - j) & decMask)];
                const float b = decBuf[(size_t) ((bIdx - j) & decMask)];
                dot += a * b; ea += a * a; eb += b * b;
            }
            return dot / std::sqrt (ea * eb + 1.0e-12f);
        };

        int best = 0;
        float bestScore = coarse (0) + 0.02f;   // slight preference for no nudge
        for (int off = -search; off <= search; off += 4)
        {
            const float s = coarse (off);
            if (s > bestScore) { bestScore = s; best = off; }
        }

        int refined = best;
        float refinedScore = score (best);
        for (int off = best - 3; off <= best + 3; ++off)
        {
            if (off == best || off < -search || off > search) continue;
            const float s = score (off);
            if (s > refinedScore) { refinedScore = s; refined = off; }
        }
        return (double) refined;
    }

    // 4-point Hermite read, delay measured back from the sample just written
    float read (const std::vector<float>& buf, double delay) const noexcept
    {
        const double pos = (double) writePos - delay;
        const double fl = std::floor (pos);
        const float t = (float) (pos - fl);
        const int i1 = ((int) fl) & mask;
        const int i0 = (i1 - 1) & mask;
        const int i2 = (i1 + 1) & mask;
        const int i3 = (i1 + 2) & mask;

        const float y0 = buf[(size_t) i0], y1 = buf[(size_t) i1], y2 = buf[(size_t) i2], y3 = buf[(size_t) i3];
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    std::vector<std::vector<float>> buffers;
    std::vector<float> monoBuf, decBuf;
    int decMask = 0, decLen = 96;
    float decAccum = 0.0f;
    double sr = 44100.0;
    int size = 0, mask = 0, writePos = 0;
    int search = 384, corrLen = 384;
    double phase = 0.0, prevP0 = 0.0, prevP1 = 0.5;
    double offset0 = 0.0, offset1 = 0.0;
    bool wasShifting = false;
    double windowTarget = 0.0, windowSmoothed = 0.0;
    float unityMix = 1.0f;
};

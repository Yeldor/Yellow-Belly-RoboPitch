#pragma once

#include <JuceHeader.h>
#include <vector>

//==============================================================================
/** Factory presets compiled into the plugin binary. Step values are authored in
    SEMITONES (what you hear) and converted to the 0..1 position between the
    preset's own low/high limits when loaded. Patterns shorter than 32 steps are
    tiled. Every preset has its own timing, glide, grain and range on purpose. */
namespace RoboPresets
{
    enum Mode { SEQ = 0, UP, DOWN, PING, RAND };
    enum Snap { FREE = 0, SEMI, MAJOR, MINOR, PENTA, OCT5, OCTAVE };

    // Indices into the division list in PluginProcessor.cpp
    enum Div { D64 = 0, D32T, D32, D16T, D16, D16D, D8T, D8, D8D, D4T, D4, D4D, D2, D2D, D1, D2BAR, D4BAR };

    struct Preset
    {
        const char* name;
        const char* blurb;
        float wheel, low, high;
        bool  autoOn;
        int   mode, steps;
        bool  sync;
        int   division;
        float rateMs, glideMs;
        int   snap;
        float grainMs, mix, outDb;
        bool  spring;
        std::vector<float> semis;
        bool  glideSync  = false;    // glide length as % of the step instead of ms
        float glidePct   = 0.0f;
        float glideCurve = 50.0f;    // -100 snap .. 0 natural .. +100 soft
        bool  fine       = false;    // cents view
        float intensity  = 100.0f;
    };

    inline const std::vector<Preset>& all()
    {
        static const std::vector<Preset> list
        {
            { "Init", "Clean slate: 8 steps at 0 st. Draw something.",
              0.0f, -12.0f, 12.0f, true, SEQ, 8, true, D8, 250.0f, 30.0f, SEMI, 60.0f, 100.0f, 0.0f, false,
              { 0 }, true, 20.0f, 0.0f, false, 100.0f },

            { "Robot Stairs", "Major-scale staircase, hard steps, tight grain.",
              0.0f, -5.0f, 12.0f, true, SEQ, 8, true, D16, 180.0f, 0.0f, SEMI, 38.0f, 100.0f, 0.0f, false,
              { 0, 2, 4, 5, 7, 9, 11, 12 }, false, 0.0f, 50.0f, false, 100.0f },

            { "Chipmunk Rise", "Ramps up an octave every bar of 16ths.",
              0.0f, 0.0f, 12.0f, true, UP, 16, true, D16, 120.0f, 12.0f, MAJOR, 45.0f, 100.0f, -1.0f, false,
              { 0 }, true, 15.0f, 30.0f, false, 100.0f },

            { "Doom Drop", "Four slow steps down two octaves.",
              0.0f, -24.0f, 0.0f, true, DOWN, 4, true, D4, 500.0f, 180.0f, OCT5, 110.0f, 100.0f, 2.0f, false,
              { 0 }, true, 60.0f, -55.0f, false, 100.0f },

            { "Octave Pogo", "Bounces an octave up and down on 8ths.",
              0.0f, -12.0f, 12.0f, true, SEQ, 2, true, D8, 220.0f, 4.0f, OCTAVE, 52.0f, 100.0f, -0.5f, false,
              { 12, -12 }, false, 0.0f, 65.0f, false, 100.0f },

            { "Fifth Bounce", "Root - fifth - root - fourth below, dotted 8ths.",
              0.0f, -5.0f, 7.0f, true, SEQ, 4, true, D8D, 300.0f, 25.0f, OCT5, 70.0f, 100.0f, 0.0f, false,
              { 0, 7, 0, -5 }, true, 22.0f, 0.0f, false, 100.0f },

            { "Glitch Rain", "Random 32nds, wide range, dry-ish blend.",
              0.0f, -12.0f, 24.0f, true, RAND, 32, true, D32, 60.0f, 0.0f, SEMI, 22.0f, 85.0f, -3.0f, false,
              { 0 }, false, 0.0f, -10.0f, false, 100.0f },

            { "Tape Wobble", "Free-running +/-1 st ping-pong. Warped cassette.",
              0.0f, -1.0f, 1.0f, true, PING, 16, false, D8, 90.0f, 220.0f, FREE, 140.0f, 100.0f, 0.0f, false,
              { 0 }, true, 100.0f, 10.0f, false, 100.0f },

            { "Arp Climber", "Minor arpeggio in 16th triplets.",
              0.0f, 0.0f, 19.0f, true, SEQ, 12, true, D16T, 140.0f, 6.0f, MINOR, 40.0f, 100.0f, -1.5f, false,
              { 0, 3, 7, 12, 15, 19, 15, 12, 7, 3, 0, 7 }, true, 8.0f, -25.0f, false, 100.0f },

            { "Trap Vox Steps", "Minor-key vocal chops on 8ths.",
              0.0f, -7.0f, 5.0f, true, SEQ, 8, true, D8, 260.0f, 45.0f, MINOR, 58.0f, 100.0f, 0.0f, false,
              { 0, 0, -2, -5, 0, 3, -7, 5 }, true, 35.0f, -40.0f, false, 100.0f },

            { "Siren", "Smooth ping-pong sweep, free time 40 ms steps.",
              0.0f, -3.0f, 9.0f, true, PING, 24, false, D8, 40.0f, 140.0f, FREE, 85.0f, 100.0f, -2.0f, false,
              { 0 }, true, 100.0f, 0.0f, false, 100.0f },

            { "Detune Drift", "Slow random +/-1 st drift blended in. Chorus-y.",
              0.0f, -1.0f, 1.0f, true, RAND, 4, false, D4, 700.0f, 900.0f, FREE, 160.0f, 55.0f, 0.5f, false,
              { 0 }, false, 0.0f, 20.0f, false, 100.0f },

            { "Hyperpop Flip", "Octave flips with a fifth, zero glide.",
              0.0f, -12.0f, 12.0f, true, SEQ, 8, true, D16, 150.0f, 0.0f, SEMI, 30.0f, 100.0f, -1.0f, false,
              { 12, 0, 12, 7, 12, 0, 5, -12 }, false, 0.0f, 70.0f, false, 100.0f },

            { "Underwater", "Sinks down in half notes, heavy glide.",
              0.0f, -9.0f, -2.0f, true, DOWN, 6, true, D2, 900.0f, 650.0f, FREE, 190.0f, 80.0f, 1.0f, false,
              { 0 }, true, 80.0f, 45.0f, false, 100.0f },

            { "Major Arp", "Major-scale ramp in 8th triplets.",
              0.0f, 0.0f, 12.0f, true, UP, 8, true, D8T, 200.0f, 18.0f, MAJOR, 48.0f, 100.0f, 0.0f, false,
              { 0 }, true, 12.0f, -15.0f, false, 100.0f },

            { "Robo Talk", "Random pentatonic 65 ms blips. Talking machine.",
              0.0f, -7.0f, 7.0f, true, RAND, 16, false, D16, 65.0f, 0.0f, PENTA, 18.0f, 100.0f, -2.5f, false,
              { 0 }, false, 0.0f, 40.0f, false, 100.0f },

            { "Wheel Only", "Automation off. Grab the wheel - it springs home.",
              0.0f, -24.0f, 24.0f, false, SEQ, 8, true, D8, 250.0f, 60.0f, FREE, 75.0f, 100.0f, 0.0f, true,
              { 0 }, false, 0.0f, 35.0f, false, 100.0f },

            { "Half-Time Ghost", "Octave-down every other half bar, blended.",
              0.0f, -12.0f, 0.0f, true, SEQ, 2, true, D2, 1000.0f, 300.0f, SEMI, 120.0f, 60.0f, 1.5f, false,
              { 0, -12 }, true, 55.0f, 25.0f, false, 100.0f },

            { "Stutter Climb", "32 stepped 32nds from -12 to +12.",
              0.0f, -12.0f, 12.0f, true, UP, 32, true, D32, 50.0f, 2.0f, SEMI, 26.0f, 100.0f, -2.0f, false,
              { 0 }, false, 0.0f, 55.0f, false, 100.0f },

            { "Lo-Fi Warble", "Quarter-note sag down 2 st and back.",
              0.0f, -2.0f, 0.0f, true, PING, 8, true, D4, 480.0f, 400.0f, FREE, 95.0f, 70.0f, 0.0f, false,
              { 0 }, true, 90.0f, -5.0f, false, 100.0f },

            { "Natural Slide", "Minor line with a natural S-curve glide over 45% of each step.",
              0.0f, -7.0f, 12.0f, true, SEQ, 8, true, D8, 240.0f, 0.0f, MINOR, 72.0f, 100.0f, -0.5f, false,
              { 0, 3, 7, 5, 0, -2, 3, 7 }, true, 45.0f, 0.0f, false, 100.0f },

            { "Late Snap", "Creeps up +300 cents and snaps in at the half-step mark.",
              0.0f, 0.0f, 3.0f, true, SEQ, 2, true, D4, 420.0f, 0.0f, SEMI, 55.0f, 100.0f, 0.0f, false,
              { 0, 3 }, true, 50.0f, -85.0f, false, 100.0f },

            { "Soul Glide", "Major-key swoops: leaves fast, lands soft.",
              0.0f, -5.0f, 7.0f, true, SEQ, 4, true, D4, 520.0f, 0.0f, MAJOR, 92.0f, 100.0f, 0.5f, false,
              { 0, 4, 2, 7 }, true, 70.0f, 35.0f, false, 100.0f },

            { "Micro Drift", "Precision: random drift between +10 and +40 cents.",
              0.0f, 0.10f, 0.40f, true, RAND, 4, true, D2, 900.0f, 0.0f, FREE, 125.0f, 100.0f, 0.0f, false,
              { 0 }, true, 90.0f, 5.0f, true, 100.0f },

            { "Cent Wobble", "Precision: +/-25 cent ping-pong, blended for width.",
              0.0f, -0.25f, 0.25f, true, PING, 8, true, D8, 260.0f, 0.0f, FREE, 145.0f, 70.0f, 1.0f, false,
              { 0 }, true, 100.0f, 20.0f, true, 100.0f },

            { "Half-Strength Arp", "The Arp Climber pattern with INTENSITY at 45%.",
              0.0f, 0.0f, 19.0f, true, SEQ, 12, true, D16T, 140.0f, 0.0f, MINOR, 44.0f, 100.0f, -1.0f, false,
              { 0, 3, 7, 12, 15, 19, 15, 12, 7, 3, 0, 7 }, true, 30.0f, -30.0f, false, 45.0f },
        };
        return list;
    }
}

<p align="center"><img src="brandkit/farmer.png" alt="Yellow Belly: a farmer asleep on a couch with his belly out" width="420"></p>

# Yellow Belly RoboPitch

Step-sequenced pitch automation effect with a pitch wheel, 32 steps, glide curves and 26 presets.

**[Download the latest version](https://github.com/Yeldor/Yellow-Belly-RoboPitch/releases/latest)** (Windows 64-bit: VST®3. macOS 11 or newer, Apple silicon and Intel: VST3 and Audio Unit)

<img src="docs/vst-compatible.png" alt="VST Compatible" width="110">

![Screenshot](docs/screenshot.png)

## Install

### Windows

1. Close your DAW.
2. Copy the `Yellow Belly RoboPitch.vst3` folder from the zip into `C:\Program Files\Common Files\VST3`.
3. Open your DAW and rescan plugins. In FL Studio: *Options > Manage plugins > Find more plugins*.

### Mac

1. Close your DAW and unzip the `-mac` download.
2. Open Terminal, type `bash` and a space, drag `install.sh` from the unzipped folder onto the window, and press Return.
3. Open your DAW and rescan plugins.

It installs the VST3 and the Audio Unit into `~/Library/Audio/Plug-Ins`. The Terminal step is needed because Apple charges developers a
yearly fee to vouch for their downloads. This free plugin isn't registered, so macOS blocks it until its "downloaded from the
internet" mark is removed, which [`install.sh`](brandkit/mac-install.sh) does. The zip's read-me explains how to do it by hand.

Every plugin in the family starts with **Yellow Belly**, so searching for that finds them all.

## Update

Press the yellow **UPDATE** button at the bottom of the plugin, then restart your DAW. The button fetches the newest
release from this page, checks its SHA-256 and swaps the plugin file. It contacts GitHub only when you press it.
On a Mac it updates the VST3 and the Audio Unit together.

## Controls

| Area | What it does |
|---|---|
| **Variable wheel** | Twist the geared rotor to bend (±24 st). Drag the **LO / HI** handles on the ring to set the limits: whole semitones, 5-cent steps inside ±1 st, Shift for 1-cent steps. Nothing, wheel or steps, goes past the limits. **SPRING** snaps the wheel home on release. Double-click resets. |
| **FINE** | Zooms the wheel to ±100 cents for precision work (e.g. LO +0.10 / HI +0.40 st); limits move in 1-cent steps and every readout switches to cents. Scale snap steps aside automatically when the range is too small to hold two notes of the scale. |
| **Step automation** | Draw pitches; right-click / Alt zeroes a step; Shift draws without snapping. Pattern: **SEQ** (your drawing), **UP / DOWN / PING** (ramps between the limits), **RAND** (re-rolls every step). The white line is a live preview of the glide shape. |
| **Rate** | **TEMPO SYNC** on: 1/64 … 4 bars, locked to the host bar grid (FL loop points included). Off: 10 ms – 4 s per step. |
| **Glide + Curve** | **GLIDE % STEP** on: the glide lasts a % of each step (0 = hard snap, 50% = arrives half-way through the step). Off: milliseconds. **CURVE**: left = SNAP (creeps, then snaps in at the end), centre = NATURAL S-curve, right = SOFT (leaves fast, lands gently). |
| **Intensity** | Master depth (0–100%). Scales every shift and both limits, so a preset keeps its shape but moves less. The wheel shows the range you actually hear as a bright arc inside the set range. |
| **Snap** | FREE, SEMI, MAJOR, MINOR, PENTA (minor pentatonic), OCT+5, OCTAVE. |
| **Grain** | Shifter window, 15–200 ms. Small is tight and robotic; large is smooth. Latency (half the grain plus 8 ms) is reported for PDC. |
| **Mix / Output** | Dry/wet (phase-aligned, no comb filtering) and output level. |
| **Dice** | STEPS / TIME / RANGE / ALL randomise that section. Mix, output and intensity are never touched. |
| **Theme** | Neon, Mono Cyan, Amber CRT, Graphite, Mint Night, Rose. Saved globally in `%APPDATA%\RoboPitch\RoboPitch.settings` (Mac: `~/Library/Application Support/RoboPitch`). |
| **Time glass** | Top bulb = input spectrum, bottom = output spectrum, sand = one pattern cycle; flips on slow cycles. Drag to spin, double-click to flip. |
| **Live wave** | Output waveform coloured by applied pitch, with the pitch curve on top. Click to freeze, scroll to zoom, hover to read. |

26 factory presets are compiled into the plugin and show up as host programs (FL: plugin menu > Presets) and in the preset bar.
User presets save to `Documents\RoboPitch\Presets\*.robopitch`. Projects saved with 1.0.0 load in millisecond-glide mode, as they were.

## DSP

The shifter is a two-tap rotating delay with Hann crossfades. When a tap restarts (at zero gain) it is nudged by up to ±8 ms to the
offset whose waveform best matches the other tap. The coarse search runs on a 4x decimated copy, so it is about 16x cheaper.
Both taps are also aligned to the clean signal the moment shifting starts, so tiny (cent-sized) shifts don't drift in phase.
Pitch accuracy is under 0.2 cent from -12 to +24 st. Worst case (+24 st, 15 ms grain) is 0.7% of one core.

## UI performance

All measured in the VST3 host soak test (`HostCheck --soak`) on a loaded machine, against 1.0.0 at the same moment:

| Scenario | 1.0.0 | 1.1.0 |
|---|---|---|
| playing | 42–67% of a core | 28–31% |
| playing, host invalidates the window every frame (FL does) | 73–92% | 29–38% |
| idle, host invalidating | 63–81% | 15–17% |
| idle (standalone, no input) | ~32% | ~3% |

What made the difference:
- Every control renders into a cached image, so a host repaint is cheap image copies.
- Each panel repaints only when what it shows changes.
- Everything goes still when the host is stopped and no audio comes in (status shows IDLE).
- 30 fps, with the hourglass and scope at 15 fps in lockstep.
- Two costs no longer happen every frame: re-allocating GPU bitmaps for readouts that change constantly, and stroking the digit outlines.

`HostCheck --soak <seconds> <vst3>` with `SOAK_INVALIDATE=1`, `SOAK_SILENT=1`, `SOAK_PROGRAM=n`, `SOAK_SETTLE=s` reproduces these numbers.

## Build

`build-windows.bat` builds, runs both test tools, and installs to `C:\Program Files\Common Files\VST3`. JUCE 8.0.14 is fetched
automatically if there's no local copy.
Close your DAW first, because it locks a loaded .vst3.

- `RoboPitchTest [dir]` checks pitch accuracy, glide curves, precision ranges, intensity, the step engine, snapping, all presets, the state round trip (including 1.0.0 projects) and CPU use. It also writes editor PNGs, one per theme.
- `HostCheck <Yellow Belly RoboPitch.vst3>` loads the built binary through JUCE's VST3 host the way a DAW does.

The version lives in `CMakeLists.txt` (`project(RoboPitch VERSION ...)`) and shows in the status panel, the About screen and the
brand strip. The MSVC runtime is linked statically, so the plugin needs no VC++ redistributable.

macOS: install the Xcode command line tools, CMake and Ninja, then run `bash brandkit/mac-build.sh`. It builds the VST3 and Audio
Unit for Apple silicon and Intel and puts the zip in `dist/mac`. The downloads are built by
[GitHub's own Macs](.github/workflows/mac.yml), which also install them and run `auval` and `pluginval` on Apple silicon and Intel.

## Versions

| Version | Contents |
|---|---|
| 1.3.0 | macOS version: VST3 and Audio Unit, Apple silicon and Intel |
| 1.2.1 | Renamed Yellow Belly RoboPitch |
| 1.2.0 | New logo, one-click UPDATE button. Fixed: the DAW could stay running in the background after closing |
| 1.1.1 | same features as 1.1.0; MSVC runtime linked statically |
| 1.1.0 | CPU fix, glide %/curve, FINE precision limits, INTENSITY, themes, 26 presets |
| 1.0.0 | first release |

## Licence, terms and privacy

- **Licence:** [AGPL-3.0](LICENSE), because it is built with the open-source edition of [JUCE](https://juce.com).
- **Terms:** it is free and provided as is, without warranty. You use it at your own risk. [Read the terms](TERMS.md).
- **Privacy:** it collects nothing. [Read the privacy policy](PRIVACY.md).
- **Credits:** [licences of the code by other people](THIRD-PARTY-NOTICES.txt) that is built in.

VST is a registered trademark of Steinberg Media Technologies GmbH.

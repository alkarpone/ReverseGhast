# ReverseGhast

ReverseGhast is a monophonic MIDI reverse bass instrument for hardtechno,
hardstyle and hard trance. It synthesizes the sound from two unison oscillators
and a dedicated mono sub. The development editor exposes the voice, envelopes
and resonant filter alongside the multiband distortion and loudness engines,
with live spectrum and metering.

## Play

Load the VST3 on a MIDI track, or select a MIDI input in the Standalone audio
settings. Choose **Load factory patch** in the editor and try held notes around
MIDI notes 36â€“48. **Classic Reverse Bass** is the default. **Hardtechno Reverse**
demonstrates tempo sync and stereo unison. **Deep Rolling Bass** demonstrates
legato glide, **Aggressive Pitch Sweep** uses a negative sweep and band-pass
filter, and **Clean Sub Reverse** isolates the dedicated sub.

The **Reverse Envelope** tab sets the buildup from delay through rise, peak
hold, fade and sustain. Releasing the selected note starts the release from
the current level. In **BPM Sync**, choose a division for each stage. The
Standalone and hosts that omit tempo use 120 BPM. The **Pitch Envelope** tab
sets the signed sweep amount and its depth for each oscillator. **Follow Main
Envelope** on the **Sub** tab links the sub timing to the main shape. Switch it
off to give the sub its own rise, curve, sustain and release.

## Distortion

Open **Distortion** and turn off **Bypass** in **Overview**. The LOW, MID and
HIGH pages each have input and output gain, solo, mute and two serial
distortion stages. Turn off a stage's bypass to hear it. The Overview crossover
controls start at 120 Hz and 2 kHz. The display shows the effective frequencies
when the controls overlap. Select a stage above the transfer plot to see the
curve at its current settings. The spectrum and meters show live output and
band activity.

Use **Pre EQ** to change what drives the distortion, **Global Drive** for
another stage after the bands, and **Post EQ** to balance the result. In
**Post Envelope** placement, the rising signal increasingly drives the stages.
In **Pre Envelope** placement, the envelope controls the level of the driven
sound. **Protect** keeps the independent mono sub outside the distortion and
gives you a main-bass overlap control. **Rebuild** cuts overlapping distorted
lows more aggressively. **Off** runs the combined bass through the stages.

The oversampling selector offers Off, 2x, 4x and 8x. The distortion stage
contributes 65 samples of latency at every setting, including bypass.
Output Trim sets the processed level. Gain Compensation compares average signal energy and
holds its gain during the quiet part of the reverse envelope.

The patch menu includes six Phase 03 sounds. Try a held MIDI note around
45 to hear the reverse buildup.

| Patch | Distortion setup |
| --- | --- |
| Classic Hardstyle Reverse | Pre-envelope tube into soft clipping with a protected sub |
| Industrial Reverse | Wavefolding into asymmetry with a bitcrushed high band |
| Dark Warehouse | Tape lows, diode mids and filtered highs |
| Massive Sub | Rebuilt low end under polynomial mids |
| Harmonic Grinder | Sine shaping into hard clipping with foldback highs |
| Extreme Destruction | Foldback, asymmetry, rate reduction and global hard clipping |

## Dynamics and loudness

Open **Loudness** to select a module and, for EQ and multiband compression,
a band. All ten modules start bypassed. For **Parametric EQ**, clear Global
EQ Bypass and enable a band. Drag its response plot to set frequency and
gain. Pass filters offer 12, 24, 36 and 48 dB/octave slopes. **Dynamic EQ**
can boost or cut the bell and shelves from a separate band-limited peak or
RMS detector. Its meter shows the current signed gain change in dB.

The **Resonance Suppressor** waits for recurring spectral peaks and uses
the playing pitch to protect the fundamental and early harmonics.
**Multiband** offers parallel peak or RMS compression and per-band solo,
mute and makeup. **Glue** provides broadband compression with a separate
detector high-pass. In **Transient Shaper**, choose Reverse to use the
instrument's envelope stages for buildup, peak and tail control.
**Harmonic Exciter** adds a filtered, 2×-oversampled harmonic signal.
**Stereo Imager** leaves the protected sub outside its width, balance and
decorrelation processing.

The protected sub rejoins before the **Clipper**, which oversamples at 4×.
The **Limiter** reports sample-peak gain reduction. Its lookahead is
adjustable from 0 to 10 ms inside a fixed 10 ms delay. The plugin reports
616 samples at 44.1 kHz, 655 at 48 kHz, and 1,135 at 96 kHz. This includes
distortion, exciter, clipper and limiter latency and stays fixed when
automating lookahead, oversampling and bypass. Metering includes dBFS peak
and RMS, crest factor, spectrum, mid/side, correlation and processing
activity.

Try a held MIDI note around 45 to compare the Phase 04 factory patches.

| Patch | Processing |
| --- | --- |
| Warehouse Pressure | Low-mid bell, parallel multiband compression and glue |
| Industrial Mass | Wavefolded mids, dynamic EQ, resonance control and asymmetric clipping |
| Clean Heavy Reverse | Protected sub, a low shelf and reverse-stage transient shaping |
| Dark Harmonics | Upward low-mid EQ, even-harmonic excitation and a dark high shelf |
| Wide Destruction | Stereo unison, frequency-selective width and parallel hard clipping |
| Controlled Overdrive | Soft drive, downward dynamic EQ, glue and a rounded clipping knee |

## Build and test

Use CMake 3.22 or newer and a shared [JUCE 8.0.14](https://github.com/juce-framework/JUCE/tree/8.0.14)
source checkout. Point `REVERSEGHAST_JUCE_PATH` or the `JUCE_DIR` environment
variable at the JUCE repository root. You can use the same external checkout
as PhaseScar. The PhaseScar project directory is outside the build inputs.

On Windows, run from a shell with Visual Studio C++ tooling and CMake available.
This example uses Visual Studio 2026 and a shared JUCE checkout at `A:/JUCE`.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DREVERSEGHAST_JUCE_PATH=A:/JUCE
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\ReverseGhastTests.exe --phase04-benchmark
```

On macOS, use Xcode and provide your local JUCE path.

```sh
cmake -S . -B build -G Xcode -DREVERSEGHAST_JUCE_PATH="$HOME/JUCE"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

JUCE packages the VST3 and Standalone builds under
`build/ReverseGhast_artefacts/Release/`. The macOS build also produces an Audio
Unit component. Copy or install the packages from there when needed. For
host-level validation, pass the VST3 bundle to
[pluginval](https://github.com/Tracktion/pluginval). On macOS, install the AU
before running `auval -v aumu RvGh RgAu`.

See [ARCHITECTURE.md](ARCHITECTURE.md) for voice behavior, routing and state
and [MIGRATION.md](MIGRATION.md) for component and test provenance.

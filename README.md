# ReverseGhast

ReverseGhast is a monophonic MIDI reverse bass instrument for hardtechno,
hardstyle and hard trance. It synthesizes the sound from two unison oscillators
and a dedicated mono sub. The development editor exposes the voice, envelopes
and resonant filter alongside the output meter and live waveform.

## Play

Load the VST3 on a MIDI track, or select a MIDI input in the Standalone audio
settings. Choose **Load factory patch** in the editor and try held notes around
MIDI notes 36–48. **Classic Reverse Bass** is the default. **Hardtechno Reverse**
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

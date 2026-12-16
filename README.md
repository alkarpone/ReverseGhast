# ReverseGhast

ReverseGhast is a JUCE instrument foundation for a MIDI-controlled reverse bass
synthesizer for hardtechno and hardstyle. The current build accepts MIDI and
renders silence. It contains reusable PhaseScar DSP modules and a temporary
editor that displays the product name.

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

See [ARCHITECTURE.md](ARCHITECTURE.md) for the plugin boundaries and
[MIGRATION.md](MIGRATION.md) for the component and test provenance.

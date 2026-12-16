# PhaseScar migration

The source checkout and Graphify snapshot matched at
`9eac82b3bf0f92f1f3a9f349cb3c31a71d58b18e`. Graphify showed the active effect
chain, UI relationships and a second set of BassMutator DSP components. The
Projucer target list confirmed that the BassMutator files were present in
PhaseScar but were outside its active build. ReverseGhast compiles the
reusable modules from both sets.

In the table, `DSP/` expands to `Source/DSP/` in each repository. A stem with
`.{h,cpp}` denotes the header and implementation.

| Component | PhaseScar source | ReverseGhast destination | Dependencies and changes |
| --- | --- | --- | --- |
| Standalone distortion, clipping, tanh, wavefold and rectification | `DSP/DistortionStageProcessor.{h,cpp}`, `DSP/Waveshapers.h` | Same paths | JUCE DSP, shared mode enum. Retains tone filtering, smoothing, mix and its original gain compensation. |
| BassMutator waveshaping | `DSP/DistortionProcessor.h` | Same path | JUCE, shared mode enum. Retains its separate transfer curves and compensation for the band processors. |
| Distortion modes | `DSP/PhaseScarParameters.h`, `DSP/BassMutatorParameters.h` | `DSP/DistortionMode.h` | Identical enum ordinals extracted into one DSP-only header. |
| Main EQ stages | `DSP/PreEQProcessor.{h,cpp}`, `DSP/PostEQProcessor.{h,cpp}` | Same paths | JUCE DSP filters. |
| Moving filters and delay modulation | `DSP/NotchBankProcessor.{h,cpp}`, `DSP/PhaserFilterProcessor.{h,cpp}`, `DSP/FlangerProcessor.{h,cpp}` | Same paths | JUCE DSP, complex response math for the phaser. Retains the response helper and internal modulation. |
| Three-band crossover and phase alignment | `DSP/ThreeBandCrossover.{h,cpp}` | Same paths | JUCE Linkwitz–Riley split and all-pass filters. |
| Band processors | `DSP/SubProcessor.{h,cpp}`, `DSP/BodyProcessor.{h,cpp}`, `DSP/TextureProcessor.{h,cpp}` | Same paths | JUCE DSP and `DistortionProcessor.h`. Preserve sub high-pass, DC blocking, mono fold, body drive, texture crush and mid/side width. |
| Motion and envelope tracking | `DSP/MotionLFO.{h,cpp}`, `DSP/EnvelopeFollower.{h,cpp}`, timing portion of `DSP/BassMutatorParameters.h` | `DSP/MotionLFO.{h,cpp}`, `DSP/EnvelopeFollower.{h,cpp}`, `DSP/MotionTiming.h` | JUCE audio types and extracted waveform/division enums and beat conversion. Retains BPM sync and sample-and-hold. The follower tracks input amplitude. |
| Output protection and clipping | `DSP/OutputProtection.{h,cpp}`, `DSP/ClipperProcessor.{h,cpp}` | Same paths | JUCE DSP and C++ math. Retains the DC blocker, tanh ceiling, standalone soft-clip curve and parameter ramps. |
| Peak metering and FIFO | `DSP/MeteringData.h`, `DSP/SpectrumFifo.h` | Same paths | JUCE buffers and `AbstractFifo`, C++ atomics. |
| Spectrum computation | `Source/SpectrumAnalyzerComponent.{h,cpp}` | `DSP/SpectrumAnalysis.{h,cpp}` | JUCE FFT and normalized Hann window. Extracted 2048-sample frame assembly, dB floor and frame smoothing without processor, timer, frequency-axis or drawing dependencies. |
| State and host plumbing | `Source/PluginProcessor.{h,cpp}` | `Source/PluginProcessor.{h,cpp}` | JUCE APVTS and binary XML pattern with a ReverseGhast root and empty layout. The instrument buses and editor are new. |
| Component tests | `Tests/PhaseScarTests.cpp` | `Tests/DspTests.cpp` | Reused phaser transfer, resonance, stereo isolation and automation checks, and clipper curve, ceiling, automation and bypass checks. CTest replaces the generated MSBuild test-project wrapper. |

The direct ports change namespace and includes. The processing bodies retain
their original arithmetic and precision. The separate waveshapers have
different gain compensation and remain separate. The analysis extraction
preserves the FFT math while dropping the unused conversion to frequency in
the magnitude loop.

## Build infrastructure

PhaseScar uses Projucer, external JUCE modules, generated Visual Studio and
Xcode projects, and manual bundle deployment. ReverseGhast reuses the shared
JUCE 8.0.14 strategy, C++17, MSVC large-object support and strict JUCE
reference-counted pointers. It retains the explicit opt-out from VST2
replacement. JUCE CMake replaces generated Projucer projects and emits the
native bundles into the local build directory. The old deployment script
embeds PhaseScar product names and versioned install paths.

## Excluded

- PhaseScar and BassMutator APVTS parameter definitions, effect routing,
  built-in defaults, preset file I/O/UI and legacy preset repair.
- Original editor, LookAndFeel, tooltips, artwork, fonts, branding,
  visualizer rendering and overlays.
- PhaseScar-specific integration tests for preset migration, effect ordering,
  end-to-end render baselines and its processor allocation audit.
- Generated project files, generated JUCE wrappers and deploy output.

## Missing or unwired functionality

PhaseScar has no reusable compressor, multiband compressor, look-ahead
limiter, oversampler, dynamic EQ, synth voice, oscillator, reverse/pitch
envelope or modulation matrix in this snapshot. Existing band processors,
peak metering, tempo-aware LFO, envelope follower, filter settings and
analysis are available as DSP modules. The ReverseGhast instrument leaves DSP
routing, synthesis, automation controls, sidechain, presets and sample export
for future phases.

## Verification

The Windows x64 Release build produced the VST3 and Standalone packages from
ReverseGhast plus the external JUCE checkout. CTest passed the component, FFT,
MIDI/bus and state checks. Tracktion pluginval 1.0.4 loaded the VST3 and passed
strictness level 10. The generated manifest identifies the VST3 as an
instrument/synth. The tested processor offers mono or stereo output and zero
audio inputs. The macOS VST3, AU and Standalone builds still need verification
on macOS.

## Graphify

The MCP tools can inspect the published graph. Pushes to the connected
repository trigger indexing. After reviewing and pushing the foundation to
the indexed branch, wait for the ReverseGhast graph revision to match the
pushed commit. Check `DistortionStageProcessor`, `ThreeBandCrossover` and
`SpectrumAnalysis` by symbol and confirm that
`Source/DSP/DistortionStageProcessor.h` imports `DistortionMode.h`.

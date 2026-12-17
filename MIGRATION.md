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
| State and host plumbing | `Source/PluginProcessor.{h,cpp}` | `Source/PluginProcessor.{h,cpp}` | JUCE APVTS and binary XML pattern with a ReverseGhast root. Phase 02 adds instrument parameters to this state. |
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

## Phase 02 reuse

The voice reuses `MotionTiming` for beat subdivisions, `MeteringData` for
peak telemetry and `SpectrumFifo` for time-domain waveform transfer. The
migrated EQ and moving filters lack the combination of selectable resonant
low-pass, high-pass and band-pass modes with fast cutoff modulation needed
for the voice. `SynthFilter` uses JUCE's state-variable filter for those
modes. The new `Oscillator`, `MonoVoice`, `ReverseEnvelope` and
`PitchEnvelope` handle MIDI synthesis.

A foundation project with an empty `ReverseGhastState` loads the Classic
Reverse Bass defaults. Phase 02 state stores the instrument's parameter values
under the same root. PhaseScar states and presets retain their own schemas.

## Verification

The Phase 02 Windows x64 Release build produced the VST3 and Standalone
packages with the shared JUCE checkout. CTest passed the migrated DSP and
synthesis checks at 44.1, 48 and 96 kHz. Tracktion pluginval 1.0.4 passed
strictness level 10, including editor opening, state restoration and parameter
automation. A VST3 SDK host smoke test loaded the package directly and verified
sample-positioned MIDI note-on, audible playback and note-off release at all
three sample rates. Standalone audio-device playback and the macOS VST3, AU
and Standalone builds still need host verification.

## Graphify

The MCP tools inspect the published graph. The foundation graph matches
`55624a70493bce98df71d47a276bab839be518a9`. Pushes to the connected repository
trigger indexing. Once the Phase 02 revision is indexed, verify
`MonoVoice`, `Oscillator`, `ReverseEnvelope`, `PitchEnvelope` and
`SynthFilter` by symbol, then check the dependencies of
`Source/DSP/MonoVoice.h` and `Source/PluginProcessor.h`.

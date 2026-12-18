# PhaseScar migration

Versioned releases use a distinct JUCE plug-in code and bundle ID per
version. The earlier unversioned build used `RvGh` and can remain installed
alongside version 0.5 (`R050`). Host sessions retain the identity they saved.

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

## Phase 03 reuse and verification

The new graph uses the migrated `ThreeBandCrossover` with its paired
fourth-order Linkwitz–Riley split and LOW all-pass. The scalar entry point
lets the serial bands run inside one oversampling lane. The buffer entry
point uses the same split. Phase 03 uses `Waveshapers` for soft clipping and
`Distortion` for the BassMutator hard-clip, tanh and triangle-fold primitives.
The quantisation and sample-hold techniques from `TextureProcessor` are
available as separate effects, with the original migrated texture chain
left intact. The migrated EQ coefficient design patterns carry over to the
bypassable pre/post bank. The new final peak guard uses a high knee to
preserve level through ordinary playback. It leaves the migrated
`OutputProtection` and `ClipperProcessor` curves available for their
original callers. `MeteringData`, `SpectrumFifo` and `SpectrumAnalysis`
serve the development editor.

The new stage runner, algorithm-specific curves, oversampling lanes, sub
handoff and gain compensation live under `Source/DSP/`. ReverseGhast uses
the shared JUCE checkout for the FIR filters. The instrument buses, original
APVTS identifiers and binary XML format carry over from Phase 02.

Phase 03 Windows x64 Release produced the VST3 and Standalone packages.
CTest passed at 44.1, 48 and 96 kHz, including block sizes from 1 to 4,000
samples. The measured band reconstruction departed from unity by at most
0.009 dB at the tested frequencies. The VST3 SDK host smoke test verified
reported latency, sample-positioned MIDI onset and release at all three rates.
Pluginval 1.0.4 passed strictness 10, including editor lifecycle, automation
and state restoration. Platform checks for macOS and audio-device playback
in Standalone remain pending.

## Phase 04 reuse

`FilterPrimitives` extracts the allocation-free, double-precision JUCE
coefficient designer from the Phase 03 tone stages. Parametric and
dynamic EQ, resonance cuts and detectors share it. The original pre/post
EQ stages and migrated moving filters retain their dedicated roles.
Multiband compression reuses `ThreeBandCrossover` for the stereo main
stem and a matching mono sub response. The stereo imager uses the
mid/side approach of `TextureProcessor` with its own side crossover and
bounded all-pass decorrelation.

`HarmonicExciter` reuses `Waveshapers::tanhShape`. `AdvancedClipper` uses
BassMutator's `Distortion::hardClip` and extends
`ClipperProcessor::softClip` with a default-compatible adjustable knee.
Both nonlinear stages use Phase 03's JUCE FIR oversampling and
integer-latency dry-path alignment pattern. They process serially at their
own ratios. The existing `SpectrumAnalysis` drives both the UI spectrum
and the independent resonance consumer.

The dynamic EQ detector and modulation, tracking and suppression,
compressor, transient shaper, frequency-selective imaging and lookahead
limiter are Phase 04 implementations. The PhaseScar directory is outside
the build. Old parameter IDs and the XML root carry forward. The Phase 04
fixed transport latency applies to earlier presets as well.

## Graphify

At the start of Phase 04, the promoted Phase 03 graph and the checkout
matched at `e8775eeb19178ea01c375415464be613be608e68`. Graphify reported
1,068 nodes, 1,651 edges and 66 communities. The promoted Phase 04 graph
later matched `9e205f6563ac898695df6b2d6ab214f6721dcfe7`. Graphify
re-indexes automatically when the connected repository receives a push.

## Phase 05 reuse

The kick detector uses `BiquadCoefficients`, `BiquadHistory` and `Follower`.
The rhythm grid uses the migrated beat subdivisions through `StageTime`.
The kick frame follows the existing stem latency through `FixedDelay`.
Multiband sidechain ducking uses `ThreeBandCrossover` with the original
low-band all-pass, and the collision analyzer uses two `SpectrumAnalysis`
instances on its consumer thread. Spectral attenuation uses the existing
allocation-free bell coefficient designer. The detector rearm logic,
ducking envelopes, PPQ event scheduler, kick generator, sample loader
and phase measurement are new ReverseGhast components.

The JUCE project stays external. The root and existing IDs carry forward,
and new IDs have parameter version hint 4. Earlier presets use MIDI voice
timing and load with the new audio effects and preview bypassed. The
host-reported latency is identical to Phase 04. The optional kick bus is a
format-level addition, so hosts may need to rescan a previously cached VST3.

At Phase 05 start the promoted ReverseGhast graph matched
`9e205f6563ac898695df6b2d6ab214f6721dcfe7`. Indexing the new sources requires
publishing the Phase 05 commit to the connected repository.

## Phase 06 reuse and presets

The modulation engine reuses `MotionTiming` for the established subdivision
ordering, `BiquadCoefficients` and `BiquadHistory` for follower band limiting,
and the existing processor clock, MIDI parser convention, parameter metadata
and smoothing ramps. The dedicated modulators, breakpoint lookup tables,
route compiler and development editor live in ReverseGhast. PhaseScar stays
outside the build.

All 521 parameter IDs, version hints, state root and reported plugin latency
carry forward. The modulation child uses schema version 1 and stores source
and destination string IDs. Earlier states start with an empty matrix.
The six new built-in patches load their base parameter values and modulation
together. Original factory patches clear the previous modulation setup.

## Phase 07 macro presets

The existing 521 APVTS IDs and their version hints carry forward. The 13
new IDs use version hint 5 and neutral defaults. Their names as seen by
the host stay stable. Custom User names appear in the editor. Older states
load zero macro bases and conservative Classic Hardstyle mappings.

The root adds a version 1 `SmartMacros` child for the profile, per-macro
mapping lists, user names, randomization and mutation settings, seed and
locks. A mapping uses the same APVTS destination ID as the existing matrix.
Each curve stores its normalized breakpoints and segment tensions. Missing
or unsupported macro configuration uses factory defaults. Invalid, removed
or structural destinations are ignored and invalid numeric values are
bounded. The existing `Modulation` schema stores incoming macro routes
using those same new APVTS IDs. A/B and undo history are session-local.

The 29 earlier patches retain their indices and clear the macro bases.
The 15 appended sounds select their DSP topology explicitly, then load
their macro values and profile. PhaseScar stays outside the change and
the plugin's reported latency is unchanged.


## Phase 07.5 editor organization

The development editor groups the same 534 APVTS parameters into new
sections. The IDs, ordering, defaults, automation metadata and parameter
units are unchanged. Existing patch data, macro mappings, matrix routes
and kick sample references use the same state schemas. Editor navigation,
panel expansion and contextual help switches are local to the open editor.

Release 0.6 uses the separate VST3 product `ReverseGhast0.6` and plug-in
code `R060`. DAW projects retain their existing plug-in identity. Versions
can coexist, and the 0.6 processor can read the prior serialized patch
state when that state is transferred to it.

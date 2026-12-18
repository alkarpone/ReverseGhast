# Phase 07.5 checkpoint

## Implementation

- Release 0.6 reorganizes the development editor into Overview, Synthesis,
  Distortion, EQ & Dynamics, Kick & Bass, Modulation, Macros and Output.
- Added quick controls, collapsible panels, Advanced settings, parameter
  search, base-value resets and live destination indicators. Section,
  module, band and disclosure choices persist while the editor is open.
- Added a registry for all 534 host parameters, separate help for source,
  routing, macro and preview controls, a 500 ms hover card and the
  independently switchable contextual footer.
- Updated the README, architecture, migration notes and GUI audit.
  DSP, host parameter IDs and preset serialization were kept intact.

## Verification

- Built Windows x64 Release VST3, Standalone and test executable against
  the external JUCE checkout at `A:/JUCE`. Both CTest suites passed.
  The editor suite exercises all host parameters, module and source
  selectors, disclosure, attachment updates, reset isolation, module
  rendering at 850 x 495 and an Overview snapshot at 1380 x 760.
- pluginval strictness 5 checked VST3 loading, opening the editor while
  processing, parameter automation and state restoration.
- Installed the final `ReverseGhast0.6.vst3` bundle under the system
  ReverseGhast VST3 directory alongside 0.5. The built and installed
  binary SHA-256 both equal
  `A69F26CD2BBFA56B6EAB2BE7A4F6ABC2712D629562150E1ED19B8DDE58076429`.
- Live 12.4.17 scanned and instantiated 0.6 on a MIDI track. In its editor,
  verified the delayed hover card and footer, section navigation,
  Advanced disclosure, lookup and highlighting of `dist_mid_b_bias`,
  and resizing to the minimum content size. The host pass exposed a
  cramped ducking unit and two truncated Overview labels, which were
  corrected before the final build. Reopened the final installed bundle
  and confirmed the corrected labels and unit at the minimum size.
- Live playback of an automation lane and sidechain audio were outside
  this smoke check. macOS targets, physical HiDPI and Standalone audio
  device playback remain unverified.

## Graphify

- Starting graph matched local HEAD at `56bb91c`. Five exploration calls
  covered graph metadata, editor organization and the dependencies of
  the main editor, modulation editor and macros. The organization query
  reported 1,182 rendered context tokens. Total billing tokens are not
  exposed by the tool.
- Pushed implementation commit `6805a9863b62bfe1a749c329106bb589be015cf1`
  to `origin/main`. Graphify promoted the exact commit on 2026-12-18
  at 16:49:38 UTC, with 3,200 nodes and 5,585 edges.
- Nine Graphify calls ran through implementation SHA verification,
  including the five exploration calls.

# Versioned VST3 deployment checkpoint

- Windows x64 Release built `ReverseGhast_VST3` and `ReverseGhastTests`
  with shared JUCE at `A:/JUCE`. CTest passed 1/1.
- Version 0.5 uses product name `ReverseGhast0.5`, plug-in code `R050`
  and a distinct bundle ID. The generated VST3 module metadata confirms
  the name and class ID.
- Deployed to `C:/Program Files/Common Files/VST3/ReverseGhast/`.
  The installed binary SHA-256 matches the Release binary.
- Ableton scanning and simultaneous loading remain unverified in a live host.

# Phase 07 checkpoint

## Exploration and integration

- Verified checkout `d6b181b26b4a781bbadec235399b03076dacd8b8` and preserved
  the existing Phase 06 checkpoint edits. Graphify MCP and a local Graphify
  CLI/index were unavailable. The Phase 06 checkpoint records promotion of
  the checkout SHA. Zero live Graphify calls were possible and there is no
  measured Graphify token usage for this phase.
- Verified the destination registry, snapshot exchange, voice controls and
  event latches, kick ducking, protected sub routing, gain matching, dynamics
  and peak limiter, plus development UI and host state in source. PhaseScar
  is outside the working tree and the build uses shared JUCE at `A:/JUCE`.
- Added the Smart Macro parameter IDs, profile mapping data and bounded
  contribution evaluation to `SynthParameters`, `SmartMacros`, `Modulation`
  and `PluginProcessor`. The first engine build through `ReverseGhastTests`
  compiled on Windows x64 Release with Visual Studio 2026.
- Added `PatchVariation`, `SmartMacroDisplay`, the shared breakpoint editor
  `CurveCanvas.h`, and 15 additions to `FactoryPatches`. The macro layer reuses
  the Phase 06 source bank, per-destination registry and publication
  mechanism. It controls existing stages and uses normal DSP ramps, gain
  matching, clipper and limiter.
- The initial patch loudness run exposed chunk-dependent exciter tone
  under DARKNESS. `DSP/LoudnessOutput.*` now applies output-filter changes at
  their original sample offsets using bounded chunk storage. All 44 factory
  patches then rendered identically after state restoration with a changed
  host block partition. Factory macro gains were checked against held MIDI 45.

## Verification

- Built `ReverseGhastTests`, `ReverseGhast_VST3` with module metadata and
  `ReverseGhast_Standalone` for Windows x64 Release using Visual Studio 2026
  and the shared JUCE checkout. CTest passed 1/1 in 7.71 seconds.
- `Tests/SmartMacroTests.cpp` exercises the five curves, threshold and
  directional bounds, shared-destination summation, LFO and MIDI inputs,
  host bases versus effective values, event latching, follower-cycle checks,
  mapping removal and profile slews, state and user names, seeds and locks,
  A/B, undo, legacy neutrality, concurrent snapshot replacement and editor
  painting. Audio fixtures stress combined macros, reverse buildup, stereo
  correlation and clean mono sub at 44.1, 48 and 96 kHz with processor
  blocks of 1, 17, 127, 128, 257, 511 and 1,024 samples.
- The 15 Phase 07 presets measured a 3.45 dB RMS spread and a maximum
  measured peak of 0.192 FS into the limiter on the held-note fixture.
- The VST3 SDK host passed MIDI onset/release, isolation and latency with
  disabled, mono and stereo sidechains at 44.1, 48 and 96 kHz. Latencies
  were 616, 655 and 1,135 samples. Pluginval passed strictness 10, including
  editor lifecycle, automation, state and parameter fuzzing.
- The callback benchmark used Windows Release on an AMD Ryzen 9 7950X,
  stereo, 48 kHz, 128-sample blocks and 15,000 blocks per case. The same
  active DSP chain took 201.59 microseconds per block (7.56% of real time)
  at neutral and 264.34 microseconds per block (9.91%) with all 13 macro
  controls mapped and 13 LFO routes active. Separate worker CPU is outside
  the callback measurement. Validation logs are under
  `build/validation-tools/phase07/`.
- Updated `README.md`, `ARCHITECTURE.md` and `MIGRATION.md` with profile
  behavior, update rates, summation limits and preset compatibility.

## Pending checks and publication

- Native DAW routing, Standalone audio-device playback, and macOS VST3,
  AU and Standalone builds remain outside the Windows verification.
- Next publication step after approval is to push the Phase 07 commit to
  `origin/main`. The push triggers Graphify. Compare the promoted graph SHA
  with the pushed commit and record the result. Live Phase 07 Graphify
  token data is unavailable.

# Phase 06 checkpoint

## Milestones

- **Exploration.** Read the repository instructions, README, architecture,
  migration and existing checkpoint. The ReverseGhast Graphify query
  matched checkout b608a3b743d7038afa8cfc28e3b2180d077ab97d and reported
  1,346 context tokens and 2,343 served tokens. Verified the parameter reader,
  MIDI rendering, kick clock, existing ramps and scratch buffers in source.
- **Core DSP and state.** Added the source bank, curve compiler, route
  exchange, destination registry and visualization in Source/Modulation.*
  and Source/DSP/Modulation*.*. Integrated PluginProcessor, SynthParameters,
  MonoVoice, Oscillator, SynthEnvelopes, KickBassEngine, KickTiming and
  LoudnessEngine. Reused MotionTiming, the kick playhead and triggers,
  coefficient design and history, and the existing per-module ramps.
  The original DSP suite passed after integration.
- **Editor, factory and verification.** Added ModulationDisplay, six factory
  presets and dedicated source and processor tests. Updated CMake, README,
  architecture and migration. The registry classifies 17 audio-rate,
  271 control-rate and 10 event-latched destinations. The other 223
  parameters have exclusion reasons.

## Verification

- Built Windows x64 Release VST3, Standalone and ReverseGhastTests using
  Visual Studio 2026 and JUCE 8.0.14 at A:/JUCE. CTest passed at 44.1, 48
  and 96 kHz. The new fixtures cover 1 to 8,192 samples per processor block,
  64 concurrent routes, route replacements from a separate writer,
  logarithmic cancellation, MIDI and kick offsets, curve replacement,
  envelope loops, seeded sources, state and older presets. The six new
  patches rendered identically after restoration across different block
  partitions, peaking at 0.363 FS before the limiter on the held MIDI 45
  fixture. CTest also rendered all 20 development modulator panels and
  the matrix.
- The VST3 SDK smoke host verified sample-aligned MIDI, sidechain isolation
  with disabled, mono and stereo inputs, and unchanged reported latency
  (616, 655 and 1,135 samples at 44.1, 48 and 96 kHz). Pluginval passed
  strictness 10, including state, editor lifecycle, automation and fuzzing.
  Logs are in build/validation-tools/phase06/.
- On the AMD Ryzen 9 7950X, Windows Release, 48 kHz stereo with 128-sample
  blocks, the 15,000-block callback benchmark measured 27.19 microseconds
  per block (1.02% of real time) with an empty matrix and 80.90 microseconds
  (3.03%) with 64 routes. This is callback wall time using the default plugin
  processing chain, excluding separate worker-thread CPU.

## Remaining checks and publication

- Standalone audio-device playback, DAW sidechain routing, and the macOS
  VST3, AU and Standalone builds still need native-host verification.
- Graphify exposes no refresh for local commits. Its repository help confirms
  that an authorized push triggers indexing. The promoted SHA remains
  b608a3b743d7038afa8cfc28e3b2180d077ab97d. After authorization, push the
  Phase 06 commit and compare its SHA with the promoted index.


# Phase 05 checkpoint

## Milestones

- **Exploration.** Read the repository instructions and Phase 04 documentation.
  Graphify MCP for `alkarpone/ReverseGhast` matched checkout
  `9e205f6563ac898695df6b2d6ab214f6721dcfe7`. The promoted graph had 1,675
  nodes, 2,776 edges and 98 communities. The scoped architecture query
  reported 1,142 context tokens and 1,982 served tokens. Verified the
  processor, stem routing, crossover, follower, delay and spectrum in source.
- **DSP and integration.** Added the kick bus, detector, MIDI/PPQ/preview
  triggers, fixed and adaptive shaping, independent stem gains and three-band
  ducking. Added phase controls, asynchronous collision analysis, spectral
  cuts and synthesized and WAV/AIFF kick preview. Modified `PluginProcessor`,
  `MonoVoice`, `LoudnessEngine` and CMake. The five new DSP implementation
  files live in `Source/DSP/`. Reused `ThreeBandCrossover`, `FixedDelay`,
  `SpectrumAnalysis`, `StageTime`, `BiquadCoefficients`, `BiquadHistory`
  and `Follower`.
- **Controls and state.** Added 106 version-4 APVTS parameters, editable
  recovery breakpoints, an external sample reference, six synthesized
  factory test sounds and the development editor's Kick & Bass tab.
  Changes are in `KickParameterList.inc`, `KickParameters.cpp`,
  `SynthParameters`, `FactoryPatches`, `KickBassDisplay` and `PluginEditor`.
- **Windows builds and VST3 bus smoke.** Windows x64 Release produced VST3
  and Standalone. The VST3 SDK host confirmed an auxiliary input with
  activation off by default. It exercised disabled, mono and stereo layouts,
  input isolation, MIDI note-on/off and host latency at 44.1, 48 and 96 kHz.

## Verification

- Windows x64 Release used Visual Studio 2026 and the shared JUCE 8.0.14
  checkout. CTest passed at 44.1, 48 and 96 kHz, with processor blocks from
  1 to 12,000 samples and bounded internal chunks. `Tests/KickBassTests.cpp`
  exercises detector timing and quiet rearm, four recovery curves and
  custom coordinates, retriggering, adaptive tail bounds, independent
  sub and band gains, reconstruction, phase and latency, MIDI and grid
  triggers, loops and transport stop. It also checks preview routes,
  WAV/AIFF loading, state round trips, unavailable files and sidechain
  input isolation. The existing suite checks the previous presets and
  renders all 12 new editor pages.
- The spectral fixture measured 0.96 overlap and a 7.00 dB cut with a
  7 dB ceiling. Its 62 Hz reference was estimated at 61.64 Hz. The phase
  fixture recovered 3.67 ms and inverse polarity from a 3.75 ms test
  displacement.
- The VST3 SDK host checked disabled, mono and stereo auxiliary layouts.
  At 44.1, 48 and 96 kHz the plugin reported 616, 655 and 1,135 samples,
  respectively, and MIDI playback and release stayed sample-aligned.
  Pluginval 1.0.4 passed strictness 10 including editor lifecycle,
  bus activation, state and fuzzing all 521 parameters. The successful run
  took 56 seconds and used a 90-second timeout after the initial timeout.
  Logs are in `build/validation-tools/phase05/`.

## Performance

Windows x64 Release on AMD Ryzen 9 7950X, 48 kHz stereo, 128-sample
blocks. The measurements include the instrument and its default Phase 03
and 04 paths. They report callback wall time as a percentage of the audio
duration, excluding separate analysis-worker CPU.

| Configuration | Time / real time |
| --- | ---: |
| Phase 05 bypassed | 1.02% |
| Fixed and adaptive | 1.23% |
| Fixed, adaptive and bands | 1.92% |
| Fixed, adaptive, bands and spectral analysis enabled | 1.95% |

## Remaining host checks and publication

- Ableton Live is installed. DAW sidechain routing and Standalone audio
  device playback require a native host session. AU and macOS VST3 and
  Standalone builds require macOS.
- FFT-driven ducking responds on analysis-frame and worker scheduling
  timescales. Fixed, adaptive and band ducking operate at audio rate.
  The phase comparison uses mono waveform folds, and its suggested delay
  is constrained to the available 0–10 ms bass-delay range.
- Five Graphify calls were made. Its last promoted SHA is still
  `9e205f6563ac898695df6b2d6ab214f6721dcfe7`. The repository help confirms
  that a push triggers reindexing. The next publication step is to push
  the Phase 05 commit after authorization, then compare its SHA with the
  promoted Graphify index.

# Phase 04 checkpoint

## Exploration and implementation

- Read repository instructions and Phase 03 documentation. Graphify MCP for
  `alkarpone/ReverseGhast` reported 1,068 nodes, 1,651 edges and 66
  communities. Its promoted SHA matched checkout
  `e8775eeb19178ea01c375415464be613be608e68`. The architecture query
  reported 1,649 context tokens and 2,767 served tokens. Verified the
  routing, parameter layout, editor and reusable DSP in source.
- Split the Phase 03 handoff into phase-aligned main and protected-sub
  stems. The separate sub receives the matching multiband all-pass and
  exciter delay, then rejoins the main signal once before the clipper.
  The synthesis envelope and pitch follow the Phase 03 transport delay.
- Added eight-band parametric and dynamic EQ, an asynchronous resonance
  suppressor, multiband and glue compression, a transient shaper, harmonic
  exciter, stereo imager, 4× clipper and sample-peak limiter in
  `Source/DSP/`. Shared primitives are in `FilterPrimitives.h` and
  `ProcessingControls.h`.
- Updated `PluginProcessor`, `SynthParameters`, `LoudnessParameters`,
  `PluginEditor`, `FactoryPatches` and CMake. The 243 new parameter IDs
  bring the total to 415. The ten development pages expose the new
  controls and meters, and the factory picker includes six new patches.
- Reused the JUCE coefficient designer extracted from Phase 03 tone EQ,
  the migrated `ThreeBandCrossover`, `Waveshapers`, BassMutator hard
  clipping, the migrated soft-clip curve and the existing spectrum FFT.
  The PhaseScar directory is outside the changes.
- Updated `README.md`, `ARCHITECTURE.md` and `MIGRATION.md`.

## Verification

- Windows x64 Release, Visual Studio 2026 and external JUCE 8.0.14.
  Built VST3 with module metadata, Standalone and the CTest executable.
- CTest passed at 44.1, 48 and 96 kHz. `Tests/LoudnessTests.cpp` uses
  sine waves, impulses and deterministic sweep/noise input. It measures
  EQ response, detector selectivity, sustained resonance tracking,
  multiband reconstruction, compressor timing and reduction, transient
  response, stereo folding, sub preservation, harmonic parity,
  oversampling, clipper and limiter ceilings, lookahead and wet/dry
  timing. It also exercises variable chunk lengths, extreme automation
  and silence. The synthesis and distortion tests cover MIDI timing,
  reverse buildup, state compatibility, exact preset restoration with
  the asynchronous worker bypassed, and rendering the development pages.
- The six new patches measured a 2.31 dB RMS spread on the same held MIDI
  note 45. Maximum peak before the limiter was 0.390 FS. This deterministic
  comparison bypassed the asynchronous suppressor, which has its own live
  worker test. The 4× clipper reduced the folded fifth by 48.48 dB versus
  native-rate hard clipping in the 7 kHz test.
- The VST3 SDK host verified sample-aligned MIDI onset and release and
  reported 616, 655 and 1,135 samples at 44.1, 48 and 96 kHz. The exciter
  and clipper contribute 110 samples, distortion contributes 65, and the
  limiter adds `ceil(sampleRate * 0.010)`. The host latency is fixed under
  automation and bypass. Pluginval 1.0.4 passed strictness 10, including
  the editor, state and parameter automation checks. Validation logs are under
  `build/validation-tools/phase04`.

## Performance

Release, AMD Ryzen 9 7950X, 48 kHz stereo, 128-sample blocks. Each isolated
run includes the Phase 04 callback transport and metering. Values are
callback wall time as a percentage of the audio duration and exclude
separate worker-thread CPU accounting.

| Configuration | Time / real time |
| --- | ---: |
| Phase 04 bypassed | 0.38% |
| Eight static EQ bands | 1.04% |
| Eight dynamic EQ bands | 1.37% |
| Resonance suppression | 0.77% |
| Multiband compressor | 1.18% |
| Transient shaper | 0.67% |
| Glue compressor | 0.47% |
| Harmonic exciter | 1.25% |
| Stereo imager | 0.46% |
| Clipper | 1.60% |
| Limiter | 0.52% |
| Full Phase 04 | 4.12% |
| Instrument and Phase 03 at 4× | 10.19% |
| Full instrument with Phase 03 at 4× and Phase 04 | 12.80% |

## Known limits and next step

- The limiter measures sample peaks and the loudness meter reports RMS.
  True-peak and LUFS measurement are outside this implementation.
- Accelerated offline renders can outrun the asynchronous resonance
  worker. Stale cuts release instead of holding the previous analysis
  indefinitely.
- Standalone audio-device playback and macOS VST3, AU and Standalone
  validation remain pending.
- The post-implementation Graphify status still returned the Phase 03
  SHA, `e8775eeb19178ea01c375415464be613be608e68`. The Phase 04 index
  requires a push to the connected GitHub repository.
  Publication awaits authorization. After a push, compare the promoted
  Graphify SHA with the published commit and check the new
  `LoudnessEngine` relationships.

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

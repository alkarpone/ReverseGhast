# Phase 03 checkpoint

## Completed

- Read AGENTS, architecture and migration notes. Explored the foundation
  graph at `55624a7` and resumed on the newly promoted Phase 02 graph at
  `8dfcb4c61dcd8af0c8407a92d4a1116768638db4`, which matched checkout HEAD.
  Graphify reported 795 nodes, 1,165 edges and 38 communities. Verified the
  mono voice, MIDI, APVTS, editor and analysis entry points in source.
- Implemented twelve algorithms, two serial stages per band, pre/post EQ,
  global distortion, selectable envelope placement, three sub modes, fixed
  latency oversampling, gain matching, DC blocking and peak safety.
- Added the Distortion editor with eight control pages, attachment-backed
  controls, transfer and crossover plots, a spectrum and input/band/output
  metering. Added six distortion patches to the factory list.
- Kept the shared external JUCE build and the original PhaseScar project
  outside the changes.

## Modified files

- DSP and voice routing in `Source/DSP/DistortionEngine.h`,
  `DistortionEngine.cpp`, `DistortionAlgorithms.cpp`, `ThreeBandCrossover.h`,
  `ThreeBandCrossover.cpp`, `MonoVoice.h` and `MonoVoice.cpp`.
- Plugin integration in `Source/PluginProcessor.h`, `PluginProcessor.cpp`,
  `SynthParameters.h`, `SynthParameters.cpp`, `PluginEditor.cpp` and
  `FactoryPatches.cpp`.
- CMake and test registration in `CMakeLists.txt`, with verification in
  `Tests/DspTests.cpp`, `Tests/SynthTests.cpp` and `Tests/DistortionTests.cpp`.
- Updated `README.md`, `ARCHITECTURE.md` and `MIGRATION.md`.

## Reuse

The engine uses the migrated Linkwitz–Riley crossover and all-pass,
`Waveshapers`, BassMutator's `Distortion` curves, and the quantisation and
sample-and-hold techniques from `TextureProcessor`. The tone stages use the
migrated EQ coefficient design patterns. Live analysis reuses `MeteringData`,
`SpectrumFifo` and `SpectrumAnalysis`.

## Verification

- Windows x64 Release with Visual Studio 2026 and external JUCE 8.0.14.
  VST3 with generated module metadata, Standalone and CTest binary built.
- CTest passed at 44.1, 48 and 96 kHz. Tests cover transfer curves, the
  sample-rate reducer, reconstruction, oversampling phase and latency,
  wet/dry alignment, tone response, sub protection, DC removal, compensation,
  extreme automation, silence, state, sample-timed MIDI and reverse-envelope
  placement. The editor's distortion pages rendered in the test. The six
  patches had approximately 5.0 dB RMS spread on the same held MIDI 45 note
  and stayed below 0.85 FS peak.
- VST3 SDK host smoke passed at 44.1, 48 and 96 kHz, including the 65-sample
  latency and the sample-positioned note-on and note-off. Pluginval 1.0.4
  passed strictness 10. Host logs are under `build/validation-tools/phase03`.
- Reconstruction error was at most 0.00864 dB at the tested frequencies.
  Matched oversampling paths were within 0.074 base-rate samples of native
  phase delay from 25 Hz to 2 kHz at the measured frequencies.

The Release benchmark used the AMD Ryzen 9 7950X, 48 kHz stereo, 128-sample
blocks, two active stages per band and the global stage. The alias test used a
separate coherent 7.254 kHz hard-clipping tone and measured the folded fifth
relative to the fundamental.

| Oversampling | DSP time / real time | Folded fifth |
| --- | ---: | ---: |
| Off | 1.54% | −15.37 dBc |
| 2x | 3.96% | −91.89 dBc |
| 4x | 7.98% | −91.82 dBc |
| 8x | 15.73% | −91.72 dBc |

## Pending checks

- Standalone audio-device playback and macOS VST3/AU/Standalone host checks.
- Graphify's repository help confirms indexing follows a push. The last
  verified promoted graph was the Phase 02 revision `8dfcb4c`. The current
  session does not expose the Graphify MCP tools for the post-push check.

When the Graphify tools are available, compare the promoted SHA with the
published Phase 03 commit and verify `DistortionEngine`, `distortionTransfer`
and their processor and test edges.

# Architecture

| Area | Responsibility |
| --- | --- |
| `CMakeLists.txt` | Owns the JUCE integration, instrument metadata, format targets and CTest registration. |
| `Source/PluginProcessor.*` | Owns the instrument buses, parameter state, voice and output telemetry. Renders each audio span up to the next MIDI event, then dispatches the event at its sample offset. |
| `Source/SynthParameters.*` | Defines 172 stable APVTS parameters and converts cached atomic values to voice and distortion settings. |
| `Source/PluginEditor.*` | Provides the synthesis and distortion controls, envelope and transfer previews, crossover display, peak meters, waveform and spectrum. |
| `Source/FactoryPatches.*` | Applies eleven complete parameter sets. Each starts from the same defaults and applies its own overrides. |
| `Source/DSP/DistortionEngine.*` | Owns pre/post tone shaping, matched crossover paths, distortion stages, sub protection, oversampling and output transport. |
| `Source/DSP/DistortionAlgorithms.cpp` | Defines the stateless transfer functions used by the engine and editor. |
| `Source/DSP/` | Contains the instrument DSP and reusable migrated processing, modulation and analysis components. |
| `Tests/` | Covers the processor contract, migrated DSP and analysis, synthesis, timing, MIDI, automation, state and Phase 03 distortion. |

The shared CMake target is `ReverseGhast`. JUCE builds `ReverseGhast_VST3` and
`ReverseGhast_Standalone` on Windows and macOS, and `ReverseGhast_AU` on
macOS. The manufacturer code is `RgAu`, the plugin code is `RvGh`, and the
bundle ID is `com.alkarpone.reverseghast`. The AU uses the Music Device type.

## Synthesis and routing

```text
Oscillator A + Oscillator B -> resonant filter -> main pre/post-envelope taps
Sub oscillator              -> independent amplitude envelope -> mono sub tap
Main + optional sub drive -> pre EQ -> LOW/MID/HIGH, each A -> B -> sum -> global drive
                            -> post EQ -> main overlap attenuation -> add aligned protected sub
                            -> distortion trim -> oversampling output -> master -> peak safety
```

- `Oscillator` supports sine, triangle, saw, square, pulse and noise. It uses
  PolyBLEP at value discontinuities and PolyBLAMP at triangle corners. The
  main oscillators each have up to seven detuned lanes with stereo panning.
  Reset starts phases at the specified offset and restores deterministic noise
  seeds. Reset can be disabled or limited to the first note in a phrase.
- `MonoVoice` owns the oscillator and envelope histories. It tracks held
  notes across MIDI channels and selects the last, lowest or highest pitch.
  Legato keeps the current envelopes and phases on overlaps. Retrigger mode
  starts a new pitch sweep, with separate oscillator and reverse envelope
  retrigger controls. Glide is linear in semitones, with off, legato-only and
  always modes. The voice joins output across note changes with a 2.5 ms
  smooth correction and honors All Notes Off per MIDI channel.
- `ReverseEnvelope` processes delay, rise, hold, fade, sustain and release.
  Rise shape is read at trigger. Stage times and host tempo can update in
  flight while retaining normalized progress. A 2 ms minimum rise, fade
  and release protects zero-time transitions. The sub can use a separate
  instance with the main settings or its own rise, curve, sustain and
  release. In independent mode it starts immediately and reaches the
  sub sustain level after the minimum fade.
- `PitchEnvelope` waits through its start delay, approaches the signed
  pitch amount over up to 2 ms and returns to the note pitch using its
  curve. Per-oscillator depths scale that modulation. Both envelope time
  modes support milliseconds, and the synced stages share `MotionTiming`
  subdivisions. Tempo outside 1–1000 BPM or absent tempo falls back to 120.
- `SynthFilter` wraps JUCE's state-variable TPT filter for resonant low-pass,
  high-pass and band-pass responses. It crossfades response changes and
  bypass. Its cutoff takes key tracking relative to MIDI note 48 and bipolar
  modulation in octaves from the main reverse envelope.
- `VoiceFrame` exposes stereo main taps, a mono sub tap and envelope values
  before the master gain. Stereo output adds the same protected sub sample to
  both channels. Mono output averages the final stereo pair.

## Distortion

The LOW, MID and HIGH sections each have serial Stage A and Stage B. Stages
share a bounded transfer interface, smoothed gains and wet mix, and a 5 Hz
wet-path DC blocker. Stage bypass and algorithm changes ramp through the
local dry signal. Each band can bypass its processing while preserving its
share of the crossover response. Solo and mute work after band processing.
The three-band splitter reuses the migrated fourth-order Linkwitz–Riley
topology. It all-passes LOW at the upper cutoff so the linear band sum is flat
in magnitude. Cutoff changes ramp over 20 ms while enforcing at least a
1.5:1 ratio. The pre/post EQ uses second-order JUCE coefficient designs and
double-precision filter histories, with an independent blend for each filter.

In POST placement the envelope shapes the input drive. In PRE placement a
shared output VCA accounts for the two independent envelopes when sub
protection is Off. The voice supplies the original, sample-positioned
envelopes and note transitions once. The clean sub uses a matched pair of
crossover all-passes and the complementary protection low-pass. PROTECT
blends between the main all-pass and its high-pass as overlap attenuation
increases. REBUILD uses the main high-pass. OFF keeps a 100 Hz all-pass on
the main path so protection changes can ramp continuously. The clean sub
bypasses the EQ, band and global drive stages and main gain compensation.
Nonlinear shaping and enabled EQ can change the relative phase of content
they generate or filter.

Off, 2x, 4x and 8x lanes are all prepared before playback. The oversampled
lanes use JUCE equiripple half-band FIR filters around one processing graph.
The engine pads every lane and the dry output to the same 65 base-rate
samples. The host sees fixed latency and the master gain follows the same
delay. A ratio change warms the next lane for 40 ms and crossfades for 20 ms.
Global bypass fades to a latency-matched direct voice. During that fade the
direct and crossover paths have different phase responses, which can briefly
colour the blend. The input safety check sanitizes invalid samples, internal
levels are bounded, and the final sample-peak guard starts at 0.94 FS.

Gain compensation measures gated, paired average energy before and after the
main processing chain. It holds its gain through low-envelope sections and
limits the correction to the user-selected range. Manual distortion trim
applies to the recombined wet output, then the delayed instrument master gain
sets the final level. The rate reducer clocks its sample-and-hold in base-rate
units. Its transfer preview shows the instantaneous drive curve.

## Parameters and real-time processing

The `ReverseGhastState` XML root and JUCE binary XML format are unchanged.
The original parameter IDs retain version hint 1. Phase 03 adds version-hint-2
IDs. States created before Phase 03 obtain the new defaults with global
distortion bypassed.
The host can automate all parameters. Voice settings use actual units and
cached raw parameter atomics rather than querying the state tree on the
audio thread. Continuous pitch, phase, gain, width, velocity, filter and
unison changes use sample ramps. Waveform and filter mode changes crossfade.
Curve selections take effect at envelope trigger. The factory picker applies
complete parameter sets on the message thread. Host state stores the actual
settings, including edits made after selecting a patch.

The voice uses fixed-size note and oscillator storage with filter histories
allocated during preparation. The processor reduces arbitrary block sizes to
bounded scratch chunks while keeping MIDI offsets sample-accurate.
The callback parses short MIDI messages directly and consumes the buffer
without copying variable-length messages. It guards against denormals and
nonfinite output. `MeteringData` publishes atomics and `SpectrumFifo` passes
a mono output mix to one UI consumer. The FIFO storage is allocated once and
stays fixed through host re-preparation. The display feeds the same stream to
the waveform and `SpectrumAnalysis` FFT on the message thread.

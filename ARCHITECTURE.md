# Architecture

| Area | Responsibility |
| --- | --- |
| `CMakeLists.txt` | Owns the JUCE integration, instrument metadata, format targets and CTest registration. |
| `Source/PluginProcessor.*` | Owns the instrument buses, parameter state, voice and output telemetry. Renders each audio span up to the next MIDI event, then dispatches the event at its sample offset. |
| `Source/SynthParameters.*` | Defines the 69 stable APVTS parameters and converts cached atomic values to a voice settings snapshot. |
| `Source/PluginEditor.*` | Provides parameter attachments, a reverse envelope preview, peak meter and a waveform pulled from the FIFO on the message thread. |
| `Source/FactoryPatches.*` | Applies five complete, reproducible parameter sets. Each starts from the same defaults and applies its own overrides. |
| `Source/DSP/` | Contains the instrument DSP and reusable migrated processing, modulation and analysis components. |
| `Tests/` | Covers the processor contract, migrated DSP and analysis, and Phase 02 synthesis, timing, MIDI, automation and state. |

The shared CMake target is `ReverseGhast`. JUCE builds `ReverseGhast_VST3` and
`ReverseGhast_Standalone` on Windows and macOS, and `ReverseGhast_AU` on
macOS. The manufacturer code is `RgAu`, the plugin code is `RvGh`, and the
bundle ID is `com.alkarpone.reverseghast`. The AU uses the Music Device type.

## Synthesis and routing

```text
Oscillator A + Oscillator B -> resonant filter -> main reverse envelope -> main L/R
Sub oscillator              -> independent amplitude envelope           -> mono sub
main L/R + mono sub         -> master gain                             -> audio, peak and waveform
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
- `VoiceFrame` exposes the stereo main and mono sub separately before the
  master gain. Stereo output adds the same sub sample to both channels.
  Mono output averages the two main channels and adds the sub once.

## Parameters and real-time processing

The `ReverseGhastState` XML root and JUCE binary XML format are unchanged.
The host can automate all parameters. Voice settings use actual units and
cached raw parameter atomics rather than querying the state tree on the
audio thread. Continuous pitch, phase, gain, width, velocity, filter and
unison changes use sample ramps. Waveform and filter mode changes crossfade.
Curve selections take effect at envelope trigger. The factory picker applies
complete parameter sets on the message thread. Host state stores the actual
settings, including edits made after selecting a patch.

The voice uses fixed-size note and oscillator storage with filter histories
allocated during preparation. It processes arbitrary block lengths in place.
The callback parses short MIDI messages directly and consumes the buffer
without copying variable-length messages. It guards against denormals and
nonfinite output. `MeteringData` publishes atomics and `SpectrumFifo` passes
a mono output mix to one UI consumer. The FIFO storage is allocated once and
stays fixed through host re-preparation. `SpectrumAnalysis` remains available
for an off-thread FFT. The development editor uses the time-domain FIFO
samples directly.

The migrated clipping, distortion, crossover and band processors remain
available for future processing stages.

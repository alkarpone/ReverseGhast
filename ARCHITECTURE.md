# Architecture

| Area | Responsibility |
| --- | --- |
| `CMakeLists.txt` | Owns the JUCE integration, instrument metadata, format targets and CTest registration. |
| `Source/PluginProcessor.*` | Owns the instrument buses, parameter state, voice and output telemetry. Renders each audio span up to the next MIDI event, then dispatches the event at its sample offset. |
| `Source/SynthParameters.*` | Defines 534 stable APVTS parameters and reads cached atomics for the instrument and downstream engines. |
| `Source/PluginEditor.*` and `Source/KickBassDisplay.*` | Provide section navigation, parameter panels, editable recovery, processing meters and analysis displays. |
| `Source/EditorHelp.*` | Supplies parameter and modulator help and shared editor metadata. |
| `Source/FactoryPatches.*` | Applies 44 complete parameter sets, including 15 Smart Macro setups. Each starts from the same defaults and applies its own overrides. |
| `Source/Modulation.*` | Owns the destination registry, matrix, modulation state and telemetry. |
| `Source/SmartMacros.*` and `Source/SmartMacroDisplay.*` | Define macro mappings, profiles, preset data and the Smart Macros development page. |
| `Source/PatchVariation.*` | Applies seeded changes and manages the per-instance mutation and A/B history outside audio processing. |
| `Source/DSP/Kick*.{h,cpp}` | Owns detection, PPQ timing, kick preview, alignment, ducking and asynchronous dual-signal analysis. |
| `Source/DSP/DistortionEngine.*` | Owns pre/post tone shaping, matched crossover paths, distortion stages, sub protection, oversampling and output transport. |
| `Source/DSP/LoudnessEngine.*` | Owns Phase 04 processing order, sub alignment, sample transport and output telemetry. |
| `Source/DSP/DistortionAlgorithms.cpp` | Defines the stateless transfer functions used by the engine and editor. |
| `Source/DSP/` | Contains the instrument DSP and reusable migrated processing, modulation and analysis components. |
| `Tests/` | Covers the processor contract, migrated DSP and analysis, synthesis, timing, MIDI, automation, state, distortion and loudness. |

The shared CMake target is `ReverseGhast`. JUCE builds `ReverseGhast_VST3` and
`ReverseGhast_Standalone` on Windows and macOS, and `ReverseGhast_AU` on
macOS. The manufacturer code is `RgAu`. The release version determines the
product name, plug-in code and bundle ID. Version 0.6 uses `ReverseGhast0.6`,
`R060` and `com.alkarpone.reverseghast.v060`. The AU uses the Music Device
type. Windows deployment copies each version to its own VST3 bundle in the
configured destination.

## Editor navigation and help

The development editor owns the section and module selections, viewport
positions and disclosure state for its lifetime. Each parameter row uses
its original APVTS attachment, including the duplicate quick controls in
Overview. Macro knobs share the same base parameters across Overview and
Macros. Search is built from parameter specifications and selects the
corresponding section, panel and control.

Editor metadata links contextual help to a parameter ID, where applicable.
The message thread reads base values and published effective previews.
When the modulation configuration revision changes, it builds the set of
assigned destinations from an editable configuration copy. Audio-thread
DSP and parameter state formats are independent of editor preferences.
JUCE exposes automation eligibility and optional host parameter actions.
The editor cannot infer existing automation lanes or their playback state
through this interface.

## Synthesis and routing

```text
Oscillators A/B -> synth filter -> main pre/post-envelope taps
Sub oscillator  -> independent envelope -> mono sub tap
                            |
                      Smart Distortion
                      /              \
 Master-scaled main stem          Master-scaled protected mono stem
   EQ and dynamic EQ               |
   Resonance Suppressor            |
   Multiband Compressor           matching crossover all-pass
   Transient Shaper                |
   Glue Compressor                 |
   Harmonic Exciter               matched exciter delay
   Stereo Imager                   |
                      \              /
               Stem phase and independent stem gains
                            |
          Reintegration -> Band ducking -> Spectral ducking
                            |
                Optional generated preview added
                            |
                  4x Clipper -> Sample-Peak Limiter -> Stereo or Mono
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
samples. The distortion stage contributes a fixed delay, and master gain follows the same
delay. A ratio change warms the next lane for 40 ms and crossfades for 20 ms.
Global bypass fades to a latency-matched direct voice. During that fade the
direct and crossover paths have different phase responses, which can briefly
colour the blend. The input safety check sanitizes invalid samples, internal
levels are bounded. The legacy sample-peak guard starting at 0.94 FS is the
limiter bypass transfer at the end of Phase 04.

Gain compensation measures gated, paired average energy before and after the
main processing chain. It holds its gain through low-envelope sections and
limits the correction to the user-selected range. Manual distortion trim and the delayed instrument master gain apply equally
to the main and protected stems before the Phase 04 handoff. The rate reducer clocks its sample-and-hold in base-rate
units. Its transfer preview shows the instantaneous drive curve.

## Dynamics and loudness

- The eight-band EQ shares Phase 03's JUCE coefficient designer. Frequency,
  gain and Q ramp through stable designs on a 16-sample control interval,
  and filter topology and routing changes crossfade. Pass slopes cascade
  up to four biquads. The dynamic bell and shelves use a band-pass detector
  in the selected stereo, Mid, Side, Left or Right domain. Downward gain
  follows energy over threshold and upward gain adds bounded gain below
  threshold with a quiet-input gate.
- The resonance suppressor captures paired 2,048-sample blocks and pitch
  ranges. An independent worker analyzes each channel using the reused
  Hann-window FFT and selects up to three persistent peaks from local
  spectral prominence. It protects the first three pitch-aligned harmonics,
  and stable higher harmonics receive less attenuation. The callback
  applies bounded, slewed bell cuts. Two fixed-capacity SPSC queues carry
  input frames and results. The producer drops frames if the worker falls
  behind, and stale cuts release. This also applies during accelerated
  offline export, where attenuation can depend on worker scheduling. The
  factory parameter sets remain fully serializable.
- The multiband and glue compressors share a soft-knee gain computer
  with independently smoothed detector and gain stages. Upward
  compression is available on the multiband bands. The multiband sum and
  its protected-sub copy use the same fourth-order Linkwitz–Riley
  topology. It preserves magnitude when summed, with a matching all-pass
  phase shift on the sub. Global bypass crossfades to direct, which changes
  phase near the crossover during the transition. Solo and mute govern
  the main bands. The separate sub remains in the output.
- Reverse transient shaping uses delay-aligned synthesis envelope stages.
  Excitation adds an even, odd or mixed filtered residual from the shared
  saturation curves at 2×. The imager processes the main side signal
  above its mono crossover using low/mid/high widths and bounded all-pass
  decorrelation. Neutral balance and Mid/Side balance preserve the mono
  fold. The Phase 03 **Off** protection mode includes the oscillator sub in
  the main stem. With Phase 03 bypassed, the original dry sub takes the
  protected path.
- The clipper runs at 4× and offers a continuous soft knee, hard clipping
  and asymmetric clipping with DC removal. Its dry path has the same
  delay as the wet path. The output ceiling applies to the wet path before
  the dry/wet blend. The peak limiter uses a fixed 10 ms audio delay,
  adjustable detector lookahead and a sample ceiling backstop. At steady
  settings, its active output respects the selected sample ceiling. Final
  nonlinear stages can generate stereo intermodulation after the mono
  sub has been added. The limiter reports sample-peak gain reduction.
- Host latency is `175 + ceil(sampleRate * 0.010)` samples. The fixed 175
  includes 65 from Phase 03 and 110 from the exciter and clipper. All bypass
  paths preserve that latency. Base-rate sample-aligned voice timing enters
  Phase 04 after a 65-sample delay. The synthesis and distortion order is
  independent of final loudness transport.

## Parameters and real-time processing

The `ReverseGhastState` XML root and JUCE binary XML format are unchanged.
The original parameter IDs retain version hint 1. Phase 03 adds version-hint-2
IDs. Phase 04 appends version-hint-3 IDs and Phase 05 appends version-hint-4
IDs. The custom recovery curve uses four ordered input and gain pairs
with fixed endpoints. They are regular automatable parameters. Preview
sample state stores an absolute file path in the XML root. Earlier states
restore the missing fields with the new modules bypassed and retain their
original parameter values.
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
the waveform and `SpectrumAnalysis` FFT on the message thread. A separate
atomic snapshot provides sample-peak and RMS levels, crest, Mid/Side levels,
correlation, clipping activity and module gain changes. DSP storage and
oversampling lanes are prepared before the callback.

## Kick & Bass processing

The JUCE instrument declares one optional Kick Sidechain input. The VST3
client explicitly tags it auxiliary, and MIDI plus mono or stereo output
remain available with the input disabled. The processor reads the sidechain
for a bounded chunk before writing output because JUCE can alias these
buffers. Stereo detection uses both channels. The host input never enters
the output sum. An audible internal preview joins after ducking and before
clipping and limiting. The combined monitor shows the bass alongside the
kick input for comparison.

The detector uses peak, RMS, transient contrast or a band-limited peak
envelope. A quieter rearm threshold, a minimum interval and consecutive
quiet samples reject oscillations in kick tails. Adaptive recovery can use
the filtered external tail, or the internal tail with Preview trigger and
detector routing enabled. MIDI events and PPQ grid points are evaluated at
their sample offsets. The host clock resets on a locate or restart. An
in-block loop boundary reschedules the grid from the loop start. MIDI still
sets the selected or held bass pitch. The voice owns the reverse envelope
and advances it once. The Volume Shaper owns a separate gain envelope.

The source stage time-aligns its kick control frames with the
distortion and exciter delay before shaping the bass. Polarity and the
user-selected 0–10 ms fractional fine delay apply to both bass stems.
Main and sub gains implement linked, main-only and protected-sub ducking.
The three-band stage works on the joined bass using the paired Linkwitz–Riley
split and low all-pass. Its dry path has zero extra processing delay.
The band split keeps magnitude coherent when all three bands are at unity.
Automating multiband global bypass blends the direct and all-pass responses.

The FFT and phase capture use a bounded single-producer FIFO. The audio
thread transmits time-aligned samples and reads five collision scores
from atomics. The consumer computes waveform snapshots, two Hann-window
spectra, band-limited energy and correlation. Low-frequency capture compares
a short range of positive bass delays and both polarities over the selected
window. The auto-cut stage uses up to five fixed-Q bells, smooths reductions
and limits aggregate depth. Stale scores decay. Analysis can lag in
accelerated offline renders. The bank does not introduce lookahead or change
the advertised latency of `175 + ceil(sampleRate * 0.010)` samples. Fine Delay
remains a musical offset.

Sample imports decode and build waveform peaks on a loader thread. It
publishes an immutable slot and waits for a slot other than the audio
reader's pinned slot before replacing data. File reads and disposal of
replaced samples stay outside the callback. Missing sample references
produce silence until the file can be loaded again.

## Internal modulation

Phase 06 adds 20 sources, 298 DSP destinations and 64 fixed-capacity routes.
Phase 07 adds 13 macro destinations to that registry. `mod::Config`
owns the editable settings and stable route IDs. The state root has
534 host parameters and a versioned `Modulation`
child, addressed by source and APVTS parameter IDs. Missing or unsupported
versions load defaults and an empty matrix. Invalid routes are dropped
and duplicate IDs are ignored. A route made unsafe by editing its
follower is retained in state and suspended until it is safe again.
Source parameters and curves are edited and compiled outside the audio
callback. The exchange of three fixed slots pins an immutable snapshot
for each host block. Writers are serialized outside the callback.

| Registry class | Destinations and behavior |
| --- | --- |
| Audio (17) | A and B level, fine tune, phase, pulse width, unison detune and spread, sub level and phase, main/sub kick phase offsets and master output. Per-sample offsets add to the existing oscillator and gain ramps with a 0.25 ms slew on the modulation itself. |
| Control (284) | Remaining applicable continuous synth, distortion, parametric/dynamic EQ, resonance, compressor, transient, exciter, imaging, clipper and kick settings, and the 13 macro inputs. This includes crossover targets, filter cutoff and resonance, distortion drive/shape/bias/mix/gain, sub protection, multiband ducking, spectral amount and phase fine delay. Targets update every 64 samples. Existing per-module ramps, coefficient intervals and ordered crossovers interpolate or bound changes. |
| Event (10) | Reverse envelope delay/rise/hold/fade/release, separate sub rise/release, pitch envelope delay/duration and voice glide. The voice samples these at note or rhythmic trigger boundaries and samples release timing on release. Fixed and adaptive kick shaper timing uses the latest control target at a kick trigger. Synced voice envelopes add timing modulation as an offset in milliseconds to their division. |
| Automation only (44) | Octave, semitone, unison voice count and kick note are discrete. All other Kick Detection, Kick Preview and sample settings can change trigger generation or source playback. Kick recovery point coordinates and spectral/resonance analysis bounds define shared ordered shapes or worker bands. Limiter lookahead changes the detector's delay tap. |
| Non-modulatable (179) | Discrete options and toggles control topology, routing, bypass, envelopes or timing modes. Kick phase capture HP/LP/window are analysis controls. Bus layout, allocation, oversampling and DSP hierarchy cannot be modulation destinations. |

`mod::destinations()` classifies every host parameter in APVTS order
and gives exclusions a reason. The registry also holds each destination's
bounds and modulation span. A route multiplies a shaped source sample by a
signed depth and an optional positive-only multiplier. Native polarity
preserves the source range. Explicit polarity selects the unipolar or
bipolar representation. Equal and opposite modulation in the same domain
cancels before clamping. Frequency routes sum in octaves, then parameter-domain
routes add Hz. Other destinations add in their original unit. A full-range
route uses up to 3 octaves, 12 dB (6 dB for Master Output), 350 ms, or half
the engineering-unit range, as applicable. Explicit frequency offsets use
up to a quarter of the Hz range, capped at 2 kHz. Parameter timing,
crossovers and protection stages retain their own DSP bounds.

At each control boundary, downstream DSP consumes the latest evaluated
source values. Per-sample evaluation applies sample-positioned MIDI and kick
events, advances active sources, adds audio-rate offsets and renders the
voice. Cold sources pause while unused. The selected preview source can
run without a route. Existing distortion, loudness and kick processing
keeps its order. Main oscillators and clean sub feed follower detectors one
sample later. The distorted bass tap is at the distortion stem handoff.
The processed bass tap follows imaging and precedes kick shaping and final
clipping. Both buffered taps are read 128 samples later, independent of host
block length. Sidechain reads the original input and preview reads its
internal waveform before audible mixing. A disconnected bus or unavailable
preview file yields zero contribution even for inverted followers.
Internal follower destinations must lie downstream of the detector tap.
Sources target DSP parameters or a macro input. A route multiplier reads
a source directly. The matrix never evaluates recursively.

Kick retrigger follows the selected Kick & Bass trigger source. Host clock sources use PPQ for tempo sync and detect starts, locates and
loop wraps. Host-retriggered Hz sources reset their local phase at those
boundaries. Missing timing falls back to local playback and 120 BPM when
tempo is absent. MIDI events follow the mono voice's selected note for key,
velocity and per-note pressure. Controller messages retain separate
channel values. Pitch bend is available to routes without altering the
original oscillator pitch behavior. Visualization publishes source position
and output plus a base/effective/range and signed contribution snapshot.
The development editor polls that data without audio-thread GUI access.

## Smart Macro evaluation

The nine signature and four user controls are 0–100% APVTS parameters.
Each macro has 12 fixed mapping slots. A mapping addresses a registered
continuous DSP parameter by ID. Audio, control and event destinations
retain their original DSP update rates. Macro-to-macro edges, structural
switches, topology changes and automation-only destinations are outside
the mapping registry. The original matrix may target a macro with any
source or multiplier whose tap precedes every enabled destination of
that macro. Mapping, profile or detector edits recheck those dependencies
and suspend unsafe routes until the route becomes valid again.

1. The host writes base parameters through APVTS. At each block boundary,
   the engine pins one immutable snapshot containing both the matrix and
   macros. The control grid runs continuously across host block boundaries
   while control work is active.
2. The existing source bank advances for active routes. On the control
   grid, the matrix evaluates incoming routes to each macro first. The
   macro input is its host base plus those routes, clamped to 0–100%.
3. Downstream macro targets are calculated from each destination's current
   APVTS base. The activation threshold maps the remaining travel to 0–1.
   The route then uses linear, cubic, logarithmic, smoothstep or a custom
   breakpoint response. Depth supplies signed polarity and scaling. The
   optional minimum contribution blends in continuously from zero. Endpoint
   amounts are in the destination's native units, or octaves for frequency.
   A directional limit prevents a mapping from pulling an already-outside
   base back toward its authored range.
4. Signed mapping contributions sum in fixed macro and slot order. The
   furthest active boundary in each direction and the destination's
   aggregate budget cap the sum. Frequency contributions from macros are
   summed in Hz after each mapping's optional octave conversion. The
   engine slews continuous macro offsets over a 12 ms time constant and
   adds them to the direct matrix result. Direct normalized frequency
   routes retain their octave sum before additive offsets. The final
   result is clamped to the registry range and enters the existing
   DSP ramps. Audio destinations interpolate at sample rate. Event
   destinations evaluate with the latest macro input at the scheduled
   note or rhythmic event. Kick Shaper timing still latches on a kick.
5. The processor reads effective values from the same existing parameter
   reader and oscillator modulation inputs. Internal changes never write
   back to APVTS. Zero inputs and inactive mappings contribute exactly
   zero. On profile changes, shared destinations slew to new offsets
   and removed continuous destinations ramp out.

The matrix publisher compiles chains of active mappings by destination
into the existing three snapshot slots. Callback storage and telemetry
are fixed-size. A macro with a zero base and no active incoming route
sleeps after any remaining offsets decay. The editor reads atomics for
base/effective values, direct signed contributions and the aggregate macro
contribution. The exciter records coefficient changes at their exact
input offsets and reapplies them at those offsets in its downstream
filter loop. This keeps modulated tone independent of chunk size.

| Macro | Classic Hardstyle mapping emphasis and representative limits |
| --- | --- |
| MASS | Up to +2.2 dB post low shelf and +1.7 dB on the 220 Hz EQ band, modest low and mid drive, parallel mid compression and harmonic excitation. Master trim moves down up to 1.4 dB. |
| RAGE | Low-threshold logarithmic mid drive, rising high drive, later Mid B mix and fold shape, exciter drive and clip input. Clip input begins at 55%. |
| SUB FORCE | Up to +17 points of sub level with a 58% mapping ceiling, mild clean-sub saturation, more overlap attenuation, less main-bass low output and low-band side energy. |
| GRIND | Mid B bias, shape and mix, a focused post-distortion bell and late High B texture. The patch can assign High B to bitcrush or sample-rate reduction. |
| PRESSURE | Lower mid/high and glue thresholds, higher mid/glue ratios, bounded parallel blends and slightly lower clip threshold. Dry attack and reverse buildup continue through the parallel paths. |
| WIDTH | Increases oscillator spread, mid/high side width, and limited decorrelation and M/S balance. The low side narrows and the dedicated mono sub stays outside the imager. |
| DARKNESS | Oscillator cutoff drops up to 1.8 octaves, the high shelf cuts up to 7 dB, and high excitation and distortion shape recede. A modest mid boost maintains definition. |
| PUNCH | Reverse peak shaping, less transient sustain, slower compressor attacks and faster kick-ducking attack on the next trigger. Voice envelope durations and divisions are preserved. |
| DESTRUCT | Cubic drive and shaping, progressively later bias, fold and High B texture, global wet drive and clip input. A bounded master reduction and the existing clipper/limiter provide headroom. |

Profile variants keep the signature roles. Modern Hardtechno adds stronger
upper-mid drive and kick depth. Industrial emphasizes bias and global
shaping. Dark Warehouse adds darker cutoff, restrained decorrelation and
slower glue release. Clean and Heavy increases overlap protection and
restrains the most destructive texture. Experimental uses a custom GRIND
curve and adds late global asymmetry. The source mapping table in
`SmartMacros.cpp` specifies the individual thresholds, depth, range
and curves. Profiles update signature lists without changing the user
lists or parameter bases.

Randomization and mutation work outside the callback. Their curated
palette uses triangular distributions with more weight near the centre,
and logarithmic sampling for frequency and wide timing ranges. Mutation
adds a bounded triangular displacement from the current patch. Scope
locks, parameter locks and preserve switches also filter eligible modulator
routes and their downstream macro destinations. Macro safety offsets can
still reduce master gain or narrow the low side while the matching base
parameters stay fixed. Explicit locks take precedence. Existing algorithms
and routing stay selected during generation. The original distortion gain
matcher, bounded macro trims and final output processors handle gain. A/B
and one-step mutation history stay in the current plugin session.

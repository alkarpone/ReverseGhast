# ReverseGhast GUI audit

## Sections and controls

The table describes the essentials visible first and the settings behind
**Advanced** where the panel uses it. Dedicated selectors and editing views
also provide progressive disclosure for options that do not use that toggle.

| Section and module | Purpose | Essential controls | Further controls and dependencies |
| --- | --- | --- | --- |
| Synthesis · Oscillator A and B | Main unison sources | Wave, level, octave, voice count, detune, spread | Semitone, fine, phase, phase reset, overlap reset and pulse width. Pulse width needs the pulse wave. Detune and spread need multiple voices. |
| Synthesis · Sub | Dedicated mono low end | Wave, level, octave, follow main envelope | Phase, phase reset and independent rise, curve, sustain and release. Separate stem processing depends on distortion sub protection. |
| Synthesis · Reverse Envelope | Builds the reverse note to a peak and shapes its tail | Time Mode, delay, rise, curve, hold, fade, sustain, release | Per-stage beat divisions in BPM Sync and overlap retrigger. |
| Synthesis · Pitch Envelope | Sweeps oscillators to the played pitch | Amount, Time Mode, delay, duration, curve | Synced divisions and separate A, B and Sub depths. |
| Synthesis · Filter | Changes the main oscillators' spectral balance | Mode, cutoff, resonance | Key tracking and reverse envelope depth. |
| Synthesis · Voice | Chooses how overlapping notes play | Trigger Mode, Glide Mode, Glide Time | Note priority and velocity sensitivity. Master Output also appears in Overview and Output. |
| Distortion · Chain | Splits and recombines drive, with selectable envelope placement | Bypass, oversampling, envelope placement, crossovers, output trim, gain compensation | Compensation strength, averaging and limit. |
| Distortion · Low, Mid and High | Two serial nonlinear stages per frequency band | Band bypass, algorithm, drive and bypass for stages A and B | Stage shape, bias, mix and output, plus band input, output, solo and mute. Bias is only effective on compatible algorithms. |
| Distortion · Global Drive | Full-band drive after band recombination | Bypass, algorithm, drive and mix | Shape, algorithm-dependent bias and output. |
| Distortion · Pre EQ and Post EQ | Pre EQ shapes which frequencies drive the nonlinear stages. Post EQ balances the resulting tone. | Filter switches, frequencies and shelf/peak gains | Mid Q. Pre EQ also has high-pass and low-pass filters. |
| Distortion · Sub Protection | Keeps a dedicated mono sub separate and manages main-sub overlap | Off/Protect/Rebuild, crossover and clean level | Sub saturation and Protect attenuation. |
| EQ & Dynamics · Parametric EQ | Eight static bands, with shared bypass | Band enable, shape, frequency, gain and Q | Pass slope and stereo-channel scope. Response plot edits selected band frequency and supported gain. |
| EQ & Dynamics · Dynamic EQ | Moves band gain using a separate detector | Enable, threshold, max gain change and direction | Ratio, attack, release, detector frequency, bandwidth and Peak/RMS. Requires an enabled EQ band that supports gain. |
| EQ & Dynamics · Resonance Suppressor | Detects and attenuates recurring peaks with harmonic protection | Bypass, amount, sensitivity and maximum attenuation | Mode, search range, timing, selectivity and mix. |
| EQ & Dynamics · Multiband Compressor | Compresses different frequency bands independently | Global bypass and crossovers. Per band bypass, threshold, ratio, attack, release and mix. | Stereo link, knees, makeup, detection, direction, auto makeup, solo and mute. |
| EQ & Dynamics · Transient Shaper | Changes transient and sustain balance using audio or reverse envelope stages | Bypass, mode, attack, sustain, sensitivity and mix | Fast and slow detector times and output. |
| EQ & Dynamics · Glue Compressor | Controls full-band dynamics | Bypass, threshold, ratio, attack, release and mix | Knee, makeup, detector high-pass and stereo link. |
| EQ & Dynamics · Harmonic Exciter | Adds filtered parallel harmonics | Bypass, character, drive, amount and tone | Input frequency range, blend and output. |
| Kick & Bass · Kick Detector & Rhythm | Detects sidechain hits or derives trigger events from the host, MIDI or preview | Trigger Source, Bass Timing, Grid Division, input gain and threshold | Groove, swing, MIDI note, detector type, sensitivity, input filters, hysteresis, retrigger and hold. |
| Kick & Bass · Volume Shaper and Custom Recovery | Makes room using a trigger-driven gain envelope | Bypass, time units, depth, hold, recovery and curve | Offset, attack, end fade, retrigger, mix, bass target and protected-sub depth. Custom recovery exposes four times and gains as fields and draggable points. |
| Kick & Bass · Adaptive Ducking | Adjusts duck recovery to the kick tail | Enable, fixed/adaptive blend, tail threshold, max reduction | Recovery bounds, timing, hold and mix. |
| Kick & Bass · Multiband Ducking and three band panels | Reduces only the bass bands that need space | Global bypass, crossovers and Low Band Only. Per band bypass, depth, threshold and release. | Per band detector source, attack, hold and recovery shape. |
| Kick & Bass · Collision Analysis and Spectral Duck | Visualizes overlap and applies selective cuts where requested | Analysis Enable, spectral bypass, amount, frequency span and maximum cut | Sensitivity and response timing. |
| Kick & Bass · Bass Phase | Aligns bass and kick by ear or measurement | Polarity, main phase, sub phase, fine delay, Measure and Apply | Capture range and window. The suggestion applies to the captured material. |
| Kick & Bass · Kick Preview and Sample | Provides an audible and/or detector-only kick for auditioning a patch | Preview routing, trigger, kick type and level. Sample import, range, transpose and gain. | Synth pitch and decay, click and drive, sample fades, clear and waveform view. |
| Modulation · Sources | Supplies note, clock, motion and audio-driven modulation | Four LFOs, four envelopes, two sequencers, two random sources, two audio followers and six MIDI sources | Shape/rate/retrigger where applicable, breakpoints, tempo conversions, steps/probabilities, seeds, detector taps, ranges and smoothing. |
| Modulation · Matrix | Applies the sources to sound parameters | Source, destination, depth, enable and bypass | Polarity, depth domain, tension, multiplier, filters and route management. |
| Macros · Signature and User | Coordinates multiple settings through one host parameter | Nine signature controls, four User controls, profile, zero bases | Mapping destinations, depth, inversion, range, activation, curves, bounds, bypass, clipboard and profile reset. |
| Macros · Randomize and Mutate | Generates bounded patch variations and compares results | Scope, amount, mutation intensity and variation, A/B and undo | Seed, preserve switches and locks at section and parameter level. |
| Output · Stereo Imager | Shapes width and stereo balance without the protected sub | Bypass, mono crossover, three band widths and global width | Balance, mid/side balance and decorrelation. |
| Output · Clipper | Rounds or flattens peaks to shape loudness and harmonic character | Bypass, mode, input, threshold and ceiling | Curve, asymmetry, mix and trim. |
| Output · Limiter and monitoring | Protects sample peaks and shows output and processor activity | Bypass, input gain, ceiling, release, master and metering | Lookahead and stereo link. Output figures are sample peak and RMS, with correlation and spectrum views. |

## Overlap and future simplification

| Overlap | Why both remain useful | Recommended follow-up |
| --- | --- | --- |
| Distortion Pre/Post EQ, synth filter and parametric EQ | Processing order changes how frequencies drive the nonlinear chain. | Test labeled tone shortcuts routed to existing controls. Consider hiding stage-specific EQ in a deeper editor before considering removal. |
| Band input, stage drive, stage output, distortion trim, several makeup controls and master | Each level acts at a separate point and some change downstream drive. | Pair RAGE/GRIND with a listening-level compensation workflow. Measure which trim controls users actually need before simplifying. |
| Main/sub phase, bass polarity, fine delay and phase suggestion | They act on different layers or time scales and can interact differently across pitches. | Put measurement and a single fine delay on the first screen. Keep oscillator phase adjustment one level deeper. |
| Fixed, adaptive, multiband and spectral ducking | They make space with different gain shapes, triggers and frequency selectivity. | Trial a Kick Space macro for depth and recovery plus a selector for which engines it drives. Preserve per-engine isolation for diagnostics. |
| Unison spread, per-band stereo width, global width, mid/side balance and decorrelation | Stereo placement, width by frequency and decorrelation measure different things. | Use WIDTH as the quick path. Group the remaining imaging controls around a mono/correlation monitor. |
| Glue, multiband compression, transient shaping, clipper and limiter | Different envelopes and positions produce different density and peak behavior. | Use PRESSURE and PUNCH for first-pass shaping. Keep threshold/ceiling controls explicit and check level-matched results before retiring anything. |
| Main and sub envelope, pitch sweep, modulator envelopes and LFO shapes | Voice shaping is part of the instrument. Modulators can target several other stages or operate from independent clocks. | Offer a reverse-length / attack macro and reuse curve-editor gestures. Retain independent timing and modulation destinations. |
| Dry/Wet, per-stage Amount, bypass and matrix/macro bypasses | Parallel depth, rescaled generation and routing are different operations. | Evaluate consistent wording and icons in a future visual pass. Preserve the underlying values for existing patches. |
| Factory sounds, macro profiles and variations | They replace different subsets of state and support different comparison workflows. | Test grouping entry points under patch management with explicit scope for each action. |

The audit proposes disclosure and workflow experiments first. Before actually
retiring any parameter, compare existing presets and DAW automation lanes,
design a compatible migration, and validate level-matched audio results.

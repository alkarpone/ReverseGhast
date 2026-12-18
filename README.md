# ReverseGhast

ReverseGhast is a monophonic MIDI reverse bass instrument for hardtechno,
hardstyle and hard trance. It synthesizes the sound from two unison oscillators
and a dedicated mono sub. The development editor exposes the voice, envelopes
and resonant filter alongside the multiband distortion and loudness engines,
with live spectrum and metering.

## Development editor

**Overview** gives quick access to the factory sounds, reverse envelope,
basic voice controls, nine signature macros, master output, peak metering
and fixed kick ducking. The top strip keeps the factory patch menu and
parameter search available from every section.

- **Synthesis** contains the oscillators, sub, reverse and pitch envelopes, filter and voice.
- **Distortion** contains the multiband drive, pre/post EQ and sub protection.
- **EQ & Dynamics** contains EQ, resonance suppression, compression, transient shaping and excitation.
- **Kick & Bass** contains ducking, sidechain detection, timing, phase measurement and preview.
- **Modulation** contains the source editors and matrix.
- **Macros** contains profiles, mappings, randomization and A/B comparison.
- **Output** contains master gain, imaging, clipping, limiting and analysis.

Choose an individual module or band to edit. Use **Controls** to collapse
a panel and **Advanced** to open its secondary parameters. Muted controls
remain editable so settings can be prepared while a module is bypassed.
Search by module, label or automation ID and select a result to reveal it.
Double-click a parameter label to restore its default. Double-clicking a
numeric slider or macro knob also resets its base. **Reset module** restores
the selected panel's base values after confirmation. These resets preserve
routes and macro mappings.

**Pop-up tips** and **Context help** can be switched independently. The footer
shows the current value and available unit. Teal labels mark routed or
mapped destinations. The footer includes the effective value for those
destinations and identifies host-automatable parameters. VST3 hosts can
provide parameter actions from the label's right-click menu.

See [GUI audit](GUI_AUDIT.md) for a module inventory and overlap analysis.

## Play

Load the VST3 on a MIDI track, or select a MIDI input in the Standalone audio
settings. Choose **Load factory patch** in the editor and try held notes around
MIDI notes 36–48. **Classic Reverse Bass** is the default. **Hardtechno Reverse**
demonstrates tempo sync and stereo unison. **Deep Rolling Bass** demonstrates
legato glide, **Aggressive Pitch Sweep** uses a negative sweep and band-pass
filter, and **Clean Sub Reverse** isolates the dedicated sub.

The **Reverse Envelope** module in **Synthesis** sets the buildup from delay through rise, peak
hold, fade and sustain. Releasing the selected note starts the release from
the current level. In **BPM Sync**, choose a division for each stage. The
Standalone and hosts that omit tempo use 120 BPM. The **Pitch Envelope** module
sets the signed sweep amount and its depth for each oscillator. **Follow Main
Envelope** in the **Sub** module links the sub timing to the main shape. Switch it
off to give the sub its own rise, curve, sustain and release.

## Distortion

In **Distortion**, select the **Distortion** module and clear **Bypass**. The switch is also available on **Overview**. The LOW, MID and
HIGH pages each have input and output gain, solo, mute and two serial
distortion stages. Turn off a stage's bypass to hear it. The Distortion module crossover
controls start at 120 Hz and 2 kHz. The display shows the effective frequencies
when the controls overlap. Select a stage above the transfer plot to see the
curve at its current settings. The spectrum and meters show live output and
band activity.

Use **Pre EQ** to change what drives the distortion, **Global Drive** for
another stage after the bands, and **Post EQ** to balance the result. In
**Post Envelope** placement, the rising signal increasingly drives the stages.
In **Pre Envelope** placement, the envelope controls the level of the driven
sound. **Protect** keeps the independent mono sub outside the distortion and
gives you a main-bass overlap control. **Rebuild** cuts overlapping distorted
lows more aggressively. **Off** runs the combined bass through the stages.

The oversampling selector offers Off, 2x, 4x and 8x. The distortion stage
contributes 65 samples of latency at every setting, including bypass.
Output Trim sets the processed level. Gain Compensation compares average signal energy and
holds its gain during the quiet part of the reverse envelope.

The patch menu includes six Phase 03 sounds. Try a held MIDI note around
45 to hear the reverse buildup.

| Patch | Distortion setup |
| --- | --- |
| Classic Hardstyle Reverse | Pre-envelope tube into soft clipping with a protected sub |
| Industrial Reverse | Wavefolding into asymmetry with a bitcrushed high band |
| Dark Warehouse | Tape lows, diode mids and filtered highs |
| Massive Sub | Rebuilt low end under polynomial mids |
| Harmonic Grinder | Sine shaping into hard clipping with foldback highs |
| Extreme Destruction | Foldback, asymmetry, rate reduction and global hard clipping |

## Dynamics and loudness

Open **EQ & Dynamics** to select a module and, for EQ and multiband compression,
a band. All ten modules start bypassed. For **Parametric EQ**, select the **Parametric EQ** group in the band picker to clear the global bypass, then select and enable a band. Drag its response plot to set frequency and
gain. Pass filters offer 12, 24, 36 and 48 dB/octave slopes. **Dynamic EQ**
can boost or cut the bell and shelves from a separate band-limited peak or
RMS detector. Its meter shows the current signed gain change in dB.

The **Resonance Suppressor** waits for recurring spectral peaks and uses
the playing pitch to protect the fundamental and early harmonics.
**Multiband** offers parallel peak or RMS compression and per-band solo,
mute and makeup. **Glue** provides broadband compression with a separate
detector high-pass. In **Transient Shaper**, choose Reverse to use the
instrument's envelope stages for buildup, peak and tail control.
**Harmonic Exciter** adds a filtered, 2×-oversampled harmonic signal.
**Stereo Imager** leaves the protected sub outside its width, balance and
decorrelation processing.

The protected sub rejoins before the **Clipper**, which oversamples at 4×.
The **Limiter** reports sample-peak gain reduction. Its lookahead is
adjustable from 0 to 10 ms inside a fixed 10 ms delay. The plugin reports
616 samples at 44.1 kHz, 655 at 48 kHz, and 1,135 at 96 kHz. This includes
distortion, exciter, clipper and limiter latency and stays fixed when
automating lookahead, oversampling and bypass. Metering includes dBFS peak
and RMS, crest factor, spectrum, mid/side, correlation and processing
activity.

Try a held MIDI note around 45 to compare the Phase 04 factory patches.

| Patch | Processing |
| --- | --- |
| Warehouse Pressure | Low-mid bell, parallel multiband compression and glue |
| Industrial Mass | Wavefolded mids, dynamic EQ, resonance control and asymmetric clipping |
| Clean Heavy Reverse | Protected sub, a low shelf and reverse-stage transient shaping |
| Dark Harmonics | Upward low-mid EQ, even-harmonic excitation and a dark high shelf |
| Wide Destruction | Stereo unison, frequency-selective width and parallel hard clipping |
| Controlled Overdrive | Soft drive, downward dynamic EQ, glue and a rounded clipping knee |

## Kick and bass integration

Open **Kick & Bass** for detection, rhythm, ducking, preview and analysis.
In a DAW that exposes auxiliary inputs on instruments, enable **Kick
Sidechain** and route a kick to it. It accepts mono or stereo. Input Gain
sets the detector and analysis level. The external kick stays on the
analysis and control path.

Choose **External**, **Host Grid**, **MIDI Note** or **Internal Preview**
as the ducking trigger. **Bass Timing** controls the reverse note envelope
independently. In **Host-synchronized**, hold a MIDI note to set the bass
pitch and let the DAW grid trigger the buildup. Groove shifts the grid in
fractions of a quarter-note beat. Swing delays every second selected grid
division. Without usable PPQ and BPM, host-synchronized bass plays from MIDI.

Clear **Volume Shaper Bypass** to set ducking depth, offset, attack, hold,
recovery and end fade. BPM mode expresses each time as a percentage of one
quarter note. Choose **Custom** and drag the four points in **Custom
Recovery**. **Adaptive Ducking** blends toward a recovery that waits for the
kick tail within the configured minimum and maximum. To retain higher
harmonics, use **Low Band Only** in multiband or **Protected Sub** as the
Volume Shaper target. The protected-sub target requires a separate sub
stem. With distortion active and sub protection Off, the sub is part of
the main stem.

Enable **Analysis** for the waveform overlay, levels, MIDI bass pitch,
estimated kick fundamental and spectrum overlap. **Measure phase** captures
an overlapping kick and bass window filtered by the Phase settings. It
tests short increases in bass delay and both polarities. **Apply
suggestion** makes a one-time adjustment if the existing delay and polarity
still match the capture. Results apply to that capture and can vary with
the kick, bass pitch and envelope. Spectral ducking is separately bypassable
and limits its cuts to the selected frequency range and attenuation.

Preview starts Off. Choose **Audible**, **Detector only** or **Audible +
Detector**, then let Grid or MIDI play the kick or click **Audition**.
You can synthesize the kick or import a mono or stereo WAV/AIFF up to 30
seconds. The sample references its original path. If that path becomes
unavailable, sample preview is silent and the editor shows the missing file.

The six factory test sounds use their own synthesized kicks. Play MIDI
note 45 to hear their settings, or change Preview Trigger to Host Grid
to hear a held bass note against a repeating kick.

| Patch | Ducking setup |
| --- | --- |
| Classic Offbeat Reverse | Beat-scaled fixed ducking |
| Tight Hardstyle | Short ducking with a custom recovery curve |
| Adaptive Warehouse | Fixed and detector-tail recovery blend |
| Sub Only Ducking | Detector-only preview and protected-sub ducking |
| Industrial Kick and Bass | Low and mid ducking under distorted bass |
| Long Tail Reverse | Fixed ducking with longer hold and recovery |

## Internal modulation

Open **Modulation** and select a source in **Modulators**. The four LFOs
offer free, note, kick and host retriggering with Hz and tempo rates. The
four modulation envelopes offer ADSR, delay/attack/hold/decay, or a
breakpoint curve. They run independently of the voice and kick envelopes.
The two step sequencers have up to 32 values and probabilities each. The
two random sources accept fixed seeds. The two followers listen to
selectable bass or kick signals. Velocity, key position, mod wheel,
channel pressure, poly pressure and pitch bend are available as sources.

Double-click a curve to add a point, right-click an interior point to
remove it, and drag to move it. Shift-drag changes the outgoing segment
tension. Snap X and Snap Y work independently. Copy and Paste exchange
curves between modulator slots. Select a step number to edit its value
and probability.

In **Matrix**, select a source, destination and depth, then click **Add
route**. You can also drag **Drag source** onto the destination selector
with a destination selected. Each of the 64 routes has independent
depth, polarity, curve, optional multiplier, enable and bypass controls.
Use the source selector and destination text filter to narrow the route
list. The effective value and its signed modulation contributions appear
beside the base value. The DAW can still automate the base value. Presets
store both the base values and modulation settings.

| Factory patch | Modulation |
| --- | --- |
| Pulsating Reverse | Tempo LFO moves pulse width, oscillator level and filter cutoff |
| Industrial Movement | Saw modulation drives the mids while a ping-pong pattern moves stereo width |
| Chaotic Grinder | Seeded random drift moves wavefold shape, cutoff and fine tuning |
| Evolving Warehouse | Custom LFO and looping envelope move width, excitation and cutoff |
| Rhythmic Distortion | Swung steps move drive and recovery, and the preview follower shapes ducking |
| Neuro Reverse | Multi-stage envelope and pulse LFO move cutoff, pulse width and harmonics, with mod wheel controlling width |

## Smart Macros

Open **Macros** and load a **Macro Focus** factory patch. The nine
signature controls are MASS, RAGE, SUB FORCE, GRIND, PRESSURE, WIDTH,
DARKNESS, PUNCH and DESTRUCT. The four User controls each take up to 12
mappings. Double-click a knob to zero its base value. The readout below the
knob includes internal modulation. DAWs can automate all 13 macro bases.

The six profiles are **Classic Hardstyle**, **Modern Hardtechno**,
**Industrial**, **Dark Warehouse**, **Clean and Heavy** and **Experimental**.
Selecting a profile loads its signature mappings and preserves the 13 macro
bases, the user mappings and the underlying DSP settings. Processor bypass,
algorithm and oversampling remain explicit patch settings. To hear a macro
over an existing patch, enable the relevant processor and choose its
algorithm on the corresponding DSP page.

On **Mappings**, choose a macro, choose a destination and click **Add**.
Depth and Invert control direction and strength. Set the contribution
range in the destination's units, or in octaves for a frequency. The
destination min/max limit movement from the base. Activation sets the
point at which that mapping begins. Choose Custom breakpoints to draw
the response with the same mouse gestures as the Modulation curves.
Each mapping can be bypassed or removed. **Factory mapping** resets the
selected macro, and **Copy mappings** and **Paste mappings** move a complete
set between controls or instances. The readouts show the base, effective
value, selected mapping target, smoothed aggregate macro offset and total
effective change. Use **Modulation > Matrix** to assign an internal source
to any macro.

**Randomize and Mutate** takes a scope, seed, amount or variation intensity,
and optional preserve switches. Lock individual parameters or whole
sections from their selectors. A holds the starting sound and B holds
the generated sound. **Undo mutation** recalls the state before the last
mutation. For repeatable comparisons use the same starting patch, seed,
scopes, locks and preserve switches. The live RMS, peak and limiter
readouts help match levels while comparing.

Each Macro Focus patch uses one mid-to-high macro setting over a shared
protected-sub chain. Begin with MIDI note 45 and bring the focused control
down to zero to compare. The six combined patches cover these settings.

| Factory patch | Macro emphasis |
| --- | --- |
| Heavy Industrial Reverse | GRIND and RAGE over MASS, PRESSURE and progressive DESTRUCT |
| Dark Warehouse Pressure | DARKNESS and PRESSURE with low-mid body and stereo motion |
| Classic Hardstyle Drive | MASS and RAGE with reverse-stage PUNCH |
| Massive Clean Sub | SUB FORCE with low-band rebuild and modest MASS |
| Neuro Industrial Reverse | LFO-driven GRIND and mod-wheel WIDTH |
| Extreme Destruction | Near-maximum DESTRUCT with explicit sample-rate reduction and final peak protection |

## Build and test

Use CMake 3.22 or newer and a shared [JUCE 8.0.14](https://github.com/juce-framework/JUCE/tree/8.0.14)
source checkout. Point `REVERSEGHAST_JUCE_PATH` or the `JUCE_DIR` environment
variable at the JUCE repository root. You can use the same external checkout
as PhaseScar. The PhaseScar project directory is outside the build inputs.

On Windows, run from a shell with Visual Studio C++ tooling and CMake available.
This example uses Visual Studio 2026 and a shared JUCE checkout at `A:/JUCE`.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DREVERSEGHAST_JUCE_PATH=A:/JUCE
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\ReverseGhastTests.exe --phase04-benchmark
.\build\Release\ReverseGhastTests.exe --phase05-benchmark
.\build\Release\ReverseGhastTests.exe --phase06-benchmark
.\build\Release\ReverseGhastTests.exe --phase07-benchmark
```

On macOS, use Xcode and provide your local JUCE path.

```sh
cmake -S . -B build -G Xcode -DREVERSEGHAST_JUCE_PATH="$HOME/JUCE"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

JUCE packages the VST3 and Standalone builds under
`build/ReverseGhast_artefacts/Release/`. The default release is `0.5`.
Set `REVERSEGHAST_VERSION` at configure time to change it, for example
`-DREVERSEGHAST_VERSION=0.6`. Use single-digit version components.
Windows VST3 builds copy the versioned bundle to
`C:/Program Files/Common Files/VST3/ReverseGhast/` by default. This requires
write permission to that directory. Set `REVERSEGHAST_DEPLOY_VST3=OFF` to
build without deployment, or change `REVERSEGHAST_VST3_DESTINATION` to
choose another directory. Different versions have distinct plug-in codes
and can coexist in the host. Rescan plug-ins in the host after deployment.
The macOS build also produces an Audio Unit component. For
host-level validation, pass the VST3 bundle to
[pluginval](https://github.com/Tracktion/pluginval). On macOS, install the AU
before running `auval -v aumu R050 RgAu` for version 0.5.

See [ARCHITECTURE.md](ARCHITECTURE.md) for voice behavior, routing and state
and [MIGRATION.md](MIGRATION.md) for component and test provenance.

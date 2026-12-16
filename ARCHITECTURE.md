# Architecture

| Area | Responsibility |
| --- | --- |
| `CMakeLists.txt` | Owns the JUCE integration, instrument metadata, format targets and CTest registration. |
| `Source/PluginProcessor.*` | Exposes a MIDI-capable, output-only JUCE instrument with mono or stereo output, host state and a name-only editor. The callback clears its audio output and consumes incoming MIDI while the synthesis engine is pending. |
| `Source/DSP/` | Compiles reusable processing, modulation and analysis components in `reverseghast::dsp`. Their APIs take DSP settings, buffers and process specifications directly. |
| `Tests/DspTests.cpp` | Runs the migrated phaser and clipper component regressions, plus tests of the FFT extraction, FIFO, peak meter and host processor contract. |

The shared CMake target is `ReverseGhast`. JUCE builds `ReverseGhast_VST3` and
`ReverseGhast_Standalone` on Windows and macOS, and `ReverseGhast_AU` on
macOS. The manufacturer code is `RgAu`, the plugin code is `RvGh`, and the
bundle ID is `com.alkarpone.reverseghast`. The AU uses the Music Device type.

The processor owns an `AudioProcessorValueTreeState` with an empty parameter
layout and the XML root `ReverseGhastState`. Host callbacks copy and replace
that tree after checking its type. Define ReverseGhast parameters and stable
IDs when synthesis controls are introduced. A preset browser and preset file
format can build on this state when the instrument has playable settings.

DSP processors own their internal history. Prepare them with the channel
count, sample rate and maximum block size before processing. Size working
buffers during preparation, keep parameter updates allocation-free where
they run in the callback, and respect each processor's mono/stereo and block
size assumptions. `MeteringData` publishes atomic readings, `SpectrumFifo`
transfers mono audio to one consumer, and `SpectrumAnalysis` computes the
FFT off the audio thread. Quiesce both FIFO users before resizing or resetting
the FIFO.

Future MIDI voices and synthesis belong ahead of any sound-design processing.
The existing crossover and band processors can serve as building blocks
when the instrument needs band routing. The existing LFO and envelope
follower can supply modulation signals once the voice and parameter lifetimes
are defined. Kick sidechain, ducking, preset files, visualization and export
can connect through the processor as their requirements become concrete.

#include "FactoryPatches.h"
#include "PluginProcessor.h"

#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
#include <vector>

namespace
{
    using namespace reverseghast;
    using namespace reverseghast::dsp;

    void require (bool condition, const char* message)
    {
        if (! condition)
            throw std::runtime_error (message);
    }

    void set (PluginProcessor& processor, Param parameter, float value)
    {
        auto* p = processor.parameterState().getParameter (specFor (parameter).id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    struct Event
    {
        int sample;
        juce::MidiMessage message;
    };

    using Signal = std::vector<float>;
    using StereoSignal = std::array<Signal, 2>;

    StereoSignal render (PluginProcessor& processor, double rate, int length, const std::vector<int>& blockSizes,
                         const std::vector<Event>& events, bool mono = false)
    {
        auto layout = processor.getBusesLayout();
        layout.outputBuses.set (0, mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        require (processor.setBusesLayout (layout), "Requested test bus layout was rejected");
        processor.prepareToPlay (rate, 64);
        const auto latency = processor.getLatencySamples();
        length += latency;
        StereoSignal signal;
        juce::AudioBuffer<float> audio (mono ? 1 : 2, *std::max_element (blockSizes.begin(), blockSizes.end()));
        juce::MidiBuffer midi;
        midi.ensureSize (1024);
        size_t eventIndex = 0, block = 0;
        for (int cursor = 0; cursor < length; ++block)
        {
            const auto count = juce::jmin (length - cursor, blockSizes[block % blockSizes.size()]);
            audio.setSize (audio.getNumChannels(), count, false, false, true);
            while (eventIndex < events.size() && events[eventIndex].sample < cursor + count)
            {
                const auto& event = events[eventIndex++];
                midi.addEvent (event.message, event.sample - cursor);
            }
            processor.processBlock (audio, midi);
            require (midi.isEmpty(), "Instrument emitted MIDI");
            for (int channel = 0; channel < audio.getNumChannels(); ++channel)
            {
                const auto* samples = audio.getReadPointer (channel);
                signal[static_cast<size_t> (channel)].insert (signal[static_cast<size_t> (channel)].end(),
                                                            samples, samples + count);
            }
            cursor += count;
        }
        for (auto& channel : signal)
            if (! channel.empty())
                channel.erase (channel.begin(), channel.begin() + latency);
        return signal;
    }

    float peak (const Signal& signal, int first, int end)
    {
        float result = 0.0f;
        for (int i = first; i < end; ++i)
        {
            require (std::isfinite (signal[static_cast<size_t> (i)]), "Nonfinite audio output");
            result = std::max (result, std::abs (signal[static_cast<size_t> (i)]));
        }
        return result;
    }

    double frequency (const Signal& signal, int first, int end, double rate)
    {
        double start = 0.0, finish = 0.0;
        int crossings = 0;
        for (int i = first + 1; i < end; ++i)
        {
            const auto before = signal[static_cast<size_t> (i - 1)];
            const auto after = signal[static_cast<size_t> (i)];
            if (before <= 0.0f && after > 0.0f)
            {
                finish = static_cast<double> (i - 1) - before / (after - before);
                if (crossings++ == 0)
                    start = finish;
            }
        }
        require (crossings >= 3, "Too few zero crossings for pitch measurement");
        return rate * (crossings - 1) / (finish - start);
    }

    void checkPitch (const Signal& signal, int first, int end, double rate, double expected, double tolerance = 0.006)
    {
        require (std::abs (frequency (signal, first, end, rate) / expected - 1.0) < tolerance,
                 "Measured frequency differs from expected pitch");
    }

    void setupSine (PluginProcessor& processor)
    {
        set (processor, Param::oscAWave, 0);
        set (processor, Param::oscALevel, 60);
        set (processor, Param::oscBLevel, 0);
        set (processor, Param::subLevel, 0);
        set (processor, Param::filterMode, 3);
        set (processor, Param::ampRise, 2);
        set (processor, Param::ampSustain, 100);
        set (processor, Param::ampRelease, 8);
        set (processor, Param::voiceVelocity, 0);
    }

    void oscillatorTest()
    {
        constexpr double rate = 48000.0;
        Oscillator osc (0x1234u);
        osc.prepare (rate);
        OscillatorSettings settings;
        settings.level = 1.0f;
        settings.tuning = 12.0f;
        settings.phase = 0.25f;
        osc.configure (settings);
        osc.retrigger (false);
        require (std::abs (osc.next (57).left - 1.0f) < 1.0e-5f, "Phase offset is incorrect");
        Signal samples (4000);
        for (auto& sample : samples)
            sample = osc.next (57).left;
        checkPitch (samples, 0, 4000, rate, 440.0);
        osc.retrigger (false);
        osc.next (57);
        for (auto sample : samples)
            require (sample == osc.next (57).left, "Oscillator phase reset was nondeterministic");

        settings.wave = Wave::noise;
        osc.prepare (rate);
        osc.configure (settings);
        osc.retrigger (false);
        for (auto& sample : samples)
            sample = osc.next (57).left;
        osc.retrigger (false);
        for (auto sample : samples)
            require (sample == osc.next (57).left, "Noise was not deterministic with phase reset");

        settings.resetOnRetrigger = false;
        osc.configure (settings);
        osc.retrigger (true);
        require (osc.next (57).left != samples.front(), "Overlap reset ignored the oscillator retrigger switch");
        settings.phaseReset = false;
        osc.configure (settings);
        osc.retrigger (false);
        require (osc.next (57).left != samples.front(), "Free-running oscillator reset on a new phrase");

        settings.wave = Wave::saw;
        settings.tuning = settings.phase = 0.0f;
        osc.prepare (rate);
        osc.configure (settings);
        const auto midi = static_cast<float> (69.0 + 12.0 * std::log2 (9000.0 / 440.0));
        // The third harmonic of 9 kHz folds to 21 kHz at 48 kHz.
        // Compare its coherent bin with an uncorrected saw at the same frequency.
        double corrected = 0.0, uncorrected = 0.0;
        for (int i = 0; i < 4096; ++i)
        {
            const auto carrier = std::sin (juce::MathConstants<double>::twoPi * 21000.0 * i / rate);
            const auto phase = std::fmod (9000.0 * i / rate, 1.0);
            corrected += osc.next (midi).left * carrier;
            uncorrected += (2.0 * phase - 1.0) * carrier;
        }
        require (std::abs (corrected) < 0.6 * std::abs (uncorrected), "Saw correction did not reduce alias energy");

        settings.wave = Wave::pulse;
        settings.pulseWidth = 0.23f;
        settings.voices = 7;
        settings.detune = 0.23f;
        settings.spread = 1.0f;
        osc.prepare (rate);
        osc.configure (settings);
        auto difference = 0.0f;
        for (int i = 0; i < 5000; ++i)
        {
            const auto frame = osc.next (57);
            difference = std::max (difference, std::abs (frame.left - frame.right));
        }
        require (std::isfinite (difference) && difference > 0.08f, "Detuned unison failed to generate stereo");
    }

    void envelopeTest()
    {
        constexpr double rate = 48000.0;
        ReverseEnvelope amplitude;
        ReverseSettings settings;
        settings.sync = true;
        settings.delay.division = 13; // Sixteenth triplet.
        settings.rise.division = 8; // Dotted eighth.
        settings.hold.division = 0;
        settings.curve = Curve::linear;

        for (const auto bpm : { 90.0, 120.0, 175.0, std::numeric_limits<double>::quiet_NaN() })
        {
            amplitude.prepare (rate);
            amplitude.configure (settings, bpm);
            amplitude.trigger();
            const auto tempo = std::isfinite (bpm) ? bpm : 120.0;
            const auto delaySamples = juce::roundToInt (rate * 60.0 / tempo / 6.0);
            const auto riseSamples = juce::roundToInt (rate * 60.0 / tempo * 0.75);
            for (int i = 0; i < delaySamples; ++i)
                require (amplitude.next() == 0.0f, "Synced amplitude delay was too short");
            require (amplitude.next() == 0.0f, "Amplitude ramp did not begin at zero");
            for (int i = 1; i < riseSamples; ++i)
                require (std::abs (amplitude.next() - static_cast<float> (i) / riseSamples) < 2.0e-5f,
                         "Synced amplitude rise length or shape is incorrect");
            require (amplitude.next() == 1.0f, "Reverse envelope missed the peak");
        }

        settings.delay.division = 0;
        settings.rise.division = 6; // Quarter.
        settings.release.division = 13;
        amplitude.prepare (rate);
        amplitude.configure (settings, 120.0);
        amplitude.trigger();
        for (int i = 0; i < 12000; ++i)
            amplitude.next();
        amplitude.configure (settings, 60.0);
        require (std::abs (amplitude.next() - 0.5f) < 1.0e-5f, "Tempo change reset the envelope progress");
        for (int i = 1; i < 24000; ++i)
            amplitude.next();
        require (amplitude.next() == 1.0f, "Tempo change did not rescale the remaining rise");
        amplitude.release();
        require (amplitude.next() == 1.0f, "Release did not start at the current amplitude");
        for (int i = 1; i < 8000; ++i)
            amplitude.next();
        require (amplitude.isIdle() && amplitude.next() == 0.0f, "Synced release failed to reach silence");

        PitchEnvelope pitch;
        PitchSettings pitchSettings;
        pitchSettings.sync = true;
        pitchSettings.delay.division = 13;
        pitchSettings.duration.division = 12; // Sixteenth.
        pitchSettings.curve = Curve::linear;
        pitch.prepare (rate);
        pitch.configure (pitchSettings, 150.0);
        pitch.trigger();
        for (int i = 0; i < 3200; ++i)
            require (pitch.next() == 0.0f, "Pitch modulated before the synced start delay");
        auto maximum = 0.0f;
        for (int i = 0; i < 4800; ++i)
            maximum = std::max (maximum, pitch.next());
        require (maximum > 0.999f && pitch.next() == 0.0f, "Pitch sweep did not peak or return to zero");
        require (shapeCurve (Curve::exponential, 0.25f) < 0.25f
                 && shapeCurve (Curve::logarithmic, 0.25f) > 0.25f
                 && shapeCurve (Curve::smooth, 0.25f) < 0.25f, "Envelope curve shapes collapsed");
    }

    void filterTest()
    {
        const auto magnitude = [] (FilterSettings settings, double hz, float note, float envelope)
        {
            constexpr auto rate = 48000.0;
            SynthFilter filter;
            filter.prepare (rate);
            filter.configure (settings);
            double energy = 0.0;
            for (int i = 0; i < 9600; ++i)
            {
                const auto input = static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
                const auto sample = filter.next ({ input, 0.0f }, note, envelope);
                require (sample.right == 0.0f && std::isfinite (sample.left), "Filter leaked channels or became unstable");
                if (i >= 4800)
                    energy += static_cast<double> (sample.left) * sample.left;
            }
            return std::sqrt (2.0 * energy / 4800.0);
        };
        FilterSettings settings;
        settings.cutoff = 600.0f;
        require (magnitude (settings, 100, 48, 0) > 0.9 && magnitude (settings, 4500, 48, 0) < 0.04,
                 "Low-pass filter response is incorrect");
        settings.mode = FilterMode::highPass;
        require (magnitude (settings, 100, 48, 0) < 0.04 && magnitude (settings, 4500, 48, 0) > 0.9,
                 "High-pass filter response is incorrect");
        settings.mode = FilterMode::bandPass;
        require (magnitude (settings, 100, 48, 0) < 0.2 && magnitude (settings, 600, 48, 0) > 0.65
                 && magnitude (settings, 4500, 48, 0) < 0.2, "Band-pass filter response is incorrect");
        settings.resonance = 2.0f;
        require (magnitude (settings, 600, 48, 0) > 1.8, "Filter resonance did not accent the cutoff");
        settings.mode = FilterMode::lowPass;
        settings.resonance = 0.707f;
        settings.keyTracking = 1.0f;
        settings.envelopeOctaves = 1.0f;
        const auto unmodulated = magnitude (settings, 900, 48, 0);
        require (magnitude (settings, 900, 60, 0) > 2.0 * unmodulated
                 && magnitude (settings, 900, 48, 1) > 2.0 * unmodulated, "Filter key or envelope modulation is ineffective");
        settings.mode = FilterMode::bypass;
        require (std::abs (magnitude (settings, 4500, 48, 0) - 1.0) < 1.0e-5, "Filter bypass changed audio");
    }

    class TestPlayHead final : public juce::AudioPlayHead
    {
    public:
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo result;
            result.setBpm (bpm);
            return result;
        }

        double bpm = 120.0;
    };

    void hostTempoTest()
    {
        TestPlayHead playHead;
        PluginProcessor processor;
        setupSine (processor);
        processor.setPlayHead (&playHead);
        set (processor, Param::ampMode, 1);
        set (processor, Param::ampDelayDiv, 12);
        set (processor, Param::ampRiseDiv, 13);
        const std::vector<Event> note { { 27, juce::MidiMessage::noteOn (1, 69, 1.0f) } };
        for (const auto bpm : { 90.0, 170.0, 0.0, std::numeric_limits<double>::infinity() })
        {
            playHead.bpm = bpm;
            const auto signal = render (processor, 48000.0, 14000, { 41, 257 }, note, true)[0];
            const auto validBpm = StageTime::validTempo (bpm);
            const auto onset = 27 + juce::roundToInt (48000.0 * 60.0 / validBpm / 4.0);
            require (processor.tempo() == validBpm && peak (signal, 0, onset + 1) == 0.0f
                     && peak (signal, onset + 1, onset + 900) > 0.0f, "Processor host BPM or MIDI-timed delay is incorrect");
        }
    }

    void renderingTest()
    {
        const std::vector<Event> events {
            { 37, juce::MidiMessage::noteOn (1, 69, 1.0f) },
            { 5100, juce::MidiMessage::noteOn (1, 57, 1.0f) },
            { 9300, juce::MidiMessage::noteOff (1, 57) },
            { 12800, juce::MidiMessage::allNotesOff (1) }
        };
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            PluginProcessor processor;
            setupSine (processor);
            const auto signal = render (processor, rate, 16000, { 1, 17, 64, 257, 2111 }, events)[0];
            const auto reference = render (processor, rate, 16000, { 256 }, events, true)[0];
            require (signal == reference, "Oscillator, envelope or MIDI timing changed with block size or mono layout");
            require (peak (signal, 0, 38) == 0.0f && peak (signal, 39, 200) > 0.0f,
                     "Audio did not begin at the sample-positioned note");
            checkPitch (signal, 1300, 4900, rate, 440.0);
            checkPitch (signal, 6400, 9100, rate, 220.0);
            checkPitch (signal, 10900, 12700, rate, 440.0);
            require (peak (signal, 14000, 16000) == 0.0f, "All Notes Off left a stuck voice");
            for (const auto event : { 5100, 9300 })
                require (std::abs (signal[static_cast<size_t> (event)] - signal[static_cast<size_t> (event - 1)]) < 1.0e-7f,
                         "Overlapping note transition had a sample discontinuity");
        }

        PluginProcessor processor;
        setupSine (processor);
        set (processor, Param::voicePriority, 1);
        auto signal = render (processor, 48000.0, 16000, { 127 }, events)[0];
        checkPitch (signal, 6400, 9100, 48000.0, 220.0);
        set (processor, Param::voicePriority, 2);
        signal = render (processor, 48000.0, 16000, { 137 }, events)[0];
        checkPitch (signal, 6400, 9100, 48000.0, 440.0);

        const std::vector<Event> channels {
            { 0, juce::MidiMessage::noteOn (1, 57, 1.0f) },
            { 2500, juce::MidiMessage::noteOn (2, 69, 1.0f) },
            { 5000, juce::MidiMessage::allNotesOff (2) },
            { 8500, juce::MidiMessage::noteOn (1, 57, static_cast<juce::uint8> (0)) }
        };
        signal = render (processor, 48000.0, 10000, { 512 }, channels)[0];
        checkPitch (signal, 3200, 4900, 48000.0, 440.0);
        checkPitch (signal, 6300, 8400, 48000.0, 220.0);
        require (peak (signal, 9200, 10000) == 0.0f, "Velocity-zero note on failed to release the selected channel");

        set (processor, Param::voiceVelocity, 100);
        const auto quiet = render (processor, 48000.0, 8000, { 113 },
            { { 0, juce::MidiMessage::noteOn (1, 69, static_cast<juce::uint8> (63)) } })[0];
        const auto loud = render (processor, 48000.0, 8000, { 113 },
            { { 0, juce::MidiMessage::noteOn (1, 69, static_cast<juce::uint8> (127)) } })[0];
        require (std::abs (peak (quiet, 1000, 8000) / peak (loud, 1000, 8000) - 63.0f / 127.0f) < 0.001f,
                 "Velocity sensitivity scaling is incorrect");
    }

    void retriggerAndGlideTest()
    {
        PluginProcessor processor;
        setupSine (processor);
        set (processor, Param::ampRise, 80);
        const std::vector<Event> events {
            { 0, juce::MidiMessage::noteOn (1, 57, 1.0f) },
            { 6000, juce::MidiMessage::noteOn (1, 69, 1.0f) }
        };
        auto signal = render (processor, 48000.0, 14500, { 117, 2048 }, events)[0];
        require (peak (signal, 6200, 6600) < 0.01f, "Retrigger mode did not restart the reverse envelope");

        set (processor, Param::ampRetrigger, 0);
        signal = render (processor, 48000.0, 14500, { 117, 2048 }, events)[0];
        require (peak (signal, 6200, 6600) > 0.15f, "Continue-on-overlap did not preserve the envelope");

        set (processor, Param::ampRetrigger, 1);
        set (processor, Param::voiceMode, 1);
        set (processor, Param::voiceGlide, 100);
        signal = render (processor, 48000.0, 14500, { 117, 2048 }, events)[0];
        require (peak (signal, 6200, 6600) > 0.15f, "Legato mode retriggered the reverse envelope");
        const auto middlePitch = frequency (signal, 7800, 9000, 48000.0);
        require (middlePitch > 275.0 && middlePitch < 380.0, "Legato note transition did not glide");
        checkPitch (signal, 11600, 14400, 48000.0, 440.0);

        set (processor, Param::voiceGlideMode, 2);
        auto separated = events;
        separated.insert (separated.begin() + 1, { 5000, juce::MidiMessage::noteOff (1, 57) });
        set (processor, Param::ampRise, 2);
        signal = render (processor, 48000.0, 14500, { 201, 1024 }, separated)[0];
        require (frequency (signal, 7800, 9000, 48000.0) < 380.0, "Always glide did not glide after a released note");
    }

    void pitchAndSubTest()
    {
        PluginProcessor processor;
        setupSine (processor);
        const std::vector<Event> events { { 21, juce::MidiMessage::noteOn (1, 69, 1.0f) } };
        set (processor, Param::pitchDuration, 1000);
        set (processor, Param::pitchAmount, 12);
        set (processor, Param::pitchDepthA, 100);
        set (processor, Param::pitchDepthB, 0);
        set (processor, Param::pitchDepthSub, 0);
        auto signal = render (processor, 48000.0, 8000, { 101, 320 }, events)[0];
        checkPitch (signal, 1200, 5600, 48000.0, 880.0);

        set (processor, Param::oscALevel, 0);
        set (processor, Param::oscBWave, 0);
        set (processor, Param::oscBLevel, 60);
        signal = render (processor, 48000.0, 8000, { 97 }, events)[0];
        checkPitch (signal, 1200, 5600, 48000.0, 440.0);
        set (processor, Param::pitchAmount, -12);
        set (processor, Param::pitchDepthB, 100);
        signal = render (processor, 48000.0, 8000, { 97 }, events)[0];
        checkPitch (signal, 1200, 5600, 48000.0, 220.0);

        set (processor, Param::oscBLevel, 0);
        set (processor, Param::subLevel, 70);
        set (processor, Param::subFollow, 0);
        set (processor, Param::subRise, 2);
        set (processor, Param::subSustain, 100);
        set (processor, Param::ampDelay, 1500);
        set (processor, Param::filterMode, 1);
        set (processor, Param::filterCutoff, 14000);
        auto stereo = render (processor, 48000.0, 8000, { 53, 4000 }, events);
        require (stereo[0] == stereo[1], "Sub signal differs between left and right channels");
        signal = render (processor, 48000.0, 8000, { 67 }, events, true)[0];
        require (signal == stereo[0], "Mono layout changed the isolated sub signal");
        checkPitch (signal, 1200, 7900, 48000.0, 220.0);

        set (processor, Param::pitchDepthSub, 100);
        signal = render (processor, 48000.0, 8000, { 137 }, events)[0];
        checkPitch (signal, 1200, 7900, 48000.0, 110.0);
    }

    void automationAndPatchesTest()
    {
        PluginProcessor processor;
        std::set<juce::String> ids;
        for (size_t i = 0; i < parameterCount; ++i)
        {
            const auto& spec = specFor (static_cast<Param> (i));
            const auto* p = processor.parameterState().getParameter (spec.id);
            require (ids.insert (spec.id).second && p != nullptr && p->isAutomatable(), "Invalid parameter ID or automation flag");
        }

        const std::vector<Event> notes { { 0, juce::MidiMessage::noteOn (1, 45, 1.0f) } };
        const auto names = factoryPatchNames();
        require (names.size() == firstMacroFactoryPatch + 15, "Factory patches are missing");
        Signal previous;
        std::array<double, 2> lowestPatchRms { 1.0, 1.0 }, highestPatchRms {};
        auto preLimiterPeak = 0.0f;
        auto modulatedPreLimiterPeak = 0.0f;
        auto macroPreLimiterPeak = 0.0f;
        double lowestMacroRms = 1, highestMacroRms = 0;
        for (int i = 0; i < names.size(); ++i)
        {
            loadFactoryPatch (processor, i);
            // The async spectral path has its own wall-clock integration test.
            const auto resonanceBypassed = ParameterReader (processor.parameterState()).read (Param::resBypass);
            juce::MemoryBlock patchState;
            processor.getStateInformation (patchState);
            set (processor, Param::resBypass, 1);
            juce::MemoryBlock state;
            processor.getStateInformation (state);
            const auto original = render (processor, 48000.0, 16000, { 64, 107, 1111 }, notes)[0];
            const auto peakLevel = peak (original, 0, 16000);
            require (peakLevel > 0.025f && peakLevel < 0.85f && original != previous,
                     "Factory patch was silent, too loud or duplicated");
            previous = original;
            if (i >= firstMacroFactoryPatch - 6 && i < firstMacroFactoryPatch)
                modulatedPreLimiterPeak = std::max (modulatedPreLimiterPeak, processor.loudnessLevels().limiterInputPeak);
            if (i >= firstMacroFactoryPatch)
            {
                double energy = 0;
                for (auto sample : original) energy += sample * static_cast<double> (sample);
                const auto average = std::sqrt (energy / original.size());
                lowestMacroRms = std::min (lowestMacroRms, average);
                highestMacroRms = std::max (highestMacroRms, average);
                macroPreLimiterPeak = std::max (macroPreLimiterPeak, processor.loudnessLevels().limiterInputPeak);
                std::cout << names[i] << ": " << 20 * std::log10 (average) << " dBFS RMS\n";
            }
            if (i >= 5 && i < 17)
            {
                const auto group = i < 11 ? 0u : 1u;
                double energy = 0.0;
                for (auto sample : original)
                    energy += static_cast<double> (sample) * sample;
                const auto average = std::sqrt (energy / original.size());
                lowestPatchRms[group] = std::min (lowestPatchRms[group], average);
                highestPatchRms[group] = std::max (highestPatchRms[group], average);
                if (group == 1)
                {
                    const auto inputPeak = processor.loudnessLevels().limiterInputPeak;
                    preLimiterPeak = std::max (preLimiterPeak, inputPeak);
                    std::cout << names[i] << ": " << 20.0 * std::log10 (average)
                              << " dBFS RMS, " << inputPeak << " FS into limiter\n";
                }
            }
            set (processor, Param::voiceOutput, -60);
            set (processor, Param::oscAPhase, 137);
            processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
            const auto restored = render (processor, 48000.0, 16000, { 79, 512 }, notes)[0];
            require (restored == original, "Restored factory state did not reproduce its audio");
            processor.setStateInformation (patchState.getData(), static_cast<int> (patchState.getSize()));
            require (ParameterReader (processor.parameterState()).read (Param::resBypass) == resonanceBypassed,
                     "Factory state did not restore the resonance suppressor");
        }
        for (size_t group = 0; group < lowestPatchRms.size(); ++group)
        {
            const auto spread = 20.0 * std::log10 (highestPatchRms[group] / lowestPatchRms[group]);
            std::cout << "Phase " << group + 3 << " factory RMS spread on MIDI 45: " << spread << " dB\n";
            require (spread < 6.0, "Factory patches differ by more than 6 dB RMS.");
        }
        std::cout << "Phase 04 peak into limiter: " << preLimiterPeak << " FS\n";
        require (preLimiterPeak < 0.85f, "Phase 04 patches leave too little headroom before the limiter.");
        std::cout << "Phase 06 peak into limiter: " << modulatedPreLimiterPeak << " FS\n";
        require (modulatedPreLimiterPeak < 0.85f, "Phase 06 patches leave too little headroom before the limiter.");
        const auto macroSpread = 20 * std::log10 (highestMacroRms / lowestMacroRms);
        std::cout << "Phase 07 factory RMS spread on MIDI 45: " << macroSpread
                  << " dB, maximum peak into limiter: " << macroPreLimiterPeak << " FS\n";
        require (macroSpread < 6 && macroPreLimiterPeak < 0.85f, "Phase 07 factory patch gain staging");
        juce::XmlElement legacy ("ReverseGhastState");
        juce::MemoryBlock state;
        juce::AudioProcessor::copyXmlToBinary (legacy, state);
        processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        ParameterReader reader (processor.parameterState());
        require (reader.read (Param::oscALevel) == specFor (Param::oscALevel).initial,
                 "Legacy empty state did not restore synthesis defaults");
        require (reader.loudnessSettings().eq.bypass && reader.loudnessSettings().limiter.bypass,
                 "Legacy state activated new processing");

        setupSine (processor);
        set (processor, Param::oscAPhase, 45);
        processor.prepareToPlay (48000, 128);
        juce::AudioBuffer<float> audio (2, 128);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 38, 1.0f), 0);
        for (int i = 0; i < 20; ++i)
            processor.processBlock (audio, midi);
        auto last = audio.getSample (0, 127);
        set (processor, Param::voiceOutput, -60);
        processor.processBlock (audio, midi);
        require (std::abs (last - audio.getSample (0, 0)) < 0.02f && audio.getMagnitude (0, 128) > 0.05f,
                 "Master automation jumped to its target");
        for (int i = 0; i < 1 + (processor.getLatencySamples() + 240 + 127) / 128; ++i)
            processor.processBlock (audio, midi);
        require (audio.getMagnitude (0, 128) == 0.0f, "Smoothed master failed to reach mute");

        set (processor, Param::voiceOutput, -18);
        set (processor, Param::oscAVoices, 7);
        for (int i = 0; i < 200; ++i)
        {
            set (processor, Param::oscAWave, static_cast<float> (i % 6));
            set (processor, Param::oscAPhase, static_cast<float> (i * 43 % 360));
            set (processor, Param::oscAWidth, i % 2 == 0 ? 5.0f : 95.0f);
            set (processor, Param::filterMode, static_cast<float> (i % 4));
            set (processor, Param::filterCutoff, i % 2 == 0 ? 20.0f : 20000.0f);
            set (processor, Param::filterResonance, i % 2 == 0 ? 8.0f : 0.25f);
            set (processor, Param::filterEnvelope, i % 2 == 0 ? 6.0f : -6.0f);
            processor.processBlock (audio, midi);
            for (int sample = 0; sample < audio.getNumSamples(); ++sample)
                require (std::isfinite (audio.getSample (0, sample)) && std::isfinite (audio.getSample (1, sample)),
                         "Synth automation generated a nonfinite sample");
        }
    }

    void distortionIntegrationTest()
    {
        PluginProcessor processor;
        setupSine (processor);
        set (processor, Param::distBypass, 0);
        set (processor, Param::distOversampling, 2);
        set (processor, Param::distGlobalAlgorithm, static_cast<float> (Algorithm::soft));
        set (processor, Param::distGlobalBypass, 0);
        set (processor, Param::distGlobalDrive, 24);
        set (processor, Param::distPlacement, 1);
        set (processor, Param::ampRise, 190);
        set (processor, Param::ampDelay, 22);
        const std::vector<Event> notes { { 27, juce::MidiMessage::noteOn (1, 45, 1.0f) } };
        for (auto sampleRate : { 44100.0, 48000.0, 96000.0 })
        {
            const auto time = [sampleRate] (double seconds) { return static_cast<int> (sampleRate * seconds); };
            const auto signal = render (processor, sampleRate, time (0.25), { 1, 23, 257, 1024 }, notes)[0];
            const auto reference = render (processor, sampleRate, time (0.25), { 211 }, notes)[0];
            require (signal == reference, "Active distortion changed with host block boundaries.");
            require (peak (signal, 0, time (0.018)) < 1.0e-5f
                     && peak (signal, time (0.04), time (0.06)) < 0.3f * peak (signal, time (0.17), time (0.21)),
                     "A MIDI-triggered PRE envelope lost its delay or buildup.");
        }

        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        juce::TabbedComponent* tabs = nullptr;
        for (auto* child : editor->getChildren())
            if (auto* tabbed = dynamic_cast<juce::TabbedComponent*> (child))
                tabs = tabbed;
        require (tabs != nullptr, "Development editor failed to construct its tabs.");
        tabs->setCurrentTabIndex (tabs->getTabNames().indexOf ("Distortion"));
        auto* distortionTabs = dynamic_cast<juce::TabbedComponent*> (tabs->getCurrentContentComponent());
        require (distortionTabs != nullptr && distortionTabs->getNumTabs() == 8,
                 "Development editor failed to construct distortion controls.");
        juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics graphics (image);
        for (int i = 0; i < distortionTabs->getNumTabs(); ++i)
        {
            distortionTabs->setCurrentTabIndex (i);
            editor->paintEntireComponent (graphics, true);
        }
        tabs->setCurrentTabIndex (tabs->getTabNames().indexOf ("Loudness"));
        auto* loudness = tabs->getCurrentContentComponent();
        require (loudness != nullptr, "Loudness editor page is missing");
        auto* modules = dynamic_cast<juce::ComboBox*> (loudness->getChildComponent (0));
        require (modules != nullptr && modules->getNumItems() == 10, "Loudness module selector is incomplete");
        for (auto i = 1; i <= 10; ++i)
        {
            modules->setSelectedId (i, juce::sendNotificationSync);
            editor->paintEntireComponent (graphics, true);
        }
        tabs->setCurrentTabIndex (tabs->getTabNames().indexOf ("Kick & Bass"));
        auto* kickPage = tabs->getCurrentContentComponent();
        require (kickPage != nullptr, "Kick and bass editor page is missing");
        juce::ComboBox* kickModules = nullptr;
        for (auto* child : kickPage->getChildren())
            if (auto* choices = dynamic_cast<juce::ComboBox*> (child))
                kickModules = choices;
        require (kickModules != nullptr && kickModules->getNumItems() == 12, "Kick and bass module selector is incomplete");
        for (auto i = 1; i <= kickModules->getNumItems(); ++i)
        {
            kickModules->setSelectedId (i, juce::sendNotificationSync);
            editor->paintEntireComponent (graphics, true);
        }
        tabs->setCurrentTabIndex (tabs->getTabNames().indexOf ("Modulation"));
        auto* modulation = tabs->getCurrentContentComponent();
        require (modulation != nullptr, "Modulation editor is missing");
        juce::ComboBox* section = nullptr;
        juce::ComboBox* source = nullptr;
        for (auto* child : modulation->getChildren())
            if (auto* choices = dynamic_cast<juce::ComboBox*> (child))
            {
                if (choices->getNumItems() == 2) section = choices;
                if (choices->getNumItems() == mod::sourceCount) source = choices;
            }
        require (source != nullptr && section != nullptr, "Modulation editor selectors are missing");
        for (auto i = 1; i <= source->getNumItems(); ++i)
        {
            source->setSelectedId (i, juce::sendNotificationSync);
            editor->paintEntireComponent (graphics, true);
        }
        section->setSelectedId (2, juce::sendNotificationSync);
        editor->paintEntireComponent (graphics, true);
    }
}

void testSynthesis()
{
    oscillatorTest();
    envelopeTest();
    filterTest();
    hostTempoTest();
    renderingTest();
    retriggerAndGlideTest();
    pitchAndSubTest();
    automationAndPatchesTest();
    distortionIntegrationTest();
}

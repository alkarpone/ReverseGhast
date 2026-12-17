#include "PluginProcessor.h"

#include <chrono>
#include <iostream>
#include <stdexcept>

namespace
{
    using namespace reverseghast;
    using namespace reverseghast::dsp;

    void require (bool condition, const char* message)
    {
        if (! condition) throw std::runtime_error (message);
    }

    void set (PluginProcessor& processor, Param id, float value)
    {
        auto* p = processor.parameterState().getParameter (specFor (id).id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    float sine (int i, double rate, double hz)
    {
        return static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
    }

    float kick (int i, double rate)
    {
        const auto t = i / rate;
        const auto cycles = 48.0 * t + 3.0 * (1.0 - std::exp (-t / 0.023));
        return static_cast<float> (0.85 * std::sin (juce::MathConstants<double>::twoPi * cycles) * std::exp (-t / 0.085));
    }

    void detectorAndEnvelopes (double rate)
    {
        for (auto mode : { KickDetection::peak, KickDetection::rms, KickDetection::transient, KickDetection::filtered })
        {
            KickDetector detector;
            detector.prepare (rate);
            KickSettings::Detector config;
            config.mode = mode;
            config.threshold = -18.0f;
            detector.configure (config);
            int triggers = 0, first = -1;
            const auto spacing = static_cast<int> (rate * 0.58);
            const auto tail = static_cast<int> (rate * 0.42);
            for (int i = 0; i < spacing * 2; ++i)
            {
                const auto x = i % spacing < tail ? kick (i % spacing, rate) : 0.0f;
                if (detector.next ({ x, -x }))
                {
                    if (first < 0) first = i;
                    ++triggers;
                }
            }
            require (triggers == 2 && first >= 0 && first < 0.012 * rate,
                     "Kick detector missed a kick or retriggered on a tail");
        }
        KickDetector filter;
        filter.prepare (rate);
        KickSettings::Detector detectorSettings;
        detectorSettings.hp = 40;
        detectorSettings.lp = 150;
        filter.configure (detectorSettings);
        for (int i = 0; i < static_cast<int> (rate * 0.2); ++i)
        {
            const auto x = 0.55f * sine (i, rate, 3800.0);
            require (! filter.next ({ x, x }), "Frequency-selective detector responded to an out-of-band tone");
        }

        BreakpointCurve custom;
        custom.time = { 0.45f, 0.3f, 0.65f, 0.9f };
        custom.constrain();
        require (custom.time[1] > custom.time[0] && custom.at (0) == 0 && custom.at (1) == 1
                 && std::abs (custom.at (custom.time[2]) - custom.level[2]) < 0.0001f, "Custom curve ordering or interpolation failed");
        require (duckProgress (DuckCurve::exponential, 0.5f) < 0.5f
                 && duckProgress (DuckCurve::logarithmic, 0.5f) > 0.5f, "Recovery shapes collapsed to linear");
        VolumeShaper shaper;
        shaper.prepare (rate);
        KickSettings::Shape shape;
        shape.bypass = false;
        shape.offset = 15;
        shape.attack = 5;
        shape.hold = 20;
        shape.recovery = 90;
        shape.fade = 10;
        shape.curve = DuckCurve::linear;
        const auto at = [&] (float ms) { return static_cast<int> (rate * 0.001 * ms); };
        for (auto mode : { DuckRetrigger::restart, DuckRetrigger::ignore, DuckRetrigger::extend })
        {
            shaper.reset();
            shape.retrigger = mode;
            shaper.configure (shape, 120);
            float previous = 0, sustained = 0;
            for (int i = 0; i < at (265); ++i)
            {
                const auto gain = shaper.next (i == 9 || i == at (75));
                if (i < at (15)) require (gain == 0, "Volume shaper ignored its start offset");
                if (i == at (32)) require (gain > 0.87f, "Volume shaper missed the attack or hold");
                if (i == at (120)) sustained = gain;
                require (std::abs (gain - previous) < 0.025f, "Volume shaper gain jumped during a retrigger");
                previous = gain;
            }
            require ((mode == DuckRetrigger::ignore ? sustained < 0.22f : sustained > 0.52f)
                      && previous < 0.0001f, "Volume shaper retrigger mode or end fade is incorrect");
        }
        shaper.reset();
        shape.sync = true;
        shape.offset = shape.hold = shape.fade = 0;
        shape.attack = 1;
        shape.recovery = 20;
        shaper.configure (shape, 120);
        float timed = 0;
        for (int i = 0; i < at (60); ++i) timed = shaper.next (i == 0);
        require (timed > 0.37f && timed < 0.47f, "BPM shaper recovery did not use the reported tempo");
        shaper.configure (shape, 60);
        const auto afterTempo = shaper.next (false);
        require (std::abs (afterTempo - timed) < 0.01f, "Tempo change jumped the shaper envelope");

        const auto adaptiveAt = [&] (bool longTail)
        {
            AdaptiveDuck adc;
            adc.prepare (rate);
            KickSettings::Adaptive adaptive;
            adaptive.enabled = true;
            adaptive.minimum = 30;
            adaptive.maximum = 140;
            adaptive.hold = 10;
            adc.configure (adaptive);
            float retained = 0, end = 0;
            for (int i = 0; i < at (185); ++i)
            {
                end = adc.next (i == 0, longTail && i < at (165) ? 0.3f : 0.0f);
                if (i == at (100)) retained = end;
            }
            require (end == 0.0f, "Adaptive recovery exceeded its maximum duration");
            return retained;
        };
        require (adaptiveAt (true) > 0.8f && adaptiveAt (false) < 0.1f, "Adaptive recovery did not follow kick-tail duration");
    }

    void grid (double rate)
    {
        RhythmGrid grid;
        KickSettings::Rhythm rhythm;
        KickClock clock;
        clock.valid = clock.playing = true;
        clock.bpm = 137;
        rhythm.division = 9;
        rhythm.swing = 0.22f;
        rhythm.groove = 0.027f;
        const auto step = clock.bpm / (60.0 * rate);
        std::vector<int> events;
        const auto total = juce::roundToInt (2.0 / step);
        for (int offset = 0, block = 0; offset < total; ++block)
        {
            const auto length = std::min (total - offset, std::array { 1, 17, 2111, 128, 509 }[static_cast<size_t> (block) % 5]);
            clock.ppq = offset * step;
            const auto jump = grid.begin (clock, length, rate, rhythm);
            require (jump == (block == 0), "Continuous host PPQ was treated as a locate");
            for (int i = 0; i < length; ++i)
                if (grid.next (i)) events.push_back (offset + i);
            offset += length;
        }
        require (events.size() == 4, "Host grid drifted or emitted a duplicate at a block boundary");
        for (size_t i = 0; i < events.size(); ++i)
        {
            const auto beats = 0.5 * i + rhythm.groove + (i % 2 == 0 ? 0.0 : 0.5 * rhythm.swing);
            require (std::abs (events[i] - juce::roundToInt (beats / step)) <= 1, "Swing or groove was placed on the wrong sample");
        }

        grid.reset();
        rhythm.division = 6;
        rhythm.groove = rhythm.swing = 0;
        clock.ppq = 1.0 - 31.0 * step;
        clock.loopStart = 0;
        clock.loopEnd = 1;
        clock.looping = true;
        grid.begin (clock, 128, rate, rhythm);
        events.clear();
        for (int i = 0; i < 128; ++i)
            if (grid.next (i)) events.push_back (i);
        require (events == std::vector<int> { 31 }, "In-block loop wrap missed or doubled its downbeat");
        clock.playing = false;
        require (grid.begin (clock, 128, rate, rhythm) && ! grid.next (0), "Host stop left a grid event queued");
    }

    struct RenderEngine
    {
        KickBassEngine engine;
        explicit RenderEngine (double rate, int latency = 0) { engine.prepare (rate, latency); }

        std::vector<float> run (const KickSettings& config, int length, double rate, float bassHz, float subHz, bool impulse = false)
        {
            engine.reset();
            std::vector<float> results (static_cast<size_t> (length));
            const std::array sizes { 1, 17, 64, 128, 91 };
            for (int offset = 0, block = 0; offset < length; ++block)
            {
                const auto count = std::min (length - offset, sizes[static_cast<size_t> (block) % sizes.size()]);
                engine.begin (config, {}, count, true);
                KickBassEngine::Chunk key;
                StereoChunk bass;
                DistortionEngine::Samples sub;
                for (int i = 0; i < count; ++i)
                {
                    const auto t = i + offset;
                    const auto in = impulse ? 0.0f : kick (t % static_cast<int> (rate * 0.47), rate);
                    engine.next (key[i], i, { in, in }, t == 11);
                    const auto x = impulse ? (t == 11 ? 1.0f : 0.0f) : 0.2f * sine (t, rate, bassHz);
                    bass[i] = { x, x };
                    sub[i] = impulse ? 0.0f : 0.2f * sine (t, rate, subHz);
                }
                engine.process (bass, sub, key, count);
                engine.finish();
                for (int i = 0; i < count; ++i) results[static_cast<size_t> (offset + i)] = bass[i].left;
                offset += count;
            }
            return results;
        }
    };

    double tone (const std::vector<float>& audio, double rate, double frequency, double from, double to)
    {
        double inPhase = 0, quadrature = 0;
        const auto first = static_cast<int> (from * rate), end = static_cast<int> (to * rate);
        for (auto i = first; i < end; ++i)
        {
            inPhase += audio[static_cast<size_t> (i)] * sine (i, rate, frequency);
            quadrature += audio[static_cast<size_t> (i)] * std::cos (juce::MathConstants<double>::twoPi * frequency * i / rate);
        }
        return 2.0 * std::hypot (inPhase, quadrature) / (end - first);
    }

    void stemsPhaseAndBands (double rate)
    {
        RenderEngine render (rate, 119);
        KickSettings config;
        const auto length = static_cast<int> (0.4 * rate);
        const auto dry = render.run (config, length, rate, 800, 50);
        config.rhythm.trigger = KickTrigger::midi;
        config.shape.bypass = false;
        config.shape.target = DuckTarget::sub;
        config.shape.hold = 140;
        const auto sub = render.run (config, length, rate, 800, 50);
        require (tone (sub, rate, 50, 0.04, 0.12) < 0.15 * tone (dry, rate, 50, 0.04, 0.12)
             && std::abs (tone (sub, rate, 800, 0.04, 0.12) - tone (dry, rate, 800, 0.04, 0.12)) < 0.0001,
                 "Independent protected-sub ducking changed the main stem");

        config.shape.bypass = true;
        config.bands.bypass = false;
        config.bands.lowOnly = true;
        config.bands.band[0].threshold = -40;
        config.bands.band[0].attack = 2;
        config.bands.band[0].depth = 0.9f;
        const auto low = render.run (config, length, rate, 800, 50);
        require (tone (low, rate, 50, 0.04, 0.12) < 0.55 * tone (dry, rate, 50, 0.04, 0.12)
                 && tone (low, rate, 800, 0.04, 0.12) > 0.97 * tone (dry, rate, 800, 0.04, 0.12),
                 "Low-band ducking failed to preserve upper harmonics");
        config.bands.band[0].threshold = 0;
        const auto unity = render.run (config, length, rate, 800, 50);
        require (std::abs (tone (unity, rate, 50, 0.12, 0.22) - 0.2) < 0.003
                 && std::abs (tone (unity, rate, 800, 0.12, 0.22) - 0.2) < 0.003,
                 "Unducked multiband reconstruction changed steady-state magnitude");

        config.bands.bypass = true;
        config.phase.inverted = true;
        config.phase.delay = 2;
        const auto adjusted = render.run (config, length, rate, 0, 0, true);
        const auto i = static_cast<size_t> (11 + juce::roundToInt (0.002 * rate));
        require (adjusted[i] < -0.75f && std::abs (adjusted[11]) < 1.0e-6f,
                 "Polarity or fine time offset was not applied to the bass");
    }

    void sidechain (double rate)
    {
        PluginProcessor processor;
        set (processor, Param::kBypass, 0);
        set (processor, Param::kAdaptive, 1);
        processor.prepareToPlay (rate, 64);
        const auto latency = 175 + static_cast<int> (std::ceil (rate * 0.010));
        require (processor.getLatencySamples() == latency, "Sidechain changed host compensation latency");
        for (auto channels : { 0, 1, 2, 0, 2 })
        {
            auto layout = processor.getBusesLayout();
            layout.inputBuses.set (0, juce::AudioChannelSet::canonicalChannelSet (channels));
            layout.outputBuses.set (0, juce::AudioChannelSet::mono());
            require (processor.setBusesLayout (layout), "Sidechain or mono output layout was rejected");
            processor.reset();
            const auto length = static_cast<int> (rate * 0.12);
            for (int offset = 0, count = 0; offset < length; offset += count)
            {
                count = std::min (length - offset, offset == 0 ? 1 : offset == 1 ? 17 : 2507);
                juce::AudioBuffer<float> audio (std::max (channels, 1), count);
                for (int i = 0; i < count; ++i)
                {
                    const auto x = kick (offset + i, rate);
                    audio.setSample (0, i, offset == 1 && i == 0 ? std::numeric_limits<float>::quiet_NaN() : x);
                    if (channels == 2) audio.setSample (1, i, -x);
                }
                juce::MidiBuffer midi;
                processor.processBlock (audio, midi);
                require (audio.getMagnitude (0, 0, count) == 0.0f, "External audio leaked into instrument output");
            }
            const auto levels = processor.kickBass().levels();
            require (channels > 0 ? (levels.sidePeak > 0.25f && levels.sideRms > 0.08f && levels.triggers == 1)
                                  : (levels.sidePeak == 0 && levels.triggers == 0), "Sidechain activation or meter was incorrect");
            require (processor.getLatencySamples() == latency, "Bus activation changed host latency");
        }
    }

    class PlayHead final : public juce::AudioPlayHead
    {
    public:
        juce::Optional<PositionInfo> getPosition() const override { return position; }
        PositionInfo position;
    };

    void hostAndPreview()
    {
        PluginProcessor processor;
        using P = Param;
        constexpr auto rate = 48000.0;
        PlayHead host;
        processor.setPlayHead (&host);
        host.position.setBpm (120);
        host.position.setPpqPosition (0.75);
        host.position.setIsPlaying (true);
        set (processor, P::kTiming, 2);
        set (processor, P::kTrigger, 1);
        set (processor, P::ampDelay, 0);
        set (processor, P::ampRise, 2);
        processor.prepareToPlay (rate, 128);
        const auto latency = processor.getLatencySamples();
        {
            juce::AudioBuffer<float> audio (2, 12000);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, 1.0f), 131);
            midi.addEvent (juce::MidiMessage::noteOff (1, 48), 9500);
            processor.processBlock (audio, midi);
            require (audio.getMagnitude (0, 6000 + latency) == 0.0f
                     && audio.getMagnitude (6000 + latency, 1500) > 0.02f,
                     "Host-synchronized voice played a MIDI note before the next grid trigger");
        }
        {
            host.position.setIsPlaying (false);
            juce::AudioBuffer<float> audio (2, 10000);
            juce::MidiBuffer midi;
            processor.processBlock (audio, midi);
            require (audio.getMagnitude (9000, 1000) < 1.0e-5f, "Host transport stop left a voice sounding");
            host.position.setPpqPosition ({});
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, 1.0f), 100);
            processor.processBlock (audio, midi);
            require (audio.getMagnitude (100 + latency, 1900) > 0.02f, "Missing host position did not fall back to MIDI timing");
        }
        processor.setPlayHead (nullptr);
        set (processor, P::kTiming, 0);
        set (processor, P::kTrigger, 3);
        auto previewRoute = [&] (int mode)
        {
            set (processor, P::kRoute, static_cast<float> (mode));
            processor.reset();
            processor.kickBass().audition();
            juce::AudioBuffer<float> audio (2, 4096);
            juce::MidiBuffer midi;
            processor.processBlock (audio, midi);
            require (audio.getMagnitude (0, latency) == 0.0f, "Preview was misaligned with the advertised transport latency");
            const auto audible = audio.getMagnitude (latency, 4096 - latency) > 0.015f;
            const auto triggers = processor.kickBass().levels().triggers;
            require (audible == (mode == 1 || mode == 3) && triggers == static_cast<unsigned> (mode >= 2),
                     "Audible or detector-only preview routing failed");
        };
        for (auto mode : { 0, 1, 2, 3 }) previewRoute (mode);
    }

    void sampleAndState()
    {
        PluginProcessor processor;
        processor.prepareToPlay (48000, 128);
        auto& store = processor.kickBass().samples();
        set (processor, Param::kCurve, 4);
        set (processor, Param::kPoint2X, 42.6f);
        set (processor, Param::kPoint2Y, 62.4f);
        set (processor, Param::kSound, 1);
        set (processor, Param::kRoute, 1);
        set (processor, Param::kStart, 4);
        set (processor, Param::kEnd, 85);
        set (processor, Param::kTune, -3);
        for (const auto& extension : { ".wav", ".aiff" })
        {
            juce::TemporaryFile file (extension);
            const auto path = file.getFile().getFullPathName();
            std::unique_ptr<juce::OutputStream> stream = file.getFile().createOutputStream();
            juce::WavAudioFormat wav;
            juce::AiffAudioFormat aiff;
            juce::AudioFormat& format = juce::String (extension) == ".wav" ? static_cast<juce::AudioFormat&> (wav) : aiff;
            auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions{}.withSampleRate (44100)
                .withNumChannels (1).withBitsPerSample (16));
            require (writer != nullptr, "Could not create deterministic sample fixture");
            juce::AudioBuffer<float> audio (1, 4400);
            for (int i = 0; i < audio.getNumSamples(); ++i) audio.setSample (0, i, kick (i, 44100));
            require (writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()), "Could not write sample fixture");
            writer.reset();
            store.load (path);
            for (int tries = 0; tries < 200 && store.view().status == KickSampleStore::Status::loading; ++tries)
                juce::Thread::sleep (5);
            require (store.view().status == KickSampleStore::Status::ready, "WAV/AIFF preview sample did not finish loading");
            processor.kickBass().audition();
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> out (2, 4000);
            processor.processBlock (out, midi);
            require (out.getMagnitude (0, 4000) > 0.03f, "Loaded preview was silent");
            juce::MemoryBlock state;
            processor.getStateInformation (state);
            processor.reset();
            set (processor, Param::kPoint2X, 18);
            processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
            const auto settings = ParameterReader (processor.parameterState()).kickSettings();
            require (store.path() == path && std::abs (settings.shape.custom.time[1] - 0.426f) < 0.0002f
                     && std::abs (settings.shape.custom.level[1] - 0.624f) < 0.0002f, "Sample path or editable curve failed state restoration");
        }
        const juce::TemporaryFile missing (".wav");
        store.load (missing.getFile().getFullPathName());
        for (int tries = 0; tries < 200 && store.view().status == KickSampleStore::Status::loading; ++tries)
            juce::Thread::sleep (5);
        require (store.view().status == KickSampleStore::Status::unavailable, "Missing sample state is ambiguous");
        processor.reset();
        processor.kickBass().audition();
        juce::AudioBuffer<float> out (2, 4000);
        juce::MidiBuffer midi;
        processor.processBlock (out, midi);
        require (out.getMagnitude (0, 4000) == 0.0f, "Missing sample replayed a different sound");
    }

    void collisionAndPhase()
    {
        constexpr double rate = 48000;
        KickBassEngine engine;
        engine.prepare (rate, 0);
        KickSettings config;
        config.spectrum.monitor = true;
        config.spectrum.bypass = false;
        config.spectrum.sensitivity = 1.0f;
        config.spectrum.amount = 1.0f;
        config.spectrum.maximumDb = 7;
        config.spectrum.low = 30;
        config.spectrum.high = 160;
        config.rhythm.trigger = KickTrigger::midi;
        config.detector.threshold = 0;
        engine.analysis().capture();
        float spectralMax = 0.0f;
        for (int block = 0; block < 170; ++block)
        {
            constexpr int count = 128;
            engine.begin (config, {}, count, true);
            KickBassEngine::Chunk key;
            StereoChunk bass;
            DistortionEngine::Samples sub {};
            for (int i = 0; i < count; ++i)
            {
                const auto t = block * count + i;
                const auto k = 0.4f * sine (t - 180, rate, 62);
                const auto b = 0.34f * sine (t, rate, 62);
                engine.next (key[i], i, { k, k }, t == 3099);
                key[i].fundamental = 62;
                key[i].envelope = 0.5f;
                bass[i] = { -b, -b };
            }
            engine.process (bass, sub, key, count);
            engine.finish();
            spectralMax = std::max (spectralMax, engine.levels().spectralDb);
            if (block % 8 == 0) juce::Thread::sleep (5);
        }
        const auto view = engine.analysis().view();
        std::cout << "Phase 05 overlap " << *std::max_element (view.overlap.begin(), view.overlap.end())
                  << ", spectral cut " << spectralMax << " dB, estimated kick " << view.kickFundamental
                  << " Hz, measured positive delay " << view.suggestedMs << " ms\n";
        require (std::abs (view.kickFundamental - 62) < 12 && std::abs (view.bassFundamental - 62) < 0.1f
                 && view.lowKickRms > 0.15f && view.lowBassRms > 0.12f, "Collision analyzer reported incorrect spectral fundamentals or levels");
        require (*std::max_element (view.overlap.begin(), view.overlap.end()) > 0.6f
                 && spectralMax > 0.2f && spectralMax <= 7.01f, "Spectral overlap failed to drive a bounded gain cut");
        require (view.hasSuggestion && view.suggestInvert && std::abs (view.suggestedMs - 3.75f) < 0.7f
                 && view.suggestedCorrelation > 0.94f, "Phase assistant did not recover known delay and polarity");
    }
}

void testKickBass()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        detectorAndEnvelopes (rate);
        grid (rate);
        stemsPhaseAndBands (rate);
        sidechain (rate);
    }
    hostAndPreview();
    sampleAndState();
    collisionAndPhase();
}

void benchmarkKickBass()
{
    using Clock = std::chrono::steady_clock;
    for (int mode = 0; mode < 4; ++mode)
    {
        PluginProcessor processor;
        if (mode > 0)
        {
            auto layout = processor.getBusesLayout();
            layout.inputBuses.set (0, juce::AudioChannelSet::stereo());
            require (processor.setBusesLayout (layout), "Benchmark sidechain layout rejected");
            set (processor, Param::kBypass, 0);
            set (processor, Param::kAdaptive, 1);
        }
        if (mode >= 2) set (processor, Param::kBandBypass, 0);
        if (mode >= 3)
        {
            set (processor, Param::kMonitor, 1);
            set (processor, Param::kSpecBypass, 0);
        }
        constexpr int blocks = 1000, size = 128;
        constexpr double rate = 48000;
        processor.prepareToPlay (rate, size);
        juce::AudioBuffer<float> buffer (2, size);
        juce::MidiBuffer midi;
        midi.ensureSize (1024);
        midi.addEvent (juce::MidiMessage::noteOn (1, 45, 1.0f), 0);
        double elapsed = 0;
        for (int block = -80; block < blocks; ++block)
        {
            for (int i = 0; i < size; ++i)
            {
                const auto k = mode == 0 ? 0.0f : kick (((block + 80) * size + i) % 24000, rate);
                buffer.setSample (0, i, k);
                buffer.setSample (1, i, k);
            }
            const auto start = Clock::now();
            processor.processBlock (buffer, midi);
            if (block >= 0) elapsed += std::chrono::duration<double> (Clock::now() - start).count();
        }
        const std::array names { "Phase 05 bypass", "Fixed and adaptive", "Fixed, adaptive and bands", "Full with collision analysis" };
        std::cout << names[static_cast<size_t> (mode)] << ": " << elapsed / (blocks * size / rate) * 100.0 << "% real time\n";
    }
}

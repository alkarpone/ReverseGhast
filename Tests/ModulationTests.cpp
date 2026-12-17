#include "PluginProcessor.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

void testModulationSources();

namespace
{
    using namespace reverseghast;
    using namespace reverseghast::mod;
    using P = Param;
    void check (bool ok, const char* text) { if (! ok) throw std::runtime_error (text); }
    bool near (float a, float b) { return std::abs (a - b) < 0.001f; }

    Route route (int src, P dest, float depth)
    {
        Route r;
        r.source = src;
        r.destination = dest;
        r.depth = depth;
        return r;
    }

    void stressRoutes (Config& c)
    {
        constexpr std::array audio { P::oscALevel, P::oscBLevel, P::subLevel, P::oscAFine, P::oscBFine,
                                     P::oscAPhase, P::oscADetune, P::oscASpread, P::voiceOutput };
        constexpr std::array control { P::filterCutoff, P::filterResonance, P::distMidADrive, P::imWidth,
                                       P::clInput, P::exAmount, P::kDepth, P::kRecovery };
        c.sources.followers[0].tap = static_cast<int> (Tap::oscillator);
        c.sources.followers[1].tap = static_cast<int> (Tap::sub);
        c.sources.sequences[0].pattern[0].value = 0.6f;
        c.sources.sequences[1].pattern[0].value = -0.5f;
        for (int i = 0; i < maxRoutes; ++i)
        {
            const auto src = i % sourceCount;
            const auto isFollower = src >= followerFirst && src < midiFirst;
            const auto target = isFollower ? P::imWidth : i % 2 == 0 ? control[i % control.size()] : audio[i % audio.size()];
            check (c.add (route (src, target,
                                 i % 3 == 0 ? -0.15f : 0.15f)) > 0, "Could not populate 64 routes");
        }
        check (c.add (route (0, P::oscALevel, 1)) == 0, "Matrix exceeded its fixed route capacity");
    }

    void matrix()
    {
        auto processor = std::make_unique<PluginProcessor>();
        auto& apvts = processor->parameterState();
        auto& engine = processor->modulationEngine();
        const ParameterReader base (apvts);
        auto config = std::make_unique<Config>();
        auto& c = *config;
        for (auto& random : c.sources.randoms) random.min = random.max = 1;
        const auto id = c.add (route (randomFirst, P::oscALevel, 0.6f));
        check (id > 0 && c.duplicate (id), "Route ID or duplication");
        c.remove (id + 1);
        auto second = route (randomFirst + 1, P::oscALevel, -0.2f);
        second.polarity = Polarity::unipolar;
        second.multiplier = randomFirst;
        check (c.add (second) > 0, "Unipolar multiplier route rejected");
        check (c.add (route (randomFirst, P::filterCutoff, 0.5f)) > 0
            && c.add (route (randomFirst, P::filterCutoff, -0.5f)) > 0, "Could not target frequency");
        c.sources.followers[0].tap = static_cast<int> (Tap::processed);
        check (c.add (route (followerFirst, P::oscALevel, 1)) == 0
            && c.add (route (followerFirst, P::clMix, 0.5f)) > 0, "Detector cycle guard");
        check (c.add (route (0, P::distOversampling, 1)) == 0, "Structural destination accepted");
        c.sources.lfos[3].curve.insert ({ 0.25f, 0.2f, 0.6f });
        c.sources.sequences[1].pattern[31] = { -0.62f, 0.37f };
        c.sources.randoms[0].seed = 7132;
        c.sources.midi[0].invert = true;
        c.sources.envelopes[2].releaseTension = 0.48f;
        engine.prepare (48000);
        engine.replace (c);
        const auto run = [&]
        {
            engine.begin ({});
            for (int i = 0; i < 512; ++i)
            {
                engine.clockAt (i);
                engine.step (base, {});
                if ((i % Engine::controlInterval) == 0) engine.evaluate (Update::control, base);
            }
            engine.end();
        };
        run();
        const auto original = base.readBase (P::oscALevel);
        const auto v = engine.parameterPreview (P::oscALevel, original);
        check (near (v.base, original) && near (v.effective, original + 20) && near (v.positive, 30)
            && near (v.negative, -10), "Effective value, signed preview or base parameter isolation");
        check (near (engine.effective (P::filterCutoff, base.readBase (P::filterCutoff)), base.readBase (P::filterCutoff)),
               "Opposite logarithmic routes did not cancel");
        auto* level = apvts.getParameter ("osc_a_level");
        level->setValueNotifyingHost (level->convertTo0to1 (95));
        run();
        check (near (base.readBase (P::oscALevel), 95) && near (engine.effective (P::oscALevel, 95), 100),
               "Host automation or effective range enforcement");
        c.find (id)->bypass = true;
        engine.replace (c);
        run();
        check (near (engine.effective (P::oscALevel, 95), 85), "Route bypass did not converge");
        c.bypass = true;
        engine.replace (c);
        run();
        check (near (engine.effective (P::oscALevel, 95), 95), "Global bypass did not converge");

        juce::MemoryBlock state;
        processor->getStateInformation (state);
        engine.replace ({});
        processor->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        const auto saved = engine.configuration().save();
        check (saved.isEquivalentTo (c.save()), "Versioned state did not restore all source and route data");
        saved.getChildWithName ("Route").setProperty ("destination", "undefined", nullptr);
        auto invalid = Config::load (saved);
        check (invalid.find (id) == nullptr, "Unknown destination became a real route");
        juce::XmlElement legacy ("ReverseGhastState");
        juce::AudioProcessor::copyXmlToBinary (legacy, state);
        processor->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        check (! engine.configuration().bypass && ! engine.configuration().find (id), "Legacy state kept stale modulation data");
    }

    void processorEvents()
    {
        auto processor = std::make_unique<PluginProcessor>();
        auto& engine = processor->modulationEngine();
        auto config = std::make_unique<Config>();
        config->sources.lfos[0].trigger = kick;
        config->sources.lfos[0].rate.hz = 20;
        config->add (route (0, P::oscALevel, 0.3f));
        config->add (route (midiFirst + velocity, P::ampRise, 0.3f));
        auto* kickTrigger = processor->parameterState().getParameter ("kick_trigger");
        kickTrigger->setValueNotifyingHost (kickTrigger->convertTo0to1 (2));
        engine.replace (*config, true);
        processor->prepareToPlay (48000, 256);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buffer (2, 256);
        midi.addEvent (juce::MidiMessage::noteOn (1, 45, 0.8f), 128);
        processor->processBlock (buffer, midi);
        check (near (engine.sourcePreview (0).position, 127.0f / 2400), "Kick LFO lost the MIDI trigger offset");
        const auto rise = engine.parameterPreview (P::ampRise, 220);
        check (near (rise.base, 220) && near (rise.effective, 220 + 105 * 102.0f / 127), "Note velocity did not latch timing at its MIDI offset");
    }

    void playback()
    {
        auto processor = std::make_unique<PluginProcessor>();
        auto& engine = processor->modulationEngine();
        auto config = std::make_unique<Config>();
        stressRoutes (*config);
        juce::AudioBuffer<float> audio (2, 8192);
        juce::MidiBuffer midi;
        midi.ensureSize (1024);
        for (auto rate : { 44100.0, 48000.0, 96000.0 })
        {
            processor->prepareToPlay (rate, 1024);
            engine.replace (*config, true);
            for (auto n : { 1, 17, 501, 8192 })
            {
                audio.setSize (2, n, false, false, true);
                if (n == 17) midi.addEvent (juce::MidiMessage::noteOn (1, 45, 0.8f), 5);
                if (n == 501) midi.addEvent (juce::MidiMessage::aftertouchChange (1, 45, 127), 437);
                processor->processBlock (audio, midi);
                for (int ch = 0; ch < 2; ++ch)
                    for (int j = 0; j < n; ++j)
                        check (std::isfinite (audio.getSample (ch, j)) && std::abs (audio.getSample (ch, j)) <= 1,
                               "Unbounded or nonfinite output with 64 modulation routes");
            }
        }
        std::atomic<bool> start { false };
        std::thread producer ([&]
        {
            while (! start.load (std::memory_order_acquire)) std::this_thread::yield();
            for (int i = 0; i < 400; ++i)
            {
                config->bypass = i % 4 == 0;
                config->sources.lfos[0].curve.points[1].y = (i % 20) * 0.05f;
                engine.replace (*config);
            }
        });
        start.store (true, std::memory_order_release);
        bool finite = true;
        audio.setSize (2, 128, false, false, true);
        for (int i = 0; i < 400; ++i)
        {
            processor->processBlock (audio, midi);
            finite = finite && std::isfinite (audio.getMagnitude (0, 128));
        }
        producer.join();
        const auto raw = processor->parameterState().getRawParameterValue ("osc_a_level")->load();
        check (finite && near (raw, specFor (P::oscALevel).initial), "Concurrent route exchange changed base or corrupted playback");
    }
}

void testModulation()
{
    std::array<int, 5> counts {};
    for (const auto& entry : reverseghast::mod::destinations())
    {
        ++counts[static_cast<int> (entry.update)];
        check (entry.routable() || *entry.reason != '\0', "Destination exclusion has no technical reason");
    }
    std::cout << "Destination classes: " << counts[0] << " audio, " << counts[1] << " control, "
              << counts[2] << " event, " << counts[3] << " automation only, " << counts[4] << " structural or analysis\n";
    testModulationSources();
    matrix();
    processorEvents();
    playback();
}

void benchmarkModulation()
{
    constexpr int blocks = 15000, size = 128;
    constexpr double rate = 48000;
    auto processor = std::make_unique<reverseghast::PluginProcessor>();
    auto& engine = processor->modulationEngine();
    juce::AudioBuffer<float> audio (2, size);
    juce::MidiBuffer midi;
    for (bool enabled : { false, true })
    {
        processor->prepareToPlay (rate, size);
        auto config = std::make_unique<reverseghast::mod::Config>();
        if (enabled) stressRoutes (*config);
        engine.replace (*config, true);
        midi.addEvent (juce::MidiMessage::noteOn (1, 45, 1.0f), 0);
        for (int i = 0; i < 200; ++i) processor->processBlock (audio, midi);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < blocks; ++i) processor->processBlock (audio, midi);
        const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::cout << (enabled ? "64 routes" : "Empty matrix") << ": "
                  << 100.0 * seconds / (blocks * size / rate) << "% real time, "
                  << seconds * 1.0e6 / blocks << " us/block\n";
    }
}

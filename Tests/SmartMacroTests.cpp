#include "FactoryPatches.h"
#include "PluginProcessor.h"
#include <chrono>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>

namespace
{
    using namespace reverseghast;
    using namespace smart;
    using P = Param;

    void check (bool ok, const char* text) { if (! ok) throw std::runtime_error (text); }
    bool near (float a, float b, float tolerance = 0.006f) { return std::abs (a - b) <= tolerance; }

    void hostSet (PluginProcessor& processor, P p, float value)
    {
        auto* parameter = processor.parameterState().getParameter (specFor (p).id);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    }

    Mapping mapping (P destination, float amount)
    {
        auto m = Mapping::forDestination (destination);
        m.depth = std::copysign (1.0f, amount);
        m.maximum = std::abs (amount);
        return m;
    }

    mod::Route route (int src, P p, float depth)
    {
        mod::Route r;
        r.source = src;
        r.destination = p;
        r.depth = depth;
        return r;
    }

    void curves()
    {
        check (mod::destination (P::macroUser4).update == mod::Update::control, "Macro is missing its registry rate");
        check (! canMap (P::macroMass) && ! canMap (P::distOversampling) && ! canMap (P::count)
               && canMap (P::ampHold), "Unsafe structural or recursive mapping accepted");
        auto m = mapping (P::distMidADrive, 12);
        m.threshold = 0.2f;
        m.upper = 20;
        check (m.contribution (0.2f, 6) == 0 && near (m.contribution (0.6f, 6), 6), "Activation or linear response");
        m.response = Response::exponential;
        check (near (m.contribution (0.6f, 6), 1.5f), "Exponential response");
        m.response = Response::logarithmic;
        check (near (m.contribution (0.6f, 6), 12 * std::log (4.5f) / std::log (8.0f)), "Logarithmic response");
        m.response = Response::smooth;
        check (near (m.contribution (0.4f, 6), 1.875f), "S response");
        m.response = Response::custom;
        m.curve.points[1] = { 0.5f, 0.75f, 0 };
        check (near (m.contribution (0.6f, 6), 9) && near (m.contribution (0.6f, 19), 1), "Breakpoint or upper cap");
        m.depth = -0.5f;
        m.lower = 8;
        m.minimum = 4;
        check (near (m.contribution (0.6f, 15), -4.75f) && m.contribution (1, 7) == 0, "Inversion or lower cap");
        m.bypass = true;
        check (m.contribution (0.85f, 15) == 0, "Mapping bypass");
        m.depth = std::numeric_limits<float>::quiet_NaN();
        check (m.sanitize() && m.depth == 0, "Nonfinite mapping sanitation");
        auto f = mapping (P::filterCutoff, -1.5f);
        f.octaves = true;
        check (near (f.contribution (1, 2000), 2000 * (std::exp2 (-1.5f) - 1)), "Octave scaling");

        for (int i = 0; i < static_cast<int> (Profile::count); ++i)
        {
            Config c;
            c.selectProfile (static_cast<Profile> (i));
            for (int j = 0; j < signatureCount; ++j)
                check (std::count_if (c.mappings[j].begin(), c.mappings[j].end(),
                                     [] (const Mapping& m) { return m.active(); }) >= 5, "Factory mapping missing");
        }
    }

    void evaluation()
    {
        auto processor = std::make_unique<PluginProcessor>();
        auto& engine = processor->modulationEngine();
        ParameterReader reader (processor->parameterState());
        auto config = std::make_unique<mod::Config>();
        auto& smart = config->smartMacros;
        smart.mappings[9][0] = mapping (P::distMidADrive, 10);
        smart.mappings[9][0].upper = 21;
        smart.mappings[10][0] = mapping (P::distMidADrive, 16);
        smart.mappings[10][0].upper = 21;
        smart.mappings[10][1] = mapping (P::ampHold, 9);
        smart.mappings[10][2] = mapping (P::oscASpread, 20);
        const auto hold = reader.readBase (P::ampHold);
        config->sources.randoms[0].min = config->sources.randoms[0].max = 1;
        check (config->add (route (mod::randomFirst, P::distMidADrive, -0.25f)) != 0, "Direct modulation route");
        auto& lfo = config->sources.lfos[0];
        lfo.waveform = mod::sine;
        lfo.rate.hz = 18.75f;
        lfo.phase = 0.25f;
        check (config->add (route (0, P::macroUser1, 0.6f)) != 0, "LFO macro route rejected");
        config->sources.followers[0].tap = static_cast<int> (mod::Tap::processed);
        check (config->add (route (mod::followerFirst, P::macroUser1, 1)) == 0, "Transitive follower cycle");
        check (config->add (route (mod::followerFirst, P::macroUser2, 1)) == 0, "Transient follower cycle");
        auto safe = route (mod::followerFirst, P::macroUser4, 0.25f);
        smart.mappings[12][0] = mapping (P::clMix, -10);
        check (config->add (safe) > 0, "Safe processed follower rejected");
        smart.mappings[12][1] = mapping (P::subLevel, 6);
        check (! config->accepts (safe), "Edited mode failed to suspend a feedback route");
        const auto inverse = route (mod::midiFirst + mod::wheel, P::macroUser4, 1);
        check (config->add (inverse) > 0, "MIDI macro route rejected");
        hostSet (*processor, P::macroUser1, 60);
        hostSet (*processor, P::macroUser2, 75);
        engine.prepare (48000);
        engine.replace (*config);
        auto run = [&] (int samples)
        {
            engine.begin ({}, &reader);
            for (int i = 0; i < samples; ++i)
            {
                if (i % mod::Engine::controlInterval == 0) engine.evaluate (mod::Update::control, reader);
                engine.clockAt (i);
                engine.step (reader, {});
            }
            engine.end();
        };
        engine.begin ({}, &reader);
        engine.evaluate (mod::Update::event, reader);
        check (near (engine.effective (P::ampHold, hold), hold + 6.75f), "Event-latched macro destination");
        run (19200);
        auto minMacro = 100.0f, maxMacro = 0.0f;
        for (int i = 0; i < 80; ++i)
        {
            run (64);
            const auto v = engine.parameterPreview (P::macroUser1, 60);
            minMacro = std::min (minMacro, v.effective);
            maxMacro = std::max (maxMacro, v.effective);
        }
        check (minMacro < 36 && maxMacro > 83 && near (reader.readBase (P::macroUser1), 60), "LFO did not propagate or wrote to the macro base");
        const std::uint8_t wheelUp[] { 0xb0, 1, 127 };
        engine.selectNote (45, 0.9f, 0);
        engine.midiEvent (wheelUp, 3);
        run (12000);
        check (near (engine.effective (P::macroUser4, 0), 50)
               && near (engine.effective (P::clMix, 100), 95)
               && near (reader.readBase (P::macroUser4), 0), "MIDI modulation did not feed the effective macro");
        check (near (engine.effective (P::oscASpread, 0), 15), "Control macro did not propagate to an audio destination");
        const auto base = reader.readBase (P::distMidADrive);
        const auto v = engine.parameterPreview (P::distMidADrive, base);
        check (near (base, 6) && v.macro > 12 && v.macro <= 15 && near (v.effective, base + v.macro - 3, 0.04f),
               "Macro summation cap and direct modulation order");
        smart.mappings[9][0] = {};
        smart.mappings[10][0] = {};
        engine.replace (*config);
        const auto before = engine.effective (P::distMidADrive, base);
        run (64);
        const auto first = engine.effective (P::distMidADrive, base);
        check (first < before && first > before - 4, "Mapping removal jumped instead of ramping");
        run (18000);
        check (near (engine.effective (P::distMidADrive, base), 3), "Removed macro did not decay to zero");
        hostSet (*processor, P::macroDarkness, 75);
        const auto cutoff = reader.readBase (P::filterCutoff);
        run (12000);
        const auto classic = engine.effective (P::filterCutoff, cutoff);
        smart.selectProfile (Profile::warehouse);
        engine.replace (*config);
        run (64);
        const auto firstProfile = engine.effective (P::filterCutoff, cutoff);
        run (12000);
        const auto warehouse = engine.effective (P::filterCutoff, cutoff);
        check (warehouse < firstProfile && firstProfile < classic && classic < cutoff && near (cutoff, reader.readBase (P::filterCutoff)),
               "Profile failed to slew or changed its base parameter");
    }

    void stateAndVariations()
    {
        auto processor = std::make_unique<PluginProcessor>();
        loadFactoryPatch (*processor, firstMacroFactoryPatch + 9);
        auto& engine = processor->modulationEngine();
        auto config = std::make_unique<mod::Config> (engine.configuration());
        auto& smart = config->smartMacros;
        smart.names[0] = "Warehouse Air";
        auto& m = smart.mappings[9][0];
        m = mapping (P::exTone, -1.25f);
        m.octaves = true;
        m.response = Response::custom;
        m.curve.points[1] = { 0.65f, 0.42f, -0.3f };
        m.threshold = 0.18f;
        smart.mappings[9][1] = mapping (P::distOversampling, 2);
        smart.mappings[9][2] = mapping (P::macroMass, 15);
        smart.random.seed = 4294967000u;
        smart.random.scope = Scope::complete;
        smart.random.amount = 0.95f;
        smart.random.intensity = 0.9f;
        smart.random.variation = 2;
        smart.random.locked.set (static_cast<size_t> (P::oscALevel));
        smart.random.sections.set (static_cast<size_t> (Scope::distortion));
        hostSet (*processor, P::macroUser1, 61);
        auto internal = route (mod::stepFirst, P::macroUser1, -0.32f);
        config->add (internal);
        engine.replace (*config);
        juce::MemoryBlock state;
        processor->getStateInformation (state);
        auto restored = std::make_unique<PluginProcessor>();
        restored->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        auto saved = std::make_unique<mod::Config> (restored->modulationEngine().configuration());
        const ParameterReader base (processor->parameterState()), loaded (restored->parameterState());
        check (near (loaded.readBase (P::macroUser1), 61) && saved->smartMacros.name (9) == "Warehouse Air"
               && saved->smartMacros.profile == Profile::industrial, "Macro User name/value/profile restoration");
        const auto& loadedMap = saved->smartMacros.mappings[9][0];
        check (loadedMap.response == Response::custom && loadedMap.octaves && near (loadedMap.threshold, 0.18f)
               && near (loadedMap.curve.points[1].y, 0.42f) && near (loadedMap.curve.points[1].tension, -0.3f)
               && saved->smartMacros.mappings[9][1].destination == P::count && saved->find (1) != nullptr,
               "Custom mapping, invalid destination or macro route restoration");
        check (saved->smartMacros.random.seed == smart.random.seed && saved->smartMacros.random.locked == smart.random.locked
               && saved->smartMacros.random.sections == smart.random.sections, "Seed or lock state serialization");

        auto& variation = processor->patchVariation();
        check (variation.generate (false) && restored->patchVariation().generate (false), "Seeded randomizer");
        for (size_t i = 0; i < parameterCount; ++i)
        {
            const auto p = static_cast<P> (i);
            check (base.readBase (p) == loaded.readBase (p), "Seed did not reproduce parameter values");
        }
        const auto after = base.readBase (P::filterCutoff);
        check (variation.selectB (false), "A/B A selection");
        const auto original = base.readBase (P::filterCutoff);
        check (after != original && near (base.readBase (P::oscALevel), loaded.readBase (P::oscALevel))
               && near (base.readBase (P::distMidADrive), loaded.readBase (P::distMidADrive))
               && near (base.readBase (P::pitchAmount), loaded.readBase (P::pitchAmount))
               && near (base.readBase (P::subLevel), loaded.readBase (P::subLevel))
               && near (base.readBase (P::voiceOutput), loaded.readBase (P::voiceOutput))
               && near (base.readBase (P::ampRise), loaded.readBase (P::ampRise)), "Randomizer failed to respect locks or preserve flags");
        check (variation.selectB (true) && base.readBase (P::filterCutoff) == after, "A/B B selection");
        check (variation.generate (true) && restored->patchVariation().generate (true)
               && variation.canUndo() && base.readBase (P::filterCutoff) != after,
               "Mutation did not generate a variation");
        for (size_t i = 0; i < parameterCount; ++i)
        {
            const auto p = static_cast<P> (i);
            check (base.readBase (p) == loaded.readBase (p), "Seeded mutation did not reproduce parameter values");
        }
        check (variation.undoMutation() && base.readBase (P::filterCutoff) == after && ! variation.canUndo(), "Undo was not exact");

        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
        auto old = juce::ValueTree::fromXml (*xml);
        old.removeChild (old.getChildWithName (Config::stateType), nullptr);
        for (int i = 0; i < macroCount; ++i) old.removeChild (old.getChildWithProperty ("id", specFor (parameter (i)).id), nullptr);
        juce::MemoryBlock legacy;
        juce::AudioProcessor::copyXmlToBinary (*old.createXml(), legacy);
        restored->setStateInformation (legacy.getData(), static_cast<int> (legacy.getSize()));
        for (int i = 0; i < macroCount; ++i) check (loaded.readBase (parameter (i)) == 0, "Legacy preset macro is not neutral");
    }

    struct Measurement
    {
        float peak = 0, preLimit = 0, energyEarly = 0, energyPeak = 0, sidePeak = 0;
        double cross = 0, leftEnergy = 0, rightEnergy = 0;
        std::vector<float> samples;
    };

    Measurement render (PluginProcessor& processor, double rate, bool automating, bool capture = false)
    {
        constexpr std::array blocks { 127, 511, 1, 17, 128, 257, 1024 };
        const int length = static_cast<int> (0.41 * rate);
        processor.prepareToPlay (rate, 1024);
        juce::AudioBuffer<float> audio (2, 1024);
        juce::MidiBuffer midi;
        midi.ensureSize (256);
        Measurement m;
        if (capture) m.samples.reserve (length);
        int block = 0;
        for (int cursor = 0; cursor < length; ++block)
        {
            const auto n = std::min (blocks[block % blocks.size()], length - cursor);
            audio.setSize (2, n, false, false, true);
            audio.clear();
            if (cursor == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 45, 0.94f), 0);
            if (automating)
                for (const auto p : { P::macroMass, P::macroRage, P::macroPressure, P::macroDestruct, P::macroWidth })
                    hostSet (processor, p, (block % 9 == 0 ? 0.0f : 100.0f));
            processor.processBlock (audio, midi);
            m.preLimit = std::max (m.preLimit, processor.loudnessLevels().limiterInputPeak);
            for (int j = 0; j < n; ++j)
            {
                const auto l = audio.getSample (0, j), r = audio.getSample (1, j);
                check (std::isfinite (l) && std::isfinite (r), "Macro render produced nonfinite output");
                if (capture) m.samples.push_back (l);
                m.peak = std::max ({ m.peak, std::abs (l), std::abs (r) });
                m.sidePeak = std::max (m.sidePeak, std::abs (l - r));
                const auto t = (cursor + j) / rate;
                if (t > 0.027 && t < 0.067) m.energyEarly += l * l;
                if (t > 0.153 && t < 0.193) m.energyPeak += l * l;
                m.cross += l * static_cast<double> (r);
                m.leftEnergy += l * static_cast<double> (l);
                m.rightEnergy += r * static_cast<double> (r);
            }
            cursor += n;
        }
        return m;
    }

    void audioChecks()
    {
        auto processor = std::make_unique<PluginProcessor>();
        loadFactoryPatch (*processor, firstMacroFactoryPatch + 5);
        const auto width = render (*processor, 48000, false);
        check (width.sidePeak > 0.001f && width.cross / std::sqrt (width.leftEnergy * width.rightEnergy) > -0.25,
               "WIDTH made the reference patch mono or excessively anti-correlated");
        for (const auto rate : { 44100.0, 48000.0, 96000.0 })
        {
            loadFactoryPatch (*processor, firstMacroFactoryPatch + 14);
            const auto result = render (*processor, rate, true);
            check (result.peak > 0.02f && result.peak < 0.85f && result.preLimit < 0.98f
                   && result.energyPeak > 4 * result.energyEarly, "Extreme combinations lost headroom or reverse buildup");
        }
        loadFactoryPatch (*processor, firstMacroFactoryPatch + 12);
        hostSet (*processor, P::oscALevel, 0);
        hostSet (*processor, P::oscBLevel, 0);
        hostSet (*processor, P::macroSubForce, 0);
        const auto sub = render (*processor, 48000, false);
        hostSet (*processor, P::macroSubForce, 80);
        hostSet (*processor, P::macroWidth, 100);
        const auto heavy = render (*processor, 48000, false);
        check (heavy.sidePeak < 1.0e-6f && heavy.energyPeak > sub.energyPeak * 1.1f, "Clean mono sub routing or SUB FORCE level");

        loadFactoryPatch (*processor, firstMacroFactoryPatch);
        hostSet (*processor, P::macroMass, 0);
        const auto neutral = render (*processor, 48000, false, true);
        auto config = std::make_unique<mod::Config> (processor->modulationEngine().configuration());
        config->smartMacros.mappings = {};
        processor->modulationEngine().replace (*config);
        const auto empty = render (*processor, 48000, false, true);
        check (neutral.samples == empty.samples, "Neutral macro transport changed the Phase 06 signal path");

        std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
        juce::TabbedComponent* mainTabs = nullptr;
        for (auto* child : editor->getChildren())
            if (auto* tabs = dynamic_cast<juce::TabbedComponent*> (child)) mainTabs = tabs;
        check (mainTabs != nullptr && mainTabs->getTabNames().contains ("Smart Macros"), "No Smart Macros development page");
        mainTabs->setCurrentTabIndex (mainTabs->getTabNames().indexOf ("Smart Macros"));
        auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        check (image.isValid(), "Smart Macro editor snapshot failed");
    }

    void enableAll (PluginProcessor& processor, bool active)
    {
        loadFactoryPatch (processor, firstMacroFactoryPatch + 9);
        auto config = std::make_unique<mod::Config> (processor.modulationEngine().configuration());
        constexpr std::array targets { P::filterCutoff, P::oscAWidth, P::exTone, P::trAttack };
        for (int i = 0; i < macroCount; ++i)
        {
            hostSet (processor, parameter (i), active ? 55.0f : 0.0f);
            if (! active) continue;
            if (i >= signatureCount)
            {
                config->smartMacros.mappings[i][0] = mapping (targets[i - signatureCount], 12);
                config->smartMacros.mappings[i][1] = mapping (P::distMidADrive, 2);
            }
            config->add (route (i % mod::envelopeFirst, parameter (i), 0.24f));
        }
        processor.modulationEngine().replace (*config, true);
    }

    void concurrentEditing()
    {
        auto processor = std::make_unique<PluginProcessor>();
        enableAll (*processor, true);
        auto update = std::make_unique<mod::Config> (processor->modulationEngine().configuration());
        std::exception_ptr error;
        std::thread writer ([&]
        {
            try
            {
                for (int i = 0; i < 150; ++i)
                {
                    update->smartMacros.selectProfile (static_cast<Profile> (i % static_cast<int> (Profile::count)));
                    update->smartMacros.mappings[9][0] = mapping (i % 2 ? P::distMidAShape : P::oscBWidth, 10);
                    processor->modulationEngine().replace (*update);
                }
            }
            catch (...) { error = std::current_exception(); }
        });
        const auto join = juce::ScopeGuard { [&] { if (writer.joinable()) writer.join(); } };
        const auto measured = render (*processor, 48000, true);
        writer.join();
        if (error) std::rethrow_exception (error);
        check (measured.peak < 0.85f, "Concurrent mapping changes caused a spike");
    }
}

void testSmartMacros()
{
    curves();
    evaluation();
    stateAndVariations();
    audioChecks();
    concurrentEditing();
}

void benchmarkSmartMacros()
{
    constexpr int size = 128, blocks = 15000;
    constexpr auto rate = 48000.0;
    for (bool active : { false, true })
    {
        auto processor = std::make_unique<PluginProcessor>();
        enableAll (*processor, active);
        processor->prepareToPlay (rate, size);
        juce::AudioBuffer<float> audio (2, size);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 45, 1.0f), 0);
        for (int b = 0; b < 240; ++b) processor->processBlock (audio, midi);
        const auto start = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b) processor->processBlock (audio, midi);
        const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::cout << (active ? "All 13 macros, 13 LFO routes" : "Neutral macros, no LFO routes")
                  << ": " << seconds * 1.0e6 / blocks << " us/block, "
                  << 100.0 * seconds * rate / (blocks * size) << "% of real time\n";
    }
}

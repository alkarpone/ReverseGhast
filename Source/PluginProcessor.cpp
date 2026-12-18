#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace reverseghast
{
    namespace
    {
        constexpr auto stateType = "ReverseGhastState";
        constexpr auto samplePathProperty = "kickPreviewSamplePath";

        dsp::KickClock readClock (juce::AudioPlayHead* playHead) noexcept
        {
            dsp::KickClock clock;
            if (playHead == nullptr)
                return clock;
            const auto position = playHead->getPosition();
            if (! position)
                return clock;
            const auto bpm = position->getBpm().orFallback (0.0);
            const auto ppq = position->getPpqPosition().orFallback (std::numeric_limits<double>::quiet_NaN());
            clock.bpm = dsp::StageTime::validTempo (bpm);
            clock.valid = std::isfinite (ppq) && std::abs (ppq) < 1.0e9
                       && std::isfinite (bpm) && bpm >= 1.0 && bpm <= 1000.0;
            clock.ppq = clock.valid ? ppq : 0.0;
            clock.playing = position->getIsPlaying();
            if (const auto loop = position->getLoopPoints())
            {
                clock.loopStart = loop->ppqStart;
                clock.loopEnd = loop->ppqEnd;
                clock.looping = position->getIsLooping() && std::isfinite (clock.loopStart) && std::isfinite (clock.loopEnd)
                             && clock.loopEnd > clock.loopStart && std::abs (clock.loopStart) < 1.0e9
                             && std::abs (clock.loopEnd) < 1.0e9;
            }
            return clock;
        }
    }

    PluginProcessor::PluginProcessor()
        : AudioProcessor (BusesProperties().withInput ("Kick Sidechain", juce::AudioChannelSet::stereo(), false)
                                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          parameters (*this, nullptr, stateType, makeParameterLayout()),
          parameterReader (parameters)
    {
        // Keep the FIFO storage stable across host re-preparation while the UI reads it.
        waveform.prepare (16384);
    }

    void PluginProcessor::prepareToPlay (double sampleRate, int)
    {
        prepared = std::isfinite (sampleRate) && sampleRate >= 1000.0;
        if (prepared)
        {
            modulation.prepare (sampleRate);
            voice.prepare (sampleRate);
            distortion.prepare (sampleRate);
            loudness.prepare (sampleRate, distortion.latency());
            kick.prepare (sampleRate, distortion.latency() + loudness.preClipperLatency());
            currentSampleRate.store (static_cast<float> (sampleRate), std::memory_order_relaxed);
        }
        setLatencySamples (prepared ? distortion.latency() + loudness.latency() : 0);
        reset();
        currentTempo.store (120.0f, std::memory_order_relaxed);
    }

    void PluginProcessor::reset()
    {
        if (prepared)
        {
            voice.reset();
            distortion.reset();
            loudness.reset();
            kick.reset();
        }
        modulation.reset();
        detectorTaps = {};
        distortedTap = processedTap = {};
        tapCursor = 0;
        controlRemaining = 0;
        hadDistortedTap = hadProcessedTap = false;
        hostWasPlaying = false;
        pendingKickMidi = false;
        meter.reset();
        loudnessMeter.publish ({});
        compensation.store (0.0f, std::memory_order_relaxed);
        for (auto& level : bandPeaks)
            level.store (0.0f, std::memory_order_relaxed);
    }

    bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
    {
        const auto output = layout.getMainOutputChannelSet();
        if (layout.inputBuses.size() != 1 || layout.outputBuses.size() != 1)
            return false;
        const auto sidechain = layout.getChannelSet (true, 0);
        return (sidechain.isDisabled() || sidechain == juce::AudioChannelSet::mono() || sidechain == juce::AudioChannelSet::stereo())
            && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
    }

    void PluginProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
    {
        const juce::ScopedNoDenormals noDenormals;
        if (! prepared || audio.getNumChannels() == 0)
        {
            audio.clear();
            midi.clear();
            return;
        }

        auto output = getBusBuffer (audio, false, 0);
        const auto side = getBusBuffer (audio, true, 0);
        const auto* sideLeft = side.getNumChannels() > 0 ? side.getReadPointer (0) : nullptr;
        const auto* sideRight = side.getNumChannels() > 1 ? side.getReadPointer (1) : sideLeft;
        const auto clock = readClock (getPlayHead());
        currentTempo.store (static_cast<float> (clock.bpm), std::memory_order_relaxed);

        using P = Param;
        using mod::Tap;
        using mod::Target;
        using mod::Update;
        using Input = dsp::DistortionEngine;
        modulation.begin (clock, &parameterReader);
        const auto effective = parameterReader.withModulation (modulation);
        const auto routed = [&] (std::initializer_list<P> list)
        {
            return std::any_of (list.begin(), list.end(), [this] (P p) { return modulation.targets (p); });
        };
        const auto mainTiming = routed ({ P::ampDelay, P::ampRise, P::ampHold, P::ampFade, P::ampRelease });
        const auto subTiming = routed ({ P::subRise, P::subRelease });
        const auto pitchTiming = routed ({ P::pitchDelay, P::pitchDuration });
        const auto kickTiming = routed ({ P::kOffset, P::kAttack, P::kHold, P::kRecovery, P::kFade });
        const auto adaptiveTiming = routed ({ P::kAdaptAttack, P::kAdaptHold, P::kAdaptMin, P::kAdaptMax });
        const auto getKickSettings = [&]
        {
            auto s = effective.kickSettings();
            if (s.rhythm.timing == dsp::BassTiming::grid && ! clock.valid)
                s.rhythm.timing = dsp::BassTiming::midi;
            s.shape.latchTiming = kickTiming;
            s.adaptive.latchTiming = adaptiveTiming;
            return s;
        };
        auto kickSettings = getKickSettings();
        const auto hostRhythm = kickSettings.rhythm.timing == dsp::BassTiming::grid;
        const auto configureVoice = [&]
        {
            auto s = effective.voiceSettings();
            s.amplitude.latchTiming = mainTiming;
            s.subAmplitude.latchTiming = effective.readBase (P::subFollow) >= 0.5f ? mainTiming : subTiming;
            s.pitch.latchTiming = pitchTiming;
            if (s.amplitude.sync)
            {
                s.amplitude.delay.syncedOffsetMs = modulation.delta (P::ampDelay);
                s.amplitude.rise.syncedOffsetMs = modulation.delta (P::ampRise);
                s.amplitude.hold.syncedOffsetMs = modulation.delta (P::ampHold);
                s.amplitude.fade.syncedOffsetMs = modulation.delta (P::ampFade);
                s.amplitude.release.syncedOffsetMs = modulation.delta (P::ampRelease);
                if (effective.readBase (P::subFollow) >= 0.5f) s.subAmplitude = s.amplitude;
            }
            if (s.pitch.sync)
            {
                s.pitch.delay.syncedOffsetMs = modulation.delta (P::pitchDelay);
                s.pitch.duration.syncedOffsetMs = modulation.delta (P::pitchDuration);
            }
            s.oscillatorA.phase += kickSettings.phase.oscillator;
            s.oscillatorB.phase += kickSettings.phase.oscillator;
            s.sub.phase += kickSettings.phase.sub;
            voice.configure (s, clock.bpm);
        };
        configureVoice();
        if (hostWasPlaying && ! clock.playing)
            voice.pauseRhythm (true);
        voice.setRhythmic (kickSettings.rhythm.timing != dsp::BassTiming::midi);
        const auto discontinuity = kick.begin (kickSettings, clock, output.getNumSamples(), sideLeft != nullptr, modulation.needsKickTrigger());
        if (hostRhythm && discontinuity)
            voice.pauseRhythm (! clock.playing);
        hostWasPlaying = hostRhythm && clock.playing;
        const auto syncVoiceNote = [&]
        {
            modulation.selectNote (voice.selectedNote(), voice.selectedVelocity(), voice.selectedChannel());
        };
        syncVoiceNote();

        auto settings = effective.distortionSettings();
        loudness.configure (effective.loudnessSettings());
        auto* left = output.getWritePointer (0);
        auto* right = output.getNumChannels() > 1 ? output.getWritePointer (1) : nullptr;
        auto cursor = 0;
        auto start = 0;
        auto count = 0;
        auto peak = 0.0f;
        bool midiTrigger = pendingKickMidi;
        const auto audioMod = modulation.any (Update::audio);
        const auto controlMod = modulation.any (Update::control);
        const auto eventMod = modulation.any (Update::event);
        const auto modSamples = modulation.needsSampleWork();
        if (! controlMod) controlRemaining = 0;

        const auto hasOscillator = modulation.needs (Tap::oscillator);
        const auto hasSub = modulation.needs (Tap::sub);
        const auto hasDistorted = modulation.needs (Tap::distorted);
        const auto hasProcessed = modulation.needs (Tap::processed);
        const auto external = modulation.needs (Tap::external) && sideLeft != nullptr;
        const auto preview = modulation.needs (Tap::preview) && kick.previewAvailable();
        if (hasDistorted && ! hadDistortedTap) distortedTap = {};
        if (hasProcessed && ! hadProcessedTap) processedTap = {};
        hadDistortedTap = hasDistorted;
        hadProcessedTap = hasProcessed;
        if (! hasOscillator) detectorTaps[static_cast<int> (Tap::oscillator)] = {};
        if (! hasSub) detectorTaps[static_cast<int> (Tap::sub)] = {};
        detectorTaps[static_cast<int> (Tap::preview)].available = preview;
        dsp::DistortionLevels levels;

        const auto flush = [&]
        {
            if (count == 0)
                return;
            auto* rightChunk = right != nullptr ? right + start : nullptr;
            distortion.process (distortionInput, masterGain, count, nullptr, nullptr, settings, levels, &stems);
            loudness.process (stems, timing, count, left + start, rightChunk,
                              kick.needsOutput() ? &kick : nullptr, &kickInput, hasProcessed ? &processedScratch : nullptr);
            if (hasDistorted || hasProcessed)
            {
                for (int i = 0; i < count; ++i)
                {
                    const auto slot = (tapCursor - static_cast<unsigned> (count) + i) % mod::Engine::tapDelay;
                    if (hasDistorted) distortedTap[slot] = { stems[i].main.left + stems[i].sub, stems[i].main.right + stems[i].sub };
                    if (hasProcessed) processedTap[slot] = processedScratch[i];
                }
            }
            for (int i = start; i < start + count; ++i)
                peak = std::max ({ peak, std::abs (left[i]), right != nullptr ? std::abs (right[i]) : 0.0f });
            start += count;
            count = 0;
        };
        const auto currentVoiceMod = [&]
        {
            using dsp::OscillatorModulation;
            const auto v = [&] (P p) { return modulation.delta (p); };
            dsp::VoiceModulation m;
            m.a = OscillatorModulation { 0.01f * v (P::oscALevel), 0.01f * v (P::oscAFine), (v (P::oscAPhase) + v (P::kPhase)) / 360.0f,
                                         0.01f * v (P::oscAWidth), 0.01f * v (P::oscADetune), 0.01f * v (P::oscASpread) };
            m.b = OscillatorModulation { 0.01f * v (P::oscBLevel), 0.01f * v (P::oscBFine), (v (P::oscBPhase) + v (P::kPhase)) / 360.0f,
                                         0.01f * v (P::oscBWidth), 0.01f * v (P::oscBDetune), 0.01f * v (P::oscBSpread) };
            m.sub.level = 0.01f * v (P::subLevel);
            m.sub.phase = (v (P::subPhase) + v (P::kSubPhase)) / 360.0f;
            if (v (P::voiceOutput) != 0)
            {
                const auto base = parameterReader.readBase (P::voiceOutput);
                m.masterGainDelta = juce::Decibels::decibelsToGain (modulation.effective (P::voiceOutput, base), -60.0f)
                                  - juce::Decibels::decibelsToGain (base, -60.0f);
            }
            return m;
        };
        const auto renderTo = [&] (int end)
        {
            for (; cursor < end; ++cursor)
            {
                if (controlMod && controlRemaining == 0)
                {
                    flush();
                    modulation.evaluate (Update::control, parameterReader);
                    if (modulation.changes (Target::voice)) configureVoice();
                    if (modulation.changes (Target::distortion)) settings = effective.distortionSettings();
                    if (modulation.changes (Target::loudness) || modulation.changes (Target::output))
                        loudness.configure (effective.loudnessSettings());
                    if (modulation.changes (Target::kick))
                    {
                        kickSettings = getKickSettings();
                        kick.updateControls (kickSettings, clock.bpm);
                    }
                    controlRemaining = mod::Engine::controlInterval;
                }
                // Read the sidechain before flush can write to aliased outputs.
                const dsp::Stereo key = sideLeft != nullptr ? dsp::Stereo { sideLeft[cursor], sideRight[cursor] }
                                                            : dsp::Stereo {};
                bool rhythmTrigger = false;
                if (kick.needsOutput())
                {
                    rhythmTrigger = kick.next (kickInput[count], cursor, key, midiTrigger);
                    if (kickInput[count].trigger) modulation.kickEvent();
                }
                if (modSamples || audioMod)
                {
                    modulation.clockAt (cursor);
                    const auto slot = tapCursor % mod::Engine::tapDelay;
                    detectorTaps[static_cast<int> (Tap::distorted)] = { distortedTap[slot], hasDistorted };
                    detectorTaps[static_cast<int> (Tap::processed)] = { processedTap[slot], hasProcessed };
                    detectorTaps[static_cast<int> (Tap::external)] = { key, external };
                    detectorTaps[static_cast<int> (Tap::preview)].stereo = preview ? kickInput[count].rawPreview : dsp::Stereo {};
                    modulation.step (parameterReader, detectorTaps);
                }
                if (rhythmTrigger)
                {
                    if (eventMod)
                    {
                        modulation.evaluate (Update::event, parameterReader);
                        configureVoice();
                    }
                    voice.triggerRhythm();
                }
                midiTrigger = false;
                const auto frame = audioMod ? voice.next (currentVoiceMod()) : voice.next();
                if (hasOscillator) detectorTaps[static_cast<int> (Tap::oscillator)] = { frame.oscillatorTap, true };
                if (hasSub) detectorTaps[static_cast<int> (Tap::sub)] = { { frame.sub, frame.sub }, true };
                if (kick.needsOutput() && (kickSettings.spectrum.monitor || ! kickSettings.spectrum.bypass))
                {
                    kickInput[count].envelope = frame.envelope;
                    kickInput[count].fundamental = voice.midiFundamental();
                }
                distortionInput[Input::preLeft][count] = frame.preEnvelope.left;
                distortionInput[Input::preRight][count] = frame.preEnvelope.right;
                distortionInput[Input::postLeft][count] = frame.main.left;
                distortionInput[Input::postRight][count] = frame.main.right;
                distortionInput[Input::sub][count] = frame.sub;
                distortionInput[Input::envelope][count] = frame.envelope;
                distortionInput[Input::subEnvelope][count] = frame.subEnvelope;
                masterGain[count] = frame.outputGain;
                timing[count] = { frame.motion, frame.fundamental };
                ++tapCursor;
                if (controlMod) --controlRemaining;
                if (++count == Input::chunkSize)
                    flush();
            }
        };
        for (const auto event : midi)
        {
            renderTo (juce::jlimit (cursor, output.getNumSamples(), event.samplePosition));
            const auto status = event.numBytes == 3 ? event.data[0] & 0xf0 : 0;
            const auto noteOn = status == 0x90 && event.data[1] < 128 && event.data[2] > 0 && event.data[2] < 128;
            const auto note = kickSettings.rhythm.note;
            if (noteOn && (note < 0 || note == event.data[1]))
                midiTrigger = true;
            modulation.midiEvent (event.data, event.numBytes);
            const auto noteBoundary = noteOn || status == 0x80 || status == 0x90
                                   || (status == 0xb0 && (event.data[1] == 120 || event.data[1] == 123));
            if (eventMod && noteBoundary)
            {
                if (noteOn) modulation.primeMidiNote (event.data);
                modulation.evaluate (Update::event, parameterReader);
                configureVoice();
            }
            voice.handleMidi (event.data, event.numBytes);
            syncVoiceNote();
        }
        renderTo (output.getNumSamples());
        flush();
        modulation.end();
        pendingKickMidi = midiTrigger;
        kick.finish();
        midi.clear();
        meter.pushInputPeak (levels.input);
        compensation.store (levels.compensationDb, std::memory_order_relaxed);
        for (size_t i = 0; i < bandPeaks.size(); ++i)
            bandPeaks[i].store (levels.band[i], std::memory_order_relaxed);
        meter.pushOutputPeak (peak);
        loudnessMeter.publish (loudness.levels());
        meter.setEnvelopeValue (voice.envelopeValue());
        waveform.push (output);
    }

    dsp::DistortionLevels PluginProcessor::distortionLevels() const noexcept
    {
        dsp::DistortionLevels levels;
        levels.input = meter.getInputPeak();
        levels.compensationDb = compensation.load (std::memory_order_relaxed);
        for (size_t i = 0; i < bandPeaks.size(); ++i)
            levels.band[i] = bandPeaks[i].load (std::memory_order_relaxed);
        return levels;
    }

    double PluginProcessor::getTailLengthSeconds() const
    {
        const auto settings = parameterReader.voiceSettings();
        const auto bpm = tempo();
        const auto preview = parameterReader.kickSettings().preview;
        const auto previewTail = preview.route == dsp::PreviewRoute::off ? 0.0
                               : preview.useSample ? 120.0 : preview.ampDecay * 0.004;
        return 0.4 + std::max ({ previewTail, dsp::ReverseEnvelope::minimumRampSeconds,
                           settings.amplitude.release.seconds (settings.amplitude.sync, bpm),
                           settings.subAmplitude.release.seconds (settings.subAmplitude.sync, bpm) });
    }

    juce::AudioProcessorEditor* PluginProcessor::createEditor()
    {
        return makeDevelopmentEditor (*this);
    }

    void PluginProcessor::getStateInformation (juce::MemoryBlock& destination)
    {
        auto state = parameters.copyState();
        const auto path = kick.samples().path();
        const auto configuration = modulation.configuration();
        state.appendChild (configuration.save(), nullptr);
        state.appendChild (configuration.smartMacros.save(), nullptr);
        if (path.isNotEmpty()) state.setProperty (samplePathProperty, path, nullptr);
        else state.removeProperty (samplePathProperty, nullptr);
        if (const auto xml = state.createXml())
            copyXmlToBinary (*xml, destination);
    }

    void PluginProcessor::setStateInformation (const void* data, int size)
    {
        if (const auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (stateType))
            {
                auto state = juce::ValueTree::fromXml (*xml);
                variation.clear();
                kick.samples().load (state.getProperty (samplePathProperty).toString());
                const auto modState = state.getChildWithName (mod::Config::stateType);
                const auto macroState = state.getChildWithName (smart::Config::stateType);
                auto configuration = mod::Config::load (modState);
                configuration.smartMacros = smart::Config::load (macroState);
                if (modState.isValid()) state.removeChild (modState, nullptr);
                if (macroState.isValid()) state.removeChild (macroState, nullptr);
                parameters.replaceState (completeParameterState (state));
                modulation.replace (std::move (configuration), true);
            }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new reverseghast::PluginProcessor();
}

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

        auto kickSettings = parameterReader.kickSettings();
        const auto hostRhythm = kickSettings.rhythm.timing == dsp::BassTiming::grid && clock.valid;
        if (kickSettings.rhythm.timing == dsp::BassTiming::grid && ! clock.valid)
            kickSettings.rhythm.timing = dsp::BassTiming::midi;
        auto voiceSettings = parameterReader.voiceSettings();
        voiceSettings.oscillatorA.phase += kickSettings.phase.oscillator;
        voiceSettings.oscillatorB.phase += kickSettings.phase.oscillator;
        voiceSettings.sub.phase += kickSettings.phase.sub;
        voice.configure (voiceSettings, clock.bpm);
        if (hostWasPlaying && ! clock.playing)
            voice.pauseRhythm (true);
        voice.setRhythmic (kickSettings.rhythm.timing != dsp::BassTiming::midi);
        const auto discontinuity = kick.begin (kickSettings, clock, output.getNumSamples(), sideLeft != nullptr);
        if (hostRhythm && discontinuity)
            voice.pauseRhythm (! clock.playing);
        hostWasPlaying = hostRhythm && clock.playing;

        const auto settings = parameterReader.distortionSettings();
        loudness.configure (parameterReader.loudnessSettings());
        auto* left = output.getWritePointer (0);
        auto* right = output.getNumChannels() > 1 ? output.getWritePointer (1) : nullptr;
        auto cursor = 0;
        auto start = 0;
        auto count = 0;
        auto peak = 0.0f;
        bool midiTrigger = pendingKickMidi;
        const auto kickOutput = kick.needsOutput();
        dsp::DistortionLevels levels;
        const auto flush = [&]
        {
            if (count == 0)
                return;
            auto* rightChunk = right != nullptr ? right + start : nullptr;
            distortion.process (distortionInput, masterGain, count, nullptr, nullptr, settings, levels, &stems);
            loudness.process (stems, timing, count, left + start, rightChunk, kickOutput ? &kick : nullptr, &kickInput);
            for (int i = start; i < start + count; ++i)
                peak = std::max ({ peak, std::abs (left[i]), right != nullptr ? std::abs (right[i]) : 0.0f });
            start += count;
            count = 0;
        };
        const auto renderTo = [&] (int end)
        {
            using Input = dsp::DistortionEngine;
            for (; cursor < end; ++cursor)
            {
                // JUCE can alias a sidechain channel to an output channel.
                // Capture each sample in this chunk before flush writes outputs.
                if (kickOutput)
                {
                    const dsp::Stereo key = sideLeft != nullptr ? dsp::Stereo { sideLeft[cursor], sideRight[cursor] }
                                                                : dsp::Stereo {};
                    if (kick.next (kickInput[count], cursor, key, midiTrigger))
                        voice.triggerRhythm();
                }
                midiTrigger = false;
                const auto frame = voice.next();
                if (kickOutput && (kickSettings.spectrum.monitor || ! kickSettings.spectrum.bypass))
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
                if (++count == Input::chunkSize)
                    flush();
            }
        };
        for (const auto event : midi)
        {
            renderTo (juce::jlimit (cursor, output.getNumSamples(), event.samplePosition));
            const auto note = kickSettings.rhythm.note;
            if (event.numBytes == 3 && (event.data[0] & 0xf0) == 0x90 && event.data[1] < 128
                && event.data[2] > 0 && event.data[2] < 128 && (note < 0 || note == event.data[1]))
                midiTrigger = true;
            voice.handleMidi (event.data, event.numBytes);
        }
        renderTo (output.getNumSamples());
        flush();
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
                kick.samples().load (state.getProperty (samplePathProperty).toString());
                parameters.replaceState (completeParameterState (state));
            }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new reverseghast::PluginProcessor();
}

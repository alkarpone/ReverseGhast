#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace reverseghast
{
    namespace
    {
        constexpr auto stateType = "ReverseGhastState";
    }

    PluginProcessor::PluginProcessor()
        : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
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
        }
        meter.reset();
        loudnessMeter.publish ({});
        compensation.store (0.0f, std::memory_order_relaxed);
        for (auto& level : bandPeaks)
            level.store (0.0f, std::memory_order_relaxed);
    }

    bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
    {
        const auto output = layout.getMainOutputChannelSet();
        return layout.inputBuses.isEmpty()
            && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
    }

    void PluginProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
    {
        const juce::ScopedNoDenormals noDenormals;
        audio.clear();
        if (! prepared || audio.getNumChannels() == 0)
        {
            midi.clear();
            return;
        }

        auto bpm = 120.0;
        if (auto* playHead = getPlayHead())
            if (const auto position = playHead->getPosition())
                if (const auto hostBpm = position->getBpm())
                    bpm = dsp::StageTime::validTempo (*hostBpm);
        currentTempo.store (static_cast<float> (bpm), std::memory_order_relaxed);

        voice.configure (parameterReader.voiceSettings(), bpm);
        const auto settings = parameterReader.distortionSettings();
        loudness.configure (parameterReader.loudnessSettings());
        auto* left = audio.getWritePointer (0);
        auto* right = audio.getNumChannels() > 1 ? audio.getWritePointer (1) : nullptr;
        auto cursor = 0;
        auto start = 0;
        auto count = 0;
        auto peak = 0.0f;
        dsp::DistortionLevels levels;
        const auto flush = [&]
        {
            if (count == 0)
                return;
            auto* rightChunk = right != nullptr ? right + start : nullptr;
            distortion.process (distortionInput, masterGain, count, nullptr, nullptr, settings, levels, &stems);
            loudness.process (stems, timing, count, left + start, rightChunk);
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
                const auto frame = voice.next();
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
            renderTo (juce::jlimit (cursor, audio.getNumSamples(), event.samplePosition));
            voice.handleMidi (event.data, event.numBytes);
        }
        renderTo (audio.getNumSamples());
        flush();
        midi.clear();
        meter.pushInputPeak (levels.input);
        compensation.store (levels.compensationDb, std::memory_order_relaxed);
        for (size_t i = 0; i < bandPeaks.size(); ++i)
            bandPeaks[i].store (levels.band[i], std::memory_order_relaxed);
        meter.pushOutputPeak (peak);
        loudnessMeter.publish (loudness.levels());
        meter.setEnvelopeValue (voice.envelopeValue());
        waveform.push (audio);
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
        return 0.4 + std::max ({ dsp::ReverseEnvelope::minimumRampSeconds,
                           settings.amplitude.release.seconds (settings.amplitude.sync, bpm),
                           settings.subAmplitude.release.seconds (settings.subAmplitude.sync, bpm) });
    }

    juce::AudioProcessorEditor* PluginProcessor::createEditor()
    {
        return makeDevelopmentEditor (*this);
    }

    void PluginProcessor::getStateInformation (juce::MemoryBlock& destination)
    {
        if (const auto xml = parameters.copyState().createXml())
            copyXmlToBinary (*xml, destination);
    }

    void PluginProcessor::setStateInformation (const void* data, int size)
    {
        if (const auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (stateType))
                parameters.replaceState (completeParameterState (juce::ValueTree::fromXml (*xml)));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new reverseghast::PluginProcessor();
}

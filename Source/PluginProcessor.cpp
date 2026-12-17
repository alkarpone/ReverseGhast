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
            voice.prepare (sampleRate);
        meter.reset();
        currentTempo.store (120.0f, std::memory_order_relaxed);
    }

    void PluginProcessor::reset()
    {
        if (prepared)
            voice.reset();
        meter.reset();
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
        auto* left = audio.getWritePointer (0);
        auto* right = audio.getNumChannels() > 1 ? audio.getWritePointer (1) : nullptr;
        auto cursor = 0;
        auto peak = 0.0f;
        const auto renderTo = [&] (int end)
        {
            for (; cursor < end; ++cursor)
            {
                const auto frame = voice.next();
                if (right == nullptr)
                {
                    left[cursor] = dsp::finiteSample ((0.5f * (frame.main.left + frame.main.right)
                                                      + frame.sub) * frame.outputGain);
                    peak = std::max (peak, std::abs (left[cursor]));
                }
                else
                {
                    left[cursor]  = dsp::finiteSample ((frame.main.left + frame.sub) * frame.outputGain);
                    right[cursor] = dsp::finiteSample ((frame.main.right + frame.sub) * frame.outputGain);
                    peak = std::max ({ peak, std::abs (left[cursor]), std::abs (right[cursor]) });
                }
            }
        };
        for (const auto event : midi)
        {
            renderTo (juce::jlimit (cursor, audio.getNumSamples(), event.samplePosition));
            voice.handleMidi (event.data, event.numBytes);
        }
        renderTo (audio.getNumSamples());
        midi.clear();
        meter.pushOutputPeak (peak);
        meter.setEnvelopeValue (voice.envelopeValue());
        waveform.push (audio);
    }

    double PluginProcessor::getTailLengthSeconds() const
    {
        const auto settings = parameterReader.voiceSettings();
        const auto bpm = tempo();
        return std::max ({ dsp::ReverseEnvelope::minimumRampSeconds,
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

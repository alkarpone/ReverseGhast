#include "PluginProcessor.h"

namespace reverseghast
{
    namespace
    {
        constexpr auto stateType = "ReverseGhastState";

        class PluginEditor final : public juce::AudioProcessorEditor
        {
        public:
            explicit PluginEditor (PluginProcessor& processor)
                : AudioProcessorEditor (processor)
            {
                setSize (360, 140);
            }

            void paint (juce::Graphics& graphics) override
            {
                graphics.fillAll (juce::Colours::black);
                graphics.setColour (juce::Colours::white);
                graphics.setFont (24.0f);
                graphics.drawText (JucePlugin_Name, getLocalBounds(), juce::Justification::centred);
            }
        };
    }

    PluginProcessor::PluginProcessor()
        : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          parameters (*this, nullptr, stateType, {})
    {
    }

    bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
    {
        const auto output = layout.getMainOutputChannelSet();
        return layout.inputBuses.isEmpty()
            && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
    }

    void PluginProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
    {
        audio.clear();
        midi.clear();
    }

    juce::AudioProcessorEditor* PluginProcessor::createEditor()
    {
        return new PluginEditor (*this);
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
                parameters.replaceState (juce::ValueTree::fromXml (*xml));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new reverseghast::PluginProcessor();
}

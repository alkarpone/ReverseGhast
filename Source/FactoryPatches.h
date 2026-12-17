#pragma once

#include "SynthParameters.h"

namespace reverseghast
{
    class PluginProcessor;
    juce::StringArray factoryPatchNames();
    void loadFactoryPatch (PluginProcessor&, int patchIndex);
    void loadFactoryPatch (juce::AudioProcessorValueTreeState&, int patchIndex);
}

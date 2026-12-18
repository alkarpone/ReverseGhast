#pragma once

#include "SynthParameters.h"

namespace reverseghast
{
    class PluginProcessor;
    constexpr int firstMacroFactoryPatch = 29;
    juce::StringArray factoryPatchNames();
    void loadFactoryPatch (PluginProcessor&, int patchIndex);
    void loadFactoryPatch (juce::AudioProcessorValueTreeState&, int patchIndex);
}

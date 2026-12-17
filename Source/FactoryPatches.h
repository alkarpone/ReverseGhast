#pragma once

#include "SynthParameters.h"

namespace reverseghast
{
    juce::StringArray factoryPatchNames();
    void loadFactoryPatch (juce::AudioProcessorValueTreeState&, int patchIndex);
}

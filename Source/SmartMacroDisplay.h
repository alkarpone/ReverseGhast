#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace reverseghast
{
    class PluginProcessor;
    juce::Component* makeSignatureMacroControls (PluginProcessor&);
    juce::Component* makeSmartMacroEditor (PluginProcessor&);
}

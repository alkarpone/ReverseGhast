#pragma once

#include "SynthParameters.h"

namespace reverseghast::ui
{
    const char* parameterHelp (Param);
    const char* modulatorHelp (const juce::String& field);

    inline void describe (juce::Component& component, juce::String title, const juce::String& description)
    {
        component.setTitle (std::move (title));
        if (auto* tooltip = dynamic_cast<juce::SettableTooltipClient*> (&component))
            tooltip->setTooltip (description);
    }

    inline void describeParameter (juce::Component& component, Param parameter, const juce::String& title)
    {
        describe (component, title, parameterHelp (parameter));
        component.setComponentID (specFor (parameter).id);
        component.getProperties().set ("reverseghastParameter", static_cast<int> (parameter));
    }

    inline void describeTab (juce::TabbedComponent& tabs, int index, const char* description)
    {
        if (auto* button = tabs.getTabbedButtonBar().getTabButton (index))
            describe (*button, tabs.getTabNames()[index], description);
    }

    inline void resetParameter (juce::RangedAudioParameter& parameter)
    {
        if (parameter.getValue() == parameter.getDefaultValue())
            return;
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (parameter.getDefaultValue());
        parameter.endChangeGesture();
    }
}

#include "EditorHelp.h"
#include "PluginProcessor.h"

#include <bitset>
#include <stdexcept>

namespace
{
    using namespace reverseghast;

    void require (bool condition, const juce::String& message)
    {
        if (! condition)
            throw std::runtime_error (message.toStdString());
    }

    template <class T>
    T* find (juce::Component& parent, const juce::String& title)
    {
        if (auto* typed = dynamic_cast<T*> (&parent))
            if (title.isEmpty() || typed->getTitle() == title)
                return typed;
        for (auto* child : parent.getChildren())
            if (auto* result = find<T> (*child, title))
                return result;
        return nullptr;
    }

    using Coverage = std::bitset<parameterCount>;

    void inspect (juce::Component& parent, Coverage& coverage)
    {
        if (! parent.isVisible())
            return;
        const auto id = static_cast<int> (parent.getProperties().getWithDefault ("reverseghastParameter", -1));
        if (id >= 0)
        {
            require (! parent.getBounds().isEmpty(), "Empty parameter bounds: " + parent.getTitle());
            coverage.set (static_cast<size_t> (id));
        }
        // JUCE's editable slider and combo box children inherit their parent's help.
        if (auto* tooltip = dynamic_cast<juce::TooltipClient*> (&parent);
            dynamic_cast<juce::Slider*> (&parent) != nullptr || dynamic_cast<juce::ComboBox*> (&parent) != nullptr
            || (dynamic_cast<juce::Button*> (&parent) != nullptr && parent.getTitle().isNotEmpty()))
            require (tooltip != nullptr && tooltip->getTooltip().length() > 25, "Missing control help: " + parent.getTitle());
        for (auto* child : parent.getChildren())
            inspect (*child, coverage);
    }
}

void testDevelopmentEditor()
{
    auto processor = std::make_unique<PluginProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    auto* tabs = find<juce::TabbedComponent> (*editor, {});
    require (tabs != nullptr && tabs->getTabNames() == juce::StringArray {
        "Overview", "Synthesis", "Distortion", "EQ & Dynamics", "Kick & Bass", "Modulation", "Macros", "Output"
    }, "Unexpected editor navigation");

    editor->setSize (850, 495);
    Coverage coverage;
    for (int i = 0; i < tabs->getNumTabs(); ++i)
    {
        tabs->setCurrentTabIndex (i, juce::dontSendNotification);
        auto& page = *tabs->getCurrentContentComponent();
        inspect (page, coverage);
        require (editor->createComponentSnapshot (editor->getLocalBounds()).isValid(), "Unable to paint editor section");
        if (tabs->getCurrentTabName() == "Modulation")
        {
            auto* source = find<juce::ComboBox> (page, "Modulation source");
            auto* view = find<juce::ComboBox> (page, "Modulation view");
            require (source != nullptr && view != nullptr, "Modulation source or matrix selector missing");
            for (int selected = 1; selected <= source->getNumItems(); ++selected)
            {
                source->setSelectedId (selected, juce::sendNotificationSync);
                inspect (page, coverage);
                require (editor->createComponentSnapshot (editor->getLocalBounds()).isValid(), "Unable to paint modulation source");
            }
            view->setSelectedId (2, juce::sendNotificationSync);
            inspect (page, coverage);
        }
        if (tabs->getCurrentTabName() == "Macros")
        {
            auto* macroTabs = find<juce::TabbedComponent> (page, {});
            require (macroTabs != nullptr && macroTabs->getNumTabs() == 2, "Macro mapping or variation view missing");
            macroTabs->setCurrentTabIndex (1, juce::dontSendNotification);
            inspect (page, coverage);
        }
        auto* module = find<juce::ComboBox> (page, "Processing module");
        if (module == nullptr)
            continue;
        auto& band = *find<juce::ComboBox> (page, "Module band");
        for (int selected = 1; selected <= module->getNumItems(); ++selected)
        {
            module->setSelectedId (selected, juce::sendNotificationSync);
            for (int sub = 1; sub <= band.getNumItems(); ++sub)
            {
                band.setSelectedId (sub, juce::sendNotificationSync);
                auto& controls = *find<juce::ToggleButton> (page, "Controls");
                auto& advanced = *find<juce::ToggleButton> (page, "Advanced");
                controls.setToggleState (false, juce::sendNotificationSync);
                require (! advanced.isVisible(), "Advanced controls remained visible while panel was collapsed");
                controls.setToggleState (true, juce::sendNotificationSync);
                advanced.setToggleState (true, juce::sendNotificationSync);
                inspect (page, coverage);
                require (editor->createComponentSnapshot (editor->getLocalBounds()).isValid(), "Unable to paint module");
            }
        }
        const auto lastModule = module->getSelectedId();
        tabs->setCurrentTabIndex (0, juce::dontSendNotification);
        tabs->setCurrentTabIndex (i, juce::dontSendNotification);
        require (module->getSelectedId() == lastModule, "Tab change lost module selection");
    }
    for (size_t i = 0; i < parameterCount; ++i)
    {
        const auto id = static_cast<Param> (i);
        require (coverage.test (i), juce::String ("Parameter editor is unreachable: ") + specFor (id).id);
        require (juce::String (ui::parameterHelp (id)).length() > 25, juce::String ("Missing parameter help: ") + specFor (id).id);
    }

    auto* overview = tabs->getTabContentComponent (0);
    auto* slider = find<juce::Slider> (*overview, "Osc A Level");
    auto* parameter = processor->parameterState().getParameter (specFor (Param::oscALevel).id);
    require (slider != nullptr && parameter != nullptr, "Overview attachment is missing");
    slider->setValue (38.5, juce::sendNotificationSync);
    require (std::abs (parameter->convertFrom0to1 (parameter->getValue()) - 38.5f) < 0.02f, "Editor write missed the host parameter");
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (67));
    require (std::abs (slider->getValue() - 67) < 0.02, "Host parameter update missed the editor control");
    const auto oldRouteState = processor->modulationEngine().configuration().save();
    ui::resetParameter (*parameter);
    require (parameter->getValue() == parameter->getDefaultValue(), "Parameter reset did not restore its default");
    require (oldRouteState.isEquivalentTo (processor->modulationEngine().configuration().save()), "Parameter reset changed modulation state");

    editor->setSize (1380, 760);
    editor->setScaleFactor (1.5f);
    tabs->setCurrentTabIndex (0, juce::dontSendNotification);
    inspect (*overview, coverage);
}

#include "SmartMacroDisplay.h"
#include "CurveCanvas.h"
#include "EditorHelp.h"
#include "PluginProcessor.h"

namespace reverseghast
{
    namespace
    {
        using namespace smart;
        using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
        constexpr auto silent = juce::dontSendNotification;

        juce::String destinationName (Param p)
        {
            const auto& s = specFor (p);
            return juce::String (groupName (s.group)) + " / " + s.label;
        }

        void sliderSetup (juce::Slider& slider, const char* name, double low, double high, double step = 0.01)
        {
            slider.setTitle (name);
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 65, 20);
            slider.setRange (low, high, step);
        }

        void split (juce::Rectangle<int> r, std::initializer_list<juce::Component*> controls)
        {
            auto remaining = static_cast<int> (controls.size());
            for (auto* control : controls)
                control->setBounds (r.removeFromLeft (r.getWidth() / remaining--).reduced (3, 2));
        }

        class MacroControl final : public juce::Component
        {
        public:
            MacroControl (juce::AudioProcessorValueTreeState& state, Param p)
            {
                name.setJustificationType (juce::Justification::centred);
                slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 52, 16);
                slider.setTextValueSuffix ("%");
                slider.setDoubleClickReturnValue (true, 0);
                slider.setWantsKeyboardFocus (true);
                ui::describeParameter (slider, p, specFor (p).label);
                slider.setTooltip (slider.getTooltip() + " Double-click the knob to reset its base.");
                for (auto* item : std::array<juce::Component*, 3> { &name, &slider, &effective }) addAndMakeVisible (item);
                attachment = std::make_unique<Attachment> (state, specFor (p).id, slider);
                effective.setJustificationType (juce::Justification::centred);
                effective.setFont (juce::FontOptions (12.0f));
                effective.setColour (juce::Label::textColourId, juce::Colour (0xff85c8c0));
            }

            void title (const juce::String& text)
            {
                name.setText (text, silent);
                slider.setTitle (text);
            }

            void display (const mod::ParameterPreview& value)
            {
                effective.setText ("Eff. " + juce::String (value.effective, 1) + "%", silent);
                name.setColour (juce::Label::textColourId, std::abs (value.effective - value.base) > 0.001f
                    ? juce::Colour (0xff85c8c0) : juce::Colours::whitesmoke);
            }

            void resized() override
            {
                auto r = getLocalBounds();
                name.setBounds (r.removeFromTop (19));
                effective.setBounds (r.removeFromBottom (18));
                slider.setBounds (r);
            }

        private:
            juce::Label name, effective;
            juce::Slider slider;
            std::unique_ptr<Attachment> attachment;
        };

        class SignatureControls final : public juce::Component, private juce::Timer
        {
        public:
            explicit SignatureControls (PluginProcessor& owner)
                : base (owner.parameterState()), engine (owner.modulationEngine())
            {
                for (int i = 0; i < signatureCount; ++i)
                {
                    const auto p = parameter (i);
                    controls[i] = std::make_unique<MacroControl> (owner.parameterState(), p);
                    controls[i]->title (specFor (p).label);
                    addAndMakeVisible (*controls[i]);
                }
                startTimerHz (24);
            }

            void resized() override
            {
                auto bounds = getLocalBounds();
                for (int i = 0; i < signatureCount; ++i)
                    controls[i]->setBounds (bounds.removeFromLeft (bounds.getWidth() / (signatureCount - i)));
            }

        private:
            void timerCallback() override
            {
                if (! isShowing()) return;
                for (int i = 0; i < signatureCount; ++i)
                {
                    const auto p = parameter (i);
                    controls[i]->display (engine.parameterPreview (p, base.readBase (p)));
                }
            }

            ParameterReader base;
            mod::Engine& engine;
            std::array<std::unique_ptr<MacroControl>, signatureCount> controls;
        };

        class MappingEditor final : public juce::Component
        {
        public:
            MappingEditor (PluginProcessor& owner, ParameterReader& reader) : base (reader), engine (owner.modulationEngine())
            {
                for (auto* c : std::initializer_list<juce::Component*> {
                    &macros, &name, &reset, &copy, &paste, &destination, &add, &mappings, &remove,
                    &response, &inverted, &bypass, &octaves, &canvas, &live, &status })
                    addAndMakeVisible (c);
                status.setJustificationType (juce::Justification::centredLeft);
                destChoices (destination);
                destination.setTextWhenNothingSelected ("Select destination to add");
                destination.setTitle ("New mapping destination");
                mappings.setTitle ("Mapping to edit");
                name.setTitle ("User macro name");
                name.setTextToShowWhenEmpty ("User macro name", juce::Colours::grey);
                name.setInputRestrictions (32);
                macros.setTitle ("Macro to edit");
                response.addItemList (responseNames(), 1);
                response.setTitle ("Response curve");
                response.onChange = [this]
                {
                    if (response.getSelectedId() > 0) edit ([this] (Mapping& m)
                    { m.response = static_cast<Response> (response.getSelectedItemIndex()); }, true);
                };
                inverted.onClick = [this] { edit ([this] (Mapping& m) { m.depth = std::abs (m.depth) * sign(); }); };
                bypass.onClick = [this] { edit ([this] (Mapping& m) { m.bypass = bypass.getToggleState(); }, true); };
                octaves.onClick = [this]
                {
                    edit ([this] (Mapping& m)
                    {
                        m.octaves = octaves.getToggleState();
                        const auto& d = mod::destination (m.destination);
                        m.minimum = 0;
                        m.maximum = m.octaves ? std::min (1.0f, d.span) : Mapping::forDestination (m.destination).maximum;
                    }, true);
                };
                macros.onChange = [this] { selectedMacro = std::max (0, macros.getSelectedItemIndex()); sync (true); };
                mappings.onChange = [this] { selectedMapping = mappings.getSelectedId() - 1; refreshMapping(); };
                name.onReturnKey = name.onFocusLost = [this]
                {
                    if (selectedMacro < signatureCount) return;
                    auto config = engine.configuration();
                    auto& currentName = config.smartMacros.names[selectedMacro - signatureCount];
                    if (currentName == name.getText().trim()) return;
                    currentName = name.getText().trim();
                    publish (std::move (config));
                };
                add.onClick = [this]
                {
                    if (destination.getSelectedId() <= 0) { show ("Select a destination first."); return; }
                    auto config = engine.configuration();
                    auto& list = config.smartMacros.mappings[selectedMacro];
                    const auto free = std::find_if (list.begin(), list.end(), [] (const Mapping& m) { return m.destination == Param::count; });
                    if (free == list.end()) { show ("This macro has 12 mappings."); return; }
                    *free = Mapping::forDestination (static_cast<Param> (destination.getSelectedId() - 1));
                    selectedMapping = static_cast<int> (free - list.begin());
                    publish (std::move (config));
                    show ("Mapping added.");
                };
                remove.onClick = [this]
                {
                    edit ([] (Mapping& m) { m = {}; }, true);
                    show ("Mapping removed.");
                };
                reset.onClick = [this]
                {
                    auto config = engine.configuration();
                    config.smartMacros.reset (selectedMacro);
                    publish (std::move (config));
                    show ("Factory mappings restored for this macro.");
                };
                copy.onClick = [this]
                {
                    if (auto xml = saveMappings (list).createXml())
                        juce::SystemClipboard::copyTextToClipboard (xml->toString());
                    show ("Mappings copied.");
                };
                paste.onClick = [this]
                {
                    const auto xml = juce::parseXML (juce::SystemClipboard::getTextFromClipboard());
                    if (xml == nullptr || ! xml->hasTagName ("Mappings")) { show ("Clipboard has no ReverseGhast mappings."); return; }
                    auto config = engine.configuration();
                    config.smartMacros.mappings[selectedMacro] = loadMappings (juce::ValueTree::fromXml (*xml));
                    publish (std::move (config));
                    show ("Mappings pasted into the selected macro.");
                };
                canvas.setTooltip ("Double-click to add a point. Right-click to remove it. Shift-drag to bend a segment.");
                ui::describe (macros, "Macro to edit", "Select the signature or User macro whose mappings you want to inspect and adjust.");
                ui::describe (destination, "New mapping destination", "Choose the sound parameter to move with the selected macro, then select Add.");
                ui::describe (mappings, "Mapping to edit", "Choose an existing destination mapping for this macro.");
                ui::describe (name, "User macro name", "Name the selected User macro. Its label is saved with the patch.");
                ui::describe (response, "Response curve", "Choose how quickly the destination moves through the macro sweep. Custom uses the breakpoint graph.");
                ui::describe (inverted, "Invert", "Reverse the direction of this mapping so raising the macro moves the destination the other way.");
                ui::describe (bypass, "Bypass mapping", "Pause this mapping while keeping its settings and the macro's other mappings.");
                ui::describe (octaves, "Octave contribution", "Use pitch-like octave shifts for a frequency destination. Switching units resets the mapping's contribution endpoints.");
                ui::describe (add, "Add mapping", "Add the selected destination to this macro, up to 12 destinations.");
                ui::describe (remove, "Remove mapping", "Remove only the selected destination from the macro.");
                ui::describe (reset, "Factory mapping", "Restore the selected macro's mapping defaults for the current profile.");
                ui::describe (copy, "Copy mappings", "Copy all mappings for this macro to the system clipboard.");
                ui::describe (paste, "Paste mappings", "Replace the selected macro's mappings with a compatible group from the clipboard.");
                ui::describe (canvas, "Macro response curve", "Shape the Custom response. Drag points, double-click to add, right-click to remove or Shift-drag to bend the next segment.");
                canvas.changed = [this]
                {
                    const auto shape = curve;
                    edit ([&] (Mapping& m) { m.curve = shape; });
                };
                field (0, "Depth", 0, 100, [this] (Mapping& m, float x) { m.depth = sign() * 0.01f * x; });
                field (1, "Activation (%)", 0, 99, [] (Mapping& m, float x) { m.threshold = 0.01f * x; });
                field (2, "Min. contribution", 0, 1, [] (Mapping& m, float x) { m.minimum = std::min (x, m.maximum); });
                field (3, "Max. contribution", 0, 1, [] (Mapping& m, float x) { m.maximum = x; m.minimum = std::min (x, m.minimum); });
                field (4, "Destination min.", 0, 1, [] (Mapping& m, float x) { m.lower = std::min (x, m.upper); });
                field (5, "Destination max.", 0, 1, [] (Mapping& m, float x) { m.upper = std::max (x, m.lower); });
                ui::describe (sliders[0], "Mapping depth", "Scale the mapping's contribution. Higher depth moves the destination farther. Invert sets its direction.");
                ui::describe (sliders[1], "Activation (%)", "Increase the macro position the mapping must pass before it starts moving the destination.");
                ui::describe (sliders[2], "Minimum contribution", "Set the contribution at the start of the active response before applying depth and destination limits.");
                ui::describe (sliders[3], "Maximum contribution", "Set the contribution at the top of the response before scaling by depth and applying destination limits.");
                ui::describe (sliders[4], "Destination minimum", "Set the lower destination limit for motion from this mapping.");
                ui::describe (sliders[5], "Destination maximum", "Set the upper destination limit for motion from this mapping.");
                sync (true);
            }

            static void destChoices (juce::ComboBox& box, bool includeAll = false)
            {
                int previous = -1;
                for (size_t i = 0; i < parameterCount; ++i)
                {
                    const auto p = static_cast<Param> (i);
                    if (! includeAll && ! canMap (p)) continue;
                    const auto group = specFor (p).group;
                    if (previous != static_cast<int> (group))
                    {
                        box.addSectionHeading (groupName (group));
                        previous = static_cast<int> (group);
                    }
                    box.addItem (destinationName (p), static_cast<int> (i) + 1);
                }
            }

            void sync (bool force = false)
            {
                if (! force && revision == engine.version()) return;
                const auto config = engine.configuration();
                revision = engine.version();
                const auto& smart = config.smartMacros;
                macros.clear (silent);
                for (int i = 0; i < macroCount; ++i) macros.addItem (smart.name (i), i + 1);
                macros.setSelectedId (selectedMacro + 1, silent);
                name.setEnabled (selectedMacro >= signatureCount);
                if (! name.hasKeyboardFocus (false))
                    name.setText (selectedMacro >= signatureCount ? smart.names[selectedMacro - signatureCount] : juce::String {}, false);
                list = smart.mappings[selectedMacro];
                refreshMapping();
            }

            void updateMeters()
            {
                if (selectedMapping < 0) return;
                const auto p = parameter (selectedMacro);
                const auto macro = engine.parameterPreview (p, base.readBase (p));
                const auto& m = list[selectedMapping];
                const auto d = m.destination;
                const auto v = engine.parameterPreview (d, base.readBase (d));
                const auto unit = specFor (d).unit;
                live.setText ("Base " + juce::String (v.base, 2) + "   Effective " + juce::String (v.effective, 2)
                              + "   Mapping target " + juce::String (m.contribution (macro.effective * 0.01f, v.base), 2)
                              + "   All macros " + juce::String (v.macro, 2)
                              + "   Total change " + juce::String (v.effective - v.base, 2) + " " + unit, silent);
                if (canvas.isVisible())
                {
                    canvas.position = std::clamp ((0.01f * macro.effective - m.threshold) / (1 - m.threshold), 0.0f, 1.0f);
                    canvas.repaint();
                }
            }

            void resized() override
            {
                auto r = getLocalBounds().reduced (6);
                auto top = r.removeFromTop (26);
                macros.setBounds (top.removeFromLeft (165).reduced (3, 2));
                name.setBounds (top.removeFromLeft (170).reduced (3, 2));
                split (top, { &reset, &copy, &paste });
                auto selection = r.removeFromTop (27);
                auto left = selection.removeFromLeft (selection.getWidth() / 2);
                add.setBounds (left.removeFromRight (80).reduced (3, 2));
                destination.setBounds (left.reduced (3, 2));
                remove.setBounds (selection.removeFromRight (82).reduced (3, 2));
                mappings.setBounds (selection.reduced (3, 2));
                split (r.removeFromTop (26), { &response, &inverted, &bypass, &octaves });
                status.setBounds (r.removeFromBottom (20));
                live.setBounds (r.removeFromBottom (22));
                auto graph = r.removeFromRight (r.getWidth() / 3).reduced (4);
                canvas.setBounds (graph);
                for (int i = 0; i < 6; i += 2)
                {
                    auto row = r.removeFromTop (27);
                    auto first = row.removeFromLeft (row.getWidth() / 2);
                    labels[i].setBounds (first.removeFromLeft (110));
                    sliders[i].setBounds (first.reduced (4, 2));
                    labels[i + 1].setBounds (row.removeFromLeft (110));
                    sliders[i + 1].setBounds (row.reduced (4, 2));
                }
            }

        private:
            void show (const juce::String& message) { status.setText (message, silent); }
            float sign() const { return inverted.getToggleState() ? -1.0f : 1.0f; }

            template <class Edit> void edit (Edit change, bool refresh = false)
            {
                if (selectedMapping < 0) return;
                auto config = engine.configuration();
                auto& m = config.smartMacros.mappings[selectedMacro][selectedMapping];
                if (m.destination == Param::count) { sync (true); return; }
                change (m);
                m.sanitize();
                list[selectedMapping] = m;
                publish (std::move (config), refresh);
            }

            void publish (mod::Config config, bool refresh = true)
            {
                const auto unsafe = std::any_of (config.routes.begin(), config.routes.end(), [&] (const mod::Route& route)
                { return route.id != 0 && route.destination == parameter (selectedMacro) && ! config.accepts (route); });
                engine.replace (std::move (config));
                revision = engine.version();
                if (refresh) sync (true);
                if (unsafe) show ("An incoming follower route is suspended to prevent feedback.");
            }

            template <class Apply> void field (int i, const char* title, double low, double high, Apply apply)
            {
                labels[i].setText (title, silent);
                addAndMakeVisible (labels[i]);
                sliderSetup (sliders[i], title, low, high);
                addAndMakeVisible (sliders[i]);
                sliders[i].onValueChange = [this, i, apply]
                {
                    edit ([&] (Mapping& m) { apply (m, static_cast<float> (sliders[i].getValue())); });
                    if (i >= 2 && selectedMapping >= 0)
                    {
                        const auto& m = list[selectedMapping];
                        sliders[2].setValue (m.minimum, silent);
                        sliders[3].setValue (m.maximum, silent);
                        sliders[4].setValue (m.lower, silent);
                        sliders[5].setValue (m.upper, silent);
                    }
                };
            }

            void refreshMapping()
            {
                mappings.clear (silent);
                int first = -1;
                for (int i = 0; i < mappingCapacity; ++i)
                    if (list[i].destination != Param::count)
                    {
                        if (first < 0) first = i;
                        mappings.addItem (destinationName (list[i].destination) + (list[i].bypass ? " (bypassed)" : ""), i + 1);
                    }
                if (selectedMapping < 0 || list[selectedMapping].destination == Param::count) selectedMapping = first;
                mappings.setSelectedId (selectedMapping + 1, silent);
                mappings.setTextWhenNothingSelected ("No mappings");
                const auto active = selectedMapping >= 0;
                for (auto* c : std::initializer_list<juce::Component*> { &response, &inverted, &bypass, &octaves, &remove })
                    c->setEnabled (active);
                for (auto& slider : sliders) slider.setEnabled (active);
                canvas.setVisible (false);
                canvas.curve = nullptr;
                live.setText ({}, silent);
                if (! active) return;
                const auto& m = list[selectedMapping];
                const auto& d = mod::destination (m.destination);
                octaves.setEnabled (d.logarithmic);
                response.setSelectedId (static_cast<int> (m.response) + 1, silent);
                inverted.setToggleState (std::signbit (m.depth), silent);
                bypass.setToggleState (m.bypass, silent);
                octaves.setToggleState (m.octaves, silent);
                sliders[0].setValue (100 * std::abs (m.depth), silent);
                sliders[1].setValue (100 * m.threshold, silent);
                for (int i : { 2, 3 })
                {
                    sliders[i].setRange (0, m.octaves ? d.span : d.max - d.min, 0.001);
                    sliders[i].setValue (i == 2 ? m.minimum : m.maximum, silent);
                }
                for (int i : { 4, 5 })
                {
                    sliders[i].setRange (d.min, d.max, 0.001);
                    sliders[i].setValue (i == 4 ? m.lower : m.upper, silent);
                }
                curve = m.curve;
                canvas.curve = &curve;
                canvas.selected = -1;
                canvas.setVisible (m.response == Response::custom);
                updateMeters();
            }

            ParameterReader& base;
            mod::Engine& engine;
            unsigned revision = 0;
            int selectedMacro = 0, selectedMapping = -1;
            MappingList list;
            mod::Curve curve;
            juce::ComboBox macros, destination, mappings, response;
            juce::TextEditor name;
            juce::TextButton add { "Add" }, remove { "Remove" }, reset { "Factory mapping" },
                             copy { "Copy mappings" }, paste { "Paste mappings" };
            juce::ToggleButton inverted { "Invert" }, bypass { "Bypass mapping" }, octaves { "Octave contribution" };
            std::array<juce::Label, 6> labels;
            std::array<juce::Slider, 6> sliders;
            juce::Label live, status;
            CurveCanvas canvas;
        };

        class VariationEditor final : public juce::Component
        {
        public:
            VariationEditor (PluginProcessor& owner) : processor (owner), engine (owner.modulationEngine()),
                                                        variation (owner.patchVariation())
            {
                for (auto* c : std::initializer_list<juce::Component*> { &scope, &seed, &seedLabel, &amount, &amountLabel,
                    &intensity, &intensityLabel, &degree, &randomize, &mutate, &parameterLock, &section, &lock, &lockSection,
                    &clearLocks, &a, &b, &undo, &status, &outputMeter })
                    addAndMakeVisible (c);
                scope.addItemList (scopeNames(), 1);
                scope.setTitle ("Randomization and mutation scope");
                degree.addItemList ({ "Subtle variation", "Moderate variation", "Aggressive variation" }, 1);
                degree.setTitle ("Mutation variation");
                const auto sections = scopeNames();
                for (int i = 0; i < static_cast<int> (Scope::complete); ++i)
                    section.addItem (sections[i], i + 1);
                section.setTextWhenNothingSelected ("Section to lock");
                section.setTitle ("Section to lock");
                MappingEditor::destChoices (parameterLock, true);
                parameterLock.setTextWhenNothingSelected ("Parameter to lock");
                parameterLock.setTitle ("Parameter to lock");
                seed.setTitle ("Deterministic seed");
                seed.setInputRestrictions (10, "0123456789");
                seedLabel.setText ("Seed", silent);
                amountLabel.setText ("Amount (%)", silent);
                intensityLabel.setText ("Intensity (%)", silent);
                sliderSetup (amount, "Randomization amount", 0, 100);
                sliderSetup (intensity, "Mutation intensity", 0, 100);
                ui::describe (scope, "Variation scope", "Choose the part of the patch that Randomize and Mutate can change.");
                ui::describe (degree, "Mutation variation", "Choose the variation size for Mutate. More aggressive settings allow wider jumps.");
                ui::describe (section, "Section to lock", "Choose a patch section to exclude from randomization and mutations.");
                ui::describe (parameterLock, "Parameter to lock", "Choose an individual base parameter to protect from generated changes.");
                ui::describe (seed, "Deterministic seed", "Set the random starting number. Repeat the seed and settings from the same starting patch to reproduce a result.");
                ui::describe (amount, "Randomization amount (%)", "Increase how far Randomize can move eligible values.");
                ui::describe (intensity, "Mutation intensity (%)", "Increase the magnitude of the changes Mutate makes to the current patch.");
                ui::describe (lock, "Lock selected parameter", "Protect the selected parameter from both generation actions.");
                ui::describe (lockSection, "Lock selected section", "Protect the selected group from both generation actions.");
                ui::describe (clearLocks, "Clear all locks", "Remove the parameter and section locks from future generation actions.");
                ui::describe (randomize, "Randomize", "Generate a fresh variation using the selected scope, seed, amount and preserve options.");
                ui::describe (mutate, "Mutate", "Vary the current patch using the selected scope, intensity, variation size and locks.");
                ui::describe (a, "Compare A", "Recall the patch captured before the variation.");
                ui::describe (b, "Compare B", "Recall the generated patch for comparison with A.");
                ui::describe (undo, "Undo mutation", "Recall the patch state from before the most recent mutation.");
                scope.onChange = [this] { update ([this] (RandomSettings& r) { r.scope = static_cast<Scope> (scope.getSelectedItemIndex()); }); };
                degree.onChange = [this] { update ([this] (RandomSettings& r) { r.variation = degree.getSelectedItemIndex(); }); };
                seed.onReturnKey = seed.onFocusLost = [this] { commitSeed(); };
                amount.onValueChange = [this] { update ([this] (RandomSettings& r) { r.amount = 0.01f * static_cast<float> (amount.getValue()); }); };
                intensity.onValueChange = [this] { update ([this] (RandomSettings& r) { r.intensity = 0.01f * static_cast<float> (intensity.getValue()); }); };
                const std::array names { "Preserve pitch", "Preserve sub", "Preserve rhythm", "Preserve output gain", "Preserve kick" };
                const std::array help { "Leave oscillator tuning and pitch-envelope parameters outside generation.",
                    "Protect the dedicated sub controls and the distortion sub-protection settings.",
                    "Keep envelope timing and rhythmic settings stable when generating.",
                    "Keep master output base gain at its current setting while generating.",
                    "Protect the existing kick, routing and ducking settings during generation." };
                for (size_t i = 0; i < preserve.size(); ++i)
                {
                    addAndMakeVisible (preserve[i]);
                    preserve[i].setButtonText (names[i]);
                    ui::describe (preserve[i], names[i], help[i]);
                    preserve[i].onClick = [this, i] { update ([&] (RandomSettings& r) { r.*preserveFlags[i] = preserve[i].getToggleState(); }); };
                }
                lock.onClick = [this]
                {
                    const auto i = parameterLock.getSelectedId() - 1;
                    if (i >= 0)
                    {
                        update ([&] (RandomSettings& r) { r.locked.set (static_cast<size_t> (i), lock.getToggleState()); });
                        sync (true);
                    }
                };
                lockSection.onClick = [this]
                {
                    const auto i = section.getSelectedId() - 1;
                    if (i >= 0)
                    {
                        update ([&] (RandomSettings& r) { r.sections.set (static_cast<size_t> (i), lockSection.getToggleState()); });
                        sync (true);
                    }
                };
                parameterLock.onChange = section.onChange = [this] { showLocks (engine.configuration().smartMacros.random); };
                clearLocks.onClick = [this]
                {
                    update ([] (RandomSettings& r) { r.locked.reset(); r.sections.reset(); });
                    sync (true);
                };
                randomize.onClick = [this] { generate (false); };
                mutate.onClick = [this] { generate (true); };
                a.onClick = [this] { variation.selectB (false); sync (true); };
                b.onClick = [this] { variation.selectB (true); sync (true); };
                undo.onClick = [this] { variation.undoMutation(); sync (true); status.setText ("Previous mutation restored.", silent); };
                sync (true);
            }

            void sync (bool force = false)
            {
                if (! force && revision == engine.version()) return;
                const auto settings = engine.configuration().smartMacros.random;
                revision = engine.version();
                scope.setSelectedId (static_cast<int> (settings.scope) + 1, silent);
                degree.setSelectedId (settings.variation + 1, silent);
                if (! seed.hasKeyboardFocus (false)) seed.setText (juce::String (static_cast<juce::int64> (settings.seed)), false);
                amount.setValue (100 * settings.amount, silent);
                intensity.setValue (100 * settings.intensity, silent);
                for (size_t i = 0; i < preserve.size(); ++i) preserve[i].setToggleState (settings.*preserveFlags[i], silent);
                showLocks (settings);
                const auto comparing = variation.canCompare();
                a.setEnabled (comparing);
                b.setEnabled (comparing);
                a.setToggleState (comparing && ! variation.isB(), silent);
                b.setToggleState (comparing && variation.isB(), silent);
                undo.setEnabled (variation.canUndo());
            }

            void updateMeters()
            {
                const auto levels = processor.loudnessLevels();
                const auto db = [] (float level) { return juce::String (juce::Decibels::gainToDecibels (level, -90.0f), 1); };
                outputMeter.setText ("RMS " + db (levels.rms) + " dBFS   Peak " + db (levels.outputPeak)
                                     + " dBFS   Limiter reduction " + juce::String (levels.limiter, 1) + " dB", silent);
            }

            void resized() override
            {
                auto r = getLocalBounds().reduced (6);
                auto top = r.removeFromTop (27);
                scope.setBounds (top.removeFromLeft (190).reduced (3, 2));
                seedLabel.setBounds (top.removeFromLeft (55));
                seed.setBounds (top.removeFromLeft (120).reduced (3, 2));
                split (top, { &a, &b, &undo });
                auto actions = r.removeFromTop (28);
                auto left = actions.removeFromLeft (actions.getWidth() / 2);
                amountLabel.setBounds (left.removeFromLeft (84));
                randomize.setBounds (left.removeFromRight (100).reduced (3, 2));
                amount.setBounds (left.reduced (3, 2));
                outputMeter.setBounds (actions.reduced (3, 2));
                auto mutation = r.removeFromTop (28);
                degree.setBounds (mutation.removeFromLeft (168).reduced (3, 2));
                intensityLabel.setBounds (mutation.removeFromLeft (90));
                mutate.setBounds (mutation.removeFromRight (104).reduced (3, 2));
                intensity.setBounds (mutation.reduced (3, 2));
                split (r.removeFromTop (27), { &preserve[0], &preserve[1], &preserve[2], &preserve[3], &preserve[4] });
                auto locking = r.removeFromTop (28);
                clearLocks.setBounds (locking.removeFromRight (96).reduced (3, 2));
                auto single = locking.removeFromLeft (locking.getWidth() / 2);
                lock.setBounds (single.removeFromRight (110).reduced (3, 2));
                parameterLock.setBounds (single.reduced (3, 2));
                lockSection.setBounds (locking.removeFromRight (100).reduced (3, 2));
                section.setBounds (locking.reduced (3, 2));
                status.setBounds (r.removeFromTop (23));
            }

        private:
            template <class Setter> void update (Setter setter)
            {
                auto settings = engine.configuration().smartMacros.random;
                setter (settings);
                engine.setRandomSettings (settings);
                revision = engine.version();
            }

            void showLocks (const RandomSettings& settings)
            {
                const auto p = parameterLock.getSelectedId() - 1;
                const auto s = section.getSelectedId() - 1;
                lock.setEnabled (p >= 0);
                lockSection.setEnabled (s >= 0);
                lock.setToggleState (p >= 0 && settings.locked[static_cast<size_t> (p)], silent);
                lockSection.setToggleState (s >= 0 && settings.sections[static_cast<size_t> (s)], silent);
                clearLocks.setEnabled (settings.locked.any() || settings.sections.any());
            }

            void commitSeed()
            {
                if (seed.getText().isEmpty()) return;
                const auto value = static_cast<std::uint32_t> (std::clamp (seed.getText().getLargeIntValue(), juce::int64 { 0 },
                                                                           juce::int64 { UINT32_MAX }));
                if (value != engine.configuration().smartMacros.random.seed)
                    update ([&] (RandomSettings& r) { r.seed = value; });
                seed.setText (juce::String (static_cast<juce::int64> (value)), false);
            }

            void generate (bool mutation)
            {
                commitSeed();
                const auto changed = variation.generate (mutation);
                sync (true);
                status.setText (changed ? "A holds the previous patch. B holds the generated patch." : "Set a value above zero.", silent);
            }

            PluginProcessor& processor;
            mod::Engine& engine;
            PatchVariation& variation;
            unsigned revision = 0;
            static constexpr std::array preserveFlags { &RandomSettings::pitch, &RandomSettings::sub, &RandomSettings::rhythm,
                                                        &RandomSettings::output, &RandomSettings::kick };
            juce::ComboBox scope, degree, parameterLock, section;
            juce::TextEditor seed;
            juce::Slider amount, intensity;
            juce::Label seedLabel, amountLabel, intensityLabel, status, outputMeter;
            std::array<juce::ToggleButton, 5> preserve;
            juce::ToggleButton lock { "Lock parameter" }, lockSection { "Lock section" };
            juce::TextButton randomize { "Randomize" }, mutate { "Mutate" }, clearLocks { "Clear locks" },
                             a { "A" }, b { "B" }, undo { "Undo mutation" };
        };

        class SmartMacroEditor final : public juce::Component, private juce::Timer
        {
        public:
            explicit SmartMacroEditor (PluginProcessor& owner)
                : processor (owner), base (owner.parameterState()), engine (owner.modulationEngine()),
                  mapping (owner, base), variation (owner), tabs (juce::TabbedButtonBar::TabsAtTop)
            {
                profile.addItemList (profileNames(), 1);
                profile.setTitle ("Macro profile");
                ui::describe (profile, "Macro profile", "Replace signature mappings with those of the selected profile. Macro base values, User mappings and DSP parameters stay in place.");
                ui::describe (neutral, "Zero macro bases", "Reset all 13 macro bases to zero. Mappings and modulator routes are retained, so modulation may still move them.");
                profile.onChange = [this]
                {
                    if (profile.getSelectedId() <= 0) return;
                    auto config = engine.configuration();
                    config.smartMacros.selectProfile (static_cast<Profile> (profile.getSelectedItemIndex()));
                    engine.replace (std::move (config));
                    timerCallback();
                };
                neutral.onClick = [this]
                {
                    for (int i = 0; i < macroCount; ++i)
                    {
                        auto* p = processor.parameterState().getParameter (specFor (parameter (i)).id);
                        if (p->getValue() == 0) continue;
                        p->beginChangeGesture();
                        p->setValueNotifyingHost (0);
                        p->endChangeGesture();
                    }
                };
                for (int i = 0; i < macroCount; ++i)
                {
                    controls[i] = std::make_unique<MacroControl> (owner.parameterState(), parameter (i));
                    addAndMakeVisible (*controls[i]);
                }
                tabs.setTabBarDepth (24);
                mappingView.setViewedComponent (&mapping, false);
                variationView.setViewedComponent (&variation, false);
                mappingView.setScrollBarsShown (true, false);
                variationView.setScrollBarsShown (true, false);
                tabs.addTab ("Mappings", juce::Colour (0xff303337), &mappingView, false);
                tabs.addTab ("Randomize and Mutate", juce::Colour (0xff303337), &variationView, false);
                ui::describeTab (tabs, 0, "Edit response curves, destinations and limits for each macro.");
                ui::describeTab (tabs, 1, "Generate patch variations, protect settings with locks and compare A and B.");
                addAndMakeVisible (tabs);
                addAndMakeVisible (profile);
                addAndMakeVisible (neutral);
                refreshProfile();
                startTimerHz (24);
            }

            void resized() override
            {
                auto r = getLocalBounds().reduced (6);
                auto header = r.removeFromTop (29);
                profile.setBounds (header.removeFromLeft (225).reduced (3, 2));
                neutral.setBounds (header.removeFromRight (112).reduced (3, 2));
                auto knobs = r.removeFromTop (94);
                for (int i = 0; i < macroCount; ++i)
                {
                    if (i == signatureCount) knobs.removeFromLeft (12);
                    const auto spacer = i < signatureCount ? 12 : 0;
                    controls[i]->setBounds (knobs.removeFromLeft ((knobs.getWidth() - spacer) / (macroCount - i)));
                }
                tabs.setBounds (r);
                const auto width = std::max (0, r.getWidth() - mappingView.getScrollBarThickness() - 3);
                const auto height = r.getHeight() - tabs.getTabBarDepth() - 3;
                mapping.setSize (width, std::max (265, height));
                variation.setSize (width, std::max (220, height));
            }

        private:
            void refreshProfile()
            {
                const auto smart = engine.configuration().smartMacros;
                revision = engine.version();
                profile.setSelectedId (static_cast<int> (smart.profile) + 1, silent);
                for (int i = 0; i < macroCount; ++i) controls[i]->title (smart.name (i));
            }

            void timerCallback() override
            {
                if (! isShowing()) return;
                if (revision != engine.version()) refreshProfile();
                for (int i = 0; i < macroCount; ++i)
                {
                    const auto p = parameter (i);
                    controls[i]->display (engine.parameterPreview (p, base.readBase (p)));
                }
                if (mapping.isShowing()) { mapping.sync(); mapping.updateMeters(); }
                if (variation.isShowing()) { variation.sync(); variation.updateMeters(); }
            }

            PluginProcessor& processor;
            ParameterReader base;
            mod::Engine& engine;
            MappingEditor mapping;
            VariationEditor variation;
            juce::Viewport mappingView, variationView;
            juce::TabbedComponent tabs;
            juce::ComboBox profile;
            juce::TextButton neutral { "Zero macro bases" };
            std::array<std::unique_ptr<MacroControl>, macroCount> controls;
            unsigned revision = 0;
        };
    }

    juce::Component* makeSignatureMacroControls (PluginProcessor& processor) { return new SignatureControls (processor); }

    juce::Component* makeSmartMacroEditor (PluginProcessor& processor) { return new SmartMacroEditor (processor); }
}

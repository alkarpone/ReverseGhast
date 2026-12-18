#include "ModulationDisplay.h"
#include "EditorHelp.h"
#include "CurveCanvas.h"
#include "PluginProcessor.h"

namespace reverseghast
{
    namespace
    {
        constexpr auto enabledNotification = juce::dontSendNotification;

        void choices (juce::ComboBox& box, const char* text)
        {
            box.addItemList (juce::StringArray::fromTokens (text, "|", ""), 1);
        }

        void sourceChoices (juce::ComboBox& box, const juce::String& first = {})
        {
            if (first.isNotEmpty()) box.addItem (first, mod::sourceCount + 1);
            for (int i = 0; i < mod::sourceCount; ++i)
                box.addItem (mod::sourceName (i), i + 1);
        }

        juce::String targetName (Param p)
        {
            const auto& d = specFor (p);
            return juce::String (groupName (d.group)) + " / " + d.label;
        }

        class SourceDrag final : public juce::Label
        {
        public:
            SourceDrag() { setText ("Drag source", enabledNotification); }
            void mouseDrag (const juce::MouseEvent& event) override
            {
                if (event.getDistanceFromDragStart() > 5)
                    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
                        if (! container->isDragAndDropActive())
                            container->startDragging ("reverseghast-source:" + juce::String (source), this);
            }
            int source = 0;
        };

        class DestinationDrop final : public juce::ComboBox, public juce::DragAndDropTarget
        {
        public:
            bool isInterestedInDragSource (const SourceDetails& d) override
            { return d.description.toString().startsWith ("reverseghast-source:") && getSelectedId() > 0; }
            void itemDropped (const SourceDetails& d) override
            {
                if (assign) assign (d.description.toString().fromLastOccurrenceOf (":", false, false).getIntValue());
            }
            std::function<void (int)> assign;
        };

        class Fields final : public juce::Component
        {
        public:
            explicit Fields (std::function<void()> c) : changed (std::move (c)) {}
            void clear() { entries.clear(); labels.clear(); }
            void operator() (const char*, const char* name, bool& value)
            {
                auto& b = row<juce::ToggleButton> (name);
                b.setToggleState (value, enabledNotification);
                b.onClick = [this, &value, &b] { value = b.getToggleState(); changed(); };
            }
            void operator() (const char*, const char* name, int& value, const char* options)
            {
                auto& b = row<juce::ComboBox> (name);
                choices (b, options);
                b.setSelectedId (value + 1, enabledNotification);
                b.onChange = [this, &value, &b] { value = b.getSelectedId() - 1; changed(); };
            }
            void operator() (const char*, const char* name, int& value, int min, int max)
            {
                if (max > 10000)
                {
                    auto& b = row<juce::TextEditor> (name);
                    b.setInputRestrictions (10, "0123456789");
                    b.setText (juce::String (value), false);
                    const auto apply = [this, &value, &b, min, max]
                    {
                        const auto n = std::clamp (b.getText().getLargeIntValue(), static_cast<juce::int64> (min),
                                                   static_cast<juce::int64> (max));
                        if (n != value) { value = static_cast<int> (n); changed(); }
                    };
                    b.onReturnKey = b.onFocusLost = apply;
                    return;
                }
                auto& s = slider (name, value, min, max, 1);
                s.onValueChange = [this, &value, &s] { value = static_cast<int> (s.getValue()); changed(); };
            }
            void operator() (const char*, const char* name, float& value, float min, float max)
            {
                auto& s = slider (name, value, min, max, max - min > 100 ? 0.1 : 0.001);
                s.onValueChange = [this, &value, &s] { value = static_cast<float> (s.getValue()); changed(); };
            }
            int height() const { return (entries.size() + 1) / 2 * rowHeight; }
            void resized() override
            {
                for (int i = 0; i < entries.size(); ++i)
                {
                    auto bounds = juce::Rectangle<int> ((i % 2) * getWidth() / 2, (i / 2) * rowHeight, getWidth() / 2, rowHeight).reduced (4, 2);
                    labels[i]->setBounds (bounds.removeFromLeft (std::min (125, bounds.getWidth() / 2)));
                    entries[i]->setBounds (bounds);
                }
            }
        private:
            template <class T> T& row (const char* name)
            {
                auto* label = labels.add (new juce::Label());
                label->setText (name, enabledNotification);
                addAndMakeVisible (label);
                auto* control = new T;
                ui::describe (*control, name, ui::modulatorHelp (name));
                entries.add (control);
                addAndMakeVisible (control);
                return *control;
            }

            juce::Slider& slider (const char* name, double value, double min, double max, double interval)
            {
                auto& s = row<juce::Slider> (name);
                s.setSliderStyle (juce::Slider::LinearHorizontal);
                s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 21);
                s.setRange (min, max, interval);
                s.setValue (value, enabledNotification);
                return s;
            }
            static constexpr int rowHeight = 29;
            juce::OwnedArray<juce::Label> labels;
            juce::OwnedArray<juce::Component> entries;
            std::function<void()> changed;
        };

        class ModulationEditor final : public juce::Component, private juce::Timer, public juce::DragAndDropContainer
        {
        public:
            explicit ModulationEditor (PluginProcessor& processor)
                : owner (processor), engine (processor.modulationEngine()), model (engine.configuration()),
                  fields ([this] { publish(); }), revision (engine.version())
            {
                view.addItemList ({ "Modulators", "Matrix" }, 1);
                view.setSelectedId (1, enabledNotification);
                view.onChange = [this] { if (view.getSelectedId() == 2) listRoutes(); resized(); };
                sourceChoices (source);
                source.setSelectedId (1, enabledNotification);
                source.onChange = [this] { rebuildSource(); };
                preview.setJustificationType (juce::Justification::centredRight);
                for (auto* c : std::initializer_list<juce::Component*> { &view, &source, &drag, &preview, &sourcePage, &matrixPage })
                    addAndMakeVisible (c);

                viewport.setViewedComponent (&fields, false);
                viewport.setScrollBarsShown (true, false);
                curve.changed = [this] { publish(); };
                snapX.onClick = [this] { curve.snapX = snapX.getToggleState(); };
                snapY.onClick = [this] { curve.snapY = snapY.getToggleState(); };
                invert.onClick = [this] { curve.curve->invert(); curve.repaint(); publish(); };
                mirror.onClick = [this] { curve.curve->mirrorTime(); curve.repaint(); publish(); };
                resetCurve.onClick = [this]
                {
                    if (shape.getSelectedId() == 2)
                    {
                        *curve.curve = {};
                        curve.curve->size = 2;
                        curve.curve->points[1] = { 1, 1, 0 };
                    }
                    else if (shape.getSelectedId() == 3)
                    {
                        *curve.curve = {};
                        curve.curve->points[1] = { 0.25f, 1, 0.3f };
                    }
                    else
                        *curve.curve = {};
                    curve.selected = -1;
                    curve.repaint();
                    publish();
                };
                shape.addItemList ({ "Triangle", "Ramp", "Pluck" }, 1);
                shape.setSelectedId (1, enabledNotification);
                copy.onClick = [this] { copyCurve(); };
                paste.onClick = [this] { pasteCurve(); };
                step.onChange = [this] { rebuildFields(); };
                ui::describe (curve, "Source curve", "Drag points to change the source over time. Double-click to add a point, right-click to remove it and Shift-drag to change the bend to the next point.");
                for (auto* c : std::initializer_list<juce::Component*> { &viewport, &curve, &snapX, &snapY, &invert, &mirror,
                                                                         &shape, &resetCurve, &copy, &paste, &step })
                    sourcePage.addAndMakeVisible (c);

                sourceChoices (routeSource);
                sourceChoices (sourceFilter, "All sources");
                sourceChoices (multiplier, "No multiplier");
                routeSource.setSelectedId (1, enabledNotification);
                sourceFilter.setSelectedId (mod::sourceCount + 1, enabledNotification);
                multiplier.setSelectedId (mod::sourceCount + 1, enabledNotification);
                sourceFilter.onChange = [this] { listRoutes(); };
                destFilter.setTextToShowWhenEmpty ("Filter destinations", juce::Colours::lightgrey);
                destFilter.onTextChange = [this] { listRoutes(); };
                dest.setTextWhenNothingSelected ("Destination");
                route.setTextWhenNothingSelected ("Select route");
                for (const auto& d : mod::destinations())
                    if (d.routable()) dest.addItem (targetName (d.parameter), static_cast<int> (d.parameter) + 1);
                dest.setSelectedId (static_cast<int> (Param::oscALevel) + 1, enabledNotification);
                dest.assign = [this] (int i) { addRoute (i); };
                route.onChange = [this] { selectRoute (route.getSelectedId()); };
                add.onClick = [this] { addRoute (routeSource.getSelectedId() - 1); };
                duplicate.onClick = [this]
                {
                    if (model.duplicate (selectedRoute)) { publish(); listRoutes (true); }
                    else showStatus ("Route could not be duplicated");
                };
                remove.onClick = [this]
                {
                    model.remove (selectedRoute);
                    selectedRoute = 0;
                    publish();
                    listRoutes();
                };
                clear.onClick = [this] { model.clear(); selectedRoute = 0; publish(); listRoutes(); };
                global.onClick = [this] { model.bypass = global.getToggleState(); publish(); };
                global.setToggleState (model.bypass, enabledNotification);
                choices (polarity, "Native|Unipolar|Bipolar");
                choices (domain, "Normalized|Parameter units");
                polarity.setSelectedId (1, enabledNotification);
                domain.setSelectedId (1, enabledNotification);
                enabled.setToggleState (true, enabledNotification);
                initSlider (depth, "Depth");
                initSlider (tension, "Curve");
                depth.setValue (0.25, enabledNotification);
                const auto edit = [this] { editRoute(); };
                polarity.onChange = domain.onChange = multiplier.onChange = edit;
                routeSource.onChange = dest.onChange = edit;
                enabled.onClick = bypass.onClick = edit;
                depth.onValueChange = tension.onValueChange = edit;
                for (auto* c : std::initializer_list<juce::Component*> { &sourceFilter, &destFilter, &route, &routeSource, &dest,
                        &multiplier, &polarity, &domain, &enabled, &bypass, &global, &depth, &tension, &add,
                        &duplicate, &remove, &clear, &status, &value })
                    matrixPage.addAndMakeVisible (c);
                ui::describe (view, "Modulation view", "Switch between source editing and the route matrix.");
                ui::describe (source, "Modulation source", "Choose the LFO, envelope, sequencer, random, follower or MIDI source to edit.");
                ui::describe (drag, "Drag source", "Drag the selected source to the destination selector in Matrix to create a route to the selected target.");
                ui::describe (snapX, "Snap X", "Snap curve points to the horizontal grid while adding or moving them.");
                ui::describe (snapY, "Snap Y", "Snap curve values to the vertical grid while adding or moving them.");
                ui::describe (invert, "Invert Y", "Flip the selected source curve vertically to reverse its movement.");
                ui::describe (mirror, "Mirror X", "Reverse the selected source curve in time.");
                ui::describe (shape, "Curve template", "Choose the shape that Reset will load into the selected curve.");
                ui::describe (resetCurve, "Reset curve", "Replace the selected source curve with the chosen template. Matrix routes remain in place.");
                ui::describe (copy, "Copy curve", "Copy the selected source curve to the clipboard for another compatible source.");
                ui::describe (paste, "Paste curve", "Replace the selected source curve with a ReverseGhast curve from the clipboard.");
                ui::describe (step, "Step to edit", "Select a sequence cell to edit its value and probability.");
                ui::describe (sourceFilter, "Filter by source", "Show only routes starting from the selected source, or choose All sources.");
                ui::describe (destFilter, "Filter destinations", "Enter part of a destination name to narrow the route list.");
                ui::describe (route, "Route to edit", "Select an existing route, or New route to prepare another assignment.");
                ui::describe (routeSource, "Route source", "Choose the source whose output moves this destination.");
                ui::describe (dest, "Route destination", "Choose the parameter this route moves. Drop a source here to create a route.");
                ui::describe (multiplier, "Route multiplier", "Scale this route with a second source so the movement depends on both sources.");
                ui::describe (polarity, "Route polarity", "Keep the source's native range or convert it to unipolar or bipolar movement.");
                ui::describe (domain, "Depth units", "Use a fraction of the full destination range or its native parameter units for depth.");
                ui::describe (depth, "Route depth", "Increase the amount of movement. Negative depth reverses direction and zero removes this route's contribution.");
                ui::describe (tension, "Route curve", "Bend the response so movement is concentrated near one end of the source range.");
                ui::describe (enabled, "Enable route", "Let this route contribute to its destination.");
                ui::describe (bypass, "Bypass route", "Suspend the selected route while retaining its settings.");
                ui::describe (global, "Bypass modulation matrix", "Suspend the matrix's modulation routes while keeping them available for later use.");
                ui::describe (add, "Add route", "Create an assignment using the chosen source, destination and route fields.");
                ui::describe (duplicate, "Duplicate route", "Copy the selected route into a new slot. Both active routes can contribute.");
                ui::describe (remove, "Remove route", "Remove the selected route, keeping the other assignments and the destination's base value.");
                ui::describe (clear, "Clear all routes", "Remove every matrix route.");
                listRoutes();
                rebuildSource();
                startTimerHz (24);
            }

            ~ModulationEditor() override
            {
                stopTimer();
                engine.setPreviewSource (-1);
                viewport.setViewedComponent (nullptr, false);
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (9);
                auto head = bounds.removeFromTop (30);
                view.setBounds (head.removeFromLeft (125).reduced (2));
                source.setBounds (head.removeFromLeft (158).reduced (2));
                drag.setBounds (head.removeFromLeft (110).reduced (2));
                preview.setBounds (head);
                sourcePage.setVisible (view.getSelectedId() == 1);
                matrixPage.setVisible (view.getSelectedId() == 2);
                sourcePage.setBounds (bounds);
                matrixPage.setBounds (bounds);
                auto content = sourcePage.getLocalBounds();
                if (curve.curve != nullptr)
                {
                    curve.setBounds (content.removeFromTop (std::min (150, content.getHeight() / 2)).reduced (2));
                    split (content.removeFromTop (28), { &snapX, &snapY, &invert, &mirror, &shape, &resetCurve, &copy, &paste });
                }
                else if (step.isVisible())
                    step.setBounds (content.removeFromTop (29).removeFromLeft (145).reduced (2));
                viewport.setBounds (content);
                fields.setSize (std::max (0, content.getWidth() - 18), fields.height());

                auto m = matrixPage.getLocalBounds();
                split (m.removeFromTop (33), { &sourceFilter, &destFilter, &route, &global });
                auto assignment = m.removeFromTop (34);
                routeSource.setBounds (assignment.removeFromLeft (140).reduced (2));
                multiplier.setBounds (assignment.removeFromRight (160).reduced (2));
                dest.setBounds (assignment.reduced (2));
                split (m.removeFromTop (34), { &polarity, &domain, &enabled, &bypass });
                split (m.removeFromTop (34), { &depth, &tension });
                split (m.removeFromTop (34), { &add, &duplicate, &remove, &clear });
                value.setBounds (m.removeFromTop (34).reduced (2));
                status.setBounds (m.removeFromTop (30).reduced (2));
            }

        private:
            static void initSlider (juce::Slider& s, const char* text)
            {
                s.setRange (-1, 1, 0.001);
                s.setSliderStyle (juce::Slider::LinearHorizontal);
                s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 110, 22);
                s.setTextValueSuffix (juce::String (" ") + text);
                s.setTitle (text);
            }

            static void split (juce::Rectangle<int> r, std::initializer_list<juce::Component*> controls)
            {
                auto n = static_cast<int> (controls.size());
                for (auto* control : controls) control->setBounds (r.removeFromLeft (r.getWidth() / n--).reduced (2));
            }

            int sourceIndex() const { return source.getSelectedId() - 1; }
            void showStatus (const juce::String& text) { status.setText (text, enabledNotification); }
            void publish()
            {
                engine.replace (model);
                revision = engine.version();
            }

            void rebuildSource()
            {
                const auto selected = sourceIndex();
                drag.source = selected;
                curve.curve = model.sources.curveFor (selected);
                curve.selected = -1;
                for (auto* c : std::initializer_list<juce::Component*> { &curve, &snapX, &snapY, &invert, &mirror, &shape, &resetCurve, &copy, &paste })
                    c->setVisible (curve.curve != nullptr);
                const auto isStep = selected >= mod::stepFirst && selected < mod::randomFirst;
                step.setVisible (isStep);
                step.clear (enabledNotification);
                if (isStep)
                {
                    const auto& sequence = model.sources.sequences[selected - mod::stepFirst];
                    for (int i = 0; i < sequence.count; ++i)
                        step.addItem ("Step " + juce::String (i + 1), i + 1);
                    step.setSelectedId (1, enabledNotification);
                }
                rebuildFields();
            }

            void rebuildFields()
            {
                fields.clear();
                const auto selected = sourceIndex();
                model.sources.visit (selected, [this] (auto& s) { s.fields (fields); });
                if (selected >= mod::stepFirst && selected < mod::randomFirst)
                {
                    auto& sequence = model.sources.sequences[selected - mod::stepFirst];
                    auto& cell = sequence.pattern[std::max (0, step.getSelectedId() - 1)];
                    fields ("value", "Step value", cell.value, -1.0f, 1.0f);
                    fields ("probability", "Probability", cell.probability, 0.0f, 1.0f);
                }
                resized();
            }

            void copyCurve()
            {
                juce::String text ("ReverseGhast Curve 1");
                for (int i = 0; i < curve.curve->size; ++i)
                {
                    const auto& p = curve.curve->points[i];
                    text << "\n" << juce::String (p.x, 6) << " " << juce::String (p.y, 6) << " " << juce::String (p.tension, 6);
                }
                juce::SystemClipboard::copyTextToClipboard (text);
            }

            void pasteCurve()
            {
                const auto lines = juce::StringArray::fromLines (juce::SystemClipboard::getTextFromClipboard());
                if (lines.size() < 3 || lines[0] != "ReverseGhast Curve 1") return;
                mod::Curve pasted;
                pasted.size = 0;
                for (int i = 1; i < lines.size() && pasted.size < mod::Curve::capacity; ++i)
                {
                    const auto entry = juce::StringArray::fromTokens (lines[i], " ", "");
                    if (entry.size() == 3)
                        pasted.points[pasted.size++] = { entry[0].getFloatValue(), entry[1].getFloatValue(), entry[2].getFloatValue() };
                }
                if (pasted.size < 2) return;
                pasted.sanitize();
                *curve.curve = pasted;
                curve.selected = -1;
                curve.repaint();
                publish();
            }

            mod::Route readRoute (int sourceOverride = -1) const
            {
                mod::Route r;
                r.source = sourceOverride >= 0 ? sourceOverride : routeSource.getSelectedId() - 1;
                r.destination = dest.getSelectedId() > 0 ? static_cast<Param> (dest.getSelectedId() - 1) : Param::count;
                r.multiplier = multiplier.getSelectedId() <= mod::sourceCount ? multiplier.getSelectedId() - 1 : -1;
                r.depth = static_cast<float> (depth.getValue());
                r.curve = static_cast<float> (tension.getValue());
                r.polarity = static_cast<mod::Polarity> (polarity.getSelectedId() - 1);
                r.domain = static_cast<mod::Domain> (domain.getSelectedId() - 1);
                r.enabled = enabled.getToggleState();
                r.bypass = bypass.getToggleState();
                return r;
            }

            void addRoute (int i)
            {
                const auto r = readRoute (i);
                if (! model.accepts (r))
                {
                    showStatus ("Choose a destination downstream of the follower's detector");
                    return;
                }
                const auto id = model.add (r);
                if (id == 0) { showStatus ("All 64 routes are in use"); return; }
                selectedRoute = id;
                publish();
                listRoutes();
            }

            void editRoute()
            {
                auto* routeToEdit = model.find (selectedRoute);
                if (routeToEdit == nullptr) return;
                auto r = readRoute();
                r.id = selectedRoute;
                if (! model.accepts (r))
                {
                    showStatus ("That source and destination would create a feedback path");
                    return;
                }
                const auto relabel = r.source != routeToEdit->source || r.destination != routeToEdit->destination;
                *routeToEdit = r;
                publish();
                if (relabel) listRoutes();
            }

            void listRoutes (bool selectNewest = false)
            {
                route.clear (enabledNotification);
                route.addItem ("New route", -1);
                int count = 0, newest = 0;
                for (const auto& r : model.routes)
                {
                    if (r.id == 0) continue;
                    ++count;
                    if (r.source != sourceFilter.getSelectedId() - 1 && sourceFilter.getSelectedId() <= mod::sourceCount)
                        continue;
                    if (destFilter.getText().isNotEmpty() && ! targetName (r.destination).containsIgnoreCase (destFilter.getText()))
                        continue;
                    route.addItem (juce::String (r.id) + "  " + mod::sourceName (r.source) + " to " + targetName (r.destination), r.id);
                    newest = std::max (newest, r.id);
                }
                if (selectNewest && newest != 0) selectedRoute = newest;
                route.setSelectedId (selectedRoute == 0 ? -1 : selectedRoute, enabledNotification);
                selectRoute (selectedRoute);
                if (selectedRoute == 0 || model.accepts (*model.find (selectedRoute)))
                    showStatus (juce::String (count) + " / 64 routes");
            }

            void selectRoute (int id)
            {
                const auto* r = model.find (id);
                selectedRoute = r != nullptr ? id : 0;
                if (r == nullptr) return;
                routeSource.setSelectedId (r->source + 1, enabledNotification);
                dest.setSelectedId (static_cast<int> (r->destination) + 1, enabledNotification);
                multiplier.setSelectedId (r->multiplier < 0 ? mod::sourceCount + 1 : r->multiplier + 1, enabledNotification);
                depth.setValue (r->depth, enabledNotification);
                tension.setValue (r->curve, enabledNotification);
                polarity.setSelectedId (static_cast<int> (r->polarity) + 1, enabledNotification);
                domain.setSelectedId (static_cast<int> (r->domain) + 1, enabledNotification);
                enabled.setToggleState (r->enabled, enabledNotification);
                bypass.setToggleState (r->bypass, enabledNotification);
                if (! model.accepts (*r)) showStatus ("Route suspended to prevent detector feedback");
            }

            void timerCallback() override
            {
                if (! isShowing())
                {
                    engine.setPreviewSource (-1);
                    return;
                }
                const auto liveRevision = engine.version();
                if (liveRevision != revision)
                {
                    model = engine.configuration();
                    revision = liveRevision;
                    global.setToggleState (model.bypass, enabledNotification);
                    rebuildSource();
                    listRoutes();
                }
                const auto i = sourceIndex();
                if (i >= mod::stepFirst && i < mod::randomFirst)
                {
                    const auto n = model.sources.sequences[i - mod::stepFirst].count;
                    if (n != step.getNumItems())
                    {
                        const auto selected = std::min (step.getSelectedId(), n);
                        step.clear (enabledNotification);
                        for (int j = 0; j < n; ++j) step.addItem ("Step " + juce::String (j + 1), j + 1);
                        step.setSelectedId (selected, enabledNotification);
                        rebuildFields();
                    }
                }
                engine.setPreviewSource (i);
                const auto sample = engine.sourcePreview (i);
                preview.setText ("Output " + juce::String (sample.output, 3) + "    Position "
                                 + juce::String (100 * sample.position, 0) + "%", enabledNotification);
                curve.position = sample.position;
                if (curve.isShowing()) curve.repaint();
                if (matrixPage.isShowing() && dest.getSelectedId() > 0)
                {
                    const auto p = static_cast<Param> (dest.getSelectedId() - 1);
                    const auto base = owner.parameterState().getRawParameterValue (specFor (p).id)->load();
                    const auto v = engine.parameterPreview (p, base);
                    const auto unit = juce::String (specFor (p).unit);
                    value.setText ("Base " + juce::String (v.base, 2) + " " + unit + "    Effective " + juce::String (v.effective, 2)
                                   + " " + unit + "    +" + juce::String (v.positive, 2) + " / " + juce::String (v.negative, 2)
                                   + (v.macro != 0 ? "   Macro " + juce::String (v.macro, 2) : juce::String {})
                                   + "    Range " + juce::String (v.minimum, 2) + " to " + juce::String (v.maximum, 2),
                                   enabledNotification);
                }
            }

            PluginProcessor& owner;
            mod::Engine& engine;
            mod::Config model;
            juce::Component sourcePage, matrixPage;
            juce::ComboBox view, source, step, shape, route, routeSource, sourceFilter, multiplier, polarity, domain;
            DestinationDrop dest;
            SourceDrag drag;
            juce::TextEditor destFilter;
            juce::Label preview, status, value;
            juce::Slider depth, tension;
            juce::Viewport viewport;
            Fields fields;
            CurveCanvas curve;
            juce::ToggleButton snapX { "Snap X" }, snapY { "Snap Y" }, enabled { "Enabled" }, bypass { "Route bypass" }, global { "Global bypass" };
            juce::TextButton invert { "Invert Y" }, mirror { "Mirror X" }, resetCurve { "Reset" }, copy { "Copy" }, paste { "Paste" };
            juce::TextButton add { "Add route" }, duplicate { "Duplicate" }, remove { "Remove" }, clear { "Clear all" };
            juce::TooltipWindow tooltips { this, 700 };
            unsigned revision;
            int selectedRoute = 0;
        };
    }

    juce::Component* makeModulationEditor (PluginProcessor& processor)
    {
        return new ModulationEditor (processor);
    }
}

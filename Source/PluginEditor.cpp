#include "PluginEditor.h"
#include "FactoryPatches.h"
#include "EditorHelp.h"
#include "KickBassDisplay.h"
#include "ModulationDisplay.h"
#include "SmartMacroDisplay.h"
#include "PluginProcessor.h"
#include "DSP/SpectrumAnalysis.h"
#include "DSP/ThreeBandCrossover.h"
#include <map>

namespace reverseghast
{
    namespace
    {
        using State = juce::AudioProcessorValueTreeState;

        const auto surface = juce::Colour (0xff303337);
        const auto accent = juce::Colour (0xff85c8c0);

        class ResetLabel final : public juce::Label
        {
        public:
            void mouseDown (const juce::MouseEvent& event) override
            {
                if (event.mods.isPopupMenu() && showMenu)
                    showMenu();
            }

            void mouseDoubleClick (const juce::MouseEvent& event) override
            {
                if (event.mods.isLeftButtonDown() && reset)
                    reset();
            }
            std::function<void()> reset;
            std::function<void()> showMenu;
        };

        class ParameterRow final : public juce::Component
        {
        public:
            ParameterRow (State& state, Param parameter, const char* title = nullptr)
                : id (parameter), target (*state.getParameter (specFor (id).id))
            {
                const auto& spec = specFor (id);
                const juce::String name = title != nullptr ? title : spec.label;
                label.setText (name, juce::dontSendNotification);
                label.setInterceptsMouseClicks (true, false);
                label.reset = [this] { ui::resetParameter (target); };
                label.showMenu = [this]
                {
                    if (const auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
                        if (auto* context = editor->getHostContext())
                            if (auto menu = context->getContextMenuForParameter (&target))
                                menu->getEquivalentPopupMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&label));
                };
                ui::describeParameter (label, id, name);
                label.setTooltip (label.getTooltip() + " Double-click to reset. Right-click for host actions where available.");
                addAndMakeVisible (label);

                if (spec.kind == ControlKind::number)
                {
                    slider.setSliderStyle (juce::Slider::LinearHorizontal);
                    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 24);
                    slider.setDoubleClickReturnValue (true, target.convertFrom0to1 (target.getDefaultValue()));
                    addAndMakeVisible (slider);
                    sliderAttachment = std::make_unique<State::SliderAttachment> (state, spec.id, slider);
                    if (*spec.unit != '\0')
                        slider.setTextValueSuffix (" " + juce::String (spec.unit));
                    control = &slider;
                }
                else if (spec.kind == ControlKind::toggle)
                {
                    addAndMakeVisible (toggle);
                    buttonAttachment = std::make_unique<State::ButtonAttachment> (state, spec.id, toggle);
                    if (name.containsIgnoreCase ("bypass"))
                    {
                        toggle.onStateChange = [this]
                        {
                            const auto text = toggle.getToggleState() ? "Bypassed" : "Active";
                            if (toggle.getButtonText() != text)
                                toggle.setButtonText (text);
                        };
                        toggle.onStateChange();
                    }
                    else
                    {
                        toggle.onStateChange = [this]
                        {
                            const auto text = toggle.getToggleState() ? "On" : "Off";
                            if (toggle.getButtonText() != text)
                                toggle.setButtonText (text);
                        };
                        toggle.onStateChange();
                    }
                    control = &toggle;
                }
                else
                {
                    choice.addItemList (choicesFor (spec.kind), 1);
                    addAndMakeVisible (choice);
                    choiceAttachment = std::make_unique<State::ComboBoxAttachment> (state, spec.id, choice);
                    control = &choice;
                }
                ui::describeParameter (*control, id, name);
                control->setWantsKeyboardFocus (true);
            }

            Param parameter() const noexcept { return id; }
            void reset() { ui::resetParameter (target); }

            void showState (bool inactive, bool routed, bool kickTimeSynced)
            {
                const auto colour = routed ? accent : juce::Colours::whitesmoke;
                const auto textColour = colour.withAlpha (inactive ? 0.63f : 1.0f);
                if (label.findColour (juce::Label::textColourId) != textColour)
                    label.setColour (juce::Label::textColourId, textColour);
                if (const auto alpha = inactive ? 0.64f : 1.0f; control->getAlpha() != alpha)
                    control->setAlpha (alpha);
                if (control == &slider && juce::String (specFor (id).unit) == "ms / % beat")
                {
                    const auto suffix = kickTimeSynced ? " % beat" : " ms";
                    if (slider.getTextValueSuffix() != suffix)
                        slider.setTextValueSuffix (suffix);
                }
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (3);
                label.setBounds (bounds.removeFromLeft (juce::jmin (168, bounds.getWidth() / 2)));
                control->setBounds (bounds);
            }

            void paint (juce::Graphics& g) override
            {
                if (! hasKeyboardFocus (false)) return;
                g.setColour (accent);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 4, 1);
            }

            void focusGained (FocusChangeType) override { repaint(); }
            void focusLost (FocusChangeType) override { repaint(); }

        private:
            Param id;
            juce::RangedAudioParameter& target;
            ResetLabel label;
            juce::Slider slider;
            juce::ToggleButton toggle;
            juce::ComboBox choice;
            juce::Component* control = nullptr;
            std::unique_ptr<State::SliderAttachment> sliderAttachment;
            std::unique_ptr<State::ButtonAttachment> buttonAttachment;
            std::unique_ptr<State::ComboBoxAttachment> choiceAttachment;
        };

        using G = ControlGroup;
        using P = Param;

        bool isAdvanced (Param id)
        {
            const auto& spec = specFor (id);
            const juce::String label (spec.label);
            const auto is = [&] (std::initializer_list<const char*> names)
            {
                return std::any_of (names.begin(), names.end(), [&] (const char* name) { return label == name; });
            };
            const auto group = spec.group;
            if (group == G::oscA || group == G::oscB)
                return ! is ({ "Wave", "Level", "Octave", "Unison Voices", "Unison Detune", "Stereo Spread" });
            if (group >= G::eq1 && group <= G::eq8)
                return is ({ "Pass Slope", "Channel" });
            if (group >= G::dyn1 && group <= G::dyn8)
                return ! is ({ "Enable", "Threshold", "Maximum Gain Change", "Direction" });
            if (group >= G::distLow && group <= G::distHigh)
                return ! is ({ "A Algorithm", "A Drive", "A Bypass", "B Algorithm", "B Drive", "B Bypass", "Band Bypass" });
            if (group >= G::mbL && group <= G::mbH)
                return ! is ({ "Threshold", "Ratio", "Attack", "Release", "Dry/Wet", "Bypass" });
            if (group >= G::kLow && group <= G::kHigh)
                return is ({ "Attack", "Hold", "Curve", "Detector Source" });

            switch (group)
            {
                case G::sub: return ! is ({ "Wave", "Level", "Octave", "Follow Main Envelope" });
                case G::amp: return is ({ "Retrigger on Overlap" }) || spec.kind == ControlKind::division;
                case G::pitch: return is ({ "Depth A", "Depth B", "Depth Sub" }) || spec.kind == ControlKind::division;
                case G::filter: return is ({ "Key Tracking", "Envelope Depth" });
                case G::voice: return is ({ "Velocity Sensitivity", "Note Priority" });
                case G::distortion: return is ({ "Compensation Strength", "Compensation Speed", "Max Compensation" });
                case G::distGlobal: return is ({ "Bias", "Shape", "Output" });
                case G::distPre: case G::distPost: return is ({ "Mid Peak Q" });
                case G::distSub: return is ({ "Protect Low Attenuation", "Sub Saturation" });
                case G::resonance: return ! is ({ "Bypass", "Amount", "Sensitivity", "Maximum Attenuation" });
                case G::multiband: return id == P::mbLink;
                case G::transient: return is ({ "Attack Detection", "Sustain Detection", "Output" });
                case G::glue: return is ({ "Knee", "Detector High-pass", "Stereo Link", "Makeup" });
                case G::exciter: return is ({ "Low Frequency", "High Frequency", "Dry/Wet", "Output" });
                case G::imager: return is ({ "Stereo Balance", "Mid/Side Balance", "Decorrelation" });
                case G::clipper: return is ({ "Soft Curve", "Asymmetry", "Output Trim", "Dry/Wet" });
                case G::limiter: return is ({ "Lookahead", "Stereo Link" });
                case G::kDetect: return ! is ({ "Trigger Source", "Bass Timing", "Grid Division", "Input Gain", "Threshold" });
                case G::kShape: return ! is ({ "Bypass", "Time Units", "Depth", "Hold", "Recovery", "Recovery Curve" });
                case G::kAdaptive: return ! is ({ "Enable", "Amount / Fixed Blend", "Tail Threshold", "Maximum Reduction" });
                case G::kSpectrum: return is ({ "Attack", "Release", "Sensitivity" });
                case G::kPhase: return is ({ "Analysis HP", "Analysis LP", "Capture Window" });
                case G::kPreview: return is ({ "Start Frequency", "End Frequency", "Pitch Decay", "Amplitude Decay", "Click", "Drive" });
                case G::kSample: return id == P::kFadeIn || id == P::kFadeOut;
                default: return false;
            }
        }

        P bypassFor (G group)
        {
            if (group >= G::eq1 && group <= G::dyn8) return P::eqBypass;
            switch (group)
            {
                case G::distortion: case G::distPre: case G::distPost: case G::distSub: return P::distBypass;
                case G::distLow: return P::distLowBypass;
                case G::distMid: return P::distMidBypass;
                case G::distHigh: return P::distHighBypass;
                case G::distGlobal: return P::distGlobalBypass;
                case G::eq: return P::eqBypass;
                case G::resonance: return P::resBypass;
                case G::multiband: return P::mbBypass;
                case G::mbL: return P::mbLBypass;
                case G::mbM: return P::mbMBypass;
                case G::mbH: return P::mbHBypass;
                case G::transient: return P::trBypass;
                case G::glue: return P::glBypass;
                case G::exciter: return P::exBypass;
                case G::imager: return P::imBypass;
                case G::clipper: return P::clBypass;
                case G::limiter: return P::liBypass;
                case G::kShape: case G::kCurve: return P::kBypass;
                case G::kBands: return P::kBandBypass;
                case G::kLow: return P::kLowBypass;
                case G::kMid: return P::kMidBypass;
                case G::kHigh: return P::kHighBypass;
                case G::kSpectrum: return P::kSpecBypass;
                default: return P::count;
            }
        }

        bool parameterInactive (P id, const ParameterReader& reader)
        {
            const auto& spec = specFor (id);
            const auto g = spec.group;
            const auto on = [&] (P p) { return reader.readBase (p) >= 0.5f; };
            const auto bypass = bypassFor (g);
            if (bypass != P::count && id != bypass && on (bypass) && id != P::kMonitor)
                return true;
            if (g > G::distortion && g <= G::distPost && on (P::distBypass))
                return true;
            if (g >= G::mbL && g <= G::mbH && on (P::mbBypass))
                return true;
            if (g >= G::kLow && g <= G::kHigh && (on (P::kBandBypass) || (g != G::kLow && on (P::kLowOnly))))
                return true;
            if (g == G::kAdaptive && id != P::kAdaptive && ! on (P::kAdaptive))
                return true;
            if (g == G::sub && id >= P::subRise && id <= P::subRelease && on (P::subFollow))
                return true;
            if (g == G::amp || g == G::pitch)
            {
                const auto sync = on (g == G::amp ? P::ampMode : P::pitchMode);
                if ((spec.kind == ControlKind::division && ! sync) || (juce::String (spec.unit) == "ms" && sync))
                    return true;
            }
            if (g >= G::eq1 && g <= G::dyn8)
            {
                const auto dynamic = g >= G::dyn1;
                const auto band = static_cast<int> (g) - static_cast<int> (dynamic ? G::dyn1 : G::eq1);
                const auto first = static_cast<int> (P::eq1Enable) + band * (static_cast<int> (P::eq2Enable) - static_cast<int> (P::eq1Enable));
                const auto enabled = static_cast<P> (first);
                const auto dynamics = static_cast<P> (first + static_cast<int> (P::eq1Dynamic) - static_cast<int> (P::eq1Enable));
                return (id != enabled && ! on (enabled)) || (dynamic && id != dynamics && ! on (dynamics));
            }
            if (g >= G::distLow && g <= G::distHigh)
            {
                const auto first = static_cast<int> (g == G::distLow ? P::distLowAAlgorithm
                                                       : g == G::distMid ? P::distMidAAlgorithm : P::distHighAAlgorithm);
                const auto offset = static_cast<int> (id) - first;
                if (offset >= 0 && offset < 14)
                {
                    const auto stageOffset = offset % 7;
                    if (stageOffset < 6 && on (static_cast<P> (first + offset - stageOffset + 6)))
                        return true;
                    if (stageOffset == 3)
                        return ! dsp::hasBias (static_cast<dsp::Algorithm> (juce::roundToInt (
                            reader.readBase (static_cast<P> (first + offset - stageOffset)))));
                }
            }
            if (id == P::distGlobalBias)
                return ! dsp::hasBias (static_cast<dsp::Algorithm> (juce::roundToInt (reader.readBase (P::distGlobalAlgorithm))));
            if (id == P::distOverlap)
                return juce::roundToInt (reader.readBase (P::distSubMode)) != 1;
            return false;
        }

        class ControlPage final : public juce::Component
        {
        public:
            ControlPage (State& state, G group)
            {
                for (size_t i = 0; i < parameterCount; ++i)
                {
                    const auto id = static_cast<Param> (i);
                    if (specFor (id).group == group && id != P::voiceOutput)
                    {
                        auto* row = rows.add (new ParameterRow (state, id));
                        addAndMakeVisible (*row);
                        (isAdvanced (id) ? secondary : primary).push_back (row);
                    }
                }
                ui::describe (panel, "Controls", "Collapse or expand the controls in this module. The audio settings are unchanged.");
                ui::describe (advanced, "Advanced", "Show secondary parameters for detailed editing.");
                ui::describe (reset, "Reset module", "Restore the parameter bases in this panel to their defaults. Routes and mappings are kept.");
                panel.onClick = [this] { refresh(); };
                advanced.onClick = [this] { refresh(); };
                reset.onClick = [this]
                {
                    const juce::Component::SafePointer<ControlPage> safe (this);
                    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Reset module",
                        "Restore the parameter bases in this panel to their defaults?", "Reset", "Cancel", this,
                        juce::ModalCallbackFunction::create ([safe] (int confirmed)
                        {
                            if (confirmed && safe != nullptr)
                                for (auto* row : safe->rows)
                                    row->reset();
                        }));
                };
                panel.setToggleState (true, juce::dontSendNotification);
                addAndMakeVisible (panel);
                addAndMakeVisible (advanced);
                addAndMakeVisible (reset);
            }

            int contentHeight() const
            {
                if (! panel.getToggleState())
                    return 38;
                return 38 + heightFor (primary) + (advanced.getToggleState() ? heightFor (secondary) : 0);
            }

            void reveal (Param parameter)
            {
                panel.setToggleState (true, juce::dontSendNotification);
                if (isAdvanced (parameter))
                    advanced.setToggleState (true, juce::dontSendNotification);
                refresh();
                for (auto* row : rows)
                    if (row->parameter() == parameter)
                    {
                        if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
                            viewport->setViewPosition (0, std::max (0, row->getY() - 42));
                        row->setWantsKeyboardFocus (true);
                        if (row->isShowing())
                            row->grabKeyboardFocus();
                    }
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (8, 4);
                auto header = bounds.removeFromTop (30);
                panel.setBounds (header.removeFromLeft (110));
                advanced.setVisible (panel.getToggleState() && ! secondary.empty());
                advanced.setBounds (header.removeFromLeft (125));
                reset.setBounds (header.removeFromRight (126).reduced (0, 3));
                const auto place = [&] (const std::vector<ParameterRow*>& list, bool shown)
                {
                    auto strip = bounds.removeFromTop (shown ? heightFor (list) : 0);
                    for (size_t i = 0; i < list.size(); ++i)
                    {
                        list[i]->setVisible (shown);
                        if (shown)
                            list[i]->setBounds (static_cast<int> (i % 2) * strip.getWidth() / 2 + strip.getX(),
                                                static_cast<int> (i / 2) * rowHeight + strip.getY(),
                                                strip.getWidth() / 2, rowHeight);
                    }
                };
                place (primary, panel.getToggleState());
                place (secondary, panel.getToggleState() && advanced.getToggleState());
            }

        private:
            static constexpr int rowHeight = 32;
            static int heightFor (const std::vector<ParameterRow*>& rows)
            {
                return static_cast<int> ((rows.size() + 1) / 2) * rowHeight;
            }

            void refresh()
            {
                setSize (getWidth(), contentHeight());
                resized();
            }

            juce::ToggleButton panel { "Controls" }, advanced { "Advanced" };
            juce::TextButton reset { "Reset module" };
            juce::OwnedArray<ParameterRow> rows;
            std::vector<ParameterRow*> primary, secondary;
        };

        class SynthDisplay final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
        {
        public:
            explicit SynthDisplay (PluginProcessor& owner)
                : processor (owner), reader (owner.parameterState())
            {
                transferStage.addItemList ({ "Low A", "Low B", "Mid A", "Mid B", "High A", "High B", "Global" }, 1);
                transferStage.setSelectedId (1, juce::dontSendNotification);
                ui::describe (transferStage, "Transfer curve source", "Choose which distortion stage the transfer graph previews. This only changes the display.");
                addChildComponent (transferStage);
                startTimerHz (30);
            }

            void showDistortion (bool show)
            {
                distortionPage = show;
                transferStage.setVisible (show);
                repaint();
            }

            void showLoudness (bool show, ControlGroup page)
            {
                loudnessPage = show;
                loudnessGroup = page;
                repaint();
            }

            void setOverview (bool show)
            {
                overview = show;
                if (distortionPage)
                    ui::describe (*this, "Distortion analysis", "Compare the output spectrum, selected transfer curve and live distortion levels.");
                else if (loudnessPage && selectedEq (loudnessGroup) >= 0)
                    ui::describe (*this, "EQ response and output", "Drag in the response plot to set the band's frequency horizontally and gain vertically for bells and shelves.");
                else if (loudnessPage)
                    ui::describe (*this, "Output analysis", "Read the spectrum, peak and RMS levels, stereo correlation and processing activity.");
                else
                    ui::describe (*this, "Reverse envelope and output", "Read the reverse envelope from left to right and check the output peak in dBFS.");
            }

            void mouseDown (const juce::MouseEvent& event) override
            {
                if (! event.mods.isLeftButtonDown()) return;
                const auto band = selectedEq (loudnessGroup);
                if (! loudnessPage || band < 0 || ! responsePlot.contains (event.position))
                    return;
                using P = Param;
                const auto delta = band * (static_cast<int> (P::eq2Enable) - static_cast<int> (P::eq1Enable));
                const auto find = [&] (P base)
                {
                    return processor.parameterState().getParameter (specFor (static_cast<P> (static_cast<int> (base) + delta)).id);
                };
                dragFrequency = find (P::eq1Hz);
                if (dsp::supportsDynamicGain (reader.eqSettings().bands[static_cast<size_t> (band)].type))
                    dragGain = find (P::eq1Gain);
                for (auto* p : { dragFrequency, dragGain }) if (p != nullptr) p->beginChangeGesture();
                mouseDrag (event);
            }

            void mouseDrag (const juce::MouseEvent& event) override
            {
                if (dragFrequency == nullptr)
                    return;
                const auto x = std::clamp ((event.position.x - responsePlot.getX()) / responsePlot.getWidth(), 0.0f, 1.0f);
                const auto y = std::clamp ((responsePlot.getBottom() - event.position.y) / responsePlot.getHeight(), 0.0f, 1.0f);
                dragFrequency->setValueNotifyingHost (dragFrequency->convertTo0to1 (plotFrequency (x)));
                if (dragGain != nullptr)
                    dragGain->setValueNotifyingHost (dragGain->convertTo0to1 (36.0f * (y - 0.5f)));
                repaint();
            }

            void mouseUp (const juce::MouseEvent&) override { endDrag(); }
            ~SynthDisplay() override { endDrag(); }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (6);
                bounds.removeFromRight (170);
                const auto width = bounds.getWidth() / 3;
                bounds.removeFromLeft (width);
                transferStage.setBounds (bounds.removeFromLeft (width).reduced (6, 0).removeFromTop (23));
            }

            void paint (juce::Graphics& g) override
            {
                if (loudnessPage)
                {
                    paintLoudness (g);
                    return;
                }
                if (distortionPage)
                {
                    paintDistortion (g);
                    return;
                }
                auto bounds = getLocalBounds().reduced (6);
                auto level = bounds.removeFromRight (80).reduced (6, 0);
                auto envelope = bounds.removeFromLeft (overview ? bounds.getWidth() : bounds.getWidth() / 2).reduced (6, 0);
                auto scope = bounds.reduced (6, 0);
                paintEnvelope (g, envelope);
                if (! overview) paintWaveform (g, scope);
                paintMeter (g, level);
            }

        private:

            static int selectedEq (ControlGroup group) noexcept
            {
                using G = ControlGroup;
                if (group >= G::eq1 && group <= G::eq8)
                    return static_cast<int> (group) - static_cast<int> (G::eq1);
                if (group >= G::dyn1 && group <= G::dyn8)
                    return static_cast<int> (group) - static_cast<int> (G::dyn1);
                return -1;
            }

            void endDrag()
            {
                for (auto* p : { dragFrequency, dragGain }) if (p != nullptr) p->endChangeGesture();
                dragFrequency = dragGain = nullptr;
            }

            float plotFrequency (float x) const
            {
                const auto maximum = std::min (20000.0f, static_cast<float> (processor.analysisRate() * 0.45));
                return 20.0f * std::pow (maximum / 20.0f, x);
            }

            static void plotCurve (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour,
                                   const std::function<float (float)>& sample)
            {
                juce::Path path;
                for (int i = 0; i <= 160; ++i)
                {
                    const auto x = static_cast<float> (i) / 160.0f;
                    const auto y = std::clamp (sample (x), 0.0f, 1.0f);
                    const juce::Point<float> p { area.getX() + x * area.getWidth(), area.getBottom() - y * area.getHeight() };
                    if (i == 0) path.startNewSubPath (p);
                    else path.lineTo (p);
                }
                g.setColour (colour);
                g.strokePath (path, juce::PathStrokeType (1.4f));
            }

            static void drawValue (juce::Graphics& g, juce::Rectangle<int> row, juce::String label,
                                   juce::String value, float fill, juce::Colour colour = juce::Colours::aquamarine)
            {
                constexpr int textWidth = 99;
                g.setFont (12.0f);
                g.setColour (juce::Colours::whitesmoke);
                g.drawFittedText (label, row.removeFromLeft (textWidth), juce::Justification::centredLeft, 1);
                g.drawFittedText (value, row.removeFromRight (54), juce::Justification::centredRight, 1);
                auto bar = row.reduced (3, 5);
                g.setColour (juce::Colour (0xff424751));
                g.fillRect (bar);
                g.setColour (colour);
                g.fillRect (bar.removeFromLeft (juce::roundToInt (bar.getWidth() * std::clamp (fill, 0.0f, 1.0f))));
            }

            void paintLoudness (juce::Graphics& g)
            {
                using G = ControlGroup;
                auto bounds = getLocalBounds().reduced (6);
                auto status = panel (g, bounds.removeFromRight (235).reduced (4, 0), "Loudness meters").toNearestInt();
                const auto band = selectedEq (loudnessGroup);
                const auto clip = loudnessGroup == G::clipper;
                auto main = (band >= 0 || clip) ? bounds.removeFromLeft (bounds.getWidth() / 2) : juce::Rectangle<int>();
                const auto fft = panel (g, bounds.reduced (4, 0), "Output spectrum");
                const auto rate = processor.analysisRate();
                const auto levels = processor.loudnessLevels();
                plotCurve (g, fft, juce::Colours::skyblue, [&] (float x)
                {
                    const auto bin = plotFrequency (x) * dsp::SpectrumAnalysis::fftSize / static_cast<float> (rate);
                    const auto i = std::clamp (static_cast<int> (bin), 0, dsp::SpectrumAnalysis::numBins - 2);
                    const auto& magnitudes = spectrum.getMagnitudesDb();
                    return 1.0f + juce::jmap (bin - i, magnitudes[i], magnitudes[i + 1]) / 54.0f;
                });
                responsePlot = {};
                if (band >= 0)
                {
                    responsePlot = panel (g, main.reduced (4, 0), "EQ Band " + juce::String (band + 1) + " response");
                    g.setColour (juce::Colours::dimgrey);
                    g.drawHorizontalLine (juce::roundToInt (responsePlot.getCentreY()), responsePlot.getX(), responsePlot.getRight());
                    auto eq = reader.eqSettings();
                    const auto selected = eq.bands[static_cast<size_t> (band)];
                    auto preview = selected;
                    preview.enabled = true;
                    plotCurve (g, responsePlot, juce::Colours::dimgrey, [&] (float x)
                    {
                        return static_cast<float> (0.5 + dsp::eqBandResponse (preview, plotFrequency (x), rate) / 36.0);
                    });
                    plotCurve (g, responsePlot, juce::Colours::aquamarine, [&] (float x)
                    {
                        const auto change = eq.bypass ? 0.0f
                            : dsp::eqBandResponse (selected, plotFrequency (x), rate, levels.dynamicEq[static_cast<size_t> (band)]);
                        return static_cast<float> (0.5 + change / 36.0);
                    });
                    const auto position = std::log (selected.hz / 20.0f) / std::log (plotFrequency (1.0f) / 20.0f);
                    const auto y = static_cast<float> (dsp::eqBandResponse (preview, selected.hz, rate));
                    const juce::Point<float> marker { responsePlot.getX() + responsePlot.getWidth() * position,
                        responsePlot.getBottom() - responsePlot.getHeight() * std::clamp (0.5f + y / 36.0f, 0.0f, 1.0f) };
                    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (marker));
                }
                else if (clip)
                {
                    const auto transfer = panel (g, main.reduced (4, 0), "Clipper transfer");
                    const auto s = reader.clipSettings();
                    plotCurve (g, transfer, juce::Colours::dimgrey, [] (float x) { return x; });
                    plotCurve (g, transfer, juce::Colours::aquamarine, [&] (float x)
                    {
                        return 0.5f + 0.5f * dsp::AdvancedClipper::transfer (2.0f * x - 1.0f, s);
                    });
                }

                const auto bar = [&] (juce::String label, float value, float fill, juce::String suffix = " dB")
                {
                    drawValue (g, status.removeFromTop (17), label, juce::String (value, 1) + suffix, fill);
                };
                const auto db = [&] (juce::String label, float value)
                {
                    const auto dbfs = dsp::levelDb (value);
                    bar (label, std::max (-90.0f, dbfs), 1.0f + dbfs / 60.0f, {});
                };
                db ("Peak In / dBFS", levels.inputPeak);
                db ("Peak Out / dBFS", levels.outputPeak);
                db ("RMS / dBFS", levels.rms);
                if (loudnessGroup == G::imager)
                {
                    db ("Mid / dBFS", levels.mid);
                    db ("Side / dBFS", levels.side);
                    bar ("Correlation", levels.correlation, 0.5f + 0.5f * levels.correlation, {});
                }
                else if (loudnessGroup >= G::multiband && loudnessGroup <= G::mbH)
                {
                    bar ("Low Reduction", levels.compression[0], levels.compression[0] / 18.0f);
                    bar ("Mid Reduction", levels.compression[1], levels.compression[1] / 18.0f);
                    bar ("High Reduction", levels.compression[2], levels.compression[2] / 18.0f);
                }
                else
                {
                    bar ("Crest", levels.crest, levels.crest / 18.0f);
                    if (band >= 0)
                        bar ("Dynamic Gain", levels.dynamicEq[static_cast<size_t> (band)], std::abs (levels.dynamicEq[static_cast<size_t> (band)]) / 18.0f);
                    if (loudnessGroup == G::resonance) bar ("Attenuation", levels.resonance, levels.resonance / 18.0f);
                    if (loudnessGroup == G::glue) bar ("Reduction", levels.glue, levels.glue / 18.0f);
                    if (loudnessGroup == G::clipper) bar ("Clip Activity", levels.clip * 100.0f, levels.clip, " %");
                    if (loudnessGroup == G::limiter) bar ("Reduction", levels.limiter, levels.limiter / 18.0f);
                }
            }

            void paintDistortion (juce::Graphics& g) const
            {
                auto bounds = getLocalBounds().reduced (6);
                auto meterArea = bounds.removeFromRight (170);
                const auto width = bounds.getWidth() / 3;
                const auto rate = processor.analysisRate();
                const auto settings = reader.distortionSettings();
                const auto hz = dsp::ThreeBandCrossover::orderedFrequencies (rate, settings.lowHz, settings.highHz);
                auto bands = panel (g, bounds.removeFromLeft (width).reduced (6, 0),
                    juce::String (hz[0], 0) + " / " + juce::String (hz[1], 0) + " Hz");
                auto transfer = panel (g, bounds.removeFromLeft (width).reduced (6, 0), {});
                auto fft = panel (g, bounds.reduced (6, 0), "Output spectrum");
                constexpr auto pi = juce::MathConstants<float>::pi;
                const auto maxHz = std::min (18000.0f, static_cast<float> (rate * 0.45));
                const auto frequency = [maxHz] (float x) { return 20.0f * std::pow (maxHz / 20.0f, x); };
                const auto draw = [&g] (juce::Rectangle<float> plot, juce::Colour colour, const auto& sample)
                {
                    juce::Path path;
                    for (int i = 0; i <= 160; ++i)
                    {
                        const auto x = static_cast<float> (i) / 160.0f;
                        const auto y = juce::jlimit (0.0f, 1.0f, sample (x));
                        const juce::Point<float> point { plot.getX() + x * plot.getWidth(),
                                                        plot.getBottom() - y * plot.getHeight() };
                        if (i == 0)
                            path.startNewSubPath (point);
                        else
                            path.lineTo (point);
                    }
                    g.setColour (colour);
                    g.strokePath (path, juce::PathStrokeType (1.3f));
                };
                const std::array<juce::Colour, 3> colours { juce::Colours::aquamarine, juce::Colours::skyblue,
                                                            juce::Colours::salmon };
                for (size_t band = 0; band < colours.size(); ++band)
                    draw (bands, colours[band], [&] (float x)
                    {
                        const auto low = [&] (float cutoff)
                        {
                            const auto ratio = std::tan (pi * frequency (x) / static_cast<float> (rate))
                                             / std::tan (pi * cutoff / static_cast<float> (rate));
                            const auto squared = ratio * ratio;
                            return 1.0f / (1.0f + squared * squared);
                        };
                        const std::array<float, 3> magnitudes { low (hz[0]),
                            (1.0f - low (hz[0])) * low (hz[1]), (1.0f - low (hz[0])) * (1.0f - low (hz[1])) };
                        return 1.0f + juce::Decibels::gainToDecibels (magnitudes[band], -48.0f) / 48.0f;
                    });
                const auto choice = std::max (0, transferStage.getSelectedItemIndex());
                const auto stage = choice >= 6 ? settings.global
                                               : settings.bands[static_cast<size_t> (choice / 2)].stages[choice % 2];
                const auto drive = juce::Decibels::decibelsToGain (stage.drive);
                const auto output = juce::Decibels::decibelsToGain (stage.output);
                g.setColour (juce::Colours::dimgrey);
                g.drawHorizontalLine (juce::roundToInt (transfer.getCentreY()), transfer.getX(), transfer.getRight());
                draw (transfer, juce::Colours::aquamarine, [&] (float x)
                {
                    const auto input = 2.0f * x - 1.0f;
                    const auto y = dsp::distortionTransfer (stage.algorithm, input, drive, stage.shape, stage.bias);
                    return 0.5f + 0.45f * (input * (1.0f - stage.mix) + y * stage.mix * output);
                });
                draw (fft, juce::Colours::skyblue, [&] (float x)
                {
                    const auto bins = frequency (x) * dsp::SpectrumAnalysis::fftSize / static_cast<float> (rate);
                    const auto& magnitudes = spectrum.getMagnitudesDb();
                    const auto lo = juce::jlimit (0, dsp::SpectrumAnalysis::numBins - 2, static_cast<int> (bins));
                    const auto y = juce::jmap (bins - static_cast<float> (lo), magnitudes[lo], magnitudes[lo + 1]);
                    return 1.0f + y / 48.0f;
                });
                g.setColour (juce::Colours::lightgrey);
                g.drawText ("In / Band / Out  dBFS", meterArea.removeFromTop (21), juce::Justification::centredLeft);
                const auto decibels = [] (float level) { return juce::Decibels::gainToDecibels (level, -60.0f); };
                const std::array<const char*, 5> names { "In", "Low", "Mid", "High", "Out" };
                const std::array<float, 5> db { decibels (meters.input), decibels (meters.band[0]),
                    decibels (meters.band[1]), decibels (meters.band[2]), peakDb };
                const auto height = std::max (1, (meterArea.getHeight() - 16) / 5);
                for (size_t i = 0; i < db.size(); ++i)
                {
                    auto row = meterArea.removeFromTop (height);
                    g.setColour (juce::Colours::lightgrey);
                    g.drawText (names[i], row.removeFromLeft (34), juce::Justification::centredLeft);
                    g.drawText (juce::String (db[i], 1), row.removeFromRight (40), juce::Justification::centredRight);
                    g.setColour ((i > 0 && i < 4) ? colours[i - 1] : juce::Colours::silver);
                    g.fillRect (row.reduced (0, 3).withWidth (juce::roundToInt (row.getWidth()
                        * juce::jlimit (0.0f, 1.0f, (db[i] + 60.0f) / 60.0f))));
                }
                g.drawText ("Gain match  " + juce::String (meters.compensationDb, 1) + " dB", meterArea,
                            juce::Justification::centredLeft);
            }

            static juce::Rectangle<float> panel (juce::Graphics& g, juce::Rectangle<int> area, juce::String caption)
            {
                g.setColour (juce::Colours::lightgrey);
                g.drawText (caption, area.removeFromTop (21), juce::Justification::centredLeft);
                g.setColour (juce::Colour (0xff17191c));
                g.fillRect (area);
                return area.reduced (5).toFloat();
            }

            void paintEnvelope (juce::Graphics& g, juce::Rectangle<int> area) const
            {
                const auto e = reader.voiceSettings().amplitude;
                const auto bpm = processor.tempo();
                const auto minimum = dsp::ReverseEnvelope::minimumRampSeconds;
                const auto delay = e.delay.seconds (e.sync, bpm);
                const auto rise = std::max (minimum, e.rise.seconds (e.sync, bpm));
                const auto hold = e.hold.seconds (e.sync, bpm);
                const auto fade = std::max (minimum, e.fade.seconds (e.sync, bpm));
                const auto release = std::max (minimum, e.release.seconds (e.sync, bpm));
                const auto plateau = 0.1 * (delay + rise + hold + fade + release);
                const auto total = delay + rise + hold + fade + plateau + release;
                const auto plot = panel (g, area, "Reverse envelope    " + juce::String (rise * 1000.0, 0)
                    + " ms rise    " + juce::String (bpm, 1) + " BPM");
                juce::Path path;
                path.startNewSubPath (plot.getX(), plot.getBottom());
                double start = 0.0;
                const auto stage = [&] (double seconds, float from, float to, dsp::Curve curve)
                {
                    for (int step = 1; step <= 24; ++step)
                    {
                        const auto t = static_cast<float> (step) / 24.0f;
                        const auto x = static_cast<float> ((start + seconds * t) / total);
                        const auto y = from + (to - from) * dsp::shapeCurve (curve, t);
                        path.lineTo (plot.getX() + x * plot.getWidth(), plot.getBottom() - y * plot.getHeight());
                    }
                    start += seconds;
                };
                stage (delay, 0.0f, 0.0f, dsp::Curve::linear);
                stage (rise, 0.0f, 1.0f, e.curve);
                stage (hold, 1.0f, 1.0f, dsp::Curve::linear);
                stage (fade, 1.0f, e.sustain, dsp::Curve::smooth);
                stage (plateau, e.sustain, e.sustain, dsp::Curve::linear);
                stage (release, e.sustain, 0.0f, dsp::Curve::smooth);
                g.setColour (juce::Colours::aquamarine);
                g.strokePath (path, juce::PathStrokeType (1.5f));
            }

            void paintWaveform (juce::Graphics& g, juce::Rectangle<int> area) const
            {
                const auto plot = panel (g, area, "Live output waveform");
                g.setColour (juce::Colours::dimgrey);
                g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
                juce::Path path;
                for (size_t i = 0; i < samples.size(); i += 4)
                {
                    const auto x = plot.getX() + plot.getWidth() * static_cast<float> (i)
                                             / static_cast<float> (samples.size() - 1);
                    const auto y = plot.getCentreY() - juce::jlimit (-1.0f, 1.0f, samples[i]) * plot.getHeight() * 0.5f;
                    if (i == 0)
                        path.startNewSubPath (x, y);
                    else
                        path.lineTo (x, y);
                }
                g.setColour (juce::Colours::skyblue);
                g.strokePath (path, juce::PathStrokeType (1.0f));
            }

            void paintMeter (juce::Graphics& g, juce::Rectangle<int> area) const
            {
                const auto plot = panel (g, area, "Peak dBFS");
                const auto fraction = juce::jmap (juce::jlimit (-60.0f, 6.0f, peakDb), -60.0f, 6.0f, 0.0f, 1.0f);
                g.setColour (peakDb >= 0.0f ? juce::Colours::salmon : juce::Colours::aquamarine);
                g.fillRect (plot.withTop (plot.getBottom() - plot.getHeight() * fraction));
                g.setColour (juce::Colours::white);
                g.drawText (peakDb > -60.0f ? juce::String (peakDb, 1) : "-inf",
                            plot.toNearestInt(), juce::Justification::centred);
            }

            void timerCallback() override
            {
                auto& fifo = processor.waveformData();
                auto ready = fifo.getNumReady();
                while (ready > 0)
                {
                    const auto count = fifo.pop (scratch.data(), juce::jmin (ready, static_cast<int> (scratch.size())));
                    if (count == 0)
                        break;
                    ready -= count;
                    for (int i = 0; i < count; ++i)
                        spectrum.pushSample (scratch[static_cast<size_t> (i)]);
                    std::move (samples.begin() + count, samples.end(), samples.begin());
                    std::copy_n (scratch.begin(), count, samples.end() - count);
                }
                const auto peak = juce::Decibels::gainToDecibels (processor.metering().getOutputPeak(), -60.0f);
                peakDb = juce::jmax (peak, peakDb - 2.0f);
                const auto levels = processor.distortionLevels();
                meters.input = std::max (meters.input * 0.8f, levels.input);
                for (size_t i = 0; i < meters.band.size(); ++i)
                    meters.band[i] = std::max (meters.band[i] * 0.8f, levels.band[i]);
                meters.compensationDb = levels.compensationDb;
                repaint();
            }

            PluginProcessor& processor;
            ParameterReader reader;
            dsp::SpectrumAnalysis spectrum;
            dsp::DistortionLevels meters;
            juce::ComboBox transferStage;
            std::array<float, 2048> samples {}, scratch {};
            float peakDb = -60.0f;
            bool distortionPage = false, loudnessPage = false, overview = false;
            ControlGroup loudnessGroup = ControlGroup::eq1;
            juce::Rectangle<float> responsePlot;
            juce::RangedAudioParameter* dragFrequency = nullptr;
            juce::RangedAudioParameter* dragGain = nullptr;
        };

        struct Module
        {
            const char* name;
            std::vector<G> groups;
        };

        std::vector<G> consecutive (G first, int count)
        {
            std::vector<G> result;
            for (int i = 0; i < count; ++i)
                result.push_back (static_cast<G> (static_cast<int> (first) + i));
            return result;
        }

        std::vector<Module> modulesFor (std::initializer_list<G> groups)
        {
            std::vector<Module> modules;
            for (auto group : groups)
                modules.push_back ({ groupName (group), { group } });
            return modules;
        }

        class ModuleBrowser final : public juce::Component
        {
        public:
            ModuleBrowser (State& state, std::vector<Module> list) : modules (std::move (list))
            {
                for (auto& entry : modules)
                {
                    module.addItem (entry.name, module.getNumItems() + 1);
                    for (auto group : entry.groups)
                        pages.emplace (group, std::make_unique<ControlPage> (state, group));
                }
                ui::describe (module, "Processing module", "Choose which module to edit. Switching panels keeps the sound and settings.");
                ui::describe (band, "Module band", "Choose the band to edit or view. The other bands keep their settings.");
                module.onChange = [this] { updateBands(); };
                band.onChange = [this]
                {
                    bandSelection[module.getSelectedItemIndex()] = band.getSelectedId();
                    showPage();
                };
                addAndMakeVisible (module);
                addAndMakeVisible (band);
                addAndMakeVisible (viewport);
                status.setJustificationType (juce::Justification::centredRight);
                addAndMakeVisible (status);
                viewport.setScrollBarsShown (true, false);
                module.setSelectedId (1, juce::dontSendNotification);
                updateBands();
            }

            ~ModuleBrowser() override { viewport.setViewedComponent (nullptr, false); }

            G selectedGroup() const { return modules[module.getSelectedItemIndex()].groups[band.getSelectedId() - 1]; }

            void reveal (Param parameter)
            {
                const auto group = specFor (parameter).group;
                for (size_t i = 0; i < modules.size(); ++i)
                {
                    const auto& groups = modules[i].groups;
                    const auto entry = std::find (groups.begin(), groups.end(), group);
                    if (entry == groups.end())
                        continue;
                    module.setSelectedId (static_cast<int> (i) + 1, juce::dontSendNotification);
                    bandSelection[static_cast<int> (i)] = static_cast<int> (entry - groups.begin()) + 1;
                    updateBands();
                    pages.at (group)->reveal (parameter);
                    return;
                }
            }

            void updateStatus (const ParameterReader& reader)
            {
                const auto group = selectedGroup();
                const auto bypass = bypassFor (group);
                const auto on = [&] (P id) { return reader.readBase (id) >= 0.5f; };
                const auto parentBypassed = (group > G::distortion && group <= G::distPost && on (P::distBypass))
                    || (group >= G::mbL && group <= G::mbH && on (P::mbBypass))
                    || (group >= G::kLow && group <= G::kHigh && on (P::kBandBypass));
                const auto bypassed = parentBypassed || (bypass != P::count && on (bypass));
                bool inactive = (group == G::kAdaptive && ! on (P::kAdaptive))
                    || (group >= G::kMid && group <= G::kHigh && on (P::kLowOnly));
                if (group >= G::eq1 && group <= G::dyn8)
                {
                    const auto dynamic = group >= G::dyn1;
                    const auto index = static_cast<int> (group) - static_cast<int> (dynamic ? G::dyn1 : G::eq1);
                    const auto offset = index * (static_cast<int> (P::eq2Enable) - static_cast<int> (P::eq1Enable));
                    inactive = ! on (static_cast<P> (static_cast<int> (P::eq1Enable) + offset))
                        || (dynamic && ! on (static_cast<P> (static_cast<int> (P::eq1Dynamic) + offset)));
                }
                const juce::String next = bypassed ? "Bypassed" : inactive ? "Inactive"
                    : (bypass != P::count || group == G::kAdaptive) ? "Active" : "";
                if (status.getText() != next)
                {
                    status.setColour (juce::Label::textColourId, next == "Active" ? accent : juce::Colours::lightgrey);
                    status.setText (next, juce::dontSendNotification);
                }
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (5, 2);
                auto header = bounds.removeFromTop (30);
                module.setBounds (header.removeFromLeft (240).reduced (2));
                band.setBounds (header.removeFromLeft (166).reduced (2));
                status.setBounds (header.reduced (6, 0));
                viewport.setBounds (bounds);
                auto* page = pages.at (selectedGroup()).get();
                page->setSize (std::max (0, bounds.getWidth() - viewport.getScrollBarThickness()), page->contentHeight());
            }

            std::function<void (G)> onModuleChanged;

        private:
            void updateBands()
            {
                const auto index = module.getSelectedItemIndex();
                const auto& groups = modules[index].groups;
                band.clear (juce::dontSendNotification);
                for (auto group : groups)
                    band.addItem (groupName (group), band.getNumItems() + 1);
                band.setVisible (groups.size() > 1);
                band.setSelectedId (std::max (1, bandSelection[index]), juce::dontSendNotification);
                showPage();
            }

            void showPage()
            {
                if (auto* previous = viewport.getViewedComponent())
                    positions[previous] = viewport.getViewPositionY();
                auto* page = pages.at (selectedGroup()).get();
                viewport.setViewedComponent (page, false);
                resized();
                viewport.setViewPosition (0, positions[page]);
                if (onModuleChanged)
                    onModuleChanged (selectedGroup());
            }

            std::vector<Module> modules;
            std::map<G, std::unique_ptr<ControlPage>> pages;
            std::map<int, int> bandSelection;
            std::map<juce::Component*, int> positions;
            juce::ComboBox module, band;
            juce::Label status;
            juce::Viewport viewport;
        };

        class SectionPage final : public juce::Component
        {
        public:
            void resized() override
            {
                auto bounds = getLocalBounds().reduced (5);
                if (display != nullptr)
                    display->setBounds (bounds.removeFromTop (visualHeight));
                if (top != nullptr)
                    top->setBounds (bounds.removeFromTop (topHeight));
                if (side != nullptr && side->isVisible())
                    side->setBounds (bounds.removeFromRight (bounds.getWidth() / 3));
                content->setBounds (bounds);
            }

            void show (SynthDisplay* visual)
            {
                if (display != nullptr)
                    removeChildComponent (display);
                display = visual;
                if (display != nullptr)
                    addAndMakeVisible (*display);
                resized();
            }

            std::unique_ptr<juce::Component> content;
            juce::Component* top = nullptr;
            juce::Component* side = nullptr;
            int visualHeight = 126, topHeight = 32;

        private:
            SynthDisplay* display = nullptr;
        };

        class Overview final : public juce::Component
        {
        public:
            explicit Overview (PluginProcessor& owner) : macros (makeSignatureMacroControls (owner))
            {
                const std::pair<P, const char*> definitions[] {
                    { P::oscAWave, "Osc A Wave" }, { P::oscALevel, "Osc A Level" },
                    { P::subLevel, "Sub Level" }, { P::filterCutoff, "Filter Cutoff" },
                    { P::ampRise, "Rise (ms)" }, { P::ampRiseDiv, "Rise (sync)" },
                    { P::ampMode, "Envelope Time" }, { P::voiceOutput, nullptr },
                    { P::distBypass, "Distortion Bypass" }, { P::eqBypass, "EQ Bypass" },
                    { P::kBypass, "Shaper Bypass" }, { P::liBypass, "Limiter Bypass" },
                    { P::kTrigger, "Ducking Trigger" }, { P::kDepth, "Ducking Depth" },
                    { P::kRecovery, "Ducking Recovery" }, { P::kTime, "Ducking Time Units" }
                };
                for (const auto& entry : definitions)
                    addAndMakeVisible (*rows.add (new ParameterRow (owner.parameterState(), entry.first, entry.second)));
                addAndMakeVisible (*macros);
            }

            void paint (juce::Graphics& g) override
            {
                const auto width = getWidth() / 2;
                g.setColour (juce::Colour (0xff22262b));
                g.fillRoundedRectangle (juce::Rectangle<float> (4, 1, static_cast<float> (width - 7), 134), 5);
                g.fillRoundedRectangle (juce::Rectangle<float> (static_cast<float> (width + 3), 1, static_cast<float> (width - 7), 134), 5);
                g.setColour (juce::Colours::whitesmoke);
                g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText ("Bass voice", 14, 4, 210, 18, juce::Justification::centredLeft);
                g.drawText ("Processing and kick", width + 14, 4, 260, 18, juce::Justification::centredLeft);
            }

            void resized() override
            {
                auto r = getLocalBounds().reduced (6, 0);
                auto controls = r.removeFromTop (137);
                controls.removeFromTop (23);
                const auto width = controls.getWidth() / 4;
                for (int i = 0; i < rows.size(); ++i)
                    rows[i]->setBounds (controls.getX() + (2 * (i / 8) + i % 2) * width,
                                        controls.getY() + i % 8 / 2 * 27, width, 27);
                macros->setBounds (r.removeFromTop (93));
            }

        private:
            juce::OwnedArray<ParameterRow> rows;
            std::unique_ptr<juce::Component> macros;
        };

        class HoverCard final : public juce::Component
        {
        public:
            HoverCard() { setInterceptsMouseClicks (false, false); setAlwaysOnTop (true); }

            void paint (juce::Graphics& g) override
            {
                const auto r = getLocalBounds().toFloat().reduced (0.5f);
                g.setColour (juce::Colour (0xff191e24));
                g.fillRoundedRectangle (r, 5);
                g.setColour (accent);
                g.drawRoundedRectangle (r, 5, 1);
                g.setColour (juce::Colours::whitesmoke);
                g.setFont (14.0f);
                g.drawFittedText (message, getLocalBounds().reduced (10, 5), juce::Justification::centredLeft, 4);
            }

            juce::String message;
        };

        class EditorTabs final : public juce::TabbedComponent
        {
        public:
            EditorTabs() : TabbedComponent (juce::TabbedButtonBar::TabsAtTop) {}
            void currentTabChanged (int, const juce::String&) override
            {
                if (onChange) onChange();
            }
            std::function<void()> onChange;
        };

        class DevelopmentEditor final : public juce::AudioProcessorEditor, private juce::Timer
        {
        public:
            explicit DevelopmentEditor (PluginProcessor& owner)
                : AudioProcessorEditor (owner), processor (owner), reader (owner.parameterState()),
                  display (owner), kickDisplay (owner), duckCurve (owner), master (owner.parameterState(), P::voiceOutput)
            {
                factory.addItemList (factoryPatchNames(), 1);
                factory.setTextWhenNothingSelected ("Load factory patch");
                ui::describe (factory, "Factory patches", "Load a complete factory sound, including its processing, routes and macro settings.");
                factory.onChange = [this]
                {
                    if (const auto selected = factory.getSelectedItemIndex(); selected >= 0)
                    {
                        loadFactoryPatch (processor, selected);
                        factory.setSelectedId (0, juce::dontSendNotification);
                    }
                };
                search.setTextToShowWhenEmpty ("Find a parameter", juce::Colours::lightgrey);
                search.onReturnKey = [this] { showSearch(); };
                find.onClick = [this] { showSearch(); };
                ui::describe (search, "Parameter search", "Type a parameter name, module name or automation ID. Press Enter or Find to choose a matching control.");
                ui::describe (find, "Find", "Show matching parameters. Select one to open its section and reveal the control.");
                ui::describe (tooltips, "Pop-up tips", "Show a description beside the hovered control after half a second.");
                ui::describe (help, "Context help", "Show the hovered control's name, current value and description at the bottom of the editor.");
                for (auto* option : { &tooltips, &help })
                    option->setToggleState (true, juce::dontSendNotification);
                tooltips.onClick = [this] { card.setVisible (false); hoverSince = juce::Time::getMillisecondCounter(); };
                help.onClick = [this] { resized(); };
                helpTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                helpBody.setJustificationType (juce::Justification::centredLeft);
                for (auto* c : std::initializer_list<juce::Component*> { &factory, &search, &find, &tooltips, &help, &tabs, &helpTitle, &helpBody })
                    addAndMakeVisible (*c);
                addChildComponent (card);
                tabs.setTabBarDepth (31);
                addSection ("Overview", "Shape the reverse bass, balance its output and adjust quick kick ducking.", std::make_unique<Overview> (owner));
                addBrowser ("Synthesis", "Edit the oscillators, sub, reverse and pitch envelopes, filter and mono voice.",
                            modulesFor ({ G::oscA, G::oscB, G::sub, G::amp, G::pitch, G::filter, G::voice }));
                addBrowser ("Distortion", "Edit crossovers, band drive, global drive, tone and sub protection.",
                            modulesFor ({ G::distortion, G::distLow, G::distMid, G::distHigh, G::distGlobal, G::distPre, G::distPost, G::distSub }));
                addBrowser ("EQ & Dynamics", "Shape tone and dynamics with parametric EQ, compressors, transient shaping and excitation.", {
                    { "Parametric EQ", consecutive (G::eq, 9) }, { "Dynamic EQ", consecutive (G::dyn1, 8) },
                    { groupName (G::resonance), { G::resonance } }, { groupName (G::multiband), consecutive (G::multiband, 4) },
                    { groupName (G::transient), { G::transient } }, { groupName (G::glue), { G::glue } },
                    { groupName (G::exciter), { G::exciter } }
                });
                addBrowser ("Kick & Bass", "Edit sidechain triggers, gain shaping, phase alignment and kick preview.",
                            modulesFor ({ G::kDetect, G::kShape, G::kCurve, G::kAdaptive, G::kBands, G::kLow, G::kMid, G::kHigh,
                                          G::kSpectrum, G::kPhase, G::kPreview, G::kSample }));
                auto& kickPage = section (kick);
                kickPage.top = &kickDisplay;
                kickPage.topHeight = 186;
                kickPage.addAndMakeVisible (kickDisplay);
                kickPage.side = &duckCurve;
                kickPage.addChildComponent (duckCurve);
                addSection ("Modulation", "Create movement with sources and route it to parameters in the matrix.",
                            std::unique_ptr<juce::Component> (makeModulationEditor (owner)));
                addSection ("Macros", "Edit signature and user macros, mappings, randomization and A/B variations.",
                            std::unique_ptr<juce::Component> (makeSmartMacroEditor (owner)));
                addBrowser ("Output", "Set master gain and manage stereo width, clipping and peak limiting.",
                            modulesFor ({ G::imager, G::clipper, G::limiter }));
                section (output).top = &master;
                section (output).addAndMakeVisible (master);
                tabs.onChange = [this] { syncDisplay(); };
                syncDisplay();
                setResizable (true, true);
                setResizeLimits (850, 495, 1380, 760);
                setSize (1070, 630);
                startTimerHz (24);
            }

            ~DevelopmentEditor() override { stopTimer(); tabs.onChange = nullptr; }

            void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff25272b)); }

            void resized() override
            {
                auto r = getLocalBounds().reduced (8);
                auto header = r.removeFromTop (33);
                factory.setBounds (header.removeFromLeft (240).reduced (2));
                help.setBounds (header.removeFromRight (118).reduced (2));
                tooltips.setBounds (header.removeFromRight (105).reduced (2));
                find.setBounds (header.removeFromRight (55).reduced (2));
                search.setBounds (header.reduced (2));
                const auto showHelp = help.getToggleState();
                helpTitle.setVisible (showHelp);
                helpBody.setVisible (showHelp);
                if (showHelp)
                {
                    auto footer = r.removeFromBottom (56).reduced (5, 0);
                    helpTitle.setBounds (footer.removeFromTop (21));
                    helpBody.setBounds (footer);
                }
                tabs.setBounds (r);
            }

        private:
            enum Tab { overview, synthesis, distortion, eqDynamics, kick, modulation, macros, output, numTabs };

            SectionPage& section (int index) const { return *sections[static_cast<size_t> (index)]; }

            void addSection (const char* title, const char* description, std::unique_ptr<juce::Component> content)
            {
                const auto index = tabs.getNumTabs();
                auto* page = new SectionPage();
                sections[static_cast<size_t> (index)] = page;
                page->content = std::move (content);
                page->addAndMakeVisible (*page->content);
                tabs.addTab (title, surface, page, true);
                ui::describeTab (tabs, index, description);
            }

            void addBrowser (const char* title, const char* description, std::vector<Module> modules)
            {
                const auto index = tabs.getNumTabs();
                auto browser = std::make_unique<ModuleBrowser> (processor.parameterState(), std::move (modules));
                browsers[static_cast<size_t> (index)] = browser.get();
                browser->onModuleChanged = [this, index] (G group)
                {
                    if (index == kick)
                    {
                        duckCurve.setVisible (group == G::kCurve);
                        section (kick).resized();
                    }
                    if (tabs.getCurrentTabIndex() == index)
                        syncDisplay();
                };
                addSection (title, description, std::move (browser));
            }

            void syncDisplay()
            {
                const auto index = tabs.getCurrentTabIndex();
                if (index < 0)
                    return;
                if (shownSection >= 0)
                    section (shownSection).show (nullptr);
                shownSection = index;
                const auto* browser = browsers[static_cast<size_t> (index)];
                const auto group = browser != nullptr ? browser->selectedGroup() : G::voice;
                const auto loud = index == eqDynamics || index == output;
                display.showDistortion (index == distortion);
                display.showLoudness (loud, group);
                display.setOverview (index == overview);
                section (index).visualHeight = index == overview ? 111 : 126;
                if (index == overview || index == synthesis || index == distortion || loud)
                    section (index).show (&display);
            }

            static int tabFor (G group)
            {
                if (group <= G::voice) return synthesis;
                if (group <= G::distPost) return distortion;
                if (group <= G::exciter) return eqDynamics;
                if (group <= G::limiter) return output;
                if (group < G::macro) return kick;
                return macros;
            }

            void showSearch()
            {
                const auto query = search.getText().trim().toLowerCase();
                if (query.isEmpty())
                    return;
                const auto terms = juce::StringArray::fromTokens (query, " ", "");
                juce::PopupMenu menu;
                for (size_t i = 0; i < parameterCount; ++i)
                {
                    const auto id = static_cast<P> (i);
                    const auto& spec = specFor (id);
                    const auto sectionName = tabs.getTabNames()[id == P::voiceOutput ? output : tabFor (spec.group)];
                    const auto name = sectionName + " / " + groupName (spec.group) + " / " + spec.label;
                    const auto searchable = name.toLowerCase() + " " + spec.id;
                    if (std::all_of (terms.begin(), terms.end(), [&] (const auto& term) { return searchable.contains (term); }))
                        menu.addItem (static_cast<int> (i) + 1, name);
                }
                if (menu.getNumItems() == 0)
                    menu.addItem (-1, "No matching parameters", false);
                const juce::Component::SafePointer<DevelopmentEditor> safe (this);
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&search),
                    [safe] (int item) { if (safe != nullptr && item > 0) safe->reveal (static_cast<P> (item - 1)); });
            }

            static bool focusControl (juce::Component& parent, const juce::String& id)
            {
                if (parent.getComponentID() == id && parent.getWantsKeyboardFocus() && parent.isShowing())
                {
                    parent.grabKeyboardFocus();
                    return true;
                }
                for (auto* child : parent.getChildren())
                    if (focusControl (*child, id)) return true;
                return false;
            }

            void reveal (P parameter)
            {
                const auto index = parameter == P::voiceOutput ? output : tabFor (specFor (parameter).group);
                tabs.setCurrentTabIndex (index, juce::dontSendNotification);
                syncDisplay();
                if (parameter == P::voiceOutput || index == macros)
                {
                    auto* target = parameter == P::voiceOutput ? static_cast<juce::Component*> (&master) : section (macros).content.get();
                    focusControl (*target, specFor (parameter).id);
                }
                else
                    browsers[static_cast<size_t> (index)]->reveal (parameter);
            }

            void decorateRows (juce::Component& root)
            {
                for (auto* child : root.getChildren())
                    if (child->isShowing())
                    {
                        if (auto* row = dynamic_cast<ParameterRow*> (child))
                        {
                            const auto id = row->parameter();
                            row->showState (parameterInactive (id, reader), assigned[static_cast<size_t> (id)],
                                            reader.readBase (P::kTime) >= 0.5f);
                        }
                        else
                            decorateRows (*child);
                    }
            }

            void updateAssignments()
            {
                auto& engine = processor.modulationEngine();
                if (const auto revision = engine.version(); revision != configRevision)
                {
                    const auto configuration = engine.configuration();
                    configRevision = revision;
                    assigned.reset();
                    for (const auto& route : configuration.routes)
                        if (! configuration.bypass && route.id != 0 && route.enabled && ! route.bypass && route.depth != 0 && route.destination < P::count)
                            assigned.set (static_cast<size_t> (route.destination));
                    for (const auto& list : configuration.smartMacros.mappings)
                        for (const auto& mapping : list)
                            if (mapping.active())
                                assigned.set (static_cast<size_t> (mapping.destination));
                }
            }

            juce::String currentValue (juce::Component& component) const
            {
                const auto id = static_cast<int> (component.getProperties().getWithDefault ("reverseghastParameter", -1));
                if (id >= 0)
                {
                    const auto parameter = static_cast<P> (id);
                    const auto& spec = specFor (parameter);
                    const auto* target = processor.parameterState().getParameter (spec.id);
                    auto value = target->getCurrentValueAsText();
                    if (spec.kind == ControlKind::number && *spec.unit != 0)
                    {
                        const auto kickTime = juce::String (spec.unit) == "ms / % beat";
                        value << " " << (kickTime ? (reader.readBase (P::kTime) >= 0.5f ? "% beat" : "ms") : spec.unit);
                    }
                    if (assigned[static_cast<size_t> (id)])
                    {
                        const auto preview = processor.modulationEngine().parameterPreview (parameter, reader.readBase (parameter));
                        value << "   |   Effective " << target->getText (target->convertTo0to1 (preview.effective), 64);
                    }
                    if (target->isAutomatable()) value << "   |   Host automatable";
                    return value;
                }
                if (const auto* combo = dynamic_cast<const juce::ComboBox*> (&component)) return combo->getText();
                if (auto* slider = dynamic_cast<juce::Slider*> (&component)) return slider->getTextFromValue (slider->getValue());
                if (const auto* toggle = dynamic_cast<const juce::ToggleButton*> (&component)) return toggle->getToggleState() ? "On" : "Off";
                if (const auto* editor = dynamic_cast<const juce::TextEditor*> (&component)) return editor->getText();
                return {};
            }

            void updateHelp()
            {
                const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
                const auto pos = getLocalPoint (nullptr, mouse.getScreenPosition()).roundToInt();
                auto* control = mouse.getComponentUnderMouse();
                if (control == nullptr || (control != this && ! isParentOf (control))) control = nullptr;
                juce::String description;
                for (; control != nullptr && control != this; control = control->getParentComponent())
                {
                    if (auto* client = dynamic_cast<juce::TooltipClient*> (control))
                        description = client->getTooltip();
                    if (description.isNotEmpty())
                        break;
                }
                if (description.isEmpty()) control = nullptr;
                const auto now = juce::Time::getMillisecondCounter();
                if (control != hovered.getComponent() || mouse.isDragging() || description != card.message)
                {
                    hovered = control;
                    hoverSince = now;
                    card.setVisible (false);
                    card.message = description;
                }
                if (control != nullptr && tooltips.getToggleState() && now - hoverSince >= 500 && ! card.isVisible())
                {
                    const int width = 325;
                    const int height = 68;
                    const auto region = getLocalArea (control, control->getLocalBounds());
                    const auto below = region.getBottom() + height + 5 <= getHeight();
                    const auto x = std::clamp (pos.x + 12, 4, std::max (4, getWidth() - width - 4));
                    const auto y = std::clamp (below ? region.getBottom() + 5 : region.getY() - height - 5, 4, std::max (4, getHeight() - height - 4));
                    card.setBounds (x, y, width, height);
                    card.setVisible (true);
                    card.toFront (false);
                    card.repaint();
                }
                if (! help.getToggleState()) return;
                auto title = control != nullptr ? control->getTitle() : juce::String ("Context help");
                const auto value = control != nullptr ? currentValue (*control) : juce::String();
                if (value.isNotEmpty()) title << "   |   " << value;
                helpTitle.setText (title, juce::dontSendNotification);
                helpBody.setText (control != nullptr ? description
                    : "Hover over a control for help. Teal labels show destinations with an enabled modulation route or macro mapping.", juce::dontSendNotification);
            }

            void timerCallback() override
            {
                if (! isShowing()) return;
                updateAssignments();
                decorateRows (tabs);
                const auto tab = tabs.getCurrentTabIndex();
                if (tab >= 0)
                    if (auto* browser = browsers[static_cast<size_t> (tab)])
                        browser->updateStatus (reader);
                updateHelp();
            }

            PluginProcessor& processor;
            ParameterReader reader;
            juce::ComboBox factory;
            juce::TextEditor search;
            juce::TextButton find { "Find" };
            juce::ToggleButton tooltips { "Pop-up tips" }, help { "Context help" };
            juce::Label helpTitle, helpBody;
            HoverCard card;
            SynthDisplay display;
            KickBassDisplay kickDisplay;
            DuckCurveEditor duckCurve;
            ParameterRow master;
            EditorTabs tabs;
            std::array<SectionPage*, numTabs> sections {};
            std::array<ModuleBrowser*, numTabs> browsers {};
            int shownSection = -1;
            juce::Component::SafePointer<juce::Component> hovered;
            juce::uint32 hoverSince = 0;
            unsigned configRevision = std::numeric_limits<unsigned>::max();
            std::bitset<parameterCount> assigned;
        };


    }

    juce::AudioProcessorEditor* makeDevelopmentEditor (PluginProcessor& processor)
    {
        return new DevelopmentEditor (processor);
    }
}

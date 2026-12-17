#include "PluginEditor.h"
#include "FactoryPatches.h"
#include "PluginProcessor.h"

namespace reverseghast
{
    namespace
    {
        using State = juce::AudioProcessorValueTreeState;

        class ParameterRow final : public juce::Component
        {
        public:
            ParameterRow (State& state, Param parameter)
            {
                const auto& spec = specFor (parameter);
                label.setText (spec.label, juce::dontSendNotification);
                addAndMakeVisible (label);

                if (spec.kind == ControlKind::number)
                {
                    slider.setSliderStyle (juce::Slider::LinearHorizontal);
                    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 76, 24);
                    slider.setTitle (spec.label);
                    addAndMakeVisible (slider);
                    sliderAttachment = std::make_unique<State::SliderAttachment> (state, spec.id, slider);
                    if (*spec.unit != '\0')
                        slider.setTextValueSuffix (" " + juce::String (spec.unit));
                    control = &slider;
                }
                else if (spec.kind == ControlKind::toggle)
                {
                    toggle.setTitle (spec.label);
                    addAndMakeVisible (toggle);
                    buttonAttachment = std::make_unique<State::ButtonAttachment> (state, spec.id, toggle);
                    control = &toggle;
                }
                else
                {
                    choice.addItemList (choicesFor (spec.kind), 1);
                    choice.setTitle (spec.label);
                    addAndMakeVisible (choice);
                    choiceAttachment = std::make_unique<State::ComboBoxAttachment> (state, spec.id, choice);
                    control = &choice;
                }
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (3);
                label.setBounds (bounds.removeFromLeft (juce::jmin (155, bounds.getWidth() / 2)));
                control->setBounds (bounds);
            }

        private:
            juce::Label label;
            juce::Slider slider;
            juce::ToggleButton toggle;
            juce::ComboBox choice;
            juce::Component* control = nullptr;
            std::unique_ptr<State::SliderAttachment> sliderAttachment;
            std::unique_ptr<State::ButtonAttachment> buttonAttachment;
            std::unique_ptr<State::ComboBoxAttachment> choiceAttachment;
        };

        class ControlPage final : public juce::Component
        {
        public:
            ControlPage (State& state, ControlGroup group)
            {
                for (size_t i = 0; i < parameterCount; ++i)
                {
                    const auto parameter = static_cast<Param> (i);
                    if (specFor (parameter).group == group && parameter != Param::voiceOutput)
                        addAndMakeVisible (*rows.add (new ParameterRow (state, parameter)));
                }
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (12);
                auto left = bounds.removeFromLeft (bounds.getWidth() / 2).reduced (5, 0);
                auto right = bounds.reduced (5, 0);
                const auto leftCount = (rows.size() + 1) / 2;
                for (int i = 0; i < rows.size(); ++i)
                    rows[i]->setBounds ((i < leftCount ? left : right).removeFromTop (34));
            }

        private:
            juce::OwnedArray<ParameterRow> rows;
        };

        class SynthDisplay final : public juce::Component, private juce::Timer
        {
        public:
            explicit SynthDisplay (PluginProcessor& owner)
                : processor (owner), reader (owner.parameterState())
            {
                startTimerHz (30);
            }

            void paint (juce::Graphics& g) override
            {
                auto bounds = getLocalBounds().reduced (6);
                auto level = bounds.removeFromRight (80).reduced (6, 0);
                auto envelope = bounds.removeFromLeft (bounds.getWidth() / 2).reduced (6, 0);
                auto scope = bounds.reduced (6, 0);
                paintEnvelope (g, envelope);
                paintWaveform (g, scope);
                paintMeter (g, level);
            }

        private:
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
                auto toSkip = juce::jmax (0, fifo.getNumReady() - static_cast<int> (samples.size()));
                while (toSkip > 0)
                    toSkip -= fifo.pop (scratch.data(), juce::jmin (toSkip, static_cast<int> (scratch.size())));
                const auto count = fifo.pop (scratch.data(), static_cast<int> (scratch.size()));
                if (count > 0)
                {
                    std::move (samples.begin() + count, samples.end(), samples.begin());
                    std::copy_n (scratch.begin(), count, samples.end() - count);
                }
                const auto peak = juce::Decibels::gainToDecibels (processor.metering().getOutputPeak(), -60.0f);
                peakDb = juce::jmax (peak, peakDb - 2.0f);
                repaint();
            }

            PluginProcessor& processor;
            ParameterReader reader;
            std::array<float, 2048> samples {}, scratch {};
            float peakDb = -60.0f;
        };

        class DevelopmentEditor final : public juce::AudioProcessorEditor
        {
        public:
            explicit DevelopmentEditor (PluginProcessor& owner)
                : AudioProcessorEditor (owner), processor (owner), master (owner.parameterState(), Param::voiceOutput),
                  display (owner)
            {
                factory.addItemList (factoryPatchNames(), 1);
                factory.setTitle ("Factory test sounds");
                factory.setTextWhenNothingSelected ("Load factory patch");
                factory.onChange = [this]
                {
                    loadFactoryPatch (processor.parameterState(), factory.getSelectedItemIndex());
                    factory.setSelectedId (0, juce::dontSendNotification);
                };
                addAndMakeVisible (factory);
                addAndMakeVisible (master);
                addAndMakeVisible (display);
                addAndMakeVisible (tabs);
                using G = ControlGroup;
                for (const auto group : { G::oscA, G::oscB, G::sub, G::amp, G::pitch, G::filter, G::voice })
                    tabs.addTab (groupName (group), juce::Colour (0xff303337),
                                 new ControlPage (processor.parameterState(), group), true);

                setResizable (true, true);
                setResizeLimits (800, 490, 1380, 720);
                setSize (930, 510);
            }

            void paint (juce::Graphics& g) override
            {
                g.fillAll (juce::Colour (0xff25272b));
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (12);
                auto header = bounds.removeFromTop (37);
                factory.setBounds (header.removeFromLeft (265).reduced (3));
                master.setBounds (header.removeFromRight (350));
                display.setBounds (bounds.removeFromTop (130));
                tabs.setBounds (bounds);
            }

        private:
            PluginProcessor& processor;
            juce::ComboBox factory;
            ParameterRow master;
            SynthDisplay display;
            juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
        };
    }

    juce::AudioProcessorEditor* makeDevelopmentEditor (PluginProcessor& processor)
    {
        return new DevelopmentEditor (processor);
    }
}

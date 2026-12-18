#include "PluginEditor.h"
#include "FactoryPatches.h"
#include "KickBassDisplay.h"
#include "ModulationDisplay.h"
#include "SmartMacroDisplay.h"
#include "PluginProcessor.h"
#include "DSP/SpectrumAnalysis.h"
#include "DSP/ThreeBandCrossover.h"

namespace reverseghast
{
    namespace
    {
        using State = juce::AudioProcessorValueTreeState;

        class ParameterRow final : public juce::Component
        {
        public:
            ParameterRow (State& state, Param parameter) : id (parameter)
            {
                const auto& spec = specFor (parameter);
                label.setText (parameter == Param::eqBypass ? "Global EQ Bypass" : spec.label, juce::dontSendNotification);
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

            Param parameter() const noexcept { return id; }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (3);
                label.setBounds (bounds.removeFromLeft (juce::jmin (155, bounds.getWidth() / 2)));
                control->setBounds (bounds);
            }

        private:
            Param id;
            juce::Label label;
            juce::Slider slider;
            juce::ToggleButton toggle;
            juce::ComboBox choice;
            juce::Component* control = nullptr;
            std::unique_ptr<State::SliderAttachment> sliderAttachment;
            std::unique_ptr<State::ButtonAttachment> buttonAttachment;
            std::unique_ptr<State::ComboBoxAttachment> choiceAttachment;
        };

        class ControlPage final : public juce::Component, private juce::Timer
        {
        public:
            ControlPage (State& state, ControlGroup group) : reader (state), selectedGroup (group)
            {
                for (size_t i = 0; i < parameterCount; ++i)
                {
                    const auto parameter = static_cast<Param> (i);
                    if ((specFor (parameter).group == group && parameter != Param::voiceOutput)
                        || (group >= ControlGroup::eq1 && group <= ControlGroup::eq8 && parameter == Param::eqBypass))
                        addAndMakeVisible (*rows.add (new ParameterRow (state, parameter)));
                }
                if (group >= ControlGroup::distLow && group <= ControlGroup::distGlobal)
                    startTimerHz (12);
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (12);
                if (selectedGroup >= ControlGroup::distLow && selectedGroup <= ControlGroup::distHigh)
                {
                    for (int column = 0, index = 0; column < 3; ++column)
                    {
                        auto strip = bounds.removeFromLeft (bounds.getWidth() / (3 - column)).reduced (4, 0);
                        const auto limit = index + (column == 0 ? 5 : 7);
                        while (index < limit)
                            rows[index++]->setBounds (strip.removeFromTop (30));
                    }
                    return;
                }
                auto left = bounds.removeFromLeft (bounds.getWidth() / 2).reduced (5, 0);
                auto right = bounds.reduced (5, 0);
                const auto leftCount = (rows.size() + 1) / 2;
                for (int i = 0; i < rows.size(); ++i)
                    rows[i]->setBounds ((i < leftCount ? left : right).removeFromTop (30));
            }

            int minimumHeight() const noexcept
            {
                if (selectedGroup >= ControlGroup::distLow && selectedGroup <= ControlGroup::distHigh)
                    return 234;
                return 24 + 30 * ((rows.size() + 1) / 2);
            }

        private:
            void timerCallback() override
            {
                if (! isShowing())
                    return;
                for (auto* row : rows)
                {
                    using P = Param;
                    const auto id = row->parameter();
                    switch (id)
                    {
                        case P::distLowABias: case P::distLowBBias: case P::distMidABias: case P::distMidBBias:
                        case P::distHighABias: case P::distHighBBias: case P::distGlobalBias:
                        {
                            const auto algorithmParam = static_cast<P> (static_cast<int> (id) - 3);
                            const auto algorithm = static_cast<dsp::Algorithm> (juce::roundToInt (reader.read (algorithmParam)));
                            row->setVisible (dsp::hasBias (algorithm));
                            break;
                        }
                        case P::distOverlap:
                            row->setEnabled (juce::roundToInt (reader.read (P::distSubMode)) == 1);
                            break;
                        default: break;
                    }
                }
            }

            juce::OwnedArray<ParameterRow> rows;
            ParameterReader reader;
            ControlGroup selectedGroup;
        };

        class ScrollControls final : public juce::Component
        {
        public:
            ScrollControls (State& state, ControlGroup group) : page (state, group)
            {
                viewport.setViewedComponent (&page, false);
                viewport.setScrollBarsShown (true, false);
                addAndMakeVisible (viewport);
            }

            void resized() override
            {
                viewport.setBounds (getLocalBounds());
                const auto height = std::max (getHeight(), page.minimumHeight());
                const auto width = getWidth() - (height > getHeight() ? viewport.getScrollBarThickness() : 0);
                page.setSize (std::max (0, width), height);
            }

        private:
            ControlPage page;
            juce::Viewport viewport;
        };

        class SynthDisplay final : public juce::Component, private juce::Timer
        {
        public:
            explicit SynthDisplay (PluginProcessor& owner)
                : processor (owner), reader (owner.parameterState())
            {
                transferStage.addItemList ({ "Low A", "Low B", "Mid A", "Mid B", "High A", "High B", "Global" }, 1);
                transferStage.setSelectedId (1, juce::dontSendNotification);
                transferStage.setTitle ("Transfer curve source");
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

            void mouseDown (const juce::MouseEvent& event) override
            {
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
                auto envelope = bounds.removeFromLeft (bounds.getWidth() / 2).reduced (6, 0);
                auto scope = bounds.reduced (6, 0);
                paintEnvelope (g, envelope);
                paintWaveform (g, scope);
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
            bool distortionPage = false, loudnessPage = false;
            ControlGroup loudnessGroup = ControlGroup::eq1;
            juce::Rectangle<float> responsePlot;
            juce::RangedAudioParameter* dragFrequency = nullptr;
            juce::RangedAudioParameter* dragGain = nullptr;
        };

        class LoudnessControls final : public juce::Component
        {
        public:
            LoudnessControls (State& state, SynthDisplay& header) : display (header)
            {
                using G = ControlGroup;
                const std::array first { G::eq1, G::dyn1, G::resonance, G::multiband, G::transient,
                                         G::glue, G::exciter, G::imager, G::clipper, G::limiter };
                section.addItem ("Parametric EQ", 1);
                section.addItem ("Dynamic EQ", 2);
                for (size_t i = 2; i < first.size(); ++i)
                    section.addItem (groupName (first[i]), static_cast<int> (i + 1));
                section.setTitle ("Loudness module");
                section.onChange = [this] { updateSection(); };
                part.setTitle ("Module band");
                part.onChange = [this] { showPage(); };
                addAndMakeVisible (section);
                addChildComponent (part);

                for (size_t i = 0; i < first.size(); ++i)
                {
                    const auto count = i < 2 ? 8 : (i == 3 ? 4 : 1);
                    for (int n = 0; n < count; ++n)
                    {
                        const auto group = static_cast<G> (static_cast<int> (first[i]) + n);
                        groups.push_back (group);
                        addChildComponent (*pages.add (new ScrollControls (state, group)));
                    }
                }
                section.setSelectedId (1, juce::dontSendNotification);
                updateSection();
            }

            ControlGroup selectedGroup() const noexcept { return groups[static_cast<size_t> (selected)]; }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (5);
                auto header = bounds.removeFromTop (29);
                section.setBounds (header.removeFromLeft (215).reduced (2));
                part.setBounds (header.removeFromLeft (135).reduced (2));
                pages[selected]->setBounds (bounds);
            }

        private:
            void updateSection()
            {
                const auto module = section.getSelectedItemIndex();
                part.clear (juce::dontSendNotification);
                if (module < 2)
                    for (int i = 1; i <= 8; ++i) part.addItem ("Band " + juce::String (i), i);
                else if (module == 3)
                    part.addItemList ({ "Overview", "Low", "Mid", "High" }, 1);
                part.setVisible (part.getNumItems() > 0);
                if (part.getNumItems() > 0) part.setSelectedId (1, juce::dontSendNotification);
                showPage();
            }

            void showPage()
            {
                const std::array offsets { 0, 8, 16, 17, 21, 22, 23, 24, 25, 26 };
                pages[selected]->setVisible (false);
                selected = offsets[static_cast<size_t> (section.getSelectedItemIndex())] + std::max (0, part.getSelectedItemIndex());
                pages[selected]->setVisible (true);
                resized();
                if (isShowing()) display.showLoudness (true, selectedGroup());
            }

            SynthDisplay& display;
            juce::ComboBox section, part;
            juce::OwnedArray<ScrollControls> pages;
            std::vector<ControlGroup> groups;
            int selected = 0;
        };

        class KickBassControls final : public juce::Component
        {
        public:
            explicit KickBassControls (PluginProcessor& owner) : display (owner), curve (owner)
            {
                using G = ControlGroup;
                constexpr std::array groups { G::kDetect, G::kShape, G::kCurve, G::kAdaptive, G::kBands, G::kLow,
                    G::kMid, G::kHigh, G::kSpectrum, G::kPhase, G::kPreview, G::kSample };
                int id = 1;
                for (auto group : groups)
                {
                    pagePicker.addItem (groupName (group), id++);
                    auto* controls = pages.add (new ScrollControls (owner.parameterState(), group));
                    addChildComponent (controls);
                }
                pagePicker.setTitle ("Kick and bass controls");
                pagePicker.onChange = [this] { showPage(); };
                pagePicker.setSelectedId (1, juce::dontSendNotification);
                addAndMakeVisible (pagePicker);
                addAndMakeVisible (display);
                addChildComponent (curve);
                showPage();
            }

            void resized() override
            {
                auto bounds = getLocalBounds().reduced (5);
                display.setBounds (bounds.removeFromTop (std::min (208, getHeight() / 2)));
                pagePicker.setBounds (bounds.removeFromTop (27).removeFromLeft (240).reduced (2));
                if (curve.isVisible())
                    curve.setBounds (bounds.removeFromRight (bounds.getWidth() * 2 / 5));
                for (auto* page : pages)
                    page->setBounds (bounds);
            }

        private:
            void showPage()
            {
                const auto index = pagePicker.getSelectedItemIndex();
                for (int i = 0; i < pages.size(); ++i)
                    pages[i]->setVisible (i == index);
                curve.setVisible (index == 2);
                resized();
            }

            KickBassDisplay display;
            DuckCurveEditor curve;
            juce::ComboBox pagePicker;
            juce::OwnedArray<ScrollControls> pages;
        };

        class EditorTabs final : public juce::TabbedComponent
        {
        public:
            explicit EditorTabs (SynthDisplay& target) : TabbedComponent (juce::TabbedButtonBar::TabsAtTop), display (target) {}
            void currentTabChanged (int, const juce::String& name) override
            {
                display.showDistortion (name == "Distortion");
                const auto* loudness = dynamic_cast<LoudnessControls*> (getCurrentContentComponent());
                display.showLoudness (loudness != nullptr, loudness != nullptr ? loudness->selectedGroup() : ControlGroup::eq1);
                if (onTabChanged != nullptr)
                    onTabChanged (name == "Kick & Bass" || name == "Modulation" || name == "Smart Macros");
            }

            std::function<void (bool)> onTabChanged;

        private:
            SynthDisplay& display;
        };

        class DevelopmentEditor final : public juce::AudioProcessorEditor
        {
        public:
            explicit DevelopmentEditor (PluginProcessor& owner)
                : AudioProcessorEditor (owner), processor (owner), master (owner.parameterState(), Param::voiceOutput),
                  display (owner), tabs (display)
            {
                factory.addItemList (factoryPatchNames(), 1);
                factory.setTitle ("Factory test sounds");
                factory.setTextWhenNothingSelected ("Load factory patch");
                factory.onChange = [this]
                {
                    const auto selected = factory.getSelectedItemIndex();
                    if (selected >= 0)
                    {
                        loadFactoryPatch (processor, selected);
                    }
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
                auto stages = std::make_unique<juce::TabbedComponent> (juce::TabbedButtonBar::TabsAtTop);
                stages->setTabBarDepth (27);
                for (const auto group : { G::distortion, G::distLow, G::distMid, G::distHigh, G::distGlobal,
                                          G::distPre, G::distPost, G::distSub })
                    stages->addTab (group == G::distortion ? "Overview" : groupName (group),
                                    juce::Colour (0xff303337), new ScrollControls (processor.parameterState(), group), true);
                tabs.addTab ("Distortion", juce::Colour (0xff303337), stages.release(), true);
                tabs.addTab ("Loudness", juce::Colour (0xff303337), new LoudnessControls (processor.parameterState(), display), true);
                tabs.addTab ("Kick & Bass", juce::Colour (0xff303337), new KickBassControls (processor), true);
                tabs.addTab ("Modulation", juce::Colour (0xff303337), makeModulationEditor (processor), true);
                tabs.addTab ("Smart Macros", juce::Colour (0xff303337), makeSmartMacroEditor (processor), true);
                tabs.onTabChanged = [this] (bool kickPage)
                {
                    display.setVisible (! kickPage);
                    resized();
                };

                setResizable (true, true);
                setResizeLimits (850, 495, 1380, 760);
                setSize (970, 580);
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
                if (display.isVisible())
                    display.setBounds (bounds.removeFromTop (130));
                tabs.setBounds (bounds);
            }

        private:
            PluginProcessor& processor;
            juce::ComboBox factory;
            ParameterRow master;
            SynthDisplay display;
            EditorTabs tabs;
        };
    }

    juce::AudioProcessorEditor* makeDevelopmentEditor (PluginProcessor& processor)
    {
        return new DevelopmentEditor (processor);
    }
}

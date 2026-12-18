#include "EditorHelp.h"
#include "KickBassDisplay.h"

namespace reverseghast
{
    namespace
    {
        using P = Param;
        constexpr std::array xParams { P::kPoint1X, P::kPoint2X, P::kPoint3X, P::kPoint4X };
        constexpr std::array yParams { P::kPoint1Y, P::kPoint2Y, P::kPoint3Y, P::kPoint4Y };
        const auto kickColour = juce::Colour (0xfff4ad70);
        const auto bassColour = juce::Colour (0xff7dd8ec);
        const auto duckColour = juce::Colour (0xffc7a6ff);

        juce::RangedAudioParameter& parameter (PluginProcessor& processor, Param p)
        {
            return *processor.parameterState().getParameter (specFor (p).id);
        }

        void change (PluginProcessor& processor, Param p, float value)
        {
            auto& target = parameter (processor, p);
            target.beginChangeGesture();
            target.setValueNotifyingHost (target.convertTo0to1 (value));
            target.endChangeGesture();
        }

        void panel (juce::Graphics& g, juce::Rectangle<int> r)
        {
            g.setColour (juce::Colour (0xff191c20));
            g.fillRoundedRectangle (r.toFloat(), 4);
        }
    }

    DuckCurveEditor::DuckCurveEditor (PluginProcessor& owner) : processor (owner), reader (owner.parameterState())
    {
        ui::describe (*this, "Custom recovery curve", "Drag the four points to move when and how much bass returns. Set Recovery Curve to Custom to hear the result.");
        startTimerHz (16);
    }

    DuckCurveEditor::~DuckCurveEditor()
    {
        if (selected >= 0)
        {
            parameter (processor, xParams[static_cast<size_t> (selected)]).endChangeGesture();
            parameter (processor, yParams[static_cast<size_t> (selected)]).endChangeGesture();
        }
    }

    juce::Rectangle<float> DuckCurveEditor::plot() const
    {
        auto bounds = getLocalBounds().reduced (13);
        bounds.removeFromTop (23);
        bounds.removeFromBottom (18);
        return bounds.toFloat();
    }

    void DuckCurveEditor::paint (juce::Graphics& g)
    {
        panel (g, getLocalBounds().reduced (4));
        g.setColour (juce::Colours::white);
        g.drawText ("Recovery gain", getLocalBounds().reduced (13, 5).removeFromTop (20), juce::Justification::centredLeft);
        g.drawText ("Kick hold", getLocalBounds().reduced (13, 4).removeFromBottom (16), juce::Justification::centredLeft);
        g.drawText ("End of recovery", getLocalBounds().reduced (13, 4).removeFromBottom (16), juce::Justification::centredRight);
        const auto area = plot();
        if (area.isEmpty())
            return;
        const auto shape = reader.kickSettings().shape;
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawRect (area, 1);
        juce::Path curve;
        for (int i = 0; i <= 160; ++i)
        {
            const auto time = static_cast<float> (i) / 160.0f;
            const auto gain = dsp::duckProgress (shape.curve, time, shape.custom);
            const auto point = juce::Point<float> { area.getX() + area.getWidth() * time, area.getBottom() - area.getHeight() * gain };
            if (i == 0) curve.startNewSubPath (point);
            else curve.lineTo (point);
        }
        g.setColour (duckColour);
        g.strokePath (curve, juce::PathStrokeType (2.0f));
        g.setColour (duckColour.withAlpha (shape.curve == dsp::DuckCurve::custom ? 1.0f : 0.4f));
        for (size_t i = 0; i < shape.custom.time.size(); ++i)
        {
            const auto x = area.getX() + area.getWidth() * shape.custom.time[i];
            const auto y = area.getBottom() - area.getHeight() * shape.custom.level[i];
            g.fillEllipse (x - 4, y - 4, 8, 8);
        }
    }

    void DuckCurveEditor::mouseDown (const juce::MouseEvent& event)
    {
        const auto bounds = plot();
        const auto shape = reader.kickSettings().shape;
        auto nearest = 15.0f;
        for (size_t i = 0; i < shape.custom.time.size(); ++i)
        {
            const juce::Point<float> handle { bounds.getX() + bounds.getWidth() * shape.custom.time[i],
                                             bounds.getBottom() - bounds.getHeight() * shape.custom.level[i] };
            const auto distance = event.position.getDistanceFrom (handle);
            if (distance < nearest)
            {
                nearest = distance;
                selected = static_cast<int> (i);
            }
        }
        if (selected >= 0)
        {
            change (processor, P::kCurve, static_cast<float> (dsp::DuckCurve::custom));
            parameter (processor, xParams[static_cast<size_t> (selected)]).beginChangeGesture();
            parameter (processor, yParams[static_cast<size_t> (selected)]).beginChangeGesture();
        }
    }

    void DuckCurveEditor::mouseDrag (const juce::MouseEvent& event)
    {
        const auto bounds = plot();
        if (selected < 0 || bounds.isEmpty())
            return;
        const auto shape = reader.kickSettings().shape.custom;
        const auto i = static_cast<size_t> (selected);
        const auto min = i == 0 ? 1.0f : 100.0f * shape.time[i - 1] + 1.0f;
        const auto max = i + 1 == shape.time.size() ? 99.0f : 100.0f * shape.time[i + 1] - 1.0f;
        auto& x = parameter (processor, xParams[i]);
        auto& y = parameter (processor, yParams[i]);
        x.setValueNotifyingHost (x.convertTo0to1 (std::clamp (100.0f * (event.position.x - bounds.getX()) / bounds.getWidth(),
                                                           min, std::max (min, max))));
        y.setValueNotifyingHost (y.convertTo0to1 (std::clamp (100.0f * (bounds.getBottom() - event.position.y) / bounds.getHeight(),
                                                           0.0f, 100.0f)));
        repaint();
    }

    void DuckCurveEditor::mouseUp (const juce::MouseEvent&)
    {
        if (selected >= 0)
        {
            parameter (processor, xParams[static_cast<size_t> (selected)]).endChangeGesture();
            parameter (processor, yParams[static_cast<size_t> (selected)]).endChangeGesture();
            selected = -1;
        }
    }

    void DuckCurveEditor::timerCallback()
    {
        if (isShowing()) repaint();
    }

    KickBassDisplay::KickBassDisplay (PluginProcessor& owner) : processor (owner), reader (owner.parameterState())
    {
        monitoring.addItemList ({ "Kick & bass", "Kick only", "Bass only", "Combined", "Imported sample" }, 1);
        monitoring.setSelectedId (1, juce::dontSendNotification);
        ui::describe (*this, "Kick and bass analysis", "Compare kick and bass waveforms, spectral overlap and ducking levels. Enable Analysis for live readings.");
        ui::describe (monitoring, "Waveform monitor", "Choose which waveform the plot draws. Combined shows how kick and bass sum. Imported Sample shows the selected sample.");
        ui::describe (import, "Import kick", "Load a WAV or AIFF for kick preview. The patch stores a reference to the source file.");
        ui::describe (clear, "Clear imported sample", "Remove the preview sample reference. Synthesized preview remains available.");
        ui::describe (audition, "Audition kick", "Trigger the preview once using its selected routing, kick type and level.");
        ui::describe (capture, "Measure phase", "Enable analysis and capture a kick and bass overlap to estimate their phase relationship.");
        ui::describe (apply, "Apply phase suggestion", "Apply the proposed bass delay and polarity from the last valid capture. Measure again after changing either setting.");
        monitoring.onChange = [this] { repaint(); };
        import.onClick = [this] { chooseSample(); };
        clear.onClick = [this] { processor.kickBass().samples().load ({}); };
        audition.onClick = [this] { processor.kickBass().audition(); };
        capture.onClick = [this]
        {
            change (processor, P::kMonitor, 1.0f);
            processor.kickBass().analysis().capture();
        };
        apply.onClick = [this] { applySuggestion(); };
        addAndMakeVisible (monitoring);
        for (auto* button : { &import, &clear, &audition, &capture, &apply })
            addAndMakeVisible (*button);
        timerCallback();
        startTimerHz (20);
    }

    void KickBassDisplay::resized()
    {
        auto strip = getLocalBounds().removeFromTop (27).reduced (3);
        monitoring.setBounds (strip.removeFromLeft (122));
        import.setBounds (strip.removeFromLeft (88).reduced (2, 0));
        clear.setBounds (strip.removeFromLeft (46).reduced (2, 0));
        audition.setBounds (strip.removeFromLeft (67).reduced (2, 0));
        apply.setBounds (strip.removeFromRight (110).reduced (2, 0));
        capture.setBounds (strip.removeFromRight (108).reduced (2, 0));
    }

    void KickBassDisplay::chooseSample()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import a kick sample", juce::File(), "*.wav;*.wave;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<KickBassDisplay> (this)] (const juce::FileChooser& result)
            {
                const auto file = result.getResult();
                if (safe != nullptr && file != juce::File())
                {
                    safe->processor.kickBass().samples().load (file.getFullPathName());
                    change (safe->processor, P::kSound, 1.0f);
                    safe->monitoring.setSelectedId (5);
                }
            });
    }

    void KickBassDisplay::applySuggestion()
    {
        if (! analysis.hasSuggestion)
            return;
        if (analysis.suggestInvert)
            change (processor, P::kPolarity, analysis.captureInverted ? 0.0f : 1.0f);
        change (processor, P::kTimeOffset, analysis.suggestedMs);
    }

    void KickBassDisplay::timerCallback()
    {
        if (! isShowing())
            return;
        analysis = processor.kickBass().analysis().view();
        sample = processor.kickBass().samples().view();
        levels = processor.kickBass().levels();
        const auto settings = reader.kickSettings();
        audition.setEnabled (settings.preview.route != dsp::PreviewRoute::off
                          && (! settings.preview.useSample || sample.status == dsp::KickSampleStore::Status::ready));
        clear.setEnabled (sample.path.isNotEmpty());
        apply.setEnabled (analysis.hasSuggestion && analysis.captureInverted == settings.phase.inverted
                          && std::abs (analysis.captureDelay - settings.phase.delay) < 0.01f);
        repaint();
    }

    void KickBassDisplay::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().reduced (3, 0);
        bounds.removeFromTop (27);
        auto first = bounds.removeFromBottom (18);
        auto second = bounds.removeFromBottom (18);
        auto third = bounds.removeFromBottom (17);
        const auto graphicsBounds = bounds.reduced (0, 3);
        waveform (g, graphicsBounds.withTrimmedRight (graphicsBounds.getWidth() / 2 + 3));
        spectrum (g, graphicsBounds.withTrimmedLeft (graphicsBounds.getWidth() / 2 + 3));
        const auto db = [] (float x) { return juce::String (dsp::levelDb (x), 1); };
        const auto reduction = [] (float x) { return juce::String (x, 1); };
        const auto hz = [] (float x) { return x > 0 ? juce::String (x, 1) + " Hz" : juce::String ("—"); };
        g.setColour (juce::Colours::white);
        g.setFont (13);
        g.drawText ("Sidechain peak " + db (levels.sidePeak) + " / RMS " + db (levels.sideRms) + " dBFS"
                    + "   |   Duck " + reduction (levels.appliedDb) + " dB   Fixed " + reduction (levels.fixedDb)
                    + "   Adaptive " + reduction (levels.adaptiveDb) + "   Spectral " + reduction (levels.spectralDb)
                    + "   |   Low / Mid / High " + reduction (levels.bands[0]) + " / " + reduction (levels.bands[1])
                    + " / " + reduction (levels.bands[2]) + " dB", first, juce::Justification::centredLeft);
        g.drawText ("Kick " + hz (analysis.kickFundamental) + "   Bass MIDI " + hz (analysis.bassFundamental)
                    + "   |   Low-band kick / bass " + db (analysis.lowKickRms) + " / " + db (analysis.lowBassRms)
                    + " dBFS   |   Correlation " + juce::String (analysis.correlation, 2), second, juce::Justification::centredLeft);
        juce::String status;
        if (sample.status == dsp::KickSampleStore::Status::loading)
            status = "Loading kick sample";
        else if (sample.status == dsp::KickSampleStore::Status::unavailable)
            status = "Unavailable sample  " + (juce::File::isAbsolutePath (sample.path)
                ? juce::File (sample.path).getFileName() : sample.path);
        else if (sample.status == dsp::KickSampleStore::Status::ready)
            status = juce::File (sample.path).getFileName();
        if (analysis.capturing)
            status << "   Waiting for a kick and overlapping bass";
        else if (analysis.hasSuggestion)
            status << "   Suggested delay " << juce::String (analysis.suggestedMs, 2) << " ms"
                   << (analysis.suggestInvert ? " + flip polarity" : "")
                   << "   Correlation " << juce::String (analysis.captureCorrelation, 2)
                   << " → " << juce::String (analysis.suggestedCorrelation, 2);
        else if (analysis.captured)
            status << "   No stronger correlation within the measured delay range";
        g.drawFittedText (status.trim(), third, juce::Justification::centredLeft, 1);
    }

    void KickBassDisplay::waveform (juce::Graphics& g, juce::Rectangle<int> bounds)
    {
        panel (g, bounds);
        auto chart = bounds.reduced (6);
        const auto mode = monitoring.getSelectedId();
        auto title = chart.removeFromTop (16);
        g.setColour (juce::Colours::white);
        g.setFont (13);
        g.drawText (mode == 5 ? "Imported waveform" : "Waveforms  •  Kick / Bass / Envelopes", title, juce::Justification::centredLeft);
        if (chart.isEmpty())
            return;
        const auto area = chart.toFloat();
        const auto wavePath = [&] (auto value, juce::Colour colour, bool envelope = false)
        {
            juce::Path path;
            for (size_t i = 0; i < analysis.waveform.size(); ++i)
            {
                const auto& f = analysis.waveform[i];
                const auto x = area.getX() + area.getWidth() * static_cast<float> (i) / static_cast<float> (analysis.waveform.size() - 1);
                const auto y = envelope ? area.getBottom() - area.getHeight() * value (f)
                             : area.getCentreY() - 0.5f * area.getHeight() * std::clamp (value (f), -1.0f, 1.0f);
                if (i == 0) path.startNewSubPath (x, y);
                else path.lineTo (x, y);
            }
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (1.25f));
        };
        if (mode == 5)
        {
            const auto preview = reader.kickSettings().preview;
            for (size_t i = 0; i < sample.waveform.size(); ++i)
            {
                const auto x = static_cast<float> (i) / static_cast<float> (sample.waveform.size() - 1);
                g.setColour (kickColour.withAlpha (x >= preview.start && x <= preview.end ? 1.0f : 0.3f));
                const auto y = [&] (float value) { return area.getCentreY() - 0.5f * area.getHeight() * std::clamp (value, -1.0f, 1.0f); };
                g.drawVerticalLine (juce::roundToInt (area.getX() + area.getWidth() * x),
                                    y (sample.waveform[i][1]), y (sample.waveform[i][0]));
            }
            return;
        }
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        for (size_t i = 0; i < analysis.waveform.size(); ++i)
            if (analysis.waveform[i].trigger)
                g.drawVerticalLine (juce::roundToInt (area.getX() + area.getWidth() * static_cast<float> (i)
                    / static_cast<float> (analysis.waveform.size() - 1)), area.getY(), area.getBottom());
        if (mode == 1 || mode == 2) wavePath ([] (const auto& f) { return f.kick; }, kickColour);
        if (mode == 1 || mode == 3) wavePath ([] (const auto& f) { return f.bass; }, bassColour);
        if (mode == 4) wavePath ([] (const auto& f) { return f.combined; }, juce::Colours::white);
        if (mode == 1 || mode == 3)
        {
            wavePath ([] (const auto& f) { return f.reverse; }, bassColour.withAlpha (0.45f), true);
            wavePath ([] (const auto& f) { return 1.0f - f.duck; }, duckColour.withAlpha (0.85f), true);
        }
    }

    void KickBassDisplay::spectrum (juce::Graphics& g, juce::Rectangle<int> bounds)
    {
        panel (g, bounds);
        auto area = bounds.reduced (6);
        g.setColour (juce::Colours::white);
        g.setFont (13);
        g.drawText ("Spectrum overlap  •  25 Hz to 8 kHz", area.removeFromTop (16), juce::Justification::centredLeft);
        if (area.isEmpty() || analysis.binHz <= 0.0f)
            return;
        juce::Path kick, bass;
        bool first = true;
        for (size_t i = 1; i < analysis.overlap.size(); ++i)
        {
            const auto hz = static_cast<float> (i) * analysis.binHz;
            if (hz < 25.0f || hz > 8000.0f)
                continue;
            const auto x = static_cast<float> (area.getX()) + static_cast<float> (area.getWidth()) * std::log (hz / 25.0f) / std::log (320.0f);
            const auto y = [&] (float db) { return static_cast<float> (area.getBottom()) - static_cast<float> (area.getHeight())
                                                   * std::clamp ((db + 60.0f) / 60.0f, 0.0f, 1.0f); };
            g.setColour (duckColour.withAlpha (0.66f * analysis.overlap[i]));
            g.fillRect (x - 1.0f, y (std::min (analysis.kickDb[i], analysis.bassDb[i])),
                        3.0f, static_cast<float> (area.getBottom()) - y (std::min (analysis.kickDb[i], analysis.bassDb[i])));
            if (first)
            {
                kick.startNewSubPath (x, y (analysis.kickDb[i]));
                bass.startNewSubPath (x, y (analysis.bassDb[i]));
                first = false;
            }
            else
            {
                kick.lineTo (x, y (analysis.kickDb[i]));
                bass.lineTo (x, y (analysis.bassDb[i]));
            }
        }
        g.setColour (kickColour);
        g.strokePath (kick, juce::PathStrokeType (1.2f));
        g.setColour (bassColour);
        g.strokePath (bass, juce::PathStrokeType (1.2f));
    }
}

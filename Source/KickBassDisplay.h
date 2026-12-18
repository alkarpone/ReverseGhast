#pragma once

#include "PluginProcessor.h"

namespace reverseghast
{
    class DuckCurveEditor final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        explicit DuckCurveEditor (PluginProcessor&);
        ~DuckCurveEditor() override;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        void timerCallback() override;
        juce::Rectangle<float> plot() const;
        PluginProcessor& processor;
        ParameterReader reader;
        int selected = -1;
    };

    class KickBassDisplay final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        explicit KickBassDisplay (PluginProcessor&);
        void resized() override;
        void paint (juce::Graphics&) override;
    private:
        void timerCallback() override;
        void waveform (juce::Graphics&, juce::Rectangle<int>);
        void spectrum (juce::Graphics&, juce::Rectangle<int>);
        void chooseSample();
        void applySuggestion();
        PluginProcessor& processor;
        ParameterReader reader;
        juce::TextButton import { "Import kick" }, clear { "Clear" }, audition { "Audition" };
        juce::TextButton capture { "Measure phase" }, apply { "Apply suggestion" };
        juce::ComboBox monitoring;
        std::unique_ptr<juce::FileChooser> chooser;
        dsp::KickAnalysisView analysis;
        dsp::KickSampleStore::View sample;
        dsp::KickLevels levels;
    };
}

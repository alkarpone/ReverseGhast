#pragma once

#include <juce_dsp/juce_dsp.h>

namespace reverseghast::dsp
{
    /** Final sample-peak soft clipper. All storage is fixed; controls are smoothed. */
    class ClipperProcessor
    {
    public:
        struct Settings
        {
            bool enabled = false;
            float inputDb = 0.0f, outputDb = 0.0f, mixPercent = 100.0f, thresholdDb = 0.0f;
        };

        static double softClip (double sample, double ceiling, double kneeFraction = 0.5) noexcept;
        void prepare (const juce::dsp::ProcessSpec&);
        void reset() noexcept;
        void setParameters (const Settings&) noexcept;
        void process (juce::AudioBuffer<float>&) noexcept;

    private:
        Settings settings;
        juce::SmoothedValue<float> inputGain, outputGain, wetMix, threshold, enabledMix;
    };
}

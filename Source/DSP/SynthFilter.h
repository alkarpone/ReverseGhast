#pragma once

#include "SynthTypes.h"
#include <juce_dsp/juce_dsp.h>
#include <array>

namespace reverseghast::dsp
{
    class SynthFilter
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const FilterSettings&) noexcept;
        Stereo next (Stereo input, float midiPitch, float envelope) noexcept;

    private:
        std::array<juce::dsp::StateVariableTPTFilter<float>, 3> filters;
        std::array<juce::SmoothedValue<float>, 4> weights;
        juce::SmoothedValue<float> cutoffOctaves, resonance, keyTracking, envelopeOctaves;
        float maxCutoff = 20000.0f, lastCutoff = 0.0f, lastResonance = 0.0f;
        bool configured = false;
    };
}

#pragma once

#include "SynthTypes.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace reverseghast::dsp
{
    using Ramp = juce::SmoothedValue<float>;

    inline float amplitude (float db) noexcept { return juce::Decibels::decibelsToGain (db); }
    inline float levelDb (float gain) noexcept { return juce::Decibels::gainToDecibels (gain, -120.0f); }
    inline float mix (float dry, float wet, float weight) noexcept { return dry + weight * (wet - dry); }
    inline Stereo mix (Stereo dry, Stereo wet, float weight) noexcept
    {
        return { mix (dry.left, wet.left, weight), mix (dry.right, wet.right, weight) };
    }
    inline void set (Ramp& ramp, float value, bool fresh) noexcept
    {
        if (fresh) ramp.setCurrentAndTargetValue (value);
        else ramp.setTargetValue (value);
    }
    inline bool active (const Ramp& ramp) noexcept
    {
        return ramp.getTargetValue() != 0.0f || ramp.getCurrentValue() != 0.0f;
    }
    inline float coefficient (double rate, float ms) noexcept
    {
        return static_cast<float> (-std::expm1 (-1000.0 / (rate * std::max (ms, 0.01f))));
    }

    struct Follower
    {
        float value = 0.0f;
        float next (float input, float attack, float release) noexcept
        {
            value += (input > value ? attack : release) * (input - value);
            return value;
        }
    };
}

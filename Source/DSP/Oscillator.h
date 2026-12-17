#pragma once

#include "SynthTypes.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cstdint>

namespace reverseghast::dsp
{
    class Oscillator
    {
    public:
        static constexpr int maxVoices = 7;
        explicit Oscillator (std::uint32_t noiseSeed) noexcept : seed (noiseSeed) {}

        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const OscillatorSettings&) noexcept;
        void retrigger (bool overlapping) noexcept;
        Stereo next (float midiPitch, const OscillatorModulation& = {}) noexcept;

    private:
        using Ramp = juce::SmoothedValue<float>;
        struct Lane
        {
            double phase = 0.0;
            std::uint32_t noise = 1;
            Ramp weight, position;
        };

        void resetLanes() noexcept;
        static float render (Wave, Lane&, float phase, float increment, float width) noexcept;

        std::array<Lane, maxVoices> lanes;
        std::array<Ramp, static_cast<size_t> (Wave::count)> waveWeights;
        Ramp level, tuning, phaseOffset, width, detune, spread;
        OscillatorSettings settings;
        double rate = 44100.0;
        bool configured = false;
        const std::uint32_t seed;
    };
}

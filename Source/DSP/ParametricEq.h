#pragma once

#include "LoudnessSettings.h"
#include "ProcessingControls.h"

namespace reverseghast::dsp
{
    bool supportsDynamicGain (ToneFilter) noexcept;
    double eqBandResponse (const EqBandSettings&, double frequency, double rate, float dynamicDb = 0.0f) noexcept;

    class ParametricEq
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const EqSettings&) noexcept;
        Stereo next (Stereo) noexcept;
        const std::array<float, 8>& gainChanges() const noexcept { return changes; }

    private:
        struct Topology
        {
            ToneFilter type = ToneFilter::peak;
            EqChannel channel = EqChannel::stereo;
            int sections = 1;
            bool operator== (const Topology& other) const noexcept
            {
                return type == other.type && channel == other.channel && sections == other.sections;
            }
        };

        struct Filter
        {
            Topology layout;
            std::array<float, 3> previousDesign {};
            std::array<BiquadCoefficients, 4> coefficients;
            std::array<std::array<BiquadHistory, 2>, 4> histories;
            void design (double rate, float hz, float q, float gain) noexcept;
            Stereo next (Stereo) noexcept;
        };

        struct Band
        {
            void prepare (double) noexcept;
            void reset() noexcept;
            void configure (const EqBandSettings&, bool globallyEnabled) noexcept;
            Stereo next (Stereo) noexcept;

            EqBandSettings settings;
            Filter current, previous;
            Topology wanted;
            BiquadCoefficients detector;
            std::array<float, 2> previousDetector {};
            std::array<BiquadHistory, 2> detectionHistory;
            Follower peak, energy;
            Ramp frequency, gain, q, detectorHz, bandwidth, wet, transition;
            double rate = 48000.0;
            float dynamicDb = 0.0f, targetDb = 0.0f;
            float attack = 1.0f, release = 1.0f, peakRelease = 1.0f, rmsTime = 1.0f;
            bool fresh = true, wasActive = false;
            int step = 0;
        };
        std::array<Band, 8> bands;
        std::array<float, 8> changes {};
    };
}

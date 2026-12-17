#pragma once

#include "LoudnessSettings.h"
#include "ProcessingControls.h"
#include "SpectrumAnalysis.h"
#include <juce_core/juce_core.h>

namespace reverseghast::dsp
{
    class ResonanceSuppressor
    {
    public:
        struct Peak { float hz = 1000.0f, db = 0.0f, q = 3.0f; };
        using Peaks = std::array<Peak, 3>;
        using Spectrum = std::array<float, SpectrumAnalysis::numBins>;

        // Each candidate must persist across frames before it becomes audible.
        class Tracker
        {
        public:
            Peaks update (const Spectrum&, double rate, float pitchLow, float pitchHigh, const ResonanceSettings&) noexcept;
        private:
            Peaks stable;
            std::array<int, 3> age {};
        };

        ResonanceSuppressor();
        ~ResonanceSuppressor();
        void prepare (double);
        void reset() noexcept;
        void configure (const ResonanceSettings&) noexcept;
        Stereo next (Stereo, float fundamental) noexcept;
        float reduction() const noexcept { return reductionDb; }

    private:
        class Worker;
        std::unique_ptr<Worker> worker;
        struct Bell
        {
            Peak target;
            float hz = 1000.0f, db = 0.0f;
            BiquadCoefficients filter;
            std::array<BiquadHistory, 2> history;
        };
        std::array<Bell, 3> bells;
        ResonanceSettings settings;
        Ramp wet;
        double rate = 48000.0;
        float attack = 1.0f, release = 1.0f, reductionDb = 0.0f;
        int control = 0, samplesSinceResult = 0;
        bool fresh = true, wasActive = false;
    };
}

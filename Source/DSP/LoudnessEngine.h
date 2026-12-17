#pragma once

#include "LoudnessDynamics.h"
#include "LoudnessOutput.h"
#include "ParametricEq.h"
#include "ResonanceSuppressor.h"
#include "KickBassEngine.h"

namespace reverseghast::dsp
{
    struct LoudnessLevels
    {
        float inputPeak = 0.0f, outputPeak = 0.0f, rms = 0.0f, crest = 0.0f;
        float correlation = 0.0f, mid = 0.0f, side = 0.0f;
        float resonance = 0.0f, glue = 0.0f, clip = 0.0f, limiter = 0.0f, limiterInputPeak = 0.0f;
        std::array<float, 8> dynamicEq {};
        std::array<float, 3> compression {};
    };

    // The consumer gets a snapshot without touching DSP state.
    class LoudnessMeter
    {
    public:
        void publish (const LoudnessLevels&) noexcept;
        LoudnessLevels read() const noexcept;

    private:
        std::array<std::atomic<float>, 23> values {};
    };

    class LoudnessEngine
    {
    public:
        using TimingChunk = std::array<VoiceTiming, DistortionEngine::chunkSize>;
        void prepare (double, int upstreamLatency);
        void reset() noexcept;
        int latency() const noexcept;
        int preClipperLatency() const noexcept { return exciter.latency(); }
        void configure (const LoudnessSettings&) noexcept;
        void process (const DistortionEngine::StemBlock&, const TimingChunk&, int count, float* left, float* right,
                      KickBassEngine* = nullptr, const KickBassEngine::Chunk* = nullptr, StereoChunk* processedBass = nullptr) noexcept;
        LoudnessLevels levels() const noexcept;

    private:
        LoudnessSettings settings;
        ParametricEq equalizer;
        ResonanceSuppressor resonance;
        MultibandCompressor multiband;
        TransientShaper transient;
        GlueCompressor glue;
        HarmonicExciter exciter;
        StereoImager imager;
        AdvancedClipper clipper;
        PeakLimiter limiter;
        FixedDelay<VoiceTiming> timingDelay;
        FixedDelay<float> subThroughExciter;
        StereoChunk samples;
        LoudnessLevels telemetry;
        double l2 = 0.0, r2 = 0.0, lr = 0.0;
        double average = 1.0, peakDecay = 1.0;
    };
}

#pragma once

#include "DistortionEngine.h"
#include "LoudnessSettings.h"
#include "ProcessingControls.h"

namespace reverseghast::dsp
{
    template <class Sample>
    class FixedDelay
    {
    public:
        void prepare (int length) { line.resize (static_cast<size_t> (length)); reset(); }
        void reset() noexcept { std::fill (line.begin(), line.end(), Sample {}); index = 0; }
        Sample next (Sample input) noexcept
        {
            if (line.empty())
                return input;
            std::swap (input, line[index]);
            if (++index == line.size()) index = 0;
            return input;
        }
        // Call before next(). The oldest stored sample is at offset zero.
        Sample fromOldest (size_t offset) const noexcept
        {
            auto slot = index + offset;
            if (slot >= line.size()) slot -= line.size();
            return line[slot];
        }

    private:
        std::vector<Sample> line;
        size_t index = 0;
    };

    using StereoChunk = std::array<Stereo, DistortionEngine::chunkSize>;

    class OversampledStereo
    {
    public:
        explicit OversampledStereo (size_t stages)
            : oversampling (2, stages, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true) {}
        void prepare() { oversampling.initProcessing (DistortionEngine::chunkSize); }
        void reset() noexcept { oversampling.reset(); }
        int latency() const noexcept { return juce::roundToInt (oversampling.getLatencyInSamples()); }
        double factor() const noexcept { return static_cast<double> (oversampling.getOversamplingFactor()); }
        std::array<DistortionEngine::Samples, 2> data {};

        template <class Shape>
        void process (int count, Shape&& shape) noexcept
        {
            float* channels[] { data[0].data(), data[1].data() };
            juce::dsp::AudioBlock<float> destination (channels, 2, static_cast<size_t> (count));
            auto up = oversampling.processSamplesUp (destination);
            auto* l = up.getChannelPointer (0);
            auto* r = up.getChannelPointer (1);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                const auto x = shape (Stereo { l[i], r[i] });
                l[i] = x.left;
                r[i] = x.right;
            }
            oversampling.processSamplesDown (destination);
        }

    private:
        juce::dsp::Oversampling<float> oversampling;
    };

    class HarmonicExciter
    {
    public:
        void prepare (double);
        void reset() noexcept;
        int latency() const noexcept { return oversampled.latency(); }
        void process (StereoChunk&, int count, const ExciterSettings&) noexcept;

    private:
        static constexpr int filterInterval = 16;
        struct OutputFilters
        {
            int offset;
            BiquadCoefficients tone, protection;
        };
        std::array<OutputFilters, (DistortionEngine::chunkSize + filterInterval - 1) / filterInterval> outputChanges;
        OversampledStereo oversampled { 1 };
        FixedDelay<Stereo> dryDelay;
        StereoChunk dry;
        std::array<BiquadHistory, 2> bandHighHistory, bandLowHistory, toneHistory, protectionHistory;
        BiquadCoefficients bandHigh, bandLow, tone, protection;
        Ramp low, high, cutoff, drive, even, odd, amount, output, wet;
        double rate = 48000.0;
        std::array<float, 3> previousHz {};
        int control = 0;
        bool fresh = true, running = false;
    };

    class AdvancedClipper
    {
    public:
        static float transfer (float, const AdvancedClipSettings&) noexcept;
        void prepare (double);
        void reset() noexcept;
        int latency() const noexcept { return oversampled.latency(); }
        void process (StereoChunk&, int count, const AdvancedClipSettings&) noexcept;
        float activity() const noexcept { return clipActivity; }

    private:
        static float shape (float x, float threshold, float curve, float asymmetry, float soft) noexcept;
        OversampledStereo oversampled { 2 };
        FixedDelay<Stereo> dryDelay;
        StereoChunk dry;
        Ramp input, threshold, ceiling, curve, asymmetry, soft, mixAmount, output, enabled;
        Stereo previousIn, previousOut;
        float pole = 0.0f, clipActivity = 0.0f;
        bool fresh = true, running = false;
    };

    class PeakLimiter
    {
    public:
        void prepare (double);
        void reset() noexcept;
        void configure (const LimiterSettings&) noexcept;
        Stereo next (Stereo) noexcept;
        int latency() const noexcept { return delaySamples; }
        float reduction() const noexcept { return reductionDb; }

    private:
        struct Channel { float gain = 1.0f, held = 1.0f; int hold = 0; };
        std::array<Channel, 2> channels;
        FixedDelay<Stereo> delay;
        Ramp input, ceiling, link, lookahead, wet;
        double rate = 48000.0;
        int delaySamples = 0;
        float release = 1.0f, reductionDb = 0.0f;
        bool fresh = true, running = false;
    };
}

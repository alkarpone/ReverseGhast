#pragma once

#include "SynthTypes.h"
#include "FilterPrimitives.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include <vector>

namespace reverseghast::dsp
{
    enum class Algorithm
    {
        soft, hard, tube, tape, diode, asymmetric, foldback, wavefold,
        sine, polynomial, crush, reduce, count
    };

    constexpr bool hasBias (Algorithm algorithm) noexcept
    {
        return algorithm != Algorithm::crush && algorithm != Algorithm::reduce;
    }

    struct DistortionStageSettings
    {
        Algorithm algorithm = Algorithm::soft;
        float drive = 0.0f, shape = 0.5f, bias = 0.0f, mix = 1.0f, output = 0.0f;
        bool bypass = true;
    };

    struct DistortionBandSettings
    {
        std::array<DistortionStageSettings, 2> stages {};
        float input = 0.0f, output = 0.0f;
        bool solo = false, mute = false, bypass = false;
    };

    struct ToneSettings
    {
        ToneFilter type = ToneFilter::peak;
        float frequency = 1000.0f, gain = 0.0f, q = 0.7071f;
        bool enabled = false;
    };

    enum class SubProtectionMode { off, protect, rebuild };

    struct DistortionSettings
    {
        std::array<DistortionBandSettings, 3> bands {};
        std::array<ToneSettings, 5> pre {};
        std::array<ToneSettings, 3> post {};
        DistortionStageSettings global;
        float lowHz = 120.0f, highHz = 2000.0f;
        float subHz = 100.0f, subLevel = 0.0f, subSaturation = 0.0f, overlap = 0.35f, subPresence = 1.0f;
        float trim = 0.0f, strength = 0.75f, speedMs = 800.0f, maxCompensation = 6.0f;
        int oversampling = 0;
        SubProtectionMode subMode = SubProtectionMode::off;
        bool bypass = true, preEnvelope = false, autoGain = false;
    };

    // The sample-rate reducer uses the stateless drive/clip curve in previews.
    float distortionTransfer (Algorithm, float input, float driveGain, float shape, float bias) noexcept;

    struct DistortionLevels
    {
        float input = 0.0f;
        std::array<float, 3> band {};
        float compensationDb = 0.0f;
    };

    class DistortionEngine
    {
    public:
        static constexpr int chunkSize = 128;
        enum Input { preLeft, preRight, postLeft, postRight, sub, envelope, subEnvelope, numInputs };

        DistortionEngine();
        ~DistortionEngine();
        void prepare (double sampleRate);
        void reset() noexcept;
        int latency() const noexcept { return latencySamples; }
        double sampleRate() const noexcept { return rate; }

        using Inputs = std::array<std::array<float, chunkSize>, numInputs>;
        using Samples = std::array<float, chunkSize>;
        struct Stems { Stereo main; float sub = 0.0f; };
        using StemBlock = std::array<Stems, chunkSize>;
        static float peakSafety (float) noexcept;
        // Main is stereo internally even for a mono host. Master gain follows the transport delay.
        void process (const Inputs&, const Samples& master, int count,
                      float* left, float* right, const DistortionSettings&, DistortionLevels&, StemBlock* stems = nullptr) noexcept;

    private:
        class Lane;
        std::array<std::unique_ptr<Lane>, 4> lanes;
        StemBlock primary {}, secondary {};
        std::vector<std::array<float, 4>> dryDelay;
        juce::SmoothedValue<float> wet, laneBlend;
        int latencySamples = 0, dryIndex = 0, active = -1, pending = -1, warmup = 0;
        double rate = 48000.0;
        bool initial = true;
    };
}

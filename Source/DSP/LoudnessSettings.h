#pragma once

#include "FilterPrimitives.h"
#include "SynthTypes.h"
#include <array>

namespace reverseghast::dsp
{
    enum class EqChannel { stereo, mid, side, left, right };
    enum class Detection { peak, rms };
    enum class Direction { downward, upward };

    struct DynamicEqSettings
    {
        bool enabled = false;
        float threshold = -24.0f, range = 6.0f, ratio = 2.0f;
        float attack = 18.0f, release = 140.0f, detectorHz = 1000.0f, bandwidth = 1.0f;
        Direction direction = Direction::downward;
        Detection detection = Detection::rms;
    };

    struct EqBandSettings
    {
        bool enabled = false;
        ToneFilter type = ToneFilter::peak;
        EqChannel channel = EqChannel::stereo;
        float hz = 1000.0f, gain = 0.0f, q = 0.7071f;
        int slope = 0;
        DynamicEqSettings dynamics;
    };

    struct EqSettings
    {
        bool bypass = true;
        std::array<EqBandSettings, 8> bands;
    };

    enum class ResonanceMode { smooth, balanced, surgical };
    struct ResonanceSettings
    {
        bool bypass = true;
        float amount = 0.5f, sensitivity = 0.5f, low = 180.0f, high = 8500.0f;
        float maximum = 5.0f, attack = 85.0f, release = 330.0f, selectivity = 0.5f, mix = 1.0f;
        ResonanceMode mode = ResonanceMode::balanced;
    };

    struct CompressorSettings
    {
        float threshold = -18.0f, ratio = 2.0f, attack = 20.0f, release = 130.0f;
        float knee = 6.0f, makeup = 0.0f, mix = 1.0f;
        Detection detection = Detection::rms;
        Direction direction = Direction::downward;
        bool solo = false, mute = false, bypass = false, automatic = false;
    };

    struct MultibandSettings
    {
        bool bypass = true;
        float low = 150.0f, high = 2300.0f, link = 1.0f;
        std::array<CompressorSettings, 3> bands;
    };

    struct GlueSettings
    {
        bool bypass = true;
        float detectorHp = 100.0f, link = 1.0f;
        CompressorSettings compressor;
    };

    struct TransientSettings
    {
        bool bypass = true, reverse = false;
        float attack = 0.0f, sustain = 0.0f, sensitivity = 0.5f;
        float attackMs = 8.0f, sustainMs = 90.0f, output = 0.0f, mix = 1.0f;
    };

    enum class Harmonics { even, odd, mixed };
    struct ExciterSettings
    {
        bool bypass = true;
        float low = 350.0f, high = 5500.0f, drive = 9.0f, amount = 0.2f;
        float tone = 5500.0f, mix = 1.0f, output = 0.0f;
        Harmonics character = Harmonics::mixed;
    };

    struct ImagerSettings
    {
        bool bypass = true;
        float monoHz = 115.0f, low = 1.0f, mid = 1.0f, high = 1.0f;
        float balance = 0.0f, midSide = 0.0f, decorrelation = 0.0f, width = 1.0f;
    };

    enum class ClipMode { hard, soft, asymmetric };
    struct AdvancedClipSettings
    {
        bool bypass = true;
        ClipMode mode = ClipMode::soft;
        float curve = 0.5f, asymmetry = 0.25f, input = 0.0f, threshold = -2.0f;
        float ceiling = -1.0f, mix = 1.0f, output = 0.0f;
    };

    struct LimiterSettings
    {
        bool bypass = true;
        float input = 0.0f, ceiling = -1.0f, release = 90.0f, lookahead = 4.0f, link = 1.0f;
    };

    struct LoudnessSettings
    {
        EqSettings eq;
        ResonanceSettings resonance;
        MultibandSettings multiband;
        TransientSettings transient;
        GlueSettings glue;
        ExciterSettings exciter;
        ImagerSettings imager;
        AdvancedClipSettings clip;
        LimiterSettings limiter;
    };

    struct VoiceTiming
    {
        float motion = 0.0f, fundamental = 0.0f;
    };
}

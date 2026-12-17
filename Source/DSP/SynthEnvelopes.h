#pragma once

#include "SynthTypes.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace reverseghast::dsp
{
    class ReverseEnvelope
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const ReverseSettings&, double bpm) noexcept;
        void trigger() noexcept;
        void release() noexcept;
        float next() noexcept;
        float current() const noexcept { return value; }
        float motion() const noexcept;
        bool isIdle() const noexcept { return stage == Stage::idle; }

        static constexpr double minimumRampSeconds = 0.002;

    private:
        enum class Stage { idle, delay, rise, hold, fade, sustain, release };
        void enter (Stage) noexcept;
        bool advance (double step) noexcept;

        Stage stage = Stage::idle;
        Curve configuredCurve = Curve::exponential, activeCurve = Curve::exponential;
        juce::SmoothedValue<float> sustain;
        double rate = 44100.0, progress = 0.0;
        double delayStep = 0.0, riseStep = 0.0, holdStep = 0.0;
        double fadeStep = 0.0, releaseStep = 0.0;
        double pendingDelay = 0, pendingRise = 0, pendingHold = 0, pendingFade = 0, pendingRelease = 0;
        float value = 0.0f, releaseStart = 0.0f;
        bool configured = false;
    };

    class PitchEnvelope
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const PitchSettings&, double bpm) noexcept;
        void trigger() noexcept;
        float next() noexcept;

    private:
        enum class Stage { idle, delay, sweep };
        Stage stage = Stage::idle;
        Curve configuredCurve = Curve::exponential, activeCurve = Curve::exponential;
        double rate = 44100.0, progress = 0.0;
        double delayStep = 0.0, sweepStep = 0.0, onsetFraction = 0.0;
        double pendingDelay = 0, pendingSweep = 0;
    };
}

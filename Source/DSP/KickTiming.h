#pragma once

#include "KickSettings.h"
#include "ProcessingControls.h"
#include "FilterPrimitives.h"

namespace reverseghast::dsp
{
    struct KickClock
    {
        double bpm = 120, ppq = 0, loopStart = 0, loopEnd = 0;
        bool valid = false, playing = false, looping = false;
    };

    class RhythmGrid
    {
    public:
        void reset() noexcept { *this = {}; }
        bool begin (const KickClock&, int count, double rate, const KickSettings::Rhythm&) noexcept;
        bool next (int offset) noexcept;
    private:
        void schedule (int offset) noexcept;
        double subdivision = 0, groove = 0, swing = 0, step = 0, origin = 0;
        double expected = 0, loopStart = 0, loopEnd = 0;
        int nextOffset = 0, loopOffset = 0, count = 0;
        bool running = false, expectedValid = false;
    };

    class KickDetector
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const KickSettings::Detector&) noexcept;
        bool next (Stereo) noexcept;
        float tail() const noexcept { return tailFollower.value; }
    private:
        double rate = 48000;
        KickDetection mode = KickDetection::filtered;
        float high = 25, low = 220, threshold = 0, resetThreshold = 0;
        float fastAttack = 0, fastRelease = 0, slowAttack = 0, slowRelease = 0, tailRelease = 0;
        int elapsedQuiet = 0, refractory = 0, minimum = 0, quietSamples = 0;
        bool armed = true, designed = false;
        BiquadCoefficients hp, lp;
        std::array<BiquadHistory, 2> highPass, lowPass;
        Follower fast, slow, square, tailFollower;
    };

    class VolumeShaper
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void cancel() noexcept;
        void configure (const KickSettings::Shape&, double bpm) noexcept;
        float next (bool trigger) noexcept; // fractional reduction
    private:
        enum class Stage { idle, waiting, attack, hold, recovery, fade };
        void advance() noexcept;
        double rate = 48000;
        Stage stage = Stage::idle;
        KickSettings::Shape settings;
        BreakpointCurve curve;
        DuckCurve type = DuckCurve::linear;
        std::array<double, 6> lengths {}, pendingLengths {};
        double progress = 0;
        float current = 0, attackStart = 0, recoverEnd = 0, clickSlew = 0;
        Ramp depth;
        bool fresh = true;
    };

    class AdaptiveDuck
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const KickSettings::Adaptive&) noexcept;
        float next (bool trigger, float tail) noexcept;
    private:
        double rate = 48000;
        int age = 0, attack = 1, hold = 0, minimum = 0, maximum = 0, releaseAge = 0;
        int nextAttack = 1, nextHold = 0, nextMinimum = 0, nextMaximum = 0;
        float threshold = 0, speed = 0, value = 0;
        bool active = false, releasing = false, fresh = true;
        Ramp depth;
    };
}

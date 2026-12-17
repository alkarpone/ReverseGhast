#pragma once

#include "LoudnessSettings.h"
#include "ProcessingControls.h"
#include "ThreeBandCrossover.h"

namespace reverseghast::dsp
{
    class Compressor
    {
    public:
        static float gainCurve (float inputDb, float threshold, float ratio, float knee, Direction) noexcept;
        void prepare (double) noexcept;
        void reset() noexcept;
        void configure (const CompressorSettings&, float link, bool audible = true) noexcept;
        Stereo next (Stereo input, Stereo detector) noexcept;
        float reduction() const noexcept { return reductionDb; }

    private:
        std::array<Follower, 2> peaks, energy;
        std::array<Ramp, 2> gain;
        Ramp mixAmount, makeup, audibility, threshold, ratio, knee, link, rms, direction;
        double rate = 48000.0;
        float attack = 1.0f, release = 1.0f, peakRelease = 1.0f, rmsTime = 1.0f, reductionDb = 0.0f;
        std::array<float, 2> gainDb {}, desired {};
        bool fresh = true, wasActive = false;
        int control = 0;
    };

    class MultibandCompressor
    {
    public:
        void prepare (double);
        void reset() noexcept;
        void configure (const MultibandSettings&) noexcept;
        void process (Stereo&, float& protectedSub) noexcept;
        std::array<float, 3> reduction() const noexcept;

    private:
        ThreeBandCrossover crossover;
        std::array<Compressor, 3> bands;
        Ramp low, high, wet;
        std::array<float, 2> previousHz {};
        int control = 0;
        bool fresh = true, running = false;
    };

    class GlueCompressor
    {
    public:
        void prepare (double) noexcept;
        void reset() noexcept;
        void configure (const GlueSettings&) noexcept;
        Stereo next (Stereo) noexcept;
        float reduction() const noexcept { return compressor.reduction(); }

    private:
        Compressor compressor;
        BiquadCoefficients highPass;
        std::array<BiquadHistory, 2> history;
        Ramp cutoff, wet;
        double rate = 48000.0;
        float lastHz = 0.0f;
        int control = 0;
        bool fresh = true;
    };

    class TransientShaper
    {
    public:
        void prepare (double) noexcept;
        void reset() noexcept;
        void configure (const TransientSettings&) noexcept;
        Stereo next (Stereo, float reverseMotion) noexcept;

    private:
        Follower fast, slow, motion, gain;
        Ramp attack, sustain, sensitivity, output, wet, reverse;
        double rate = 48000.0;
        float attackTime = 1.0f, sustainTime = 1.0f, smoothing = 1.0f;
        bool fresh = true;
    };

    class StereoImager
    {
    public:
        void prepare (double) noexcept;
        void reset() noexcept;
        void configure (const ImagerSettings&) noexcept;
        Stereo next (Stereo) noexcept;

    private:
        Ramp monoHz, low, mid, high, balance, midSide, decorrelation, width, wet;
        BiquadCoefficients monoHighPass, lowSplit, highSplit, decorHighPass, allpass;
        BiquadHistory sideHp, sideLow, sideMidLow, decorHp, decorPhase;
        std::array<BiquadHistory, 2> balanceHp;
        double rate = 48000.0;
        float previousHz = 0.0f;
        int control = 0;
        bool fresh = true;
    };
}

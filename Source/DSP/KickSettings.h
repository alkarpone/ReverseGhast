#pragma once

#include "SynthTypes.h"
#include <array>

namespace reverseghast::dsp
{
    enum class KickTrigger { external, grid, midi, preview };
    enum class BassTiming { midi, kick, grid };
    enum class KickDetection { peak, rms, transient, filtered };
    enum class DuckCurve { linear, exponential, logarithmic, smooth, custom };
    enum class DuckRetrigger { restart, ignore, extend };
    enum class DuckTarget { combined, main, sub };
    enum class BandDetector { matching, broadband, trigger, external, preview };
    enum class PreviewRoute { off, audible, detector, both };
    enum class PreviewTrigger { grid, midi, manual };

    struct BreakpointCurve
    {
        static constexpr size_t interiorCount = 4;
        std::array<float, interiorCount> time { 0.18f, 0.38f, 0.65f, 0.85f };
        std::array<float, interiorCount> level { 0.06f, 0.25f, 0.68f, 0.93f };
        void constrain() noexcept;
        float at (float) const noexcept;
    };

    float duckProgress (DuckCurve, float, const BreakpointCurve& = {}) noexcept;

    struct KickSettings
    {
        struct Detector
        {
            KickDetection mode = KickDetection::filtered;
            float gainDb = 0, sensitivity = 0, threshold = -24, hp = 25, lp = 220;
            float hysteresis = 8, retrigger = 115, hold = 30;
        } detector;
        struct Rhythm
        {
            KickTrigger trigger = KickTrigger::external;
            BassTiming timing = BassTiming::midi;
            int division = 6, note = -1;
            float groove = 0, swing = 0;
        } rhythm;
        struct Shape
        {
            bool bypass = true, sync = false;
            float depth = 0.9f, offset = 0, attack = 4, hold = 35, recovery = 160, fade = 12, wet = 1;
            DuckCurve curve = DuckCurve::smooth;
            DuckRetrigger retrigger = DuckRetrigger::restart;
            DuckTarget target = DuckTarget::combined;
            float subDepth = 1;
            BreakpointCurve custom;
            bool latchTiming = false;
        } shape;
        struct Adaptive
        {
            bool enabled = false;
            float amount = 0.75f, minimum = 35, maximum = 320, threshold = -36;
            float speed = 75, attack = 4, hold = 25, maximumDb = 18, wet = 1;
            bool latchTiming = false;
        } adaptive;
        struct Band
        {
            float depth = 0, threshold = -33, attack = 4, hold = 24, release = 130;
            DuckCurve curve = DuckCurve::smooth;
            BandDetector source = BandDetector::matching;
            bool bypass = false;
        };
        struct Bands
        {
            bool bypass = true, lowOnly = false;
            float low = 120, high = 1800;
            std::array<Band, 3> band {};
        } bands;
        struct Spectrum
        {
            bool monitor = false, bypass = true;
            float amount = 0.5f, sensitivity = 0.55f, low = 35, high = 450;
            float maximumDb = 5, attack = 25, release = 140;
        } spectrum;
        struct Phase
        {
            bool inverted = false;
            float oscillator = 0, sub = 0, delay = 0, low = 25, high = 140, window = 85;
        } phase;
        struct Preview
        {
            PreviewRoute route = PreviewRoute::off;
            PreviewTrigger trigger = PreviewTrigger::grid;
            bool useSample = false;
            float startHz = 145, endHz = 48, pitchDecay = 32, ampDecay = 120, click = 0.28f, drive = 4, level = -16;
            float start = 0, end = 1, tune = 0, gain = 0, fadeIn = 2, fadeOut = 10;
        } preview;
    };
}

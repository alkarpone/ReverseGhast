#pragma once

#include "MotionTiming.h"

#include <algorithm>
#include <cmath>

namespace reverseghast::dsp
{
    enum class Wave { sine, triangle, saw, square, pulse, noise, count };
    enum class Curve { exponential, linear, logarithmic, smooth };
    enum class Priority { last, low, high };
    enum class GlideMode { off, legato, always };
    enum class FilterMode { lowPass, highPass, bandPass, bypass };

    struct Stereo
    {
        float left = 0.0f;
        float right = 0.0f;
    };

    struct OscillatorModulation
    {
        float level = 0, tuning = 0, phase = 0, width = 0, detune = 0, spread = 0;
    };

    struct VoiceModulation
    {
        OscillatorModulation a, b, sub;
        float masterGainDelta = 0;
    };

    struct OscillatorSettings
    {
        Wave wave = Wave::sine;
        float level = 0.0f;
        float tuning = 0.0f; // Semitones, including octave and fine tuning.
        float phase = 0.0f; // Turns.
        float pulseWidth = 0.5f;
        int voices = 1;
        float detune = 0.0f; // Semitones from centre to outer voice.
        float spread = 0.0f;
        bool phaseReset = true;
        bool resetOnRetrigger = true;
    };

    struct StageTime
    {
        float milliseconds = 0.0f;
        // Zero is Off. Other values follow MotionDivision in order.
        int division = 0;
        float syncedOffsetMs = 0.0f;

        double seconds (bool sync, double bpm) const noexcept
        {
            if (! sync)
                return milliseconds * 0.001;

            const auto nominal = division == 0 ? 0.0 : getDivisionInBeats (static_cast<MotionDivision> (division - 1))
                                                        * 60.0 / validTempo (bpm);
            return std::max (0.0, nominal + syncedOffsetMs * 0.001);
        }

        static double validTempo (double bpm) noexcept
        {
            return std::isfinite (bpm) && bpm >= 1.0 && bpm <= 1000.0 ? bpm : 120.0;
        }
    };

    struct ReverseSettings
    {
        StageTime delay, rise { 220.0f, 9 }, hold { 28.0f, 0 };
        StageTime fade { 90.0f, 13 }, release { 85.0f, 13 };
        float sustain = 0.10f;
        Curve curve = Curve::exponential;
        bool sync = false;
        bool restartOnOverlap = true, latchTiming = false;
    };

    struct PitchSettings
    {
        StageTime delay, duration { 120.0f, 12 };
        Curve curve = Curve::exponential;
        bool sync = false;
        float amount = 0.0f;
        float depthA = 1.0f, depthB = 1.0f, depthSub = 0.0f;
        bool latchTiming = false;
    };

    struct FilterSettings
    {
        FilterMode mode = FilterMode::lowPass;
        float cutoff = 2400.0f, resonance = 0.707f;
        float keyTracking = 0.0f, envelopeOctaves = 0.0f;
    };

    struct VoiceSettings
    {
        OscillatorSettings oscillatorA, oscillatorB, sub;
        ReverseSettings amplitude, subAmplitude;
        PitchSettings pitch;
        FilterSettings filter;
        Priority priority = Priority::last;
        GlideMode glideMode = GlideMode::legato;
        float glideMs = 0.0f, velocitySensitivity = 0.35f;
        bool legato = false;
        float outputGain = 0.5f;
    };

    inline float shapeCurve (Curve curve, float x) noexcept
    {
        switch (curve)
        {
            case Curve::exponential: return x * x * x;
            case Curve::logarithmic:
            {
                const auto remaining = 1.0f - x;
                return 1.0f - remaining * remaining * remaining;
            }
            case Curve::smooth: return x * x * (3.0f - 2.0f * x);
            case Curve::linear: return x;
        }
        return x;
    }

    inline float finiteSample (float x) noexcept
    {
        return std::isfinite (x) ? x : 0.0f;
    }
}

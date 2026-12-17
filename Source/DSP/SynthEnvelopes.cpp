#include "SynthEnvelopes.h"

namespace reverseghast::dsp
{
    namespace
    {
        // A stage ends after the rounded number of samples at a constant tempo.
        double stepFor (double seconds, double rate) noexcept
        {
            return 1.0 / std::max (1.0, std::round (seconds * rate));
        }
    }

    void ReverseEnvelope::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        sustain.reset (rate, 0.005);
        reset();
    }

    void ReverseEnvelope::reset() noexcept
    {
        enter (Stage::idle);
        value = releaseStart = 0.0f;
        configured = false;
    }

    void ReverseEnvelope::configure (const ReverseSettings& settings, double bpm) noexcept
    {
        const auto delay = settings.delay.seconds (settings.sync, bpm);
        const auto hold = settings.hold.seconds (settings.sync, bpm);
        pendingDelay   = delay > 0.0 ? stepFor (delay, rate) : 0.0;
        pendingHold    = hold > 0.0 ? stepFor (hold, rate) : 0.0;
        pendingRise    = stepFor (std::max (minimumRampSeconds, settings.rise.seconds (settings.sync, bpm)), rate);
        pendingFade    = stepFor (std::max (minimumRampSeconds, settings.fade.seconds (settings.sync, bpm)), rate);
        pendingRelease = stepFor (std::max (minimumRampSeconds, settings.release.seconds (settings.sync, bpm)), rate);
        if (! settings.latchTiming)
        {
            delayStep = pendingDelay;
            riseStep = pendingRise;
            holdStep = pendingHold;
            fadeStep = pendingFade;
            releaseStep = pendingRelease;
        }
        configuredCurve = settings.curve;
        if (configured)
            sustain.setTargetValue (settings.sustain);
        else
            sustain.setCurrentAndTargetValue (settings.sustain);
        configured = true;
    }

    void ReverseEnvelope::enter (Stage nextStage) noexcept
    {
        stage = nextStage;
        progress = 0.0;
    }

    bool ReverseEnvelope::advance (double step) noexcept
    {
        progress += step;
        return progress >= 1.0 - 1.0e-9;
    }

    void ReverseEnvelope::trigger() noexcept
    {
        value = 0.0f;
        delayStep = pendingDelay;
        riseStep = pendingRise;
        holdStep = pendingHold;
        fadeStep = pendingFade;
        activeCurve = configuredCurve;
        enter (delayStep > 0.0 ? Stage::delay : Stage::rise);
    }

    void ReverseEnvelope::release() noexcept
    {
        if (stage == Stage::idle || stage == Stage::release)
            return;

        releaseStep = pendingRelease;
        releaseStart = value;
        enter (value > 0.0f ? Stage::release : Stage::idle);
    }

    float ReverseEnvelope::motion() const noexcept
    {
        switch (stage)
        {
            case Stage::rise: return 0.5f + 0.5f * value;
            case Stage::hold: return 1.0f;
            case Stage::fade: return -static_cast<float> (progress);
            case Stage::sustain: return -1.0f;
            case Stage::release: return -value;
            case Stage::idle:
            case Stage::delay: return 0.0f;
        }
        return 0.0f;
    }

    float ReverseEnvelope::next() noexcept
    {
        const auto targetSustain = sustain.getNextValue();
        const auto x = static_cast<float> (progress);

        switch (stage)
        {
            case Stage::idle:
                value = 0.0f;
                break;
            case Stage::delay:
                value = 0.0f;
                if (delayStep == 0.0 || advance (delayStep))
                    enter (Stage::rise);
                break;
            case Stage::rise:
                value = shapeCurve (activeCurve, x);
                if (advance (riseStep))
                    enter (holdStep > 0.0 ? Stage::hold : Stage::fade);
                break;
            case Stage::hold:
                value = 1.0f;
                if (holdStep == 0.0 || advance (holdStep))
                    enter (Stage::fade);
                break;
            case Stage::fade:
                value = 1.0f + (targetSustain - 1.0f) * shapeCurve (Curve::smooth, x);
                if (advance (fadeStep))
                    enter (Stage::sustain);
                break;
            case Stage::sustain:
                value = targetSustain;
                break;
            case Stage::release:
                value = releaseStart * (1.0f - shapeCurve (Curve::smooth, x));
                if (advance (releaseStep))
                    enter (Stage::idle);
                break;
        }
        return value;
    }

    void PitchEnvelope::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        reset();
    }

    void PitchEnvelope::reset() noexcept
    {
        stage = Stage::idle;
        progress = 0.0;
    }

    void PitchEnvelope::configure (const PitchSettings& settings, double bpm) noexcept
    {
        const auto delay = settings.delay.seconds (settings.sync, bpm);
        const auto duration = settings.duration.seconds (settings.sync, bpm);
        pendingDelay = delay > 0.0 ? stepFor (delay, rate) : 0.0;
        pendingSweep = stepFor (std::max (ReverseEnvelope::minimumRampSeconds, duration), rate);
        if (! settings.latchTiming)
        {
            delayStep = pendingDelay;
            sweepStep = pendingSweep;
        }
        configuredCurve = settings.curve;
    }

    void PitchEnvelope::trigger() noexcept
    {
        progress = 0.0;
        activeCurve = configuredCurve;
        delayStep = pendingDelay;
        sweepStep = pendingSweep;
        onsetFraction = std::min (0.25, 0.002 * rate * sweepStep);
        stage = delayStep > 0.0 ? Stage::delay : Stage::sweep;
    }

    float PitchEnvelope::next() noexcept
    {
        if (stage == Stage::idle)
            return 0.0f;

        if (stage == Stage::delay)
        {
            progress += delayStep;
            if (delayStep == 0.0 || progress >= 1.0 - 1.0e-9)
            {
                progress = 0.0;
                stage = Stage::sweep;
            }
            return 0.0f;
        }

        const auto value = progress < onsetFraction
            ? shapeCurve (Curve::smooth, static_cast<float> (progress / onsetFraction))
            : 1.0f - shapeCurve (activeCurve, static_cast<float> ((progress - onsetFraction) / (1.0 - onsetFraction)));
        progress += sweepStep;
        if (progress >= 1.0 - 1.0e-9)
            stage = Stage::idle;
        return value;
    }
}

#include "KickTiming.h"

namespace reverseghast::dsp
{
    namespace
    {
        constexpr int never = std::numeric_limits<int>::max();
        int samples (double rate, float ms) noexcept { return juce::roundToInt (0.001 * rate * ms); }
    }

    void BreakpointCurve::constrain() noexcept
    {
        float previous = 0;
        for (size_t i = 0; i < time.size(); ++i)
        {
            const auto upper = 1.0f - 0.01f * static_cast<float> (time.size() - i);
            time[i] = std::clamp (time[i], previous + 0.00999f, upper);
            level[i] = std::clamp (level[i], 0.0f, 1.0f);
            previous = time[i];
        }
    }

    float BreakpointCurve::at (float x) const noexcept
    {
        float lastX = 0, lastY = 0;
        for (size_t i = 0; i < time.size(); ++i)
        {
            if (x <= time[i])
                return mix (lastY, level[i], shapeCurve (Curve::smooth, (x - lastX) / (time[i] - lastX)));
            lastX = time[i];
            lastY = level[i];
        }
        return mix (lastY, 1.0f, shapeCurve (Curve::smooth, (x - lastX) / (1.0f - lastX)));
    }

    float duckProgress (DuckCurve curve, float value, const BreakpointCurve& custom) noexcept
    {
        const auto x = std::clamp (value, 0.0f, 1.0f);
        switch (curve)
        {
            case DuckCurve::linear: return x;
            case DuckCurve::exponential: return x * x * x;
            case DuckCurve::logarithmic: return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x);
            case DuckCurve::smooth: return shapeCurve (Curve::smooth, x);
            case DuckCurve::custom: return custom.at (x);
        }
        return x;
    }

    bool RhythmGrid::begin (const KickClock& clock, int size, double rate, const KickSettings::Rhythm& settings) noexcept
    {
        const auto wasRunning = running;
        running = clock.playing && clock.valid;
        nextOffset = loopOffset = never;
        if (! running)
        {
            expectedValid = false;
            return wasRunning;
        }

        step = clock.bpm / (60.0 * rate);
        origin = clock.ppq;
        subdivision = StageTime { 0, settings.division }.seconds (true, 60.0);
        groove = settings.groove;
        swing = settings.swing * subdivision;
        count = size;
        loopStart = clock.loopStart;
        loopEnd = clock.loopEnd;
        if (clock.looping && origin >= loopEnd && origin - loopEnd < 2 * step)
            origin = loopStart + (origin - loopEnd);
        const auto discontinuity = ! expectedValid || std::abs (origin - expected) > 4.0 * step;
        expectedValid = true;
        expected = origin + count * step;
        if (clock.looping && loopEnd > loopStart && origin < loopEnd)
        {
            const auto distance = (loopEnd - origin) / step;
            if (distance <= count + 1.0)
                loopOffset = static_cast<int> (std::ceil (distance - 1.0e-7));
            if (expected >= loopEnd)
                expected = loopStart + std::fmod (expected - loopEnd, loopEnd - loopStart);
        }
        schedule (0);
        return discontinuity;
    }

    void RhythmGrid::schedule (int offset) noexcept
    {
        nextOffset = never;
        if (subdivision <= 0.0)
            return;
        const auto ppq = origin + offset * step;
        const auto pairLength = 2.0 * subdivision;
        const auto pair = std::floor ((ppq - 0.5 * step - groove) / pairLength) * pairLength + groove;
        for (double beat : { pair, pair + subdivision + swing, pair + pairLength })
        {
            const auto relative = (beat - ppq) / step;
            if (relative >= -0.5000001)
            {
                if (relative <= count - offset)
                {
                    const auto candidate = offset + std::max (0, static_cast<int> (std::floor (relative + 0.5000001)));
                    if (candidate < loopOffset) nextOffset = candidate;
                }
                break;
            }
        }
    }

    bool RhythmGrid::next (int offset) noexcept
    {
        if (offset == loopOffset)
        {
            origin -= loopEnd - loopStart;
            const auto period = (loopEnd - loopStart) / step;
            const auto nextLoop = (loopEnd - origin) / step;
            loopOffset = nextLoop <= count + 1.0 && period >= 1.0
                       ? static_cast<int> (std::ceil (nextLoop - 1.0e-7)) : never;
            schedule (offset);
        }
        if (offset != nextOffset)
            return false;
        schedule (offset + 1);
        return true;
    }

    void KickDetector::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        fastAttack = coefficient (rate, 0.18f);
        fastRelease = coefficient (rate, 7);
        slowAttack = coefficient (rate, 22);
        slowRelease = coefficient (rate, 55);
        tailRelease = coefficient (rate, 27);
        reset();
    }

    void KickDetector::reset() noexcept
    {
        highPass = lowPass = {};
        fast = slow = square = tailFollower = {};
        elapsedQuiet = refractory = 0;
        armed = true;
        designed = false;
    }

    void KickDetector::configure (const KickSettings::Detector& s) noexcept
    {
        mode = s.mode;
        threshold = amplitude (s.threshold - s.sensitivity);
        resetThreshold = threshold * amplitude (-s.hysteresis);
        minimum = std::max (1, samples (rate, s.retrigger));
        quietSamples = std::max (1, samples (rate, std::max (12.0f, s.hold)));
        const auto nextLow = std::max (s.hp * 1.1f, s.lp);
        if (! designed || high != s.hp || low != nextLow)
        {
            high = s.hp;
            low = nextLow;
            hp = BiquadCoefficients::make (ToneFilter::highPass, rate, high, 0.7071);
            lp = BiquadCoefficients::make (ToneFilter::lowPass, rate, low, 0.7071);
            designed = true;
        }
    }

    bool KickDetector::next (Stereo in) noexcept
    {
        const auto raw = std::max (std::abs (in.left), std::abs (in.right));
        const auto filtered = std::max (std::abs (lowPass[0].next (highPass[0].next (in.left, hp), lp)),
                                        std::abs (lowPass[1].next (highPass[1].next (in.right, hp), lp)));
        tailFollower.next (filtered, fastAttack, tailRelease);
        const auto peak = fast.next (raw, fastAttack, fastRelease);
        const auto average = slow.next (raw, slowAttack, slowRelease);
        float signal = peak;
        switch (mode)
        {
            case KickDetection::peak: break;
            case KickDetection::rms: signal = std::sqrt (square.next (raw * raw, fastRelease, tailRelease)); break;
            case KickDetection::transient: signal = std::max (0.0f, peak - 1.2f * average); break;
            case KickDetection::filtered: signal = tailFollower.value; break;
        }
        if (refractory > 0) --refractory;
        if (! armed)
        {
            const auto quietLevel = mode == KickDetection::filtered ? tailFollower.value : std::max (peak, signal);
            elapsedQuiet = quietLevel < resetThreshold ? std::min (quietSamples, elapsedQuiet + 1) : 0;
            armed = refractory == 0 && elapsedQuiet >= quietSamples;
        }
        if (! armed || signal < threshold)
            return false;
        armed = false;
        elapsedQuiet = 0;
        refractory = minimum;
        return true;
    }

    void VolumeShaper::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        depth.reset (rate, 0.005);
        clickSlew = coefficient (rate, 0.75f);
        reset();
    }

    void VolumeShaper::reset() noexcept
    {
        cancel();
        current = 0.0f;
        fresh = true;
    }

    void VolumeShaper::cancel() noexcept
    {
        stage = Stage::idle;
        progress = 0;
    }

    void VolumeShaper::configure (const KickSettings::Shape& s, double bpm) noexcept
    {
        settings = s;
        const auto scale = rate * (s.sync ? 0.6 / StageTime::validTempo (bpm) : 0.001);
        pendingLengths = { 0, s.offset * scale, std::max (0.0015 * rate, s.attack * scale), s.hold * scale,
                    std::max (0.0015 * rate, s.recovery * scale), s.fade * scale };
        if (! s.latchTiming || stage == Stage::idle)
            lengths = pendingLengths;
        set (depth, s.bypass ? 0.0f : s.depth * s.wet, fresh);
        fresh = false;
    }

    void VolumeShaper::advance() noexcept
    {
        const auto index = static_cast<int> (stage);
        stage = stage == Stage::fade ? Stage::idle : static_cast<Stage> (index + 1);
        progress = 0;
    }

    float VolumeShaper::next (bool trigger) noexcept
    {
        if (trigger && active (depth))
        {
            const auto busy = stage != Stage::idle;
            if (! busy || settings.retrigger == DuckRetrigger::restart)
            {
                lengths = pendingLengths;
                stage = Stage::waiting;
                progress = 0;
                curve = settings.custom;
                type = settings.curve;
                recoverEnd = settings.fade > 0 ? 0.04f : 0.0f;
            }
            else if (settings.retrigger == DuckRetrigger::extend && stage >= Stage::hold)
            {
                lengths = pendingLengths;
                stage = Stage::attack;
                progress = 0;
                attackStart = current;
            }
        }

        while (stage != Stage::idle && lengths[static_cast<size_t> (stage)] <= 0.0)
        {
            if (stage == Stage::waiting) attackStart = current;
            advance();
        }
        const auto t = static_cast<float> (progress);
        float goal = 0;
        switch (stage)
        {
            case Stage::idle: break;
            case Stage::waiting: goal = current; break;
            case Stage::attack: goal = mix (attackStart, 1.0f, shapeCurve (Curve::smooth, t)); break;
            case Stage::hold: goal = 1; break;
            case Stage::recovery: goal = mix (1.0f, recoverEnd, duckProgress (type, t, curve)); break;
            case Stage::fade: goal = recoverEnd * (1.0f - shapeCurve (Curve::smooth, t)); break;
        }
        if (stage != Stage::idle)
        {
            progress += 1.0 / lengths[static_cast<size_t> (stage)];
            if (progress >= 1.0 - 1.0e-10)
            {
                if (stage == Stage::waiting) attackStart = current;
                advance();
            }
        }
        current += clickSlew * (goal - current);
        if (current < 1.0e-6f) current = 0.0f;
        return current * depth.getNextValue();
    }

    void AdaptiveDuck::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        depth.reset (rate, 0.005);
        reset();
    }

    void AdaptiveDuck::reset() noexcept
    {
        active = releasing = false;
        fresh = true;
        age = releaseAge = 0;
        value = 0.0f;
    }

    void AdaptiveDuck::configure (const KickSettings::Adaptive& s) noexcept
    {
        nextAttack = std::max (samples (rate, 1.5f), samples (rate, s.attack));
        nextHold = samples (rate, s.hold);
        nextMinimum = samples (rate, s.minimum);
        nextMaximum = std::max (nextMinimum, samples (rate, s.maximum));
        if (! s.latchTiming || ! active)
        {
            attack = nextAttack;
            hold = nextHold;
            minimum = nextMinimum;
            maximum = nextMaximum;
        }
        threshold = amplitude (s.threshold);
        speed = std::max (0.0f, 1.0f - coefficient (rate, s.speed / 3.0f));
        set (depth, s.enabled ? (1.0f - amplitude (-s.maximumDb)) * s.wet : 0.0f, fresh);
        fresh = false;
    }

    float AdaptiveDuck::next (bool trigger, float tail) noexcept
    {
        if (trigger && dsp::active (depth))
        {
            attack = nextAttack;
            hold = nextHold;
            minimum = nextMinimum;
            maximum = nextMaximum;
            active = true;
            releasing = false;
            age = releaseAge = 0;
        }
        if (active && ! releasing)
        {
            value = std::min (1.0f, value + 1.0f / static_cast<float> (attack));
            const auto elapsed = std::max (0, ++age - attack - hold);
            releasing = elapsed >= maximum || (elapsed >= minimum && tail < threshold);
        }
        if (releasing)
        {
            const auto remaining = std::max (1, attack + hold + maximum
                + samples (rate, 3) - age - releaseAge++);
            value *= std::min (speed, 1.0f - 1.0f / static_cast<float> (remaining));
            if (value < 1.0e-6f)
            {
                value = 0;
                active = releasing = false;
            }
        }
        return value * depth.getNextValue();
    }
}

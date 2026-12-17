#include "ParametricEq.h"

namespace reverseghast::dsp
{
    namespace
    {
        constexpr int interval = 16;

        int sectionsFor (ToneFilter type, int slope) noexcept
        {
            return type == ToneFilter::lowPass || type == ToneFilter::highPass ? 1 + std::clamp (slope, 0, 3) : 1;
        }

        double sectionQ (double q, int section, int count) noexcept
        {
            if (count == 1)
                return q;
            const auto angle = juce::MathConstants<double>::pi * (2 * section + 1) / (4 * count);
            return std::clamp (q * std::sqrt (0.5) / std::cos (angle), 0.18, 8.0);
        }

        Stereo encode (Stereo input, EqChannel mode) noexcept
        {
            if (mode == EqChannel::mid || mode == EqChannel::side)
                return { 0.5f * (input.left + input.right), 0.5f * (input.left - input.right) };
            return input;
        }

        std::array<bool, 2> channelsFor (EqChannel mode) noexcept
        {
            return { mode != EqChannel::right && mode != EqChannel::side,
                     mode != EqChannel::left && mode != EqChannel::mid };
        }
    }

    bool supportsDynamicGain (ToneFilter type) noexcept
    {
        return type == ToneFilter::peak || type == ToneFilter::lowShelf || type == ToneFilter::highShelf;
    }

    double eqBandResponse (const EqBandSettings& s, double hz, double rate, float dynamicDb) noexcept
    {
        if (! s.enabled)
            return 0.0;
        std::complex<double> response { 1.0, 0.0 };
        const auto count = sectionsFor (s.type, s.slope);
        for (auto i = 0; i < count; ++i)
            response *= BiquadCoefficients::make (s.type, rate, s.hz, sectionQ (s.q, i, count),
                      amplitude (s.gain + (supportsDynamicGain (s.type) ? dynamicDb : 0.0f))).response (hz, rate);
        return 20.0 * std::log10 (std::max (std::abs (response), 1.0e-8));
    }

    void ParametricEq::Filter::design (double rate, float hz, float q, float gain) noexcept
    {
        const std::array values { hz, q, gain };
        if (values == previousDesign)
            return;
        previousDesign = values;
        for (auto i = 0; i < layout.sections; ++i)
            coefficients[i] = BiquadCoefficients::make (layout.type, rate, hz, sectionQ (q, i, layout.sections), gain);
    }

    Stereo ParametricEq::Filter::next (Stereo x) noexcept
    {
        const auto routed = encode (x, layout.channel);
        auto l = routed.left;
        auto r = routed.right;
        const auto enabled = channelsFor (layout.channel);
        for (auto i = 0; i < layout.sections; ++i)
        {
            if (enabled[0]) l = histories[i][0].next (l, coefficients[i]);
            if (enabled[1]) r = histories[i][1].next (r, coefficients[i]);
        }
        if (layout.channel == EqChannel::mid || layout.channel == EqChannel::side)
            return { l + r, l - r };
        return { l, r };
    }

    void ParametricEq::Band::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        for (auto* ramp : { &frequency, &gain, &q, &detectorHz, &bandwidth, &wet, &transition })
            ramp->reset (rate, 0.025);
        peakRelease = coefficient (rate, 28.0f);
        rmsTime = coefficient (rate, 24.0f);
        reset();
    }

    void ParametricEq::Band::reset() noexcept
    {
        current = previous = {};
        detectionHistory = {};
        previousDetector = {};
        peak = energy = {};
        dynamicDb = targetDb = 0.0f;
        transition.setCurrentAndTargetValue (1.0f);
        wet.setCurrentAndTargetValue (0.0f);
        step = 0;
        wasActive = false;
        fresh = true;
    }

    void ParametricEq::Band::configure (const EqBandSettings& s, bool globallyEnabled) noexcept
    {
        settings = s;
        const auto& d = s.dynamics;
        wanted = { s.type, s.channel, sectionsFor (s.type, s.slope) };
        set (wet, globallyEnabled && s.enabled ? 1.0f : 0.0f, fresh);
        if (! active (wet))
        {
            fresh = false;
            return;
        }

        if (! wasActive)
        {
            current = previous = {};
            current.layout = wanted;
            detectionHistory = {};
            peak = energy = {};
            dynamicDb = targetDb = 0.0f;
            transition.setCurrentAndTargetValue (1.0f);
            step = 0;
        }
        set (frequency, s.hz, fresh || ! wasActive);
        set (gain, s.gain, fresh || ! wasActive);
        set (q, s.q, fresh || ! wasActive);
        set (detectorHz, d.detectorHz, fresh || ! wasActive);
        set (bandwidth, d.bandwidth, fresh || ! wasActive);
        attack = coefficient (rate, d.attack);
        release = coefficient (rate, d.release);
        fresh = false;
        wasActive = true;
    }

    Stereo ParametricEq::Band::next (Stereo x) noexcept
    {
        const auto wetAmount = wet.getNextValue();
        if (wetAmount == 0.0f)
        {
            wasActive = false;
            dynamicDb = 0.0f;
            return x;
        }

        const auto& d = settings.dynamics;
        const auto detecting = d.enabled && supportsDynamicGain (wanted.type);
        if (step == 0 && ! (wanted == current.layout) && ! transition.isSmoothing())
        {
            previous = current;
            current = {};
            current.layout = wanted;
            transition.setCurrentAndTargetValue (0.0f);
            transition.setTargetValue (1.0f);
        }

        if (detecting)
        {
            const auto routed = encode (x, wanted.channel);
            const auto enabled = channelsFor (wanted.channel);
            const auto l = detectionHistory[0].next (routed.left, detector);
            const auto r = detectionHistory[1].next (routed.right, detector);
            const auto magnitude = std::max (enabled[0] ? std::abs (l) : 0.0f, enabled[1] ? std::abs (r) : 0.0f);
            peak.next (magnitude, 1.0f, peakRelease);
            energy.next (magnitude * magnitude, rmsTime, rmsTime);
        }

        if (step == 0)
        {
            targetDb = 0.0f;
            if (detecting)
            {
                const auto octaves = bandwidth.skip (interval);
                const std::array design { detectorHz.skip (interval), octaves };
                if (design != previousDetector)
                {
                    const auto detectorQ = 1.0 / (2.0 * std::sinh (0.5 * std::log (2.0) * octaves));
                    detector = BiquadCoefficients::make (ToneFilter::bandPass, rate, design[0], detectorQ);
                    previousDetector = design;
                }
                const auto db = levelDb (d.detection == Detection::rms ? std::sqrt (energy.value) : peak.value);
                const auto factor = 1.0f - 1.0f / d.ratio;
                if (d.direction == Direction::downward)
                    targetDb = -std::min (d.range, std::max (0.0f, db - d.threshold) * factor);
                else
                    targetDb = std::min (d.range, std::max (0.0f, d.threshold - db) * factor)
                               * std::clamp ((db + 84.0f) / 24.0f, 0.0f, 1.0f);
            }
            const auto hz = frequency.skip (interval), resonance = q.skip (interval);
            const auto db = gain.skip (interval);
            const auto filterGain = amplitude (std::clamp (db + dynamicDb, -30.0f, 24.0f));
            current.design (rate, hz, resonance, filterGain);
            if (transition.isSmoothing())
                previous.design (rate, hz, resonance, filterGain);
        }
        dynamicDb += (std::abs (targetDb) > std::abs (dynamicDb) ? attack : release) * (targetDb - dynamicDb);
        step = (step + 1) % interval;
        const auto newOutput = current.next (x);
        const auto crossfading = transition.isSmoothing();
        const auto phase = transition.getNextValue();
        const auto filtered = crossfading ? mix (previous.next (x), newOutput, phase) : newOutput;
        return mix (x, filtered, wetAmount);
    }

    void ParametricEq::prepare (double rate) noexcept { for (auto& band : bands) band.prepare (rate); }
    void ParametricEq::reset() noexcept
    {
        for (auto& band : bands) band.reset();
        changes = {};
    }

    void ParametricEq::configure (const EqSettings& settings) noexcept
    {
        for (size_t i = 0; i < bands.size(); ++i)
            bands[i].configure (settings.bands[i], ! settings.bypass);
    }

    Stereo ParametricEq::next (Stereo x) noexcept
    {
        for (size_t i = 0; i < bands.size(); ++i)
        {
            x = bands[i].next (x);
            changes[i] = bands[i].dynamicDb * bands[i].wet.getCurrentValue();
        }
        return x;
    }
}

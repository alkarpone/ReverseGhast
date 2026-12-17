#include "LoudnessDynamics.h"

namespace reverseghast::dsp
{
    namespace
    {
        constexpr int interval = 16;

        float softKnee (float over, float knee) noexcept
        {
            if (knee > 0.0f && std::abs (over) < knee * 0.5f)
            {
                const auto bend = over + 0.5f * knee;
                return bend * bend / (2.0f * knee);
            }
            return std::max (over, 0.0f);
        }
    }

    float Compressor::gainCurve (float db, float threshold, float ratio, float knee, Direction direction) noexcept
    {
        const auto slope = 1.0f - 1.0f / ratio;
        if (direction == Direction::downward)
            return -slope * softKnee (db - threshold, knee);
        return std::min (12.0f, slope * softKnee (threshold - db, knee))
               * std::clamp ((db + 78.0f) / 28.0f, 0.0f, 1.0f);
    }

    void Compressor::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        for (auto* ramp : { &mixAmount, &makeup, &audibility, &threshold, &ratio, &knee, &link, &rms, &direction })
            ramp->reset (rate, 0.020);
        for (auto& ramp : gain)
            ramp.reset (rate, interval / rate);
        peakRelease = coefficient (rate, 14.0f);
        rmsTime = coefficient (rate, 18.0f);
        reset();
    }

    void Compressor::reset() noexcept
    {
        peaks = energy = {};
        gainDb = desired = {};
        for (auto& ramp : gain) ramp.setCurrentAndTargetValue (1.0f);
        reductionDb = 0.0f;
        fresh = true;
        wasActive = false;
        control = 0;
    }

    void Compressor::configure (const CompressorSettings& s, float stereoLink, bool audible) noexcept
    {
        set (mixAmount, s.bypass ? 0.0f : s.mix, fresh);
        set (audibility, audible ? 1.0f : 0.0f, fresh);
        set (threshold, s.threshold, fresh);
        set (ratio, s.ratio, fresh);
        set (knee, s.knee, fresh);
        set (link, stereoLink, fresh);
        set (rms, s.detection == Detection::rms ? 1.0f : 0.0f, fresh);
        set (direction, s.direction == Direction::upward ? 1.0f : 0.0f, fresh);
        const auto autoGain = s.automatic && s.direction == Direction::downward
                          ? std::min (9.0f, -0.5f * gainCurve (0.0f, s.threshold, s.ratio, s.knee, s.direction))
                          : 0.0f;
        set (makeup, amplitude (s.makeup + autoGain), fresh);
        attack = coefficient (rate, s.attack);
        release = coefficient (rate, s.release);
        fresh = false;
    }

    Stereo Compressor::next (Stereo input, Stereo detector) noexcept
    {
        const auto weight = mixAmount.getNextValue(), audible = audibility.getNextValue();
        const auto postGain = makeup.getNextValue();
        if (weight == 0.0f)
        {
            if (wasActive)
            {
                peaks = energy = {};
                gainDb = desired = {};
                for (auto& ramp : gain) ramp.setCurrentAndTargetValue (1.0f);
                control = 0;
            }
            wasActive = false;
            reductionDb = 0.0f;
            return { input.left * audible, input.right * audible };
        }
        wasActive = true;
        const std::array magnitude { std::abs (detector.left), std::abs (detector.right) };
        for (size_t i = 0; i < magnitude.size(); ++i)
        {
            peaks[i].next (magnitude[i], 1.0f, peakRelease);
            energy[i].next (magnitude[i] * magnitude[i], rmsTime, rmsTime);
            gainDb[i] += (std::abs (desired[i]) > std::abs (gainDb[i]) ? attack : release) * (desired[i] - gainDb[i]);
        }

        if (control == 0)
        {
            const auto response = rms.skip (interval), upward = direction.skip (interval);
            const auto t = threshold.skip (interval), r = ratio.skip (interval), k = knee.skip (interval);
            const auto stereoLink = link.skip (interval);
            const std::array levels { mix (peaks[0].value, std::sqrt (energy[0].value), response),
                                      mix (peaks[1].value, std::sqrt (energy[1].value), response) };
            const auto shared = std::max (levels[0], levels[1]);
            for (size_t i = 0; i < levels.size(); ++i)
            {
                const auto db = levelDb (mix (levels[i], shared, stereoLink));
                desired[i] = mix (gainCurve (db, t, r, k, Direction::downward),
                                  gainCurve (db, t, r, k, Direction::upward), upward);
                gain[i].setTargetValue (amplitude (gainDb[i]));
            }
        }
        control = (control + 1) % interval;
        const auto l = gain[0].getNextValue(), r = gain[1].getNextValue();
        reductionDb = audible > 0.0f ? std::max (0.0f, -levelDb (mix (1.0f, std::min (l, r), weight))) : 0.0f;
        return { audible * input.left * mix (1.0f, l * postGain, weight),
                 audible * input.right * mix (1.0f, r * postGain, weight) };
    }

    void MultibandCompressor::prepare (double rate)
    {
        crossover.prepare ({ rate, 128, 3 });
        for (auto& band : bands) band.prepare (rate);
        for (auto* ramp : { &low, &high, &wet }) ramp->reset (rate, 0.025);
        reset();
    }

    void MultibandCompressor::reset() noexcept
    {
        crossover.reset();
        for (auto& band : bands) band.reset();
        fresh = true;
        running = false;
        control = 0;
        previousHz = {};
        wet.setCurrentAndTargetValue (0.0f);
    }

    void MultibandCompressor::configure (const MultibandSettings& s) noexcept
    {
        set (wet, s.bypass ? 0.0f : 1.0f, fresh);
        if (! active (wet))
        {
            if (running)
            {
                crossover.reset();
                for (auto& band : bands) band.reset();
                running = false;
                control = 0;
            }
            fresh = false;
            return;
        }

        set (low, s.low, fresh || ! running);
        set (high, s.high, fresh || ! running);
        const auto solo = std::any_of (s.bands.begin(), s.bands.end(), [] (const auto& band) { return band.solo; });
        for (size_t i = 0; i < bands.size(); ++i)
            bands[i].configure (s.bands[i], s.link, ! s.bands[i].mute && (! solo || s.bands[i].solo));
        fresh = false;
        running = true;
    }

    void MultibandCompressor::process (Stereo& input, float& sub) noexcept
    {
        const auto weight = wet.getNextValue();
        if (weight == 0.0f)
            return;
        if (control == 0)
        {
            const std::array hz { low.skip (interval), high.skip (interval) };
            if (hz != previousHz)
            {
                crossover.updateParameters (hz[0], hz[1]);
                previousHz = hz;
            }
        }
        control = (control + 1) % interval;
        const auto l = crossover.splitSample (0, input.left);
        const auto r = crossover.splitSample (1, input.right);
        const auto foundation = crossover.splitSample (2, sub);
        Stereo processed {};
        for (size_t i = 0; i < bands.size(); ++i)
        {
            const Stereo split { l[i], r[i] };
            const auto x = bands[i].next (split, split);
            processed.left += x.left;
            processed.right += x.right;
        }
        input = mix (input, processed, weight);
        sub = mix (sub, foundation[0] + foundation[1] + foundation[2], weight);
    }

    std::array<float, 3> MultibandCompressor::reduction() const noexcept
    {
        const auto w = wet.getCurrentValue();
        return { bands[0].reduction() * w, bands[1].reduction() * w, bands[2].reduction() * w };
    }

    void GlueCompressor::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        compressor.prepare (rate);
        cutoff.reset (rate, 0.030);
        wet.reset (rate, 0.020);
        reset();
    }

    void GlueCompressor::reset() noexcept
    {
        compressor.reset();
        history = {};
        fresh = true;
        control = 0;
        lastHz = 0.0f;
        wet.setCurrentAndTargetValue (0.0f);
    }

    void GlueCompressor::configure (const GlueSettings& s) noexcept
    {
        set (wet, s.bypass ? 0.0f : 1.0f, fresh);
        set (cutoff, s.detectorHp, fresh);
        auto settings = s.compressor;
        settings.bypass = s.bypass;
        compressor.configure (settings, s.link);
        fresh = false;
    }

    Stereo GlueCompressor::next (Stereo x) noexcept
    {
        const auto weight = wet.getNextValue();
        if (weight == 0.0f)
        {
            history = {};
            control = 0;
            return compressor.next (x, {});
        }
        if (control == 0)
        {
            const auto hz = cutoff.skip (interval);
            if (hz != lastHz)
            {
                highPass = BiquadCoefficients::make (ToneFilter::highPass, rate, hz, 0.7071);
                lastHz = hz;
            }
        }
        control = (control + 1) % interval;
        return compressor.next (x, { history[0].next (x.left, highPass), history[1].next (x.right, highPass) });
    }

    void TransientShaper::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        for (auto* ramp : { &attack, &sustain, &sensitivity, &output, &wet, &reverse })
            ramp->reset (rate, 0.020);
        smoothing = coefficient (rate, 4.0f);
        reset();
    }

    void TransientShaper::reset() noexcept
    {
        fast = slow = motion = {};
        gain.value = 1.0f;
        wet.setCurrentAndTargetValue (0.0f);
        fresh = true;
    }

    void TransientShaper::configure (const TransientSettings& s) noexcept
    {
        set (attack, s.attack, fresh);
        set (sustain, s.sustain, fresh);
        set (sensitivity, s.sensitivity, fresh);
        set (output, amplitude (s.output), fresh);
        set (wet, s.bypass ? 0.0f : s.mix, fresh);
        set (reverse, s.reverse ? 1.0f : 0.0f, fresh);
        attackTime = coefficient (rate, s.attackMs);
        sustainTime = coefficient (rate, s.sustainMs);
        fresh = false;
    }

    Stereo TransientShaper::next (Stereo x, float reverseMotion) noexcept
    {
        const auto weight = wet.getNextValue();
        if (weight == 0.0f)
            return x;
        const auto magnitude = std::max (std::abs (x.left), std::abs (x.right));
        const auto a = fast.next (magnitude, attackTime, attackTime);
        const auto b = slow.next (magnitude, sustainTime, sustainTime);
        const auto sens = sensitivity.getNextValue();
        const auto onset = std::clamp ((a - b) / (0.015f + a + b) * (1.0f + 4.0f * sens), 0.0f, 1.0f);
        const auto body = (1.0f - onset) * std::clamp (b / (0.25f - 0.22f * sens), 0.0f, 1.0f);
        const auto timed = motion.next (reverseMotion, attackTime, std::min (1.0f, 2.0f * sustainTime));
        const auto mode = reverse.getNextValue();
        const auto emphasis = attack.getNextValue() * mix (onset, std::max (0.0f, timed) * sens, mode)
                            + sustain.getNextValue() * mix (body, std::max (0.0f, -timed) * sens, mode);
        const auto applied = mix (1.0f, output.getNextValue()
                                  * gain.next (std::exp2 (0.9f * emphasis), smoothing, smoothing), weight);
        return { x.left * applied, x.right * applied };
    }

    void StereoImager::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        for (auto* ramp : { &monoHz, &low, &mid, &high, &balance, &midSide, &decorrelation, &width, &wet })
            ramp->reset (rate, 0.025);
        lowSplit = BiquadCoefficients::make (ToneFilter::lowPass, rate, 350.0, 0.7071);
        highSplit = BiquadCoefficients::make (ToneFilter::lowPass, rate, 2500.0, 0.7071);
        const auto a = std::exp (-juce::MathConstants<double>::twoPi * 1950.0 / rate);
        allpass = { -a, 1.0, 0.0, -a, 0.0 };
        reset();
    }

    void StereoImager::reset() noexcept
    {
        sideHp = sideLow = sideMidLow = decorHp = decorPhase = {};
        balanceHp = {};
        previousHz = 0.0f;
        control = 0;
        fresh = true;
        wet.setCurrentAndTargetValue (0.0f);
    }

    void StereoImager::configure (const ImagerSettings& s) noexcept
    {
        set (wet, s.bypass ? 0.0f : 1.0f, fresh);
        set (monoHz, s.monoHz, fresh);
        set (low, s.low, fresh);
        set (mid, s.mid, fresh);
        set (high, s.high, fresh);
        set (balance, s.balance, fresh);
        set (midSide, s.midSide, fresh);
        set (decorrelation, s.decorrelation, fresh);
        set (width, s.width, fresh);
        fresh = false;
    }

    Stereo StereoImager::next (Stereo x) noexcept
    {
        const auto w = wet.getNextValue();
        if (w == 0.0f)
            return x;
        if (control == 0)
        {
            const auto hz = monoHz.skip (interval);
            if (hz != previousHz)
            {
                monoHighPass = BiquadCoefficients::make (ToneFilter::highPass, rate, hz, 0.7071);
                decorHighPass = BiquadCoefficients::make (ToneFilter::highPass, rate, std::max (200.0f, 2.0f * hz), 0.7071);
                previousHz = hz;
            }
        }
        control = (control + 1) % interval;
        const auto m = 0.5f * (x.left + x.right);
        const auto s = sideHp.next (0.5f * (x.left - x.right), monoHighPass);
        const auto l = sideLow.next (s, lowSplit);
        const auto lm = sideMidLow.next (s, highSplit);
        const auto shifted = decorPhase.next (decorHp.next (m, decorHighPass), allpass);
        const auto ms = midSide.getNextValue();
        const auto spread = std::min (2.0f, width.getNextValue() * (1.0f + 0.5f * ms));
        const auto outSide = spread * (low.getNextValue() * l + mid.getNextValue() * (lm - l)
                           + high.getNextValue() * (s - lm) + 0.17f * decorrelation.getNextValue() * shifted);
        const auto outMid = m * (1.0f - 0.40f * ms);
        const auto pan = balance.getNextValue();
        const auto outL = outMid + outSide, outR = outMid - outSide;
        return mix (x, { outL - std::max (0.0f, pan) * balanceHp[0].next (outL, monoHighPass),
                         outR - std::max (0.0f, -pan) * balanceHp[1].next (outR, monoHighPass) }, w);
    }
}

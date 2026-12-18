#include "LoudnessOutput.h"
#include "ClipperProcessor.h"
#include "DistortionProcessor.h"
#include "Waveshapers.h"

namespace reverseghast::dsp
{
    namespace
    {
        float evenResidual (float input, float drive) noexcept
        {
            constexpr auto bias = 0.65f;
            const auto v = input * drive;
            return (0.5f * (Waveshapers::tanhShape (bias + v) + Waveshapers::tanhShape (bias - v))
                    - Waveshapers::tanhShape (bias)) / std::sqrt (drive);
        }

        float oddResidual (float input, float drive) noexcept
        {
            return Waveshapers::tanhShape (input * drive) / drive - input;
        }
    }

    void HarmonicExciter::prepare (double sampleRate)
    {
        rate = sampleRate;
        oversampled.prepare();
        dryDelay.prepare (latency());
        for (auto* ramp : { &low, &high, &cutoff, &amount, &output, &wet }) ramp->reset (rate, 0.022);
        for (auto* ramp : { &drive, &even, &odd }) ramp->reset (rate * oversampled.factor(), 0.022);
        reset();
    }

    void HarmonicExciter::reset() noexcept
    {
        oversampled.reset();
        dryDelay.reset();
        bandHighHistory = bandLowHistory = toneHistory = protectionHistory = {};
        previousHz = {};
        control = 0;
        wet.setCurrentAndTargetValue (0.0f);
        fresh = true;
        running = false;
    }

    void HarmonicExciter::process (StereoChunk& x, int count, const ExciterSettings& s) noexcept
    {
        set (wet, s.bypass ? 0.0f : s.mix, fresh);
        const auto run = active (wet);
        if (run)
        {
            set (low, s.low, fresh || ! running);
            set (high, s.high, fresh || ! running);
            set (cutoff, s.tone, fresh || ! running);
            set (drive, amplitude (s.drive), fresh || ! running);
            set (amount, s.amount, fresh || ! running);
            set (output, amplitude (s.output), fresh || ! running);
            set (even, s.character == Harmonics::even ? 1.0f : (s.character == Harmonics::mixed ? 0.7f : 0.0f), ! running);
            set (odd, s.character == Harmonics::odd ? 1.0f : (s.character == Harmonics::mixed ? 0.7f : 0.0f), ! running);
        }
        else if (running)
        {
            oversampled.reset();
            bandHighHistory = bandLowHistory = toneHistory = protectionHistory = {};
            control = 0;
        }
        fresh = false;
        running = run;

        int changes = 0;
        for (int i = 0; i < count; ++i)
        {
            dry[i] = dryDelay.next (x[i]);
            if (! run)
            {
                x[i] = dry[i];
                continue;
            }
            if (control == 0)
            {
                const auto lo = low.skip (filterInterval);
                const std::array hz { lo, std::max (lo * 1.12f, high.skip (filterInterval)), cutoff.skip (filterInterval) };
                if (hz != previousHz)
                {
                    bandHigh = BiquadCoefficients::make (ToneFilter::highPass, rate, hz[0], 0.7071);
                    bandLow = BiquadCoefficients::make (ToneFilter::lowPass, rate, hz[1], 0.7071);
                    // Output filtering happens after oversampling. Keep its
                    // coefficient changes aligned to the same input offsets.
                    outputChanges[changes++] = { i,
                        BiquadCoefficients::make (ToneFilter::lowPass, rate, hz[2], 0.7071),
                        BiquadCoefficients::make (ToneFilter::highPass, rate, std::max (125.0f, hz[0] * 0.65f), 0.7071) };
                    previousHz = hz;
                }
            }
            control = (control + 1) % filterInterval;
            oversampled.data[0][i] = bandLowHistory[0].next (bandHighHistory[0].next (x[i].left, bandHigh), bandLow);
            oversampled.data[1][i] = bandLowHistory[1].next (bandHighHistory[1].next (x[i].right, bandHigh), bandLow);
        }
        if (! run)
            return;

        oversampled.process (count, [&] (Stereo in)
        {
            const auto d = drive.getNextValue(), e = even.getNextValue(), o = odd.getNextValue();
            const auto synthesize = [=] (float sample)
            {
                const auto evenPart = e > 0.0f ? e * evenResidual (sample, d) : 0.0f;
                const auto oddPart = o > 0.0f ? o * oddResidual (sample, d) : 0.0f;
                return evenPart + oddPart;
            };
            return Stereo { synthesize (in.left), synthesize (in.right) };
        });
        int nextChange = 0;
        for (int i = 0; i < count; ++i)
        {
            if (nextChange < changes && outputChanges[nextChange].offset == i)
            {
                tone = outputChanges[nextChange].tone;
                protection = outputChanges[nextChange].protection;
                ++nextChange;
            }
            const auto strength = amount.getNextValue(), trim = output.getNextValue(), weight = wet.getNextValue();
            const auto l = toneHistory[0].next (protectionHistory[0].next (oversampled.data[0][i], protection), tone);
            const auto r = toneHistory[1].next (protectionHistory[1].next (oversampled.data[1][i], protection), tone);
            x[i] = mix (dry[i], { (dry[i].left + strength * l) * trim, (dry[i].right + strength * r) * trim }, weight);
        }
    }

    float AdvancedClipper::shape (float x, float limit, float knee, float asym, float blend) noexcept
    {
        const auto ceiling = limit * (1.0f + (x < 0.0f ? -asym : asym));
        const auto hard = Distortion::hardClip (x / ceiling) * ceiling;
        if (blend == 0.0f)
            return hard;
        const auto soft = ClipperProcessor::softClip (static_cast<double> (x / ceiling), 1.0,
                                                      0.90 - 0.80 * knee) * ceiling;
        return mix (hard, static_cast<float> (soft), blend);
    }

    float AdvancedClipper::transfer (float input, const AdvancedClipSettings& s) noexcept
    {
        if (s.bypass) return input;
        const auto limit = amplitude (s.ceiling), trim = amplitude (s.output);
        const auto x = input * amplitude (s.input);
        const auto clipped = shape (x, amplitude (s.threshold), s.curve,
                                    s.mode == ClipMode::asymmetric ? s.asymmetry : 0.0f,
                                    s.mode == ClipMode::hard ? 0.0f : 1.0f);
        return mix (input, std::clamp (clipped * trim, -limit, limit), s.mix);
    }

    void AdvancedClipper::prepare (double rate)
    {
        oversampled.prepare();
        dryDelay.prepare (latency());
        for (auto* ramp : { &input, &threshold, &curve, &asymmetry, &soft })
            ramp->reset (rate * oversampled.factor(), 0.016);
        for (auto* ramp : { &ceiling, &mixAmount, &output, &enabled })
            ramp->reset (rate, 0.016);
        pole = static_cast<float> (std::exp (-juce::MathConstants<double>::twoPi * 5.0 / (rate * oversampled.factor())));
        reset();
    }

    void AdvancedClipper::reset() noexcept
    {
        oversampled.reset();
        dryDelay.reset();
        previousIn = previousOut = {};
        clipActivity = 0.0f;
        enabled.setCurrentAndTargetValue (0.0f);
        fresh = true;
        running = false;
    }

    void AdvancedClipper::process (StereoChunk& x, int count, const AdvancedClipSettings& s) noexcept
    {
        set (enabled, s.bypass || s.mix == 0.0f ? 0.0f : 1.0f, fresh);
        const auto run = active (enabled);
        if (run)
        {
            const auto jump = fresh || ! running;
            set (input, amplitude (s.input), jump);
            set (threshold, amplitude (s.threshold), jump);
            set (ceiling, amplitude (s.ceiling), jump);
            set (curve, s.curve, jump);
            set (asymmetry, s.mode == ClipMode::asymmetric ? s.asymmetry : 0.0f, jump);
            set (soft, s.mode == ClipMode::hard ? 0.0f : 1.0f, jump);
            set (mixAmount, s.mix, jump);
            set (output, amplitude (s.output), jump);
        }
        else if (running)
        {
            oversampled.reset();
            previousIn = previousOut = {};
        }
        fresh = false;
        running = run;
        clipActivity = 0.0f;
        for (int i = 0; i < count; ++i)
        {
            dry[i] = dryDelay.next (x[i]);
            if (! run)
                x[i] = dry[i];
            else
            {
                oversampled.data[0][i] = x[i].left;
                oversampled.data[1][i] = x[i].right;
            }
        }
        if (! run)
            return;

        oversampled.process (count, [&] (Stereo in)
        {
            const auto g = input.getNextValue(), t = threshold.getNextValue(), c = curve.getNextValue();
            const auto a = asymmetry.getNextValue(), m = soft.getNextValue();
            const Stereo driven { g * in.left, g * in.right };
            const Stereo clipped { shape (driven.left, t, c, a, m), shape (driven.right, t, c, a, m) };
            const auto loss = [] (float drySample, float wetSample)
            {
                return std::abs (drySample) > 1.0e-5f ? 1.0f - std::abs (wetSample / drySample) : 0.0f;
            };
            clipActivity = std::max ({ clipActivity, loss (driven.left, clipped.left), loss (driven.right, clipped.right) });
            const Stereo dcBlocked { clipped.left - previousIn.left + pole * previousOut.left,
                                     clipped.right - previousIn.right + pole * previousOut.right };
            previousIn = clipped;
            previousOut = dcBlocked;
            return mix (clipped, dcBlocked, std::min (1.0f, std::abs (a) * 8.0f));
        });

        for (int i = 0; i < count; ++i)
        {
            const auto limit = ceiling.getNextValue(), trim = output.getNextValue();
            const auto weight = enabled.getNextValue() * mixAmount.getNextValue();
            const auto l = oversampled.data[0][i] * trim, r = oversampled.data[1][i] * trim;
            const auto peak = std::max (std::abs (l), std::abs (r));
            if (peak > limit) clipActivity = std::max (clipActivity, (1.0f - limit / peak) * weight);
            const Stereo wetSample { std::clamp (l, -limit, limit), std::clamp (r, -limit, limit) };
            x[i] = mix (dry[i], wetSample, weight);
        }
    }

    void PeakLimiter::prepare (double sampleRate)
    {
        rate = sampleRate;
        delaySamples = std::max (1, static_cast<int> (std::ceil (rate * 0.010)));
        delay.prepare (delaySamples);
        for (auto* ramp : { &input, &ceiling, &link, &lookahead, &wet }) ramp->reset (rate, 0.020);
        reset();
    }

    void PeakLimiter::reset() noexcept
    {
        delay.reset();
        channels = {};
        wet.setCurrentAndTargetValue (0.0f);
        reductionDb = 0.0f;
        fresh = true;
        running = false;
    }

    void PeakLimiter::configure (const LimiterSettings& s) noexcept
    {
        set (wet, s.bypass ? 0.0f : 1.0f, fresh);
        set (input, amplitude (s.input), fresh);
        set (ceiling, amplitude (s.ceiling), fresh);
        set (link, s.link, fresh);
        set (lookahead, s.lookahead * static_cast<float> (rate * 0.001), fresh);
        release = coefficient (rate, s.release);
        fresh = false;
    }

    Stereo PeakLimiter::next (Stereo current) noexcept
    {
        const auto weight = wet.getNextValue();
        const auto ahead = std::clamp (lookahead.getNextValue(), 0.0f, static_cast<float> (delaySamples));
        auto forecast = current;
        if (ahead < static_cast<float> (delaySamples) && weight != 0.0f)
        {
            const auto tap = static_cast<size_t> (ahead);
            const auto first = delay.fromOldest (tap);
            const auto second = tap + 1 < static_cast<size_t> (delaySamples) ? delay.fromOldest (tap + 1) : current;
            forecast = mix (first, second, ahead - static_cast<float> (tap));
        }
        const auto dry = delay.next (current);
        const Stereo safety { DistortionEngine::peakSafety (dry.left), DistortionEngine::peakSafety (dry.right) };
        if (weight == 0.0f)
        {
            if (running) channels = {};
            running = false;
            reductionDb = 0.0f;
            return safety;
        }
        running = true;
        const auto drive = input.getNextValue(), limit = ceiling.getNextValue(), linked = link.getNextValue();
        const auto peak = std::max (std::abs (forecast.left), std::abs (forecast.right));
        const auto actualPeak = std::max (std::abs (dry.left), std::abs (dry.right));
        const std::array heads { forecast.left, forecast.right };
        const std::array tails { dry.left, dry.right };
        std::array<float, 2> output {};
        reductionDb = 0.0f;
        for (size_t i = 0; i < channels.size(); ++i)
        {
            auto& channel = channels[i];
            const auto desired = std::min (1.0f, limit / std::max (1.0e-9f, drive * mix (std::abs (heads[i]), peak, linked)));
            if (desired <= channel.held || channel.hold == 0)
            {
                channel.held = desired;
                channel.hold = desired < 1.0f ? static_cast<int> (std::ceil (ahead)) + 1 : 0;
            }
            if (channel.hold > 0) --channel.hold;
            // Approach the forecast before its sample leaves the fixed delay.
            const auto down = std::min (1.0f, 9.0f / (1.0f + ahead));
            channel.gain += (channel.held < channel.gain ? down : release) * (channel.held - channel.gain);
            const auto cap = limit / std::max (1.0e-9f, drive * mix (std::abs (tails[i]), actualPeak, linked));
            const auto applied = std::min ({ channel.gain, cap, 1.0f });
            channel.gain = applied;
            output[i] = tails[i] * drive * applied;
            reductionDb = std::max (reductionDb, -levelDb (mix (1.0f, applied, weight)));
        }
        return mix (safety, { output[0], output[1] }, weight);
    }
}

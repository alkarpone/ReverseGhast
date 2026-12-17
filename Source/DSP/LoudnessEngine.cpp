#include "LoudnessEngine.h"

namespace reverseghast::dsp
{
    void LoudnessMeter::publish (const LoudnessLevels& l) noexcept
    {
        const std::array scalars { l.inputPeak, l.outputPeak, l.rms, l.crest, l.correlation, l.mid, l.side,
                                   l.resonance, l.glue, l.clip, l.limiter, l.limiterInputPeak };
        size_t i = 0;
        for (const auto& range : { juce::Span<const float> (scalars), juce::Span<const float> (l.dynamicEq),
                                   juce::Span<const float> (l.compression) })
            for (float value : range)
                values[i++].store (value, std::memory_order_relaxed);
    }

    LoudnessLevels LoudnessMeter::read() const noexcept
    {
        LoudnessLevels l;
        const std::array scalars { &l.inputPeak, &l.outputPeak, &l.rms, &l.crest, &l.correlation, &l.mid,
                                   &l.side, &l.resonance, &l.glue, &l.clip, &l.limiter, &l.limiterInputPeak };
        size_t i = 0;
        for (auto* value : scalars) *value = values[i++].load (std::memory_order_relaxed);
        for (auto& value : l.dynamicEq) value = values[i++].load (std::memory_order_relaxed);
        for (auto& value : l.compression) value = values[i++].load (std::memory_order_relaxed);
        return l;
    }

    void LoudnessEngine::prepare (double rate, int upstreamLatency)
    {
        equalizer.prepare (rate);
        resonance.prepare (rate);
        multiband.prepare (rate);
        transient.prepare (rate);
        glue.prepare (rate);
        exciter.prepare (rate);
        imager.prepare (rate);
        clipper.prepare (rate);
        limiter.prepare (rate);
        timingDelay.prepare (upstreamLatency);
        subThroughExciter.prepare (exciter.latency());
        average = -std::expm1 (-1.0 / (0.25 * rate));
        peakDecay = std::exp (-1.0 / (0.35 * rate));
        reset();
    }

    void LoudnessEngine::reset() noexcept
    {
        equalizer.reset();
        resonance.reset();
        multiband.reset();
        transient.reset();
        glue.reset();
        exciter.reset();
        imager.reset();
        clipper.reset();
        limiter.reset();
        timingDelay.reset();
        subThroughExciter.reset();
        telemetry = {};
        l2 = r2 = lr = 0.0;
    }

    int LoudnessEngine::latency() const noexcept { return exciter.latency() + clipper.latency() + limiter.latency(); }

    void LoudnessEngine::configure (const LoudnessSettings& s) noexcept
    {
        settings = s;
        equalizer.configure (s.eq);
        resonance.configure (s.resonance);
        multiband.configure (s.multiband);
        transient.configure (s.transient);
        glue.configure (s.glue);
        imager.configure (s.imager);
        limiter.configure (s.limiter);
    }

    void LoudnessEngine::process (const DistortionEngine::StemBlock& input, const TimingChunk& info,
                                  int count, float* left, float* right, KickBassEngine* kick,
                                  const KickBassEngine::Chunk* kickInput, StereoChunk* processedBass) noexcept
    {
        DistortionEngine::Samples sub {};
        for (int i = 0; i < count; ++i)
        {
            const auto timing = timingDelay.next (info[i]);
            auto main = input[i].main;
            auto foundation = input[i].sub;
            const auto peak = std::max (std::abs (main.left + foundation), std::abs (main.right + foundation));
            telemetry.inputPeak = std::max (static_cast<float> (telemetry.inputPeak * peakDecay), peak);
            main = equalizer.next (main);
            main = resonance.next (main, timing.fundamental);
            multiband.process (main, foundation);
            main = transient.next (main, timing.motion);
            main = glue.next (main);
            samples[i] = { std::clamp (finiteSample (main.left), -32.0f, 32.0f),
                           std::clamp (finiteSample (main.right), -32.0f, 32.0f) };
            sub[i] = subThroughExciter.next (foundation);
        }

        exciter.process (samples, count, settings.exciter);
        const auto shapeBass = kick != nullptr && kickInput != nullptr && kick->needsOutput();
        for (int i = 0; i < count; ++i)
        {
            const auto main = imager.next (samples[i]);
            const Stereo combined { main.left + sub[i], main.right + sub[i] };
            if (processedBass != nullptr) (*processedBass)[i] = combined;
            samples[i] = shapeBass ? main : combined;
        }
        if (shapeBass) kick->process (samples, sub, *kickInput, count);

        clipper.process (samples, count, settings.clip);
        const auto blockDecay = static_cast<float> (std::pow (peakDecay, count));
        telemetry.clip = std::max (telemetry.clip * blockDecay, clipper.activity());
        for (int i = 0; i < count; ++i)
        {
            telemetry.limiterInputPeak = std::max ({ static_cast<float> (telemetry.limiterInputPeak * peakDecay),
                                                    std::abs (samples[i].left), std::abs (samples[i].right) });
            const auto x = limiter.next (samples[i]);
            const auto mono = right == nullptr;
            left[i] = mono ? 0.5f * (x.left + x.right) : x.left;
            if (! mono) right[i] = x.right;
            const auto l = static_cast<double> (left[i]);
            const auto r = mono ? l : static_cast<double> (right[i]);
            l2 += average * (l * l - l2);
            r2 += average * (r * r - r2);
            lr += average * (l * r - lr);
            telemetry.outputPeak = std::max ({ static_cast<float> (telemetry.outputPeak * peakDecay),
                                               static_cast<float> (std::abs (l)), static_cast<float> (std::abs (r)) });
            telemetry.limiter = std::max (static_cast<float> (telemetry.limiter * peakDecay), limiter.reduction());
        }
    }

    LoudnessLevels LoudnessEngine::levels() const noexcept
    {
        auto result = telemetry;
        result.dynamicEq = equalizer.gainChanges();
        result.resonance = resonance.reduction();
        result.compression = multiband.reduction();
        result.glue = glue.reduction();
        result.rms = static_cast<float> (std::sqrt (0.5 * (l2 + r2)));
        result.crest = result.rms > 1.0e-8f ? levelDb (result.outputPeak / result.rms) : 0.0f;
        result.mid = static_cast<float> (std::sqrt (std::max (0.0, 0.25 * (l2 + r2 + 2.0 * lr))));
        result.side = static_cast<float> (std::sqrt (std::max (0.0, 0.25 * (l2 + r2 - 2.0 * lr))));
        result.correlation = l2 * r2 > 1.0e-20 ? static_cast<float> (std::clamp (lr / std::sqrt (l2 * r2), -1.0, 1.0)) : 0.0f;
        return result;
    }
}

#include "Oscillator.h"

namespace reverseghast::dsp
{
    namespace
    {
        float wrap (float phase) noexcept
        {
            return phase - std::floor (phase);
        }

        float polyBlep (float phase, float step) noexcept
        {
            if (phase < step)
            {
                const auto x = 1.0f - phase / step;
                return -x * x;
            }
            if (phase > 1.0f - step)
            {
                const auto x = 1.0f - (1.0f - phase) / step;
                return x * x;
            }
            return 0.0f;
        }

        float polyBlamp (float phase, float step) noexcept
        {
            const auto x = 1.0f - std::min (phase, 1.0f - phase) / step;
            return x > 0.0f ? step * x * x * x / 3.0f : 0.0f;
        }
    }

    void Oscillator::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        for (auto* ramp : { &level, &tuning, &phaseOffset, &width, &detune, &spread })
            ramp->reset (rate, 0.005);
        for (auto& ramp : waveWeights)
            ramp.reset (rate, 0.005);
        for (auto& lane : lanes)
        {
            lane.weight.reset (rate, 0.005);
            lane.position.reset (rate, 0.005);
        }
        reset();
    }

    void Oscillator::resetLanes() noexcept
    {
        for (size_t i = 0; i < lanes.size(); ++i)
        {
            lanes[i].phase = 0.0;
            lanes[i].noise = seed + static_cast<std::uint32_t> (i) * 0x9e3779b9u;
        }
    }

    void Oscillator::reset() noexcept
    {
        configured = false;
        resetLanes();
    }

    void Oscillator::configure (const OscillatorSettings& nextSettings) noexcept
    {
        settings = nextSettings;
        const auto set = [this] (Ramp& ramp, float target)
        {
            if (configured)
                ramp.setTargetValue (target);
            else
                ramp.setCurrentAndTargetValue (target);
        };

        set (level, settings.level);
        set (tuning, settings.tuning);
        // Take the shortest path when automating a circular phase control.
        const auto currentPhase = phaseOffset.getCurrentValue();
        const auto offset = settings.phase + std::round (currentPhase - settings.phase);
        set (phaseOffset, configured ? offset : settings.phase);
        set (width, settings.pulseWidth);
        set (detune, settings.detune);
        set (spread, settings.spread);
        for (size_t i = 0; i < waveWeights.size(); ++i)
            set (waveWeights[i], i == static_cast<size_t> (settings.wave) ? 1.0f : 0.0f);

        const auto count = juce::jlimit (1, maxVoices, settings.voices);
        for (int i = 0; i < maxVoices; ++i)
        {
            auto& lane = lanes[static_cast<size_t> (i)];
            set (lane.weight, i < count ? 1.0f / static_cast<float> (count) : 0.0f);
            if (i < count)
                set (lane.position, count == 1 ? 0.0f : 2.0f * static_cast<float> (i)
                                                            / static_cast<float> (count - 1) - 1.0f);
        }
        configured = true;
    }

    void Oscillator::retrigger (bool overlapping) noexcept
    {
        if (! settings.phaseReset || (overlapping && ! settings.resetOnRetrigger))
            return;

        phaseOffset.setCurrentAndTargetValue (settings.phase);
        resetLanes();
    }

    float Oscillator::render (Wave wave, Lane& lane, float phase, float step, float pulseWidth) noexcept
    {
        switch (wave)
        {
            case Wave::sine:
                return std::sin (juce::MathConstants<float>::twoPi * phase);
            case Wave::triangle:
                return 1.0f - 4.0f * std::abs (phase - 0.5f)
                       + 4.0f * (polyBlamp (phase, step) - polyBlamp (wrap (phase + 0.5f), step));
            case Wave::saw:
                return 2.0f * phase - 1.0f - polyBlep (phase, step);
            case Wave::square:
            case Wave::pulse:
            {
                const auto duty = wave == Wave::square ? 0.5f : pulseWidth;
                const auto raw = (phase < duty ? 1.0f : -1.0f)
                                 + polyBlep (phase, step) - polyBlep (wrap (phase - duty), step);
                return (raw - (2.0f * duty - 1.0f)) / (2.0f * std::max (duty, 1.0f - duty));
            }
            case Wave::noise:
                lane.noise ^= lane.noise << 13;
                lane.noise ^= lane.noise >> 17;
                lane.noise ^= lane.noise << 5;
                return static_cast<float> (lane.noise >> 8) * (2.0f / 16777216.0f) - 1.0f;
            case Wave::count:
                break;
        }
        return 0.0f;
    }

    Stereo Oscillator::next (float midiPitch, const OscillatorModulation& mod) noexcept
    {
        const auto gain = std::clamp (level.getNextValue() + mod.level, 0.0f, 1.0f);
        const auto offset = phaseOffset.getNextValue() + mod.phase;
        const auto pulseWidth = mod.width == 0 ? width.getNextValue() : std::clamp (width.getNextValue() + mod.width, 0.05f, 0.95f);
        const auto detuning = std::clamp (detune.getNextValue() + mod.detune, 0.0f, 0.6f);
        const auto stereo = std::clamp (spread.getNextValue() + mod.spread, 0.0f, 1.0f);
        const auto frequencyPerSample = (440.0 / rate) * std::exp2 ((midiPitch + (tuning.getNextValue() + mod.tuning) - 69.0f) / 12.0f);

        std::array<float, static_cast<size_t> (Wave::count)> weights;
        for (size_t i = 0; i < weights.size(); ++i)
            weights[i] = waveWeights[i].getNextValue();

        Stereo result;
        for (auto& lane : lanes)
        {
            const auto position = lane.position.getNextValue();
            const auto weight = lane.weight.getNextValue();
            if (weight == 0.0f)
                continue;

            const auto step = std::min (0.45, frequencyPerSample * std::exp2 (position * detuning / 12.0f));
            const auto phase = wrap (static_cast<float> (lane.phase) + offset);
            lane.phase += step;
            lane.phase -= std::floor (lane.phase);
            if (gain == 0.0f)
                continue;

            float value = 0.0f;
            for (size_t i = 0; i < weights.size(); ++i)
                if (weights[i] > 0.0f)
                    value += weights[i] * render (static_cast<Wave> (i), lane, phase, static_cast<float> (step), pulseWidth);

            const auto sample = value * gain * weight;
            const auto pan = position * stereo;
            result.left  += sample * (1.0f - std::max (0.0f, pan));
            result.right += sample * (1.0f + std::min (0.0f, pan));
        }
        return result;
    }
}

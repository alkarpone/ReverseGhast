#include "ClipperProcessor.h"

namespace reverseghast::dsp
{
    double ClipperProcessor::softClip (double sample, double ceiling, double kneeFraction) noexcept
    {
        if (! std::isfinite (sample))
            return 0.0;

        ceiling = juce::jlimit (0.000001, 1.0, ceiling);
        const auto knee = ceiling * std::clamp (kneeFraction, 0.001, 0.999);
        const auto span = ceiling - knee;
        const auto magnitude = std::abs (sample);
        if (magnitude <= knee)
            return sample;

        // Unity slope at the knee and a smooth asymptote at +/-ceiling.
        return std::copysign (knee + span * std::tanh ((magnitude - knee) / span), sample);
    }

    void ClipperProcessor::prepare (const juce::dsp::ProcessSpec& spec)
    {
        for (auto* smoother : { &inputGain, &outputGain, &wetMix, &threshold, &enabledMix })
            smoother->reset (spec.sampleRate, 0.03);
        reset();
    }

    void ClipperProcessor::reset() noexcept
    {
        inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (settings.inputDb));
        outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (settings.outputDb));
        wetMix.setCurrentAndTargetValue (settings.mixPercent / 100.0f);
        threshold.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (settings.thresholdDb));
        enabledMix.setCurrentAndTargetValue (settings.enabled ? 1.0f : 0.0f);
    }

    void ClipperProcessor::setParameters (const Settings& parameters) noexcept
    {
        settings = parameters;
        settings.inputDb = juce::jlimit (-24.0f, 24.0f, parameters.inputDb);
        settings.outputDb = juce::jlimit (-24.0f, 12.0f, parameters.outputDb);
        settings.mixPercent = juce::jlimit (0.0f, 100.0f, parameters.mixPercent);
        settings.thresholdDb = juce::jlimit (-24.0f, 0.0f, parameters.thresholdDb);
        inputGain.setTargetValue (juce::Decibels::decibelsToGain (settings.inputDb));
        outputGain.setTargetValue (juce::Decibels::decibelsToGain (settings.outputDb));
        wetMix.setTargetValue (settings.mixPercent / 100.0f);
        threshold.setTargetValue (juce::Decibels::decibelsToGain (settings.thresholdDb));
        enabledMix.setTargetValue (settings.enabled ? 1.0f : 0.0f);
    }

    void ClipperProcessor::process (juce::AudioBuffer<float>& buffer) noexcept
    {
        juce::ScopedNoDenormals noDenormals;
        const auto samples = buffer.getNumSamples();
        if (! settings.enabled && ! enabledMix.isSmoothing() && enabledMix.getCurrentValue() == 0.0f)
        {
            inputGain.skip (samples);
            outputGain.skip (samples);
            wetMix.skip (samples);
            threshold.skip (samples);
            return; // Preserve old presets and bypassed audio exactly.
        }

        for (int n = 0; n < samples; ++n)
        {
            const auto input = (double) inputGain.getNextValue();
            const auto output = (double) outputGain.getNextValue();
            const auto amount = (double) wetMix.getNextValue();
            const auto ceiling = (double) threshold.getNextValue();
            const auto active = (double) enabledMix.getNextValue();

            if (! settings.enabled && active == 0.0)
                continue;

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            {
                const auto original = (double) buffer.getSample (ch, n);
                const auto dry = std::isfinite (original) ? original : 0.0;
                const auto driven = dry * input;
                const auto clipped = softClip (driven, ceiling);
                const auto mixed = ((1.0 - amount) * driven + amount * clipped) * output;
                const auto faded = (1.0 - active) * dry + active * mixed;
                // Output gain, dry blend and the bypass ramp cannot exceed 0 dBFS while active.
                buffer.setSample (ch, n, (float) juce::jlimit (-1.0, 1.0, faded));
            }
        }
    }
}

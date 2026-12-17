#include "SynthFilter.h"

namespace reverseghast::dsp
{
    void SynthFilter::prepare (double rate) noexcept
    {
        using Type = juce::dsp::StateVariableTPTFilterType;
        filters[0].setType (Type::lowpass);
        filters[1].setType (Type::highpass);
        filters[2].setType (Type::bandpass);
        for (auto& filter : filters)
            filter.prepare ({ rate, 1, 2 });
        for (auto& weight : weights)
            weight.reset (rate, 0.005);
        for (auto* ramp : { &cutoffOctaves, &resonance, &keyTracking, &envelopeOctaves })
            ramp->reset (rate, 0.010);
        maxCutoff = static_cast<float> (rate * 0.45);
        reset();
    }

    void SynthFilter::reset() noexcept
    {
        for (auto& filter : filters)
            filter.reset();
        lastCutoff = lastResonance = 0.0f;
        configured = false;
    }

    void SynthFilter::configure (const FilterSettings& settings) noexcept
    {
        const auto set = [this] (auto& ramp, float target)
        {
            if (configured)
                ramp.setTargetValue (target);
            else
                ramp.setCurrentAndTargetValue (target);
        };
        for (size_t i = 0; i < weights.size(); ++i)
            set (weights[i], i == static_cast<size_t> (settings.mode) ? 1.0f : 0.0f);
        set (cutoffOctaves, std::log2 (settings.cutoff));
        set (resonance, settings.resonance);
        set (keyTracking, settings.keyTracking);
        set (envelopeOctaves, settings.envelopeOctaves);
        configured = true;
    }

    Stereo SynthFilter::next (Stereo input, float midiPitch, float envelope) noexcept
    {
        const auto octaves = cutoffOctaves.getNextValue()
                             + keyTracking.getNextValue() * (midiPitch - 48.0f) / 12.0f
                             + envelopeOctaves.getNextValue() * envelope;
        const auto cutoff = juce::jlimit (15.0f, maxCutoff, std::exp2 (octaves));
        const auto q = resonance.getNextValue();
        for (auto& filter : filters)
        {
            if (cutoff != lastCutoff)
                filter.setCutoffFrequency (cutoff);
            if (q != lastResonance)
                filter.setResonance (q);
        }
        lastCutoff = cutoff;
        lastResonance = q;

        const auto bypass = weights.back().getNextValue();
        Stereo output { input.left * bypass, input.right * bypass };
        // All responses keep running so a mode change can crossfade from valid history.
        for (size_t i = 0; i < filters.size(); ++i)
        {
            const auto weight = weights[i].getNextValue();
            output.left  += weight * filters[i].processSample (0, input.left);
            output.right += weight * filters[i].processSample (1, input.right);
        }
        return output;
    }
}

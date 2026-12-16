#include "PhaserFilterProcessor.h"

namespace reverseghast::dsp
{
    PhaserFilterProcessor::Bank PhaserFilterProcessor::makeBank (const Settings& p, double sr, float modulation) noexcept
    {
        using Factory = juce::dsp::IIR::ArrayCoefficients<double>;
        Bank bank;
        for (auto& c : bank)
            c = { 1, 0, 0, 1, 0, 0 };

        const auto res = juce::jlimit (0.0, 1.0, (double) p.resonance / 100.0);
        const auto spacing = juce::jlimit (0.25, 3.0, (double) p.spread);
        const auto base = (double) p.centreHz * std::exp2 (juce::jlimit (-1.0f, 1.0f, modulation)
                                                        * juce::jlimit (0.0f, 1.0f, p.motion / 100.0f) * 2.0f);
        const auto frequency = [=] (double offset)
        {
            return juce::jlimit (20.0, juce::jmin (20000.0, sr * 0.45), base * std::exp2 (offset * spacing));
        };
        const auto notch = [&] (int index, double offset, double amount, double q)
        {
            auto c = Factory::makeNotch (sr, frequency (offset), q);
            amount *= juce::jlimit (0.0, 1.0, (double) p.depth / 100.0);
            // A dry/notch blend controls each cut independently, especially the Focus flanks.
            for (size_t i = 0; i < 3; ++i)
                c[i] = amount * c[i] + (1.0 - amount) * c[i + 3];
            bank[(size_t) index] = c;
        };
        const auto peak = [&] (int index, double offset, double weight, double q)
        {
            bank[(size_t) index] = Factory::makePeakFilter (sr, frequency (offset), q,
                                                           juce::Decibels::decibelsToGain (res * 18.0 * weight));
        };
        const auto q = 2.5 + res * 4.0;
        switch (juce::jlimit (0, 3, p.shape))
        {
            case 0: // Reference 1: three evenly spaced cuts, trailing resonances and a broad high peak.
                notch (0, -1.5, 1.0, q); notch (1, 0, 1.0, q); notch (2, 1.5, 1.0, q);
                peak (3, -1.12, 0.6, q); peak (4, 0.38, 0.6, q); peak (5, 1.88, 0.4, q);
                peak (6, 3.5, 1.0, 0.7);
                break;
            case 1: // Reference 2: uneven spacing and widths, stronger middle resonance.
                notch (0, -2.1, 0.95, q); notch (1, -0.15, 0.9, q * 0.6); notch (2, 0.85, 1.0, q);
                peak (3, -1.55, 0.75, q * 0.6); peak (4, 0.35, 1.0, q);
                peak (5, 2.0, 0.4, 1.0); peak (6, 3.3, 0.8, 0.8);
                break;
            case 2: // Reference 3: deep centre cut, shallower sides and a broad upper peak.
                notch (0, -1.5, 0.65, q); notch (1, 0, 1.0, q); notch (2, 1.5, 0.7, q);
                peak (3, -0.85, 0.35, q * 0.7); peak (4, 0.85, 0.35, q * 0.7);
                peak (6, 2.4, 1.0, 0.9);
                break;
            case 3: // Reference 4: a single deep cut followed by a broad resonant peak.
                notch (0, -0.75, 1.0, q);
                peak (6, 1.1, 1.0, 1.0 + res);
                break;
        }

        for (auto& c : bank)
        {
            const auto a0 = c[3];
            for (auto& value : c)
                value /= a0;
        }
        return bank;
    }

    double PhaserFilterProcessor::responseDb (const Bank& bank, double frequency, double sr, float amount) noexcept
    {
        const auto z = std::polar (1.0, -juce::MathConstants<double>::twoPi * frequency / sr);
        std::complex<double> wet (1.0, 0.0);
        for (const auto& c : bank)
            wet *= (c[0] + c[1] * z + c[2] * z * z) / (1.0 + c[4] * z + c[5] * z * z);
        const auto blend = juce::jlimit (0.0, 1.0, (double) amount / 100.0);
        return juce::Decibels::gainToDecibels (juce::jmax (1.0e-8, std::abs (1.0 + blend * (wet - 1.0))));
    }

    double PhaserFilterProcessor::Section::tick (double x, size_t ch) noexcept
    {
        // Topology-preserving state variable form: the integrator states retain their
        // meaning during a sweep, unlike direct-form delay states with changing coefficients.
        const auto v3 = x - s2[ch];
        const auto v1 = a1 * s1[ch] + a2 * v3;
        const auto v2 = s2[ch] + a2 * s1[ch] + a3 * v3;
        s1[ch] = 2.0 * v1 - s1[ch];
        s2[ch] = 2.0 * v2 - s2[ch];
        return x + bandGain * v1;
    }

    void PhaserFilterProcessor::Section::setCoefficients (const Coefficients& coefficients) noexcept
    {
        c = coefficients;
        const auto denominator = 1.0 - c[4] + c[5];
        const auto g = std::sqrt (juce::jmax (1.0e-15, (1.0 + c[4] + c[5]) / denominator));
        const auto k = 2.0 * (1.0 - c[5]) / (g * denominator);
        bandGain = 2.0 * (c[0] - c[2]) / (g * denominator) - k;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void PhaserFilterProcessor::prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        for (auto* smoother : { &centre, &spread, &resonance, &depth, &rate, &motion, &mix })
            smoother->reset (sampleRate, 0.03);
        reset();
    }

    void PhaserFilterProcessor::reset() noexcept
    {
        for (auto& section : sections)
            section.reset();
        centre.setCurrentAndTargetValue (settings.centreHz);
        spread.setCurrentAndTargetValue (settings.spread);
        resonance.setCurrentAndTargetValue (settings.resonance);
        depth.setCurrentAndTargetValue (settings.depth);
        rate.setCurrentAndTargetValue (settings.rateHz);
        motion.setCurrentAndTargetValue (settings.motion);
        mix.setCurrentAndTargetValue (settings.enabled ? settings.mix / 100.0f : 0.0f);
        activeShape = settings.shape;
        phase = 0;
        modulationValue = 0;
        controlCountdown = 0;
    }

    void PhaserFilterProcessor::setParameters (const Settings& p) noexcept
    {
        settings = p;
        settings.shape = juce::jlimit (0, 3, p.shape);
        centre.setTargetValue (juce::jlimit (20.0f, 20000.0f, p.centreHz));
        spread.setTargetValue (juce::jlimit (0.25f, 3.0f, p.spread));
        resonance.setTargetValue (juce::jlimit (0.0f, 100.0f, p.resonance));
        depth.setTargetValue (juce::jlimit (0.0f, 100.0f, p.depth));
        rate.setTargetValue (juce::jlimit (0.05f, 10.0f, p.rateHz));
        motion.setTargetValue (juce::jlimit (0.0f, 100.0f, p.motion));
        settings.mix = juce::jlimit (0.0f, 100.0f, p.mix);
        mix.setTargetValue (settings.enabled && activeShape == settings.shape ? settings.mix / 100.0f : 0.0f);
    }

    void PhaserFilterProcessor::process (juce::AudioBuffer<float>& buffer) noexcept
    {
        juce::ScopedNoDenormals noDenormals;
        const auto channels = juce::jmin (2, buffer.getNumChannels());
        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            if (activeShape != settings.shape && ! mix.isSmoothing())
            {
                activeShape = settings.shape;
                for (auto& section : sections)
                    section.reset();
                mix.setTargetValue (settings.enabled ? settings.mix / 100.0f : 0.0f);
                controlCountdown = 0;
            }

            auto smoothed = settings;
            smoothed.shape = activeShape;
            smoothed.centreHz = centre.getNextValue();
            smoothed.spread = spread.getNextValue();
            smoothed.resonance = resonance.getNextValue();
            smoothed.depth = depth.getNextValue();
            smoothed.motion = motion.getNextValue();
            phase += rate.getNextValue() / sampleRate;
            if (phase >= 1.0)
                phase -= 1.0;
            const auto amount = mix.getNextValue();
            if (--controlCountdown <= 0)
            {
                controlCountdown = 32;
                modulationValue = (float) std::sin (phase * juce::MathConstants<double>::twoPi);
                if (amount > 0.0f)
                {
                    const auto bank = makeBank (smoothed, sampleRate, modulationValue);
                    for (size_t i = 0; i < sections.size(); ++i)
                        sections[i].setCoefficients (bank[i]);
                }
            }

            if (amount == 0.0f)
                continue; // Exact pass-through when disabled or Mix is zero.
            for (int ch = 0; ch < channels; ++ch)
            {
                const auto dry = buffer.getSample (ch, n);
                double wet = dry;
                for (auto& section : sections)
                    wet = section.tick (wet, (size_t) ch);
                if (! std::isfinite (wet))
                {
                    for (auto& section : sections)
                        section.reset();
                    wet = dry;
                }
                buffer.setSample (ch, n, (float) (dry + (wet - dry) * amount));
            }
        }
    }
}

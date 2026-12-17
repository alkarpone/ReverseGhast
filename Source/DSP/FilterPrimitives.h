#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <complex>

namespace reverseghast::dsp
{
    enum class ToneFilter { highPass, lowPass, lowShelf, peak, highShelf, notch, bandPass };

    struct BiquadCoefficients
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

        static BiquadCoefficients make (ToneFilter type, double rate, double hz,
                                        double q, double linearGain = 1.0) noexcept
        {
            using Design = juce::dsp::IIR::ArrayCoefficients<double>;
            hz = std::clamp (hz, 10.0, rate * 0.45);
            q = std::clamp (q, 0.15, 24.0);
            std::array<double, 6> c {};
            switch (type)
            {
                case ToneFilter::highPass:  c = Design::makeHighPass (rate, hz, q); break;
                case ToneFilter::lowPass:   c = Design::makeLowPass (rate, hz, q); break;
                case ToneFilter::lowShelf:  c = Design::makeLowShelf (rate, hz, q, linearGain); break;
                case ToneFilter::peak:      c = Design::makePeakFilter (rate, hz, q, linearGain); break;
                case ToneFilter::highShelf: c = Design::makeHighShelf (rate, hz, q, linearGain); break;
                case ToneFilter::notch:     c = Design::makeNotch (rate, hz, q); break;
                case ToneFilter::bandPass:  c = Design::makeBandPass (rate, hz, q); break;
            }
            return { c[0] / c[3], c[1] / c[3], c[2] / c[3], c[4] / c[3], c[5] / c[3] };
        }

        std::complex<double> response (double hz, double rate) const noexcept
        {
            const auto z = std::polar (1.0, -juce::MathConstants<double>::twoPi * hz / rate);
            return (b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z);
        }
    };

    // Signal history stays meaningful when the coefficients change.
    struct BiquadHistory
    {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        float next (float x, const BiquadCoefficients& c) noexcept
        {
            const auto y = c.b0 * x + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return static_cast<float> (y);
        }
    };
}

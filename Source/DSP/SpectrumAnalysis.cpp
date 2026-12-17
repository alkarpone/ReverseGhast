#include "SpectrumAnalysis.h"

namespace reverseghast::dsp
{
    void SpectrumAnalysis::reset() noexcept
    {
        fifoIndex = 0;
        magnitudesDb.fill (minDb - 12.0f);
        smoothedMagnitudesDb.fill (minDb);
        smoothingInitialised = false;
    }

    void SpectrumAnalysis::pushSample (float sample) noexcept
    {
        fifoAccumulator[(size_t) fifoIndex++] = sample;

        if (fifoIndex != fftSize)
            return;

        fifoIndex = 0;
        std::copy (fifoAccumulator.begin(), fifoAccumulator.end(), fftData.begin());
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        for (int bin = 0; bin < numBins; ++bin)
        {
            const auto magnitude = fftData[(size_t) bin] / (float) fftSize;
            magnitudesDb[(size_t) bin] = juce::Decibels::gainToDecibels (magnitude, minDb - 12.0f);
        }

        constexpr float smoothingCoeff = 0.35f;
        if (! smoothingInitialised)
        {
            smoothedMagnitudesDb = magnitudesDb;
            smoothingInitialised = true;
        }
        else
        {
            for (int bin = 0; bin < numBins; ++bin)
            {
                auto& smoothed = smoothedMagnitudesDb[(size_t) bin];
                smoothed += (magnitudesDb[(size_t) bin] - smoothed) * smoothingCoeff;
            }
        }
    }
}

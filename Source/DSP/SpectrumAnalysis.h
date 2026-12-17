#pragma once

#include <array>
#include <juce_dsp/juce_dsp.h>

namespace reverseghast::dsp
{
    // The consumer owns this object. FFT work belongs off the audio thread.
    class SpectrumAnalysis
    {
    public:
        static constexpr int fftOrder = 11;
        static constexpr int fftSize = 1 << fftOrder;
        static constexpr int numBins = fftSize / 2;

        void pushSample (float sample) noexcept;
        void reset() noexcept;
        const std::array<float, numBins>& rawMagnitudesDb() const noexcept { return magnitudesDb; }
        const std::array<float, numBins>& getMagnitudesDb() const noexcept { return smoothedMagnitudesDb; }

    private:
        static constexpr float minDb = -48.0f;
        juce::dsp::FFT fft { fftOrder };
        juce::dsp::WindowingFunction<float> window { fftSize, juce::dsp::WindowingFunction<float>::hann };
        std::array<float, fftSize * 2> fftData {};
        std::array<float, fftSize> fifoAccumulator {};
        int fifoIndex = 0;
        std::array<float, numBins> magnitudesDb {};
        std::array<float, numBins> smoothedMagnitudesDb = []
        {
            std::array<float, numBins> initial {};
            initial.fill (minDb);
            return initial;
        }();
        bool smoothingInitialised = false;
    };
}

#pragma once

#include <juce_dsp/juce_dsp.h>
#include <complex>

namespace reverseghast::dsp
{
    /** Resonant phaser-style voicings: phase-cancelling notches and adjacent peaks.
        The same coefficient builder is used by DSP, the response preview and tests. */
    class PhaserFilterProcessor
    {
    public:
        struct Settings
        {
            int shape = 0;
            float centreHz = 900.0f, spread = 1.0f, resonance = 35.0f, depth = 100.0f;
            float rateHz = 0.35f, motion = 0.0f, mix = 100.0f;
            bool enabled = false;
        };

        using Coefficients = std::array<double, 6>;
        using Bank = std::array<Coefficients, 7>;

        static Bank makeBank (const Settings&, double sampleRate, float modulation) noexcept;
        static double responseDb (const Bank&, double frequency, double sampleRate, float mix) noexcept;

        void prepare (const juce::dsp::ProcessSpec&);
        void reset() noexcept;
        void setParameters (const Settings&) noexcept;
        void process (juce::AudioBuffer<float>&) noexcept;
        float getModulation() const noexcept { return modulationValue; }

    private:
        struct Section
        {
            Coefficients c { 1, 0, 0, 1, 0, 0 };
            double a1 = 0.25, a2 = 0.25, a3 = 0.25, bandGain = 0;
            std::array<double, 2> s1 {}, s2 {};
            void setCoefficients (const Coefficients&) noexcept;
            double tick (double x, size_t channel) noexcept;
            void reset() noexcept { s1.fill (0); s2.fill (0); }
        };

        std::array<Section, 7> sections;
        Settings settings;
        juce::SmoothedValue<float> centre, spread, resonance, depth, rate, motion, mix;
        double sampleRate = 44100.0, phase = 0.0;
        float modulationValue = 0.0f;
        int activeShape = 0, controlCountdown = 0;
    };
}

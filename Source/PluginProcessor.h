#pragma once

#include "Modulation.h"
#include "PatchVariation.h"
#include "DSP/MeteringData.h"
#include "DSP/LoudnessEngine.h"
#include "DSP/MonoVoice.h"
#include "DSP/SpectrumFifo.h"

namespace reverseghast
{
    class PluginProcessor final : public juce::AudioProcessor
    {
    public:
        PluginProcessor();

        void prepareToPlay (double, int) override;
        void releaseResources() override {}
        void reset() override;
        bool isBusesLayoutSupported (const BusesLayout&) const override;
        juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &vst3Extensions; }
        using AudioProcessor::processBlock;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override { return true; }
        const juce::String getName() const override { return JucePlugin_Name; }
        bool acceptsMidi() const override { return JucePlugin_WantsMidiInput != 0; }
        bool producesMidi() const override { return JucePlugin_ProducesMidiOutput != 0; }
        bool isMidiEffect() const override { return JucePlugin_IsMidiEffect != 0; }
        double getTailLengthSeconds() const override;

        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}

        void getStateInformation (juce::MemoryBlock&) override;
        void setStateInformation (const void*, int) override;

        juce::AudioProcessorValueTreeState& parameterState() noexcept { return parameters; }
        const dsp::MeteringData& metering() const noexcept { return meter; }
        dsp::SpectrumFifo& waveformData() noexcept { return waveform; }
        dsp::LoudnessLevels loudnessLevels() const noexcept { return loudnessMeter.read(); }
        dsp::DistortionLevels distortionLevels() const noexcept;
        double analysisRate() const noexcept { return currentSampleRate.load (std::memory_order_relaxed); }
        double tempo() const noexcept { return currentTempo.load (std::memory_order_relaxed); }
        dsp::KickBassEngine& kickBass() noexcept { return kick; }
        mod::Engine& modulationEngine() noexcept { return modulation; }
        smart::PatchVariation& patchVariation() noexcept { return variation; }

    private:
        struct Vst3Extensions final : juce::VST3ClientExtensions
        {
            bool getPluginHasMainInput() const override { return false; }
        } vst3Extensions;
        juce::AudioProcessorValueTreeState parameters;
        ParameterReader parameterReader;
        mod::Engine modulation;
        smart::PatchVariation variation { *this };
        static_assert (mod::Engine::tapDelay >= dsp::DistortionEngine::chunkSize);
        mod::SourceBank::Taps detectorTaps {};
        std::array<dsp::Stereo, mod::Engine::tapDelay> distortedTap {}, processedTap {};
        dsp::StereoChunk processedScratch {};
        unsigned tapCursor = 0;
        int controlRemaining = 0;
        bool hadDistortedTap = false, hadProcessedTap = false;
        dsp::MonoVoice voice;
        dsp::DistortionEngine distortion;
        dsp::LoudnessEngine loudness;
        dsp::KickBassEngine kick;
        dsp::KickBassEngine::Chunk kickInput {};
        dsp::LoudnessMeter loudnessMeter;
        dsp::DistortionEngine::StemBlock stems {};
        dsp::LoudnessEngine::TimingChunk timing {};
        dsp::DistortionEngine::Inputs distortionInput {};
        dsp::DistortionEngine::Samples masterGain {};
        dsp::MeteringData meter;
        dsp::SpectrumFifo waveform;
        std::atomic<float> compensation { 0.0f };
        std::array<std::atomic<float>, 3> bandPeaks {};
        std::atomic<float> currentSampleRate { 48000.0f };
        std::atomic<float> currentTempo { 120.0f };
        bool prepared = false, hostWasPlaying = false, pendingKickMidi = false;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
    };
}

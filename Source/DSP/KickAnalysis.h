#pragma once

#include "KickSettings.h"
#include "SpectrumAnalysis.h"
#include "FilterPrimitives.h"
#include <mutex>

namespace reverseghast::dsp
{
    struct KickAnalysisFrame
    {
        float kick = 0, bass = 0, combined = 0, reverse = 0, duck = 0, fundamental = 0;
        bool trigger = false;
        float gainReductionDb = 0;
    };

    struct KickAnalysisView
    {
        static constexpr size_t waveSize = 512, spectrumSize = 512, bands = 5;
        std::array<KickAnalysisFrame, waveSize> waveform {};
        std::array<float, spectrumSize> kickDb {}, bassDb {}, overlap {};
        float binHz = 0, kickFundamental = 0, bassFundamental = 0;
        float kickPeak = 0, bassPeak = 0, kickRms = 0, bassRms = 0;
        float lowKickRms = 0, lowBassRms = 0, relativeDb = 0, correlation = 0;
        float suggestedMs = 0, suggestedCorrelation = 0, captureCorrelation = 0, captureDelay = 0;
        bool hasSuggestion = false, capturing = false, captured = false, suggestInvert = false, captureInverted = false;
    };

    class KickAnalysis final : private juce::Thread
    {
    public:
        using Scores = std::array<float, KickAnalysisView::bands>;
        KickAnalysis();
        ~KickAnalysis() override;
        void prepare (double);
        void reset() noexcept;
        void push (const KickAnalysisFrame*, int, const KickSettings::Spectrum&, const KickSettings::Phase&) noexcept;
        void capture() noexcept { captureRequest.fetch_add (1, std::memory_order_relaxed); }
        KickAnalysisView view() const;
        bool readScores (unsigned& previous, Scores&, float low, float high) const noexcept;
        static Scores frequencies (float low, float high) noexcept;
    private:
        using Frame = KickAnalysisFrame;
        static constexpr int packetSize = 128, capacity = 192;
        struct Packet
        {
            std::array<Frame, packetSize> frames;
            KickSettings::Spectrum spectrum;
            KickSettings::Phase phase;
            int count = 0;
            unsigned serial = 0, generation = 0;
        };
        void run() override;
        void publish (const Scores&, float low, float high, unsigned generation) noexcept;

        double rate = 48000;
        juce::AbstractFifo queue { capacity };
        std::vector<Packet> packets;
        unsigned serial = 0, captureAtPrepare = 0;
        std::atomic<unsigned> scoreSequence { 0 }, captureRequest { 0 }, generation { 0 }, scoreGeneration { 0 };
        std::array<std::atomic<float>, KickAnalysisView::bands> scores {};
        std::atomic<float> publishedLow { 0 }, publishedHigh { 0 };
        mutable std::mutex viewMutex;
        KickAnalysisView latest;
        unsigned viewGeneration = 0;
    };
}

#pragma once

#include "KickAnalysis.h"
#include "KickPreview.h"
#include "KickTiming.h"
#include "LoudnessOutput.h"
#include "ThreeBandCrossover.h"

namespace reverseghast::dsp
{
    struct KickLevels
    {
        float sidePeak = 0, sideRms = 0, fixedDb = 0, adaptiveDb = 0, appliedDb = 0, spectralDb = 0;
        std::array<float, 3> bands {};
        unsigned triggers = 0;
    };

    class KickBassEngine
    {
    public:
        struct Frame
        {
            Stereo external, preview, audible, monitorKick, rawPreview;
            float mainReduction = 0, subReduction = 0, envelope = 0, fundamental = 0;
            bool trigger = false, analysisTrigger = false;
        };
        using Chunk = std::array<Frame, DistortionEngine::chunkSize>;
        void prepare (double, int alignmentLatency);
        void reset() noexcept;
        bool begin (const KickSettings&, const KickClock&, int count, bool hasSidechain, bool modulationTrigger = false) noexcept;
        void updateControls (const KickSettings&, double bpm) noexcept;
        bool next (Frame&, int offset, Stereo external, bool midiTrigger) noexcept;
        void process (StereoChunk&, const DistortionEngine::Samples& sub, const Chunk&, int count) noexcept;
        void finish() noexcept;
        bool previewAvailable() const noexcept { return previewAvailableForBlock; }
        bool needsInput() const noexcept { return activeInput; }
        bool needsOutput() const noexcept { return activeOutput; }
        void audition() noexcept { playRequest.store (true, std::memory_order_relaxed); }
        KickLevels levels() const noexcept;
        KickSampleStore& samples() noexcept { return sampleStore; }
        KickAnalysis& analysis() noexcept { return analyzer; }

    private:
        struct Band
        {
            void configure (const KickSettings::Band&, bool enabled, double rate) noexcept;
            float next (float detector, bool pulse) noexcept;
            float threshold = 0, attack = 1, release = 1, value = 0, sustained = 0, depth = 0;
            float attackLevel = 0, smoothed = 0, smoothing = 0;
            int hold = 0, remaining = 0;
            DuckCurve curve = DuckCurve::linear;
            BandDetector source = BandDetector::broadband;
        };

        Stereo multiband (Stereo, const Frame&, float wet) noexcept;
        void configureCrossovers (int samples) noexcept;
        void prepareSpectral (int count) noexcept;
        Stereo spectral (Stereo) noexcept;
        DistortionEngine::Stems alignBass (Stereo, float) noexcept;

        double rate = 48000;
        KickSettings settings;
        KickDetector externalDetector, previewDetector;
        VolumeShaper fixed;
        AdaptiveDuck adaptive;
        RhythmGrid grid;
        KickSampleStore sampleStore;
        KickPreview preview;
        KickAnalysis analyzer;
        FixedDelay<Frame> alignment;
        std::vector<DistortionEngine::Stems> fineLine;
        size_t fineWrite = 0;
        Ramp delay, polarity, inputGain, audible, bandWet, adaptBlend, mainWeight, subWeight;
        ThreeBandCrossover mainSplit, detectorSplit;
        std::array<Band, 3> bands;
        float lowHz = 0, highHz = 0, crossoverSlew = 0;
        std::array<float, 2> crossTarget {};
        KickAnalysis::Scores scores {}, centres {}, targetCentres {}, cuts {}, requestedCuts {};
        std::array<BiquadCoefficients, KickAnalysisView::bands> eq;
        std::array<std::array<BiquadHistory, 2>, KickAnalysisView::bands> eqHistory;
        unsigned lastScores = 0;
        int scoresAge = 0, spectralTick = 0, spectralActive = 0;
        float cutAttack = 0, cutRelease = 0, spectralMax = 0, spectralCeiling = 0, spectralSlew = 0;
        float previewRoute = 0;
        KickLevels telemetry;
        Follower sideSquare;
        float peakDecay = 0, rmsSlew = 0;
        bool fresh = true, activeInput = false, activeOutput = false, listen = false;
        bool gridNeeded = false, manual = false, sideConnected = false, adaptiveUsesPreview = false;
        bool forceTrigger = false, previewAvailableForBlock = false;
        int drain = 0, inputLatency = 0, blockSize = 0;
        std::atomic<bool> playRequest { false };
        std::array<std::atomic<float>, 9> levelValues {};
        std::atomic<unsigned> triggerCount { 0 };
    };
}

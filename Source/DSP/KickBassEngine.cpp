#include "KickBassEngine.h"

namespace reverseghast::dsp
{
    namespace
    {
        float peak (Stereo x) noexcept { return std::max (std::abs (x.left), std::abs (x.right)); }
        float mono (Stereo x) noexcept { return 0.5f * (x.left + x.right); }
        float reductionDb (float amount) noexcept { return -levelDb (std::max (0.001f, 1.0f - amount)); }
        Stereo sum (Stereo a, Stereo b) noexcept { return { a.left + b.left, a.right + b.right }; }
        Stereo scale (Stereo x, float gain) noexcept { return { x.left * gain, x.right * gain }; }
    }

    void KickBassEngine::Band::configure (const KickSettings::Band& s, bool enabled, double rate) noexcept
    {
        threshold = amplitude (s.threshold);
        attack = coefficient (rate, std::max (s.attack, 1.2f));
        release = coefficient (rate, s.release / 3.0f);
        smoothing = coefficient (rate, 2.0f);
        hold = juce::roundToInt (0.001 * rate * s.hold);
        curve = s.curve;
        depth = enabled && ! s.bypass ? s.depth : 0;
        source = s.source;
    }

    float KickBassEngine::Band::next (float detector, bool pulse) noexcept
    {
        const auto gate = std::clamp ((detector - threshold) / std::max (threshold, 1.0e-6f), 0.0f, 1.0f);
        if (pulse || gate > 0.0f)
        {
            sustained = pulse ? 1.0f : std::max (gate, sustained * (1.0f - release));
            remaining = source == BandDetector::trigger ? std::max (hold, juce::roundToInt (1.0f / attack)) : hold;
        }
        else if (remaining > 0)
            --remaining;
        else
            sustained = 0.0f;
        attackLevel += attack * (depth * sustained - attackLevel);
        value += (attackLevel > value ? attack : release) * (attackLevel - value);
        if (value < 1.0e-6f) value = 0.0f;
        const auto shaped = 1.0f - duckProgress (curve, 1.0f - std::clamp (value, 0.0f, 1.0f));
        smoothed += smoothing * (shaped - smoothed);
        return smoothed;
    }

    void KickBassEngine::prepare (double sampleRate, int alignmentLatency)
    {
        rate = sampleRate;
        inputLatency = alignmentLatency;
        alignment.prepare (alignmentLatency);
        fineLine.resize (static_cast<size_t> (std::ceil (rate * 0.010)) + 2);
        for (auto* ramp : { &delay, &polarity, &inputGain, &audible, &bandWet, &adaptBlend, &mainWeight, &subWeight })
            ramp->reset (rate, 0.015);
        peakDecay = 1.0f - coefficient (rate, 300.0f);
        rmsSlew = coefficient (rate, 140.0f);
        crossoverSlew = coefficient (rate, 30.0f);
        spectralSlew = coefficient (rate / 32.0, 45.0f);
        externalDetector.prepare (rate);
        previewDetector.prepare (rate);
        fixed.prepare (rate);
        adaptive.prepare (rate);
        preview.prepare (rate);
        const juce::dsp::ProcessSpec spec { rate, DistortionEngine::chunkSize, 2 };
        mainSplit.prepare (spec);
        detectorSplit.prepare ({ rate, DistortionEngine::chunkSize, 4 });
        analyzer.prepare (rate);
        reset();
    }

    void KickBassEngine::reset() noexcept
    {
        alignment.reset();
        std::fill (fineLine.begin(), fineLine.end(), DistortionEngine::Stems {});
        fineWrite = 0;
        externalDetector.reset();
        previewDetector.reset();
        fixed.reset();
        adaptive.reset();
        grid.reset();
        preview.reset();
        analyzer.reset();
        mainSplit.reset();
        detectorSplit.reset();
        telemetry = {};
        sideSquare = {};
        eqHistory = {};
        bands = {};
        scores = cuts = requestedCuts = {};
        scoresAge = spectralTick = spectralActive = drain = 0;
        listen = activeInput = activeOutput = sideConnected = false;
        adaptiveUsesPreview = false;
        playRequest.store (false, std::memory_order_relaxed);
        fresh = true;
        finish();
    }

    bool KickBassEngine::begin (const KickSettings& s, const KickClock& clock, int count, bool hasSidechain, bool modulationTrigger) noexcept
    {
        blockSize = count;
        forceTrigger = modulationTrigger && s.rhythm.trigger == KickTrigger::midi;
        previewAvailableForBlock = false;
        const auto needsGrid = s.rhythm.trigger == KickTrigger::grid || s.rhythm.timing == BassTiming::grid
                            || (s.preview.route != PreviewRoute::off && s.preview.trigger == PreviewTrigger::grid);
        if (! activeOutput && ! forceTrigger && ! hasSidechain && ! needsGrid && s.rhythm.timing != BassTiming::kick
            && s.shape.bypass && ! s.adaptive.enabled && s.bands.bypass && ! s.spectrum.monitor && s.spectrum.bypass
            && s.preview.route == PreviewRoute::off && ! s.phase.inverted && s.phase.delay <= 0.0f)
        {
            activeInput = false;
            manual = playRequest.exchange (false, std::memory_order_relaxed);
            return false;
        }
        const auto oldRoute = settings.preview.route;
        gridNeeded = needsGrid;
        const auto discontinuity = grid.begin (gridNeeded ? clock : KickClock {}, count, rate, s.rhythm);
        if (discontinuity && s.rhythm.trigger == KickTrigger::grid)
            fixed.cancel();
        if (sideConnected && ! hasSidechain)
            externalDetector.reset();
        sideConnected = hasSidechain;
        if (oldRoute != s.preview.route && (oldRoute == PreviewRoute::off || s.preview.route == PreviewRoute::off))
            previewDetector.reset();
        externalDetector.configure (s.detector);
        previewDetector.configure (s.detector);
        const auto* sample = s.preview.useSample && s.preview.route != PreviewRoute::off ? sampleStore.pinForBlock() : nullptr;
        previewAvailableForBlock = s.preview.route != PreviewRoute::off && (! s.preview.useSample || sample != nullptr);
        preview.configure (s.preview, sample);
        manual = playRequest.exchange (false, std::memory_order_relaxed);
        updateControls (s, clock.bpm);
        return discontinuity;
    }

    void KickBassEngine::updateControls (const KickSettings& s, double bpm) noexcept
    {
        const auto rangeChanged = fresh || s.spectrum.low != settings.spectrum.low || s.spectrum.high != settings.spectrum.high;
        settings = s;
        fixed.configure (s.shape, bpm);
        adaptive.configure (s.adaptive);

        const auto bandEnabled = ! s.bands.bypass && std::any_of (s.bands.band.begin(), s.bands.band.end(),
            [] (const KickSettings::Band& band) { return ! band.bypass && band.depth > 0.0f; });
        for (size_t i = 0; i < bands.size(); ++i)
            bands[i].configure (s.bands.band[i], bandEnabled && (! s.bands.lowOnly || i == 0), rate);
        if (active (bandWet) || bandEnabled)
        {
            crossTarget = ThreeBandCrossover::orderedFrequencies (rate, s.bands.low, s.bands.high);
            if (! active (bandWet) || fresh)
            {
                lowHz = crossTarget[0];
                highHz = crossTarget[1];
                mainSplit.reset();
                detectorSplit.reset();
                mainSplit.updateParameters (lowHz, highHz);
                detectorSplit.updateParameters (lowHz, highHz);
            }
        }
        if (rangeChanged)
        {
            targetCentres = KickAnalysis::frequencies (s.spectrum.low, s.spectrum.high);
            if (fresh || spectralActive == 0) centres = targetCentres;
            scores = {};
        }
        listen = s.spectrum.monitor || ! s.spectrum.bypass;
        cutAttack = coefficient (rate / 32.0, s.spectrum.attack);
        cutRelease = coefficient (rate / 32.0, s.spectrum.release);
        spectralMax = s.spectrum.bypass ? 0 : s.spectrum.amount * s.spectrum.maximumDb;
        spectralCeiling = s.spectrum.maximumDb;
        previewRoute = (s.preview.route == PreviewRoute::detector || s.preview.route == PreviewRoute::both) ? 1.0f : 0.0f;

        set (delay, static_cast<float> (0.001 * rate * s.phase.delay), fresh);
        set (polarity, s.phase.inverted ? -1.0f : 1.0f, fresh);
        set (inputGain, amplitude (s.detector.gainDb), fresh);
        set (audible, (s.preview.route == PreviewRoute::audible || s.preview.route == PreviewRoute::both) ? 1.0f : 0.0f, fresh);
        set (bandWet, bandEnabled ? 1.0f : 0.0f, fresh);
        set (adaptBlend, s.adaptive.enabled ? s.adaptive.amount : 0.0f, fresh);
        set (mainWeight, s.shape.target == DuckTarget::sub ? 0.0f : 1.0f, fresh);
        set (subWeight, s.shape.target != DuckTarget::main ? s.shape.subDepth : 0.0f, fresh);
        activeInput = forceTrigger || sideConnected || gridNeeded || ! s.shape.bypass || s.adaptive.enabled || bandEnabled
                   || listen || s.rhythm.timing == BassTiming::kick || s.preview.route != PreviewRoute::off;
        const auto outputNeeded = activeInput || drain > 0 || active (audible) || active (delay) || active (bandWet)
                               || spectralActive != 0 || s.phase.inverted || polarity.isSmoothing();
        if (outputNeeded && ! activeOutput)
            std::fill (fineLine.begin(), fineLine.end(), DistortionEngine::Stems {});
        activeOutput = outputNeeded;
        fresh = false;
    }

    bool KickBassEngine::next (Frame& frame, int offset, Stereo input, bool midiTrigger) noexcept
    {
        frame = {};
        if (! activeInput && drain <= 0 && ! active (audible))
            return false;
        const auto limit = [] (float x) { return std::clamp (finiteSample (x), -32.0f, 32.0f); };
        input = scale ({ limit (input.left), limit (input.right) }, inputGain.getNextValue());
        const auto sidePeak = peak (input);
        telemetry.sidePeak = std::max (telemetry.sidePeak * peakDecay, sidePeak);
        sideSquare.next (0.5f * (input.left * input.left + input.right * input.right), rmsSlew, rmsSlew);
        const auto gridTrigger = gridNeeded && grid.next (offset);
        const auto automatic = settings.preview.trigger == PreviewTrigger::grid ? gridTrigger
                             : settings.preview.trigger == PreviewTrigger::midi && midiTrigger;
        const auto previewTrigger = (automatic || (manual && offset == 0)) && preview.trigger();
        const auto sound = settings.preview.route != PreviewRoute::off || active (audible) ? preview.next() : Stereo {};
        const auto externalTrigger = sideConnected && externalDetector.next (input);
        const auto detectorPreview = scale (sound, previewRoute);
        const auto previewDetected = previewRoute > 0.0f && previewDetector.next (detectorPreview);
        bool trigger = false;
        switch (settings.rhythm.trigger)
        {
            case KickTrigger::external: trigger = externalTrigger; break;
            case KickTrigger::grid: trigger = gridTrigger; break;
            case KickTrigger::midi: trigger = midiTrigger; break;
            case KickTrigger::preview: trigger = previewRoute > 0 && previewTrigger; break;
        }
        if (trigger) ++telemetry.triggers;
        const auto fixedDepth = fixed.next (trigger);
        const auto previewAdaptiveTrigger = settings.rhythm.trigger == KickTrigger::preview && previewDetected;
        if (externalTrigger || previewAdaptiveTrigger)
            adaptiveUsesPreview = ! externalTrigger;
        const auto adaptiveDepth = adaptive.next (externalTrigger || previewAdaptiveTrigger,
            adaptiveUsesPreview ? previewRoute * previewDetector.tail() : externalDetector.tail());
        const auto reduction = mix (fixedDepth, adaptiveDepth, adaptBlend.getNextValue());
        telemetry.fixedDb = std::max (telemetry.fixedDb * peakDecay, reductionDb (fixedDepth));
        telemetry.adaptiveDb = std::max (telemetry.adaptiveDb * peakDecay, reductionDb (adaptiveDepth));
        frame.external = input;
        frame.preview = detectorPreview;
        frame.rawPreview = sound;
        frame.audible = scale (sound, audible.getNextValue());
        frame.monitorKick = sum (input, sound);
        frame.mainReduction = reduction * mainWeight.getNextValue();
        frame.subReduction = reduction * subWeight.getNextValue();
        frame.trigger = trigger;
        frame.analysisTrigger = trigger || externalTrigger || previewTrigger;
        if (settings.rhythm.timing == BassTiming::kick)
            return trigger;
        return settings.rhythm.timing == BassTiming::grid && gridTrigger;
    }

    void KickBassEngine::configureCrossovers (int count) noexcept
    {
        const auto factor = 1.0f - std::pow (1.0f - crossoverSlew, static_cast<float> (count));
        const auto low = mix (lowHz, crossTarget[0], factor);
        const auto high = mix (highHz, crossTarget[1], factor);
        if (std::abs (low - lowHz) < 0.001f && std::abs (high - highHz) < 0.001f)
            return;
        lowHz = low;
        highHz = high;
        mainSplit.updateParameters (lowHz, highHz);
        detectorSplit.updateParameters (lowHz, highHz);
    }

    Stereo KickBassEngine::multiband (Stereo x, const Frame& frame, float wet) noexcept
    {
        const auto a = detectorSplit.splitSample (0, frame.external.left);
        const auto b = detectorSplit.splitSample (1, frame.external.right);
        const auto p = detectorSplit.splitSample (2, frame.preview.left);
        const auto q = detectorSplit.splitSample (3, frame.preview.right);
        const auto l = mainSplit.splitSample (0, x.left);
        const auto r = mainSplit.splitSample (1, x.right);
        Stereo shaped {};
        for (size_t i = 0; i < bands.size(); ++i)
        {
            auto& band = bands[i];
            float detector = 0;
            switch (band.source)
            {
                case BandDetector::matching: detector = std::max ({ std::abs (a[i]), std::abs (b[i]), std::abs (p[i]), std::abs (q[i]) }); break;
                case BandDetector::broadband: detector = std::max (peak (frame.external), peak (frame.preview)); break;
                case BandDetector::external: detector = peak (frame.external); break;
                case BandDetector::preview: detector = peak (frame.preview); break;
                case BandDetector::trigger: break;
            }
            const auto amount = band.next (detector, band.source == BandDetector::trigger && frame.trigger);
            telemetry.bands[i] = std::max (telemetry.bands[i] * peakDecay, reductionDb (wet * amount));
            shaped.left += l[i] * (1.0f - amount);
            shaped.right += r[i] * (1.0f - amount);
        }
        return mix (x, shaped, wet);
    }

    void KickBassEngine::prepareSpectral (int count) noexcept
    {
        if (spectralMax <= 0.0f && spectralActive == 0)
            return;
        if (analyzer.readScores (lastScores, scores, settings.spectrum.low, settings.spectrum.high))
            scoresAge = 0;
        else
            scoresAge = std::min (static_cast<int> (rate), scoresAge + count);
        const auto floor = mix (0.75f, 0.08f, settings.spectrum.sensitivity);
        float total = 0;
        for (size_t i = 0; i < scores.size(); ++i)
        {
            const auto score = scoresAge < 0.18 * rate ? scores[i] : 0.0f;
            requestedCuts[i] = spectralMax * std::clamp ((score - floor) / (1.0f - floor), 0.0f, 1.0f);
            total += requestedCuts[i];
        }
        if (total > spectralMax)
            for (auto& db : requestedCuts) db *= spectralMax / total;
    }

    Stereo KickBassEngine::spectral (Stereo x) noexcept
    {
        if (spectralMax <= 0.0f && spectralActive == 0)
            return x;
        if (spectralTick-- <= 0)
        {
            spectralTick = 31;
            spectralActive = 0;
            telemetry.spectralDb = 0.0f;
            float total = 0;
            for (size_t i = 0; i < cuts.size(); ++i)
            {
                cuts[i] += (requestedCuts[i] > cuts[i] ? cutAttack : cutRelease) * (requestedCuts[i] - cuts[i]);
                total += cuts[i];
            }
            const auto peakLimit = total > spectralCeiling ? spectralCeiling / total : 1.0f;
            for (size_t i = 0; i < cuts.size(); ++i)
            {
                auto& cut = cuts[i];
                centres[i] += spectralSlew * (targetCentres[i] - centres[i]);
                if (cut < 0.005f && requestedCuts[i] == 0.0f)
                {
                    if (cut != 0.0f) eqHistory[i] = {};
                    cut = 0.0f;
                    continue;
                }
                const auto bounded = peakLimit * cut;
                eq[i] = BiquadCoefficients::make (ToneFilter::peak, rate, centres[i], 1.6f, amplitude (-bounded));
                spectralActive |= 1 << i;
                telemetry.spectralDb += bounded;
            }
        }
        for (size_t i = 0; i < cuts.size(); ++i)
            if ((spectralActive & (1 << i)) != 0)
                x = { eqHistory[i][0].next (x.left, eq[i]), eqHistory[i][1].next (x.right, eq[i]) };
        return x;
    }

    DistortionEngine::Stems KickBassEngine::alignBass (Stereo x, float sub) noexcept
    {
        fineLine[fineWrite] = { x, sub };
        const auto samples = delay.getNextValue();
        const auto length = fineLine.size();
        const auto whole = static_cast<size_t> (samples);
        const auto first = (fineWrite + length - whole) % length;
        const auto second = first == 0 ? length - 1 : first - 1;
        if (++fineWrite == length) fineWrite = 0;
        const auto fraction = samples - static_cast<float> (whole);
        const auto sign = polarity.getNextValue();
        return { scale (mix (fineLine[first].main, fineLine[second].main, fraction), sign),
                 sign * mix (fineLine[first].sub, fineLine[second].sub, fraction) };
    }

    void KickBassEngine::process (StereoChunk& main, const DistortionEngine::Samples& sub, const Chunk& input, int count) noexcept
    {
        if (! activeOutput)
        {
            for (int i = 0; i < count; ++i)
                main[i] = sum (main[i], { sub[i], sub[i] });
            return;
        }

        if (active (bandWet)) configureCrossovers (count);
        prepareSpectral (count);
        std::array<KickAnalysisFrame, DistortionEngine::chunkSize> analysisFrames;
        for (int i = 0; i < count; ++i)
        {
            const auto frame = alignment.next (input[i]);
            const auto aligned = alignBass (main[i], sub[i]);
            const auto bass = sum (aligned.main, { aligned.sub, aligned.sub });
            const auto foundation = aligned.sub * (1.0f - frame.subReduction);
            auto shaped = sum (scale (aligned.main, 1.0f - frame.mainReduction), { foundation, foundation });
            const auto wet = bandWet.getNextValue();
            if (wet > 0.0f) shaped = multiband (shaped, frame, wet);
            shaped = spectral (shaped);
            main[i] = sum (shaped, frame.audible);
            const auto reduction = std::max (frame.mainReduction, frame.subReduction);
            telemetry.appliedDb = std::max (telemetry.appliedDb * peakDecay, reductionDb (reduction));
            if (listen)
                analysisFrames[i] = { mono (frame.monitorKick), mono (bass), mono (sum (shaped, frame.monitorKick)),
                    frame.envelope, reduction, frame.fundamental, frame.analysisTrigger, reductionDb (reduction) };
        }
        if (listen)
            analyzer.push (analysisFrames.data(), count, settings.spectrum, settings.phase);
    }

    void KickBassEngine::finish() noexcept
    {
        drain = activeInput ? inputLatency + juce::roundToInt (0.018 * rate) : std::max (0, drain - blockSize);
        if (! sideConnected)
        {
            telemetry.sidePeak = 0;
            sideSquare = {};
        }
        if (! activeOutput)
        {
            telemetry.fixedDb = telemetry.adaptiveDb = telemetry.appliedDb = telemetry.spectralDb = 0;
            telemetry.bands = {};
        }
        if (! active (bandWet)) telemetry.bands = {};
        const std::array values { telemetry.sidePeak, std::sqrt (sideSquare.value), telemetry.fixedDb,
            telemetry.adaptiveDb, telemetry.appliedDb, telemetry.spectralDb,
            telemetry.bands[0], telemetry.bands[1], telemetry.bands[2] };
        for (size_t i = 0; i < values.size(); ++i)
            levelValues[i].store (values[i], std::memory_order_relaxed);
        triggerCount.store (telemetry.triggers, std::memory_order_relaxed);
    }

    KickLevels KickBassEngine::levels() const noexcept
    {
        std::array<float, 9> values;
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = levelValues[i].load (std::memory_order_relaxed);
        return { values[0], values[1], values[2], values[3], values[4], values[5],
                 { values[6], values[7], values[8] }, triggerCount.load (std::memory_order_relaxed) };
    }
}

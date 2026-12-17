#include "KickAnalysis.h"
#include "ProcessingControls.h"

namespace reverseghast::dsp
{
    namespace
    {
        constexpr int fftSize = SpectrumAnalysis::fftSize;
        struct Energy
        {
            double kick = 0, bass = 0, product = 0;
            float kickPeak = 0, bassPeak = 0;
            void push (float k, float b) noexcept
            {
                kick += static_cast<double> (k) * k;
                bass += static_cast<double> (b) * b;
                product += static_cast<double> (k) * b;
                kickPeak = std::max (kickPeak, std::abs (k));
                bassPeak = std::max (bassPeak, std::abs (b));
            }
            float correlation() const noexcept
            {
                return kick * bass > 1.0e-12 ? static_cast<float> (std::clamp (product / std::sqrt (kick * bass), -1.0, 1.0)) : 0;
            }
        };

        class Capture
        {
        public:
            explicit Capture (double rateToUse) : rate (rateToUse), delay (static_cast<int> (rate * 0.010)),
                kick (static_cast<size_t> (rate * 0.121) + 1), bass (kick.size() + static_cast<size_t> (delay))
            {
            }

            void resetHistory() noexcept
            {
                position = 0;
                std::fill_n (bass.begin(), delay, 0.0f);
            }

            void begin() noexcept
            {
                position = 0;
                armed = true;
            }

            void feed (float k, float b, bool trigger, const KickSettings::Phase& phase, KickAnalysisView& view)
            {
                // While waiting, keep the 10 ms of bass preceding the kick.
                if (position == 0 && ! (armed && trigger))
                {
                    if (delay > 0)
                    {
                        bass[static_cast<size_t> (history)] = b;
                        if (++history == delay) history = 0;
                    }
                    return;
                }
                if (position == 0)
                {
                    std::rotate (bass.begin(), bass.begin() + history, bass.begin() + delay);
                    history = 0;
                    length = std::clamp (static_cast<int> (rate * 0.001 * phase.window), 1, static_cast<int> (kick.size()));
                    view.captureDelay = phase.delay;
                    view.captureInverted = phase.inverted;
                }
                kick[static_cast<size_t> (position)] = k;
                bass[static_cast<size_t> (position + delay)] = b;
                if (++position < length)
                    return;
                measure (view);
                armed = false;
                resetHistory();
            }

        private:
            Energy compare (int shift, int stride) const noexcept
            {
                Energy energy;
                for (int i = 0; i < length; i += stride)
                    energy.push (kick[static_cast<size_t> (i)], bass[static_cast<size_t> (i + delay - shift)]);
                return energy;
            }

            void measure (KickAnalysisView& view) const noexcept
            {
                const auto base = compare (0, 1);
                view.captureCorrelation = base.correlation();
                view.hasSuggestion = false;
                view.capturing = false;
                view.captured = true;
                if (base.kick / length < 1.0e-7 || base.bass / length < 1.0e-7)
                    return;
                const auto stride = std::max (1, static_cast<int> (rate / 6000.0));
                const auto maxShift = std::clamp (static_cast<int> (0.001 * rate * (10.0 - view.captureDelay)), 0, delay);
                auto best = view.captureCorrelation;
                int bestDelay = 0;
                const auto choose = [&] (int shift, int skip, float margin)
                {
                    const auto e = compare (shift, skip);
                    const auto value = e.correlation();
                    if (std::abs (value) > std::abs (best) + margin && e.bass > base.bass / (4.0 * skip))
                    {
                        best = value;
                        bestDelay = shift;
                    }
                };
                for (int shift = stride; shift <= maxShift; shift += stride)
                    choose (shift, stride, 0.006f);
                const auto coarse = bestDelay;
                for (int shift = std::max (0, coarse - stride); shift <= std::min (maxShift, coarse + stride); ++shift)
                    choose (shift, 1, 0.0001f);
                view.suggestedCorrelation = std::abs (best);
                view.suggestedMs = view.captureDelay + static_cast<float> (1000.0 * bestDelay / rate);
                view.suggestInvert = best < 0;
                view.hasSuggestion = std::abs (best) >= 0.35f && std::abs (best) >= view.captureCorrelation + 0.04f;
            }

            double rate;
            int delay, length = 0, position = 0, history = 0;
            std::vector<float> kick, bass;
            bool armed = false;
        };

        float dominant (const std::array<float, SpectrumAnalysis::numBins>& db, float binHz) noexcept
        {
            int best = 0;
            float value = -53;
            for (int i = std::max (1, static_cast<int> (std::ceil (30.0f / binHz))); i * binHz < 200; ++i)
                if (db[static_cast<size_t> (i)] > value) { best = i; value = db[static_cast<size_t> (i)]; }
            if (best == 0 || db[static_cast<size_t> (best + 1)] > value)
                return 0;
            const auto left = db[static_cast<size_t> (best - 1)];
            const auto right = db[static_cast<size_t> (best + 1)];
            const auto curvature = left + right - 2 * value;
            if (curvature > -1.0f || value - db[0] < 2.0f)
                return 0;
            return (best + std::clamp (0.5f * (left - right) / curvature, -0.5f, 0.5f)) * binHz;
        }
    }

    KickAnalysis::KickAnalysis() : Thread ("ReverseGhast kick analysis"), packets (capacity) {}
    KickAnalysis::~KickAnalysis() { stopThread (-1); }

    void KickAnalysis::prepare (double newRate)
    {
        stopThread (-1);
        rate = newRate;
        queue.reset();
        serial = 0;
        {
            const std::lock_guard<std::mutex> lock (viewMutex);
            latest = {};
        }
        publish ({}, 0, 0, generation.load (std::memory_order_relaxed));
        captureAtPrepare = captureRequest.load (std::memory_order_relaxed);
        startThread (juce::Thread::Priority::low);
    }

    void KickAnalysis::reset() noexcept
    {
        generation.fetch_add (1, std::memory_order_relaxed);
    }

    void KickAnalysis::push (const Frame* frames, int count, const KickSettings::Spectrum& spectrum,
                             const KickSettings::Phase& phase) noexcept
    {
        ++serial;
        const auto write = queue.write (1);
        if (write.blockSize1 == 0)
            return;
        auto& packet = packets[static_cast<size_t> (write.startIndex1)];
        std::copy_n (frames, count, packet.frames.begin());
        packet.count = count;
        packet.serial = serial;
        packet.generation = generation.load (std::memory_order_relaxed);
        packet.phase = phase;
        packet.spectrum = spectrum;
    }

    KickAnalysisView KickAnalysis::view() const
    {
        const std::lock_guard<std::mutex> lock (viewMutex);
        return viewGeneration == generation.load (std::memory_order_relaxed) ? latest : KickAnalysisView {};
    }

    KickAnalysis::Scores KickAnalysis::frequencies (float low, float high) noexcept
    {
        Scores result;
        const auto ratio = std::max (low * 1.2f, high) / low;
        for (size_t i = 0; i < result.size(); ++i)
            result[i] = low * std::pow (ratio, (static_cast<float> (i) + 0.5f) / static_cast<float> (result.size()));
        return result;
    }

    void KickAnalysis::publish (const Scores& next, float low, float high, unsigned sourceGeneration) noexcept
    {
        scoreSequence.fetch_add (1, std::memory_order_seq_cst);
        publishedLow.store (low, std::memory_order_seq_cst);
        publishedHigh.store (high, std::memory_order_seq_cst);
        scoreGeneration.store (sourceGeneration, std::memory_order_seq_cst);
        for (size_t i = 0; i < scores.size(); ++i)
            scores[i].store (next[i], std::memory_order_seq_cst);
        scoreSequence.fetch_add (1, std::memory_order_seq_cst);
    }

    bool KickAnalysis::readScores (unsigned& previous, Scores& result, float low, float high) const noexcept
    {
        const auto sequence = scoreSequence.load (std::memory_order_seq_cst);
        if (sequence == previous || (sequence & 1u) != 0)
            return false;
        const auto matches = publishedLow.load (std::memory_order_seq_cst) == low
                          && publishedHigh.load (std::memory_order_seq_cst) == high
                          && scoreGeneration.load (std::memory_order_seq_cst) == generation.load (std::memory_order_relaxed);
        Scores copy {};
        if (matches)
            for (size_t i = 0; i < scores.size(); ++i)
                copy[i] = scores[i].load (std::memory_order_seq_cst);
        if (sequence != scoreSequence.load (std::memory_order_seq_cst))
            return false;
        previous = sequence;
        result = copy;
        return true;
    }

    void KickAnalysis::run()
    {
        SpectrumAnalysis kickFft, bassFft;
        Capture assistant (rate);
        KickAnalysisView view;
        view.binHz = static_cast<float> (rate / fftSize);
        std::array<Frame, fftSize> samples {};
        BiquadHistory kickHp, kickLp, bassHp, bassLp;
        BiquadCoefficients hp, lp;
        Energy energy, lowEnergy;
        int index = 0;
        unsigned lastSerial = 0, handledCapture = captureAtPrepare, lastGeneration = 0;
        float low = 0, high = 0;
        float trackedFundamental = 0;
        int consistentFrames = 0;
        while (! threadShouldExit())
        {
            const auto read = queue.read (1);
            if (read.blockSize1 == 0)
            {
                wait (6);
                continue;
            }
            const auto& packet = packets[static_cast<size_t> (read.startIndex1)];
            if (packet.generation != generation.load (std::memory_order_relaxed))
                continue;
            const auto epochChanged = packet.generation != lastGeneration;
            const auto gap = lastSerial != 0 && packet.serial != lastSerial + 1;
            if (epochChanged || gap)
            {
                kickFft.reset();
                bassFft.reset();
                energy = lowEnergy = {};
                index = consistentFrames = 0;
                trackedFundamental = 0;
                if (epochChanged)
                {
                    view = {};
                    view.binHz = static_cast<float> (rate / fftSize);
                    lastGeneration = packet.generation;
                }
            }
            if (epochChanged || gap || low != packet.phase.low || high != packet.phase.high)
            {
                low = packet.phase.low;
                high = packet.phase.high;
                hp = BiquadCoefficients::make (ToneFilter::highPass, rate, low, 0.7071);
                lp = BiquadCoefficients::make (ToneFilter::lowPass, rate, std::max (low * 1.1f, high), 0.7071);
                kickHp = kickLp = bassHp = bassLp = {};
                assistant.resetHistory();
            }
            lastSerial = packet.serial;
            const auto request = captureRequest.load (std::memory_order_relaxed);
            if (request != handledCapture)
            {
                assistant.begin();
                view.hasSuggestion = false;
                view.capturing = true;
                view.captured = false;
                handledCapture = request;
            }
            for (int n = 0; n < packet.count; ++n)
            {
                const auto frame = packet.frames[static_cast<size_t> (n)];
                const auto kick = kickLp.next (kickHp.next (frame.kick, hp), lp);
                const auto bass = bassLp.next (bassHp.next (frame.bass, hp), lp);
                assistant.feed (kick, bass, frame.trigger, packet.phase, view);
                energy.push (frame.kick, frame.bass);
                lowEnergy.push (kick, bass);
                kickFft.pushSample (frame.kick);
                bassFft.pushSample (frame.bass);
                samples[static_cast<size_t> (index++)] = frame;
                if (frame.fundamental > 0) view.bassFundamental = frame.fundamental;
                if (index != fftSize)
                    continue;

                view.kickPeak = energy.kickPeak;
                view.bassPeak = energy.bassPeak;
                view.kickRms = static_cast<float> (std::sqrt (energy.kick / fftSize));
                view.bassRms = static_cast<float> (std::sqrt (energy.bass / fftSize));
                view.lowKickRms = static_cast<float> (std::sqrt (lowEnergy.kick / fftSize));
                view.lowBassRms = static_cast<float> (std::sqrt (lowEnergy.bass / fftSize));
                view.relativeDb = levelDb (view.lowKickRms) - levelDb (view.lowBassRms);
                view.correlation = lowEnergy.correlation();
                for (size_t i = 0; i < view.waveform.size(); ++i)
                {
                    const auto stride = fftSize / view.waveform.size();
                    auto point = samples[i * stride];
                    for (size_t j = 1; j < stride; ++j)
                        point.trigger |= samples[i * stride + j].trigger;
                    view.waveform[i] = point;
                }

                const auto& k = kickFft.rawMagnitudesDb();
                const auto& b = bassFft.rawMagnitudesDb();
                const auto pitch = dominant (k, view.binHz);
                consistentFrames = pitch > 0 && std::abs (pitch - trackedFundamental) < 0.3f * pitch
                                 ? std::min (consistentFrames + 1, 4) : 0;
                trackedFundamental = pitch;
                view.kickFundamental = consistentFrames > 0 ? pitch : 0.0f;
                const auto centres = frequencies (packet.spectrum.low, packet.spectrum.high);
                Scores collisions {};
                for (size_t i = 1; i < view.overlap.size(); ++i)
                {
                    view.kickDb[i] = k[i];
                    view.bassDb[i] = b[i];
                    const auto weaker = std::clamp ((std::min (k[i], b[i]) + 58.0f) / 34.0f, 0.0f, 1.0f);
                    const auto balance = std::clamp (1.0f - std::abs (k[i] - b[i]) / 32.0f, 0.0f, 1.0f);
                    const auto hz = static_cast<float> (i) * view.binHz;
                    const auto score = weaker * balance;
                    view.overlap[i] = score;
                    if (hz >= packet.spectrum.low && hz <= std::max (packet.spectrum.high, packet.spectrum.low * 1.2f))
                        for (size_t band = 0; band < centres.size(); ++band)
                        {
                            const auto weight = std::max (0.0f, 1.0f - std::abs (std::log2 (hz / centres[band])) * 1.4f);
                            collisions[band] = std::max (collisions[band], score * weight);
                        }
                }
                publish (collisions, packet.spectrum.low, packet.spectrum.high, packet.generation);
                {
                    const std::lock_guard<std::mutex> lock (viewMutex);
                    latest = view;
                    viewGeneration = packet.generation;
                }
                energy = lowEnergy = {};
                index = 0;
                view.bassFundamental = 0;
            }
        }
    }
}

#include "ResonanceSuppressor.h"

namespace reverseghast::dsp
{
    ResonanceSuppressor::Peaks ResonanceSuppressor::Tracker::update (const Spectrum& spectrum, double rate,
        float pitchLow, float pitchHigh, const ResonanceSettings& s) noexcept
    {
        constexpr auto size = SpectrumAnalysis::numBins;
        const auto binHz = static_cast<float> (rate / SpectrumAnalysis::fftSize);
        const auto lo = std::clamp (static_cast<int> (std::ceil (std::max (s.low, 115.0f) / binHz)), 5, size - 5);
        const auto hi = std::clamp (static_cast<int> (s.high / binHz), 5, size - 5);
        const auto prominence = 15.0f - 10.0f * s.sensitivity;
        const auto mode = static_cast<int> (s.mode);
        const auto q = (mode == 0 ? 2.0f : (mode == 1 ? 4.0f : 8.0f)) * (0.65f + 0.85f * s.selectivity);
        Peaks candidates {};
        for (auto bin = lo; bin <= hi; ++bin)
        {
            const auto peak = spectrum[bin];
            if (peak < -53.0f || peak < spectrum[bin - 1] || peak <= spectrum[bin + 1])
                continue;
            const auto delta = spectrum[bin - 1] - 2.0f * peak + spectrum[bin + 1];
            const auto offset = delta < -0.01f ? (0.5f * (spectrum[bin - 1] - spectrum[bin + 1]) / delta) : 0.0f;
            const auto hz = (static_cast<float> (bin) + offset) * binHz;
            auto protectedPitch = false;
            for (int harmonic = 1; harmonic <= 3 && pitchHigh > 0.0f; ++harmonic)
            {
                const auto tolerance = std::max (binHz * 1.5f, pitchHigh * harmonic * 0.04f);
                protectedPitch |= hz >= pitchLow * harmonic - tolerance && hz <= pitchHigh * harmonic + tolerance;
            }
            if (protectedPitch)
                continue;

            const auto reach = std::max (4, static_cast<int> (bin * 0.085f));
            const auto floor = 0.25f * (spectrum[std::max (0, bin - reach)] + spectrum[bin - 3]
                                     + spectrum[bin + 3] + spectrum[std::min (size - 1, bin + reach)]);
            const auto harmonic = pitchHigh > 0.0f && pitchHigh - pitchLow < pitchHigh * 0.035f
                                ? hz / (0.5f * (pitchLow + pitchHigh)) : 0.0f;
            const auto steadyHarmonic = harmonic > 3.5f
                                     && std::abs (harmonic - std::round (harmonic)) < 0.09f;
            const auto excess = peak - floor - prominence - (steadyHarmonic ? 3.0f : 0.0f);
            if (excess < 1.0f)
                continue;
            const Peak candidate { hz, -std::min (s.maximum, excess * (0.19f + 0.08f * mode))
                                   * s.amount * (steadyHarmonic ? 0.6f : 1.0f), q };
            auto duplicate = false;
            for (auto& other : candidates)
                if (other.db != 0.0f && std::abs (other.hz - hz) < std::max (binHz * 3.0f, hz / q * 0.6f))
                {
                    if (candidate.db < other.db)
                        other = candidate;
                    duplicate = true;
                    break;
                }
            if (! duplicate)
            {
                auto weakest = std::max_element (candidates.begin(), candidates.end(),
                                               [] (const Peak& a, const Peak& b) { return a.db < b.db; });
                if (candidate.db < weakest->db)
                    *weakest = candidate;
            }
        }

        Peaks result {};
        std::array<bool, 3> matched {};
        for (size_t i = 0; i < stable.size(); ++i)
        {
            if (age[i] == 0)
                continue;
            auto best = candidates.size();
            auto distance = std::max (binHz * 1.6f, stable[i].hz * 0.045f);
            for (size_t j = 0; j < candidates.size(); ++j)
            {
                const auto gap = std::abs (candidates[j].hz - stable[i].hz);
                if (! matched[j] && candidates[j].db < 0.0f && gap < distance)
                {
                    best = j;
                    distance = gap;
                }
            }
            if (best == candidates.size())
            {
                age[i] = std::max (0, age[i] - 2);
                continue;
            }
            matched[best] = true;
            stable[i].hz = mix (stable[i].hz, candidates[best].hz, 0.25f);
            stable[i].db = mix (stable[i].db, candidates[best].db, 0.4f);
            stable[i].q = candidates[best].q;
            age[i] = std::min (6, age[i] + 1);
            if (age[i] >= (mode == 0 ? 3 : 2))
                result[i] = stable[i];
        }
        for (size_t j = 0; j < candidates.size(); ++j)
            if (! matched[j] && candidates[j].db < 0.0f)
            {
                const auto slot = std::find (age.begin(), age.end(), 0);
                if (slot != age.end())
                {
                    stable[static_cast<size_t> (slot - age.begin())] = candidates[j];
                    *slot = 1;
                }
            }
        return result;
    }

    class ResonanceSuppressor::Worker final : private juce::Thread
    {
    public:
        explicit Worker (double sampleRate) : Thread ("ReverseGhast spectrum"), rate (sampleRate)
        {
            startThread (Priority::low);
        }
        ~Worker() override { stopThread (2000); }

        void setEnabled (bool enabled) noexcept { engaged.store (enabled, std::memory_order_relaxed); }

        void invalidate() noexcept
        {
            setEnabled (false);
            ++generation;
            sample = 0;
            slot = -1;
        }

        void push (Stereo x, float fundamental, const ResonanceSettings& settings) noexcept
        {
            if (sample == 0)
            {
                int start = 0, count = 0, wrapped = 0, wrappedCount = 0;
                incoming.prepareToWrite (1, start, count, wrapped, wrappedCount);
                slot = count != 0 ? start : (wrappedCount != 0 ? wrapped : -1);
                if (slot >= 0)
                {
                    auto& frame = input[static_cast<size_t> (slot)];
                    frame.settings = settings;
                    frame.pitchLow = frame.pitchHigh = fundamental;
                    frame.generation = generation;
                }
            }
            if (slot >= 0)
            {
                auto& frame = input[static_cast<size_t> (slot)];
                frame.audio[static_cast<size_t> (sample)] = x;
                if (fundamental > 0.0f)
                {
                    frame.pitchLow = frame.pitchLow > 0.0f ? std::min (frame.pitchLow, fundamental) : fundamental;
                    frame.pitchHigh = std::max (frame.pitchHigh, fundamental);
                }
            }
            if (++sample == SpectrumAnalysis::fftSize)
            {
                if (slot >= 0)
                    incoming.finishedWrite (1);
                sample = 0;
            }
        }

        bool pop (Peaks& peaks) noexcept
        {
            auto found = false;
            auto spans = outgoing.read (outgoing.getNumReady());
            spans.forEach ([&] (int i)
            {
                const auto& result = output[static_cast<size_t> (i)];
                if (result.generation == generation)
                {
                    peaks = result.peaks;
                    found = true;
                }
            });
            return found;
        }

    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                {
                    auto read = incoming.read (incoming.getNumReady());
                    read.forEach ([this] (int i)
                    {
                        const auto& frame = input[static_cast<size_t> (i)];
                        if (frame.generation != lastGeneration)
                        {
                            tracker = {};
                            lastGeneration = frame.generation;
                        }
                        for (const auto& x : frame.audio)
                        {
                            left.pushSample (x.left);
                            right.pushSample (x.right);
                        }
                        Spectrum merged;
                        for (size_t bin = 0; bin < merged.size(); ++bin)
                            merged[bin] = std::max (left.rawMagnitudesDb()[bin], right.rawMagnitudesDb()[bin]);
                        const auto peaks = tracker.update (merged, rate, frame.pitchLow, frame.pitchHigh, frame.settings);
                        auto write = outgoing.write (1);
                        write.forEach ([&] (int index) { output[static_cast<size_t> (index)] = { peaks, frame.generation }; });
                    });
                }
                wait (engaged.load (std::memory_order_relaxed) ? 4 : 30);
            }
        }

        struct Input
        {
            std::array<Stereo, SpectrumAnalysis::fftSize> audio;
            ResonanceSettings settings;
            float pitchLow = 0.0f, pitchHigh = 0.0f;
            unsigned generation = 0;
        };
        struct Output { Peaks peaks; unsigned generation = 0; };
        std::array<Input, 5> input;
        std::array<Output, 5> output;
        juce::AbstractFifo incoming { 5 }, outgoing { 5 };
        Tracker tracker;
        SpectrumAnalysis left, right;
        const double rate;
        std::atomic<bool> engaged { false };
        unsigned generation = 1, lastGeneration = 0;
        int sample = 0, slot = -1;
    };

    ResonanceSuppressor::ResonanceSuppressor() = default;
    ResonanceSuppressor::~ResonanceSuppressor() = default;

    void ResonanceSuppressor::prepare (double sampleRate)
    {
        rate = sampleRate;
        worker = std::make_unique<Worker> (rate);
        wet.reset (rate, 0.025);
        reset();
    }

    void ResonanceSuppressor::reset() noexcept
    {
        if (worker != nullptr) worker->invalidate();
        bells = {};
        wet.setCurrentAndTargetValue (0.0f);
        fresh = true;
        wasActive = false;
        reductionDb = 0.0f;
        control = samplesSinceResult = 0;
    }

    void ResonanceSuppressor::configure (const ResonanceSettings& s) noexcept
    {
        settings = s;
        set (wet, s.bypass ? 0.0f : s.mix, fresh);
        fresh = false;
        if (! active (wet))
        {
            if (wasActive)
            {
                worker->invalidate();
                bells = {};
                reductionDb = 0.0f;
            }
            wasActive = false;
            return;
        }

        if (! wasActive)
            worker->setEnabled (true);
        Peaks targets;
        if (worker->pop (targets))
        {
            for (size_t i = 0; i < bells.size(); ++i)
                bells[i].target = targets[i];
            samplesSinceResult = 0;
        }
        attack = coefficient (rate, s.attack);
        release = coefficient (rate, s.release);
        wasActive = true;
    }

    Stereo ResonanceSuppressor::next (Stereo x, float fundamental) noexcept
    {
        const auto weight = wet.getNextValue();
        if (weight == 0.0f)
            return x;

        worker->push (x, fundamental, settings);
        const auto timeout = static_cast<int> (rate * 0.3);
        samplesSinceResult = std::min (samplesSinceResult + 1, timeout);
        const auto freshResult = samplesSinceResult < timeout;
        auto filtered = x;
        reductionDb = 0.0f;
        for (auto& bell : bells)
        {
            auto target = freshResult ? bell.target.db : 0.0f;
            const auto moving = std::abs (bell.target.hz - bell.hz) > 0.095f * bell.hz;
            if (moving && std::abs (bell.db) > 0.12f)
                target = 0.0f;
            else if (target != 0.0f && std::abs (bell.db) <= 0.12f)
                bell.hz = bell.target.hz;
            else if (target != 0.0f)
                bell.hz += 0.001f * (bell.target.hz - bell.hz);

            if (bell.hz < settings.low || bell.hz > settings.high)
                target = 0.0f;
            if (fundamental > 0.0f)
            {
                const auto harmonic = bell.hz / fundamental;
                const auto order = std::clamp (std::round (harmonic), 1.0f, 3.0f);
                const auto gap = std::abs (bell.hz - order * fundamental);
                if (gap < std::max (static_cast<float> (rate / SpectrumAnalysis::fftSize), 0.045f * bell.hz))
                    target = 0.0f;
            }
            target = std::max (target, -settings.maximum * settings.amount);
            if (std::abs (target) + std::abs (bell.db) < 0.001f)
            {
                bell.db = 0.0f;
                bell.history = {};
                continue;
            }
            const auto drift = std::abs (target) > std::abs (bell.db) ? attack : release;
            bell.db += drift * (target - bell.db);
            if (control == 0)
                bell.filter = BiquadCoefficients::make (ToneFilter::peak, rate, bell.hz, bell.target.q, amplitude (bell.db));
            filtered = { bell.history[0].next (filtered.left, bell.filter),
                         bell.history[1].next (filtered.right, bell.filter) };
            reductionDb = std::max (reductionDb, -bell.db * weight);
        }
        control = (control + 1) % 32;
        return mix (x, filtered, weight);
    }
}

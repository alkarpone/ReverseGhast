#include "DSP/DistortionEngine.h"
#include "DSP/ThreeBandCrossover.h"

#include <chrono>
#include <complex>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace
{
    using namespace reverseghast::dsp;
    constexpr auto cycles = juce::MathConstants<double>::twoPi;
    using Signal = std::vector<float>;

    void require (bool condition, const char* message)
    {
        if (! condition)
            throw std::runtime_error (message);
    }

    struct Frame { float main = 0.0f, sub = 0.0f, envelope = 1.0f, master = 1.0f; };

    struct Render
    {
        DistortionEngine engine;
        DistortionLevels levels;
        int offset = 0;

        explicit Render (double rate) { engine.prepare (rate); }

        template <typename Generator>
        void run (Signal& result, int length, DistortionSettings settings, Generator generator, int block = 128)
        {
            DistortionEngine::Inputs inputs {};
            DistortionEngine::Samples master {}, output {};
            for (int i = 0; i < length;)
            {
                const auto count = std::min (length - i, block);
                for (int j = 0; j < count; ++j)
                {
                    const auto frame = generator (offset + j);
                    inputs[DistortionEngine::preLeft][j] = inputs[DistortionEngine::preRight][j] = frame.main;
                    inputs[DistortionEngine::postLeft][j] = inputs[DistortionEngine::postRight][j] = frame.main * frame.envelope;
                    inputs[DistortionEngine::envelope][j] = frame.envelope;
                    inputs[DistortionEngine::subEnvelope][j] = frame.sub != 0.0f ? 1.0f : 0.0f;
                    inputs[DistortionEngine::sub][j] = frame.sub;
                    master[j] = frame.master;
                }
                engine.process (inputs, master, count, output.data(), nullptr, settings, levels);
                result.insert (result.end(), output.begin(), output.begin() + count);
                i += count;
                offset += count;
            }
        }
    };

    double tone (const Signal& signal, double frequency, double rate, int start, int count)
    {
        double real = 0.0, imaginary = 0.0;
        for (int i = start; i < start + count; ++i)
        {
            const auto phase = cycles * i * frequency / rate;
            real += signal[static_cast<size_t> (i)] * std::cos (phase);
            imaginary += signal[static_cast<size_t> (i)] * std::sin (phase);
        }
        return 2.0 * std::hypot (real, imaginary) / count;
    }

    double rms (const Signal& signal, int start, int end)
    {
        double energy = 0.0;
        for (int i = start; i < end; ++i)
            energy += static_cast<double> (signal[i]) * signal[i];
        return std::sqrt (energy / (end - start));
    }

    void curves()
    {
        for (int i = 0; i < static_cast<int> (Algorithm::count); ++i)
        {
            const auto algorithm = static_cast<Algorithm> (i);
            require (distortionTransfer (algorithm, 0.0f, 64.0f, 1.0f, 1.0f) == 0.0f,
                     "A transfer curve generated output on silence.");
            float shapeDifference = 0.0f, biasDifference = 0.0f;
            for (int step = -400; step <= 400; ++step)
            {
                const auto x = static_cast<float> (step) / 400.0f;
                const auto a = distortionTransfer (algorithm, x, 1.0f, 0.0f, 0.0f);
                const auto b = distortionTransfer (algorithm, x, 1.0f, 1.0f, 0.0f);
                const auto c = distortionTransfer (algorithm, x, 1.0f, 1.0f, 0.7f);
                const auto d = distortionTransfer (algorithm, x, 64.0f, 1.0f, -1.0f);
                require (std::isfinite (d) && std::abs (d) <= 2.5f, "Unbounded distortion transfer.");
                shapeDifference += std::abs (a - b);
                biasDifference += std::abs (b - c);
            }
            require (algorithm == Algorithm::reduce || shapeDifference > 1.0f, "Shape did not change the transfer.");
            require (hasBias (algorithm) ? biasDifference > 1.0f : biasDifference == 0.0f,
                     "Bias applicability does not match the transfer.");
        }

        DistortionSettings settings;
        settings.bypass = false;
        settings.global = { Algorithm::reduce, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, false };
        const auto sine = [] (int i) { return Frame { 0.35f * std::sin (static_cast<float> (cycles * 3000 * i / 48000)) }; };
        Signal stepped, passed;
        Render reduced (48000), direct (48000);
        reduced.run (stepped, 9600, settings, sine, 17);
        settings.global.shape = 0.0f;
        direct.run (passed, 9600, settings, sine, 43);
        require (tone (stepped, 3000, 48000, 4800, 4800) < 0.4 * tone (passed, 3000, 48000, 4800, 4800),
                 "Sample-rate reducer did not hold and change the signal spectrum.");
    }

    void transportAndReconstruction()
    {
        const auto impulse = [] (int i) { return Frame { i == 0 ? 0.3f : 0.0f }; };
        for (const auto rate : { 44100.0, 48000.0, 96000.0 })
        {
            double worstDb = 0.0, worstPhaseError = 0.0;
            const auto length = static_cast<int> (rate / 5.0);
            std::array<Signal, 4> responses;
            for (int os = 0; os < 4; ++os)
            {
                DistortionSettings settings;
                settings.oversampling = os;
                Render render (rate);
                Signal bypassed;
                render.run (bypassed, 200, settings, impulse, 17);
                const auto max = std::max_element (bypassed.begin(), bypassed.end());
                require (max == bypassed.begin() + render.engine.latency() && *max == 0.3f,
                         "Global bypass impulse did not match the reported transport latency.");

                render.engine.reset();
                render.offset = 0;
                settings.bypass = false;
                render.run (responses[os], length, settings, impulse, 127);
                for (auto hz : { 25.0, 55.0, 120.0, 600.0, 2000.0, 9300.0 })
                {
                    const auto response = [&] (const Signal& signal)
                    {
                        std::complex<double> sum {};
                        for (int i = 0; i < length; ++i)
                            sum += static_cast<double> (signal[i]) * std::polar (1.0, -cycles * hz * i / rate);
                        return sum;
                    };
                    const auto measured = response (responses[os]);
                    const auto error = std::abs (20.0 * std::log10 (std::abs (measured) / 0.3));
                    worstDb = std::max (worstDb, error);
                    if (hz <= 2000)
                    {
                        const auto phaseInSamples = std::abs (std::arg (measured / response (responses[0]))) * rate / (cycles * hz);
                        worstPhaseError = std::max (worstPhaseError, phaseInSamples);
                    }
                }
            }

            const auto crossed = ThreeBandCrossover::orderedFrequencies (rate, 1000, 450);
            require (crossed[1] >= 1.5f * crossed[0], "Crossover ordering failed.");
            std::cout << rate << " Hz reconstruction max " << worstDb << " dB; OS phase delta "
                      << worstPhaseError << " samples (25–2000 Hz)\n";
            require (worstDb < 0.10, "Bypassed multiband reconstruction departed from unity.");
            require (worstPhaseError < 0.7, "Oversampling phase centres do not share the reported latency.");
        }
    }

    void routing()
    {
        constexpr double rate = 48000;
        const auto sine = [rate] (int i)
        {
            return Frame { 0.22f * std::sin (static_cast<float> (cycles * i * 31 / rate)),
                           0.18f * std::sin (static_cast<float> (cycles * i * 43 / rate)) };
        };

        DistortionSettings settings;
        settings.bypass = false;
        settings.oversampling = 2;
        settings.global = { Algorithm::hard, 18.0f, 0.5f, 0.0f, 1.0f, 0.0f, false };

        Signal off, protectedSub, rebuilt;
        Render normal (rate), protect (rate), rebuild (rate);
        normal.run (off, 2 * rate, settings, sine);
        settings.subMode = SubProtectionMode::protect;
        settings.overlap = 0.0f;
        protect.run (protectedSub, 2 * rate, settings, sine);
        settings.subMode = SubProtectionMode::rebuild;
        rebuild.run (rebuilt, 2 * rate, settings, sine);
        const auto at = [&] (const Signal& signal, double hz) { return tone (signal, hz, rate, rate, rate); };
        require (std::abs (at (protectedSub, 43) - 0.18) < 0.015
                 && std::abs (at (rebuilt, 43) - at (protectedSub, 43)) < 0.008,
                 "Distortion changed the independent clean fundamental.");
        require (at (rebuilt, 31) < 0.06 * at (protectedSub, 31), "Rebuild did not remove the overlapping main low.");
        require (std::abs (at (off, 43) - at (protectedSub, 43)) > 0.02, "Off did not distort the combined source.");

        settings.subMode = SubProtectionMode::off;
        const auto independentSub = [rate] (int i)
        {
            return Frame { 0.0f, 0.18f * static_cast<float> (std::sin (cycles * i * 43 / rate)), 0.0f };
        };
        settings.preEnvelope = true;
        Signal preSub;
        Render preWithSub (rate);
        preWithSub.run (preSub, 2 * rate, settings, independentSub);
        require (at (preSub, 43) > 0.1 && at (preSub, 129) > 0.04,
                 "PRE placement silenced or bypassed an independently enveloped sub in Off mode.");
        settings.preEnvelope = false;
        const auto higherSine = [rate] (int i) { return Frame { 0.12f * std::sin (static_cast<float> (cycles * i * 390 / rate)) }; };
        Signal dry, wet, mixed;
        Render allDry (rate), allWet (rate), half (rate);
        settings.global.mix = 0.0f;
        allDry.run (dry, 14000, settings, higherSine);
        settings.global.mix = 1.0f;
        allWet.run (wet, 14000, settings, higherSine);
        settings.global.mix = 0.5f;
        half.run (mixed, 14000, settings, higherSine);
        for (size_t i = 0; i < mixed.size(); ++i)
            require (std::abs (mixed[i] - 0.5f * (dry[i] + wet[i])) < 1.0e-5f, "Distortion wet/dry alignment changed.");

        settings.global.bypass = true;
        settings.bands[0].solo = true;
        settings.bands[0].mute = true;
        Signal muted;
        Render soloMute (rate);
        soloMute.run (muted, 8192, settings, higherSine, 31);
        require (rms (muted, 0, 8192) == 0.0, "Mute did not override band solo.");
    }

    void toneFilters()
    {
        constexpr int rate = 48000;
        const auto probe = [rate] (int i)
        {
            return Frame { 0.08f * static_cast<float> (std::sin (cycles * i * 60 / rate)
                + std::sin (cycles * i * 900 / rate) + std::sin (cycles * i * 7000 / rate)) };
        };
        const auto response = [&] (ToneSettings filter, bool post)
        {
            DistortionSettings s;
            s.bypass = false;
            s.oversampling = 2;
            if (post)
                s.post[0] = filter;
            else
                s.pre[0] = filter;
            Render render (rate);
            Signal signal;
            render.run (signal, rate / 2, s, probe);
            return std::array<double, 3> { tone (signal, 60, rate, rate / 4, rate / 4),
                                          tone (signal, 900, rate, rate / 4, rate / 4),
                                          tone (signal, 7000, rate, rate / 4, rate / 4) };
        };
        const auto hp = response ({ ToneFilter::highPass, 260.0f, 0.0f, 0.7071f, true }, false);
        const auto lp = response ({ ToneFilter::lowPass, 2700.0f, 0.0f, 0.7071f, true }, false);
        const auto ls = response ({ ToneFilter::lowShelf, 250.0f, 8.0f, 0.7071f, true }, true);
        const auto pk = response ({ ToneFilter::peak, 900.0f, 8.0f, 2.0f, true }, false);
        const auto hs = response ({ ToneFilter::highShelf, 2500.0f, 8.0f, 0.7071f, true }, true);
        const auto bypass = response ({ ToneFilter::peak, 900.0f, 18.0f, 8.0f, false }, true);
        require (hp[0] < 0.07 * hp[1] && lp[2] < 0.17 * lp[0]
                 && ls[0] > 2.4 * ls[2] && pk[1] > 2.4 * pk[0] && hs[2] > 2.4 * hs[0]
                 && std::abs (bypass[1] - 0.08) < 0.001, "A tone control or independent bypass is ineffective.");
    }

    void dcGainAndEnvelope()
    {
        constexpr double rate = 48000.0;
        const auto sine = [rate] (int i)
        {
            return Frame { 0.2f * std::sin (static_cast<float> (cycles * 160 * i / rate)), 0.0f, 1.0f, 0.45f };
        };
        DistortionSettings settings;
        settings.bypass = false;
        settings.oversampling = 1;
        settings.global = { Algorithm::asymmetric, 25.0f, 0.6f, 0.7f, 1.0f, 0.0f, false };
        Signal biased, matched, gated;
        Render uncompensated (rate), compensated (rate);
        uncompensated.run (biased, 96000, settings, sine);
        require (std::abs (std::accumulate (biased.begin() + 48000, biased.end(), 0.0) / 48000) < 1.0e-5,
                 "Asymmetric stage leaked DC.");
        settings.autoGain = true;
        settings.speedMs = 250;
        settings.maxCompensation = 6;
        settings.strength = 1;
        compensated.run (matched, 96000, settings, sine);
        const auto reduction = compensated.levels.compensationDb;
        require (reduction < -1.0f && reduction >= -6.01f
                 && rms (matched, 48000, 96000) < rms (biased, 48000, 96000) * 0.85,
                 "Automatic gain compensation failed to reduce the level safely.");
        compensated.run (gated, 48000, settings, [] (int) { return Frame { 0.0f, 0.0f, 0.0f }; });
        require (reduction == compensated.levels.compensationDb && rms (gated, 40000, 48000) < 1.0e-6,
                 "Gain compensation chased silence or generated output.");

        settings.autoGain = false;
        settings.global = { Algorithm::hard, 24.0f, 0.5f, 0.0f, 1.0f, 0.0f, false };
        const auto reverse = [&] (int i)
        {
            auto frame = sine (i);
            frame.envelope = std::clamp ((i - 4800) / 19200.0f, 0.0f, 1.0f);
            return frame;
        };
        Render post (rate), pre (rate);
        Signal postSignal, preSignal;
        post.run (postSignal, 29000, settings, reverse, 29);
        settings.preEnvelope = true;
        pre.run (preSignal, 29000, settings, reverse, 111);
        require (rms (preSignal, 2000, 4300) == 0.0
                 && rms (preSignal, 8000, 9500) < 0.3 * rms (preSignal, 23000, 24500)
                 && rms (postSignal, 8000, 9500) > 2.0 * rms (preSignal, 8000, 9500),
                 "Envelope placement lost the reverse buildup or had no effect.");
    }

    void automationAndExtremes()
    {
        Render render (96000);
        Signal silence, output;
        DistortionSettings s;
        s.bypass = false;
        s.oversampling = 3;
        for (auto& band : s.bands)
            for (auto& stage : band.stages)
                stage = { Algorithm::diode, 36.0f, 1.0f, 1.0f, 1.0f, 12.0f, false };
        s.global = { Algorithm::polynomial, 36.0f, 1.0f, -1.0f, 1.0f, 12.0f, false };
        s.pre[0] = { ToneFilter::highPass, 20.0f, 0.0f, 0.7071f, true };
        s.pre[1] = { ToneFilter::lowPass, 20000.0f, 0.0f, 0.7071f, true };
        s.pre[2] = { ToneFilter::lowShelf, 35.0f, 18.0f, 0.7071f, true };
        s.pre[3] = { ToneFilter::peak, 100.0f, 18.0f, 8.0f, true };
        s.pre[4] = { ToneFilter::highShelf, 14000.0f, 18.0f, 0.7071f, true };
        s.post[1] = { ToneFilter::peak, 100.0f, 18.0f, 8.0f, true };
        const auto silent = [] (int) { return Frame { 0.0f, 0.0f, 0.0f }; };
        render.run (silence, 2857, s, silent, 1);
        require (rms (silence, 0, 2857) == 0.0, "A biased stage generated output in silence.");

        const auto signal = [] (int i)
        {
            if (i % 997 == 0)
                return Frame { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() };
            return Frame { 0.7f * std::sin (static_cast<float> (cycles * i * 49 / 96000)),
                           0.95f * std::sin (static_cast<float> (cycles * i * 30 / 96000)) };
        };
        for (int i = 0; i < 16; ++i)
        {
            s.lowHz = i % 2 == 0 ? 1000.0f : 35.0f;
            s.highHz = i % 3 == 0 ? 450.0f : 14000.0f;
            s.oversampling = i % 4;
            s.global.algorithm = static_cast<Algorithm> (i % static_cast<int> (Algorithm::count));
            s.subMode = static_cast<SubProtectionMode> (i % 3);
            s.trim = 12.0f;
            s.preEnvelope = i % 2 == 0;
            s.pre[0].frequency = i % 2 == 0 ? 20.0f : 800.0f;
            s.pre[3].frequency = i % 2 == 0 ? 100.0f : 10000.0f;
            s.bypass = i % 4 == 2;
            render.run (output, 3200 + i, s, signal, i % 2 == 0 ? 128 : 31);
        }
        for (const auto x : output)
            require (std::isfinite (x) && std::abs (x) <= 1.0f, "Extreme automation exceeded the safety ceiling.");

        Render switching (48000);
        Signal continuous;
        s = {};
        s.bypass = false;
        const auto steady = [] (int i) { return Frame { 0.25f * std::sin (static_cast<float> (cycles * 80 * i / 48000)) }; };
        for (int step = 0; step < 8; ++step)
        {
            s.oversampling = step % 4;
            s.bypass = step == 4;
            switching.run (continuous, 4800, s, steady, 43);
        }
        for (size_t i = 1; i < continuous.size(); ++i)
            require (std::abs (continuous[i] - continuous[i - 1]) < 0.025f, "Routing automation produced a discontinuity.");
    }

    void aliasAndPerformance()
    {
        constexpr int transformLength = 4096, bin = 619, rate = 48000;
        constexpr double frequency = static_cast<double> (bin) * rate / transformLength;
        constexpr double foldedFifth = rate - 5.0 * frequency;
        const auto generator = [transformLength, bin] (int i)
        {
            return Frame { 0.45f * static_cast<float> (std::sin (cycles * (i % transformLength) * bin / transformLength)),
                           0.0f, 1.0f, 0.35f };
        };
        DistortionSettings s;
        s.bypass = false;
        s.global = { Algorithm::hard, 18.0f, 0.4f, 0.0f, 1.0f, 0.0f, false };
        double nativeAlias = 0.0;
        for (int choice = 0; choice < 4; ++choice)
        {
            s.oversampling = choice;
            Render render (rate);
            Signal signal;
            render.run (signal, 3 * transformLength, s, generator);
            const auto alias = 20.0 * std::log10 (tone (signal, foldedFifth, rate, transformLength, transformLength)
                                               / tone (signal, frequency, rate, transformLength, transformLength));
            if (choice == 0)
                nativeAlias = alias;
            if (choice == 2)
                require (alias < nativeAlias - 18.0, "Oversampling did not suppress the hard clipper's aliased fifth.");

            // Benchmark fixed input and preallocated output with two active
            // stages per band, global clipping and both crossover networks.
            Render benchmark (rate);
            for (auto& band : s.bands)
                band.stages = { DistortionStageSettings { Algorithm::tube, 12, 0.5f, 0, 0.8f, 0, false },
                                DistortionStageSettings { Algorithm::soft, 6, 0.5f, 0, 1, 0, false } };
            auto measured = s;
            s.bands = {};
            DistortionEngine::Inputs input {};
            DistortionEngine::Samples master {}, left {}, right {};
            master.fill (0.35f);
            for (int i = 0; i < DistortionEngine::chunkSize; ++i)
            {
                const auto frame = generator (i);
                for (auto channel : { DistortionEngine::preLeft, DistortionEngine::preRight,
                                      DistortionEngine::postLeft, DistortionEngine::postRight })
                    input[channel][i] = frame.main;
                input[DistortionEngine::envelope][i] = 1.0f;
                input[DistortionEngine::sub][i] = frame.main * 0.1f;
            }
            const auto before = std::chrono::steady_clock::now();
            constexpr int blocks = 1500;
            for (int i = 0; i < blocks; ++i)
                benchmark.engine.process (input, master, DistortionEngine::chunkSize,
                                          left.data(), right.data(), measured, benchmark.levels);
            const auto elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - before).count();
            const auto load = 100.0 * elapsed * rate / (blocks * DistortionEngine::chunkSize);
            std::cout << (1 << choice) << "x stereo 48 kHz/128: " << std::fixed << std::setprecision (2)
                      << load << "% realtime, aliased fifth " << alias << " dBc, fixed latency "
                      << benchmark.engine.latency() << " samples\n";
        }
    }
}

void testDistortion()
{
    curves();
    transportAndReconstruction();
    routing();
    toneFilters();
    dcGainAndEnvelope();
    automationAndExtremes();
    aliasAndPerformance();
}

#include "DSP/LoudnessEngine.h"
#include "PluginProcessor.h"
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace
{
    using namespace reverseghast::dsp;
    constexpr auto twoPi = juce::MathConstants<double>::twoPi;

    void require (bool condition, const char* message)
    {
        if (! condition) throw std::runtime_error (message);
    }

    float sine (int i, double rate, double hz) { return static_cast<float> (std::sin (twoPi * i * hz / rate)); }

    struct Projection
    {
        double real = 0.0, imag = 0.0;
        int count = 0;

        void add (int i, double rate, double hz, float sample)
        {
            const auto theta = twoPi * i * hz / rate;
            real += std::cos (theta) * sample;
            imag += std::sin (theta) * sample;
            ++count;
        }
        double magnitude() const { return 2.0 * std::hypot (real, imag) / count; }
    };

    double measuredEq (double rate, EqBandSettings band, double hz, float& dynamicDb)
    {
        ParametricEq eq;
        eq.prepare (rate);
        EqSettings settings;
        settings.bypass = false;
        settings.bands[0] = band;
        eq.configure (settings);
        Projection projection;
        for (auto i = 0; i < static_cast<int> (rate); ++i)
        {
            const auto x = 0.35f * sine (i, rate, hz);
            const auto y = eq.next ({ x, x });
            if (i >= rate * 0.5) projection.add (i, rate, hz, y.left);
        }
        dynamicDb = eq.gainChanges()[0];
        return 20.0 * std::log10 (projection.magnitude() / 0.35);
    }

    void equalizer (double rate)
    {
        EqBandSettings band;
        band.enabled = true;
        band.hz = 1000;
        band.gain = 8.0f;
        band.q = 1.4f;
        for (auto type : { ToneFilter::peak, ToneFilter::lowShelf, ToneFilter::highShelf, ToneFilter::lowPass,
                           ToneFilter::highPass, ToneFilter::notch, ToneFilter::bandPass })
        {
            band.type = type;
            for (auto hz : { 250.0, 900.0, 2500.0 })
            {
                float unused = 0;
                const auto db = measuredEq (rate, band, hz, unused);
                require (std::abs (db - eqBandResponse (band, hz, rate)) < 0.10, "EQ measured response differs from the preview");
            }
        }
        band.type = ToneFilter::lowPass;
        band.slope = 3;
        float unused = 0;
        require (measuredEq (rate, band, 2000, unused) < -35, "48 dB/octave pass slope is ineffective");

        band.type = ToneFilter::peak;
        band.gain = 0;
        band.dynamics = { true, -24, 9, 4, 12, 100, 1000, 0.33f, Direction::downward, Detection::rms };
        float near = 0, away = 0;
        const auto cut = measuredEq (rate, band, 1000, near);
        measuredEq (rate, band, 250, away);
        require (cut < -6 && std::abs (cut - near) < 0.15 && std::abs (away) < 0.5,
                 "Dynamic EQ failed to track its detector band");
        band.dynamics.direction = Direction::upward;
        band.dynamics.detection = Detection::peak;
        band.dynamics.threshold = -2;
        require (measuredEq (rate, band, 1000, near) > 4.0 && near > 4.0f, "Upward dynamic EQ did not lift the selected band");

        ParametricEq eq;
        eq.prepare (rate);
        EqSettings s;
        s.bypass = false;
        s.bands[0].enabled = true;
        s.bands[0].gain = 10.0f;
        s.bands[0].channel = EqChannel::side;
        eq.configure (s);
        for (int i = 0; i < 2500; ++i)
        {
            const auto x = 0.1f * sine (i, rate, 1000);
            const auto y = eq.next ({ x, x });
            require (std::abs (y.left - x) < 1.0e-6f && std::abs (y.right - x) < 1.0e-6f, "Side EQ altered a mono signal");
        }
        float previous = 0.0f;
        for (int i = 0; i < 8192; ++i)
        {
            if (i % 23 == 0)
            {
                auto& b = s.bands[0];
                b.type = static_cast<ToneFilter> ((i / 23) % 7);
                b.channel = static_cast<EqChannel> ((i / 23) % 5);
                b.slope = (i / 23) % 4;
                b.hz = i % 2 == 0 ? 20.0f : 20000.0f;
                b.q = i % 2 == 0 ? 18.0f : 0.25f;
                eq.configure (s);
            }
            const auto x = 0.02f * sine (i, rate, 190);
            const auto y = eq.next ({ x, -x });
            require (std::isfinite (y.left) && std::abs (y.left - previous) < 0.6f, "EQ topology automation jumped or became unstable");
            previous = y.left;
        }
    }

    void resonance()
    {
        constexpr auto rate = 48000.0;
        constexpr auto hz = rate / SpectrumAnalysis::fftSize;
        ResonanceSuppressor::Tracker tracker;
        ResonanceSuppressor::Spectrum spectrum;
        spectrum.fill (-58);
        spectrum[10] = -9;
        spectrum[40] = -12;
        spectrum[44] = -51;
        const auto pitch = static_cast<float> (hz * 10);
        ResonanceSettings s;
        s.bypass = false;
        s.amount = 0.75f;
        s.attack = 35.0f;
        s.release = 180.0f;
        s.maximum = 6.0f;
        const auto first = tracker.update (spectrum, rate, pitch, pitch, s);
        require (first[0].db == 0 && first[1].db == 0, "One FFT frame triggered resonance suppression");
        ResonanceSuppressor::Peaks peaks {};
        for (auto i = 0; i < 4; ++i) peaks = tracker.update (spectrum, rate, pitch, pitch, s);
        auto tracked = false;
        for (const auto& p : peaks)
        {
            require (p.db == 0 || p.hz > pitch * 3.2f, "A protected harmonic became a suppression target");
            tracked |= p.db < -1.0f && std::abs (p.hz - 40 * hz) < hz;
        }
        require (tracked, "Persistent spectral peak was missed");

        ResonanceSuppressor processor;
        processor.prepare (rate);
        auto peakReduction = 0.0f;
        constexpr int block = 128;
        for (int i = 0; i < 24576; i += block)
        {
            processor.configure (s);
            for (auto j = 0; j < block; ++j)
            {
                const auto x = 0.4f * sine (i + j, rate, 40 * hz) + 0.17f * sine (i + j, rate, pitch);
                const auto y = processor.next ({ x, -x }, pitch);
                require (std::isfinite (y.left) && std::abs (y.left + y.right) < 1.0e-6f,
                         "Resonance suppressor damaged stereo symmetry");
            }
            peakReduction = std::max (peakReduction, processor.reduction());
            juce::Thread::sleep (2);
        }
        require (peakReduction > 1.0f && peakReduction <= s.maximum, "Async resonance analysis did not deliver bounded attenuation");
    }

    void dynamics (double rate)
    {
        CompressorSettings s;
        s.threshold = -20;
        s.ratio = 4;
        s.knee = 0;
        s.detection = Detection::peak;
        s.attack = 20;
        s.release = 100;
        Compressor compressor;
        compressor.prepare (rate);
        compressor.configure (s, 1.0f);

        const auto samples = [rate] (float ms) { return static_cast<int> (rate * 0.001 * ms); };
        const auto step = [&] (float value, float ms)
        {
            Stereo y {};
            for (int i = 0; i < samples (ms); ++i)
                y = compressor.next ({ value, 0.3f * value }, { value, 0.3f * value });
            return y;
        };
        const auto early = step (1.0f, 4.0f);
        const auto settled = step (1.0f, 360.0f);
        require (early.left > settled.left * 2.0f && std::abs (levelDb (settled.left) + 15.0f) < 0.08f,
                 "Compressor attack or gain curve is incorrect");
        require (std::abs (settled.right / settled.left - 0.3f) < 1.0e-5f
                 && std::abs (compressor.reduction() - 15.0f) < 0.08f, "Stereo link or gain reduction meter is incorrect");
        const auto held = step (0.02f, 30.0f);
        const auto recovered = step (0.02f, 800.0f);
        require (std::abs (recovered.left - 0.02f) < 0.0001f && held.left < recovered.left * 0.65f,
                 "Compressor release is incorrect");
        require (Compressor::gainCurve (-29, -15, 3, 5, Direction::upward) > 8.0f
                 && Compressor::gainCurve (-110, -15, 3, 5, Direction::upward) == 0.0f,
                 "Upward compression curve or silence gate is incorrect");

        for (auto hz : { 45.0, 150.0, 500.0, 2300.0, 6000.0 })
        {
            MultibandCompressor split;
            split.prepare (rate);
            MultibandSettings settings;
            settings.bypass = false;
            for (auto& b : settings.bands) b.bypass = true;
            split.configure (settings);
            Projection sum;
            for (auto i = 0; i < samples (400); ++i)
            {
                const auto x = 0.3f * sine (i, rate, hz);
                Stereo out { x, x };
                auto sub = x;
                split.process (out, sub);
                require (out.left == sub && out.right == sub, "Multiband phase alignment differs between the main and sub paths");
                if (i >= samples (200)) sum.add (i, rate, hz, out.left);
            }
            require (std::abs (20.0 * std::log10 (sum.magnitude() / 0.3)) < 0.04, "Multiband recombination changes magnitude");
        }

        GlueCompressor highPassGlue, lowPassGlue;
        highPassGlue.prepare (rate);
        lowPassGlue.prepare (rate);
        GlueSettings glue;
        glue.bypass = false;
        glue.detectorHp = 450.0f;
        glue.compressor = s;
        highPassGlue.configure (glue);
        glue.detectorHp = 22.0f;
        lowPassGlue.configure (glue);
        for (auto i = 0; i < samples (440); ++i)
        {
            const auto x = 0.6f * sine (i, rate, 55);
            highPassGlue.next ({ x, x });
            lowPassGlue.next ({ x, x });
        }
        require (highPassGlue.reduction() < 0.3f && lowPassGlue.reduction() > 8.0f, "Glue detector high-pass has no useful effect");
    }

    void transientAndStereo (double rate)
    {
        TransientShaper shaper;
        shaper.prepare (rate);
        TransientSettings s;
        s.bypass = false;
        s.attack = 0.8f;
        s.sustain = -0.55f;
        s.sensitivity = 1.0f;
        TransientShaper reverse;
        reverse.prepare (rate);
        shaper.configure (s);
        s.reverse = true;
        reverse.configure (s);
        TransientShaper slowReverse;
        slowReverse.prepare (rate);
        s.attackMs = 62.0f;
        s.sustainMs = 550.0f;
        slowReverse.configure (s);
        Stereo attack {}, sustain {}, rise {}, end {}, slowEnd {};
        auto last = 0.0f;
        for (auto i = 0; i < static_cast<int> (rate * 0.35); ++i)
        {
            const auto t = i / rate;
            attack = t < 0.02 ? shaper.next ({ 0.2f, 0.2f }, 0) : attack;
            if (t >= 0.02) sustain = shaper.next ({ 0.2f, 0.2f }, 0);
            const auto buildup = static_cast<float> (std::min (1.0, t * 5.0)) * 0.25f;
            const auto x = reverse.next ({ buildup, buildup }, t < 0.2 ? 0.85f : -0.85f);
            if (t < 0.2) rise = x;
            else end = x;
            slowEnd = slowReverse.next ({ buildup, buildup }, t < 0.2 ? 0.85f : -0.85f);
            require (std::abs (x.left - last) < 0.008f, "Reverse transient shaping clicks on a stage transition");
            last = x.left;
        }
        require (attack.left > 0.22f && sustain.left < 0.18f && rise.left > 0.34f && end.left < 0.21f,
                 "Transient shaping did not separate the attack, buildup and sustain");
        require (slowEnd.left > end.left + 0.025f, "Reverse transient shaping ignored the sustain detection time");

        StereoImager imager;
        imager.prepare (rate);
        ImagerSettings image;
        image.bypass = false;
        image.decorrelation = 0.8f;
        image.high = 1.45f;
        image.monoHz = 210.0f;
        imager.configure (image);
        Projection lowSide;
        for (auto i = 0; i < static_cast<int> (rate * 0.5); ++i)
        {
            const auto mid = 0.3f * sine (i, rate, 800);
            const auto side = 0.2f * sine (i, rate, 35);
            const auto y = imager.next ({ mid + side, mid - side });
            require (std::abs (0.5f * (y.left + y.right) - mid) < 1.0e-6f, "Imager altered the mono fold");
            if (i >= rate * 0.3) lowSide.add (i, rate, 35, 0.5f * (y.left - y.right));
        }
        require (lowSide.magnitude() < 0.015, "Imager failed to narrow the low side signal");
    }

    void harmonicAndClip()
    {
        constexpr auto rate = 48000.0;
        for (auto mode : { Harmonics::even, Harmonics::odd, Harmonics::mixed })
        {
            HarmonicExciter exciter;
            exciter.prepare (rate);
            ExciterSettings s;
            s.bypass = false;
            s.character = mode;
            s.high = 9000;
            s.drive = 20;
            s.amount = 1;
            s.tone = 10000;
            StereoChunk block;
            Projection even, odd;
            for (auto i = 0; i < 9600; i += 96)
            {
                for (auto j = 0; j < 96; ++j)
                    block[j] = { 0.27f * sine (i + j, rate, 1000), 0.0f };
                exciter.process (block, 96, s);
                if (i >= 4800)
                    for (auto j = 0; j < 96; ++j)
                    {
                        even.add (i + j, rate, 2000, block[j].left);
                        odd.add (i + j, rate, 3000, block[j].left);
                        require (std::abs (block[j].right) < 1.0e-7f, "Exciter leaked across channels");
                    }
            }
            const auto e = even.magnitude(), o = odd.magnitude();
            require ((mode == Harmonics::odd ? e < 1.0e-4 : e > 0.012)
                     && (mode == Harmonics::even ? o < 1.0e-4 : o > 0.012),
                     "Exciter harmonic parity is incorrect");
        }

        AdvancedClipSettings s;
        s.bypass = false;
        s.mode = ClipMode::hard;
        s.threshold = -10;
        s.ceiling = -1;
        const auto hard = AdvancedClipper::transfer (1.0f, s);
        require (std::abs (hard - amplitude (s.threshold)) < 1.0e-6f, "Hard clip threshold is wrong");
        s.mode = ClipMode::asymmetric;
        require (AdvancedClipper::transfer (1.0f, s) > -AdvancedClipper::transfer (-1.0f, s), "Asymmetric clipping is symmetric");
        s.mode = ClipMode::soft;
        s.curve = 0.0f;
        const auto sharp = AdvancedClipper::transfer (0.32f, s);
        s.curve = 1.0f;
        require (sharp - AdvancedClipper::transfer (0.32f, s) > 0.025f, "Soft clipping curve does not change the knee");

        AdvancedClipper clipper;
        clipper.prepare (rate);
        s.mode = ClipMode::hard;
        StereoChunk block;
        Projection raw, oversampled;
        for (auto i = 0; i < 9600; i += 96)
        {
            for (auto j = 0; j < 96; ++j)
            {
                const auto x = 0.8f * sine (i + j, rate, 7000);
                block[j] = { x, x };
                if (i >= 4800) raw.add (i + j, rate, 13000, AdvancedClipper::transfer (x, s));
            }
            clipper.process (block, 96, s);
            if (i >= 4800)
                for (auto j = 0; j < 96; ++j) oversampled.add (i + j, rate, 13000, block[j].left);
        }
        const auto rejection = 20.0 * std::log10 (raw.magnitude() / oversampled.magnitude());
        std::cout << "Phase 04 4x clipper folded fifth rejection: " << rejection << " dB\n";
        require (rejection > 15.0 && clipper.activity() > 0.42f, "Clipper oversampling or activity metering failed");

        for (auto dryWet : { 0.0f, 0.5f, 1.0f })
        {
            clipper.reset();
            s.mix = dryWet;
            float peak = 0.0f;
            int index = -1;
            for (auto i = 0; i < 512; i += 128)
            {
                block = {};
                if (i == 0) block[7] = { 0.15f, 0.15f };
                clipper.process (block, 128, s);
                for (auto j = 0; j < 128; ++j)
                    if (std::abs (block[j].left) > peak)
                    {
                        peak = std::abs (block[j].left);
                        index = i + j;
                    }
            }
            require (index == 7 + clipper.latency() && peak > 0.11f, "Clipper wet/dry latency or phase is misaligned");
        }
    }

    void limiterAndChain (double rate)
    {
        PeakLimiter limiter;
        limiter.prepare (rate);
        LimiterSettings settings;
        settings.bypass = false;
        settings.lookahead = 7.0f;
        settings.ceiling = -3.0f;
        settings.release = 72.0f;
        limiter.configure (settings);
        const auto delay = limiter.latency();
        const auto impulse = delay * 2;
        const auto peak = amplitude (settings.ceiling);
        auto beforehand = 0.2f;
        auto limited = 0.0f;
        auto reduction = 0.0f;
        for (int i = 0; i < delay * 9; ++i)
        {
            const auto x = limiter.next (i == impulse ? Stereo { 2.0f, 0.2f } : Stereo { 0.2f, 0.2f });
            require (std::abs (x.left) <= peak + 2.0e-6f && std::abs (x.right) <= peak + 2.0e-6f,
                     "Limiter exceeded its sample ceiling");
            if (i < delay) require (x.left == 0.0f, "Limiter latency is too short");
            if (i == impulse + delay / 2) beforehand = x.left;
            if (i == impulse + delay) { limited = x.left; reduction = limiter.reduction(); }
        }
        require (beforehand < 0.15f && std::abs (limited - peak) < 0.01f
                 && std::abs (reduction - (levelDb (2.0f) - settings.ceiling)) < 0.15f,
                 "Limiter lookahead, reporting or reduction is inaccurate");

        LoudnessEngine chain;
        chain.prepare (rate, 65);
        LoudnessSettings s;
        s.eq.bypass = false;
        s.eq.bands[0].enabled = true;
        s.eq.bands[0].gain = -12;
        s.multiband.bypass = false;
        s.multiband.bands[0].threshold = -48;
        s.multiband.bands[0].solo = true;
        s.transient.bypass = s.glue.bypass = s.exciter.bypass = s.imager.bypass = false;
        s.imager.midSide = 1.0f;
        s.imager.decorrelation = 1.0f;
        s.imager.width = 2.0f;
        DistortionEngine::StemBlock stems {};
        LoudnessEngine::TimingChunk timing {};
        DistortionEngine::Samples l {}, r {};
        Projection reconstruction;
        for (auto i = 0; i < 22050; )
        {
            const auto count = std::min (1 + (i * 13 + 19) % 128, 22050 - i);
            chain.configure (s);
            for (auto j = 0; j < count; ++j) stems[j] = { {}, 0.24f * sine (i + j, rate, 100) };
            chain.process (stems, timing, count, l.data(), r.data());
            for (auto j = 0; j < count; ++j)
            {
                require (l[j] == r[j], "Main-path processing widened the protected sub");
                if (i + j > 12500) reconstruction.add (i + j, rate, 100, l[j]);
            }
            i += count;
        }
        const auto levels = chain.levels();
        require (std::abs (reconstruction.magnitude() - 0.24) < 0.006 && levels.correlation > 0.999f && levels.side == 0.0f,
                 "Protected sub level, phase alignment or stereo telemetry is incorrect");

        chain.reset();
        s.clip.bypass = s.limiter.bypass = false;
        s.limiter.ceiling = -6.0f;
        s.imager.low = s.imager.mid = s.imager.high = 2.0f;
        s.exciter.drive = 30;
        s.exciter.amount = 1;
        s.clip.input = s.limiter.input = 24;
        s.clip.threshold = -22;
        stems = {};
        for (auto i = 0; i < 14; ++i)
        {
            chain.configure (s);
            chain.process (stems, timing, 128, l.data(), r.data());
            for (auto x : l) require (x == 0.0f, "Phase 04 chain made output from silence");
        }
        for (auto block = 0; block < 320; ++block)
        {
            s.eq.bands[0].type = static_cast<ToneFilter> (block % 7);
            s.eq.bands[0].hz = block % 2 == 0 ? 20.0f : 19000.0f;
            s.eq.bands[0].q = 18.0f;
            s.multiband.low = 1800.0f;
            s.multiband.high = 100.0f;
            s.limiter.lookahead = block % 2 == 0 ? 10.0f : 0.0f;
            chain.configure (s);
            const auto count = block % 3 == 0 ? 1 : (block % 3 == 1 ? 17 : 128);
            for (int i = 0; i < count; ++i)
            {
                const auto j = block * 128 + i;
                const auto sweep = 5.0f * static_cast<float> (std::sin (twoPi * (55 * j + 0.015 * j * j) / rate));
                auto seed = static_cast<std::uint32_t> (j) * 747796405u + 2891336453u;
                seed = ((seed >> ((seed >> 28u) + 4u)) ^ seed) * 277803737u;
                const auto noise = static_cast<float> (seed & 65535u) / 32768.0f - 1.0f;
                stems[i] = { { sweep + noise, sweep - noise }, 0.4f * sine (j, rate, 45) };
            }
            chain.process (stems, timing, count, l.data(), r.data());
            for (int i = 0; i < count; ++i)
                require (std::isfinite (l[i]) && std::isfinite (r[i]) && std::abs (l[i]) <= amplitude (-6.0f) + 2.0e-6f
                         && std::abs (r[i]) <= amplitude (-6.0f) + 2.0e-6f, "Extreme Phase 04 settings exceeded the limiter ceiling");
        }
    }
}

void testLoudness()
{
    for (auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        equalizer (rate);
        dynamics (rate);
        transientAndStereo (rate);
        limiterAndChain (rate);
    }
    harmonicAndClip();
    resonance();
}

void benchmarkLoudness()
{
    constexpr auto rate = 48000.0;
    constexpr auto count = DistortionEngine::chunkSize;
    constexpr auto iterations = 3600;
    LoudnessEngine chain;
    chain.prepare (rate, 65);
    std::cout << "Phase 04 latency: " << chain.latency() << " additional samples at 48 kHz\n";
    LoudnessSettings all;
    all.eq.bypass = all.resonance.bypass = all.multiband.bypass = all.transient.bypass = all.glue.bypass = false;
    all.exciter.bypass = all.imager.bypass = all.clip.bypass = all.limiter.bypass = false;
    all.transient.attack = 0.25f;
    all.imager.decorrelation = 0.35f;
    for (size_t i = 0; i < all.eq.bands.size(); ++i)
    {
        auto& b = all.eq.bands[i];
        b.enabled = b.dynamics.enabled = true;
        b.hz = b.dynamics.detectorHz = 80.0f * std::exp2 (static_cast<float> (i));
        b.gain = i % 2 == 0 ? 2.0f : -1.5f;
    }
    DistortionEngine::StemBlock stems {};
    LoudnessEngine::TimingChunk timing {};
    DistortionEngine::Samples l {}, r {};
    for (auto i = 0; i < count; ++i)
    {
        const auto note = (0.12f + i * 0.001f) * sine (i, rate, 220);
        const auto bite = 0.11f * sine (i, rate, 780);
        stems[i] = { { note + bite, note - bite }, 0.12f * sine (i, rate, 55) };
        timing[i] = { 0.8f, 55.0f };
    }

    const auto run = [&] (const char* name, const LoudnessSettings& settings)
    {
        chain.reset();
        for (auto i = 0; i < 50; ++i)
        {
            chain.configure (settings);
            chain.process (stems, timing, count, l.data(), r.data());
        }
        const auto start = std::chrono::steady_clock::now();
        for (auto i = 0; i < iterations; ++i)
        {
            chain.configure (settings);
            chain.process (stems, timing, count, l.data(), r.data());
        }
        const auto elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::cout << name << ": " << 100.0 * elapsed / (iterations * count / rate) << "% real time\n";
    };
    run ("Bypassed", {});
    LoudnessSettings staticEq;
    staticEq.eq = all.eq;
    for (auto& b : staticEq.eq.bands) b.dynamics.enabled = false;
    run ("Parametric EQ", staticEq);
    const auto module = [&] (const char* name, auto member)
    {
        LoudnessSettings solo;
        solo.*member = all.*member;
        run (name, solo);
    };
    module ("Dynamic EQ", &LoudnessSettings::eq);
    module ("Resonance suppressor", &LoudnessSettings::resonance);
    module ("Multiband", &LoudnessSettings::multiband);
    module ("Transient", &LoudnessSettings::transient);
    module ("Glue", &LoudnessSettings::glue);
    module ("Exciter", &LoudnessSettings::exciter);
    module ("Imager", &LoudnessSettings::imager);
    module ("Clipper", &LoudnessSettings::clip);
    module ("Limiter", &LoudnessSettings::limiter);
    run ("Full Phase 04", all);

    reverseghast::PluginProcessor plugin;
    using P = reverseghast::Param;
    const auto setParam = [&] (P id, float value)
    {
        auto* p = plugin.parameterState().getParameter (reverseghast::specFor (id).id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    setParam (P::distBypass, 0.0f);
    setParam (P::distOversampling, 2.0f);
    setParam (P::distSubMode, 1.0f);
    for (auto id : { P::distLowABypass, P::distLowBBypass, P::distMidABypass, P::distMidBBypass,
                     P::distHighABypass, P::distHighBBypass, P::distGlobalBypass })
        setParam (id, 0.0f);
    setParam (P::ampSustain, 60.0f);
    juce::AudioBuffer<float> audio (2, count);
    juce::MidiBuffer midi;
    const auto instrument = [&] (const char* name)
    {
        plugin.prepareToPlay (rate, count);
        midi.addEvent (juce::MidiMessage::noteOn (1, 45, 1.0f), 0);
        for (auto i = 0; i < 80; ++i) plugin.processBlock (audio, midi);
        const auto start = std::chrono::steady_clock::now();
        for (auto i = 0; i < iterations; ++i) plugin.processBlock (audio, midi);
        const auto elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::cout << name << ": " << 100.0 * elapsed / (iterations * count / rate) << "% real time\n";
    };
    instrument ("Instrument and Phase 03 4x");
    for (auto id : { P::eqBypass, P::resBypass, P::mbBypass, P::trBypass, P::glBypass, P::exBypass,
                     P::imBypass, P::clBypass, P::liBypass })
        setParam (id, 0.0f);
    for (auto id : { P::eq1Enable, P::eq2Enable, P::eq3Enable, P::eq4Enable, P::eq5Enable, P::eq6Enable,
                     P::eq7Enable, P::eq8Enable, P::eq1Dynamic, P::eq2Dynamic, P::eq3Dynamic, P::eq4Dynamic,
                     P::eq5Dynamic, P::eq6Dynamic, P::eq7Dynamic, P::eq8Dynamic })
        setParam (id, 1.0f);
    instrument ("Full instrument with Phase 03 4x and Phase 04");
}

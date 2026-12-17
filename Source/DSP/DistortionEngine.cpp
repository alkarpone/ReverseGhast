#include "DistortionEngine.h"
#include "ThreeBandCrossover.h"
#include "Waveshapers.h"

namespace reverseghast::dsp
{
    namespace
    {
        using Ramp = juce::SmoothedValue<float>;
        using LinkwitzRiley = juce::dsp::LinkwitzRileyFilter<float>;
        constexpr auto pi = juce::MathConstants<double>::pi;

        float gain (float db) noexcept { return juce::Decibels::decibelsToGain (db); }
        float blend (float a, float b, float t) noexcept { return a + t * (b - a); }
        void target (Ramp& ramp, float value, bool fresh) noexcept
        {
            if (fresh)
                ramp.setCurrentAndTargetValue (value);
            else
                ramp.setTargetValue (value);
        }

        float safe (float sample) noexcept
        {
            return std::clamp (finiteSample (sample), -32.0f, 32.0f);
        }

        float ceiling (float sample) noexcept
        {
            sample = safe (sample);
            const auto peak = std::abs (sample);
            constexpr auto knee = 0.94f;
            return peak <= knee ? sample : std::copysign (knee + (1.0f - knee)
                        * std::tanh ((peak - knee) / (1.0f - knee)), sample);
        }

        class Stage
        {
        public:
            void prepare (double rate, int oversampling)
            {
                factor = static_cast<float> (oversampling);
                pole = static_cast<float> (std::exp (-2.0 * pi * 5.0 / rate));
                for (auto* ramp : { &drive, &shape, &bias, &mix, &output })
                    ramp->reset (rate, 0.012);
                engagement.reset (rate, 0.005);
            }

            void reset() noexcept
            {
                previousInput = previousOutput = held = {};
                holdClock = 0.0f;
                running = false;
            }

            void configure (const DistortionStageSettings& s, bool fresh) noexcept
            {
                requested = s.algorithm;
                bypassed = s.bypass;
                if (fresh)
                {
                    active = requested;
                    engagement.setCurrentAndTargetValue (bypassed ? 0.0f : 1.0f);
                }
                target (drive, gain (s.drive), fresh);
                target (output, gain (s.output), fresh);
                target (shape, s.shape, fresh);
                target (bias, s.bias, fresh);
                target (mix, s.mix, fresh);
            }

            Stereo next (Stereo input) noexcept
            {
                if (requested != active && engagement.getCurrentValue() == 0.0f)
                {
                    active = requested;
                    reset();
                }

                engagement.setTargetValue (! bypassed && requested == active ? 1.0f : 0.0f);
                const auto wet = engagement.getNextValue() * mix.getNextValue();
                const auto d = drive.getNextValue(), c = shape.getNextValue(), b = bias.getNextValue();
                const auto out = output.getNextValue();
                if (wet == 0.0f)
                {
                    if (running)
                        reset();
                    return input;
                }
                running = true;

                Stereo distorted;
                if (active == Algorithm::reduce)
                {
                    // Advance in base-rate samples so oversampling does not change the hold rate.
                    const auto period = 1.0f + 23.0f * c;
                    if (holdClock <= 0.0f || c == 0.0f)
                    {
                        held = { Waveshapers::hardClip (input.left * d), Waveshapers::hardClip (input.right * d) };
                        holdClock = c == 0.0f ? 0.0f : holdClock + period;
                    }
                    holdClock -= 1.0f / factor;
                    distorted = held;
                }
                else
                {
                    distorted = { distortionTransfer (active, input.left, d, c, b),
                                  distortionTransfer (active, input.right, d, c, b) };
                }

                const Stereo blocked { distorted.left - previousInput.left + pole * previousOutput.left,
                                       distorted.right - previousInput.right + pole * previousOutput.right };
                previousInput = distorted;
                previousOutput = blocked;
                return { blend (input.left, blocked.left * out, wet), blend (input.right, blocked.right * out, wet) };
            }

        private:
            Ramp drive, shape, bias, mix, output, engagement;
            Stereo previousInput, previousOutput, held;
            float holdClock = 0.0f, factor = 1.0f, pole = 0.0f;
            Algorithm active = Algorithm::soft, requested = Algorithm::soft;
            bool bypassed = true, running = false;
        };

        class Tone
        {
        public:
            void prepare (double sampleRate)
            {
                rate = sampleRate;
                for (auto* ramp : { &frequency, &q, &level, &mix })
                    ramp->reset (rate, 0.020);
            }

            void reset() noexcept
            {
                state = {};
                countdown = 0;
            }

            void configure (const ToneSettings& s, bool fresh) noexcept
            {
                type = s.type;
                target (frequency, std::min (s.frequency, static_cast<float> (rate * 0.45)), fresh);
                target (q, s.q, fresh);
                target (level, gain (s.gain), fresh);
                target (mix, s.enabled ? 1.0f : 0.0f, fresh);
                if (fresh || (mix.getCurrentValue() == 0.0f && s.enabled))
                    countdown = 0;
            }

            Stereo next (Stereo x) noexcept
            {
                const auto wet = mix.getNextValue();
                if (wet == 0.0f)
                {
                    state = {};
                    return x;
                }

                if (countdown-- == 0)
                {
                    constexpr int interval = 16;
                    update (frequency.skip (interval), q.skip (interval), level.skip (interval));
                    countdown = interval - 1;
                }
                return { blend (x.left, tick (x.left, state[0]), wet),
                         blend (x.right, tick (x.right, state[1]), wet) };
            }

        private:
            void update (float hz, float resonance, float linearGain) noexcept
            {
                const std::array<float, 3> values { hz, resonance, linearGain };
                if (values == previous)
                    return;
                previous = values;
                using Coefficients = juce::dsp::IIR::ArrayCoefficients<double>;
                std::array<double, 6> c {};
                switch (type)
                {
                    case ToneFilter::highPass:  c = Coefficients::makeHighPass (rate, hz, resonance); break;
                    case ToneFilter::lowPass:   c = Coefficients::makeLowPass (rate, hz, resonance); break;
                    case ToneFilter::lowShelf:  c = Coefficients::makeLowShelf (rate, hz, resonance, linearGain); break;
                    case ToneFilter::peak:      c = Coefficients::makePeakFilter (rate, hz, resonance, linearGain); break;
                    case ToneFilter::highShelf: c = Coefficients::makeHighShelf (rate, hz, resonance, linearGain); break;
                }
                coefficients = { c[0] / c[3], c[1] / c[3], c[2] / c[3], c[4] / c[3], c[5] / c[3] };
            }

            float tick (float x, std::array<double, 2>& history) const noexcept
            {
                const auto& c = coefficients;
                const auto y = c[0] * x + history[0];
                history[0] = c[1] * x - c[3] * y + history[1];
                history[1] = c[2] * x - c[4] * y;
                return static_cast<float> (y);
            }

            Ramp frequency, q, level, mix;
            ToneFilter type = ToneFilter::peak;
            std::array<float, 3> previous {};
            std::array<double, 5> coefficients {};
            std::array<std::array<double, 2>, 2> state {};
            double rate = 48000.0;
            int countdown = 0;
        };

        class Band
        {
        public:
            void prepare (double rate, int factor)
            {
                for (auto& stage : stages)
                    stage.prepare (rate, factor);
                for (auto* ramp : { &input, &output, &wet, &audible })
                    ramp->reset (rate, 0.012);
            }

            void reset() noexcept
            {
                for (auto& stage : stages)
                    stage.reset();
            }

            void configure (const DistortionBandSettings& s, bool anySolo, bool fresh) noexcept
            {
                target (input, gain (s.input), fresh);
                target (output, gain (s.output), fresh);
                target (wet, s.bypass ? 0.0f : 1.0f, fresh);
                target (audible, ! s.mute && (! anySolo || s.solo) ? 1.0f : 0.0f, fresh);
                for (size_t i = 0; i < stages.size(); ++i)
                {
                    auto settings = s.stages[i];
                    settings.bypass |= s.bypass;
                    stages[i].configure (settings, fresh);
                }
            }

            Stereo next (Stereo dry) noexcept
            {
                const auto in = input.getNextValue(), out = output.getNextValue();
                const auto mix = wet.getNextValue(), gate = audible.getNextValue();
                if (mix == 0.0f || gate == 0.0f)
                    return { dry.left * gate, dry.right * gate };
                auto x = Stereo { dry.left * in, dry.right * in };
                for (auto& stage : stages)
                    x = stage.next (x);
                return { blend (dry.left, x.left * out, mix) * gate,
                         blend (dry.right, x.right * out, mix) * gate };
            }

        private:
            std::array<Stage, 2> stages;
            Ramp input, output, wet, audible;
        };

        class GainMatch
        {
        public:
            void prepare (double sampleRate) { rate = sampleRate; }
            void reset() noexcept { reference = processed = applied = desired = 0.0f; tick = 0; }

            void configure (const DistortionSettings& s, bool fresh) noexcept
            {
                if (s.speedMs != speedMs)
                {
                    speedMs = s.speedMs;
                    const auto seconds = std::max (0.25f, s.speedMs * 0.001f);
                    averaging = static_cast<float> (-std::expm1 (-1.0 / (rate * seconds)));
                    smoothing = static_cast<float> (-std::expm1 (-1.0 / (rate * seconds * 0.5)));
                }
                enabled = s.autoGain;
                strength = s.strength;
                limit = s.maxCompensation;
                if (fresh || ! enabled)
                    desired = 0.0f;
            }

            float next (Stereo dry, Stereo wet, float envelope) noexcept
            {
                if (! enabled && applied == 0.0f)
                    return 1.0f;

                if (tick-- == 0)
                {
                    tick = 31;
                    if (enabled && processed > 1.0e-8f && reference > 1.0e-8f)
                        desired = std::clamp (10.0f * std::log10 (reference / processed) * strength,
                                              -limit, limit);
                    appliedGain = gain (applied);
                }

                // Both energies use the same gate. During the quiet start and
                // release, the gain is held instead of chasing the ramp.
                const auto dryEnergy = 0.5f * (dry.left * dry.left + dry.right * dry.right);
                if (enabled && envelope > 0.18f && dryEnergy > 1.0e-7f)
                {
                    const auto wetEnergy = 0.5f * (wet.left * wet.left + wet.right * wet.right);
                    reference += averaging * (dryEnergy - reference);
                    processed += averaging * (wetEnergy - processed);
                }
                if (! enabled || envelope > 0.18f)
                    applied += smoothing * (desired - applied);
                if (std::abs (applied) < 1.0e-6f && desired == 0.0f)
                {
                    applied = 0.0f;
                    appliedGain = 1.0f;
                }
                return appliedGain;
            }

            float decibels() const noexcept { return applied; }

        private:
            double rate = 48000.0;
            float speedMs = -1.0f, averaging = 0.0f, smoothing = 0.0f;
            float reference = 0.0f, processed = 0.0f, desired = 0.0f, applied = 0.0f, appliedGain = 1.0f;
            float strength = 0.0f, limit = 0.0f;
            int tick = 0;
            bool enabled = false;
        };
    }

    class DistortionEngine::Lane
    {
    public:
        Lane (int choice, double baseRate)
            : rate (baseRate * static_cast<double> (1 << choice)), nativeRate (baseRate)
        {
            const auto factor = 1 << choice;
            if (choice > 0)
            {
                oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
                    numInputs, static_cast<size_t> (choice),
                    juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
                oversampling->initProcessing (chunkSize);
            }

            const juce::dsp::ProcessSpec spec { rate, static_cast<juce::uint32> (chunkSize * factor), 2 };
            crossover.prepare (spec);
            mainProtection.prepare (spec);
            cleanProtection.prepare (spec);
            for (auto* filter : { &alignLow, &alignHigh, &bridgeLow, &bridgeHigh })
            {
                filter->prepare (spec);
                filter->setType (juce::dsp::LinkwitzRileyFilterType::allpass);
            }
            for (auto& band : bands)
                band.prepare (rate, factor);
            global.prepare (rate, factor);
            for (auto& filter : preEq)
                filter.prepare (rate);
            for (auto& filter : postEq)
                filter.prepare (rate);
            for (auto* ramp : { &low, &high, &protectionHz, &preAmount, &protectedSub,
                                &attenuation, &subGain, &saturation, &trim, &monitorSub, &subPresence })
                ramp->reset (rate, 0.020);
            match.prepare (rate);
        }

        int latency() const noexcept
        {
            return oversampling != nullptr ? juce::roundToInt (oversampling->getLatencyInSamples()) : 0;
        }

        void setLatency (int total) { delay.resize (static_cast<size_t> (total - latency())); }

        void reset() noexcept
        {
            if (oversampling != nullptr)
                oversampling->reset();
            crossover.reset();
            for (auto* filter : { &mainProtection, &cleanProtection, &alignLow, &alignHigh, &bridgeLow, &bridgeHigh })
                filter->reset();
            for (auto& band : bands)
                band.reset();
            for (auto& filter : preEq)
                filter.reset();
            for (auto& filter : postEq)
                filter.reset();
            global.reset();
            match.reset();
            std::fill (delay.begin(), delay.end(), Stereo {});
            delayIndex = control = 0;
            fresh = true;
        }

        void process (const Inputs& inputs, int count, const DistortionSettings& s,
                      std::array<Stereo, chunkSize>& output, DistortionLevels& levels) noexcept
        {
            configure (s);
            if (oversampling == nullptr)
            {
                for (int i = 0; i < count; ++i)
                    output[static_cast<size_t> (i)] = next ({ safe (inputs[preLeft][i]), safe (inputs[preRight][i]) },
                        { safe (inputs[postLeft][i]), safe (inputs[postRight][i]) },
                        safe (inputs[sub][i]), finiteSample (inputs[envelope][i]),
                        finiteSample (inputs[subEnvelope][i]), levels);
            }
            else
            {
                std::array<const float*, numInputs> pointers {};
                for (size_t i = 0; i < pointers.size(); ++i)
                {
                    for (int sample = 0; sample < count; ++sample)
                        sanitized[i][sample] = safe (inputs[i][sample]);
                    pointers[i] = sanitized[i].data();
                }
                const juce::dsp::AudioBlock<const float> source (pointers.data(), pointers.size(),
                                                                static_cast<size_t> (count));
                auto block = oversampling->processSamplesUp (source);
                const auto l = block.getChannelPointer (preLeft), r = block.getChannelPointer (preRight);
                const auto pl = block.getChannelPointer (postLeft), pr = block.getChannelPointer (postRight);
                const auto sl = block.getChannelPointer (sub), env = block.getChannelPointer (envelope);
                const auto subEnv = block.getChannelPointer (subEnvelope);
                for (size_t i = 0; i < block.getNumSamples(); ++i)
                {
                    const auto sample = next ({ l[i], r[i] }, { pl[i], pr[i] }, sl[i], env[i], subEnv[i], levels);
                    l[i] = sample.left;
                    r[i] = sample.right;
                }
                juce::dsp::AudioBlock<float> destination (downPointers.data(), downPointers.size(),
                                                         static_cast<size_t> (count));
                oversampling->processSamplesDown (destination);
                for (int i = 0; i < count; ++i)
                    output[static_cast<size_t> (i)] = { downLeft[i], downRight[i] };
            }

            if (! delay.empty())
                for (int i = 0; i < count; ++i)
                {
                    std::swap (output[static_cast<size_t> (i)], delay[delayIndex]);
                    if (++delayIndex == delay.size())
                        delayIndex = 0;
                }
            levels.compensationDb = match.decibels();
        }

    private:
        void configure (const DistortionSettings& s) noexcept
        {
            const auto hz = ThreeBandCrossover::orderedFrequencies (nativeRate, s.lowHz, s.highHz);
            target (low, hz[0], fresh);
            target (high, hz[1], fresh);
            const auto protectionCutoff = s.subMode == SubProtectionMode::off ? 100.0f : s.subHz;
            target (protectionHz, std::min (protectionCutoff, static_cast<float> (nativeRate * 0.45)), fresh);
            target (preAmount, s.preEnvelope ? 1.0f : 0.0f, fresh);
            target (protectedSub, s.subMode == SubProtectionMode::off ? 0.0f : 1.0f, fresh);
            const auto cut = s.subMode == SubProtectionMode::rebuild ? 1.0f
                           : s.subMode == SubProtectionMode::protect ? s.overlap : 0.0f;
            target (attenuation, cut, fresh);
            target (subGain, gain (s.subLevel), fresh);
            target (subPresence, s.subPresence, fresh);
            target (saturation, s.subSaturation, fresh);
            target (trim, gain (s.trim), fresh);
            const auto solo = std::any_of (s.bands.begin(), s.bands.end(), [] (auto& band) { return band.solo; });
            target (monitorSub, solo ? 0.0f : 1.0f, fresh);
            for (size_t i = 0; i < bands.size(); ++i)
                bands[i].configure (s.bands[i], solo, fresh);
            global.configure (s.global, fresh);
            for (size_t i = 0; i < preEq.size(); ++i)
                preEq[i].configure (s.pre[i], fresh);
            for (size_t i = 0; i < postEq.size(); ++i)
                postEq[i].configure (s.post[i], fresh);
            match.configure (s, fresh);
            fresh = false;
        }

        void updateCrossovers() noexcept
        {
            if (control-- != 0)
                return;
            constexpr int interval = 16;
            control = interval - 1;
            const std::array<float, 3> hz { low.skip (interval), high.skip (interval), protectionHz.skip (interval) };
            if (hz[0] != lastHz[0] || hz[1] != lastHz[1])
            {
                crossover.updateParameters (hz[0], hz[1]);
                alignLow.setCutoffFrequency (hz[0]);
                alignHigh.setCutoffFrequency (hz[1]);
                bridgeLow.setCutoffFrequency (hz[0]);
                bridgeHigh.setCutoffFrequency (hz[1]);
            }
            if (hz[2] != lastHz[2])
            {
                mainProtection.setCutoffFrequency (hz[2]);
                cleanProtection.setCutoffFrequency (hz[2]);
            }
            lastHz = hz;
        }

        Stereo next (Stereo raw, Stereo post, float sub, float envelope, float subEnvelope,
                     DistortionLevels& levels) noexcept
        {
            updateCrossovers();
            envelope = std::clamp (envelope, 0.0f, 1.0f);
            const auto placement = preAmount.getNextValue(), protect = protectedSub.getNextValue();
            const auto overlap = attenuation.getNextValue(), monitor = monitorSub.getNextValue();
            const auto subLevel = subGain.getNextValue(), sat = saturation.getNextValue();
            const auto subWeight = 1.0f - protect;
            // A shared VCA can enclose both sources in Off mode. Factoring each
            // envelope against the VCA keeps both original amplitude contours.
            const auto vca = std::max (envelope, std::clamp (subEnvelope, 0.0f, 1.0f)
                                                 * subPresence.getNextValue() * subWeight);
            const auto after = blend (1.0f, vca, placement);
            const auto divisor = std::max (0.008f, after);
            const auto before = envelope / divisor;
            const auto subInBands = sub * subWeight;
            const auto subDrive = subInBands / divisor;
            const Stereo bridge { post.left - raw.left * envelope, post.right - raw.right * envelope };
            const auto postWeight = 1.0f - placement;
            auto main = placement == 0.0f
                ? Stereo { safe (post.left + subDrive), safe (post.right + subDrive) }
                : Stereo { safe (raw.left * before + bridge.left * postWeight + subDrive),
                           safe (raw.right * before + bridge.right * postWeight + subDrive) };
            for (auto& filter : preEq)
                main = filter.next (main);

            const auto l = crossover.splitSample (0, main.left);
            const auto r = crossover.splitSample (1, main.right);
            main = {};
            for (size_t i = 0; i < bands.size(); ++i)
            {
                const auto band = bands[i].next ({ l[i], r[i] });
                levels.band[i] = std::max ({ levels.band[i], std::abs (band.left), std::abs (band.right) });
                main.left += band.left;
                main.right += band.right;
            }
            main = global.next ({ safe (main.left), safe (main.right) });
            const auto handoff = 1.0f - after / divisor;
            if (placement != 0.0f)
            {
                const auto bridgeLeft = (subInBands + raw.left * envelope) * handoff
                                        + bridge.left * (1.0f - after * postWeight);
                const auto bridgeRight = (subInBands + raw.right * envelope) * handoff
                                         + bridge.right * (1.0f - after * postWeight);
                main.left = main.left * after + bridgeHigh.processSample (0, bridgeLow.processSample (0, bridgeLeft));
                main.right = main.right * after + bridgeHigh.processSample (1, bridgeLow.processSample (1, bridgeRight));
            }
            for (auto& filter : postEq)
                main = filter.next (main);

            const Stereo dry { post.left + subInBands, post.right + subInBands };
            const auto compensation = match.next (dry, main, envelope);

            auto clean = safe (sub * protect * subLevel * monitor);
            if (protect * sat > 0.0f)
                clean = blend (clean, Waveshapers::tanhShape (clean * (1.0f + 3.0f * sat)),
                               protect * sat);
            clean = alignHigh.processSample (0, alignLow.processSample (0, clean));
            float cleanLow = 0.0f, cleanHigh = 0.0f;
            cleanProtection.processSample (0, clean, cleanLow, cleanHigh);
            const auto foundation = cleanLow;

            float leftLow = 0.0f, leftHigh = 0.0f, rightLow = 0.0f, rightHigh = 0.0f;
            mainProtection.processSample (0, safe (main.left), leftLow, leftHigh);
            mainProtection.processSample (1, safe (main.right), rightLow, rightHigh);
            const auto volume = trim.getNextValue();
            return { safe (((leftHigh + leftLow * (1.0f - overlap)) * compensation + foundation) * volume),
                     safe (((rightHigh + rightLow * (1.0f - overlap)) * compensation + foundation) * volume) };
        }

        const double rate, nativeRate;
        std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
        Inputs sanitized {};
        Samples downLeft {}, downRight {};
        std::array<float*, 2> downPointers { downLeft.data(), downRight.data() };
        std::vector<Stereo> delay;
        size_t delayIndex = 0;
        int control = 0;
        bool fresh = true;
        std::array<float, 3> lastHz {};
        ThreeBandCrossover crossover;
        LinkwitzRiley alignLow, alignHigh, mainProtection, cleanProtection, bridgeLow, bridgeHigh;
        std::array<Band, 3> bands;
        std::array<Tone, 5> preEq;
        std::array<Tone, 3> postEq;
        Stage global;
        GainMatch match;
        Ramp low, high, protectionHz, preAmount, protectedSub, attenuation, subGain, saturation, trim, monitorSub, subPresence;
    };

    DistortionEngine::DistortionEngine() = default;
    DistortionEngine::~DistortionEngine() = default;

    void DistortionEngine::prepare (double sampleRate)
    {
        rate = sampleRate;
        latencySamples = 0;
        for (size_t i = 0; i < lanes.size(); ++i)
        {
            lanes[i] = std::make_unique<Lane> (static_cast<int> (i), rate);
            latencySamples = std::max (latencySamples, lanes[i]->latency());
        }
        for (auto& lane : lanes)
            lane->setLatency (latencySamples);
        dryDelay.resize (static_cast<size_t> (latencySamples));
        wet.reset (rate, 0.020);
        laneBlend.reset (rate, 0.020);
        reset();
    }

    void DistortionEngine::reset() noexcept
    {
        for (auto& lane : lanes)
            lane->reset();
        std::fill (dryDelay.begin(), dryDelay.end(), std::array<float, 3> {});
        wet.setCurrentAndTargetValue (0.0f);
        active = pending = -1;
        dryIndex = 0;
        initial = true;
    }

    void DistortionEngine::process (const Inputs& inputs, const Samples& master, int count, float* left,
                                    float* right, const DistortionSettings& settings, DistortionLevels& levels) noexcept
    {
        const auto choice = std::clamp (settings.oversampling, 0, static_cast<int> (lanes.size()) - 1);
        if (initial && count > 0)
            for (auto& sample : dryDelay)
                sample[2] = master[0];
        target (wet, settings.bypass ? 0.0f : 1.0f, initial);
        initial = false;
        const auto run = wet.getTargetValue() != 0.0f || wet.getCurrentValue() != 0.0f;

        if (run)
        {
            if (active < 0)
            {
                active = choice;
                lanes[static_cast<size_t> (active)]->reset();
            }
            else if (pending < 0 && choice != active)
            {
                pending = choice;
                lanes[static_cast<size_t> (pending)]->reset();
                laneBlend.setCurrentAndTargetValue (0.0f);
                warmup = static_cast<int> (rate * 0.040);
            }

            lanes[static_cast<size_t> (active)]->process (inputs, count, settings, primary, levels);
            if (pending >= 0)
            {
                DistortionLevels ignored;
                lanes[static_cast<size_t> (pending)]->process (inputs, count, settings, secondary, ignored);
            }
        }
        else
        {
            active = pending = -1;
            levels.compensationDb = 0.0f;
        }

        for (int i = 0; i < count; ++i)
        {
            std::array<float, 3> dry { safe (inputs[postLeft][i] + inputs[sub][i]),
                                       safe (inputs[postRight][i] + inputs[sub][i]), master[i] };
            levels.input = std::max ({ levels.input, std::abs (dry[0]), std::abs (dry[1]) });
            if (! dryDelay.empty())
            {
                std::swap (dry, dryDelay[static_cast<size_t> (dryIndex)]);
                if (++dryIndex == latencySamples)
                    dryIndex = 0;
            }

            const auto mix = wet.getNextValue();
            auto out = Stereo { dry[0], dry[1] };
            if (run)
            {
                auto processed = primary[static_cast<size_t> (i)];
                if (pending >= 0)
                {
                    if (warmup > 0 && --warmup == 0)
                        laneBlend.setTargetValue (1.0f);
                    const auto t = laneBlend.getNextValue();
                    processed = { blend (processed.left, secondary[i].left, t),
                                  blend (processed.right, secondary[i].right, t) };
                }
                out = { blend (out.left, processed.left, mix), blend (out.right, processed.right, mix) };
            }
            if (right == nullptr)
                left[i] = ceiling (0.5f * (out.left + out.right) * dry[2]);
            else
            {
                left[i] = ceiling (out.left * dry[2]);
                right[i] = ceiling (out.right * dry[2]);
            }
        }

        if (pending >= 0 && laneBlend.getCurrentValue() == 1.0f)
        {
            active = pending;
            pending = -1;
        }
    }
}

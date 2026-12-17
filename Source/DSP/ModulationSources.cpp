#include "ModulationSources.h"

namespace reverseghast::mod
{
    namespace
    {
        constexpr const char* names[] { "LFO 1", "LFO 2", "LFO 3", "LFO 4",
            "Envelope 1", "Envelope 2", "Envelope 3", "Envelope 4", "Steps 1", "Steps 2",
            "Random 1", "Random 2", "Follower 1", "Follower 2", "Velocity", "Key tracking",
            "Mod wheel", "Channel pressure", "Poly pressure", "Pitch bend" };
        constexpr const char* ids[] { "lfo1", "lfo2", "lfo3", "lfo4", "env1", "env2", "env3", "env4",
            "seq1", "seq2", "random1", "random2", "follower1", "follower2", "velocity", "key", "wheel",
            "pressure", "polyPressure", "pitchBend" };

        double fraction (double x) noexcept { return x - std::floor (x); }

        float noise (std::int64_t cycle, std::uint32_t seed) noexcept
        {
            auto bits = static_cast<std::uint32_t> (cycle) * 0x9e3779b9u + seed;
            bits = (bits ^ (bits >> 16)) * 0x7feb352du;
            bits = (bits ^ (bits >> 15)) * 0x846ca68bu;
            bits ^= bits >> 16;
            return static_cast<float> (bits >> 8) * (1.0f / 16777216.0f);
        }

        float interpolated (float a, float b, float t) noexcept { return a + t * (b - a); }

        int positiveMod (std::int64_t x, int n) noexcept
        {
            const auto r = static_cast<int> (x % n);
            return r < 0 ? r + n : r;
        }

        float polished (float sample, float& previous, float coefficient) noexcept
        {
            previous += coefficient * (sample - previous);
            return previous;
        }
    }

    const char* sourceName (int index) noexcept { return names[index]; }
    const char* sourceId (int index) noexcept { return ids[index]; }

    int findSource (const juce::String& id)
    {
        for (int i = 0; i < sourceCount; ++i)
            if (id == ids[i])
                return i;
        return -1;
    }

    double beats (int division) noexcept
    {
        constexpr std::array<double, 5> extended { 0.125, 0.1875, 1.0 / 12, 6, 8.0 / 3 };
        if (division < static_cast<int> (dsp::MotionDivision::numDivisions))
            return dsp::getDivisionInBeats (static_cast<dsp::MotionDivision> (division));
        return extended[static_cast<size_t> (std::clamp (division - 13, 0, 4))];
    }

    Curve* Sources::curveFor (int index) noexcept
    {
        if (index >= 0 && index < envelopeFirst) return &lfos[index].curve;
        if (index >= envelopeFirst && index < stepFirst) return &envelopes[index - envelopeFirst].curve;
        return nullptr;
    }

    void SourceBank::reset (double sampleRate) noexcept
    {
        *this = {};
        rate = sampleRate;
    }

    double SourceBank::increment (Rate r) const noexcept
    {
        return std::min (0.25, (r.sync ? clock.bpm / (60 * beats (r.division)) : r.hz) / rate);
    }

    void SourceBank::begin (const Sources& s, const dsp::KickClock& next, bool changed) noexcept
    {
        if (hadClock && clockRunning)
            expectedPpq = ppq + ppqStep;
        const auto running = next.valid && next.playing;
        const auto wrapped = next.looping && expectedPpq >= next.loopEnd;
        if (running && (! clockRunning || wrapped || std::abs (next.ppq - expectedPpq) > std::max (0.0001, ppqStep * 2)))
            ++hostSerial;
        hadClock = false;
        clockRunning = running;
        clock = next;
        clock.bpm = dsp::StageTime::validTempo (next.bpm);
        ppqStep = clock.bpm / (60.0 * rate);
        for (int i = 0; i < 4; ++i) increments[i] = increment (s.lfos[i].rate);
        for (int i = 0; i < 2; ++i)
        {
            increments[i + 4] = increment (s.sequences[i].rate);
            increments[i + 6] = increment (s.randoms[i].rate);
        }
        if (! changed)
            return;

        for (int i = 0; i < 4; ++i)
        {
            const auto& l = s.lfos[i];
            slew[i] = l.smoothing > 0 ? dsp::coefficient (rate, l.smoothing) : 1;
            lfoState[i].bridgeFrom = lfoState[i].last;
            lfoState[i].amplitudeFrom = lfoState[i].amplitude;
            lfoState[i].bridge = 1;
            envState[i].bridgeFrom = envState[i].last;
            envState[i].bridge = 1;
        }
        for (int i = 0; i < 2; ++i)
        {
            const auto& f = s.followers[i];
            auto& state = followerState[i];
            if (state.tap != f.tap || state.mode != f.mode)
                state = {};
            state.tap = f.tap;
            state.mode = f.mode;
            state.attack = dsp::coefficient (rate, f.attack);
            state.release = dsp::coefficient (rate, f.release);
            state.gain = dsp::amplitude (f.gain);
            const auto high = std::min (static_cast<float> (rate * 0.45), std::max (20.0f, f.lowPass));
            state.hp = dsp::BiquadCoefficients::make (dsp::ToneFilter::highPass, rate,
                std::min (f.highPass, high * 0.95f), 0.707f);
            state.lp = dsp::BiquadCoefficients::make (dsp::ToneFilter::lowPass, rate, high, 0.707f);
            slew[randomFirst + i] = s.randoms[i].smoothing > 0 ? dsp::coefficient (rate, s.randoms[i].smoothing) : 1;
        }
        for (int i = 0; i < 6; ++i)
            slew[midiFirst + i] = s.midi[i].smoothing > 0 ? dsp::coefficient (rate, s.midi[i].smoothing) : 1;
    }

    void SourceBank::setClock (int offset) noexcept
    {

        if (! clockRunning)
            return;
        auto next = clock.ppq + offset * ppqStep;
        if (clock.looping && next >= clock.loopEnd)
        {
            const auto length = clock.loopEnd - clock.loopStart;
            next = clock.loopStart + std::fmod (next - clock.loopEnd, length);
            if (! hadClock || next < ppq - ppqStep * 0.5)
                ++hostSerial;
        }
        ppq = next;
        hadClock = true;
    }

    void SourceBank::midiEvent (const std::uint8_t* bytes, int size) noexcept
    {
        if (size != 3 && size != 2)
            return;
        const auto status = bytes[0] & 0xf0;
        if (bytes[1] >= 128 || (size == 3 && bytes[2] >= 128))
            return;
        const auto channelIndex = bytes[0] & 15;
        if (note < 0)
            selectedChannel = channelIndex;
        auto& ch = channels[channelIndex];
        if (size == 2 && status == 0xd0)
            ch.pressure = bytes[1] / 127.0f;
        if (size != 3)
            return;
        switch (status)
        {
            case 0x90:
                if (bytes[2] != 0)
                {
                    ch.poly[bytes[1]] = 0;
                    ++noteSerial;
                }
                break;
            case 0xa0: ch.poly[bytes[1]] = bytes[2] / 127.0f; break;
            case 0xb0:
                if (bytes[1] == 1) ch.wheel = bytes[2] / 127.0f;
                if (bytes[1] == 121) ch = {};
                break;
            case 0xe0:
            {
                const auto bend = (bytes[1] | (bytes[2] << 7)) - 8192;
                ch.bend = 0.5f + 0.5f * bend / (bend > 0 ? 8191.0f : 8192.0f);
                break;
            }
            default: break;
        }
    }

    void SourceBank::selectNote (int index, float velocityValue, int channel) noexcept
    {
        if (index < 0 && note >= 0) ++releaseSerial;
        note = index >= 0 ? index % 128 : -1;
        if (index >= 0 && channel >= 0) selectedChannel = channel;
        if (index >= 0)
        {
            noteVelocity = velocityValue;
            positions[midiFirst + key] = note / 127.0f; // Hold the last pitch through release.
        }
    }

    bool SourceBank::restart (int trigger, std::uint32_t& seen) const noexcept
    {
        const auto serial = trigger == mod::midi ? noteSerial : trigger == kick ? kickSerial : trigger == host ? hostSerial : 0;
        if (seen == serial)
            return false;
        seen = serial;
        return true;
    }

    double SourceBank::phaseTime (int trigger, Rate config, Cycle& state) const noexcept
    {
        if (trigger == host && clock.valid)
        {
            if (config.sync) return ppq / beats (config.division);
            // PPQ has no stable seconds conversion across tempo maps. The Hz clock
            // advances locally and is reset on locate, wrap and play.
        }
        return state.time;
    }

    void SourceBank::lfo (int i, const Lfo& c, const CurveTable& table) noexcept
    {
        auto& s = lfoState[i];
        if (restart (c.trigger, s.seen))
        {
            s.time = s.age = 0;
            s.bridgeFrom = s.last;
            s.amplitudeFrom = s.amplitude;
            s.bridge = 1;
        }
        const auto age = s.age;
        const auto holdPhase = c.trigger == host && clock.valid && ! clockRunning;
        const auto ready = age >= c.delay * 0.001;
        auto time = phaseTime (c.trigger, c.rate, s);
        if (c.oneShot) time = std::min (s.time, 1.0);
        const auto cycle = static_cast<std::int64_t> (std::floor (time + c.phase));
        const auto p = static_cast<float> (fraction (time + c.phase));
        const auto split = (1 + c.skew) * 0.5f;
        const auto x = p < split ? 0.5f * p / split : 0.5f + 0.5f * (p - split) / (1 - split);
        float sample = 0;
        switch (c.waveform)
        {
            case sine: sample = 0.5f + 0.5f * dsp::finiteSample (std::sin (x * juce::MathConstants<float>::twoPi)); break;
            case triangle: sample = 1 - 2 * std::abs (x - 0.5f); break;
            case sawUp: sample = x; break;
            case sawDown: sample = 1 - x; break;
            case square: sample = x < 0.5f ? 1.0f : 0.0f; break;
            case pulse: sample = x < c.width ? 1.0f : 0.0f; break;
            case exponential: sample = x * x * x; break;
            case randomWave: sample = interpolated (noise (cycle, i), noise (cycle + 1, i), bend (x, 0)); break;
            case holdWave: sample = noise (cycle, i); break;
            case custom: sample = table.evaluate (x); break;
        }
        if (c.bipolar) sample = 2 * sample - 1;
        const auto fade = c.fade > 0 ? std::clamp ((age - c.delay * 0.001) / (0.001 * c.fade), 0.0, 1.0) : 1.0;
        const auto gain = ready && (c.trigger != mod::midi || s.seen != 0) && (c.trigger != kick || s.seen != 0)
                       && (! c.oneShot || s.time < 1.0) ? c.depth * static_cast<float> (fade) : 0;
        const auto smoothed = polished (sample * gain, s.smooth, slew[i]);
        s.last = value[i] = interpolated (smoothed, s.bridgeFrom, s.bridge);
        s.amplitude = interpolated (polished (gain, s.amplitudeSmooth, slew[i]), s.amplitudeFrom, s.bridge);
        s.bridge = std::max (0.0f, s.bridge - static_cast<float> (1 / (0.003 * rate)));
        if (! holdPhase)
        {
            s.age = std::min (age + 1 / rate, 60.0);
            if (ready && (! c.oneShot || s.time < 1))
            {
                s.time += increments[i];
                if (c.oneShot && s.time >= 1)
                {
                    s.bridge = 1;
                    s.bridgeFrom = s.last;
                    s.amplitudeFrom = s.amplitude;
                }
            }
        }
        positions[i] = c.oneShot && s.time >= 1 ? 1.0f : p;
    }

    void SourceBank::envelope (int i, const Envelope& c, const CurveTable& table) noexcept
    {
        auto& s = envState[i];
        const auto out = envelopeFirst + i;
        constexpr int delay = 0, attack = 1, holdStage = 2, decay = 3, sustain = 4, release = 5, curve = 6;
        const auto enter = [&] (int stage)
        {
            s.start = s.value;
            s.elapsed = 0;
            s.stage = stage;
        };
        const auto wasEdited = s.mode != c.mode;
        const auto triggered = restart (c.trigger, s.seen);
        if (triggered || (wasEdited && (c.trigger == free || s.stage >= 0)))
        {
            s.bridgeFrom = s.last;
            s.bridge = 1;
            enter (delay);
        }
        s.mode = c.mode;
        if (s.released != releaseSerial)
        {
            if (c.trigger == mod::midi && ! c.oneShot && s.stage >= 0 && s.stage != release && ! triggered)
                enter (release);
            s.released = releaseSerial;
        }
        if (s.stage < 0)
        {
            value[out] = positions[out] = 0;
            return;
        }

        const auto duration = [&] (float ms, int div)
        {
            return c.sync ? (div > 0 ? 60.0 * beats (div - 1) / clock.bpm : 0.0) : ms * 0.001;
        };
        const auto finishStage = [&] (int stage, int next)
        {
            const auto loopFirst = std::min (c.loopFirst, c.loopLast);
            const auto loopLast = std::max (c.loopFirst, c.loopLast);
            enter (c.loop && c.mode != breakpoint && stage == loopLast ? loopFirst : next);
        };

        // Resolve zero-length stages without adding silent samples. A zero-length
        // loop may complete at most one bounded set of transitions per sample.
        for (int guard = 0; guard < 6; ++guard)
        {
            double length = 0;
            float target = 0;
            int next = -1;
            switch (s.stage)
            {
                case delay: length = duration (c.delay, c.delayDiv); target = 0; next = c.mode == breakpoint ? curve : attack; break;
                case attack: length = duration (c.attack, c.attackDiv); target = 1; next = c.mode == adsr ? decay : holdStage; break;
                case holdStage: length = duration (c.holdTime, c.holdDiv); target = 1; next = decay; break;
                case decay: length = duration (c.decay, c.decayDiv); target = c.sustain;
                            next = (c.oneShot || c.trigger != mod::midi) ? release : sustain; break;
                case release: length = duration (c.release, c.releaseDiv); break;
                case curve: length = std::max (0.001, duration (c.duration, c.durationDiv)); next = release; break;
                case sustain: s.value = c.sustain; positions[out] = 0.8f; break;
                default: s.value = 0; positions[out] = 0; break;
            }
            if (s.stage < 0 || s.stage == sustain)
                break;
            if (s.stage == release) length = std::max (0.002, length);
            const auto p = length > 0 ? static_cast<float> (s.elapsed) : 1.0f;
            if (s.stage == curve)
            {
                const auto loopEnd = std::max (c.loopStart + 0.01f, c.loopEnd);
                auto x = std::min (p, 1.0f);
                if (c.loop && p >= loopEnd)
                {
                    s.bridgeFrom = s.last;
                    s.bridge = 1;
                    s.elapsed = c.loopStart;
                    x = c.loopStart;
                }
                s.value = table.evaluate (x);
                positions[out] = x;
                if (x >= 1) { enter (release); continue; }
            }
            else
            {
                if (p >= 1 - 1.0e-7f)
                {
                    s.value = target;
                    finishStage (s.stage, next);
                    continue;
                }
                const auto tension = s.stage == release ? c.releaseTension : s.stage == decay ? c.decayTension : c.tension;
                s.value = interpolated (s.start, target, bend (p, tension));
                positions[out] = (s.stage + p) / 6;
            }
            s.elapsed += 1 / (rate * length);
            break;
        }
        s.last = value[out] = interpolated (s.value, s.bridgeFrom, s.bridge);
        s.bridge = std::max (0.0f, s.bridge - static_cast<float> (1 / (0.003 * rate)));
    }

    void SourceBank::sequence (int i, const Sequence& c) noexcept
    {
        auto& s = stepState[i];
        if (restart (c.trigger, s.seen)) s.time = 0;
        const auto time = phaseTime (c.trigger, c.rate, s) + c.phase * c.count;
        const auto pair = std::floor (time * 0.5);
        const auto pairPhase = time - 2 * pair;
        const auto firstLength = 1.0 + c.swing;
        const auto first = pairPhase < firstLength;
        const auto step = static_cast<std::int64_t> (2 * pair) + (first ? 0 : 1);
        const auto progress = static_cast<float> (first ? pairPhase / firstLength
                                                       : (pairPhase - firstLength) / (2 - firstLength));
        const auto slot = [&] (std::int64_t tick)
        {
            switch (c.order)
            {
                case reverse: return c.count - 1 - positiveMod (tick, c.count);
                case pingPong:
                {
                    const auto period = 2 * c.count - 2;
                    const auto n = positiveMod (tick, period);
                    return n < c.count ? n : period - n;
                }
                case randomOrder: return static_cast<int> (noise (tick, c.seed) * c.count);
                default: return positiveMod (tick, c.count);
            }
        };
        const auto sample = [&] (std::int64_t tick, int index)
        {
            const auto& cell = c.pattern[index];
            return noise (tick, static_cast<std::uint32_t> (c.seed) ^ 0xab038bc1u) < cell.probability ? cell.value : 0.0f;
        };
        const auto index = slot (step);
        const auto current = sample (step, index);
        const auto previous = c.gate < 1 ? 0.0f : sample (step - 1, slot (step - 1));
        const auto v = c.glide > 0 && progress < c.glide
                     ? interpolated (previous, current, progress / c.glide) : current;
        value[stepFirst + i] = (progress < c.gate ? v : 0.0f) * c.depth;
        positions[stepFirst + i] = (index + progress) / c.count;
        if (!(c.trigger == host && clock.valid && ! clockRunning)) s.time += increments[4 + i];
    }

    void SourceBank::random (int i, const Random& c) noexcept
    {
        auto& s = randomState[i];
        if (restart (c.retrigger ? mod::midi : free, s.seen) || s.seed != c.seed)
        {
            s.time = 0;
            s.seed = c.seed;
        }
        const auto cycle = static_cast<std::int64_t> (s.time);
        const auto p = static_cast<float> (fraction (s.time));
        const auto a = noise (cycle, c.seed);
        const auto b = noise (cycle + 1, c.seed);
        auto x = a;
        if (c.mode == smooth) x = interpolated (a, b, p * p * (3 - 2 * p));
        if (c.mode == walk)
        {
            // Bounded random walk with finite memory. Each tick adds one draw
            // and drops the oldest, so steps are bounded to 1/8 of the range.
            float sum = 0;
            for (int n = 1; n < 8; ++n) sum += noise (cycle - n, c.seed);
            x = (sum + interpolated (noise (cycle - 8, c.seed), a, p)) * 0.125f;
        }
        const auto range = std::minmax (c.min, c.max);
        value[randomFirst + i] = polished (interpolated (range.first, range.second, x), s.smooth, slew[randomFirst + i]);
        positions[randomFirst + i] = p;
        s.time += increments[6 + i];
    }

    void SourceBank::follower (int i, const Follower& c, const Taps& input) noexcept
    {
        auto& s = followerState[i];
        const auto& tap = input[c.tap];
        followerAvailable[i] = tap.available;
        if (! tap.available)
        {
            s.level = 0;
            s.hpState = s.lpState = {};
            value[followerFirst + i] = positions[followerFirst + i] = 0;
            return;
        }
        std::array<float, 2> x { tap.stereo.left, tap.stereo.right };
        for (int ch = 0; ch < 2; ++ch)
        {
            x[ch] = bounded (x[ch], -32, 32) * s.gain;
            if (c.filtered)
                x[ch] = s.lpState[ch].next (s.hpState[ch].next (x[ch], s.hp), s.lp);
        }
        const auto detector = c.mode == 0 ? std::max (std::abs (x[0]), std::abs (x[1]))
                                         : 0.5f * (x[0] * x[0] + x[1] * x[1]);
        const auto level = polished (detector, s.level, detector > s.level ? s.attack : s.release);
        const auto norm = bounded ((c.mode == 0 ? level : std::sqrt (std::max (0.0f, level)))
                                    * c.sensitivity / c.normalization, 0, 1);
        positions[followerFirst + i] = norm;
        value[followerFirst + i] = c.invert ? 1 - norm : norm;
    }

    void SourceBank::midi (int i, const Midi& c) noexcept
    {
        const auto& ch = channels[selectedChannel];
        const std::array values { noteVelocity, positions[midiFirst + key], ch.wheel, ch.pressure,
                                  note >= 0 ? ch.poly[note] : 0.0f, ch.bend };
        const auto mapped = bounded ((values[i] - c.min) / std::max (0.001f, c.max - c.min), 0, 1);
        const auto scaled = std::clamp ((c.invert ? 1 - mapped : mapped) * c.scale, 0.0f, 1.0f);
        auto& out = value[midiFirst + i];
        out += slew[midiFirst + i] * ((i == bendWheel ? 2 * scaled - 1 : scaled) - out);
    }

    bool SourceBank::available (int i) const noexcept
    {
        return i < followerFirst || i >= midiFirst || followerAvailable[i - followerFirst];
    }

    float SourceBank::unipolarValue (int i, const Sources& config) const noexcept
    {
        if (! bipolar (i, config)) return value[i];
        return 0.5f * (value[i] + (i < envelopeFirst ? lfoState[i].amplitude : 1.0f));
    }

    float SourceBank::bipolarValue (int i, const Sources& config) const noexcept
    {
        if (bipolar (i, config)) return value[i];
        return 2 * value[i] - (i < envelopeFirst ? lfoState[i].amplitude : 1.0f);
    }

    void SourceBank::primeMidiNote (const std::uint8_t* bytes, const Sources& config) noexcept
    {
        const auto savedNote = note;
        const auto savedChannel = selectedChannel;
        const auto savedVelocity = noteVelocity;
        const auto savedKey = positions[midiFirst + key];
        note = bytes[1];
        selectedChannel = bytes[0] & 15;
        noteVelocity = bytes[2] / 127.0f;
        positions[midiFirst + key] = note / 127.0f;
        for (int i = 0; i < 6; ++i)
            if (slew[midiFirst + i] == 1) midi (i, config.midi[i]);
        note = savedNote;
        selectedChannel = savedChannel;
        noteVelocity = savedVelocity;
        positions[midiFirst + key] = savedKey;
    }

    bool SourceBank::bipolar (int i, const Sources& s) const noexcept
    {
        return (i < envelopeFirst && s.lfos[i].bipolar)
            || (i >= stepFirst && i < followerFirst) || i == midiFirst + bendWheel;
    }

    void SourceBank::tick (int i, const Sources& c, const Tables& tables, const Taps& input) noexcept
    {
        if (i < envelopeFirst) lfo (i, c.lfos[i], tables[i]);
        else if (i < stepFirst) envelope (i - envelopeFirst, c.envelopes[i - envelopeFirst], tables[i]);
        else if (i < randomFirst) sequence (i - stepFirst, c.sequences[i - stepFirst]);
        else if (i < followerFirst) random (i - randomFirst, c.randoms[i - randomFirst]);
        else if (i < midiFirst) follower (i - followerFirst, c.followers[i - followerFirst], input);
        else midi (i - midiFirst, c.midi[i - midiFirst]);
    }
}

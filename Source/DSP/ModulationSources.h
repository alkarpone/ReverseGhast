#pragma once

#include "ModulationCurve.h"
#include "KickTiming.h"
#include <cstdint>

namespace reverseghast::mod
{
    constexpr int lfoFirst = 0, envelopeFirst = 4, stepFirst = 8, randomFirst = 10, followerFirst = 12, midiFirst = 14;
    constexpr int sourceCount = 20;
    constexpr int maxSteps = 32;
    enum class Tap { oscillator, sub, distorted, processed, external, preview, count };
    enum Trigger { free, midi, kick, host };
    enum Waveform { sine, triangle, sawUp, sawDown, square, pulse, exponential, randomWave, holdWave, custom };
    enum EnvelopeType { adsr, stages, breakpoint };
    enum SequenceOrder { forward, reverse, pingPong, randomOrder };
    enum RandomType { hold, smooth, walk };
    enum MidiSource { velocity, key, wheel, pressure, polyPressure, bendWheel };
    constexpr auto divisions = "1/1|1/2 dotted|1/2|1/2 triplet|1/4 dotted|1/4|1/4 triplet|1/8 dotted|1/8|1/8 triplet|1/16 dotted|1/16|1/16 triplet|1/32|1/32 dotted|1/32 triplet|1/1 dotted|1/1 triplet";
    constexpr auto triggers = "Free|MIDI|Kick|Host";
    constexpr auto taps = "Main oscillator|Clean sub|Distorted bass|Processed bass|External sidechain|Kick preview";

    const char* sourceName (int index) noexcept;
    const char* sourceId (int index) noexcept;
    int findSource (const juce::String&);
    double beats (int division) noexcept;

    struct Rate
    {
        float hz = 1;
        bool sync = false;
        int division = 5;

        template <class V> void fields (V& v)
        {
            v ("rate", "Rate (Hz)", hz, 0.01f, 100.0f);
            v ("sync", "Tempo sync", sync);
            v ("division", "Division", division, divisions);
        }
    };

    struct Lfo
    {
        Rate rate;
        int waveform = sine, trigger = free;
        bool oneShot = false, bipolar = true;
        float depth = 1, phase = 0, delay = 0, fade = 0, smoothing = 0, skew = 0, width = 0.5f;
        Curve curve;

        template <class V> void fields (V& v)
        {
            rate.fields (v);
            v ("wave", "Waveform", waveform, "Sine|Triangle|Saw up|Saw down|Square|Pulse|Exponential|Random|Sample and hold|Custom");
            v ("trigger", "Retrigger", trigger, triggers);
            v ("oneShot", "One-shot", oneShot);
            v ("bipolar", "Bipolar source", bipolar);
            v ("depth", "Depth", depth, 0.0f, 1.0f);
            v ("phase", "Phase (turns)", phase, 0.0f, 1.0f);
            v ("delay", "Delay (ms)", delay, 0.0f, 10000.0f);
            v ("fade", "Fade (ms)", fade, 0.0f, 10000.0f);
            v ("smoothing", "Smooth (ms)", smoothing, 0.0f, 500.0f);
            v ("skew", "Skew", skew, -0.95f, 0.95f);
            v ("width", "Pulse width", width, 0.01f, 0.99f);
        }
    };

    struct Envelope
    {
        int mode = adsr, trigger = midi;
        bool sync = false, oneShot = false, loop = false;
        float delay = 0, attack = 40, holdTime = 0, decay = 180, sustain = 0.5f, release = 120;
        float duration = 500, tension = 0, decayTension = 0, releaseTension = 0;
        int delayDiv = 0, attackDiv = 12, holdDiv = 0, decayDiv = 8, releaseDiv = 8, durationDiv = 6;
        int loopFirst = 1, loopLast = 3;
        float loopStart = 0, loopEnd = 1;
        Curve curve;

        template <class V> void fields (V& v)
        {
            constexpr auto times = "Off|1/1|1/2 dotted|1/2|1/2 triplet|1/4 dotted|1/4|1/4 triplet|1/8 dotted|1/8|1/8 triplet|1/16 dotted|1/16|1/16 triplet|1/32|1/32 dotted|1/32 triplet|1/1 dotted|1/1 triplet";
            v ("mode", "Mode", mode, "ADSR|Multi-stage|Breakpoint");
            v ("trigger", "Retrigger", trigger, triggers);
            v ("oneShot", "One-shot", oneShot);
            v ("loop", "Loop section", loop);
            v ("sync", "Tempo sync", sync);
            v ("delay", "Delay (ms)", delay, 0.0f, 10000.0f);
            v ("delayDiv", "Delay division", delayDiv, times);
            v ("attack", "Attack (ms)", attack, 0.0f, 10000.0f);
            v ("attackDiv", "Attack division", attackDiv, times);
            v ("hold", "Hold (ms)", holdTime, 0.0f, 10000.0f);
            v ("holdDiv", "Hold division", holdDiv, times);
            v ("decay", "Decay (ms)", decay, 0.0f, 10000.0f);
            v ("decayDiv", "Decay division", decayDiv, times);
            v ("sustain", "Sustain", sustain, 0.0f, 1.0f);
            v ("release", "Release (ms)", release, 0.0f, 10000.0f);
            v ("releaseDiv", "Release division", releaseDiv, times);
            v ("duration", "Curve duration (ms)", duration, 1.0f, 20000.0f);
            v ("durationDiv", "Curve division", durationDiv, times);
            v ("tension", "Attack tension", tension, -1.0f, 1.0f);
            v ("decayTension", "Decay tension", decayTension, -1.0f, 1.0f);
            v ("releaseTension", "Release tension", releaseTension, -1.0f, 1.0f);
            v ("loopFirst", "First stage", loopFirst, "Delay|Attack|Hold|Decay");
            v ("loopLast", "Last stage", loopLast, "Delay|Attack|Hold|Decay");
            v ("loopStart", "Curve loop start", loopStart, 0.0f, 0.99f);
            v ("loopEnd", "Curve loop end", loopEnd, 0.01f, 1.0f);
        }
    };

    struct Step
    {
        float value = 0, probability = 1;
    };

    struct Sequence
    {
        Rate rate { 4, true, 11 };
        int count = 8, order = forward, trigger = free, seed = 1347;
        float gate = 1, glide = 0, swing = 0, depth = 1, phase = 0;
        std::array<Step, maxSteps> pattern {};

        template <class V> void fields (V& v)
        {
            rate.fields (v);
            v ("count", "Steps", count, 2, maxSteps);
            v ("order", "Direction", order, "Forward|Reverse|Ping-pong|Random");
            v ("trigger", "Retrigger", trigger, triggers);
            v ("seed", "Seed", seed, 0, 2147483647);
            v ("gate", "Gate length", gate, 0.0f, 1.0f);
            v ("glide", "Glide", glide, 0.0f, 1.0f);
            v ("swing", "Swing", swing, 0.0f, 0.49f);
            v ("depth", "Depth", depth, 0.0f, 1.0f);
            v ("phase", "Pattern phase", phase, 0.0f, 1.0f);
        }
    };

    struct Random
    {
        Rate rate { 2, false, 5 };
        int mode = hold, seed = 5321;
        bool retrigger = false;
        float min = -1, max = 1, smoothing = 0;

        template <class V> void fields (V& v)
        {
            rate.fields (v);
            v ("mode", "Mode", mode, "Sample and hold|Smooth random|Random walk");
            v ("seed", "Seed", seed, 0, 2147483647);
            v ("midi", "MIDI retrigger", retrigger);
            v ("min", "Minimum", min, -1.0f, 1.0f);
            v ("max", "Maximum", max, -1.0f, 1.0f);
            v ("smoothing", "Smooth (ms)", smoothing, 0.0f, 1000.0f);
        }
    };

    struct Follower
    {
        int tap = static_cast<int> (Tap::external), mode = 0;
        float gain = 0, attack = 5, release = 100, sensitivity = 1, normalization = 1;
        float highPass = 30, lowPass = 180;
        bool filtered = false, invert = false;

        template <class V> void fields (V& v)
        {
            v ("tap", "Signal", tap, taps);
            v ("mode", "Detector", mode, "Peak|RMS");
            v ("gain", "Input gain (dB)", gain, -36.0f, 36.0f);
            v ("attack", "Attack (ms)", attack, 0.1f, 2000.0f);
            v ("release", "Release (ms)", release, 0.1f, 3000.0f);
            v ("sensitivity", "Sensitivity", sensitivity, 0.0f, 8.0f);
            v ("normalization", "Level for full output", normalization, 0.001f, 4.0f);
            v ("filtered", "Band limit", filtered);
            v ("highPass", "High-pass (Hz)", highPass, 10.0f, 16000.0f);
            v ("lowPass", "Low-pass (Hz)", lowPass, 20.0f, 20000.0f);
            v ("invert", "Invert", invert);
        }
    };

    struct Midi
    {
        float min = 0, max = 1, scale = 1, smoothing = 0;
        bool invert = false;

        template <class V> void fields (V& v)
        {
            v ("min", "Input minimum", min, 0.0f, 1.0f);
            v ("max", "Input maximum", max, 0.0f, 1.0f);
            v ("scale", "Scale", scale, 0.0f, 2.0f);
            v ("smoothing", "Smooth (ms)", smoothing, 0.0f, 1000.0f);
            v ("invert", "Invert", invert);
        }
    };

    struct Sources
    {
        std::array<Lfo, 4> lfos;
        std::array<Envelope, 4> envelopes;
        std::array<Sequence, 2> sequences;
        std::array<Random, 2> randoms;
        std::array<Follower, 2> followers;
        std::array<Midi, 6> midi;

        template <class V> void visit (int index, V&& v)
        {
            if (index < envelopeFirst) v (lfos[index]);
            else if (index < stepFirst) v (envelopes[index - envelopeFirst]);
            else if (index < randomFirst) v (sequences[index - stepFirst]);
            else if (index < followerFirst) v (randoms[index - randomFirst]);
            else if (index < midiFirst) v (followers[index - followerFirst]);
            else v (midi[index - midiFirst]);
        }

        Curve* curveFor (int index) noexcept;
    };

    struct TapFrame
    {
        dsp::Stereo stereo;
        bool available = false;
    };

    // Fixed source runtime. Settings and tables are supplied by the pinned route snapshot.
    class SourceBank
    {
    public:
        using Tables = std::array<CurveTable, 8>;
        using Taps = std::array<TapFrame, static_cast<int> (Tap::count)>;

        void reset (double sampleRate) noexcept;
        void begin (const Sources&, const dsp::KickClock&, bool snapshotChanged) noexcept;
        void midiEvent (const std::uint8_t*, int) noexcept;
        void primeMidiNote (const std::uint8_t*, const Sources&) noexcept;
        bool available (int i) const noexcept;
        float unipolarValue (int i, const Sources&) const noexcept;
        float bipolarValue (int i, const Sources&) const noexcept;
        void selectNote (int index, float noteVelocity, int channel) noexcept;
        void kickEvent() noexcept { ++kickSerial; }
        void setClock (int blockOffset) noexcept;
        void tick (int source, const Sources&, const Tables&, const Taps&) noexcept;
        float output (int i) const noexcept { return value[i]; }
        float position (int i) const noexcept { return positions[i]; }
        bool bipolar (int i, const Sources&) const noexcept;

    private:
        struct Cycle
        {
            double time = 0, age = 0;
            float last = 0, smooth = 0, bridge = 0, bridgeFrom = 0;
            float amplitude = 0, amplitudeSmooth = 0, amplitudeFrom = 0;
            std::uint32_t seen = 0;
            int seed = -1;
        };

        struct EnvState
        {
            double elapsed = 0;
            float value = 0, start = 0, last = 0, bridge = 0, bridgeFrom = 0;
            std::uint32_t seen = 0, released = 0;
            int stage = -1, mode = -1;
        };

        struct FollowerState
        {
            std::array<dsp::BiquadHistory, 2> hpState, lpState;
            dsp::BiquadCoefficients hp, lp;
            float level = 0, attack = 0, release = 0, gain = 1;
            int tap = -1, mode = -1;
        };

        struct Channel
        {
            std::array<float, 128> poly {};
            float wheel = 0, pressure = 0, bend = 0.5f;
        };

        double increment (Rate) const noexcept;
        bool restart (int trigger, std::uint32_t& seen) const noexcept;
        double phaseTime (int trigger, Rate, Cycle&) const noexcept;
        void lfo (int, const Lfo&, const CurveTable&) noexcept;
        void envelope (int, const Envelope&, const CurveTable&) noexcept;
        void sequence (int, const Sequence&) noexcept;
        void random (int, const Random&) noexcept;
        void follower (int, const Follower&, const Taps&) noexcept;
        void midi (int, const Midi&) noexcept;

        double rate = 48000, ppq = 0, ppqStep = 0, expectedPpq = 0;
        dsp::KickClock clock;
        std::array<bool, 2> followerAvailable {};
        bool clockRunning = false, hadClock = false;
        float noteVelocity = 0;
        int note = -1, selectedChannel = 0;
        std::uint32_t noteSerial = 0, releaseSerial = 0, kickSerial = 0, hostSerial = 0;
        std::array<Channel, 16> channels;
        std::array<Cycle, 4> lfoState;
        std::array<EnvState, 4> envState;
        std::array<Cycle, 2> stepState, randomState;
        std::array<FollowerState, 2> followerState;
        std::array<double, 8> increments {};
        std::array<float, sourceCount> value {}, positions {}, slew {};
    };
}

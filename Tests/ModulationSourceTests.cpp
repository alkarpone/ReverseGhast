#include "DSP/ModulationSources.h"
#include <memory>
#include <stdexcept>

namespace
{
    using namespace reverseghast::mod;
    void check (bool ok, const char* text) { if (! ok) throw std::runtime_error (text); }
    bool near (float a, float b, float e = 0.001f) { return std::abs (a - b) <= e; }

    struct Fixture
    {
        Sources settings;
        SourceBank sources;
        SourceBank::Taps taps {};
        SourceBank::Tables tables {};
        reverseghast::dsp::KickClock clock;
        void begin (bool changed = true)
        {
            for (int i = 0; i < 8; ++i) tables[i].compile (*settings.curveFor (i));
            sources.begin (settings, clock, changed);
        }

        float run (int id, int start, int end)
        {
            for (int i = start; i < end; ++i)
            {
                sources.setClock (i);
                sources.tick (id, settings, tables, taps);
            }
            return sources.output (id);
        }
    };

    void curves()
    {
        Curve data;
        data.points[0].tension = 1;
        check (near (data.evaluate (0.25f), 0.125f), "Modulation curve tension");
        check (data.insert ({ 0.75f, 0.9f, -0.5f }), "Curve insertion");
        data.move (2, 0.77f, 0.91f, 8, 8);
        check (near (data.points[2].x, 0.75f) && near (data.points[2].y, 0.875f), "Curve grid");
        const auto before = data.evaluate (0.69f);
        data.mirrorTime();
        check (near (data.evaluate (0.31f), before), "Curve mirror lost segment tension");
        data.invert();
        CurveTable table;
        table.compile (data);
        check (near (table.evaluate (0.31f), 1 - before), "Curve lookup/inversion");
        data.erase (1);
        data.erase (0);
        check (data.size == 3 && data.points[0].x == 0, "Curve deletion or endpoint constraint");
    }

    void clockAndTriggers()
    {
        auto fixture = std::make_unique<Fixture>();
        auto& f = *fixture;
        auto& l = f.settings.lfos[0];
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            f.clock = {};
            f.sources.reset (rate);
            l = {};
            l.rate.hz = 2;
            l.phase = 0.125f;
            f.begin();
            const auto v = f.run (0, 0, static_cast<int> (rate / 8) + 1);
            check (near (v, std::sqrt (0.5f)) && near (f.sources.position (0), 0.375f), "LFO phase/frequency");
            l.rate = { 1, true, 13 };
            l.trigger = host;
            l.phase = 0;
            f.sources.reset (rate);
            f.clock = { 120, 0.1875, 0, 0.25, true, true, true };
            f.begin();
            f.run (0, 0, static_cast<int> (std::ceil (rate / 32)) + 1);
            check (f.sources.position (0) < 0.001f, "Host loop phase");
            f.clock = { 90, 8.0625, 0, 0, true, true, false };
            f.begin (false);
            f.run (0, 0, 101);
            check (near (f.sources.position (0), 0.5f + static_cast<float> (1200 / rate)), "Host position or tempo change");
            f.clock.playing = false;
            f.begin (false);
            const auto hold = f.sources.position (0);
            f.run (0, 0, 100);
            check (near (f.sources.position (0), hold), "Stopped host LFO progressed");
        }
        f.clock = {};
        l = {};
        l.waveform = custom;
        l.trigger = kick;
        l.rate.hz = 10;
        l.bipolar = false;
        l.delay = 2;
        l.fade = 2;
        f.sources.reset (1000);
        f.begin();
        check (f.run (0, 0, 30) == 0, "LFO started before kick");
        f.sources.kickEvent();
        const auto last = f.run (0, 30, 82);
        check (near (last, 0.98f), "Kick delay/retrigger and custom LFO");
        l.curve.invert();
        f.begin();
        check (near (f.run (0, 0, 1), last), "Live curve replacement discontinuity");

        const std::uint8_t note[] { 0x90, 45, 99 };
        l.trigger = midi;
        l.oneShot = true;
        f.sources.reset (1000);
        f.begin();
        f.sources.midiEvent (note, 3);
        check (f.run (0, 0, 160) == 0 && f.sources.position (0) == 1, "MIDI one-shot LFO wrapped");
    }

    void envelopes()
    {
        auto fixture = std::make_unique<Fixture>();
        auto& f = *fixture;
        f.sources.reset (1000);
        auto& c = f.settings.envelopes[0];
        c.attack = c.decay = c.release = 20;
        f.begin();
        const std::uint8_t note[] { 0x90, 45, 99 };
        f.sources.midiEvent (note, 3);
        f.sources.selectNote (45, 0.8f, 0);
        check (near (f.run (envelopeFirst, 0, 11), 0.5f), "ADSR attack time");
        check (near (f.run (envelopeFirst, 11, 50), 0.5f), "ADSR sustain");
        f.sources.selectNote (-1, 0, 0);
        const auto before = f.run (envelopeFirst, 50, 61);
        check (near (before, 0.25f), "ADSR release time");
        f.sources.midiEvent (note, 3);
        check (near (f.run (envelopeFirst, 61, 62), before), "Envelope MIDI retrigger click");
        c.mode = breakpoint;
        c.trigger = kick;
        c.sync = true;
        c.durationDiv = 14;
        c.loop = true;
        c.loopStart = 0.2f;
        c.loopEnd = 0.6f;
        f.sources.reset (1000);
        f.begin();
        f.sources.kickEvent();
        f.run (envelopeFirst, 0, 40);
        check (near (f.sources.position (envelopeFirst), 0.216f, 0.002f), "Tempo envelope section loop");
        c.mode = stages;
        c.sync = false;
        c.holdTime = 6;
        c.loopFirst = c.loopLast = 2;
        f.sources.reset (1000);
        f.begin();
        f.sources.kickEvent();
        check (near (f.run (envelopeFirst, 0, 85), 1), "Single-stage Hold loop");
    }

    void stepsAndRandom()
    {
        auto fixture = std::make_unique<Fixture>();
        auto& f = *fixture;
        auto& seq = f.settings.sequences[0];
        seq.count = 3;
        seq.rate = { 10, true, 13 };
        seq.swing = 0.2f;
        seq.pattern[0].value = 1;
        seq.pattern[1].value = -1;
        seq.pattern[2] = { 0.5f, 0 };
        f.sources.reset (1000);
        f.begin();
        check (f.run (stepFirst, 0, 75) == 1, "Swung step too short");
        check (f.run (stepFirst, 75, 77) == -1, "Swung step too long");
        check (f.run (stepFirst, 77, 130) == 0, "Step probability zero produced a value");
        seq.order = randomOrder;
        seq.trigger = midi;
        auto& r = f.settings.randoms[0];
        r.mode = walk;
        r.min = 0.25f;
        r.max = 0.5f;
        r.retrigger = true;
        const std::uint8_t note[] { 0x90, 45, 99 };
        std::array<float, 3000> steps {}, random {};
        for (int pass = 0; pass < 2; ++pass)
        {
            f.sources.midiEvent (note, 3);
            for (int i = 0; i < 3000; ++i)
            {
                const auto s = f.run (stepFirst, i, i + 1);
                const auto n = f.run (randomFirst, i, i + 1);
                check (n >= r.min && n <= r.max, "Random walk escaped its range");
                if (pass == 0) { steps[i] = s; random[i] = n; }
                else check (steps[i] == s && random[i] == n, "Seeded steps or random walk differed after retrigger");
            }
        }
    }

    void detectorsAndMidi()
    {
        auto fixture = std::make_unique<Fixture>();
        auto& f = *fixture;
        f.sources.reset (48000);
        auto& detector = f.settings.followers[0];
        detector.mode = 1;
        f.taps[detector.tap] = { { 1, 0 }, true };
        f.begin();
        check (near (f.run (followerFirst, 0, 4800), std::sqrt (0.5f)), "Stereo RMS follower");
        f.taps[detector.tap] = { {}, true };
        check (f.run (followerFirst, 4800, 4900) > 0.4f, "Follower release ignored");
        detector.invert = true;
        f.taps[detector.tap].available = false;
        check (f.run (followerFirst, 4900, 4901) == 0 && ! f.sources.available (followerFirst), "Unavailable detector was inverted");

        const std::uint8_t event[][3] { { 0x91, 64, 96 }, { 0xb1, 1, 93 }, { 0xd1, 89, 0 },
                                        { 0xa1, 64, 101 }, { 0xe1, 0, 0 }, { 0xa2, 64, 127 } };
        for (int i = 0; i < 6; ++i) f.sources.midiEvent (event[i], i == 2 ? 2 : 3);
        f.sources.selectNote (128 + 64, 96.0f / 127, 1);
        const std::array expected { 96.0f / 127, 64.0f / 127, 93.0f / 127, 89.0f / 127, 101.0f / 127, -1.0f };
        for (int i = 0; i < 6; ++i)
            check (near (f.run (midiFirst + i, 0, 1), expected[i]), "MIDI source or channel selection");
    }
}

void testModulationSources()
{
    curves();
    clockAndTriggers();
    envelopes();
    stepsAndRandom();
    detectorsAndMidi();
}

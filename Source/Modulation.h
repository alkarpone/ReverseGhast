#pragma once

#include "DSP/ModulationSources.h"
#include "SynthParameters.h"
#include "SmartMacros.h"
#include <mutex>

namespace reverseghast::mod
{
    enum class Update { audio, control, event, automation, unavailable };
    enum class Target { voice, distortion, loudness, kick, output, macro, count };

    struct Destination
    {
        Param parameter;
        Update update;
        Target target;
        float min, max, span;
        bool logarithmic;
        const char* reason;
        bool routable() const noexcept { return update <= Update::event; }
    };

    const std::array<Destination, parameterCount>& destinations();
    const Destination& destination (Param);
    Param findDestination (const juce::String& id);

    constexpr int maxRoutes = 64;
    enum class Polarity { native, unipolar, bipolar };
    enum class Domain { normalized, parameter };
    struct Route
    {
        int id = 0, source = 0, multiplier = -1;
        Param destination = Param::oscALevel;
        float depth = 0, curve = 0;
        Polarity polarity = Polarity::native;
        Domain domain = Domain::normalized;
        bool enabled = true, bypass = false;
    };

    struct Config
    {
        Sources sources;
        smart::Config smartMacros;
        std::array<Route, maxRoutes> routes {};
        bool bypass = false;
        int nextId = 1;

        int add (Route);
        bool duplicate (int id);
        void remove (int id);
        void clear() noexcept { routes = {}; }
        Route* find (int id) noexcept;
        bool accepts (const Route&) const noexcept;
        void sanitize();
        juce::ValueTree save() const;
        static Config load (const juce::ValueTree&);
        static const juce::Identifier stateType;
    };

    struct SourcePreview { float output = 0, position = 0; };
    struct ParameterPreview
    {
        float base = 0, effective = 0, minimum = 0, maximum = 0, positive = 0, negative = 0, macro = 0;
    };

    class Engine
    {
    public:
        static constexpr int controlInterval = 64;
        static constexpr int tapDelay = 128;

        Engine();
        void replace (Config, bool resetPlayback = false);
        void setRandomSettings (smart::RandomSettings);
        Config configuration() const;
        unsigned version() const noexcept { return configVersion.load (std::memory_order_relaxed); }

        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void begin (const dsp::KickClock&, const ParameterReader* = nullptr) noexcept;
        void end() noexcept;
        void midiEvent (const std::uint8_t*, int) noexcept;
        void primeMidiNote (const std::uint8_t* data) noexcept { sources.primeMidiNote (data, current().config.sources); }
        void selectNote (int index, float velocity, int channel) noexcept;
        void kickEvent() noexcept;
        void clockAt (int offset) noexcept { sources.setClock (offset); }
        void step (const ParameterReader&, const SourceBank::Taps&) noexcept;
        void evaluate (Update, const ParameterReader&) noexcept;
        bool any (Update) const noexcept;
        bool changes (Target) const noexcept;
        bool needs (Tap) const noexcept;
        bool needsKickTrigger() const noexcept { return kickTrigger; }
        bool needsSampleWork() const noexcept { return activeSources != 0; }
        bool targets (Param) const noexcept;
        float delta (Param) const noexcept;
        float effective (Param p, float base) const noexcept;
        void setPreviewSource (int source) noexcept { previewSource.store (source, std::memory_order_relaxed); }
        SourcePreview sourcePreview (int i) const noexcept;
        ParameterPreview parameterPreview (Param, float base) const noexcept;

    private:
        struct CompiledDestination
        {
            Param parameter {};
            std::array<std::uint8_t, maxRoutes> routes {};
            int count = 0;
        };
        struct Snapshot
        {
            Config config;
            SourceBank::Tables tables;
            std::array<std::array<CompiledDestination, maxRoutes>, 3> groups;
            std::array<int, 3> counts {};
            std::array<int, parameterCount> mappingHeads;
            std::array<int, smart::macroCount * smart::mappingCapacity> mappingNext;
            std::array<unsigned, parameterCount> mappingMasks {};
            std::array<Param, parameterCount> mapped;
            int mappedCount = 0;
            unsigned mappedMacros = 0, routedMacros = 0;
            int revision = 0;
            unsigned sourceMask = 0, tapMask = 0;
            void compile();
        };

        struct Value
        {
            float offset = 0;
            float negative = 0, positive = 0;
            float actualBase = 0, actualEffective = 0;
            float macroOffset = 0, macroGoal = 0;
        };
        struct AtomicValue
        {
            std::atomic<float> base { 0 }, effective { 0 }, positive { 0 }, negative { 0 }, macro { 0 };
            std::atomic<bool> active { false };
        };

        const Snapshot& current() const noexcept { return (*slots)[readSlot]; }
        void buildActiveLists() noexcept;
        float contribution (const Route&) const noexcept;
        float macroGoal (Param, float, const std::array<float, smart::macroCount>&) const noexcept;
        std::array<float, smart::macroCount> macroValues (const ParameterReader&) const noexcept;
        void evaluateParameter (Param, int mode, float slew, const ParameterReader&) noexcept;

        // Only non-audio writers use this mutex. The middle slot is exchanged
        // atomically; the front is pinned until the next block boundary.
        mutable std::mutex writer;
        Config editable;
        std::unique_ptr<std::array<Snapshot, 3>> slots;
        int writeSlot = 2, readSlot = 0, revision = 0, readRevision = 0;
        std::atomic<unsigned> middle { 1 }, configVersion { 0 };
        bool coefficientsDirty = true, fading = false;
        double rate = 48000;
        float audioSlew = 1, controlSlew = 1;
        std::array<float, 3> macroSlew { 1, 1, 1 };
        std::array<Value, parameterCount> values {};
        std::array<std::array<Param, parameterCount>, 3> active {};
        std::array<int, 3> activeCount {};
        std::array<std::array<int, parameterCount>, 3> groupIndex {};
        std::array<bool, parameterCount> routed {};
        std::array<bool, static_cast<int> (Target::count)> targetActive {};
        std::array<int, sourceCount> sourceList {};
        int activeSources = 0;
        unsigned tapMask = 0, lastSourceMask = 0, sourceMask = 0;
        unsigned liveMacros = 0;
        bool kickTrigger = false;

        SourceBank sources;
        std::atomic<int> previewSource { -1 };
        std::array<AtomicValue, parameterCount> visual;
        std::array<std::atomic<float>, sourceCount> outputs {}, positions {};
    };
}

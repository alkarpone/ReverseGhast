#include "Modulation.h"
#include <cstring>
#include <limits>

namespace reverseghast::mod
{
    namespace
    {
        using P = Param;
        constexpr unsigned dirty = 4;
        static_assert (std::atomic<unsigned>::is_always_lock_free && std::atomic<float>::is_always_lock_free,
                       "Modulation requires lock-free callback atomics");

        Destination describe (P p)
        {
            const auto& spec = specFor (p);
            const auto group = spec.group;
            using G = ControlGroup;
            auto target = p < P::distBypass ? Target::voice
                        : group <= G::distPost ? Target::distortion
                        : group <= G::limiter ? Target::loudness : Target::kick;
            if (group == G::clipper || group == G::limiter) target = Target::output;
            if (p == P::kPhase || p == P::kSubPhase) target = Target::voice;
            if (smart::isMacro (p)) target = Target::macro;
            auto update = Update::control;
            const char* reason = "";
            if (spec.kind != ControlKind::number)
            {
                update = Update::unavailable;
                reason = "Discrete switch, division, algorithm or topology";
            }
            else if (p == P::kPhaseLow || p == P::kPhaseHigh || p == P::kPhaseWindow)
            {
                update = Update::unavailable;
                reason = "Phase capture and measurement setting";
            }
            else if (p == P::oscAVoices || p == P::oscBVoices || p == P::kNote
                     || p == P::oscAOctave || p == P::oscBOctave || p == P::subOctave
                     || p == P::oscASemitone || p == P::oscBSemitone)
            {
                update = Update::automation;
                reason = "Discrete pitch, voice count or MIDI trigger note";
            }
            else if (group == G::kDetect || group == G::kPreview || group == G::kSample)
            {
                update = Update::automation;
                reason = "Host grid, kick detection or preview source could depend on kick retrigger";
            }
            else if (group == G::kCurve || (group == G::kSpectrum && (p == P::kSpecLow || p == P::kSpecHigh))
                     || p == P::resLow || p == P::resHigh || p == P::liAhead)
            {
                update = Update::automation;
                reason = "Ordered curve knots, analysis frequency range or lookahead tap geometry";
            }
            else
            {
                switch (p)
                {
                    case P::oscALevel: case P::oscAFine: case P::oscAPhase: case P::oscAWidth:
                    case P::oscADetune: case P::oscASpread: case P::oscBLevel: case P::oscBFine:
                    case P::oscBPhase: case P::oscBWidth: case P::oscBDetune: case P::oscBSpread:
                    case P::subLevel: case P::subPhase: case P::voiceOutput: case P::kPhase: case P::kSubPhase:
                        update = Update::audio;
                        break;
                    case P::subRise: case P::subRelease: case P::ampDelay: case P::ampRise:
                    case P::ampHold: case P::ampFade: case P::ampRelease: case P::pitchDelay:
                    case P::pitchDuration: case P::voiceGlide:
                        update = Update::event;
                        break;
                    default: break;
                }
            }

            const auto log = std::strcmp (spec.unit, "Hz") == 0 && spec.min > 0;
            const auto decibels = std::strncmp (spec.unit, "dB", 2) == 0;
            const auto milliseconds = std::strncmp (spec.unit, "ms", 2) == 0;
            const auto width = spec.max - spec.min;
            const auto span = log ? std::min (3.0f, std::log2 (spec.max / spec.min))
                            : decibels ? std::min (p == P::voiceOutput ? 6.0f : 12.0f, width)
                            : milliseconds ? std::min (350.0f, width)
                            : 0.5f * width;
            return { p, update, target, spec.min, spec.max, span, log, reason };
        }

        bool allowed (const Sources& s, int source, const Destination& d) noexcept
        {
            if (source < followerFirst || source >= midiFirst)
                return true;
            const auto tap = static_cast<Tap> (s.followers[source - followerFirst].tap);
            if (tap == Tap::oscillator || tap == Tap::sub)
                return d.target != Target::voice;
            if (tap == Tap::distorted)
                return d.target != Target::voice && d.target != Target::distortion;
            if (tap == Tap::processed)
                return d.target == Target::kick || d.target == Target::output;
            return true;
        }

        struct ClampFields
        {
            void operator() (const char*, const char*, float& x, float min, float max) const { x = bounded (x, min, max); }
            void operator() (const char*, const char*, int& x, int min, int max) const { x = std::clamp (x, min, max); }
            void operator() (const char*, const char*, bool&) const {}
            void operator() (const char*, const char*, int& x, const char* options) const
            { x = std::clamp (x, 0, static_cast<int> (std::count (options, options + std::strlen (options), '|'))); }
        };

        struct ReadFields
        {
            juce::ValueTree tree;
            template <class T, class... A> void operator() (const char* id, const char*, T& x, A...) const
            { x = static_cast<T> (tree.getProperty (id, x)); }
        };

        struct WriteFields
        {
            juce::ValueTree tree;
            template <class T, class... A> void operator() (const char* id, const char*, T& x, A...)
            { tree.setProperty (id, x, nullptr); }
        };
    }

    const std::array<Destination, parameterCount>& destinations()
    {
        static const auto list = []
        {
            std::array<Destination, parameterCount> result;
            for (size_t i = 0; i < result.size(); ++i)
                result[i] = describe (static_cast<Param> (i));
            return result;
        }();
        return list;
    }

    const Destination& destination (Param p) { return destinations()[static_cast<size_t> (p)]; }

    Param findDestination (const juce::String& id)
    {
        for (const auto& d : destinations())
            if (id == specFor (d.parameter).id)
                return d.parameter;
        return Param::count;
    }

    bool Config::accepts (const Route& r) const noexcept
    {
        if (r.source < 0 || r.source >= sourceCount || r.multiplier < -1 || r.multiplier >= sourceCount
            || static_cast<size_t> (r.destination) >= parameterCount)
            return false;
        const auto& d = destination (r.destination);
        if (! d.routable()) return false;
        if (! smart::isMacro (r.destination))
            return allowed (sources, r.source, d) && allowed (sources, r.multiplier, d);

        for (const auto& mapping : smartMacros.mappings[smart::indexOf (r.destination)])
            if (mapping.active() && smart::canMap (mapping.destination))
            {
                const auto& target = destination (mapping.destination);
                if (! allowed (sources, r.source, target) || ! allowed (sources, r.multiplier, target))
                    return false;
            }
        return true;
    }

    Route* Config::find (int id) noexcept
    {
        if (id <= 0) return nullptr;
        for (auto& route : routes)
            if (route.id == id) return &route;
        return nullptr;
    }

    int Config::add (Route r)
    {
        if (! accepts (r)) return 0;
        for (auto& slot : routes)
        {
            if (slot.id != 0) continue;
            while (find (nextId) != nullptr)
                nextId = nextId >= std::numeric_limits<int>::max() ? 1 : nextId + 1;
            r.id = nextId;
            nextId = nextId >= std::numeric_limits<int>::max() ? 1 : nextId + 1;
            slot = r;
            return r.id;
        }
        return 0;
    }

    bool Config::duplicate (int id)
    {
        if (const auto* r = find (id)) return add (*r) != 0;
        return false;
    }

    void Config::remove (int id)
    {
        if (auto* r = find (id)) *r = {};
    }

    void Config::sanitize()
    {
        smartMacros.sanitize();
        ClampFields clamp;
        for (int i = 0; i < sourceCount; ++i)
        {
            sources.visit (i, [&] (auto& settings) { settings.fields (clamp); });
            if (auto* curve = sources.curveFor (i)) curve->sanitize();
        }
        for (auto& seq : sources.sequences)
            for (auto& cell : seq.pattern)
            {
                cell.value = bounded (cell.value, -1, 1);
                cell.probability = bounded (cell.probability, 0, 1, 1);
            }

        nextId = std::max (1, nextId);
        for (auto& r : routes)
        {
            if (r.id <= 0 || r.source < 0 || r.source >= sourceCount
                || static_cast<size_t> (r.destination) >= parameterCount || ! destination (r.destination).routable()
                || find (r.id) != &r)
            {
                r = {};
                continue;
            }
            if (r.multiplier < -1 || r.multiplier >= sourceCount) r.multiplier = -1;
            r.depth = bounded (r.depth, -1, 1);
            r.curve = bounded (r.curve, -1, 1);
            r.polarity = static_cast<Polarity> (std::clamp (static_cast<int> (r.polarity), 0, 2));
            r.domain = static_cast<Domain> (std::clamp (static_cast<int> (r.domain), 0, 1));
        }
    }

    const juce::Identifier Config::stateType { "Modulation" };

    juce::ValueTree Config::save() const
    {
        auto copy = sources;
        juce::ValueTree tree (stateType);
        tree.setProperty ("version", 1, nullptr);
        tree.setProperty ("bypass", bypass, nullptr);
        tree.setProperty ("nextId", nextId, nullptr);
        for (int i = 0; i < sourceCount; ++i)
        {
            juce::ValueTree node ("Source");
            node.setProperty ("id", sourceId (i), nullptr);
            WriteFields writer { node };
            copy.visit (i, [&] (auto& settings) { settings.fields (writer); });
            if (const auto* curve = copy.curveFor (i))
                for (int p = 0; p < curve->size; ++p)
                {
                    const auto& point = curve->points[p];
                    juce::ValueTree child ("Point");
                    child.setProperty ("x", point.x, nullptr);
                    child.setProperty ("y", point.y, nullptr);
                    child.setProperty ("tension", point.tension, nullptr);
                    node.appendChild (child, nullptr);
                }
            if (i >= stepFirst && i < randomFirst)
                for (const auto& step : copy.sequences[i - stepFirst].pattern)
                {
                    juce::ValueTree child ("Step");
                    child.setProperty ("value", step.value, nullptr);
                    child.setProperty ("chance", step.probability, nullptr);
                    node.appendChild (child, nullptr);
                }
            tree.appendChild (node, nullptr);
        }
        for (const auto& route : routes)
        {
            if (route.id == 0) continue;
            juce::ValueTree child ("Route");
            child.setProperty ("id", route.id, nullptr);
            child.setProperty ("source", sourceId (route.source), nullptr);
            child.setProperty ("destination", specFor (route.destination).id, nullptr);
            child.setProperty ("multiplier", route.multiplier >= 0 ? sourceId (route.multiplier) : "", nullptr);
            child.setProperty ("depth", route.depth, nullptr);
            child.setProperty ("curve", route.curve, nullptr);
            child.setProperty ("polarity", static_cast<int> (route.polarity), nullptr);
            child.setProperty ("domain", static_cast<int> (route.domain), nullptr);
            child.setProperty ("enabled", route.enabled, nullptr);
            child.setProperty ("bypass", route.bypass, nullptr);
            tree.appendChild (child, nullptr);
        }
        return tree;
    }

    Config Config::load (const juce::ValueTree& tree)
    {
        Config result;
        if (! tree.hasType (stateType) || static_cast<int> (tree.getProperty ("version", 1)) != 1)
            return result;
        result.bypass = static_cast<bool> (tree.getProperty ("bypass", false));
        result.nextId = static_cast<int> (tree.getProperty ("nextId", 1));
        int routesRead = 0;
        for (const auto& child : tree)
        {
            if (child.hasType ("Source"))
            {
                const auto i = findSource (child.getProperty ("id").toString());
                if (i < 0) continue;
                ReadFields reader { child };
                result.sources.visit (i, [&] (auto& settings) { settings.fields (reader); });
                if (auto* curve = result.sources.curveFor (i))
                {
                    auto read = *curve;
                    read.size = 0;
                    for (const auto& point : child)
                        if (point.hasType ("Point") && read.size < Curve::capacity)
                            read.points[read.size++] = { static_cast<float> (point.getProperty ("x")),
                                static_cast<float> (point.getProperty ("y")), static_cast<float> (point.getProperty ("tension")) };
                    if (read.size >= 2) *curve = read;
                }
                if (i >= stepFirst && i < randomFirst)
                {
                    int n = 0;
                    for (const auto& step : child)
                        if (step.hasType ("Step") && n < maxSteps)
                            result.sources.sequences[i - stepFirst].pattern[n++] = {
                                static_cast<float> (step.getProperty ("value", 0.0f)),
                                static_cast<float> (step.getProperty ("chance", 1.0f)) };
                }
            }
            else if (child.hasType ("Route") && routesRead < maxRoutes)
            {
                Route r;
                r.id = static_cast<int> (child.getProperty ("id"));
                r.source = findSource (child.getProperty ("source").toString());
                r.destination = findDestination (child.getProperty ("destination").toString());
                const auto multiplierId = child.getProperty ("multiplier").toString();
                r.multiplier = findSource (multiplierId);
                if (multiplierId.isNotEmpty() && r.multiplier < 0) continue;
                r.depth = static_cast<float> (child.getProperty ("depth", 0.0f));
                r.curve = static_cast<float> (child.getProperty ("curve", 0.0f));
                r.polarity = static_cast<Polarity> (static_cast<int> (child.getProperty ("polarity", 0)));
                r.domain = static_cast<Domain> (static_cast<int> (child.getProperty ("domain", 0)));
                r.enabled = static_cast<bool> (child.getProperty ("enabled", true));
                r.bypass = static_cast<bool> (child.getProperty ("bypass", false));
                if (r.id > 0 && r.source >= 0 && r.destination != Param::count && result.find (r.id) == nullptr)
                    result.routes[routesRead++] = r;
            }
        }
        result.sanitize();
        return result;
    }

    void Engine::Snapshot::compile()
    {
        counts = {};
        sourceMask = tapMask = 0;
        mappedMacros = routedMacros = 0;
        mappedCount = 0;
        mappingHeads.fill (-1);
        mappingMasks.fill (0);
        for (int macro = smart::macroCount - 1; macro >= 0; --macro)
            for (int i = smart::mappingCapacity - 1; i >= 0; --i)
            {
                const auto& m = config.smartMacros.mappings[macro][i];
                if (! m.active()) continue;
                const auto key = static_cast<size_t> (m.destination);
                const auto entry = macro * smart::mappingCapacity + i;
                if (mappingHeads[key] < 0) mapped[mappedCount++] = m.destination;
                mappingNext[entry] = mappingHeads[key];
                mappingHeads[key] = entry;
                mappingMasks[key] |= 1u << macro;
                mappedMacros |= 1u << macro;
            }
        for (int i = 0; i < stepFirst; ++i) tables[i].compile (*config.sources.curveFor (i));
        if (config.bypass) return;

        std::array<int, parameterCount> localIndex;
        localIndex.fill (-1);
        for (int i = 0; i < maxRoutes; ++i)
        {
            const auto& r = config.routes[i];
            if (r.id == 0 || ! r.enabled || r.bypass || r.depth == 0 || ! config.accepts (r))
                continue;
            if (smart::isMacro (r.destination)) routedMacros |= 1u << smart::indexOf (r.destination);
            const auto mode = static_cast<int> (destination (r.destination).update);
            auto& index = localIndex[static_cast<size_t> (r.destination)];
            if (index < 0)
            {
                index = counts[mode]++;
                groups[mode][index] = {};
                groups[mode][index].parameter = r.destination;
            }
            auto& group = groups[mode][index];
            group.routes[group.count++] = static_cast<std::uint8_t> (i);
            for (int source : { r.source, r.multiplier })
                if (source >= 0)
                {
                    sourceMask |= 1u << source;
                    if (source >= followerFirst && source < midiFirst)
                        tapMask |= 1u << config.sources.followers[source - followerFirst].tap;
                }
        }
    }

    Engine::Engine() : slots (std::make_unique<std::array<Snapshot, 3>>())
    {
        (void) destinations(); // Force initialization outside the audio thread.
        (*slots)[0].compile();
    }

    void Engine::replace (Config config, bool resetPlayback)
    {
        config.sanitize();
        const std::lock_guard<std::mutex> guard (writer);
        editable = config;
        configVersion.fetch_add (1, std::memory_order_relaxed);
        auto& next = (*slots)[writeSlot];
        next.config = config;
        if (resetPlayback) ++revision;
        next.revision = revision;
        next.compile();
        writeSlot = static_cast<int> (middle.exchange (static_cast<unsigned> (writeSlot) | dirty,
                                                       std::memory_order_acq_rel) & ~dirty);
    }

    Config Engine::configuration() const
    {
        const std::lock_guard<std::mutex> guard (writer);
        return editable;
    }

    void Engine::setRandomSettings (smart::RandomSettings settings)
    {
        const std::lock_guard<std::mutex> guard (writer);
        settings.sanitize();
        editable.smartMacros.random = settings;
        configVersion.fetch_add (1, std::memory_order_relaxed);
    }

    void Engine::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        audioSlew = dsp::coefficient (rate, 0.25f);
        controlSlew = dsp::coefficient (rate / controlInterval, 1.25f);
        macroSlew = { dsp::coefficient (rate, 12.0f), dsp::coefficient (rate / controlInterval, 12.0f), 1.0f };
        reset();
    }

    void Engine::reset() noexcept
    {
        sources.reset (rate);
        values = {};
        activeCount = {};
        liveMacros = 0;
        for (auto& v : visual) v.active.store (false, std::memory_order_relaxed);
        coefficientsDirty = true;
    }

    void Engine::buildActiveLists() noexcept
    {
        targetActive = {};
        fading = false;
        activeCount = {};
        routed = {};
        for (int mode = 0; mode < 3; ++mode)
        {
            groupIndex[mode].fill (-1);
            for (int j = 0; j < current().counts[mode]; ++j)
            {
                const auto p = current().groups[mode][j].parameter;
                const auto k = static_cast<size_t> (p);
                groupIndex[mode][k] = j;
                routed[k] = true;
                active[mode][activeCount[mode]++] = p;
                targetActive[static_cast<int> (destination (p).target)] |= mode == static_cast<int> (Update::control);
            }
        }
        for (int i = 0; i < current().mappedCount; ++i)
        {
            const auto p = current().mapped[i];
            const auto k = static_cast<size_t> (p);
            if ((current().mappingMasks[k] & liveMacros) == 0)
            {
                values[k].macroGoal = 0;
                continue;
            }
            if (routed[k]) continue;
            routed[k] = true;
            const auto& d = destination (p);
            const auto mode = static_cast<int> (d.update);
            active[mode][activeCount[mode]++] = p;
            targetActive[static_cast<int> (d.target)] |= d.update == Update::control;
        }
        // Keep removed continuous destinations alive while their offset decays.
        for (const auto& d : destinations())
        {
            const auto k = static_cast<size_t> (d.parameter);
            if ((current().mappingMasks[k] & liveMacros) == 0)
                values[k].macroGoal = 0;
            if (routed[k]) continue;
            if ((values[k].offset == 0 && values[k].macroOffset == 0) || ! d.routable())
            {
                visual[k].active.store (false, std::memory_order_relaxed);
                continue;
            }
            const auto mode = static_cast<int> (d.update);
            if (mode == static_cast<int> (Update::event))
            {
                values[k] = {};
                visual[k].active.store (false, std::memory_order_relaxed);
                continue;
            }
            fading = true;
            active[mode][activeCount[mode]++] = d.parameter;
            targetActive[static_cast<int> (d.target)] |= d.update == Update::control;
        }
    }

    void Engine::begin (const dsp::KickClock& clock, const ParameterReader* reader) noexcept
    {
        if (middle.load (std::memory_order_acquire) & dirty)
        {
            readSlot = static_cast<int> (middle.exchange (static_cast<unsigned> (readSlot), std::memory_order_acq_rel) & ~dirty);
            coefficientsDirty = true;
        }
        if (readRevision != current().revision)
        {
            sources.reset (rate);
            readRevision = current().revision;
        }
        auto maskForMacros = current().routedMacros;
        if (reader != nullptr && current().mappedMacros != 0)
            for (int i = 0; i < smart::macroCount; ++i)
                if ((current().mappedMacros & (1u << i)) != 0
                    && (reader->readBase (smart::parameter (i)) != 0 || delta (smart::parameter (i)) != 0))
                    maskForMacros |= 1u << i;
        maskForMacros &= current().mappedMacros;
        const auto changedMacros = maskForMacros != liveMacros;
        liveMacros = maskForMacros;
        if (coefficientsDirty || fading || changedMacros) buildActiveLists();
        auto mask = current().sourceMask;
        tapMask = current().tapMask;
        const auto preview = previewSource.load (std::memory_order_relaxed);
        if (preview >= 0 && preview < sourceCount)
        {
            mask |= 1u << preview;
            if (preview >= followerFirst && preview < midiFirst)
                tapMask |= 1u << current().config.sources.followers[preview - followerFirst].tap;
        }
        sourceMask = mask;
        activeSources = 0;
        kickTrigger = false;
        for (int i = 0; i < sourceCount; ++i)
            if (mask & (1u << i))
            {
                sourceList[activeSources++] = i;
                const auto& s = current().config.sources;
                if (i < envelopeFirst) kickTrigger |= s.lfos[i].trigger == kick;
                else if (i < stepFirst) kickTrigger |= s.envelopes[i - envelopeFirst].trigger == kick;
                else if (i < randomFirst) kickTrigger |= s.sequences[i - stepFirst].trigger == kick;
            }
        sources.begin (current().config.sources, clock, coefficientsDirty);
        coefficientsDirty = false;
    }

    void Engine::midiEvent (const std::uint8_t* bytes, int size) noexcept { sources.midiEvent (bytes, size); }
    void Engine::selectNote (int index, float v, int channel) noexcept { sources.selectNote (index, v, channel); }
    void Engine::kickEvent() noexcept { sources.kickEvent(); }

    void Engine::step (const ParameterReader& reader, const SourceBank::Taps& taps) noexcept
    {
        for (int i = 0; i < activeSources; ++i)
            sources.tick (sourceList[i], current().config.sources, current().tables, taps);
        evaluate (Update::audio, reader);
    }

    float Engine::contribution (const Route& route) const noexcept
    {
        if (! sources.available (route.source) || (route.multiplier >= 0 && ! sources.available (route.multiplier)))
            return 0;
        auto x = sources.output (route.source);
        const auto& config = current().config.sources;

        if (route.polarity == Polarity::unipolar) x = sources.unipolarValue (route.source, config);
        if (route.polarity == Polarity::bipolar) x = sources.bipolarValue (route.source, config);
        const auto scale = route.multiplier < 0 ? 1.0f : std::max (0.0f, sources.output (route.multiplier));
        return std::copysign (bend (std::abs (x), route.curve), x) * scale * route.depth;
    }

    std::array<float, smart::macroCount> Engine::macroValues (const ParameterReader& reader) const noexcept
    {
        std::array<float, smart::macroCount> result {};
        for (int i = 0; i < smart::macroCount; ++i)
            if ((liveMacros & (1u << i)) != 0)
            {
                const auto p = smart::parameter (i);
                result[i] = 0.01f * effective (p, std::clamp (reader.readBase (p), 0.0f, 100.0f));
            }
        return result;
    }

    float Engine::macroGoal (Param p, float base, const std::array<float, smart::macroCount>& macros) const noexcept
    {
        const auto key = static_cast<size_t> (p);
        if ((current().mappingMasks[key] & liveMacros) == 0) return 0;
        const auto& d = destination (p);
        base = bounded (base, d.min, d.max, specFor (p).initial);
        float sum = 0, low = 0, high = 0;
        for (auto entry = current().mappingHeads[key]; entry >= 0; entry = current().mappingNext[entry])
        {
            const auto macro = entry / smart::mappingCapacity;
            const auto& m = current().config.smartMacros.mappings[macro][entry % smart::mappingCapacity];
            const auto offset = m.contribution (macros[macro], base);
            if (offset > 0) high = std::max (high, m.upper - base);
            if (offset < 0) low = std::min (low, m.lower - base);
            sum += offset;
        }
        return smart::limitSum (p, base, std::clamp (sum, low, high));
    }

    void Engine::evaluate (Update update, const ParameterReader& reader) noexcept
    {
        const auto mode = static_cast<int> (update);
        const auto slew = update == Update::audio ? audioSlew : update == Update::control ? controlSlew : 1.0f;
        if (update == Update::control)
        {
            for (int i = 0; i < smart::macroCount; ++i)
            {
                const auto p = smart::parameter (i);
                if (routed[static_cast<size_t> (p)] || values[static_cast<size_t> (p)].offset != 0)
                    evaluateParameter (p, mode, slew, reader);
            }
            if (liveMacros != 0)
            {
                const auto macros = macroValues (reader);
                for (int i = 0; i < current().mappedCount; ++i)
                {
                    const auto p = current().mapped[i];
                    if ((current().mappingMasks[static_cast<size_t> (p)] & liveMacros) != 0
                        && destination (p).update != Update::event)
                        values[static_cast<size_t> (p)].macroGoal = macroGoal (p, reader.readBase (p), macros);
                }
            }
        }
        std::array<float, smart::macroCount> latched {};
        if (update == Update::event && liveMacros != 0) latched = macroValues (reader);
        for (int i = 0; i < activeCount[mode]; ++i)
        {
            const auto p = active[mode][i];
            if (smart::isMacro (p)) continue;
            if (update == Update::event)
                values[static_cast<size_t> (p)].macroGoal = macroGoal (p, reader.readBase (p), latched);
            evaluateParameter (p, mode, slew, reader);
        }
    }

    void Engine::evaluateParameter (Param p, int mode, float slew, const ParameterReader& reader) noexcept
    {
        const auto index = static_cast<size_t> (p);
        const auto& d = destination (p);
        const auto base = bounded (reader.readBase (p), d.min, d.max, specFor (p).initial);
        auto& out = values[index];
        auto positive = 0.0f, negative = 0.0f, octaves = 0.0f, direct = 0.0f;
        const auto j = groupIndex[mode][index];
        if (j >= 0)
        {
            const auto& group = current().groups[mode][j];
            for (int r = 0; r < group.count; ++r)
            {
                const auto& route = current().config.routes[group.routes[r]];
                const auto amount = contribution (route);
                if (d.logarithmic && route.domain == Domain::normalized)
                {
                    const auto pitch = amount * d.span;
                    const auto change = base * std::expm1 (0.69314718056f * pitch);
                    octaves += pitch;
                    positive += std::max (0.0f, change);
                    negative += std::min (0.0f, change);
                }
                else
                {
                    const auto change = amount * (d.logarithmic ? std::min (2000.0f, 0.25f * (d.max - d.min)) : d.span);
                    direct += change;
                    positive += std::max (0.0f, change);
                    negative += std::min (0.0f, change);
                }
            }
        }

        // Add normalized frequency routes in octaves before the linear Hz offset.
        const auto total = d.logarithmic ? base * std::expm1 (0.69314718056f * std::clamp (octaves, -20.0f, 20.0f)) + direct
                                        : positive + negative;
        if (out.macroOffset != out.macroGoal)
        {
            out.macroOffset += macroSlew[mode] * (out.macroGoal - out.macroOffset);
            if (std::abs (out.macroOffset - out.macroGoal) < 1.0e-5f) out.macroOffset = out.macroGoal;
        }
        const auto goal = std::clamp (total + out.macroOffset, d.min - base, d.max - base);
        out.offset += slew * (goal - out.offset);
        if (std::abs (out.offset) < 1.0e-6f) out.offset = 0;
        out.actualBase = base;
        out.actualEffective = std::clamp (base + out.offset, d.min, d.max);
        out.positive = positive;
        out.negative = negative;
    }

    bool Engine::any (Update u) const noexcept
    {
        return activeCount[static_cast<int> (u)] != 0 || (u == Update::control && liveMacros != 0);
    }
    bool Engine::changes (Target target) const noexcept { return targetActive[static_cast<int> (target)]; }
    bool Engine::needs (Tap tap) const noexcept { return (tapMask & (1u << static_cast<int> (tap))) != 0; }
    bool Engine::targets (Param p) const noexcept { return routed[static_cast<size_t> (p)]; }
    float Engine::delta (Param p) const noexcept { return values[static_cast<size_t> (p)].offset; }
    float Engine::effective (Param p, float base) const noexcept
    {
        const auto offset = delta (p);
        if (offset == 0) return base;
        const auto& d = destination (p);
        return std::clamp (base + offset, d.min, d.max);
    }

    void Engine::end() noexcept
    {
        for (int mode = 0; mode < 3; ++mode)
            for (int i = 0; i < activeCount[mode]; ++i)
            {
                const auto k = static_cast<size_t> (active[mode][i]);
                auto& out = visual[k];
                const auto& in = values[k];
                out.base.store (in.actualBase, std::memory_order_relaxed);
                out.effective.store (in.actualEffective, std::memory_order_relaxed);
                out.positive.store (in.positive, std::memory_order_relaxed);
                out.negative.store (in.negative, std::memory_order_relaxed);
                out.macro.store (in.macroOffset, std::memory_order_relaxed);
                out.active.store (routed[k] || in.offset != 0, std::memory_order_relaxed);
            }
        const auto all = sourceMask | lastSourceMask;
        for (int i = 0; all != 0 && i < sourceCount; ++i)
        {
            if ((all & (1u << i)) == 0) continue;
            const auto used = (sourceMask & (1u << i)) != 0;
            outputs[i].store (used ? sources.output (i) : 0.0f, std::memory_order_relaxed);
            positions[i].store (used ? sources.position (i) : 0.0f, std::memory_order_relaxed);
        }
        lastSourceMask = sourceMask;
    }

    SourcePreview Engine::sourcePreview (int i) const noexcept
    {
        return { outputs[i].load (std::memory_order_relaxed), positions[i].load (std::memory_order_relaxed) };
    }

    ParameterPreview Engine::parameterPreview (Param p, float base) const noexcept
    {
        const auto& v = visual[static_cast<size_t> (p)];
        const auto& d = destination (p);
        if (! v.active.load (std::memory_order_relaxed))
            return { base, base, d.min, d.max, 0, 0 };
        return { v.base.load (std::memory_order_relaxed), v.effective.load (std::memory_order_relaxed),
                 d.min, d.max, v.positive.load (std::memory_order_relaxed), v.negative.load (std::memory_order_relaxed),
                 v.macro.load (std::memory_order_relaxed) };
    }
}

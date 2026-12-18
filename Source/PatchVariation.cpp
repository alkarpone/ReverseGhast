#include "PatchVariation.h"
#include "PluginProcessor.h"

namespace reverseghast::smart
{
    namespace
    {
        using P = Param;
        using G = ControlGroup;
        struct Candidate { P parameter; float low, centre, high; };

        // Native units. The centre is the mode of a triangular distribution,
        // with logarithmic sampling for frequency and wide timing ranges.
        constexpr Candidate palette[] {
            { P::oscALevel, 40, 64, 82 }, { P::oscBLevel, 7, 26, 47 },
            { P::oscAFine, -7, 0, 7 }, { P::oscBFine, -11, 0, 11 },
            { P::oscAWidth, 32, 49, 69 }, { P::oscBWidth, 30, 52, 72 },
            { P::oscADetune, 0, 9, 23 }, { P::oscBDetune, 0, 12, 27 },
            { P::oscASpread, 0, 27, 62 }, { P::oscBSpread, 0, 30, 66 },
            { P::subLevel, 23, 35, 54 }, { P::subCurve, 0, 0.6f, 3 },
            { P::filterCutoff, 430, 1750, 7400 }, { P::filterResonance, 0.6f, 0.89f, 1.8f },
            { P::filterEnvelope, -1.35f, 0.2f, 1.7f }, { P::voiceGlide, 0, 20, 85 },
            { P::voiceOutput, -22, -15, -12 },
            { P::ampDelay, 0, 0, 28 }, { P::ampRise, 60, 170, 390 },
            { P::ampCurve, 0, 0.55f, 3 }, { P::ampHold, 8, 24, 55 },
            { P::ampFade, 45, 120, 280 }, { P::ampSustain, 35, 61, 88 }, { P::ampRelease, 28, 76, 195 },
            { P::pitchAmount, -15, -3, 10 }, { P::pitchDelay, 0, 10, 48 },
            { P::pitchDuration, 20, 75, 170 }, { P::pitchCurve, 0, 0.7f, 3 },
            { P::pitchDepthA, 42, 75, 100 }, { P::pitchDepthB, 18, 60, 95 },
            { P::distLowADrive, 0, 3.5f, 9 }, { P::distLowAMix, 7, 26, 63 },
            { P::distMidADrive, 2, 8, 17 }, { P::distMidAShape, 23, 48, 73 }, { P::distMidAMix, 28, 61, 86 },
            { P::distMidBBias, -24, 0, 26 }, { P::distMidBShape, 23, 49, 76 }, { P::distMidBMix, 0, 22, 53 },
            { P::distHighADrive, 0, 5, 13 }, { P::distHighAMix, 5, 30, 61 },
            { P::distHighBShape, 7, 28, 55 }, { P::distHighBMix, 0, 12, 38 },
            { P::distGlobalMix, 0, 12, 33 }, { P::distSubSat, 0, 3, 12 }, { P::distOverlap, 36, 56, 83 },
            { P::distPostLsGain, -1.5f, 0.2f, 2.5f }, { P::distPostMidGain, -2.5f, 0, 2.5f },
            { P::distPostHsGain, -5, -0.5f, 2 },
            { P::eq3Gain, -2, 0.5f, 3 }, { P::eq3Hz, 140, 235, 380 }, { P::eq5Gain, -2, 0, 2 },
            { P::mbLThreshold, -29, -23, -15 }, { P::mbMThreshold, -34, -26, -16 },
            { P::mbMRatio, 1.3f, 2.1f, 4 }, { P::mbMMix, 15, 44, 71 },
            { P::glThreshold, -32, -25, -16 }, { P::glMix, 14, 33, 56 },
            { P::trAttack, 0, 17, 40 }, { P::trSustain, -24, -6, 9 },
            { P::exAmount, 4, 17, 29 }, { P::exTone, 1500, 4000, 7200 },
            { P::imLow, 0, 44, 78 }, { P::imMid, 87, 107, 129 },
            { P::imHigh, 91, 112, 137 }, { P::imDecor, 0, 4, 11 },
            { P::clInput, -2.5f, 0, 1.5f }, { P::clThreshold, -7, -4, -2 },
            { P::kDepth, 48, 72, 90 }, { P::kRecovery, 60, 115, 156 }
        };

        struct Random
        {
            explicit Random (std::uint32_t seed) : state (seed != 0 ? seed : 0x9e3779b9u) {}
            float unit() noexcept
            {
                state ^= state << 13;
                state ^= state >> 17;
                state ^= state << 5;
                return static_cast<float> (state >> 8) * (1.0f / 16777216.0f);
            }

            float triangular (float low, float centre, float high) noexcept
            {
                const auto x = unit();
                const auto width = high - low;
                return x < (centre - low) / width
                     ? low + std::sqrt (x * width * (centre - low))
                     : high - std::sqrt ((1 - x) * width * (high - centre));
            }

            std::uint32_t state;
        };

        bool sectionLocked (const RandomSettings& r, Scope section)
        {
            return section < Scope::complete && r.sections[static_cast<size_t> (section)];
        }

        bool eligible (const RandomSettings& r, P p)
        {
            const auto group = specFor (p).group;
            if (r.locked[static_cast<size_t> (p)] || sectionLocked (r, scopeOf (p))) return false;
            if (r.kick && group >= G::kDetect && group <= G::kSample) return false;
            if (r.sub && (group == G::sub || group == G::distSub || group == G::distLow || group == G::mbL
                          || p == P::imLow || p == P::imMono || p == P::pitchDepthSub || p == P::kSubPhase))
                return false;
            if (r.pitch && (group == G::pitch || p == P::oscAFine || p == P::oscBFine || p == P::oscAOctave
                            || p == P::oscBOctave || p == P::oscASemitone || p == P::oscBSemitone
                            || p == P::subOctave || p == P::voiceGlide)) return false;
            if (r.rhythm && (mod::destination (p).update == mod::Update::event || p == P::kRecovery
                             || p == P::kAttack || p == P::kHold || p == P::kOffset || p == P::kFade)) return false;
            return ! r.output || (p != P::voiceOutput && p != P::distTrim && p != P::clOutput && p != P::liInput
                                  && p != P::liCeiling);
        }

        bool eligibleTarget (const Config& config, P p)
        {
            if (! eligible (config.random, p)) return false;
            if (isMacro (p))
                for (const auto& m : config.mappings[indexOf (p)])
                    if (m.active() && ! eligible (config.random, m.destination))
                    {
                        // Factory gain reductions and low-side narrowing are
                        // protective offsets. Explicit locks still take precedence.
                        const auto factoryProtection = p < P::macroUser1 && m.depth < 0
                            && (m.destination == P::voiceOutput || m.destination == P::imLow)
                            && ! config.random.locked[static_cast<size_t> (m.destination)]
                            && ! sectionLocked (config.random, scopeOf (m.destination));
                        if (! factoryProtection) return false;
                    }
            return true;
        }

        float vary (float base, float low, float centre, float high, float blend, bool mutation, Random& rng)
        {
            if (! mutation)
                return base + blend * (rng.triangular (low, centre, high) - base);
            // Reflect toward the usable range at its limits, keeping already
            // customized values close to their original positions.
            const auto limitLow = std::min (low, base), limitHigh = std::max (high, base);
            auto delta = blend * (high - low) * (rng.unit() + rng.unit() - 1);
            if (base + delta < limitLow || base + delta > limitHigh) delta *= -0.65f;
            return std::clamp (base + delta, limitLow, limitHigh);
        }

        void varyModulation (mod::Config& c, float blend, bool mutation, Random& rng)
        {
            if (sectionLocked (c.smartMacros.random, Scope::modulation)) return;
            bool any = false;
            for (auto& route : c.routes)
            {
                if (route.id == 0) continue;
                any = true;
                if (! route.enabled || route.bypass || ! c.accepts (route) || ! eligibleTarget (c.smartMacros, route.destination))
                    continue;
                const auto direction = route.depth < 0 ? -1.0f : 1.0f;
                route.depth = direction * vary (std::abs (route.depth), 0.02f, 0.16f, 0.39f, blend, mutation, rng);
            }
            if (! any && (! mutation || blend >= 0.18f))
                for (const auto p : { P::filterCutoff, P::oscAWidth })
                {
                    if (! eligibleTarget (c.smartMacros, p)) continue;
                    mod::Route route;
                    route.source = p == P::filterCutoff ? 0 : 1;
                    route.destination = p;
                    route.depth = blend * rng.triangular (0.08f, 0.16f, 0.32f);
                    c.add (route);
                }
            // Keep source rates, timings and seeds while Preserve Rhythm is on.
            if (c.smartMacros.random.rhythm) return;
            for (int i = 0; i < mod::envelopeFirst; ++i)
            {
                auto& rate = c.sources.lfos[i].rate;
                if (rate.sync) continue;
                bool used = false, protectedRoute = false;
                for (const auto& route : c.routes)
                    if (route.id != 0 && (route.source == i || route.multiplier == i))
                    {
                        used = true;
                        protectedRoute |= ! eligibleTarget (c.smartMacros, route.destination);
                    }
                if (used && ! protectedRoute)
                    rate.hz = std::exp2 (vary (std::log2 (rate.hz), -2.6f, -0.2f, 2.0f, blend, mutation, rng));
            }
        }
    }

    std::unique_ptr<PatchVariation::Patch> PatchVariation::capture() const
    {
        auto patch = std::make_unique<Patch>();
        const ParameterReader reader (processor.parameterState());
        for (size_t i = 0; i < parameterCount; ++i)
            patch->values[i] = reader.readBase (static_cast<P> (i));
        patch->modulation = processor.modulationEngine().configuration();
        return patch;
    }

    void PatchVariation::apply (const Patch& patch)
    {
        applyParameterValues (processor.parameterState(), patch.values);
        processor.modulationEngine().replace (patch.modulation);
    }

    bool PatchVariation::generate (bool mutation)
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        auto before = capture();
        auto after = std::make_unique<Patch> (*before);
        const auto& config = after->modulation.smartMacros;
        const auto& settings = config.random;
        constexpr std::array variation { 0.14f, 0.34f, 0.68f };
        const auto blend = mutation ? settings.intensity * variation[settings.variation] : settings.amount;
        if (blend <= 0) return false;
        Random rng (settings.seed);
        const auto allowed = [&] (P p)
        {
            const auto section = scopeOf (p);
            return (settings.scope == Scope::complete || section == settings.scope)
                 && eligibleTarget (config, p);
        };
        for (const auto& candidate : palette)
        {
            const auto p = candidate.parameter;
            if (! allowed (p)) continue;
            auto& value = after->values[static_cast<size_t> (p)];
            if ((p == P::kRecovery || p == P::kAttack) && after->values[static_cast<size_t> (P::kTime)] != 0)
                continue;
            const auto logarithmic = candidate.low > 0 && (mod::destination (p).logarithmic || candidate.high / candidate.low > 5);
            const auto next = logarithmic
                ? std::exp2 (vary (std::log2 (std::max (candidate.low * 0.05f, value)), std::log2 (candidate.low),
                                  std::log2 (candidate.centre), std::log2 (candidate.high), blend, mutation, rng))
                : vary (value, candidate.low, candidate.centre, candidate.high, blend, mutation, rng);
            value = p == P::voiceOutput ? std::min (value, next) : next;
        }
        for (int i = 0; i < macroCount; ++i)
        {
            const auto p = parameter (i);
            if (! allowed (p) || (i >= signatureCount && std::none_of (config.mappings[i].begin(), config.mappings[i].end(),
                                                                       [] (const Mapping& m) { return m.active(); })))
                continue;
            auto& value = after->values[static_cast<size_t> (p)];
            const auto destructive = p == P::macroDestruct;
            value = vary (value, 0, destructive ? 9.0f : 26.0f, destructive ? 42.0f : 74.0f, blend, mutation, rng);
        }
        if (settings.scope == Scope::modulation || settings.scope == Scope::complete)
            varyModulation (after->modulation, blend, mutation, rng);
        apply (*after);
        previous = mutation ? std::make_unique<Patch> (*before) : nullptr;
        comparison[0] = std::move (before);
        comparison[1] = capture();
        sideB = true;
        return true;
    }

    bool PatchVariation::selectB (bool select)
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        if (! comparison[select] || select == sideB) return false;
        comparison[sideB] = capture();
        apply (*comparison[select]);
        sideB = select;
        return true;
    }

    bool PatchVariation::undoMutation()
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        if (! previous) return false;
        if (sideB) comparison[1] = capture();
        apply (*previous);
        comparison[0] = std::move (previous);
        sideB = false;
        return true;
    }

    void PatchVariation::clear()
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        comparison = {};
        previous.reset();
        sideB = false;
    }

    bool PatchVariation::isB() const
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        return sideB;
    }

    bool PatchVariation::canCompare() const
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        return comparison[0] != nullptr;
    }

    bool PatchVariation::canUndo() const
    {
        const std::lock_guard<std::mutex> guard (historyMutex);
        return previous != nullptr;
    }
}

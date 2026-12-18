#include "SmartMacros.h"
#include "Modulation.h"
#include <cstring>

namespace reverseghast::smart
{
    namespace
    {
        using P = Param;
        using R = Response;
        constexpr auto mappingListTag = "Mappings";
        constexpr auto mappingTag = "Mapping";

        Mapping map (P p, float amount, float bound, R response = R::smooth, float threshold = 0, bool octaves = false)
        {
            auto m = Mapping::forDestination (p);
            m.depth = amount >= 0 ? 1.0f : -1.0f;
            m.maximum = std::abs (amount);
            (amount >= 0 ? m.upper : m.lower) = bound;
            m.response = response;
            m.threshold = threshold;
            m.octaves = octaves;
            return m;
        }

        MappingList factory (Profile profile, int macro)
        {
            MappingList mappings;
            switch (macro)
            {
                case 0:
                    mappings = { map (P::distPostLsGain, 2.2f, 3.5f), map (P::eq3Gain, 1.7f, 3),
                                 map (P::distLowADrive, 3, 10), map (P::distMidADrive, 2.5f, 17),
                                 map (P::mbMMix, 22, 65), map (P::exAmount, 8, 35, R::linear),
                                 map (P::voiceOutput, -1.4f, -22) };
                    break;
                case 1:
                    mappings = { map (P::distMidADrive, 8, 20, R::logarithmic), map (P::distHighADrive, 6, 18),
                                 map (P::distMidBMix, 27, 55, R::smooth, 0.33f),
                                 map (P::distMidBShape, 23, 80, R::exponential, 0.44f),
                                 map (P::exDrive, 5, 16, R::linear), map (P::clInput, 1.8f, 3, R::smooth, 0.55f),
                                 map (P::voiceOutput, -2.4f, -25) };
                    break;
                case 2:
                    mappings = { map (P::subLevel, 17, 58, R::logarithmic), map (P::distSubSat, 9, 14),
                                 map (P::distOverlap, 34, 87), map (P::distLowOutput, -2.5f, -8),
                                 map (P::mbLThreshold, -5, -31), map (P::imLow, -75, 0) };
                    break;
                case 3:
                    mappings = { map (P::distMidBBias, 21, 28), map (P::distMidBShape, 26, 83),
                                 map (P::distMidBMix, 30, 66, R::smooth, 0.1f), map (P::distPostMidGain, 2.6f, 4),
                                 map (P::distHighBMix, 19, 40, R::exponential, 0.38f),
                                 map (P::distHighBShape, 28, 76, R::smooth, 0.3f),
                                 map (P::voiceOutput, -1.6f, -25) };
                    break;
                case 4:
                    mappings = { map (P::mbMThreshold, -11, -34), map (P::mbMRatio, 2, 5),
                                 map (P::mbMMix, 36, 76), map (P::mbHThreshold, -7, -30),
                                 map (P::mbHMix, 23, 62), map (P::glThreshold, -10, -33),
                                 map (P::glRatio, 1.2f, 4), map (P::glMix, 26, 69),
                                 map (P::clThreshold, -2, -8), map (P::voiceOutput, -1.2f, -24) };
                    break;
                case 5:
                    mappings = { map (P::oscASpread, 35, 75), map (P::oscBSpread, 39, 78),
                                 map (P::imMid, 24, 132), map (P::imHigh, 34, 145),
                                 map (P::imMidSide, 9, 16), map (P::imDecor, 13, 17, R::smooth, 0.25f),
                                 map (P::imLow, -55, 0) };
                    break;
                case 6:
                    mappings = { map (P::filterCutoff, -1.8f, 260, R::smooth, 0, true),
                                 map (P::distPostHsGain, -7, -10), map (P::exAmount, -17, 4),
                                 map (P::exTone, -1.15f, 1500, R::smooth, 0.2f, true),
                                 map (P::distHighAShape, -22, 15), map (P::distPostMidGain, 1.4f, 3) };
                    break;
                case 7:
                    mappings = { map (P::trAttack, 38, 48), map (P::trSustain, -16, -24),
                                 map (P::mbMAttack, 14, 43), map (P::glAttack, 12, 49),
                                 map (P::kAttack, -3, 1, R::linear), map (P::clMix, -12, 75),
                                 map (P::trMix, 17, 84) };
                    break;
                case 8:
                    mappings = { map (P::distMidADrive, 13, 26, R::exponential, 0.12f),
                                 map (P::distMidBShape, 43, 95, R::exponential, 0.18f),
                                 map (P::distMidBBias, 32, 45, R::exponential, 0.27f),
                                 map (P::distMidBMix, 52, 86, R::smooth, 0.17f),
                                 map (P::distHighBShape, 59, 96, R::exponential, 0.37f),
                                 map (P::distHighBMix, 52, 72, R::exponential, 0.38f),
                                 map (P::distGlobalMix, 48, 69, R::exponential, 0.28f),
                                 map (P::exAmount, 16, 44, R::exponential, 0.22f),
                                 map (P::clInput, 3, 4.5f, R::exponential, 0.3f),
                                 map (P::voiceOutput, -4.5f, -30, R::smooth) };
                    break;
                default: return mappings;
            }

            const auto replace = [&] (P destination, Mapping alternate)
            {
                auto slot = std::find_if (mappings.begin(), mappings.end(), [destination] (const Mapping& m)
                                          { return m.destination == destination; });
                if (slot != mappings.end()) *slot = alternate;
            };
            const auto add = [&] (Mapping additional) { replace (P::count, additional); };
            switch (profile)
            {
                case Profile::modern:
                    if (macro == 0) add (map (P::distPostMidGain, 1.9f, 3.2f, R::logarithmic));
                    if (macro == 1) replace (P::distHighADrive, map (P::distHighADrive, 8, 21, R::smooth, 0.16f));
                    if (macro == 7) add (map (P::kDepth, 8, 96, R::smooth, 0.22f));
                    break;
                case Profile::industrial:
                    if (macro == 1) add (map (P::distHighAMix, 27, 85, R::smooth, 0.28f));
                    if (macro == 3) replace (P::distMidBBias, map (P::distMidBBias, 30, 38, R::logarithmic));
                    if (macro == 8) add (map (P::distGlobalShape, 27, 84, R::exponential, 0.4f));
                    break;
                case Profile::warehouse:
                    if (macro == 4) add (map (P::glRelease, 60, 275, R::logarithmic));
                    if (macro == 5) replace (P::imDecor, map (P::imDecor, 9, 13, R::smooth, 0.4f));
                    if (macro == 6) replace (P::filterCutoff, map (P::filterCutoff, -2.65f, 210, R::logarithmic, 0, true));
                    break;
                case Profile::clean:
                    if (macro == 0) replace (P::distLowADrive, map (P::distOverlap, 10, 78, R::linear));
                    if (macro == 2) replace (P::distSubSat, map (P::distSubSat, 4, 6, R::exponential));
                    if (macro == 8) replace (P::distHighBMix, map (P::distHighBMix, 24, 45, R::exponential, 0.58f));
                    break;
                case Profile::experimental:
                    if (macro == 3)
                    {
                        auto custom = map (P::distHighBMix, 36, 66, R::custom, 0.18f);
                        custom.curve.points[1] = { 0.56f, 0.18f, 0.43f };
                        custom.curve.points[2].y = 1;
                        replace (P::distHighBMix, custom);
                    }
                    if (macro == 8) add (map (P::distGlobalBias, -28, -40, R::exponential, 0.53f));
                    break;
                default: break;
            }
            return mappings;
        }
    }

    juce::StringArray profileNames()
    { return { "Classic Hardstyle", "Modern Hardtechno", "Industrial", "Dark Warehouse", "Clean and Heavy", "Experimental" }; }

    juce::StringArray responseNames() { return { "Linear", "Exponential", "Logarithmic", "S-shaped", "Custom breakpoints" }; }

    juce::StringArray scopeNames()
    { return { "Oscillators", "Reverse envelope", "Pitch envelope", "Distortion", "Dynamics and EQ", "Modulation", "Smart macros", "Complete patch" }; }

    Scope scopeOf (Param p) noexcept
    {
        using G = ControlGroup;
        const auto g = specFor (p).group;
        if (g == G::macro) return Scope::macros;
        if (g == G::amp) return Scope::reverseEnvelope;
        if (g == G::pitch) return Scope::pitchEnvelope;
        if (g <= G::voice) return Scope::oscillators;
        if (g <= G::distPost) return Scope::distortion;
        if (g <= G::limiter) return Scope::dynamics;
        return Scope::complete;
    }

    bool canMap (Param p)
    {
        return static_cast<size_t> (p) < parameterCount && ! isMacro (p) && mod::destination (p).routable();
    }

    Mapping Mapping::forDestination (Param p)
    {
        Mapping m;
        if (canMap (p))
        {
            const auto& d = mod::destination (p);
            m.destination = p;
            m.lower = d.min;
            m.upper = d.max;
            m.maximum = d.logarithmic ? std::min (500.0f, (d.max - d.min) * 0.1f) : d.span * 0.25f;
            m.curve.points[1] = { 0.5f, 0.5f, 0 };
            m.curve.points[2].y = 1;
        }
        return m;
    }

    bool Mapping::sanitize()
    {
        if (! canMap (destination)) { *this = {}; return false; }
        const auto& d = mod::destination (destination);
        lower = mod::bounded (lower, d.min, d.max, d.min);
        upper = mod::bounded (upper, lower, d.max, d.max);
        depth = mod::bounded (depth, -1, 1);
        threshold = mod::bounded (threshold, 0, 0.99f);
        octaves &= d.logarithmic;
        maximum = mod::bounded (maximum, 0, octaves ? d.span : d.max - d.min);
        minimum = mod::bounded (minimum, 0, maximum);
        response = static_cast<Response> (std::clamp (static_cast<int> (response), 0, static_cast<int> (Response::count) - 1));
        if (response == Response::custom)
        {
            curve.sanitize();
            curve.points[0].y = 0;
        }
        return true;
    }

    float Mapping::contribution (float value, float base) const noexcept
    {
        if (! active() || value <= threshold) return 0;
        const auto x = (std::min (value, 1.0f) - threshold) / (1 - threshold);
        auto y = x;
        switch (response)
        {
            case Response::exponential: y = x * x * x; break;
            case Response::logarithmic: y = std::log1p (7 * x) * 0.48089834696f; break;
            case Response::smooth: y = x * x * (3 - 2 * x); break;
            case Response::custom: y = curve.evaluate (x); break;
            default: break;
        }
        const auto amount = depth * (maximum * y + minimum * x * (1 - y));
        const auto offset = octaves ? base * std::expm1 (0.69314718056f * amount) : amount;
        return std::clamp (offset, std::min (0.0f, lower - base), std::max (0.0f, upper - base));
    }

    float limitSum (Param p, float base, float sum) noexcept
    {
        const auto& d = mod::destination (p);
        if (sum == 0) return 0;
        if (d.logarithmic)
            return std::clamp (sum, base * (std::exp2 (-d.span) - 1), base * (std::exp2 (d.span) - 1));
        auto budget = d.span;
        const auto& s = specFor (p);
        if (std::strncmp (s.unit, "dB", 2) == 0)
            budget = juce::jmin (budget, 12.0f);
        switch (p)
        {
            case P::voiceOutput: case P::distTrim: case P::clOutput: case P::liInput:
                return std::clamp (sum, -6.0f, 1.5f);
            case P::distMidADrive: case P::distMidBDrive: budget = 17; break;
            case P::subLevel: budget = 20; break;
            case P::imDecor: budget = 17; break;
            case P::imMidSide: budget = 16; break;
            case P::distPostLsGain: case P::eq3Gain: budget = 4; break;
            default: break;
        }
        return std::clamp (sum, -budget, budget);
    }

    Config::Config() { selectProfile (profile); }

    juce::String Config::name (int macro) const
    {
        if (macro >= signatureCount && names[macro - signatureCount].isNotEmpty())
            return names[macro - signatureCount];
        return specFor (parameter (macro)).label;
    }

    void Config::selectProfile (Profile selected)
    {
        profile = selected;
        for (int i = 0; i < signatureCount; ++i) reset (i);
    }

    void Config::reset (int macro) { mappings[macro] = factory (profile, macro); }

    void Config::sanitize()
    {
        profile = static_cast<Profile> (std::clamp (static_cast<int> (profile), 0, static_cast<int> (Profile::count) - 1));
        for (auto& name : names) name = name.trim().substring (0, 32);
        for (auto& list : mappings)
            for (auto& mapping : list) mapping.sanitize();
        random.sanitize();
    }

    void RandomSettings::sanitize() noexcept
    {
        scope = static_cast<Scope> (std::clamp (static_cast<int> (scope), 0, static_cast<int> (Scope::count) - 1));
        amount = mod::bounded (amount, 0, 1, 0.5f);
        intensity = mod::bounded (intensity, 0, 1, 0.5f);
        variation = std::clamp (variation, 0, 2);
    }

    juce::ValueTree saveMappings (const MappingList& mappings)
    {
        juce::ValueTree list (mappingListTag);
        for (const auto& m : mappings)
        {
            if (! canMap (m.destination)) continue;
            juce::ValueTree t (mappingTag);
            t.setProperty ("destination", specFor (m.destination).id, nullptr);
            t.setProperty ("response", static_cast<int> (m.response), nullptr);
            t.setProperty ("depth", m.depth, nullptr);
            t.setProperty ("threshold", m.threshold, nullptr);
            t.setProperty ("minimum", m.minimum, nullptr);
            t.setProperty ("maximum", m.maximum, nullptr);
            t.setProperty ("lower", m.lower, nullptr);
            t.setProperty ("upper", m.upper, nullptr);
            t.setProperty ("bypass", m.bypass, nullptr);
            t.setProperty ("octaves", m.octaves, nullptr);
            if (m.response == Response::custom)
                for (int i = 0; i < m.curve.size; ++i)
                {
                    juce::ValueTree p ("Point");
                    p.setProperty ("x", m.curve.points[i].x, nullptr);
                    p.setProperty ("y", m.curve.points[i].y, nullptr);
                    p.setProperty ("tension", m.curve.points[i].tension, nullptr);
                    t.appendChild (p, nullptr);
                }
            list.appendChild (t, nullptr);
        }
        return list;
    }

    MappingList loadMappings (const juce::ValueTree& tree)
    {
        MappingList mappings;
        int count = 0;
        for (const auto& t : tree)
        {
            if (count == mappingCapacity) break;
            if (! t.hasType (mappingTag)) continue;
            auto m = Mapping::forDestination (mod::findDestination (t["destination"].toString()));
            if (m.destination == P::count) continue;
            m.response = static_cast<Response> (static_cast<int> (t["response"]));
            m.depth = t.getProperty ("depth", m.depth);
            m.threshold = t["threshold"];
            m.minimum = t["minimum"];
            m.maximum = t.getProperty ("maximum", m.maximum);
            m.lower = t.getProperty ("lower", m.lower);
            m.upper = t.getProperty ("upper", m.upper);
            m.bypass = t["bypass"];
            m.octaves = t["octaves"];
            int points = 0;
            for (const auto& p : t)
                if (p.hasType ("Point") && points < mod::Curve::capacity)
                    m.curve.points[points++] = { static_cast<float> (p["x"]), static_cast<float> (p["y"]), static_cast<float> (p["tension"]) };
            if (points >= 2) m.curve.size = points;
            m.sanitize();
            mappings[count++] = m;
        }
        return mappings;
    }

    const juce::Identifier Config::stateType { "SmartMacros" };

    juce::ValueTree Config::save() const
    {
        juce::ValueTree t (stateType);
        t.setProperty ("version", 1, nullptr);
        t.setProperty ("profile", static_cast<int> (profile), nullptr);
        for (int i = 0; i < macroCount; ++i)
        {
            auto list = saveMappings (mappings[i]);
            list.setProperty ("id", specFor (parameter (i)).id, nullptr);
            if (i >= signatureCount) list.setProperty ("name", names[i - signatureCount], nullptr);
            t.appendChild (list, nullptr);
        }
        juce::ValueTree r ("Randomizer");
        r.setProperty ("scope", static_cast<int> (random.scope), nullptr);
        r.setProperty ("seed", static_cast<juce::int64> (random.seed), nullptr);
        r.setProperty ("amount", random.amount, nullptr);
        r.setProperty ("intensity", random.intensity, nullptr);
        r.setProperty ("variation", random.variation, nullptr);
        r.setProperty ("pitch", random.pitch, nullptr);
        r.setProperty ("sub", random.sub, nullptr);
        r.setProperty ("rhythm", random.rhythm, nullptr);
        r.setProperty ("output", random.output, nullptr);
        r.setProperty ("kick", random.kick, nullptr);
        r.setProperty ("sections", static_cast<int> (random.sections.to_ulong()), nullptr);
        for (size_t i = 0; i < parameterCount; ++i)
            if (random.locked[i])
            {
                juce::ValueTree lock ("Lock");
                lock.setProperty ("id", specFor (static_cast<P> (i)).id, nullptr);
                r.appendChild (lock, nullptr);
            }
        t.appendChild (r, nullptr);
        return t;
    }

    Config Config::load (const juce::ValueTree& t)
    {
        Config result;
        if (! t.hasType (stateType) || static_cast<int> (t["version"]) != 1) return result;
        result.selectProfile (static_cast<Profile> (std::clamp (static_cast<int> (t["profile"]), 0, static_cast<int> (Profile::count) - 1)));
        for (int i = 0; i < macroCount; ++i)
        {
            const auto list = t.getChildWithProperty ("id", specFor (parameter (i)).id);
            if (! list.hasType (mappingListTag)) continue;
            result.mappings[i] = loadMappings (list);
            if (i >= signatureCount) result.names[i - signatureCount] = list["name"].toString();
        }
        const auto r = t.getChildWithName ("Randomizer");
        auto& settings = result.random;
        settings.scope = static_cast<Scope> (static_cast<int> (r.getProperty ("scope", static_cast<int> (settings.scope))));
        settings.seed = static_cast<std::uint32_t> (static_cast<juce::int64> (r.getProperty ("seed", static_cast<juce::int64> (settings.seed))));
        settings.amount = r.getProperty ("amount", settings.amount);
        settings.intensity = r.getProperty ("intensity", settings.intensity);
        settings.variation = r.getProperty ("variation", settings.variation);
        settings.pitch = r.getProperty ("pitch", true);
        settings.sub = r.getProperty ("sub", true);
        settings.rhythm = r.getProperty ("rhythm", true);
        settings.output = r.getProperty ("output", true);
        settings.kick = r.getProperty ("kick", true);
        settings.sections = std::bitset<static_cast<int> (Scope::complete)> (static_cast<unsigned> (static_cast<int> (r["sections"])));
        for (const auto& entry : r)
        {
            const auto p = mod::findDestination (entry["id"].toString());
            if (entry.hasType ("Lock") && p != P::count) settings.locked.set (static_cast<size_t> (p));
        }
        result.sanitize();
        return result;
    }
}

#pragma once

#include "SynthParameters.h"
#include "DSP/ModulationCurve.h"
#include <bitset>

namespace reverseghast::smart
{
    constexpr int signatureCount = 9, macroCount = 13, mappingCapacity = 12;
    constexpr Param parameter (int index) noexcept
    {
        return static_cast<Param> (static_cast<int> (Param::macroMass) + index);
    }

    constexpr bool isMacro (Param p) noexcept { return p >= Param::macroMass && p < Param::count; }
    constexpr int indexOf (Param p) noexcept { return static_cast<int> (p) - static_cast<int> (Param::macroMass); }

    enum class Profile { classic, modern, industrial, warehouse, clean, experimental, count };
    enum class Response { linear, exponential, logarithmic, smooth, custom, count };
    enum class Scope { oscillators, reverseEnvelope, pitchEnvelope, distortion, dynamics,
                       modulation, macros, complete, count };

    struct Mapping
    {
        Param destination = Param::count;
        Response response = Response::linear;
        float depth = 1, threshold = 0;
        float minimum = 0, maximum = 0;
        float lower = 0, upper = 0;
        bool bypass = false, octaves = false;
        mod::Curve curve;

        static Mapping forDestination (Param);
        bool sanitize();
        bool active() const noexcept { return destination != Param::count && ! bypass && depth != 0 && maximum > 0; }
        float contribution (float macro, float base) const noexcept;
    };

    using MappingList = std::array<Mapping, mappingCapacity>;

    struct RandomSettings
    {
        Scope scope = Scope::complete;
        float amount = 0.5f, intensity = 0.5f;
        int variation = 0;
        std::uint32_t seed = 2117;
        bool pitch = true, sub = true, rhythm = true, output = true, kick = true;
        std::bitset<parameterCount> locked;
        std::bitset<static_cast<int> (Scope::complete)> sections;
        void sanitize() noexcept;
    };

    struct Config
    {
        Config();
        Profile profile = Profile::classic;
        std::array<MappingList, macroCount> mappings;
        std::array<juce::String, macroCount - signatureCount> names;
        RandomSettings random;

        juce::String name (int macro) const;
        void selectProfile (Profile);
        void reset (int macro);
        void sanitize();
        juce::ValueTree save() const;
        static Config load (const juce::ValueTree&);
        static const juce::Identifier stateType;
    };

    juce::StringArray profileNames();
    juce::StringArray responseNames();
    juce::StringArray scopeNames();
    Scope scopeOf (Param) noexcept;
    bool canMap (Param);
    float limitSum (Param, float base, float contribution) noexcept;
    juce::ValueTree saveMappings (const MappingList&);
    MappingList loadMappings (const juce::ValueTree&);
}

#include "FactoryPatches.h"

namespace reverseghast
{
    namespace
    {
        using P = Param;
        struct Setting { P parameter; float value; };
        struct Patch { const char* name; std::initializer_list<Setting> settings; };

        const Patch patches[] {
            { "Classic Reverse Bass", {} },
            { "Hardtechno Reverse", {
                { P::oscAWave, 4 }, { P::oscAWidth, 34 }, { P::oscALevel, 68 }, { P::oscAVoices, 3 },
                { P::oscADetune, 17 }, { P::oscASpread, 52 }, { P::oscBWave, 5 }, { P::oscBLevel, 12 },
                { P::ampMode, 1 }, { P::ampRiseDiv, 10 }, { P::ampFadeDiv, 13 }, { P::ampCurve, 3 },
                { P::ampSustain, 3 }, { P::filterCutoff, 830 }, { P::filterResonance, 1.2f },
                { P::filterEnvelope, 2.5f }, { P::pitchAmount, -5 }, { P::pitchDuration, 85 }
            } },
            { "Deep Rolling Bass", {
                { P::oscAWave, 1 }, { P::oscALevel, 48 }, { P::oscBWave, 0 }, { P::oscBOctave, -1 },
                { P::oscBLevel, 24 }, { P::subLevel, 28 }, { P::ampRise, 105 }, { P::ampCurve, 2 },
                { P::ampHold, 42 }, { P::ampFade, 110 }, { P::ampSustain, 43 }, { P::ampRelease, 120 },
                { P::pitchAmount, 2 }, { P::pitchDepthB, 35 }, { P::filterCutoff, 520 },
                { P::filterKeytrack, 60 }, { P::voiceMode, 1 }, { P::voiceGlide, 62 }
            } },
            { "Aggressive Pitch Sweep", {
                { P::oscAWave, 3 }, { P::oscALevel, 61 }, { P::oscBWave, 2 }, { P::oscBSemitone, 7 },
                { P::oscBLevel, 23 }, { P::subLevel, 28 }, { P::ampRise, 168 }, { P::ampCurve, 1 },
                { P::ampSustain, 18 }, { P::pitchAmount, -31 }, { P::pitchDelay, 22 },
                { P::pitchDuration, 215 }, { P::pitchCurve, 1 }, { P::pitchDepthB, 78 },
                { P::filterMode, 2 }, { P::filterCutoff, 520 }, { P::filterResonance, 1.4f },
                { P::filterEnvelope, 2.0f }, { P::voiceOutput, -10 }
            } },
            { "Clean Sub Reverse", {
                { P::oscALevel, 0 }, { P::oscBLevel, 0 }, { P::subLevel, 78 }, { P::subFollow, 0 },
                { P::subRise, 245 }, { P::subCurve, 3 }, { P::subSustain, 86 }, { P::subRelease, 140 },
                { P::filterMode, 3 }, { P::voiceOutput, -6 }
            } }
        };
    }

    juce::StringArray factoryPatchNames()
    {
        juce::StringArray names;
        for (const auto& patch : patches)
            names.add (patch.name);
        return names;
    }

    void loadFactoryPatch (juce::AudioProcessorValueTreeState& state, int patchIndex)
    {
        if (! juce::isPositiveAndBelow (patchIndex, static_cast<int> (std::size (patches))))
            return;

        std::array<float, parameterCount> values;
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = specFor (static_cast<Param> (i)).initial;
        for (const auto& setting : patches[patchIndex].settings)
            values[static_cast<size_t> (setting.parameter)] = setting.value;

        for (size_t i = 0; i < values.size(); ++i)
        {
            const auto& spec = specFor (static_cast<Param> (i));
            auto* parameter = state.getParameter (spec.id);
            const auto value = parameter->convertTo0to1 (values[i]);
            if (parameter->getValue() != value)
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (value);
                parameter->endChangeGesture();
            }
        }
    }
}

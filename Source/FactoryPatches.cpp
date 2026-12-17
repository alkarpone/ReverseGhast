#include "FactoryPatches.h"

namespace reverseghast
{
    namespace
    {
        using P = Param;
        using A = dsp::Algorithm;
        constexpr float mode (A algorithm) noexcept { return static_cast<float> (algorithm); }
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
            } },
            { "Classic Hardstyle Reverse", {
                { P::distBypass, 0 }, { P::distOversampling, 2 }, { P::distSubMode, 1 },
                { P::distMidAAlgorithm, mode (A::tube) }, { P::distMidADrive, 14 }, { P::distMidAMix, 74 },
                { P::distMidABypass, 0 }, { P::distMidBBypass, 0 }, { P::distMidBDrive, 3 },
                { P::distMidBMix, 40 }, { P::distLowAAlgorithm, mode (A::tape) }, { P::distLowABypass, 0 },
                { P::distLowAMix, 38 }, { P::distHighABypass, 0 }, { P::distHighADrive, 12 },
                { P::distPlacement, 1 }, { P::distTrim, -4 }, { P::ampRise, 190 }, { P::pitchAmount, -3 }
            } },
            { "Industrial Reverse", {
                { P::distBypass, 0 }, { P::distOversampling, 2 }, { P::distSubMode, 1 },
                { P::oscAWave, 4 }, { P::oscAWidth, 32 }, { P::oscBWave, 5 }, { P::oscBLevel, 16 },
                { P::distMidAAlgorithm, mode (A::wavefold) }, { P::distMidAShape, 67 }, { P::distMidADrive, 19 },
                { P::distMidABypass, 0 }, { P::distMidAMix, 73 }, { P::distMidBAlgorithm, mode (A::asymmetric) },
                { P::distMidBBypass, 0 }, { P::distMidBBias, 14 }, { P::distHighAAlgorithm, mode (A::crush) },
                { P::distHighABypass, 0 }, { P::distHighAShape, 82 }, { P::distHighADrive, 13 },
                { P::distPostHs, 1 }, { P::distPostHsGain, -3 }, { P::distTrim, -5 }
            } },
            { "Dark Warehouse", {
                { P::distBypass, 0 }, { P::distOversampling, 1 }, { P::distSubMode, 1 }, { P::distHighHz, 1400 },
                { P::distPreLp, 1 }, { P::distPreLpHz, 2200 }, { P::distPostHs, 1 }, { P::distPostHsGain, -8 },
                { P::distLowAAlgorithm, mode (A::tape) }, { P::distLowABypass, 0 }, { P::distLowADrive, 7 },
                { P::distLowAMix, 33 }, { P::distMidAAlgorithm, mode (A::diode) }, { P::distMidABypass, 0 },
                { P::distMidADrive, 16 }, { P::distMidABias, -12 }, { P::distTrim, -2 },
                { P::filterCutoff, 1400 }, { P::ampRise, 285 }, { P::ampCurve, 3 }
            } },
            { "Massive Sub", {
                { P::distBypass, 0 }, { P::distOversampling, 2 }, { P::distSubMode, 2 },
                { P::subLevel, 63 }, { P::distSubHz, 115 }, { P::distSubSat, 12 }, { P::distSubLevel, -1.5f },
                { P::distLowAAlgorithm, mode (A::tube) }, { P::distLowABypass, 0 }, { P::distLowAMix, 42 },
                { P::distMidAAlgorithm, mode (A::polynomial) }, { P::distMidABypass, 0 }, { P::distMidADrive, 11 },
                { P::distMidAMix, 60 }, { P::oscBLevel, 15 }, { P::ampRise, 235 }, { P::distTrim, -4 }
            } },
            { "Harmonic Grinder", {
                { P::distBypass, 0 }, { P::distOversampling, 2 }, { P::distSubMode, 1 },
                { P::distPlacement, 1 }, { P::distLowHz, 160 }, { P::distHighHz, 2700 },
                { P::distMidAAlgorithm, mode (A::sine) }, { P::distMidABypass, 0 }, { P::distMidADrive, 12 },
                { P::distMidABias, 10 }, { P::distMidBAlgorithm, mode (A::hard) }, { P::distMidBBypass, 0 },
                { P::distMidBShape, 37 }, { P::distHighAAlgorithm, mode (A::foldback) },
                { P::distHighABypass, 0 }, { P::distHighAMix, 52 }, { P::distHighADrive, 14 },
                { P::distPreMid, 1 }, { P::distPreMidGain, 4 }, { P::distTrim, -4 }
            } },
            { "Extreme Destruction", {
                { P::distBypass, 0 }, { P::distOversampling, 3 }, { P::distSubMode, 2 },
                { P::oscAWave, 3 }, { P::oscBWave, 5 }, { P::oscBLevel, 20 }, { P::filterCutoff, 5300 },
                { P::distMidAAlgorithm, mode (A::foldback) }, { P::distMidABypass, 0 }, { P::distMidADrive, 23 },
                { P::distMidBAlgorithm, mode (A::asymmetric) }, { P::distMidBBypass, 0 }, { P::distMidBBias, 25 },
                { P::distHighAAlgorithm, mode (A::reduce) }, { P::distHighABypass, 0 }, { P::distHighAShape, 75 },
                { P::distHighAMix, 68 }, { P::distGlobalAlgorithm, mode (A::hard) }, { P::distGlobalBypass, 0 },
                { P::distGlobalDrive, 9 }, { P::distGlobalMix, 35 }, { P::distAuto, 1 }, { P::distMax, 3 },
                { P::distTrim, -5 }, { P::ampRise, 165 }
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

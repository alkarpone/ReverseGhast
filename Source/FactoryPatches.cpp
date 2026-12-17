#include "FactoryPatches.h"
#include "PluginProcessor.h"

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
            } },
            { "Warehouse Pressure", {
                { P::distBypass, 0 }, { P::distOversampling, 1 }, { P::distSubMode, 1 },
                { P::distMidAAlgorithm, mode (A::tape) }, { P::distMidABypass, 0 }, { P::distMidADrive, 9 },
                { P::eqBypass, 0 }, { P::eq3Enable, 1 }, { P::eq3Gain, 2.5f },
                { P::mbBypass, 0 }, { P::mbLBypass, 1 }, { P::mbMThreshold, -24 }, { P::mbMMix, 65 },
                { P::glBypass, 0 }, { P::glThreshold, -21 }, { P::glMix, 58 }, { P::glMakeup, 2 },
                { P::liBypass, 0 }, { P::liCeiling, -1.5f }, { P::voiceOutput, -10 }
            } },
            { "Industrial Mass", {
                { P::oscAWave, 4 }, { P::oscBWave, 5 }, { P::oscBLevel, 16 }, { P::filterCutoff, 1700 },
                { P::distBypass, 0 }, { P::distOversampling, 2 }, { P::distSubMode, 2 },
                { P::distMidAAlgorithm, mode (A::wavefold) }, { P::distMidABypass, 0 }, { P::distMidADrive, 13 },
                { P::eqBypass, 0 }, { P::eq4Enable, 1 }, { P::eq4Dynamic, 1 }, { P::eq4Threshold, -30 },
                { P::resBypass, 0 }, { P::resAmount, 34 }, { P::resMax, 4 },
                { P::clBypass, 0 }, { P::clMode, 2 }, { P::clInput, 5 }, { P::clThreshold, -9 },
                { P::liBypass, 0 }, { P::voiceOutput, -14 }
            } },
            { "Clean Heavy Reverse", {
                { P::oscAWave, 1 }, { P::oscBLevel, 15 }, { P::subLevel, 52 }, { P::ampRise, 225 },
                { P::eqBypass, 0 }, { P::eq2Enable, 1 }, { P::eq2Type, 1 }, { P::eq2Gain, 2 },
                { P::trBypass, 0 }, { P::trMode, 1 }, { P::trAttack, 38 }, { P::trSustain, -22 },
                { P::trSensitivity, 65 }, { P::imBypass, 0 }, { P::imMono, 155 },
                { P::liBypass, 0 }, { P::liCeiling, -1.5f }, { P::voiceOutput, -9 }
            } },
            { "Dark Harmonics", {
                { P::oscAWave, 3 }, { P::oscBWave, 1 }, { P::filterCutoff, 950 }, { P::ampRise, 245 },
                { P::eqBypass, 0 }, { P::eq6Enable, 1 }, { P::eq6Type, 2 }, { P::eq6Gain, -6.5f },
                { P::eq3Enable, 1 }, { P::eq3Dynamic, 1 }, { P::eq3Direction, 1 }, { P::eq3Range, 3.5f },
                { P::exBypass, 0 }, { P::exCharacter, 0 }, { P::exLow, 270 }, { P::exHigh, 2100 },
                { P::exDrive, 15 }, { P::exAmount, 49 }, { P::exTone, 2900 },
                { P::glBypass, 0 }, { P::glMix, 32 }, { P::liBypass, 0 }, { P::voiceOutput, -10 }
            } },
            { "Wide Destruction", {
                { P::oscAVoices, 5 }, { P::oscADetune, 15 }, { P::oscASpread, 74 }, { P::filterCutoff, 2900 },
                { P::distBypass, 0 }, { P::distOversampling, 2 }, { P::distSubMode, 1 },
                { P::distMidAAlgorithm, mode (A::tube) }, { P::distMidABypass, 0 }, { P::distMidADrive, 10 },
                { P::imBypass, 0 }, { P::imMono, 160 }, { P::imMid, 122 }, { P::imHigh, 142 }, { P::imDecor, 23 },
                { P::clBypass, 0 }, { P::clMode, 0 }, { P::clThreshold, -8 }, { P::clMix, 78 },
                { P::liBypass, 0 }, { P::voiceOutput, -6 }
            } },
            { "Controlled Overdrive", {
                { P::distBypass, 0 }, { P::distOversampling, 1 }, { P::distSubMode, 1 },
                { P::distMidAAlgorithm, mode (A::soft) }, { P::distMidABypass, 0 }, { P::distMidADrive, 11 },
                { P::eqBypass, 0 }, { P::eq4Enable, 1 }, { P::eq4Dynamic, 1 }, { P::eq4Threshold, -27 },
                { P::eq4Range, 4 }, { P::glBypass, 0 }, { P::glThreshold, -23 }, { P::glMix, 56 },
                { P::trBypass, 0 }, { P::trAttack, 15 }, { P::trSustain, 25 },
                { P::clBypass, 0 }, { P::clCurve, 65 }, { P::clThreshold, -8 }, { P::clInput, 4 },
                { P::liBypass, 0 }, { P::liAhead, 5 }, { P::voiceOutput, -13 }
            } },
            { "Classic Offbeat Reverse", {
                { P::kTrigger, 3 }, { P::kRoute, 3 }, { P::kPreviewTrigger, 1 },
                { P::kBypass, 0 }, { P::kTime, 1 }, { P::kAttack, 1 }, { P::kHold, 9 }, { P::kRecovery, 33 },
                { P::kFade, 2 }, { P::ampDelay, 85 }, { P::ampRise, 190 }, { P::kLevel, -19 }
            } },
            { "Tight Hardstyle", {
                { P::kTrigger, 3 }, { P::kRoute, 3 }, { P::kPreviewTrigger, 1 }, { P::kPitchDecay, 19 },
                { P::kEndHz, 53 }, { P::kAmpDecay, 90 }, { P::kClick, 43 }, { P::kLevel, -17 },
                { P::kBypass, 0 }, { P::kHold, 22 }, { P::kRecovery, 108 }, { P::kCurve, 4 },
                { P::distBypass, 0 }, { P::distMidABypass, 0 }, { P::distMidADrive, 8 }
            } },
            { "Adaptive Warehouse", {
                { P::kTrigger, 3 }, { P::kRoute, 3 }, { P::kPreviewTrigger, 1 }, { P::kEndHz, 44 }, { P::kAmpDecay, 235 },
                { P::kBypass, 0 }, { P::kHold, 35 }, { P::kRecovery, 145 }, { P::kAdaptive, 1 },
                { P::kAdaptAmt, 82 }, { P::kAdaptMin, 70 }, { P::kAdaptMax, 355 }, { P::kTail, -36 },
                { P::filterCutoff, 1400 }, { P::kLevel, -13 }
            } },
            { "Sub Only Ducking", {
                { P::kTrigger, 3 }, { P::kRoute, 2 }, { P::kPreviewTrigger, 1 }, { P::kBypass, 0 },
                { P::kTarget, 2 }, { P::kDepth, 95 }, { P::kHold, 55 }, { P::kRecovery, 190 },
                { P::subLevel, 58 }, { P::distSubMode, 1 }, { P::kLevel, -14 }
            } },
            { "Industrial Kick and Bass", {
                { P::kTrigger, 3 }, { P::kRoute, 3 }, { P::kPreviewTrigger, 1 }, { P::kEndHz, 47 },
                { P::kDrive, 15 }, { P::kClick, 48 }, { P::kLevel, -19 }, { P::kBandBypass, 0 },
                { P::kLowHz, 140 }, { P::kHighHz, 1200 }, { P::kLowDepth, 91 }, { P::kMidDepth, 38 },
                { P::kHighBypass, 1 }, { P::kLowThreshold, -41 }, { P::kMidThreshold, -36 },
                { P::distBypass, 0 }, { P::distMidABypass, 0 }, { P::distMidAAlgorithm, mode (A::wavefold) },
                { P::distMidADrive, 11 }, { P::clBypass, 0 }, { P::liBypass, 0 }
            } },
            { "Long Tail Reverse", {
                { P::kTrigger, 3 }, { P::kRoute, 3 }, { P::kPreviewTrigger, 1 }, { P::kEndHz, 39 },
                { P::kAmpDecay, 380 }, { P::kClick, 15 }, { P::kLevel, -20 }, { P::kBypass, 0 },
                { P::kHold, 90 }, { P::kRecovery, 325 }, { P::kCurve, 1 }, { P::kFade, 32 },
                { P::ampDelay, 120 }, { P::ampRise, 320 }, { P::ampSustain, 79 }
            } },
            { "Pulsating Reverse", {
                { P::oscAWave, 4 }, { P::filterCutoff, 1500 }, { P::voiceOutput, -14 },
                { P::ampSustain, 65 }, { P::oscALevel, 45 }, { P::liBypass, 0 }
            } },
            { "Industrial Movement", {
                { P::distBypass, 0 }, { P::distMidABypass, 0 }, { P::distMidAAlgorithm, mode (A::wavefold) },
                { P::distMidADrive, 14 }, { P::voiceOutput, -15 }, { P::ampSustain, 58 },
                { P::imBypass, 0 }, { P::oscAVoices, 3 }, { P::oscASpread, 52 }, { P::liBypass, 0 }
            } },
            { "Chaotic Grinder", {
                { P::distBypass, 0 }, { P::distMidABypass, 0 }, { P::distMidAAlgorithm, mode (A::wavefold) },
                { P::distMidADrive, 16 }, { P::distMidAShape, 45 }, { P::filterCutoff, 2400 },
                { P::voiceOutput, -16 }, { P::ampSustain, 55 }, { P::liBypass, 0 }
            } },
            { "Evolving Warehouse", {
                { P::oscAVoices, 5 }, { P::oscASpread, 65 }, { P::imBypass, 0 }, { P::exBypass, 0 },
                { P::ampSustain, 60 }, { P::filterCutoff, 1100 }, { P::voiceOutput, -15 }, { P::liBypass, 0 }
            } },
            { "Rhythmic Distortion", {
                { P::distBypass, 0 }, { P::distMidABypass, 0 }, { P::distMidAAlgorithm, mode (A::wavefold) },
                { P::distMidADrive, 13 }, { P::kTrigger, 3 }, { P::kRoute, 2 }, { P::kPreviewTrigger, 1 },
                { P::kBypass, 0 }, { P::kRecovery, 190 }, { P::ampSustain, 64 }, { P::voiceOutput, -15 }, { P::liBypass, 0 }
            } },
            { "Neuro Reverse", {
                { P::oscAWave, 4 }, { P::oscAVoices, 3 }, { P::oscASpread, 50 }, { P::filterCutoff, 950 },
                { P::filterResonance, 1.8f }, { P::ampSustain, 65 }, { P::distBypass, 0 },
                { P::distMidABypass, 0 }, { P::distMidAAlgorithm, mode (A::wavefold) }, { P::distMidADrive, 9 },
                { P::exBypass, 0 }, { P::imBypass, 0 }, { P::voiceOutput, -17 }, { P::liBypass, 0 }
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

    void loadFactoryPatch (PluginProcessor& processor, int patchIndex)
    {
        if (! juce::isPositiveAndBelow (patchIndex, static_cast<int> (std::size (patches))))
            return;
        loadFactoryPatch (processor.parameterState(), patchIndex);
        processor.kickBass().samples().load ({});
        mod::Config config;
        auto& s = config.sources;
        const auto route = [&] (int source, P target, float depth, mod::Polarity polarity = mod::Polarity::native)
        {
            mod::Route r;
            r.source = source;
            r.destination = target;
            r.depth = depth;
            r.polarity = polarity;
            config.add (r);
        };
        switch (patchIndex - (static_cast<int> (std::size (patches)) - 6))
        {
            case 0:
                s.lfos[0].rate = { 2, true, 8 };
                s.lfos[0].waveform = mod::triangle;
                route (0, P::oscAWidth, 0.6f);
                route (0, P::filterCutoff, 0.36f);
                route (0, P::oscALevel, 0.23f);
                break;
            case 1:
                s.lfos[0].waveform = mod::sawDown;
                s.lfos[0].rate.hz = 1.7f;
                s.lfos[0].smoothing = 8;
                s.sequences[0].count = 5;
                s.sequences[0].order = mod::pingPong;
                s.sequences[0].pattern = {{ { 0.1f }, { -0.5f }, { 0.9f }, { -0.2f }, { 0.7f } }};
                route (0, P::distMidADrive, 0.62f);
                route (mod::stepFirst, P::imWidth, 0.35f);
                break;
            case 2:
                s.randoms[0].mode = mod::smooth;
                s.randoms[0].rate.hz = 6;
                s.randoms[0].seed = 49121;
                s.randoms[0].retrigger = true;
                s.randoms[1].mode = mod::walk;
                s.randoms[1].rate.hz = 32;
                route (mod::randomFirst, P::distMidAShape, 0.68f);
                route (mod::randomFirst + 1, P::filterCutoff, 0.76f);
                route (mod::randomFirst, P::oscBFine, 0.12f);
                break;
            case 3:
                s.lfos[0].waveform = mod::custom;
                s.lfos[0].rate.hz = 0.22f;
                s.lfos[0].curve.points[1] = { 0.71f, 1, -0.5f };
                s.envelopes[0].mode = mod::breakpoint;
                s.envelopes[0].duration = 3700.0f;
                s.envelopes[0].loop = true;
                s.envelopes[0].curve.points[2].y = 0.0f;
                route (0, P::imWidth, 0.35f);
                route (mod::envelopeFirst, P::exAmount, 0.52f);
                route (mod::envelopeFirst, P::filterCutoff, 0.42f);
                break;
            case 4:
                s.sequences[0].count = 4;
                s.sequences[0].trigger = mod::midi;
                s.sequences[0].swing = 0.15f;
                s.sequences[0].glide = 0.2f;
                s.sequences[0].pattern = {{ { 1 }, { -0.5f }, { 0.7f }, { 0.2f } }};
                s.followers[0].tap = static_cast<int> (mod::Tap::preview);
                s.followers[0].normalization = 0.15f;
                route (mod::stepFirst, P::distMidADrive, 0.7f);
                route (mod::stepFirst, P::kRecovery, 0.28f);
                route (mod::followerFirst, P::kDepth, -0.45f);
                break;
            case 5:
                s.envelopes[0].mode = mod::stages;
                s.envelopes[0].holdTime = 20;
                s.envelopes[0].tension = -0.4f;
                s.lfos[0].waveform = mod::pulse;
                s.lfos[0].width = 0.28f;
                s.lfos[0].rate = { 1, true, 9 };
                route (mod::envelopeFirst, P::filterCutoff, 0.7f);
                route (0, P::oscAWidth, 0.29f);
                route (0, P::exDrive, 0.45f);
                route (mod::midiFirst + mod::wheel, P::imWidth, 0.55f);
                break;
            default: break;
        }
        processor.modulationEngine().replace (config, true);
    }
}
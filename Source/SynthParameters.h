#pragma once

#include "DSP/SynthTypes.h"
#include "DSP/DistortionEngine.h"
#include "DSP/LoudnessSettings.h"
#include "DSP/KickSettings.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace reverseghast
{
    enum class Param
    {
        oscAWave,
        oscALevel,
        oscAOctave,
        oscASemitone,
        oscAFine,
        oscAPhase,
        oscAReset,
        oscARetrigger,
        oscAWidth,
        oscAVoices,
        oscADetune,
        oscASpread,

        oscBWave,
        oscBLevel,
        oscBOctave,
        oscBSemitone,
        oscBFine,
        oscBPhase,
        oscBReset,
        oscBRetrigger,
        oscBWidth,
        oscBVoices,
        oscBDetune,
        oscBSpread,

        subWave,
        subLevel,
        subOctave,
        subPhase,
        subReset,
        subFollow,
        subRise,
        subCurve,
        subSustain,
        subRelease,

        ampMode,
        ampDelay,
        ampDelayDiv,
        ampRise,
        ampRiseDiv,
        ampCurve,
        ampHold,
        ampHoldDiv,
        ampFade,
        ampFadeDiv,
        ampSustain,
        ampRelease,
        ampReleaseDiv,
        ampRetrigger,

        pitchAmount,
        pitchMode,
        pitchDelay,
        pitchDelayDiv,
        pitchDuration,
        pitchDurationDiv,
        pitchCurve,
        pitchDepthA,
        pitchDepthB,
        pitchDepthSub,

        filterMode,
        filterCutoff,
        filterResonance,
        filterKeytrack,
        filterEnvelope,

        voiceMode,
        voicePriority,
        voiceVelocity,
        voiceGlideMode,
        voiceGlide,
        voiceOutput,

        distBypass,
        distOversampling,
        distPlacement,
        distLowHz,
        distHighHz,
        distTrim,
        distAuto,
        distStrength,
        distSpeed,
        distMax,
        distLowInput,
        distLowOutput,
        distLowSolo,
        distLowMute,
        distLowBypass,
        distLowAAlgorithm,
        distLowADrive,
        distLowAShape,
        distLowABias,
        distLowAMix,
        distLowAOutput,
        distLowABypass,
        distLowBAlgorithm,
        distLowBDrive,
        distLowBShape,
        distLowBBias,
        distLowBMix,
        distLowBOutput,
        distLowBBypass,
        distMidInput,
        distMidOutput,
        distMidSolo,
        distMidMute,
        distMidBypass,
        distMidAAlgorithm,
        distMidADrive,
        distMidAShape,
        distMidABias,
        distMidAMix,
        distMidAOutput,
        distMidABypass,
        distMidBAlgorithm,
        distMidBDrive,
        distMidBShape,
        distMidBBias,
        distMidBMix,
        distMidBOutput,
        distMidBBypass,
        distHighInput,
        distHighOutput,
        distHighSolo,
        distHighMute,
        distHighBypass,
        distHighAAlgorithm,
        distHighADrive,
        distHighAShape,
        distHighABias,
        distHighAMix,
        distHighAOutput,
        distHighABypass,
        distHighBAlgorithm,
        distHighBDrive,
        distHighBShape,
        distHighBBias,
        distHighBMix,
        distHighBOutput,
        distHighBBypass,
        distSubMode,
        distSubHz,
        distSubLevel,
        distSubSat,
        distOverlap,
        distGlobalAlgorithm,
        distGlobalDrive,
        distGlobalShape,
        distGlobalBias,
        distGlobalMix,
        distGlobalOutput,
        distGlobalBypass,
        distPreHp,
        distPreHpHz,
        distPreLp,
        distPreLpHz,
        distPreLs,
        distPreLsHz,
        distPreLsGain,
        distPreMid,
        distPreMidHz,
        distPreMidGain,
        distPreMidQ,
        distPreHs,
        distPreHsHz,
        distPreHsGain,
        distPostLs,
        distPostLsHz,
        distPostLsGain,
        distPostMid,
        distPostMidHz,
        distPostMidGain,
        distPostMidQ,
        distPostHs,
        distPostHsHz,
        distPostHsGain,
#define LP_NUM(N, ...) N,
#define LP_TOGGLE(N, ...) N,
#define LP_CHOICE(N, ...) N,
#include "LoudnessParameterList.inc"
#include "KickParameterList.inc"
#undef LP_NUM
#undef LP_TOGGLE
#undef LP_CHOICE
        macroMass, macroRage, macroSubForce, macroGrind, macroPressure,
        macroWidth, macroDarkness, macroPunch, macroDestruct,
        macroUser1, macroUser2, macroUser3, macroUser4,
        count
    };

    enum class ControlGroup { oscA, oscB, sub, amp, pitch, filter, voice, distortion, distLow, distMid, distHigh, distSub, distGlobal, distPre, distPost,
        eq, eq1, eq2, eq3, eq4, eq5, eq6, eq7, eq8,
        dyn1, dyn2, dyn3, dyn4, dyn5, dyn6, dyn7, dyn8,
        resonance, multiband, mbL, mbM, mbH, transient, glue, exciter, imager, clipper, limiter,
        kDetect, kShape, kCurve, kAdaptive, kBands, kLow, kMid, kHigh, kSpectrum, kPhase, kPreview, kSample, macro };
    enum class ControlKind
    {
        number, wave, subWave, toggle, curve, time, division, filter, voice, priority, glide,
        algorithm, oversampling, placement, subMode, eqType, eqSlope, eqChannel,
        direction, detection, resonanceMode, transientMode, harmonics, clipMode,
        kickTrigger, kickTiming, kickDetector, kickCurve, kickBandCurve, kickRestart, kickTarget,
        kickBandSource, kickRoute, kickPreviewTrigger, kickSound
    };

    struct ParamSpec
    {
        ControlGroup group;
        const char* id;
        const char* label;
        ControlKind kind;
        float initial;
        const char* unit = "";
        float min = 0.0f, max = 0.0f, step = 0.0f, centre = 0.0f;
    };

    constexpr size_t parameterCount = static_cast<size_t> (Param::count);
    const ParamSpec& specFor (Param) noexcept;
    const char* groupName (ControlGroup) noexcept;
    juce::StringArray choicesFor (ControlKind);
    juce::AudioProcessorValueTreeState::ParameterLayout makeParameterLayout();
    juce::ValueTree completeParameterState (juce::ValueTree);
    void applyParameterValues (juce::AudioProcessorValueTreeState&, const std::array<float, parameterCount>&);

    namespace mod { class Engine; }

    class ParameterReader
    {
    public:
        explicit ParameterReader (juce::AudioProcessorValueTreeState&);
        float read (Param) const noexcept;
        float readBase (Param) const noexcept;
        ParameterReader withModulation (const mod::Engine& engine) const noexcept
        {
            auto reader = *this;
            reader.modulation = &engine;
            return reader;
        }
        dsp::VoiceSettings voiceSettings() const noexcept;
        dsp::DistortionSettings distortionSettings() const noexcept;
        dsp::LoudnessSettings loudnessSettings() const noexcept;
        dsp::EqSettings eqSettings() const noexcept;
        dsp::AdvancedClipSettings clipSettings() const noexcept;
        dsp::KickSettings kickSettings() const noexcept;

    private:
        std::array<const std::atomic<float>*, parameterCount> raw {};
        const mod::Engine* modulation = nullptr;
    };
}

#pragma once

#include "DSP/SynthTypes.h"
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
        count
    };

    enum class ControlGroup { oscA, oscB, sub, amp, pitch, filter, voice };
    enum class ControlKind { number, wave, subWave, toggle, curve, time, division, filter, voice, priority, glide };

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

    class ParameterReader
    {
    public:
        explicit ParameterReader (juce::AudioProcessorValueTreeState&);
        float read (Param) const noexcept;
        dsp::VoiceSettings voiceSettings() const noexcept;

    private:
        std::array<const std::atomic<float>*, parameterCount> raw {};
    };
}

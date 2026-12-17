#pragma once

#include "Oscillator.h"
#include "SynthEnvelopes.h"
#include "SynthFilter.h"

namespace reverseghast::dsp
{
    struct VoiceFrame
    {
        Stereo main;
        float sub = 0.0f;
        float outputGain = 0.0f;
        Stereo preEnvelope;
        float envelope = 0.0f;
        float subEnvelope = 0.0f;
        float motion = 0.0f, fundamental = 0.0f;
        Stereo oscillatorTap;
    };

    class MonoVoice
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const VoiceSettings&, double bpm) noexcept;
        void handleMidi (const std::uint8_t* bytes, int size) noexcept;
        void setRhythmic (bool) noexcept;
        void pauseRhythm (bool clearNotes) noexcept;
        void triggerRhythm() noexcept;
        float midiFundamental() const noexcept { return activeNote >= 0 ? midiHz : 0.0f; }
        int selectedNote() const noexcept { return activeNote; }
        int selectedChannel() const noexcept { return voiceChannel; }
        float selectedVelocity() const noexcept { return activeNote >= 0 ? held[static_cast<size_t> (activeNote)].velocity : 0.0f; }
        VoiceFrame next (const VoiceModulation& = {}) noexcept;
        float envelopeValue() const noexcept { return amplitude.current(); }

    private:
        static constexpr int keysPerChannel = 128;
        static constexpr int channels = 16;
        struct HeldNote
        {
            std::uint64_t order = 0;
            unsigned count = 0;
            float velocity = 0.0f;
        };

        int chooseNote() const noexcept;
        void selectNote (int noteIndex, bool repeated = false, bool panic = false) noexcept;
        void noteOn (int index, float velocity) noexcept;
        void noteOff (int index) noexcept;
        void allNotesOff (int channel, bool panic) noexcept;

        std::array<HeldNote, keysPerChannel * channels> held;
        std::uint64_t pressOrder = 0;
        int activeNote = -1, voiceChannel = -1;
        bool hasPreviousPitch = false, configured = false;
        double rate = 44100.0;
        float midiHz = 0.0f;
        VoiceSettings settings;

        Oscillator oscA { 0x92e6a51du }, oscB { 0x561d03f9u }, sub { 0x1b8c2f07u };
        ReverseEnvelope amplitude, subAmplitude;
        PitchEnvelope pitchEnvelope;
        SynthFilter filter;
        juce::SmoothedValue<float> notePitch, velocity, velocitySensitivity, master;
        juce::SmoothedValue<float> pitchAmount, depthA, depthB, depthSub, transition;
        VoiceFrame lastFrame, correction;
        bool needsBridge = false, rhythmic = false, rhythmStarted = false;
    };
}

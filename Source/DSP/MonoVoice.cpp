#include "MonoVoice.h"

namespace reverseghast::dsp
{
    void MonoVoice::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        oscA.prepare (rate);
        oscB.prepare (rate);
        sub.prepare (rate);
        amplitude.prepare (rate);
        subAmplitude.prepare (rate);
        pitchEnvelope.prepare (rate);
        filter.prepare (rate);
        for (auto* ramp : { &velocity, &velocitySensitivity, &master, &pitchAmount, &depthA, &depthB, &depthSub })
            ramp->reset (rate, 0.005);
        transition.reset (rate, 0.0025);
        reset();
    }

    void MonoVoice::reset() noexcept
    {
        held.fill ({});
        pressOrder = 0;
        activeNote = voiceChannel = -1;
        hasPreviousPitch = configured = needsBridge = false;
        rhythmic = rhythmStarted = false;
        oscA.reset();
        oscB.reset();
        sub.reset();
        amplitude.reset();
        subAmplitude.reset();
        pitchEnvelope.reset();
        filter.reset();
        notePitch.setCurrentAndTargetValue (48.0f);
        velocity.setCurrentAndTargetValue (1.0f);
        transition.setCurrentAndTargetValue (0.0f);
        lastFrame = correction = {};
    }

    void MonoVoice::configure (const VoiceSettings& nextSettings, double bpm) noexcept
    {
        const auto priorityChanged = configured && settings.priority != nextSettings.priority;
        settings = nextSettings;
        oscA.configure (settings.oscillatorA);
        oscB.configure (settings.oscillatorB);
        sub.configure (settings.sub);
        amplitude.configure (settings.amplitude, bpm);
        subAmplitude.configure (settings.subAmplitude, bpm);
        pitchEnvelope.configure (settings.pitch, bpm);
        filter.configure (settings.filter);

        const auto set = [this] (auto& ramp, float target)
        {
            if (configured)
                ramp.setTargetValue (target);
            else
                ramp.setCurrentAndTargetValue (target);
        };
        set (velocitySensitivity, settings.velocitySensitivity);
        set (master, settings.outputGain);
        set (pitchAmount, settings.pitch.amount);
        set (depthA, settings.pitch.depthA);
        set (depthB, settings.pitch.depthB);
        set (depthSub, settings.pitch.depthSub);
        configured = true;

        if (priorityChanged)
            selectNote (chooseNote());
    }

    int MonoVoice::chooseNote() const noexcept
    {
        auto best = -1;
        for (int index = 0; index < static_cast<int> (held.size()); ++index)
        {
            const auto& candidate = held[static_cast<size_t> (index)];
            if (candidate.count == 0)
                continue;
            if (best < 0)
            {
                best = index;
                continue;
            }

            const auto pitch = index % keysPerChannel;
            const auto bestPitch = best % keysPerChannel;
            const auto moreRecent = candidate.order > held[static_cast<size_t> (best)].order;
            const auto preferPitch = settings.priority == Priority::low ? pitch < bestPitch : pitch > bestPitch;
            if (settings.priority == Priority::last ? moreRecent : (preferPitch || (pitch == bestPitch && moreRecent)))
                best = index;
        }
        return best;
    }

    void MonoVoice::selectNote (int noteIndex, bool repeated, bool panic) noexcept
    {
        if (noteIndex == activeNote && ! repeated && ! panic)
            return;

        const auto overlapping = activeNote >= 0;
        activeNote = noteIndex;
        if (activeNote < 0)
        {
            if (panic)
            {
                amplitude.reset();
                subAmplitude.reset();
                pitchEnvelope.reset();
                needsBridge = true;
            }
            else
            {
                amplitude.release();
                subAmplitude.release();
            }
            return;
        }

        voiceChannel = activeNote / keysPerChannel;
        const auto& note = held[static_cast<size_t> (activeNote)];
        velocity.setTargetValue (note.velocity);
        if (! overlapping && amplitude.isIdle() && subAmplitude.isIdle())
            velocity.setCurrentAndTargetValue (note.velocity);

        const auto nextPitch = static_cast<float> (activeNote % keysPerChannel);
        midiHz = 440.0f * std::exp2 ((nextPitch - 69.0f) / 12.0f);
        const auto gliding = hasPreviousPitch && (settings.glideMode == GlideMode::always
                             || (settings.glideMode == GlideMode::legato && overlapping))
                             && settings.glideMs > 0.0f;
        if (gliding)
        {
            const auto current = notePitch.getCurrentValue();
            if (nextPitch != notePitch.getTargetValue())
            {
                notePitch.reset (rate, settings.glideMs * 0.001);
                notePitch.setCurrentAndTargetValue (current);
                notePitch.setTargetValue (nextPitch);
            }
        }
        else
        {
            notePitch.setCurrentAndTargetValue (nextPitch);
        }
        hasPreviousPitch = true;

        if (! rhythmic && (! settings.legato || ! overlapping))
        {
            oscA.retrigger (overlapping);
            oscB.retrigger (overlapping);
            sub.retrigger (overlapping);
            if (! overlapping || settings.amplitude.restartOnOverlap)
                amplitude.trigger();
            if (! overlapping || settings.subAmplitude.restartOnOverlap)
                subAmplitude.trigger();
            pitchEnvelope.trigger();
        }

        // A short, smooth correction joins the old output to the new voice state.
        // The note event, oscillator reset and envelope trigger still occur on this sample.
        needsBridge = true;
    }

    void MonoVoice::noteOn (int index, float noteVelocity) noexcept
    {
        auto& note = held[static_cast<size_t> (index)];
        note.count = rhythmic ? 1u : std::min (note.count + 1u, 65535u);
        note.order = ++pressOrder;
        note.velocity = noteVelocity;
        const auto selected = chooseNote();
        selectNote (selected, selected == index && activeNote == index);
    }

    void MonoVoice::noteOff (int index) noexcept
    {
        auto& note = held[static_cast<size_t> (index)];
        if (note.count > 0)
            --note.count;
        if (index == activeNote && note.count == 0)
            selectNote (chooseNote());
    }

    void MonoVoice::allNotesOff (int channel, bool panic) noexcept
    {
        auto first = held.begin() + channel * keysPerChannel;
        std::fill_n (first, keysPerChannel, HeldNote {});
        if (voiceChannel == channel && (activeNote >= 0 || panic))
            selectNote (chooseNote(), false, panic);
    }

    void MonoVoice::handleMidi (const std::uint8_t* bytes, int size) noexcept
    {
        // Inspect short MIDI messages in place. Creating a MidiMessage for arbitrary
        // input would allocate for long system-exclusive messages.
        if (size != 3 || bytes[1] >= 128 || bytes[2] >= 128)
            return;

        const auto channel = bytes[0] & 0x0f;
        const auto index = channel * keysPerChannel + bytes[1];
        switch (bytes[0] & 0xf0)
        {
            case 0x90:
                if (bytes[2] > 0)
                    noteOn (index, static_cast<float> (bytes[2]) / 127.0f);
                else
                    noteOff (index);
                break;
            case 0x80:
                noteOff (index);
                break;
            case 0xb0:
                if (bytes[1] == 123 || bytes[1] == 120)
                    allNotesOff (channel, bytes[1] == 120);
                break;
            default:
                break;
        }
    }

    void MonoVoice::setRhythmic (bool useRhythm) noexcept
    {
        if (rhythmic == useRhythm)
            return;
        rhythmic = useRhythm;
        rhythmStarted = false;
        if (rhythmic)
            pauseRhythm (false);
        else if (activeNote >= 0)
            triggerRhythm();
    }

    void MonoVoice::pauseRhythm (bool clearNotes) noexcept
    {
        if (clearNotes)
        {
            held.fill ({});
            activeNote = voiceChannel = -1;
        }
        amplitude.release();
        subAmplitude.release();
        rhythmStarted = false;
    }

    void MonoVoice::triggerRhythm() noexcept
    {
        if (activeNote < 0)
            return;
        const auto overlapping = rhythmStarted && ! amplitude.isIdle();
        oscA.retrigger (overlapping);
        oscB.retrigger (overlapping);
        sub.retrigger (overlapping);
        amplitude.trigger();
        subAmplitude.trigger();
        pitchEnvelope.trigger();
        needsBridge = rhythmStarted = true;
    }

    VoiceFrame MonoVoice::next (const VoiceModulation& mod) noexcept
    {
        const auto note = notePitch.getNextValue();
        const auto pitch = pitchEnvelope.next() * pitchAmount.getNextValue();
        const auto mainEnvelope = amplitude.next();
        const auto subEnvelope = subAmplitude.next();
        const auto velocityGain = 1.0f - velocitySensitivity.getNextValue() * (1.0f - velocity.getNextValue());
        const auto pitchA = note + pitch * depthA.getNextValue();
        const auto a = oscA.next (pitchA, mod.a);
        const auto b = oscB.next (note + pitch * depthB.getNextValue(), mod.b);
        const Stereo oscillatorTap { a.left + b.left, a.right + b.right };
        auto main = filter.next (oscillatorTap, note, mainEnvelope);
        const Stereo preEnvelope { finiteSample (main.left * velocityGain), finiteSample (main.right * velocityGain) };
        auto low = sub.next (note + pitch * depthSub.getNextValue(), mod.sub).left;
        main.left = finiteSample (main.left * mainEnvelope * velocityGain);
        main.right = finiteSample (main.right * mainEnvelope * velocityGain);
        low = finiteSample (low * subEnvelope * velocityGain);

        if (needsBridge)
        {
            correction.main = { lastFrame.main.left - main.left, lastFrame.main.right - main.right };
            correction.sub = lastFrame.sub - low;
            transition.setCurrentAndTargetValue (1.0f);
            transition.setTargetValue (0.0f);
            needsBridge = false;
        }
        const auto blend = shapeCurve (Curve::smooth, transition.getCurrentValue());
        transition.getNextValue();
        lastFrame = { { main.left + correction.main.left * blend, main.right + correction.main.right * blend },
                      low + correction.sub * blend, std::max (0.0f, master.getNextValue() + mod.masterGainDelta), preEnvelope, mainEnvelope, subEnvelope, amplitude.motion(),
                      amplitude.isIdle() ? 0.0f : 440.0f * std::exp2 ((pitchA + (settings.oscillatorA.tuning + mod.a.tuning) - 69.0f) / 12.0f), oscillatorTap };
        return lastFrame;
    }
}

#include "SynthParameters.h"

namespace reverseghast
{
    namespace
    {
        using Group = ControlGroup;
        using Kind = ControlKind;
        constexpr ParamSpec specs[] {
            // OscA
            { Group::oscA, "osc_a_wave", "Wave", Kind::wave, 2.0f },
            { Group::oscA, "osc_a_level", "Level", Kind::number, 52.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::oscA, "osc_a_octave", "Octave", Kind::number, 0.0f, "oct", -3.0f, 3.0f, 1.0f },
            { Group::oscA, "osc_a_semitone", "Semitone", Kind::number, 0.0f, "st", -12.0f, 12.0f, 1.0f },
            { Group::oscA, "osc_a_fine", "Fine", Kind::number, 0.0f, "ct", -100.0f, 100.0f, 0.1f },
            { Group::oscA, "osc_a_phase", "Phase", Kind::number, 0.0f, "deg", 0.0f, 360.0f, 0.1f },
            { Group::oscA, "osc_a_reset", "Phase Reset", Kind::toggle, 1.0f },
            { Group::oscA, "osc_a_retrigger", "Reset on Retrigger", Kind::toggle, 1.0f },
            { Group::oscA, "osc_a_width", "Pulse Width", Kind::number, 50.0f, "%", 5.0f, 95.0f, 0.1f },
            { Group::oscA, "osc_a_voices", "Unison Voices", Kind::number, 1.0f, "", 1.0f, 7.0f, 1.0f },
            { Group::oscA, "osc_a_detune", "Unison Detune", Kind::number, 8.0f, "ct", 0.0f, 60.0f, 0.1f },
            { Group::oscA, "osc_a_spread", "Stereo Spread", Kind::number, 0.0f, "%", 0.0f, 100.0f, 0.1f },

            // OscB
            { Group::oscB, "osc_b_wave", "Wave", Kind::wave, 1.0f },
            { Group::oscB, "osc_b_level", "Level", Kind::number, 26.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::oscB, "osc_b_octave", "Octave", Kind::number, 0.0f, "oct", -3.0f, 3.0f, 1.0f },
            { Group::oscB, "osc_b_semitone", "Semitone", Kind::number, 0.0f, "st", -12.0f, 12.0f, 1.0f },
            { Group::oscB, "osc_b_fine", "Fine", Kind::number, 0.0f, "ct", -100.0f, 100.0f, 0.1f },
            { Group::oscB, "osc_b_phase", "Phase", Kind::number, 0.0f, "deg", 0.0f, 360.0f, 0.1f },
            { Group::oscB, "osc_b_reset", "Phase Reset", Kind::toggle, 1.0f },
            { Group::oscB, "osc_b_retrigger", "Reset on Retrigger", Kind::toggle, 1.0f },
            { Group::oscB, "osc_b_width", "Pulse Width", Kind::number, 50.0f, "%", 5.0f, 95.0f, 0.1f },
            { Group::oscB, "osc_b_voices", "Unison Voices", Kind::number, 1.0f, "", 1.0f, 7.0f, 1.0f },
            { Group::oscB, "osc_b_detune", "Unison Detune", Kind::number, 8.0f, "ct", 0.0f, 60.0f, 0.1f },
            { Group::oscB, "osc_b_spread", "Stereo Spread", Kind::number, 0.0f, "%", 0.0f, 100.0f, 0.1f },

            // Sub
            { Group::sub, "sub_wave", "Wave", Kind::subWave, 0.0f },
            { Group::sub, "sub_level", "Level", Kind::number, 36.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::sub, "sub_octave", "Octave", Kind::number, -1.0f, "oct", -3.0f, 1.0f, 1.0f },
            { Group::sub, "sub_phase", "Phase", Kind::number, 0.0f, "deg", 0.0f, 360.0f, 0.1f },
            { Group::sub, "sub_reset", "Phase Reset", Kind::toggle, 1.0f },
            { Group::sub, "sub_follow", "Follow Main Envelope", Kind::toggle, 1.0f },
            { Group::sub, "sub_rise", "Rise", Kind::number, 180.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::sub, "sub_curve", "Curve", Kind::curve, 0.0f },
            { Group::sub, "sub_sustain", "Sustain", Kind::number, 75.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::sub, "sub_release", "Release", Kind::number, 100.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },

            // Amp
            { Group::amp, "amp_mode", "Time Mode", Kind::time, 0.0f },
            { Group::amp, "amp_delay", "Start Delay", Kind::number, 0.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::amp, "amp_delay_div", "Delay Division", Kind::division, 0.0f },
            { Group::amp, "amp_rise", "Rise", Kind::number, 220.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::amp, "amp_rise_div", "Rise Division", Kind::division, 9.0f },
            { Group::amp, "amp_curve", "Curve", Kind::curve, 0.0f },
            { Group::amp, "amp_hold", "Peak Hold", Kind::number, 28.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::amp, "amp_hold_div", "Hold Division", Kind::division, 0.0f },
            { Group::amp, "amp_fade", "End Fade", Kind::number, 90.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::amp, "amp_fade_div", "Fade Division", Kind::division, 13.0f },
            { Group::amp, "amp_sustain", "Sustain", Kind::number, 10.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::amp, "amp_release", "Release", Kind::number, 85.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::amp, "amp_release_div", "Release Division", Kind::division, 13.0f },
            { Group::amp, "amp_retrigger", "Retrigger on Overlap", Kind::toggle, 1.0f },

            // Pitch
            { Group::pitch, "pitch_amount", "Amount", Kind::number, 0.0f, "st", -48.0f, 48.0f, 0.01f },
            { Group::pitch, "pitch_mode", "Time Mode", Kind::time, 0.0f },
            { Group::pitch, "pitch_delay", "Start Delay", Kind::number, 0.0f, "ms", 0.0f, 4000.0f, 0.1f, 250.0f },
            { Group::pitch, "pitch_delay_div", "Delay Division", Kind::division, 0.0f },
            { Group::pitch, "pitch_duration", "Duration", Kind::number, 120.0f, "ms", 2.0f, 4000.0f, 0.1f, 250.0f },
            { Group::pitch, "pitch_duration_div", "Duration Division", Kind::division, 12.0f },
            { Group::pitch, "pitch_curve", "Curve", Kind::curve, 0.0f },
            { Group::pitch, "pitch_depth_a", "Depth A", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::pitch, "pitch_depth_b", "Depth B", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::pitch, "pitch_depth_sub", "Depth Sub", Kind::number, 0.0f, "%", 0.0f, 100.0f, 0.1f },

            // Filter
            { Group::filter, "filter_mode", "Mode", Kind::filter, 0.0f },
            { Group::filter, "filter_cutoff", "Cutoff", Kind::number, 2400.0f, "Hz", 20.0f, 20000.0f, 0.1f, 1000.0f },
            { Group::filter, "filter_resonance", "Resonance", Kind::number, 0.707f, "Q", 0.25f, 8.0f, 0.001f, 1.0f },
            { Group::filter, "filter_keytrack", "Key Tracking", Kind::number, 0.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::filter, "filter_envelope", "Envelope Depth", Kind::number, 0.0f, "oct", -6.0f, 6.0f, 0.01f },

            // Voice
            { Group::voice, "voice_mode", "Trigger Mode", Kind::voice, 0.0f },
            { Group::voice, "voice_priority", "Note Priority", Kind::priority, 0.0f },
            { Group::voice, "voice_velocity", "Velocity Sensitivity", Kind::number, 35.0f, "%", 0.0f, 100.0f, 0.1f },
            { Group::voice, "voice_glide_mode", "Glide Mode", Kind::glide, 1.0f },
            { Group::voice, "voice_glide", "Glide Time", Kind::number, 0.0f, "ms", 0.0f, 1500.0f, 0.1f, 130.0f },
            { Group::voice, "voice_output", "Master Output", Kind::number, -8.0f, "dB", -60.0f, 6.0f, 0.1f },
        };
        static_assert (std::size (specs) == parameterCount);
    }

    const ParamSpec& specFor (Param parameter) noexcept
    {
        return specs[static_cast<size_t> (parameter)];
    }

    const char* groupName (ControlGroup group) noexcept
    {
        switch (group)
        {
            case Group::oscA:   return "Oscillator A";
            case Group::oscB:   return "Oscillator B";
            case Group::sub:    return "Sub";
            case Group::amp:    return "Reverse Envelope";
            case Group::pitch:  return "Pitch Envelope";
            case Group::filter: return "Filter";
            case Group::voice:  return "Voice";
        }
        return "";
    }

    juce::StringArray choicesFor (ControlKind kind)
    {
        switch (kind)
        {
            case Kind::wave:     return { "Sine", "Triangle", "Saw", "Square", "Pulse", "Noise" };
            case Kind::subWave:  return { "Sine", "Triangle", "Square" };
            case Kind::curve:    return { "Reverse Exponential", "Linear", "Logarithmic", "S-shaped" };
            case Kind::time:     return { "Milliseconds", "BPM Sync" };
            case Kind::division: return { "Off", "1/1", "1/2 Dotted", "1/2", "1/2 Triplet",
                                          "1/4 Dotted", "1/4", "1/4 Triplet", "1/8 Dotted",
                                          "1/8", "1/8 Triplet", "1/16 Dotted", "1/16", "1/16 Triplet" };
            case Kind::filter:   return { "Low-pass", "High-pass", "Band-pass", "Bypass" };
            case Kind::voice:    return { "Retrigger", "Legato" };
            case Kind::priority: return { "Last", "Lowest", "Highest" };
            case Kind::glide:    return { "Off", "Legato", "Always" };
            case Kind::toggle:
            case Kind::number:   break;
        }
        return {};
    }

    juce::AudioProcessorValueTreeState::ParameterLayout makeParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        for (const auto& spec : specs)
        {
            const juce::ParameterID id { spec.id, 1 };
            const auto name = juce::String (groupName (spec.group)) + " " + spec.label;
            if (spec.kind == Kind::number)
            {
                juce::NormalisableRange<float> range (spec.min, spec.max, spec.step);
                if (spec.centre != 0.0f)
                    range.setSkewForCentre (spec.centre);
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, range, spec.initial,
                    juce::AudioParameterFloatAttributes().withLabel (spec.unit)));
            }
            else if (spec.kind == Kind::toggle)
            {
                layout.add (std::make_unique<juce::AudioParameterBool> (id, name, spec.initial > 0.5f));
            }
            else
            {
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, choicesFor (spec.kind),
                                                                         static_cast<int> (spec.initial)));
            }
        }
        return layout;
    }

    juce::ValueTree completeParameterState (juce::ValueTree state)
    {
        // Foundation projects contain a valid root with no parameter children.
        for (const auto& spec : specs)
        {
            auto child = state.getChildWithProperty ("id", spec.id);
            if (! child.isValid())
            {
                child = juce::ValueTree ("PARAM");
                child.setProperty ("id", spec.id, nullptr);
                state.appendChild (child, nullptr);
            }

            const auto value = static_cast<float> (child.getProperty ("value", spec.initial));
            if (! std::isfinite (value) || ! child.hasProperty ("value"))
                child.setProperty ("value", spec.initial, nullptr);
        }
        return state;
    }

    ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& state)
    {
        for (size_t i = 0; i < raw.size(); ++i)
        {
            raw[i] = state.getRawParameterValue (specs[i].id);
            jassert (raw[i] != nullptr);
        }
    }

    float ParameterReader::read (Param parameter) const noexcept
    {
        const auto index = static_cast<size_t> (parameter);
        const auto value = raw[index]->load (std::memory_order_relaxed);
        return std::isfinite (value) ? value : specs[index].initial;
    }

    dsp::VoiceSettings ParameterReader::voiceSettings() const noexcept
    {
        using P = Param;
        const auto get = [this] (P p) { return read (p); };
        const auto percent = [&] (P p) { return 0.01f * get (p); };
        const auto index = [&] (P p) { return juce::roundToInt (get (p)); };
        const auto enabled = [&] (P p) { return get (p) >= 0.5f; };
        const auto time = [&] (P ms, P division) { return dsp::StageTime { get (ms), index (division) }; };
        const auto curve = [&] (P p) { return static_cast<dsp::Curve> (index (p)); };

        dsp::VoiceSettings settings;
        settings.oscillatorA = {
            static_cast<dsp::Wave> (index (P::oscAWave)), percent (P::oscALevel),
            12.0f * get (P::oscAOctave) + get (P::oscASemitone) + percent (P::oscAFine),
            get (P::oscAPhase) / 360.0f, percent (P::oscAWidth), index (P::oscAVoices),
            percent (P::oscADetune), percent (P::oscASpread), enabled (P::oscAReset), enabled (P::oscARetrigger)
        };
        settings.oscillatorB = {
            static_cast<dsp::Wave> (index (P::oscBWave)), percent (P::oscBLevel),
            12.0f * get (P::oscBOctave) + get (P::oscBSemitone) + percent (P::oscBFine),
            get (P::oscBPhase) / 360.0f, percent (P::oscBWidth), index (P::oscBVoices),
            percent (P::oscBDetune), percent (P::oscBSpread), enabled (P::oscBReset), enabled (P::oscBRetrigger)
        };

        constexpr dsp::Wave subWaves[] { dsp::Wave::sine, dsp::Wave::triangle, dsp::Wave::square };
        settings.sub.wave = subWaves[juce::jlimit (0, 2, index (P::subWave))];
        settings.sub.level = percent (P::subLevel);
        settings.sub.tuning = 12.0f * get (P::subOctave);
        settings.sub.phase = get (P::subPhase) / 360.0f;
        settings.sub.phaseReset = enabled (P::subReset);

        settings.amplitude = {
            time (P::ampDelay, P::ampDelayDiv), time (P::ampRise, P::ampRiseDiv),
            time (P::ampHold, P::ampHoldDiv), time (P::ampFade, P::ampFadeDiv),
            time (P::ampRelease, P::ampReleaseDiv), percent (P::ampSustain), curve (P::ampCurve),
            enabled (P::ampMode), enabled (P::ampRetrigger)
        };
        settings.subAmplitude = settings.amplitude;
        if (! enabled (P::subFollow))
        {
            settings.subAmplitude = {};
            settings.subAmplitude.rise.milliseconds = get (P::subRise);
            settings.subAmplitude.release.milliseconds = get (P::subRelease);
            settings.subAmplitude.hold.milliseconds = 0.0f;
            settings.subAmplitude.fade.milliseconds = 0.0f;
            settings.subAmplitude.sustain = percent (P::subSustain);
            settings.subAmplitude.curve = curve (P::subCurve);
        }

        settings.pitch = {
            time (P::pitchDelay, P::pitchDelayDiv), time (P::pitchDuration, P::pitchDurationDiv),
            curve (P::pitchCurve), enabled (P::pitchMode), get (P::pitchAmount),
            percent (P::pitchDepthA), percent (P::pitchDepthB), percent (P::pitchDepthSub)
        };
        settings.filter = {
            static_cast<dsp::FilterMode> (index (P::filterMode)), get (P::filterCutoff), get (P::filterResonance),
            percent (P::filterKeytrack), get (P::filterEnvelope)
        };
        settings.priority = static_cast<dsp::Priority> (index (P::voicePriority));
        settings.glideMode = static_cast<dsp::GlideMode> (index (P::voiceGlideMode));
        settings.glideMs = get (P::voiceGlide);
        settings.velocitySensitivity = percent (P::voiceVelocity);
        settings.legato = enabled (P::voiceMode);
        settings.outputGain = juce::Decibels::decibelsToGain (get (P::voiceOutput), -60.0f);
        return settings;
    }
}

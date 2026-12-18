#include "SynthParameters.h"
#include "Modulation.h"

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

            { Group::distortion, "dist_bypass", "Bypass", Kind::toggle, 1.0f },
            { Group::distortion, "dist_oversampling", "Oversampling", Kind::oversampling, 0.0f },
            { Group::distortion, "dist_placement", "Envelope Placement", Kind::placement, 0.0f },
            { Group::distortion, "dist_low_hz", "Low Crossover", Kind::number, 120.0f, "Hz", 35.0f, 1000.0f, 0.1f, 120.0f },
            { Group::distortion, "dist_high_hz", "High Crossover", Kind::number, 2000.0f, "Hz", 450.0f, 14000.0f, 0.1f, 2000.0f },
            { Group::distortion, "dist_trim", "Output Trim", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distortion, "dist_auto", "Gain Compensation", Kind::toggle, 0.0f },
            { Group::distortion, "dist_strength", "Compensation Strength", Kind::number, 75.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distortion, "dist_speed", "Compensation Speed", Kind::number, 800.0f, "ms", 250.0f, 3000.0f, 1.0f, 800.0f },
            { Group::distortion, "dist_max", "Max Compensation", Kind::number, 6.0f, "dB", 0.0f, 12.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_input", "Band Input", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_output", "Band Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_solo", "Solo", Kind::toggle, 0.0f },
            { Group::distLow, "dist_low_mute", "Mute", Kind::toggle, 0.0f },
            { Group::distLow, "dist_low_bypass", "Band Bypass", Kind::toggle, 0.0f },
            { Group::distLow, "dist_low_a_algorithm", "A Algorithm", Kind::algorithm, 0.0f },
            { Group::distLow, "dist_low_a_drive", "A Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_a_shape", "A Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_a_bias", "A Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_a_mix", "A Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_a_output", "A Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_a_bypass", "A Bypass", Kind::toggle, 1.0f },
            { Group::distLow, "dist_low_b_algorithm", "B Algorithm", Kind::algorithm, 0.0f },
            { Group::distLow, "dist_low_b_drive", "B Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_b_shape", "B Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_b_bias", "B Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_b_mix", "B Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_b_output", "B Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distLow, "dist_low_b_bypass", "B Bypass", Kind::toggle, 1.0f },
            { Group::distMid, "dist_mid_input", "Band Input", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_output", "Band Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_solo", "Solo", Kind::toggle, 0.0f },
            { Group::distMid, "dist_mid_mute", "Mute", Kind::toggle, 0.0f },
            { Group::distMid, "dist_mid_bypass", "Band Bypass", Kind::toggle, 0.0f },
            { Group::distMid, "dist_mid_a_algorithm", "A Algorithm", Kind::algorithm, 0.0f },
            { Group::distMid, "dist_mid_a_drive", "A Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_a_shape", "A Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_a_bias", "A Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_a_mix", "A Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_a_output", "A Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_a_bypass", "A Bypass", Kind::toggle, 1.0f },
            { Group::distMid, "dist_mid_b_algorithm", "B Algorithm", Kind::algorithm, 0.0f },
            { Group::distMid, "dist_mid_b_drive", "B Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_b_shape", "B Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_b_bias", "B Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_b_mix", "B Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_b_output", "B Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distMid, "dist_mid_b_bypass", "B Bypass", Kind::toggle, 1.0f },
            { Group::distHigh, "dist_high_input", "Band Input", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_output", "Band Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_solo", "Solo", Kind::toggle, 0.0f },
            { Group::distHigh, "dist_high_mute", "Mute", Kind::toggle, 0.0f },
            { Group::distHigh, "dist_high_bypass", "Band Bypass", Kind::toggle, 0.0f },
            { Group::distHigh, "dist_high_a_algorithm", "A Algorithm", Kind::algorithm, 0.0f },
            { Group::distHigh, "dist_high_a_drive", "A Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_a_shape", "A Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_a_bias", "A Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_a_mix", "A Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_a_output", "A Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_a_bypass", "A Bypass", Kind::toggle, 1.0f },
            { Group::distHigh, "dist_high_b_algorithm", "B Algorithm", Kind::algorithm, 0.0f },
            { Group::distHigh, "dist_high_b_drive", "B Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_b_shape", "B Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_b_bias", "B Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_b_mix", "B Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_b_output", "B Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distHigh, "dist_high_b_bypass", "B Bypass", Kind::toggle, 1.0f },
            { Group::distSub, "dist_sub_mode", "Sub Protection", Kind::subMode, 0.0f },
            { Group::distSub, "dist_sub_hz", "Protection Crossover", Kind::number, 100.0f, "Hz", 35.0f, 250.0f, 0.1f, 100.0f },
            { Group::distSub, "dist_sub_level", "Clean Sub Level", Kind::number, 0.0f, "dB", -36.0f, 0.0f, 0.1f, 0.0f },
            { Group::distSub, "dist_sub_sat", "Sub Saturation", Kind::number, 0.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distSub, "dist_sub_overlap", "Protect Low Attenuation", Kind::number, 35.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distGlobal, "dist_global_algorithm", "Algorithm", Kind::algorithm, 0.0f },
            { Group::distGlobal, "dist_global_drive", "Drive", Kind::number, 6.0f, "dB", 0.0f, 36.0f, 0.1f, 0.0f },
            { Group::distGlobal, "dist_global_shape", "Shape", Kind::number, 50.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distGlobal, "dist_global_bias", "Bias", Kind::number, 0.0f, "%", -100.0f, 100.0f, 0.1f, 0.0f },
            { Group::distGlobal, "dist_global_mix", "Mix", Kind::number, 100.0f, "%", 0.0f, 100.0f, 0.1f, 0.0f },
            { Group::distGlobal, "dist_global_output", "Output", Kind::number, 0.0f, "dB", -24.0f, 12.0f, 0.1f, 0.0f },
            { Group::distGlobal, "dist_global_bypass", "Bypass", Kind::toggle, 1.0f },
            { Group::distPre, "dist_pre_hp", "High-pass Enable", Kind::toggle, 0.0f },
            { Group::distPre, "dist_pre_hp_hz", "High-pass Frequency", Kind::number, 30.0f, "Hz", 20.0f, 800.0f, 0.1f, 30.0f },
            { Group::distPre, "dist_pre_lp", "Low-pass Enable", Kind::toggle, 0.0f },
            { Group::distPre, "dist_pre_lp_hz", "Low-pass Frequency", Kind::number, 10000.0f, "Hz", 300.0f, 20000.0f, 0.1f, 10000.0f },
            { Group::distPre, "dist_pre_ls", "Low Shelf Enable", Kind::toggle, 0.0f },
            { Group::distPre, "dist_pre_ls_hz", "Low Shelf Frequency", Kind::number, 180.0f, "Hz", 35.0f, 800.0f, 0.1f, 180.0f },
            { Group::distPre, "dist_pre_ls_gain", "Low Shelf Gain", Kind::number, 0.0f, "dB", -18.0f, 18.0f, 0.1f, 0.0f },
            { Group::distPre, "dist_pre_mid", "Mid Peak Enable", Kind::toggle, 0.0f },
            { Group::distPre, "dist_pre_mid_hz", "Mid Peak Frequency", Kind::number, 900.0f, "Hz", 100.0f, 10000.0f, 0.1f, 900.0f },
            { Group::distPre, "dist_pre_mid_gain", "Mid Peak Gain", Kind::number, 0.0f, "dB", -18.0f, 18.0f, 0.1f, 0.0f },
            { Group::distPre, "dist_pre_mid_q", "Mid Peak Q", Kind::number, 0.9f, "Q", 0.25f, 8.0f, 0.01f, 0.9f },
            { Group::distPre, "dist_pre_hs", "High Shelf Enable", Kind::toggle, 0.0f },
            { Group::distPre, "dist_pre_hs_hz", "High Shelf Frequency", Kind::number, 3500.0f, "Hz", 500.0f, 14000.0f, 0.1f, 3500.0f },
            { Group::distPre, "dist_pre_hs_gain", "High Shelf Gain", Kind::number, 0.0f, "dB", -18.0f, 18.0f, 0.1f, 0.0f },
            { Group::distPost, "dist_post_ls", "Low Shelf Enable", Kind::toggle, 0.0f },
            { Group::distPost, "dist_post_ls_hz", "Low Shelf Frequency", Kind::number, 180.0f, "Hz", 35.0f, 800.0f, 0.1f, 180.0f },
            { Group::distPost, "dist_post_ls_gain", "Low Shelf Gain", Kind::number, 0.0f, "dB", -18.0f, 18.0f, 0.1f, 0.0f },
            { Group::distPost, "dist_post_mid", "Mid Peak Enable", Kind::toggle, 0.0f },
            { Group::distPost, "dist_post_mid_hz", "Mid Peak Frequency", Kind::number, 900.0f, "Hz", 100.0f, 10000.0f, 0.1f, 900.0f },
            { Group::distPost, "dist_post_mid_gain", "Mid Peak Gain", Kind::number, 0.0f, "dB", -18.0f, 18.0f, 0.1f, 0.0f },
            { Group::distPost, "dist_post_mid_q", "Mid Peak Q", Kind::number, 0.9f, "Q", 0.25f, 8.0f, 0.01f, 0.9f },
            { Group::distPost, "dist_post_hs", "High Shelf Enable", Kind::toggle, 0.0f },
            { Group::distPost, "dist_post_hs_hz", "High Shelf Frequency", Kind::number, 3500.0f, "Hz", 500.0f, 14000.0f, 0.1f, 3500.0f },
            { Group::distPost, "dist_post_hs_gain", "High Shelf Gain", Kind::number, 0.0f, "dB", -18.0f, 18.0f, 0.1f, 0.0f },
#define LP_NUM(N, G, ID, NAME, D, U, L, H, S, C) { Group::G, ID, NAME, Kind::number, D, U, L, H, S, C },
#define LP_TOGGLE(N, G, ID, NAME, D) { Group::G, ID, NAME, Kind::toggle, D },
#define LP_CHOICE(N, G, ID, NAME, K, D) { Group::G, ID, NAME, Kind::K, D },
#include "LoudnessParameterList.inc"
#include "KickParameterList.inc"
LP_NUM(macroMass, macro, "macro_mass", "MASS", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroRage, macro, "macro_rage", "RAGE", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroSubForce, macro, "macro_sub_force", "SUB FORCE", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroGrind, macro, "macro_grind", "GRIND", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroPressure, macro, "macro_pressure", "PRESSURE", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroWidth, macro, "macro_width", "WIDTH", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroDarkness, macro, "macro_darkness", "DARKNESS", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroPunch, macro, "macro_punch", "PUNCH", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroDestruct, macro, "macro_destruct", "DESTRUCT", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroUser1, macro, "macro_user_1", "User 1", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroUser2, macro, "macro_user_2", "User 2", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroUser3, macro, "macro_user_3", "User 3", 0, "%", 0, 100, 0.01f, 0)
LP_NUM(macroUser4, macro, "macro_user_4", "User 4", 0, "%", 0, 100, 0.01f, 0)
#undef LP_NUM
#undef LP_TOGGLE
#undef LP_CHOICE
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
            case Group::macro:  return "Smart Macro";
            case Group::oscB:   return "Oscillator B";
            case Group::sub:    return "Sub";
            case Group::amp:    return "Reverse Envelope";
            case Group::pitch:  return "Pitch Envelope";
            case Group::filter: return "Filter";
            case Group::voice:  return "Voice";
            case Group::distortion: return "Distortion";
            case Group::distLow: return "Low";
            case Group::distMid: return "Mid";
            case Group::distHigh: return "High";
            case Group::distSub: return "Sub Protection";
            case Group::distGlobal: return "Global Drive";
            case Group::distPre: return "Pre EQ";
            case Group::distPost: return "Post EQ";
            case Group::eq: return "Parametric EQ";
            case Group::eq1: return "EQ Band 1";
            case Group::eq2: return "EQ Band 2";
            case Group::eq3: return "EQ Band 3";
            case Group::eq4: return "EQ Band 4";
            case Group::eq5: return "EQ Band 5";
            case Group::eq6: return "EQ Band 6";
            case Group::eq7: return "EQ Band 7";
            case Group::eq8: return "EQ Band 8";
            case Group::dyn1: return "Dynamic EQ Band 1";
            case Group::dyn2: return "Dynamic EQ Band 2";
            case Group::dyn3: return "Dynamic EQ Band 3";
            case Group::dyn4: return "Dynamic EQ Band 4";
            case Group::dyn5: return "Dynamic EQ Band 5";
            case Group::dyn6: return "Dynamic EQ Band 6";
            case Group::dyn7: return "Dynamic EQ Band 7";
            case Group::dyn8: return "Dynamic EQ Band 8";
            case Group::resonance: return "Resonance Suppressor";
            case Group::multiband: return "Multiband Compressor";
            case Group::mbL: return "Multiband Low";
            case Group::mbM: return "Multiband Mid";
            case Group::mbH: return "Multiband High";
            case Group::transient: return "Transient Shaper";
            case Group::glue: return "Glue Compressor";
            case Group::exciter: return "Harmonic Exciter";
            case Group::imager: return "Stereo Imager";
            case Group::clipper: return "Clipper";
            case Group::limiter: return "Limiter";
            case Group::kDetect: return "Kick Detector & Rhythm";
            case Group::kShape: return "Volume Shaper";
            case Group::kCurve: return "Custom Recovery";
            case Group::kAdaptive: return "Adaptive Ducking";
            case Group::kBands: return "Multiband Ducking";
            case Group::kLow: return "Kick Duck Low";
            case Group::kMid: return "Kick Duck Mid";
            case Group::kHigh: return "Kick Duck High";
            case Group::kSpectrum: return "Collision Analysis";
            case Group::kPhase: return "Bass Phase";
            case Group::kPreview: return "Kick Preview";
            case Group::kSample: return "Preview Sample";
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
            case Kind::algorithm: return { "Soft Clip", "Hard Clip", "Tube", "Tape", "Diode", "Asymmetric",
                                          "Foldback", "Wavefold", "Sine", "Polynomial", "Bitcrush", "Rate Reduce" };
            case Kind::oversampling: return { "Off", "2x", "4x", "8x" };
            case Kind::placement: return { "Post Envelope", "Pre Envelope" };
            case Kind::subMode: return { "Off", "Protect", "Rebuild" };
            case Kind::eqType: return { "Bell", "Low Shelf", "High Shelf", "Low-pass", "High-pass", "Notch", "Band-pass" };
            case Kind::eqSlope: return { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" };
            case Kind::eqChannel: return { "Stereo", "Mid", "Side", "Left", "Right" };
            case Kind::direction: return { "Downward", "Upward" };
            case Kind::detection: return { "Peak", "RMS" };
            case Kind::resonanceMode: return { "Smooth", "Balanced", "Surgical" };
            case Kind::transientMode: return { "Standard", "Reverse" };
            case Kind::harmonics: return { "Even", "Odd", "Mixed" };
            case Kind::clipMode: return { "Hard", "Soft", "Asymmetric" };
            case Kind::kickTrigger: return { "External", "Host Grid", "MIDI Note", "Internal Preview" };
            case Kind::kickTiming: return { "MIDI-triggered", "Kick-triggered", "Host-synchronized" };
            case Kind::kickDetector: return { "Peak", "RMS", "Transient", "Frequency Selective" };
            case Kind::kickCurve: return { "Linear", "Exponential", "Logarithmic", "S-shaped", "Custom" };
            case Kind::kickBandCurve: return { "Linear", "Exponential", "Logarithmic", "S-shaped" };
            case Kind::kickRestart: return { "Restart", "Ignore while active", "Extend hold" };
            case Kind::kickTarget: return { "Combined bass", "Main stem", "Protected sub" };
            case Kind::kickBandSource: return { "Matching band", "Broadband", "Selected trigger", "External only", "Preview only" };
            case Kind::kickRoute: return { "Off", "Audible", "Detector only", "Audible + Detector" };
            case Kind::kickPreviewTrigger: return { "Host Grid", "MIDI Note", "Manual" };
            case Kind::kickSound: return { "Synthesized", "Sample" };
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
            const auto version = spec.group == Group::macro ? 5 : spec.group >= Group::kDetect ? 4 : spec.group >= Group::eq ? 3
                               : spec.group >= Group::distortion ? 2 : 1;
            const juce::ParameterID id { spec.id, version };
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

    void applyParameterValues (juce::AudioProcessorValueTreeState& state, const std::array<float, parameterCount>& values)
    {
        for (size_t i = 0; i < values.size(); ++i)
        {
            auto* p = state.getParameter (specs[i].id);
            const auto normalized = p->convertTo0to1 (values[i]);
            if (p->getValue() == normalized) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost (normalized);
            p->endChangeGesture();
        }
    }

    ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& state)
    {
        for (size_t i = 0; i < raw.size(); ++i)
        {
            raw[i] = state.getRawParameterValue (specs[i].id);
            jassert (raw[i] != nullptr);
        }
    }

    float ParameterReader::read (Param p) const noexcept
    {
        const auto base = readBase (p);
        return modulation != nullptr && mod::destination (p).update != mod::Update::audio
             ? modulation->effective (p, base) : base;
    }

    float ParameterReader::readBase (Param parameter) const noexcept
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

    dsp::DistortionSettings ParameterReader::distortionSettings() const noexcept
    {
        using P = Param;
        const auto get = [this] (P p) { return read (p); };
        const auto percent = [&] (P p) { return 0.01f * get (p); };
        const auto enabled = [&] (P p) { return get (p) >= 0.5f; };
        const auto stage = [&] (P algorithm, P drive, P shape, P bias, P mix, P output, P bypass)
        {
            return dsp::DistortionStageSettings {
                static_cast<dsp::Algorithm> (juce::roundToInt (get (algorithm))),
                get (drive), percent (shape), percent (bias), percent (mix), get (output), enabled (bypass)
            };
        };
        const auto band = [&] (dsp::DistortionStageSettings a, dsp::DistortionStageSettings b,
                               P input, P output, P solo, P mute, P bypass)
        {
            return dsp::DistortionBandSettings { { a, b }, get (input), get (output),
                                                 enabled (solo), enabled (mute), enabled (bypass) };
        };
        const auto pass = [&] (dsp::ToneFilter type, P on, P hz)
        {
            return dsp::ToneSettings { type, get (hz), 0.0f, 0.7071f, enabled (on) };
        };
        const auto shelf = [&] (dsp::ToneFilter type, P on, P hz, P gain)
        {
            return dsp::ToneSettings { type, get (hz), get (gain), 0.7071f, enabled (on) };
        };
        const auto peak = [&] (P on, P hz, P gain, P q)
        {
            return dsp::ToneSettings { dsp::ToneFilter::peak, get (hz), get (gain), get (q), enabled (on) };
        };
        using F = dsp::ToneFilter;
        dsp::DistortionSettings s;
        s.bypass = enabled (P::distBypass);
        s.oversampling = juce::roundToInt (get (P::distOversampling));
        s.preEnvelope = enabled (P::distPlacement);
        s.lowHz = get (P::distLowHz);
        s.highHz = get (P::distHighHz);
        s.trim = get (P::distTrim);
        s.autoGain = enabled (P::distAuto);
        s.strength = percent (P::distStrength);
        s.speedMs = get (P::distSpeed);
        s.maxCompensation = get (P::distMax);
        s.subMode = static_cast<dsp::SubProtectionMode> (juce::roundToInt (get (P::distSubMode)));
        s.subHz = get (P::distSubHz);
        s.subLevel = get (P::distSubLevel);
        s.subSaturation = percent (P::distSubSat);
        s.overlap = percent (P::distOverlap);
        s.subPresence = std::min (1.0f, 8.0f * percent (P::subLevel));
        s.bands[0] = band (
            stage (P::distLowAAlgorithm, P::distLowADrive, P::distLowAShape, P::distLowABias,
                   P::distLowAMix, P::distLowAOutput, P::distLowABypass),
            stage (P::distLowBAlgorithm, P::distLowBDrive, P::distLowBShape, P::distLowBBias,
                   P::distLowBMix, P::distLowBOutput, P::distLowBBypass),
            P::distLowInput, P::distLowOutput, P::distLowSolo, P::distLowMute, P::distLowBypass);
        s.bands[1] = band (
            stage (P::distMidAAlgorithm, P::distMidADrive, P::distMidAShape, P::distMidABias,
                   P::distMidAMix, P::distMidAOutput, P::distMidABypass),
            stage (P::distMidBAlgorithm, P::distMidBDrive, P::distMidBShape, P::distMidBBias,
                   P::distMidBMix, P::distMidBOutput, P::distMidBBypass),
            P::distMidInput, P::distMidOutput, P::distMidSolo, P::distMidMute, P::distMidBypass);
        s.bands[2] = band (
            stage (P::distHighAAlgorithm, P::distHighADrive, P::distHighAShape, P::distHighABias,
                   P::distHighAMix, P::distHighAOutput, P::distHighABypass),
            stage (P::distHighBAlgorithm, P::distHighBDrive, P::distHighBShape, P::distHighBBias,
                   P::distHighBMix, P::distHighBOutput, P::distHighBBypass),
            P::distHighInput, P::distHighOutput, P::distHighSolo, P::distHighMute, P::distHighBypass);
        s.global = stage (P::distGlobalAlgorithm, P::distGlobalDrive, P::distGlobalShape, P::distGlobalBias,
                          P::distGlobalMix, P::distGlobalOutput, P::distGlobalBypass);
        s.pre = { pass (F::highPass, P::distPreHp, P::distPreHpHz),
                  pass (F::lowPass, P::distPreLp, P::distPreLpHz),
                  shelf (F::lowShelf, P::distPreLs, P::distPreLsHz, P::distPreLsGain),
                  peak (P::distPreMid, P::distPreMidHz, P::distPreMidGain, P::distPreMidQ),
                  shelf (F::highShelf, P::distPreHs, P::distPreHsHz, P::distPreHsGain) };
        s.post = { shelf (F::lowShelf, P::distPostLs, P::distPostLsHz, P::distPostLsGain),
                   peak (P::distPostMid, P::distPostMidHz, P::distPostMidGain, P::distPostMidQ),
                   shelf (F::highShelf, P::distPostHs, P::distPostHsHz, P::distPostHsGain) };
        return s;
    }
}

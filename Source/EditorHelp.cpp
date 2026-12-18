#include "EditorHelp.h"
#include <map>

namespace reverseghast::ui
{
    namespace
    {
        using Help = std::map<juce::String, const char*>;

        void add (Help& help, std::initializer_list<const char*> prefixes,
                  std::initializer_list<std::pair<const char*, const char*>> entries)
        {
            for (const auto* prefix : prefixes)
                for (const auto& entry : entries)
                    help.emplace (juce::String (prefix) + entry.first, entry.second);
        }

        Help makeParameterHelp()
        {
            Help help;
            add (help, { "osc_a_", "osc_b_" }, {
                { "wave", "Choose the harmonic starting point. Sine is smooth, while saw and pulse supply more harmonics for filtering and distortion." },
                { "level", "Raise this oscillator in the voice mix and push the shared processing harder." },
                { "octave", "Transpose in octaves. Lower values add weight and higher values layer upper harmonics." },
                { "semitone", "Shift pitch in half steps to create an interval against the other oscillator." },
                { "fine", "Detune in cents. Small pitch differences between layers create beating." },
                { "phase", "Rotate the waveform cycle to change its alignment with other layers and its starting point on reset." },
                { "reset", "Start a qualifying trigger at the selected oscillator phase. Turn off for free-running phase." },
                { "retrigger", "Reset phase on overlapping retriggers when Phase Reset is enabled. Turn off to carry the phase across overlaps." },
                { "width", "Change pulse duty cycle. Moving away from 50% changes the harmonic balance." },
                { "voices", "Stack oscillator voices. Extra voices make Detune and Stereo Spread audible." },
                { "detune", "Spread unison pitches farther apart as this rises. Requires more than one voice." },
                { "spread", "Pan unison voices farther across stereo as this rises. Requires more than one voice." }
            });
            add (help, { "sub_" }, {
                { "wave", "Choose sine for smooth mono lows, triangle for a softer harmonic layer or square for a stronger edge." },
                { "level", "Raise the dedicated sub relative to the main oscillators. Sub Protection determines whether it passes through distortion." },
                { "octave", "Shift the sub in octaves. Lower settings put more energy into the deepest register." },
                { "phase", "Rotate the sub cycle to change how it sums with the main bass and kick." },
                { "reset", "Start a qualifying trigger at the selected sub phase. Turn off to keep phase running." },
                { "follow", "Use the main reverse envelope for the sub. Turn off to use the independent sub shape." },
                { "rise", "Lengthen the independent sub buildup when Follow Main Envelope is off." },
                { "curve", "Choose whether the independent buildup comes in early, evenly or late." },
                { "sustain", "Raise the level after the independent sub rise while the note stays held." },
                { "release", "Lengthen the independent sub fade after note-off." }
            });
            add (help, { "amp_" }, {
                { "mode", "Choose milliseconds or beat divisions for the reverse envelope stages. Sync follows host tempo." },
                { "delay", "Wait longer before the bass starts rising in milliseconds mode." },
                { "delay_div", "Choose the silence before the rise in BPM Sync. Longer divisions leave more space." },
                { "rise", "Lengthen the reverse buildup to full level in milliseconds mode. Short times give a sharper onset." },
                { "rise_div", "Choose the reverse buildup length in BPM Sync. Longer divisions bring the peak later." },
                { "curve", "Shape the rise. A slow start keeps the bass quiet longer and a fast start brings it in earlier." },
                { "hold", "Keep the envelope at its peak longer before fading in milliseconds mode." },
                { "hold_div", "Choose how long the envelope stays at the peak in BPM Sync." },
                { "fade", "Lengthen the transition from the reverse peak down to sustain in milliseconds mode." },
                { "fade_div", "Choose the peak-to-sustain fade length in BPM Sync." },
                { "sustain", "Raise the level left after the reverse peak while holding a note." },
                { "release", "Lengthen the drop from the current level after note-off in milliseconds mode." },
                { "release_div", "Choose how long the note-off tail lasts in BPM Sync." },
                { "retrigger", "Restart the reverse envelope on eligible overlapping notes. Turn off to carry the shape through the overlap." }
            });
            add (help, { "pitch_" }, {
                { "amount", "Set the starting pitch offset. Positive values sweep down to the note and negative values sweep up." },
                { "mode", "Choose milliseconds or BPM Sync for pitch sweep delay and duration." },
                { "delay", "Hold the initial pitch offset longer before the sweep in milliseconds mode." },
                { "delay_div", "Choose how long the initial pitch offset is held in BPM Sync." },
                { "duration", "Stretch the sweep back to the played pitch in milliseconds mode." },
                { "duration_div", "Choose how long the sweep takes to get back to the note in BPM Sync." },
                { "curve", "Choose how quickly the sweep approaches the played note within its duration." },
                { "depth_a", "Increase the sweep heard on Oscillator A. Zero keeps A at its unswept pitch." },
                { "depth_b", "Increase the sweep heard on Oscillator B. Zero keeps B at its unswept pitch." },
                { "depth_sub", "Increase the sweep heard on the sub. Zero keeps the sub anchored to the note." }
            });
            add (help, { "filter_" }, {
                { "mode", "Low-pass darkens, high-pass thins, band-pass isolates a region and Off passes the main voice unchanged." },
                { "cutoff", "Move the filter edge or center higher. This brightens a low-pass or thins a high-pass." },
                { "resonance", "Emphasize the cutoff for a more pronounced ring. Lower values soften the edge." },
                { "keytrack", "Make cutoff follow played pitch more closely as this rises." },
                { "envelope", "Sweep cutoff with the reverse envelope. Positive values move up during the rise and negative values move down." }
            });
            add (help, { "voice_" }, {
                { "mode", "Choose how overlapping MIDI notes share the mono voice. Retrigger can restart the envelopes and Legato carries the shape through." },
                { "priority", "Choose the last, lowest or highest held note when MIDI notes overlap." },
                { "velocity", "Increase how much MIDI velocity changes voice level. Zero gives even level across velocities." },
                { "glide_mode", "Choose when successive notes glide. Legato requires overlapping notes and Always can glide between separated notes." },
                { "glide", "Lengthen the slide to the next pitch when Glide Mode allows it." },
                { "output", "Raise or lower the instrument's master output. Check the peak meter for headroom." }
            });
            add (help, { "dist_" }, {
                { "bypass", "Skip the distortion chain, including its pre/post EQ and sub processing. Fixed plugin latency is preserved." },
                { "oversampling", "Raise the internal distortion rate to reduce aliasing. Higher rates cost CPU and retain the same plugin latency." },
                { "placement", "Post Envelope drives harder as the bass rises. Pre Envelope shapes the level of an already distorted tone." },
                { "low_hz", "Raise the low/mid split to send more bass into the low distortion band." },
                { "high_hz", "Raise the mid/high split to leave fewer harmonics in the high distortion band." },
                { "trim", "Raise or lower the recombined distortion output without adding drive to its stages." },
                { "auto", "Match average processed energy toward the input. The adjustment holds through the quiet part of the reverse envelope." },
                { "strength", "Increase how much compensation moves level toward the input when Gain Compensation is on." },
                { "speed", "Lengthen the energy averaging so compensation follows level changes more gradually." },
                { "max", "Allow greater compensation gain correction. Lower values keep automatic gain closer to unity." }
            });
            add (help, { "dist_low_", "dist_mid_", "dist_high_" }, {
                { "input", "Raise the level before the band's A and B stages to drive them harder." },
                { "output", "Raise or lower the band's contribution after its two stages." },
                { "solo", "Audition this band while unsoloed bands are silenced. Multiple bands can be soloed." },
                { "mute", "Remove this band from the sum while retaining its settings." },
                { "bypass", "Skip both distortion stages for this band while keeping the split." }
            });
            add (help, { "dist_low_a_", "dist_low_b_", "dist_mid_a_", "dist_mid_b_", "dist_high_a_", "dist_high_b_", "dist_global_" }, {
                { "algorithm", "Choose how the waveform bends. Clipping flattens peaks, folding adds edges and crushing adds steps or rate artifacts." },
                { "drive", "Raise the level entering the algorithm. Higher drive usually adds harmonics and flattens or folds peaks harder." },
                { "shape", "Change the algorithm's response, such as the softness of the bend, fold character or crushing resolution. Use the transfer plot to compare." },
                { "bias", "Shift the input inside algorithms that support bias. Away from zero the waveform's halves distort differently." },
                { "mix", "Blend from the stage input toward its distorted signal. Raise it to emphasize the algorithm." },
                { "output", "Trim the level after the stage mix. In each band A's output also drives B." },
                { "bypass", "Pass audio around this stage while retaining its algorithm and settings." }
            });
            add (help, { "dist_sub_" }, {
                { "mode", "Off distorts the combined bass. Protect and Rebuild keep the mono sub separate and reduce overlap with the distorted main bass." },
                { "hz", "Raise the frequency boundary used to manage overlap with the separate sub." },
                { "level", "Raise the separate sub level when Protect or Rebuild is active." },
                { "sat", "Add saturation to the separate sub. Lower settings preserve cleaner lows." },
                { "overlap", "Raise to remove more main-bass lows in Protect mode, leaving space for the separate sub." }
            });
            add (help, { "dist_pre_", "dist_post_" }, {
                { "hp", "Enable the high-pass before distortion to prevent deep bass from driving the stages." },
                { "hp_hz", "Raise the high-pass edge to remove more lows before distortion." },
                { "lp", "Enable the low-pass before distortion to reduce high-frequency input." },
                { "lp_hz", "Lower the low-pass edge to send a darker sound into distortion." },
                { "ls", "Enable the low shelf to adjust bass before or after the distortion stages." },
                { "ls_hz", "Raise the transition to let the low shelf affect more of the lower mids." },
                { "ls_gain", "Boost the lows with positive gain or reduce them with negative gain." },
                { "mid", "Enable a bell-shaped midrange boost or cut." },
                { "mid_hz", "Move the center of the bell to target another part of the midrange." },
                { "mid_gain", "Boost or cut around the bell center. In Pre EQ this also changes how hard the mids drive the stages." },
                { "mid_q", "Raise Q for a narrower mid bell." },
                { "hs", "Enable the high shelf to adjust top end at this position in the chain." },
                { "hs_hz", "Raise the shelf transition to focus gain changes on the top end." },
                { "hs_gain", "Raise for more high-frequency energy or lower to tame the top end." }
            });
            add (help, { "eq_" }, {
                { "bypass", "Skip parametric EQ and dynamic gain changes while keeping band settings." }
            });
            add (help, { "eq_1_", "eq_2_", "eq_3_", "eq_4_", "eq_5_", "eq_6_", "eq_7_", "eq_8_" }, {
                { "enable", "Include this band when the global EQ is active. Switch off to hear the result without its static and dynamic changes." },
                { "type", "Choose a bell, shelf, pass or notch shape. Dynamic gain works on bells and shelves." },
                { "hz", "Move the filter center or edge. The Dynamic EQ detector frequency can be different." },
                { "gain", "Boost or cut where the selected shape supports gain. Dynamic EQ can move gain around this base." },
                { "q", "Raise Q to narrow a bell or notch, or emphasize the cutoff on shapes with resonance." },
                { "slope", "Choose how sharply a pass filter rejects frequencies past its cutoff." },
                { "channel", "Apply the band to stereo, mid, side, left or right. Mid changes the center and Side changes stereo differences." },
                { "dyn", "Enable level-driven gain on the active EQ band. Requires a bell or shelf filter." },
                { "threshold", "Lower the level at which the detector can start moving the band's gain." },
                { "range", "Allow a larger maximum dynamic boost or cut. Zero leaves only static EQ gain." },
                { "ratio", "Increase the gain change above threshold. At 1:1 there is no dynamic contribution." },
                { "attack", "Lengthen the dynamic response so short peaks pass more readily." },
                { "release", "Lengthen the return to static EQ after the detector falls." },
                { "detector", "Move the center of the signal that triggers dynamic gain without changing the EQ frequency." },
                { "bandwidth", "Widen the listening band so more surrounding sound can trigger dynamic gain." },
                { "direction", "Choose a cut or boost when the detector exceeds threshold." },
                { "detection", "Choose Peak to react to transients or RMS to follow sustained energy." }
            });
            add (help, { "res_" }, {
                { "bypass", "Skip automatic resonance cuts for a comparison with the original tone." },
                { "mode", "Choose how the suppressor treats recurring spectral peaks. Playing pitch helps protect low harmonics." },
                { "amount", "Increase the strength of the detected resonance cuts." },
                { "sensitivity", "Raise sensitivity so less prominent recurring peaks qualify." },
                { "low", "Raise the analysis floor to keep more lows out of resonance detection." },
                { "high", "Lower the analysis ceiling to keep more highs out of resonance detection." },
                { "max", "Set the deepest cut allowed for each detected resonance." },
                { "attack", "Increase the time it takes for suppression to build around a peak." },
                { "release", "Increase how long attenuation lingers after the resonance weakens." },
                { "selectivity", "Raise selectivity to make the suppression filters narrower." },
                { "mix", "Blend in more of the suppressed tone. Lower settings restore some of the original character." }
            });
            add (help, { "mb_l_", "mb_m_", "mb_h_", "gl_" }, {
                { "threshold", "Lower the detector level at which compression engages to affect more of the signal." },
                { "ratio", "Increase the magnitude of the gain change. A 1:1 ratio leaves dynamics unchanged." },
                { "attack", "Slow the compressor's response to let more of the initial transient through." },
                { "release", "Slow the return to unity after the detector level falls." },
                { "knee", "Widen the transition around threshold for a gentler onset of compression." },
                { "makeup", "Raise or lower the processed level for gain matching after compression." },
                { "mix", "Blend toward the compressed signal. Lower settings preserve more original dynamics." }
            });
            add (help, { "mb_l_", "mb_m_", "mb_h_" }, {
                { "detector", "Use Peak for transient-sensitive compression or RMS for average energy." },
                { "direction", "Choose downward gain reduction above threshold or upward gain below threshold." },
                { "auto", "Add automatic makeup based on compressor settings. Use manual Makeup for further adjustment." },
                { "solo", "Hear this band with unsoloed bands silenced." },
                { "mute", "Remove this band from the recombined output." },
                { "bypass", "Skip compression for this band while keeping its crossover split." }
            });
            add (help, { "mb_" }, {
                { "bypass", "Skip multiband compression and recombination to compare with the original signal." },
                { "low", "Raise the low split to include more lower mids in the low band." },
                { "high", "Raise the high split to leave fewer frequencies in the high band." },
                { "link", "Increase shared gain reduction between stereo channels in each band to stabilize stereo placement." }
            });
            add (help, { "gl_" }, {
                { "bypass", "Skip the broadband glue compressor and retain its settings." },
                { "hp", "Raise the detector high-pass so deep bass triggers less compression. The audio path stays full band." },
                { "link", "Increase how closely both channels share compression. Lower values let them respond independently." }
            });
            add (help, { "tr_" }, {
                { "bypass", "Skip transient shaping while retaining its settings." },
                { "mode", "Choose Audio detection or Reverse mode, which follows the instrument's reverse envelope stages." },
                { "attack", "Boost the initial or reverse peak emphasis with positive values and soften it with negative values." },
                { "sustain", "Boost the body or tail with positive values or reduce its presence with negative values." },
                { "sensitivity", "Increase how strongly the detected envelope differences influence the shaper." },
                { "attack_ms", "Slow the fast level detector as this rises, changing which brief transients are picked up." },
                { "sustain_ms", "Slow the long level detector to average sustain over a longer interval." },
                { "output", "Trim the shaped output to match the bypassed level." },
                { "mix", "Blend toward the shaped signal as this increases." }
            });
            add (help, { "ex_" }, {
                { "bypass", "Skip the parallel harmonic exciter while keeping its settings." },
                { "character", "Choose even harmonics for asymmetry, odd for a symmetric edge or a mixture of both." },
                { "low", "Raise the lower edge of the exciter input to keep more lows out of the generated layer." },
                { "high", "Lower the upper edge to generate fewer harmonics from the highs." },
                { "drive", "Push the filtered input harder to generate stronger harmonics." },
                { "amount", "Add more generated harmonics to the original signal. Tone filters the added layer." },
                { "tone", "Raise the low-pass on generated harmonics for a brighter added layer." },
                { "mix", "Blend toward the complete exciter output. Amount sets the generated level within that output." },
                { "output", "Trim the exciter's level for a fair comparison or more headroom." }
            });
            add (help, { "im_" }, {
                { "bypass", "Skip width, balance and decorrelation processing. The protected sub already stays outside this module." },
                { "mono", "Raise the frequency below which the imager centers the main bass." },
                { "low", "Increase left/right differences in the low band above Mono Below." },
                { "mid", "Increase left/right differences in the mid band. Below 100% narrows the band." },
                { "high", "Increase left/right differences in the high band. Below 100% narrows the band." },
                { "balance", "Shift level right with positive values and left with negative values." },
                { "mid_side", "Tilt the balance between the stereo center and stereo difference signal. Check the correlation display." },
                { "decor", "Mix in more channel decorrelation to spread the upper signal. Check the result in mono." },
                { "width", "Scale the stereo difference across the imager bands. Lower values bring the sound toward mono." }
            });
            add (help, { "cl_" }, {
                { "bypass", "Skip peak clipping and its output gain while preserving the processor delay." },
                { "mode", "Hard clipping flattens peaks abruptly, soft rounds them and asymmetric clips the two halves differently." },
                { "curve", "Change how gradually peaks bend into the soft clipping response." },
                { "asym", "Move away from zero to clip the waveform's halves differently and introduce even harmonics." },
                { "input", "Raise the input into clipping so more peaks reach Threshold." },
                { "threshold", "Lower the point where clipping starts to change peaks." },
                { "ceiling", "Set the wet curve's peak limit before the blend and output trim." },
                { "mix", "Blend from dry to clipped audio. Lower settings restore more of the original peaks." },
                { "output", "Raise or lower level after the clipping blend. Positive trim can lift peaks above the clipping ceiling." }
            });
            add (help, { "li_" }, {
                { "bypass", "Skip sample-peak limiting. Fixed lookahead latency stays in the chain." },
                { "input", "Raise the input to increase peak reduction and raise the level of quieter parts." },
                { "ceiling", "Lower the sample-peak target to leave more headroom and increase reduction." },
                { "release", "Slow the recovery after a peak. Fast recovery can sound rough on low notes." },
                { "ahead", "Give the detector more time to anticipate peaks within the fixed plugin delay." },
                { "link", "Increase shared peak reduction between channels to stabilize the stereo image." }
            });
            add (help, { "kick_" }, {
                { "trigger", "Choose the external kick, host grid, MIDI trigger note or internal preview as the ducking trigger." },
                { "timing", "Choose whether a held bass starts from MIDI, a detected kick trigger or the host grid. The held MIDI note sets the pitch." },
                { "div", "Choose how often host-grid events repeat. Shorter divisions retrigger more frequently." },
                { "groove", "Shift the grid in fractions of a beat. Negative is earlier and positive is later." },
                { "swing", "Delay every second grid division. Higher values make the spacing more uneven." },
                { "note", "Choose the MIDI note for MIDI ducking. Set -1 to accept any note." },
                { "gain", "Raise the kick input on the detection and analysis path to catch quieter external kicks." },
                { "mode", "Choose what qualifies as an external kick, such as a transient, level crossing or band-limited detection." },
                { "sens", "Raise sensitivity for quieter kicks. Use Threshold and Hysteresis to avoid false triggers." },
                { "thresh", "Raise the trigger level to reject quiet signals or lower it to catch soft kicks." },
                { "hp", "Raise the detector high-pass to ignore more rumble." },
                { "lp", "Lower the detector low-pass to ignore more highs." },
                { "hyst", "Increase the gap below threshold required to re-arm, reducing repeats at the threshold." },
                { "retrig", "Lengthen the minimum time between detections to avoid triggering twice on one kick." },
                { "detect_hold", "Hold the detector active longer before it can re-arm." },
                { "bypass", "Skip the fixed volume shaper. Adaptive, multiband and spectral ducking have separate switches." },
                { "time", "Use milliseconds or percentages of one quarter-note beat for the fixed duck envelope times." },
                { "depth", "Increase the bass attenuation at the bottom of the volume shaper." },
                { "offset", "Wait longer after the trigger before dipping the bass. Units follow Time Units." },
                { "attack", "Lengthen the initial dip so the bass level falls more gradually." },
                { "hold", "Keep the bass dipped longer before recovery starts." },
                { "recovery", "Lengthen the return to full bass level. Recovery Curve sets how the level returns." },
                { "curve", "Choose how volume returns during Recovery. Custom reads the four recovery points." },
                { "fade", "Lengthen the final smoothing segment as the duck shape returns to unity." },
                { "restart", "Choose whether repeated triggers restart the dip, wait until it ends, or extend it from the current level after the first attack." },
                { "mix", "Blend the fixed ducked signal with the original. Higher mix makes the gain dip more audible." },
                { "target", "Choose the bass stem to apply the shaper to. A separate sub stem is required for sub-only ducking." },
                { "sub_mix", "Increase the fixed shaper depth on the separate sub when it is targeted." },
                { "adaptive", "Enable ducking that tracks the kick tail. Set Amount / Fixed Blend to mix it with the fixed shape." },
                { "adapt_amt", "Raise the blend toward kick-tail recovery and lower it toward the fixed shape." },
                { "adapt_min", "Lengthen the shortest adaptive recovery window so the bass cannot come back too early." },
                { "adapt_max", "Allow the adaptive recovery to wait longer for a long kick tail before timing out." },
                { "tail", "Set the level below which the kick tail can release the duck. Lower settings generally hold it longer." },
                { "speed", "Slow adaptive gain recovery after the kick tail clears." },
                { "adapt_attack", "Lengthen the ramp into adaptive reduction after a kick." },
                { "adapt_hold", "Hold adaptive reduction longer before it can begin recovery." },
                { "adapt_max_gr", "Allow deeper gain reduction. Reduce this limit to retain more bass under the kick." },
                { "adapt_mix", "Blend in more adaptive attenuation. Zero leaves that branch dry." },
                { "band_bypass", "Skip all three bands of multiband ducking. Other ducking processors keep their own states." },
                { "low_hz", "Raise the low/mid split to include more frequencies in the low ducking band." },
                { "high_hz", "Raise the mid/high split to leave fewer frequencies in the high ducking band." },
                { "low_only", "Limit multiband gain reduction to the low band to leave mids and highs present." },
                { "monitor", "Enable waveform, spectrum and overlap readings for kick/bass analysis." },
                { "spec_bypass", "Skip the selective spectral cuts used where kick and bass overlap." },
                { "spec_amount", "Increase the strength of overlap-driven frequency cuts." },
                { "spec_sens", "Raise sensitivity so smaller kick/bass overlaps can qualify for spectral ducking." },
                { "spec_low", "Raise the lowest frequency eligible for overlap cuts to preserve more sub." },
                { "spec_high", "Lower the highest frequency eligible for overlap cuts to preserve more harmonics." },
                { "spec_max", "Allow deeper notch cuts at overlapping frequencies." },
                { "spec_attack", "Increase the time for overlap cuts to build, softening their response to short peaks." },
                { "spec_release", "Make overlap cuts fade more slowly after the kick and bass separate." },
                { "polarity", "Flip bass polarity to change how its overlapping lows sum with the kick." },
                { "phase", "Rotate the main oscillator phases against the kick to change how their lows sum." },
                { "sub_phase", "Rotate the sub phase against the kick independently of the main oscillator phases." },
                { "time_offset", "Delay the bass by up to 10 ms to align its low cycles and onset with the kick." },
                { "phase_low", "Raise the lower boundary of phase measurement to ignore more of the deepest lows." },
                { "phase_high", "Lower the upper boundary of phase measurement to focus on bass." },
                { "phase_window", "Use a longer kick/bass capture to include more of the tail in the phase estimate." },
                { "route", "Send preview audio to the output, detection, both or neither." },
                { "preview_trigger", "Choose whether the preview kick plays manually, from the host grid or from MIDI." },
                { "sound", "Use the synthesized preview kick or play an imported sample. Missing sample files play silently." },
                { "start_hz", "Raise the synthesized kick's starting pitch for a brighter initial pitch drop." },
                { "end_hz", "Lower the pitch the synthesized kick settles at for a deeper tail." },
                { "pitch_decay", "Stretch how long the synthesized kick takes to fall toward End Frequency." },
                { "amp_decay", "Lengthen the synthesized kick's volume tail." },
                { "click", "Raise the short click layer to emphasize the synthesized kick onset." },
                { "drive", "Push the synthesized preview kick into more saturation." },
                { "level", "Raise the preview level on its selected route. Detector routing can change ducking response." },
                { "start", "Move the imported sample start later to trim some of its beginning." },
                { "end", "Move the imported sample end earlier to trim more of the tail." },
                { "tune", "Transpose the imported kick in semitones. Raising pitch also shortens playback." },
                { "sample_gain", "Raise imported sample gain before its preview routing and level." },
                { "fade_in", "Lengthen the ramp at the trimmed sample start for a softer onset." },
                { "fade_out", "Lengthen the fade at the trimmed sample end for a smoother tail." }
            });
            add (help, { "kick_point_1_", "kick_point_2_", "kick_point_3_", "kick_point_4_" }, {
                { "x", "Move this point later in Custom recovery. It stays ordered relative to its neighbors." },
                { "y", "Raise this Custom curve point so more bass comes back at that time." }
            });
            add (help, { "kick_low_", "kick_mid_", "kick_high_" }, {
                { "depth", "Increase the dip in this frequency band when kick energy reaches its detector threshold." },
                { "threshold", "Lower the threshold to let quieter kicks trigger this band's ducking." },
                { "attack", "Increase the time for this band's level to dip." },
                { "hold", "Keep this band's gain dipped longer before recovery." },
                { "release", "Increase the time before this band returns to its normal level." },
                { "curve", "Choose how the band's gain returns after the hold." },
                { "source", "Choose matching-band energy, broadband kick level, the selected trigger or one of the external and preview inputs." },
                { "bypass", "Skip the gain dip for this band, retaining the other band settings." }
            });
            add (help, { "macro_" }, {
                { "mass", "Increase weight and body through the profile's oscillator, sub or processing mappings." },
                { "rage", "Push toward the aggression defined by the profile's drive and tone mappings." },
                { "sub_force", "Push the low end through the profile's sub and bass mappings." },
                { "grind", "Add rough harmonic detail through the profile's distortion and exciter mappings." },
                { "pressure", "Increase density through the profile's dynamics and level mappings." },
                { "width", "Shape stereo spread through the current profile's width mappings." },
                { "darkness", "Move toward the darker character set by the profile's cutoff and tone mappings." },
                { "punch", "Emphasize the profile's transient or reverse-envelope character." },
                { "destruct", "Push progressively into the profile's extreme mappings. Some targets engage only past their activation point." },
                { "user_1", "Move the targets assigned in Macros > Mappings. An unmapped macro has no audible effect." },
                { "user_2", "Move the targets assigned in Macros > Mappings. An unmapped macro has no audible effect." },
                { "user_3", "Move the targets assigned in Macros > Mappings. An unmapped macro has no audible effect." },
                { "user_4", "Move the targets assigned in Macros > Mappings. An unmapped macro has no audible effect." }
            });
            return help;
        }
    }

    const char* modulatorHelp (const juce::String& field)
    {
        static const Help help {
            { "Rate (Hz)", "Increase how often this source cycles or updates in free time. Turn on Tempo Sync to use Division." },
            { "Tempo sync", "Derive timing from the host tempo. Editing beat divisions changes synced timing." },
            { "Division", "Choose the rate in beats. Shorter divisions produce faster motion." },
            { "Waveform", "Choose the LFO shape. Sine and triangle move smoothly, pulse switches levels and Custom reads the drawn curve." },
            { "Retrigger", "Choose the event that restarts the source, or let it run freely where offered." },
            { "One-shot", "Run one pass when triggered, then stop cycling until another trigger." },
            { "Bipolar source", "Center the LFO output around zero so it can move a destination both above and below its base." },
            { "Depth", "Scale the source before the matrix. Higher values allow stronger movement in all its routes." },
            { "Phase (turns)", "Move the starting position around the LFO cycle. One turn returns to the start." },
            { "Delay (ms)", "Wait longer after the trigger before the source starts its movement. A synced envelope uses Delay division." },
            { "Fade (ms)", "Bring in the LFO depth more gradually after its trigger." },
            { "Smooth (ms)", "Lengthen transitions between source values. More smoothing makes sudden changes rounder." },
            { "Skew", "Move the turning points earlier or later within the LFO cycle." },
            { "Pulse width", "Increase how much of the LFO cycle a pulse spends at its high level." },
            { "Mode", "Choose the shape of the source. Envelopes can use ADSR, additional stages or a drawn breakpoint curve. Random modes hold, smooth or walk between values." },
            { "Loop section", "Repeat the selected stages or part of the curve while the envelope is active." },
            { "Delay division", "Set the pause before Attack when the envelope uses Tempo Sync." },
            { "Attack (ms)", "Lengthen the envelope's rise or the follower's response to a rising input." },
            { "Attack division", "Set the rise length in Tempo Sync. Longer divisions reach the peak later." },
            { "Hold (ms)", "Keep the multi-stage envelope at full output longer before it falls." },
            { "Hold division", "Set peak hold duration with Tempo Sync enabled." },
            { "Decay (ms)", "Lengthen the transition from the envelope peak to the next level." },
            { "Decay division", "Set the envelope's post-peak fall time in Tempo Sync." },
            { "Sustain", "Raise the ADSR output held after decay until the note is released." },
            { "Release (ms)", "Lengthen the fall after note release for an envelope, or after the signal subsides for a follower." },
            { "Release division", "Set how long an envelope takes to fall after note-off in Tempo Sync." },
            { "Curve duration (ms)", "Stretch the entire breakpoint envelope in time." },
            { "Curve division", "Stretch the breakpoint envelope to this beat duration in Tempo Sync." },
            { "Attack tension", "Bend the rising segment to concentrate more change near one end of the attack." },
            { "Decay tension", "Bend the decay segment to bring the drop forward or hold the peak longer." },
            { "Release tension", "Bend the release segment to change when most of the fall happens." },
            { "First stage", "Choose the first multi-stage envelope stage repeated by Loop section." },
            { "Last stage", "Choose the final multi-stage envelope stage before the loop repeats." },
            { "Curve loop start", "Move the point where a repeating breakpoint envelope restarts. Zero is the start of the curve." },
            { "Curve loop end", "Move the point where the breakpoint envelope jumps back to its loop start." },
            { "Steps", "Set how many cells the sequence traverses before repeating." },
            { "Direction", "Choose how the cells are traversed: forward, reverse, ping-pong or random." },
            { "Seed", "Choose the deterministic starting number. The same seed and triggers reproduce the random decisions." },
            { "Gate length", "Increase how much of each sequencer step is held before it closes." },
            { "Glide", "Smooth transitions over a larger part of each sequencer step as this increases." },
            { "Swing", "Delay alternating steps. Higher values increase unevenness between steps." },
            { "Pattern phase", "Offset the starting position in the step pattern." },
            { "MIDI retrigger", "Restart the seeded random source on a note trigger to repeat the generated movement." },
            { "Minimum", "Raise the floor of generated random values to narrow movement from below." },
            { "Maximum", "Lower the ceiling of generated random values to narrow movement from above." },
            { "Signal", "Choose which audio tap the follower listens to. Routing restrictions prevent feedback into that tap." },
            { "Detector", "Choose Peak to follow transients or RMS to follow sustained level." },
            { "Input gain (dB)", "Raise the signal feeding the detector so it reacts more strongly at the same input level." },
            { "Sensitivity", "Increase how strongly the follower responds to its detector input." },
            { "Level for full output", "Raise the signal level needed for the follower to reach full scale." },
            { "Band limit", "Enable the follower's detector high-pass and low-pass to focus it on part of the signal." },
            { "High-pass (Hz)", "Raise the lower edge so the follower ignores more lows when Band Limit is on." },
            { "Low-pass (Hz)", "Lower the upper edge so the follower ignores more highs when Band Limit is on." },
            { "Invert", "Flip the source response so inputs that would produce higher values produce lower values." },
            { "Input minimum", "Raise the point at which the MIDI source starts moving within its mapped range." },
            { "Input maximum", "Lower the point at which the MIDI source reaches the top of its mapped range." },
            { "Scale", "Increase the amount of modulation sent by this MIDI source." },
            { "Step value", "Set this cell's output. Positive and negative values push assigned targets in opposite directions at positive route depth." },
            { "Probability", "Increase the chance this step emits its value. Full probability plays it every time." }
        };
        const auto found = help.find (field);
        return found == help.end() ? "" : found->second;
    }

    const char* parameterHelp (Param parameter)
    {
        static const auto help = makeParameterHelp();
        const auto found = help.find (specFor (parameter).id);
        return found == help.end() ? "" : found->second;
    }
}

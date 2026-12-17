// LP_NUM, LP_TOGGLE and LP_CHOICE are supplied by the parameter enum and layout.
LP_TOGGLE(eqBypass, eq, "eq_bypass", "Bypass", 1)
#define EQ_BAND(N, F) \
    LP_TOGGLE(eq##N##Enable, eq##N, "eq_" #N "_enable", "Enable", 0) \
    LP_CHOICE(eq##N##Type, eq##N, "eq_" #N "_type", "Filter", eqType, 0) \
    LP_NUM(eq##N##Hz, eq##N, "eq_" #N "_hz", "Frequency", F, "Hz", 20, 20000, 0.1f, 900) \
    LP_NUM(eq##N##Gain, eq##N, "eq_" #N "_gain", "Gain", 0, "dB", -18, 18, 0.1f, 0) \
    LP_NUM(eq##N##Q, eq##N, "eq_" #N "_q", "Q", 0.707f, "", 0.25f, 18, 0.001f, 1) \
    LP_CHOICE(eq##N##Slope, eq##N, "eq_" #N "_slope", "Pass Slope", eqSlope, 0) \
    LP_CHOICE(eq##N##Channel, eq##N, "eq_" #N "_channel", "Channel", eqChannel, 0) \
    LP_TOGGLE(eq##N##Dynamic, dyn##N, "eq_" #N "_dyn", "Enable", 0) \
    LP_NUM(eq##N##Threshold, dyn##N, "eq_" #N "_threshold", "Threshold", -24, "dBFS", -72, 0, 0.1f, -24) \
    LP_NUM(eq##N##Range, dyn##N, "eq_" #N "_range", "Maximum Gain Change", 6, "dB", 0, 18, 0.1f, 0) \
    LP_NUM(eq##N##Ratio, dyn##N, "eq_" #N "_ratio", "Ratio", 2, ":1", 1, 16, 0.01f, 3) \
    LP_NUM(eq##N##Attack, dyn##N, "eq_" #N "_attack", "Attack", 18, "ms", 2, 200, 0.1f, 25) \
    LP_NUM(eq##N##Release, dyn##N, "eq_" #N "_release", "Release", 140, "ms", 15, 1500, 0.1f, 150) \
    LP_NUM(eq##N##Detector, dyn##N, "eq_" #N "_detector", "Detector Frequency", F, "Hz", 20, 20000, 0.1f, 900) \
    LP_NUM(eq##N##Bandwidth, dyn##N, "eq_" #N "_bandwidth", "Detector Bandwidth", 1, "oct", 0.15f, 4, 0.01f, 1) \
    LP_CHOICE(eq##N##Direction, dyn##N, "eq_" #N "_direction", "Direction", direction, 0) \
    LP_CHOICE(eq##N##Detection, dyn##N, "eq_" #N "_detection", "Detector", detection, 1)
EQ_BAND(1, 55)
EQ_BAND(2, 110)
EQ_BAND(3, 220)
EQ_BAND(4, 440)
EQ_BAND(5, 880)
EQ_BAND(6, 1750)
EQ_BAND(7, 3500)
EQ_BAND(8, 7000)
#undef EQ_BAND

LP_TOGGLE(resBypass, resonance, "res_bypass", "Bypass", 1)
LP_CHOICE(resMode, resonance, "res_mode", "Mode", resonanceMode, 1)
LP_NUM(resAmount, resonance, "res_amount", "Amount", 50, "%", 0, 100, 0.1f, 0)
LP_NUM(resSensitivity, resonance, "res_sensitivity", "Sensitivity", 50, "%", 0, 100, 0.1f, 0)
LP_NUM(resLow, resonance, "res_low", "Low Frequency", 180, "Hz", 40, 10000, 0.1f, 600)
LP_NUM(resHigh, resonance, "res_high", "High Frequency", 8500, "Hz", 80, 20000, 0.1f, 2500)
LP_NUM(resMax, resonance, "res_max", "Maximum Attenuation", 5, "dB", 0, 18, 0.1f, 0)
LP_NUM(resAttack, resonance, "res_attack", "Attack", 85, "ms", 15, 500, 0.1f, 80)
LP_NUM(resRelease, resonance, "res_release", "Release", 330, "ms", 45, 2000, 0.1f, 250)
LP_NUM(resSelectivity, resonance, "res_selectivity", "Selectivity", 50, "%", 0, 100, 0.1f, 0)
LP_NUM(resMix, resonance, "res_mix", "Dry/Wet", 100, "%", 0, 100, 0.1f, 0)

LP_TOGGLE(mbBypass, multiband, "mb_bypass", "Bypass", 1)
LP_NUM(mbLow, multiband, "mb_low", "Low Split", 150, "Hz", 35, 1800, 0.1f, 220)
LP_NUM(mbHigh, multiband, "mb_high", "High Split", 2300, "Hz", 100, 16000, 0.1f, 2200)
LP_NUM(mbLink, multiband, "mb_link", "Stereo Link", 100, "%", 0, 100, 0.1f, 0)
#define COMPRESSOR(N, G, ID, A, R) \
    LP_NUM(N##Threshold, G, ID "_threshold", "Threshold", -18, "dBFS", -60, 0, 0.1f, -20) \
    LP_NUM(N##Ratio, G, ID "_ratio", "Ratio", 2, ":1", 1, 20, 0.01f, 3) \
    LP_NUM(N##Attack, G, ID "_attack", "Attack", A, "ms", 0.5f, 250, 0.1f, 20) \
    LP_NUM(N##Release, G, ID "_release", "Release", R, "ms", 10, 1600, 0.1f, 140) \
    LP_NUM(N##Knee, G, ID "_knee", "Knee", 6, "dB", 0, 24, 0.1f, 0) \
    LP_NUM(N##Makeup, G, ID "_makeup", "Makeup", 0, "dB", -18, 18, 0.1f, 0) \
    LP_NUM(N##Mix, G, ID "_mix", "Dry/Wet", 100, "%", 0, 100, 0.1f, 0)
#define MB_BAND(N, G, ID, A, R) \
    COMPRESSOR(N, G, ID, A, R) \
    LP_CHOICE(N##Detection, G, ID "_detector", "Detector", detection, 1) \
    LP_CHOICE(N##Direction, G, ID "_direction", "Direction", direction, 0) \
    LP_TOGGLE(N##Automatic, G, ID "_auto", "Automatic Makeup", 0) \
    LP_TOGGLE(N##Solo, G, ID "_solo", "Solo", 0) \
    LP_TOGGLE(N##Mute, G, ID "_mute", "Mute", 0) \
    LP_TOGGLE(N##Bypass, G, ID "_bypass", "Bypass", 0)
MB_BAND(mbL, mbL, "mb_l", 30, 180)
MB_BAND(mbM, mbM, "mb_m", 18, 130)
MB_BAND(mbH, mbH, "mb_h", 12, 100)
#undef MB_BAND

LP_TOGGLE(trBypass, transient, "tr_bypass", "Bypass", 1)
LP_CHOICE(trMode, transient, "tr_mode", "Mode", transientMode, 0)
LP_NUM(trAttack, transient, "tr_attack", "Attack", 0, "%", -100, 100, 0.1f, 0)
LP_NUM(trSustain, transient, "tr_sustain", "Sustain", 0, "%", -100, 100, 0.1f, 0)
LP_NUM(trSensitivity, transient, "tr_sensitivity", "Sensitivity", 50, "%", 0, 100, 0.1f, 0)
LP_NUM(trAttackMs, transient, "tr_attack_ms", "Attack Detection", 8, "ms", 1, 80, 0.1f, 8)
LP_NUM(trSustainMs, transient, "tr_sustain_ms", "Sustain Detection", 90, "ms", 12, 600, 0.1f, 85)
LP_NUM(trOutput, transient, "tr_output", "Output", 0, "dB", -18, 12, 0.1f, 0)
LP_NUM(trMix, transient, "tr_mix", "Dry/Wet", 100, "%", 0, 100, 0.1f, 0)

LP_TOGGLE(glBypass, glue, "gl_bypass", "Bypass", 1)
COMPRESSOR(gl, glue, "gl", 30, 150)
#undef COMPRESSOR
LP_NUM(glHp, glue, "gl_hp", "Detector High-pass", 100, "Hz", 20, 1200, 0.1f, 110)
LP_NUM(glLink, glue, "gl_link", "Stereo Link", 100, "%", 0, 100, 0.1f, 0)

LP_TOGGLE(exBypass, exciter, "ex_bypass", "Bypass", 1)
LP_CHOICE(exCharacter, exciter, "ex_character", "Harmonic Character", harmonics, 2)
LP_NUM(exLow, exciter, "ex_low", "Low Frequency", 350, "Hz", 100, 10000, 0.1f, 600)
LP_NUM(exHigh, exciter, "ex_high", "High Frequency", 5500, "Hz", 150, 20000, 0.1f, 4000)
LP_NUM(exDrive, exciter, "ex_drive", "Drive", 9, "dB", 0, 30, 0.1f, 0)
LP_NUM(exAmount, exciter, "ex_amount", "Amount", 20, "%", 0, 100, 0.1f, 0)
LP_NUM(exTone, exciter, "ex_tone", "Tone", 5500, "Hz", 500, 20000, 0.1f, 5000)
LP_NUM(exMix, exciter, "ex_mix", "Dry/Wet", 100, "%", 0, 100, 0.1f, 0)
LP_NUM(exOutput, exciter, "ex_output", "Output", 0, "dB", -18, 12, 0.1f, 0)

LP_TOGGLE(imBypass, imager, "im_bypass", "Bypass", 1)
LP_NUM(imMono, imager, "im_mono", "Mono Below", 115, "Hz", 25, 480, 0.1f, 120)
LP_NUM(imLow, imager, "im_low", "Low Width", 100, "%", 0, 150, 0.1f, 0)
LP_NUM(imMid, imager, "im_mid", "Mid Width", 100, "%", 0, 200, 0.1f, 0)
LP_NUM(imHigh, imager, "im_high", "High Width", 100, "%", 0, 200, 0.1f, 0)
LP_NUM(imBalance, imager, "im_balance", "Stereo Balance", 0, "%", -100, 100, 0.1f, 0)
LP_NUM(imMidSide, imager, "im_mid_side", "Mid/Side Balance", 0, "%", -100, 100, 0.1f, 0)
LP_NUM(imDecor, imager, "im_decor", "Decorrelation", 0, "%", 0, 100, 0.1f, 0)
LP_NUM(imWidth, imager, "im_width", "Global Width", 100, "%", 0, 200, 0.1f, 0)

LP_TOGGLE(clBypass, clipper, "cl_bypass", "Bypass", 1)
LP_CHOICE(clMode, clipper, "cl_mode", "Mode", clipMode, 1)
LP_NUM(clCurve, clipper, "cl_curve", "Soft Curve", 50, "%", 0, 100, 0.1f, 0)
LP_NUM(clAsym, clipper, "cl_asym", "Asymmetry", 25, "%", -80, 80, 0.1f, 0)
LP_NUM(clInput, clipper, "cl_input", "Input", 0, "dB", -18, 24, 0.1f, 0)
LP_NUM(clThreshold, clipper, "cl_threshold", "Threshold", -2, "dBFS", -24, 0, 0.1f, 0)
LP_NUM(clCeiling, clipper, "cl_ceiling", "Ceiling", -1, "dBFS", -18, 0, 0.1f, 0)
LP_NUM(clMix, clipper, "cl_mix", "Dry/Wet", 100, "%", 0, 100, 0.1f, 0)
LP_NUM(clOutput, clipper, "cl_output", "Output Trim", 0, "dB", -18, 12, 0.1f, 0)

LP_TOGGLE(liBypass, limiter, "li_bypass", "Bypass", 1)
LP_NUM(liInput, limiter, "li_input", "Input", 0, "dB", -18, 24, 0.1f, 0)
LP_NUM(liCeiling, limiter, "li_ceiling", "Ceiling", -1, "dBFS", -24, 0, 0.1f, 0)
LP_NUM(liRelease, limiter, "li_release", "Release", 90, "ms", 10, 1500, 0.1f, 90)
LP_NUM(liAhead, limiter, "li_ahead", "Lookahead", 4, "ms", 0, 10, 0.01f, 0)
LP_NUM(liLink, limiter, "li_link", "Stereo Link", 100, "%", 0, 100, 0.1f, 0)

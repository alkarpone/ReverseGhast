#include "SynthParameters.h"

namespace reverseghast
{
    dsp::KickSettings ParameterReader::kickSettings() const noexcept
    {
        using P = Param;
        using namespace dsp;
        const auto f = [this] (P p) { return read (p); };
        const auto pct = [&] (P p) { return 0.01f * f (p); };
        const auto index = [&] (P p) { return juce::roundToInt (f (p)); };
        const auto on = [&] (P p) { return f (p) >= 0.5f; };
        KickSettings s;
        s.detector = { static_cast<KickDetection> (index (P::kMode)), f (P::kGain), f (P::kSens), f (P::kThresh),
                       f (P::kHP), f (P::kLP), f (P::kHyst), f (P::kRetrig), f (P::kDetectHold) };
        s.rhythm = { static_cast<KickTrigger> (index (P::kTrigger)), static_cast<BassTiming> (index (P::kTiming)),
                     index (P::kDiv), index (P::kNote), pct (P::kGroove), pct (P::kSwing) };
        s.shape = { on (P::kBypass), on (P::kTime), pct (P::kDepth), f (P::kOffset), f (P::kAttack),
                    f (P::kHold), f (P::kRecovery), f (P::kFade), pct (P::kMix),
                    static_cast<DuckCurve> (index (P::kCurve)), static_cast<DuckRetrigger> (index (P::kRestart)),
                    static_cast<DuckTarget> (index (P::kTarget)), pct (P::kSubMix),
                    { { pct (P::kPoint1X), pct (P::kPoint2X), pct (P::kPoint3X), pct (P::kPoint4X) },
                      { pct (P::kPoint1Y), pct (P::kPoint2Y), pct (P::kPoint3Y), pct (P::kPoint4Y) } } };
        s.shape.custom.constrain();
        s.adaptive = { on (P::kAdaptive), pct (P::kAdaptAmt), f (P::kAdaptMin), f (P::kAdaptMax), f (P::kTail),
                       f (P::kSpeed), f (P::kAdaptAttack), f (P::kAdaptHold), f (P::kAdaptMaxGR), pct (P::kAdaptMix) };
        const auto band = [&] (P depth, P threshold, P attack, P hold, P release, P curve, P source, P bypass)
        {
            return KickSettings::Band { pct (depth), f (threshold), f (attack), f (hold), f (release),
                static_cast<DuckCurve> (index (curve)), static_cast<BandDetector> (index (source)), on (bypass) };
        };
        s.bands = { on (P::kBandBypass), on (P::kLowOnly), f (P::kLowHz), f (P::kHighHz),
            { band (P::kLowDepth, P::kLowThreshold, P::kLowAttack, P::kLowHold, P::kLowRelease,
                    P::kLowCurve, P::kLowSource, P::kLowBypass),
              band (P::kMidDepth, P::kMidThreshold, P::kMidAttack, P::kMidHold, P::kMidRelease,
                    P::kMidCurve, P::kMidSource, P::kMidBypass),
              band (P::kHighDepth, P::kHighThreshold, P::kHighAttack, P::kHighHold, P::kHighRelease,
                    P::kHighCurve, P::kHighSource, P::kHighBypass) } };
        s.spectrum = { on (P::kMonitor), on (P::kSpecBypass), pct (P::kSpecAmount), pct (P::kSpecSens),
                       f (P::kSpecLow), f (P::kSpecHigh), f (P::kSpecMax), f (P::kSpecAttack), f (P::kSpecRelease) };
        s.phase = { on (P::kPolarity), f (P::kPhase) / 360.0f, f (P::kSubPhase) / 360.0f,
                    f (P::kTimeOffset), f (P::kPhaseLow), f (P::kPhaseHigh), f (P::kPhaseWindow) };
        s.preview = { static_cast<PreviewRoute> (index (P::kRoute)),
                      static_cast<PreviewTrigger> (index (P::kPreviewTrigger)), on (P::kSound),
                      f (P::kStartHz), f (P::kEndHz), f (P::kPitchDecay), f (P::kAmpDecay), pct (P::kClick),
                      f (P::kDrive), f (P::kLevel), pct (P::kStart), pct (P::kEnd), f (P::kTune),
                      f (P::kSampleGain), f (P::kFadeIn), f (P::kFadeOut) };
        return s;
    }
}

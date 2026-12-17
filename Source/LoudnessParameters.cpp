#include "SynthParameters.h"

namespace reverseghast
{
    namespace
    {
        using P = Param;
        constexpr int offset (P a, P b) noexcept { return static_cast<int> (a) - static_cast<int> (b); }

        class Read
        {
        public:
            explicit Read (const ParameterReader& owner, int displacement = 0) : reader (owner), shift (displacement) {}
            float operator() (P p) const noexcept { return reader.read (static_cast<P> (static_cast<int> (p) + shift)); }
            bool on (P p) const noexcept { return operator() (p) >= 0.5f; }
            float percent (P p) const noexcept { return 0.01f * operator() (p); }
            int index (P p) const noexcept { return juce::roundToInt (operator() (p)); }

        private:
            const ParameterReader& reader;
            int shift;
        };

        dsp::CompressorSettings compressor (const Read& r, bool multiband) noexcept
        {
            dsp::CompressorSettings s;
            s.threshold = r (P::mbLThreshold);
            s.ratio = r (P::mbLRatio);
            s.attack = r (P::mbLAttack);
            s.release = r (P::mbLRelease);
            s.knee = r (P::mbLKnee);
            s.makeup = r (P::mbLMakeup);
            s.mix = r.percent (P::mbLMix);
            if (multiband)
            {
                s.detection = static_cast<dsp::Detection> (r.index (P::mbLDetection));
                s.direction = static_cast<dsp::Direction> (r.index (P::mbLDirection));
                s.automatic = r.on (P::mbLAutomatic);
                s.solo = r.on (P::mbLSolo);
                s.mute = r.on (P::mbLMute);
                s.bypass = r.on (P::mbLBypass);
            }
            return s;
        }
    }

    dsp::EqSettings ParameterReader::eqSettings() const noexcept
    {
        dsp::EqSettings s;
        s.bypass = Read (*this).on (P::eqBypass);
        constexpr std::array types { dsp::ToneFilter::peak, dsp::ToneFilter::lowShelf, dsp::ToneFilter::highShelf,
                                     dsp::ToneFilter::lowPass, dsp::ToneFilter::highPass, dsp::ToneFilter::notch,
                                     dsp::ToneFilter::bandPass };
        for (size_t i = 0; i < s.bands.size(); ++i)
        {
            const Read r (*this, static_cast<int> (i) * offset (P::eq2Enable, P::eq1Enable));
            s.bands[i] = { r.on (P::eq1Enable), types[static_cast<size_t> (std::clamp (r.index (P::eq1Type), 0, static_cast<int> (types.size()) - 1))],
                           static_cast<dsp::EqChannel> (r.index (P::eq1Channel)), r (P::eq1Hz), r (P::eq1Gain),
                           r (P::eq1Q), r.index (P::eq1Slope),
                           { r.on (P::eq1Dynamic), r (P::eq1Threshold), r (P::eq1Range), r (P::eq1Ratio),
                             r (P::eq1Attack), r (P::eq1Release), r (P::eq1Detector), r (P::eq1Bandwidth),
                             static_cast<dsp::Direction> (r.index (P::eq1Direction)),
                             static_cast<dsp::Detection> (r.index (P::eq1Detection)) } };
        }
        return s;
    }

    dsp::AdvancedClipSettings ParameterReader::clipSettings() const noexcept
    {
        const Read r (*this);
        return { r.on (P::clBypass), static_cast<dsp::ClipMode> (r.index (P::clMode)),
                 r.percent (P::clCurve), r.percent (P::clAsym), r (P::clInput), r (P::clThreshold),
                 r (P::clCeiling), r.percent (P::clMix), r (P::clOutput) };
    }

    dsp::LoudnessSettings ParameterReader::loudnessSettings() const noexcept
    {
        const Read r (*this);
        dsp::LoudnessSettings s;
        s.eq = eqSettings();
        s.resonance = { r.on (P::resBypass), r.percent (P::resAmount), r.percent (P::resSensitivity),
                        r (P::resLow), r (P::resHigh), r (P::resMax), r (P::resAttack), r (P::resRelease),
                        r.percent (P::resSelectivity), r.percent (P::resMix),
                        static_cast<dsp::ResonanceMode> (r.index (P::resMode)) };
        s.multiband = { r.on (P::mbBypass), r (P::mbLow), r (P::mbHigh), r.percent (P::mbLink), {
            compressor (r, true), compressor (Read (*this, offset (P::mbMThreshold, P::mbLThreshold)), true),
                                  compressor (Read (*this, offset (P::mbHThreshold, P::mbLThreshold)), true) } };
        s.transient = { r.on (P::trBypass), r.on (P::trMode), r.percent (P::trAttack), r.percent (P::trSustain),
                        r.percent (P::trSensitivity), r (P::trAttackMs), r (P::trSustainMs),
                        r (P::trOutput), r.percent (P::trMix) };
        s.glue = { r.on (P::glBypass), r (P::glHp), r.percent (P::glLink),
                   compressor (Read (*this, offset (P::glThreshold, P::mbLThreshold)), false) };
        s.exciter = { r.on (P::exBypass), r (P::exLow), r (P::exHigh), r (P::exDrive),
                      r.percent (P::exAmount), r (P::exTone), r.percent (P::exMix), r (P::exOutput),
                      static_cast<dsp::Harmonics> (r.index (P::exCharacter)) };
        s.imager = { r.on (P::imBypass), r (P::imMono), r.percent (P::imLow), r.percent (P::imMid), r.percent (P::imHigh),
                     r.percent (P::imBalance), r.percent (P::imMidSide), r.percent (P::imDecor), r.percent (P::imWidth) };
        s.clip = clipSettings();
        s.limiter = { r.on (P::liBypass), r (P::liInput), r (P::liCeiling), r (P::liRelease),
                      r (P::liAhead), r.percent (P::liLink) };
        return s;
    }
}

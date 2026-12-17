#include "DistortionEngine.h"
#include "DistortionProcessor.h"
#include "Waveshapers.h"

namespace reverseghast::dsp
{
    namespace
    {
        float curve (Algorithm algorithm, float x, float shape) noexcept
        {
            switch (algorithm)
            {
                case Algorithm::soft:
                    return Waveshapers::softClip (x * (0.65f + 0.7f * shape));

                case Algorithm::hard:
                {
                    const auto threshold = 1.0f - 0.75f * shape;
                    return Distortion::hardClip (x / threshold) * threshold;
                }

                case Algorithm::tube:
                    return Distortion::tanhShape (x + (0.12f + 0.65f * shape) * x * x / (1.0f + std::abs (x)));

                case Algorithm::tape:
                    return x / std::sqrt (1.0f + (0.5f + 3.5f * shape) * x * x);

                case Algorithm::diode:
                {
                    const auto knee = x < 0.0f ? 1.0f - 0.62f * shape : 1.0f + 0.25f * shape;
                    return x / (1.0f + std::abs (x) / knee);
                }

                case Algorithm::asymmetric:
                    return x < 0.0f ? Distortion::tanhShape (x * (0.24f + 0.65f * shape)) * 0.64f
                                    : Waveshapers::softClip (x);

                case Algorithm::foldback:
                {
                    const auto threshold = 0.92f - 0.72f * shape;
                    return Distortion::wavefold (x / threshold) * threshold;
                }

                case Algorithm::wavefold:
                {
                    const auto folded = (0.65f + 3.35f * shape) * x;
                    return Distortion::wavefold (folded + 0.2f * std::sin (folded));
                }

                case Algorithm::sine:
                    return std::sin ((0.75f + 2.4f * shape) * x);

                case Algorithm::polynomial:
                {
                    const auto t = Waveshapers::hardClip (x);
                    return t * (1.0f + shape * (1.0f - t * t) * (1.0f - 3.0f * t * t));
                }

                case Algorithm::crush:
                {
                    // Same signed quantisation strategy as the BassMutator texture band.
                    const auto levels = std::exp2 (15.0f - 13.0f * shape) - 1.0f;
                    return std::round (Waveshapers::hardClip (x) * levels) / levels;
                }

                case Algorithm::reduce: return Waveshapers::hardClip (x);
                case Algorithm::count:  break;
            }
            return 0.0f;
        }
    }

    float distortionTransfer (Algorithm algorithm, float input, float driveGain, float shape, float bias) noexcept
    {
        const auto offset = hasBias (algorithm) ? bias * 0.55f : 0.0f;
        const auto driven = std::clamp (finiteSample (input * driveGain), -48.0f, 48.0f);
        const auto result = curve (algorithm, driven + offset, shape);
        return offset == 0.0f ? result : result - curve (algorithm, offset, shape);
    }
}

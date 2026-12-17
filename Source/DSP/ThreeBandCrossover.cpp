#include "ThreeBandCrossover.h"

namespace reverseghast::dsp
{
		void ThreeBandCrossover::prepare (const juce::dsp::ProcessSpec& spec)
		{
				sampleRate = spec.sampleRate;

				subSplit.prepare (spec);
				textureSplit.prepare (spec);
				subAllpass.prepare (spec);

				subSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
				textureSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
				subAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass);

				reset();
		}

		void ThreeBandCrossover::reset()
		{
				subSplit.reset();
				textureSplit.reset();
				subAllpass.reset();
		}

		std::array<float, 2> ThreeBandCrossover::orderedFrequencies (double rate, float low, float high) noexcept
		{
				const auto limit = static_cast<float> (rate * 0.45);
				const auto lower = juce::jlimit (20.0f, limit / 1.5f, low);
				return { lower, juce::jlimit (lower * 1.5f, limit, high) };
		}

		void ThreeBandCrossover::updateParameters (float subCrossoverHz, float textureCrossoverHz)
		{
				const auto hz = orderedFrequencies (sampleRate, subCrossoverHz, textureCrossoverHz);
				subSplit.setCutoffFrequency (hz[0]);
				textureSplit.setCutoffFrequency (hz[1]);
				subAllpass.setCutoffFrequency (hz[1]);
		}

		std::array<float, 3> ThreeBandCrossover::splitSample (int channel, float sample) noexcept
		{
				float low = 0.0f, upper = 0.0f, mid = 0.0f, high = 0.0f;
				subSplit.processSample (channel, sample, low, upper);
				textureSplit.processSample (channel, upper, mid, high);
				return { subAllpass.processSample (channel, low), mid, high };
		}

		void ThreeBandCrossover::process (const juce::AudioBuffer<float>& input,
																			juce::AudioBuffer<float>& subBand,
																			juce::AudioBuffer<float>& bodyBand,
																			juce::AudioBuffer<float>& textureBand) noexcept
		{
				const auto numChannels = input.getNumChannels();
				const auto numSamples  = input.getNumSamples();

				for (int channel = 0; channel < numChannels; ++channel)
				{
						const auto* in = input.getReadPointer (channel);
						auto* sub     = subBand.getWritePointer (channel);
						auto* body    = bodyBand.getWritePointer (channel);
						auto* texture = textureBand.getWritePointer (channel);

						for (int i = 0; i < numSamples; ++i)
						{
								const auto bands = splitSample (channel, in[i]);
								sub[i] = bands[0];
								body[i] = bands[1];
								texture[i] = bands[2];
						}
				}
		}
}

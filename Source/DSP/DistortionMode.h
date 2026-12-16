#pragma once

namespace reverseghast::dsp
{
		enum class DistortionMode
		{
				softClip = 0,
				hardClip,
				tanh,
				wavefold,
				rectify,
				numModes
		};
}

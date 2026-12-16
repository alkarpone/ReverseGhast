#pragma once

namespace reverseghast::dsp
{
		enum class MotionShape
		{
				sine = 0,
				triangle,
				saw,
				square,
				sampleAndHold,
				numShapes
		};

		enum class MotionDivision
		{
				whole = 0,
				halfDotted,
				half,
				halfTriplet,
				quarterDotted,
				quarter,
				quarterTriplet,
				eighthDotted,
				eighth,
				eighthTriplet,
				sixteenthDotted,
				sixteenth,
				sixteenthTriplet,
				numDivisions
		};

		inline double getDivisionInBeats (MotionDivision division) noexcept
		{
				switch (division)
				{
						case MotionDivision::whole:            return 4.0;
						case MotionDivision::halfDotted:       return 3.0;
						case MotionDivision::half:             return 2.0;
						case MotionDivision::halfTriplet:      return 4.0 / 3.0;
						case MotionDivision::quarterDotted:    return 1.5;
						case MotionDivision::quarter:          return 1.0;
						case MotionDivision::quarterTriplet:   return 2.0 / 3.0;
						case MotionDivision::eighthDotted:     return 0.75;
						case MotionDivision::eighth:           return 0.5;
						case MotionDivision::eighthTriplet:    return 1.0 / 3.0;
						case MotionDivision::sixteenthDotted:  return 0.375;
						case MotionDivision::sixteenth:        return 0.25;
						case MotionDivision::sixteenthTriplet: return 1.0 / 6.0;
						case MotionDivision::numDivisions:
						default:                               return 1.0;
				}
		}
}

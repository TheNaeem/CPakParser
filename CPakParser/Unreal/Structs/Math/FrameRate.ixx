export module CPakParser.Math.FrameRate;

import CPakParser.Core;

// Runtime/Core/Public/Misc/FrameRate.h: FFrameRate.
export struct FFrameRate
{
	int32_t Numerator = 0;
	int32_t Denominator = 1;

	friend FArchive& operator<<(FArchive& Ar, FFrameRate& Value)
	{
		return Ar << Value.Numerator << Value.Denominator;
	}
};

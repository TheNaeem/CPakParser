export module CPakParser.Math.FBox;

export import CPakParser.Math.FVector;
import CPakParser.Core;

import <cstdint>;

export struct FBox
{
	FBox() = default;

	FVector Min;
	FVector Max;
	uint8_t IsValid;

	friend FArchive& operator<<(FArchive& Ar, FBox& Box)
	{
		return Ar << Box.Min << Box.Max << Box.IsValid;
	}
};

export struct FBox2D
{
	FBox2D() = default;

	FVector2D Min;
	FVector2D Max;
	// Runtime/Core/Public/Math/Box2D.h: TBox2 stores a one-byte validity flag.
	uint8_t bIsValid;

	friend FArchive& operator<<(FArchive& Ar, FBox2D& Box)
	{
		return Ar << Box.Min << Box.Max << Box.bIsValid;
	}
};

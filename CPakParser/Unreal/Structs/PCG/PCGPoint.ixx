export module CPakParser.PCG.Point;

import CPakParser.Core;
import CPakParser.Versions.NativeStructs;
import CPakParser.Math.Transform;
import CPakParser.Math.FVector;
import <vector>;

// Plugins/PCG/Source/PCG/Public/PCGPoint.h: FPCGPoint.
export struct FPCGPoint
{
	FTransform Transform;
	float Density = 1.0f;
	FVector BoundsMin{-1.0, -1.0, -1.0};
	FVector BoundsMax{1.0, 1.0, 1.0};
	FVector4 Color{1.0, 1.0, 1.0, 1.0};
	float Steepness = 0.5f;
	int32_t Seed = 0;
	int64_t MetadataEntry = -1;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::FortniteReleaseBranchCustomObjectVersion(Ar) >= FNativeStructVersion::PCGPointStructuredSerializer;
	}

	friend FArchive& operator<<(FArchive& Ar, FPCGPoint& Value)
	{
		uint8_t Mask = 0;
		Ar << Mask << Value.Transform;
		if (Mask & (1 << 0)) Ar << Value.Density;
		if (Mask & (1 << 1)) Ar << Value.BoundsMin;
		if (Mask & (1 << 2)) Ar << Value.BoundsMax;
		if (Mask & (1 << 3)) Ar << Value.Color;
		if (Mask & (1 << 4)) Ar << Value.Steepness;
		if (Mask & (1 << 5)) Ar << Value.Seed;
		if (Mask & (1 << 6)) Ar << Value.MetadataEntry;
		return Ar;
	}
};

// Plugins/PCG/Source/PCG/Public/Data/PCGPointArray.h: FPCGPointArrayProperty.
export template <typename T>
struct FPCGPointArrayProperty
{
	int32_t NumValues = 0;
	T Value{};
	std::vector<T> Values;

	friend FArchive& operator<<(FArchive& Ar, FPCGPointArrayProperty& Property)
	{
		Ar << Property.NumValues << Property.Value;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Property.Values;
		return Ar;
	}
};
// Plugins/PCG/Source/PCG/Public/Data/PCGPointArray.h: FPCGPointArray.
export struct FPCGPointArray
{
	int32_t NumPoints = 0;
	FPCGPointArrayProperty<FTransform> Transform;
	FPCGPointArrayProperty<float> Density;
	FPCGPointArrayProperty<FVector> BoundsMin;
	FPCGPointArrayProperty<FVector> BoundsMax;
	FPCGPointArrayProperty<FVector4> Color;
	FPCGPointArrayProperty<float> Steepness;
	FPCGPointArrayProperty<int32_t> Seed;
	FPCGPointArrayProperty<int64_t> MetadataEntry;

	friend FArchive& operator<<(FArchive& Ar, FPCGPointArray& Value)
	{
		return Ar << Value.NumPoints << Value.Transform << Value.Density << Value.BoundsMin << Value.BoundsMax
			<< Value.Color << Value.Steepness << Value.Seed << Value.MetadataEntry;
	}
};

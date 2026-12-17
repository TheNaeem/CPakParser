export module CPakParser.Math.Shapes;

import CPakParser.Core;
import CPakParser.Math.FVector;
import CPakParser.Math.VectorComponents;
import <type_traits>;

// Runtime/Core/Public/Math/Box.h and Box2D.h: TBox and TBox2.
export template <typename VectorType>
struct TNativeBox
{
	VectorType Min{};
	VectorType Max{};
	uint8_t IsValid = 0;

	friend FArchive& operator<<(FArchive& Ar, TNativeBox& Value)
	{
		return Ar << Value.Min << Value.Max << Value.IsValid;
	}
};

// Runtime/Core/Public/Math/Plane.h and Sphere.h: the unsuffixed types use the package's FReal width.
export inline FArchive& SerializeNativeReal(FArchive& Ar, double& Value)
{
	if (Ar.UEVer() >= EUnrealEngineObjectUE5Version::LARGE_WORLD_COORDINATES)
		return Ar << Value;

	float LegacyValue = 0;
	Ar << LegacyValue;
	Value = LegacyValue;
	return Ar;
}

// Runtime/Core/Public/Math/Plane.h: TPlane.
export template <typename VectorType, typename ScalarType>
struct TPlane
{
	VectorType Normal{};
	ScalarType W{};

	friend FArchive& operator<<(FArchive& Ar, TPlane& Value)
	{
		Ar << Value.Normal;
		if constexpr (std::is_same_v<VectorType, FVector>)
			return SerializeNativeReal(Ar, Value.W);
		return Ar << Value.W;
	}
};

// Runtime/Core/Public/Math/Sphere.h: TSphere.
export template <typename VectorType, typename ScalarType>
struct TSphere
{
	VectorType Center{};
	ScalarType W{};

	friend FArchive& operator<<(FArchive& Ar, TSphere& Value)
	{
		Ar << Value.Center;
		if constexpr (std::is_same_v<VectorType, FVector>)
			return SerializeNativeReal(Ar, Value.W);
		return Ar << Value.W;
	}
};
// Runtime/Core/Public/Math/CapsuleShape.h: FCapsuleShape.
export struct FCapsuleShape
{
	FVector Center{};
	double Radius = 0;
	FVector Orientation{};
	double Length = 0;

	friend FArchive& operator<<(FArchive& Ar, FCapsuleShape& Value)
	{
		Ar << Value.Center;
		SerializeNativeReal(Ar, Value.Radius);
		Ar << Value.Orientation;
		return SerializeNativeReal(Ar, Value.Length);
	}
};
// Runtime/Core/Public/Math/TwoVectors.h: FTwoVectors.
export struct FTwoVectors
{
	FVector V1{};
	FVector V2{};

	friend FArchive& operator<<(FArchive& Ar, FTwoVectors& Value)
	{
		return Ar << Value.V1 << Value.V2;
	}
};

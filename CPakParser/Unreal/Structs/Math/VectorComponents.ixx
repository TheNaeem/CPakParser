export module CPakParser.Math.VectorComponents;

import CPakParser.Core;

// Runtime/Core/Public/Math/Vector2D.h: vector component serialization.
export template <typename T>
struct TVector2
{
	T X{};
	T Y{};

	friend FArchive& operator<<(FArchive& Ar, TVector2& Value)
	{
		return Ar << Value.X << Value.Y;
	}
};

// Runtime/Core/Public/Math/Vector.h: vector component serialization.
export template <typename T>
struct TVector3
{
	T X{};
	T Y{};
	T Z{};

	friend FArchive& operator<<(FArchive& Ar, TVector3& Value)
	{
		return Ar << Value.X << Value.Y << Value.Z;
	}
};

// Runtime/Core/Public/Math/Vector4.h: vector component serialization.
export template <typename T>
struct TVector4
{
	T X{};
	T Y{};
	T Z{};
	T W{};

	friend FArchive& operator<<(FArchive& Ar, TVector4& Value)
	{
		return Ar << Value.X << Value.Y << Value.Z << Value.W;
	}
};

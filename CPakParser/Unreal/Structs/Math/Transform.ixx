export module CPakParser.Math.Transform;

import CPakParser.Core;
import CPakParser.Math.Quat;
import CPakParser.Math.FVector;
import CPakParser.Math.VectorComponents;

// Runtime/Core/Public/Math/TransformNonVectorized.h: TTransform::Serialize.
export template <typename QuatType, typename VectorType>
struct TTransform
{
	QuatType Rotation{};
	VectorType Translation{};
	VectorType Scale3D{};

	friend FArchive& operator<<(FArchive& Ar, TTransform& Value)
	{
		return Ar << Value.Rotation << Value.Translation << Value.Scale3D;
	}
};

export using FTransform3f = TTransform<FQuat4f, TVector3<float>>;
export using FTransform3d = TTransform<FQuat4d, TVector3<double>>;
export using FTransform = TTransform<FQuat, FVector>;

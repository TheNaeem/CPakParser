export module CPakParser.Curves.Spline;

import CPakParser.Core;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
// Runtime/Engine/Private/Curves/Splines/TangentSpline.cpp: tangent spline payload types.
import CPakParser.Math.FVector;
import CPakParser.Math.Quat;
import CPakParser.Math.Rotator;
import CPakParser.Math.Transform;
import CPakParser.Math.VectorComponents;
import CPakParser.Math.Color;
import CPakParser.Core.FName;
import CPakParser.Localization.Text;
import CPakParser.Versions.NativeStructs;
import <any>;
import <memory>;
import <type_traits>;
import <vector>;

// Runtime/Core/Public/Math/InterpCurvePoint.h: FInterpCurvePoint.
export template <typename T>
struct FSplineInterpPoint
{
	float Input = 0;
	T Output{};
	T ArriveTangent{};
	T LeaveTangent{};
	uint8_t InterpMode = 0;

	friend FArchive& operator<<(FArchive& Ar, FSplineInterpPoint& Point)
	{
		return Ar << Point.Input << Point.Output << Point.ArriveTangent << Point.LeaveTangent << Point.InterpMode;
	}
};

// Runtime/Core/Public/Math/InterpCurve.h: FInterpCurve.
export template <typename T>
struct FSplineInterpCurve
{
	std::vector<FSplineInterpPoint<T>> Points;
	bool bIsLooped = false;
	float LoopKeyOffset = 0;

	friend FArchive& operator<<(FArchive& Ar, FSplineInterpCurve& Curve)
	{
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Curve.Points;
		if (Ar.UEVer() >= VER_UE4_INTERPCURVE_SUPPORTS_LOOPING)
			Ar << Curve.bIsLooped << Curve.LoopKeyOffset;
		return Ar;
	}
};

// Runtime/GeometryCore/Public/Splines/SplineInterfaces.h: TSplineInterface::Serialize.
export struct FSplineTypeHeader
{
	int32_t Version = 0;
	uint32_t TypeId = 0;
	uint8_t PreInfinityMode = 0;
	uint8_t PostInfinityMode = 0;

	friend FArchive& operator<<(FArchive& Ar, FSplineTypeHeader& Header)
	{
		return Ar << Header.Version << Header.TypeId << Header.PreInfinityMode << Header.PostInfinityMode;
	}
};

// Runtime/GeometryCore/Public/Splines/BSpline.h: TBSpline::Serialize.
export template <typename T>
struct TSplineTangentCurve
{
	struct FKnot
	{
		float Value = 0;
		uint32_t Multiplicity = 0;
	};

	FSplineTypeHeader TangentSpline;
	FSplineTypeHeader BSpline;
	std::vector<T> Values;
	std::vector<FKnot> PairKnots;
	bool bIsClosedLoop = false;
	bool bClampEnds = false;
	float LoopKnotDelta = 1.0f;
	float Tension = 0;
	std::vector<uint8_t> TangentModes;
	bool bStationaryEndpoint = false;

	void SerializeData(FArchive& Ar)
	{
		Ar << BSpline;
		if constexpr (std::is_same_v<T, bool>)
		{
			// Runtime/Core/Public/Containers/Array.h: serialized TArray count.
			int32_t Count = 0;
			Ar << Count;
			if (!Ar.CanRead(int64_t(Count) * int64_t(sizeof(uint32_t))))
				throw std::runtime_error("Invalid native array count");
			Values.resize(Count);
			for (size_t Index = 0; Index < Values.size(); ++Index)
			{
				bool Value = false;
				Ar << Value;
				Values[Index] = Value;
			}
		}
		else
		{
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Values;
		}
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(PairKnots);
		Ar << bIsClosedLoop << bClampEnds;

		// Runtime/GeometryCore/Public/Splines/PolyBezierSpline.h: TPolyBezierSpline::Serialize.
		if (FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::SplineComponentReparameterizeOnLoad)
			Ar << LoopKnotDelta;

		// Runtime/GeometryCore/Public/Splines/TangentBezierSpline.h: TTangentBezierSpline::Serialize.
		Ar << Tension;
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(TangentModes);
		Ar << bStationaryEndpoint;
	}
};

// Runtime/GeometryCore/Public/Splines/SplineTypeId.h: FSplineTypeId::GenerateTypeId.
constexpr uint32_t SplineNameHash(const char* Name)
{
	uint32_t Hash = 2166136261u;
	for (; *Name; ++Name)
		Hash = (Hash ^ uint8_t(*Name)) * 16777619u;
	return Hash & 0xFFFF;
}

constexpr uint32_t TangentSplineTypeId(const char* ValueTypeName)
{
	return (SplineNameHash("TangentBezier") << 16) | SplineNameHash(ValueTypeName);
}

// Runtime/GeometryCore/Public/Splines/MultiSpline.h: TMultiSpline::FChildSpline.
export struct FSplineAttributeChannel
{
	FName Name;
	uint8_t MappingRangeSpace = 0;
	float Min = 0;
	float Max = 0;
	FSplineTypeHeader Header;
	std::any Curve;

	template <typename T>
	void ReadCurve(FArchive& Ar)
	{
		auto Data = std::make_shared<TSplineTangentCurve<T>>();
		Data->TangentSpline = Header;
		Data->SerializeData(Ar);
		Curve = std::move(Data);
	}

	friend FArchive& operator<<(FArchive& Ar, FSplineAttributeChannel& Channel)
	{
		Ar << Channel.Name << Channel.MappingRangeSpace << Channel.Min << Channel.Max << Channel.Header;
		// Runtime/GeometryCore/Public/Splines/BuiltInAttributeTypes.h: built-in spline attribute type names.
		switch (Channel.Header.TypeId)
		{
		case TangentSplineTypeId("Float"): Channel.ReadCurve<float>(Ar); break;
		case TangentSplineTypeId("Double"): Channel.ReadCurve<double>(Ar); break;
		case TangentSplineTypeId("Int32"): Channel.ReadCurve<int32_t>(Ar); break;
		case TangentSplineTypeId("Bool"): Channel.ReadCurve<bool>(Ar); break;
		case TangentSplineTypeId("Vector"): Channel.ReadCurve<FVector>(Ar); break;
		case TangentSplineTypeId("Vector2D"): Channel.ReadCurve<FVector2D>(Ar); break;
		case TangentSplineTypeId("Vector3f"): Channel.ReadCurve<TVector3<float>>(Ar); break;
		case TangentSplineTypeId("Vector4"): Channel.ReadCurve<FVector4>(Ar); break;
		case TangentSplineTypeId("Quat"): Channel.ReadCurve<FQuat>(Ar); break;
		case TangentSplineTypeId("Rotator"): Channel.ReadCurve<FRotator>(Ar); break;
		case TangentSplineTypeId("Transform"): Channel.ReadCurve<FTransform>(Ar); break;
		case TangentSplineTypeId("LinearColor"): Channel.ReadCurve<FLinearColor>(Ar); break;
		case TangentSplineTypeId("Color"): Channel.ReadCurve<FColor>(Ar); break;
		case TangentSplineTypeId("Name"): Channel.ReadCurve<FName>(Ar); break;
		case TangentSplineTypeId("String"): Channel.ReadCurve<std::string>(Ar); break;
		case TangentSplineTypeId("Text"): Channel.ReadCurve<FText>(Ar); break;
		default: throw std::runtime_error("Unknown spline attribute channel type");
		}
		return Ar;
	}
};

// Runtime/Engine/Private/Curves/Splines/TangentSpline.cpp: FTangentSpline::Serialize.
export struct FTangentSplineData
{
	FSplineTypeHeader MultiSpline;
	TSplineTangentCurve<FVector> PositionCurve;
	std::vector<FSplineAttributeChannel> AttributeChannels;
	int32_t ReparamStepsPerSegment = 0;

	friend FArchive& operator<<(FArchive& Ar, FTangentSplineData& Data)
	{
		Ar << Data.MultiSpline << Data.PositionCurve.TangentSpline;
		Data.PositionCurve.SerializeData(Ar);
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Data.AttributeChannels;
		return Ar << Data.ReparamStepsPerSegment;
	}
};

// Runtime/Engine/Private/Curves/Spline.cpp: FSpline::SerializeLoad.
export struct FSpline
{
	uint8_t Implementation = 0;
	FSplineInterpCurve<FVector> PositionCurve;
	FSplineInterpCurve<FQuat> RotationCurve;
	FSplineInterpCurve<FVector> ScaleCurve;
	FSplineInterpCurve<float> ReparamTable;
	FTangentSplineData TangentData;

	friend FArchive& operator<<(FArchive& Ar, FSpline& Value)
	{
		Ar << Value.Implementation;
		switch (Value.Implementation)
		{
		case 0: return Ar;
		case 1: return Ar << Value.PositionCurve << Value.RotationCurve << Value.ScaleCurve << Value.ReparamTable;
		case 2: return Ar << Value.TangentData;
		default: throw std::runtime_error("Unknown spline implementation");
		}
	}
};

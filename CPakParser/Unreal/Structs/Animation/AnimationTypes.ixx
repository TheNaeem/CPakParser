export module CPakParser.Animation.Types;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
// Runtime/Engine/Classes/Animation/AnimSequence.h: FRawAnimSequenceTrack key types.
import CPakParser.Math.VectorComponents;
import CPakParser.Math.Quat;
import CPakParser.Paths.SoftObjectPath;
import <vector>;

// Runtime/Engine/Classes/Animation/AnimSequence.h: FRawAnimSequenceTrack::Serialize uses bulk TArrays.
template <typename T>
void ReadAnimKeys(FArchive& Ar, std::vector<T>& Keys, int32_t Width)
{
	// Runtime/Engine/Classes/Animation/AnimSequence.h: FRawAnimSequenceTrack bulk key headers.
	int32_t ElementSize = 0, Count = 0;
	Ar << ElementSize << Count;
	if (!Ar.CanRead(int64_t(Count) * Width) || (Count && ElementSize != Width))
		throw std::runtime_error("Unexpected animation key width");
	Keys.resize(Count);
	for (auto& Key : Keys)
		Ar << Key;
}
// Runtime/Engine/Classes/Animation/AnimSequence.h: FRawAnimSequenceTrack.
export struct FRawAnimSequenceTrack
{
	std::vector<TVector3<float>> PosKeys;
	std::vector<FQuat4f> RotKeys;
	std::vector<TVector3<float>> ScaleKeys;

	friend FArchive& operator<<(FArchive& Ar, FRawAnimSequenceTrack& Value)
	{
		ReadAnimKeys(Ar, Value.PosKeys, 3 * sizeof(float));
		ReadAnimKeys(Ar, Value.RotKeys, 4 * sizeof(float));
		if (Ar.UEVer() >= VER_UE4_ANIM_SUPPORT_NONUNIFORM_SCALE_ANIMATION)
			ReadAnimKeys(Ar, Value.ScaleKeys, 3 * sizeof(float));
		return Ar;
	}
};
// Runtime/Engine/Public/Animation/AttributeIdentifier.h: FAnimationAttributeIdentifier.
export struct FAnimationAttributeIdentifier
{
	FName Name;
	FName BoneName;
	int32_t BoneIndex = 0;
	FSoftObjectPath ScriptStructPath;

	friend FArchive& operator<<(FArchive& Ar, FAnimationAttributeIdentifier& Value)
	{
		return Ar << Value.Name << Value.BoneName << Value.BoneIndex << Value.ScriptStructPath;
	}
};
// Runtime/Engine/Public/Animation/AttributeCurve.h: FAttributeCurve.
export struct FAttributeCurve
{
	std::vector<float> Times;
	FSoftObjectPath ScriptStructPath;
	std::vector<UObjectPtr> Values;

	friend FArchive& operator<<(FArchive& Ar, FAttributeCurve& Value)
	{
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Times);
		Ar << Value.ScriptStructPath;
		const auto Path = Value.ScriptStructPath.GetAssetPathString();
		if (Path.empty() || Path == "None")
			return Ar;

		const auto StructName = Path.substr(Path.find_last_of('.') + 1);
		for (size_t Index = 0; Index < Value.Times.size(); ++Index)
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Value.Values.push_back(ReadStructProperties(Ar, StructName));
		return Ar;
	}
};

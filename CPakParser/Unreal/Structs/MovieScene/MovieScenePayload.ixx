export module CPakParser.MovieScene.Payload;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Versions.NativeStructs;
import CPakParser.Package.Index;
import CPakParser.Paths.SoftObjectPath;
import CPakParser.Misc.FGuid;
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: serialized script struct names.
import <string>;
import <vector>;
import <utility>;

// Runtime/MovieSceneTracks/Public/Sections/MovieSceneEventSection.h: FMovieSceneEventParameters.
export struct FMovieSceneEventParameters
{
	FPackageIndex StructPtr;
	FSoftObjectPath StructType;
	std::vector<uint8_t> StructBytes;

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneEventParameters& Value)
	{
		if (FNativeStructVersion::ReleaseObjectVersion(Ar) < FNativeStructVersion::EventSectionParameterStringAssetRef)
			Ar << Value.StructPtr;
		else
			Ar << Value.StructType;
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.StructBytes);
		return Ar;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: script-struct-backed template pointers.
export struct FMovieSceneTemplatePayload
{
	std::string TypeName;
	UObjectPtr Data;
	std::string StaticDataTypeName;
	UObjectPtr StaticData;

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneTemplatePayload& Value)
	{
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(Value.TypeName))
			throw std::runtime_error("Invalid serialized string");
		if (Value.TypeName.empty())
			return Ar;
		const auto Type = Value.TypeName.substr(Value.TypeName.find_last_of('.') + 1);
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Data = ReadStructProperties(Ar, Type);
		if (Type == "MovieSceneLiveLinkSectionTemplate" && FNativeStructVersion::UsesLiveLinkRoles(Ar))
		{
			bool bHasStaticData = false;
			Ar << bHasStaticData;
			if (bHasStaticData)
			{
				// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
				if (!Ar.ReadString(Value.StaticDataTypeName))
					throw std::runtime_error("Invalid serialized string");
				if (!Value.StaticDataTypeName.empty())
					// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
					Value.StaticData = ReadStructProperties(Ar, Value.StaticDataTypeName.substr(Value.StaticDataTypeName.find_last_of('.') + 1));
			}
		}
		return Ar;
	}
};
// Runtime/MovieScene/Public/Variants/MovieSceneTimeWarpVariant.h: FMovieSceneTimeWarpVariant.
export struct FMovieSceneTimeWarpVariant
{
	uint8_t Type = 0;
	double PlayRate = 0;
	FPackageIndex Custom;
	UObjectPtr Variant;

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneTimeWarpVariant& Value)
	{
		bool bLiteral = false;
		Ar << bLiteral;
		if (!bLiteral)
			Ar << Value.Type;
		if (Value.Type == 0)
			return Ar << Value.PlayRate;
		if (Value.Type == 1)
			return Ar << Value.Custom;

		constexpr const char* Types[] = {"MovieSceneTimeWarpFixedFrame", "FrameRate", "MovieSceneTimeWarpLoop",
			"MovieSceneTimeWarpClamp", "MovieSceneTimeWarpLoopFloat", "MovieSceneTimeWarpClampFloat"};
		if (Value.Type >= 8)
			throw std::runtime_error("Unknown MovieScene time warp type");
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Variant = ReadStructProperties(Ar, Types[Value.Type - 2]);
		return Ar;
	}
};
// Runtime/LevelSequence/Public/LevelSequenceObjectReference.h: FLevelSequenceLegacyObjectReference.
export struct FLevelSequenceLegacyObjectReference
{
	FGuid ObjectId;
	std::string ObjectPath;

	friend FArchive& operator<<(FArchive& Ar, FLevelSequenceLegacyObjectReference& Value)
	{
		Ar << Value.ObjectId;
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(Value.ObjectPath))
			throw std::runtime_error("Invalid serialized string");
		return Ar;
	}
};
// Runtime/LevelSequence/Public/LevelSequenceObjectReference.h: FLevelSequenceObjectReferenceMap.
export struct FLevelSequenceObjectReferenceMap
{
	std::vector<std::pair<FGuid, FLevelSequenceLegacyObjectReference>> References;

	friend FArchive& operator<<(FArchive& Ar, FLevelSequenceObjectReferenceMap& Value)
	{
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.References;
		return Ar;
	}
};

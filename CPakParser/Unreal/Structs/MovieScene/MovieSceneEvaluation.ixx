export module CPakParser.MovieScene.Evaluation;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Versions.NativeStructs;
import CPakParser.Misc.FGuid;
import CPakParser.Package.Index;
import <vector>;

// Runtime/Core/Public/Math/Range.h and RangeBound.h: TRange and TRangeBound.
export template <typename T>
struct TMovieSceneFrameRange
{
	uint8_t LowerType = 0;
	T Lower{};
	uint8_t UpperType = 0;
	T Upper{};

	friend FArchive& operator<<(FArchive& Ar, TMovieSceneFrameRange& Value)
	{
		return Ar << Value.LowerType << Value.Lower << Value.UpperType << Value.Upper;
	}
};

export using FMovieSceneFrameRange = TMovieSceneFrameRange<int32_t>;
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationKey.h: FMovieSceneEvaluationKey.
export struct FMovieSceneEvaluationKey
{
	int32_t SequenceId{};
	uint32_t TrackId{};
	uint32_t SectionIndex{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneEvaluationKey& Value)
	{
		return Ar << Value.SequenceId << Value.TrackId << Value.SectionIndex;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneSegment.h: FMovieSceneSegmentIdentifier.
export struct FMovieSceneSegmentIdentifier
{
	int32_t Index{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneSegmentIdentifier& Value)
	{
		return Ar << Value.Index;
	}
};
// Runtime/MovieScene/Public/MovieSceneSequenceID.h: FMovieSceneSequenceID.
export struct FMovieSceneSequenceID
{
	int32_t Id{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneSequenceID& Value)
	{
		return Ar << Value.Id;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTrack.h: FMovieSceneTrackIdentifier.
export struct FMovieSceneTrackIdentifier
{
	uint32_t Id{};

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::EditorObjectVersion(Ar) >= FNativeStructVersion::MovieSceneMetaDataSerialization;
	}

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneTrackIdentifier& Value)
	{
		return Ar << Value.Id;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: FMovieSceneEvaluationTreeNode.
export struct FMovieSceneEvaluationTreeNode
{
	FMovieSceneFrameRange Range{};
	int32_t ParentChildrenHandle{};
	int32_t ParentIndex{};
	int32_t ChildrenId{};
	int32_t DataId{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneEvaluationTreeNode& Value)
	{
		return Ar << Value.Range << Value.ParentChildrenHandle << Value.ParentIndex << Value.ChildrenId << Value.DataId;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: FMovieSceneEvaluationTreeEntry.
export struct FMovieSceneEvaluationTreeEntry
{
	int32_t StartIndex{};
	int32_t Size{};
	int32_t Capacity{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneEvaluationTreeEntry& Value)
	{
		return Ar << Value.StartIndex << Value.Size << Value.Capacity;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationField.h: FMovieSceneEntityAndMetaDataIndex.
export struct FMovieSceneEntityAndMetaDataIndex
{
	int32_t EntityIndex{};
	int32_t MetaDataIndex{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneEntityAndMetaDataIndex& Value)
	{
		return Ar << Value.EntityIndex << Value.MetaDataIndex;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationField.h: FMovieSceneSubSectionData.
export struct FMovieSceneSubSectionData
{
	FPackageIndex Section{};
	FGuid ObjectBindingId{};
	uint8_t Flags{};

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneSubSectionData& Value)
	{
		return Ar << Value.Section << Value.ObjectBindingId << Value.Flags;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneSegment.h: FMovieSceneSegment.
export struct FMovieSceneSegment
{
	FMovieSceneFrameRange Range;
	TMovieSceneFrameRange<float> LegacyRange;
	FMovieSceneSegmentIdentifier Id;
	bool bAllowEmpty = false;
	std::vector<UObjectPtr> Implementations;

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneSegment& Value)
	{
		const auto Version = FNativeStructVersion::SequencerObjectVersion(Ar);
		if (Version < FNativeStructVersion::FloatToIntConversion)
			Ar << Value.LegacyRange;
		else
			Ar << Value.Range;
		if (Version > FNativeStructVersion::EvaluationTree)
			Ar << Value.Id << Value.bAllowEmpty;
		// Runtime/Core/Public/Containers/Array.h: serialized TArray count.
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(1)))
			throw std::runtime_error("Invalid native array count");
		Value.Implementations.resize(Count);
		for (auto& Item : Value.Implementations)
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Item = ReadStructProperties(Ar, "SectionEvaluationData");
		return Ar;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneSequenceHierarchy.h: FMovieSceneSubSequenceTreeEntry.
export struct FMovieSceneSubSequenceTreeEntry
{
	uint32_t SequenceId = 0;
	uint8_t Flags = 0;
	UObjectPtr RootToSequenceWarpCounter;

	friend FArchive& operator<<(FArchive& Ar, FMovieSceneSubSequenceTreeEntry& Value)
	{
		Ar << Value.SequenceId << Value.Flags;
		if (Ar.UEVer().ToValue() < 1013 && (FNativeStructVersion::ReleaseObjectVersion(Ar) >= FNativeStructVersion::ReleaseAddedSubSequenceEntryWarpCounter
			|| FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::FortniteAddedSubSequenceEntryWarpCounter))
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Value.RootToSequenceWarpCounter = ReadStructProperties(Ar, "MovieSceneWarpCounter");
		return Ar;
	}
};
// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTrack.h: FSectionEvaluationData.
export struct FSectionEvaluationData
{
	UObjectPtr Properties;

	friend FArchive& operator<<(FArchive& Ar, FSectionEvaluationData& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "SectionEvaluationData");
		return Ar;
	}
};

// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: TMovieSceneEvaluationTree.
export template <typename T>
struct TMovieSceneEvaluationTree
{
	FMovieSceneEvaluationTreeNode Root;
	std::vector<FMovieSceneEvaluationTreeEntry> ChildEntries;
	std::vector<FMovieSceneEvaluationTreeNode> Children;
	std::vector<FMovieSceneEvaluationTreeEntry> DataEntries;
	std::vector<T> Data;

	friend FArchive& operator<<(FArchive& Ar, TMovieSceneEvaluationTree& Value)
	{
		Ar << Value.Root;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.ChildEntries;
		Ar << Value.Children;
		Ar << Value.DataEntries;
		Ar << Value.Data;
		return Ar;
	}
};

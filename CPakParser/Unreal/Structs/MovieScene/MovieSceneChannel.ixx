export module CPakParser.MovieScene.Channel;

import CPakParser.Core;
import CPakParser.Versions.NativeStructs;
import CPakParser.Math.FrameNumber;
import CPakParser.Math.FrameRate;
import <vector>;

// Runtime/MovieScene/Public/Channels/MovieSceneFloatChannel.h: channel keys.
export template <typename T, bool bCompact = true>
struct TMovieSceneValue
{
	T Value{};
	float ArriveTangent = 0, LeaveTangent = 0;
	float ArriveTangentWeight = 0, LeaveTangentWeight = 0;
	uint8_t TangentWeightMode = 0, InterpMode = 0, TangentMode = 0;

	friend FArchive& operator<<(FArchive& Ar, TMovieSceneValue& Key)
	{
		Ar << Key.Value;
		if (FNativeStructVersion::SequencerObjectVersion(Ar) < FNativeStructVersion::SerializeFloatChannelCompletely)
			return Ar << Key.InterpMode << Key.TangentMode << Key.ArriveTangent << Key.LeaveTangent
				<< Key.TangentWeightMode << Key.ArriveTangentWeight << Key.LeaveTangentWeight;

		Ar << Key.ArriveTangent << Key.LeaveTangent << Key.ArriveTangentWeight
			<< Key.LeaveTangentWeight << Key.TangentWeightMode;
		if constexpr (!bCompact)
			// Runtime/Core/Public/Serialization/Archive.h: FArchive::Seek.
			Ar.SeekCur(3);
		Ar << Key.InterpMode << Key.TangentMode;
		// Runtime/Core/Public/Serialization/Archive.h: FArchive::Seek.
		Ar.SeekCur(bCompact ? 1 : 2);
		return Ar;
	}
};

// Runtime/MovieScene/Public/Channels/MovieSceneFloatChannel.h: channel serialization.
export template <typename T>
struct TMovieSceneChannel
{
	uint8_t PreInfinityExtrap = 0, PostInfinityExtrap = 0;
	std::vector<FFrameNumber> Times;
	std::vector<TMovieSceneValue<T, false>> Values;
	T DefaultValue{};
	bool bHasDefaultValue = false;
	FFrameRate TickResolution;
	bool bShowCurve = false;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::SequencerObjectVersion(Ar) >= FNativeStructVersion::SerializeFloatChannelCompletely
			|| FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::SerializeFloatChannelShowCurve;
	}

	friend FArchive& operator<<(FArchive& Ar, TMovieSceneChannel& Channel)
	{
		Ar << Channel.PreInfinityExtrap << Channel.PostInfinityExtrap;
		// Runtime/Core/Public/Serialization/Archive.h: FArchive::Seek.
		Ar.SeekCur(sizeof(int32_t));
		Ar << Channel.Times;
		Ar.SeekCur(sizeof(int32_t));
		Ar << Channel.Values;
		Ar << Channel.DefaultValue << Channel.bHasDefaultValue << Channel.TickResolution;
		if (FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::SerializeFloatChannelShowCurve)
			Ar << Channel.bShowCurve;
		return Ar;
	}
};

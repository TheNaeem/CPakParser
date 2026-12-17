export module CPakParser.Audio.Harmonix;

import CPakParser.Core;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import <vector>;

// Plugins/Runtime/Harmonix/Source/HarmonixDsp/Public/HarmonixDsp/Panner.h: FPannerDetails.
export struct FPannerDetails
{
	uint8_t Version = 0;
	uint8_t Mode = 0;
	uint8_t ChannelAssignment = 0;
	float Pan = 0;
	float EdgeProximity = 0;

	friend FArchive& operator<<(FArchive& Ar, FPannerDetails& Value)
	{
		Ar << Value.Version << Value.Mode;
		constexpr uint8_t DirectAssignment = 4;
		if (Value.Mode == DirectAssignment)
			return Ar << Value.ChannelAssignment;
		return Ar << Value.Pan << Value.EdgeProximity;
	}
};
// Plugins/Runtime/Harmonix/Source/HarmonixMidi/Public/HarmonixMidi/MidiMsg.h: FMidiMsg.
export struct FMidiMsg
{
	uint8_t Type = 0;
	uint8_t Data1 = 0;
	uint8_t Data2 = 0;
	uint8_t Data3 = 0;
	uint16_t Data16 = 0;

	friend FArchive& operator<<(FArchive& Ar, FMidiMsg& Value)
	{
		Ar << Value.Type;
		switch (Value.Type)
		{
		case 1: return Ar << Value.Data1 << Value.Data2 << Value.Data3;
		case 2:
		case 8: return Ar << Value.Data1 << Value.Data16;
		case 4: return Ar << Value.Data1 << Value.Data2;
		case 16: return Ar;
		default: throw std::runtime_error("Unknown MIDI message type");
		}
	}
};
// Plugins/Runtime/Harmonix/Source/HarmonixMidi/Public/HarmonixMidi/MidiEvent.h: FMidiEvent.
export struct FMidiEvent
{
	int32_t Tick = 0;
	FMidiMsg Message;

	friend FArchive& operator<<(FArchive& Ar, FMidiEvent& Value)
	{
		return Ar << Value.Tick << Value.Message;
	}
};
// Plugins/Runtime/Harmonix/Source/HarmonixDsp/Public/HarmonixDsp/TypedParameter.h: FTypedParameter.
export struct FTypedParameter
{
	uint8_t Version = 0;
	int32_t VariantType = 0;
	std::vector<uint8_t> Data;

	friend FArchive& operator<<(FArchive& Ar, FTypedParameter& Value)
	{
		Ar << Value.Version << Value.VariantType;
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Data);
		return Ar;
	}
};

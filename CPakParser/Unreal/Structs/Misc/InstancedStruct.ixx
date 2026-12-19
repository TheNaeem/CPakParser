export module CPakParser.Structs.InstancedStruct;

import CPakParser.Core;
import CPakParser.Misc.FGuid;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Reflection.PropertyValue;
import CPakParser.Versions.PackageFileVersion;
import <memory>;
import <vector>;

// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: FInstancedStruct::Serialize.
export struct FInstancedStruct
{
	UStructPtr ScriptStruct;
	// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: copying an instanced struct retains its payload.
	std::shared_ptr<const IPropValue> Value;

	void SerializePayload(FArchive& Ar)
	{
		// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: validate the sized payload before seeking.
		if (!Ar.CanRead(sizeof(int32_t)))
			throw std::runtime_error("Missing instanced struct size");
		int32_t Size = 0;
		Ar << Size;
		if (!Ar.CanRead(Size))
			throw std::runtime_error("Invalid instanced struct size");
		const auto End = Ar.Tell() + Size;
		if (ScriptStruct && Size > 0)
		{
			Value = ScriptStruct->SerializeItem(Ar);
			if (Ar.Tell() > End)
				throw std::runtime_error("Instanced struct exceeded its payload size");
		}
		Ar.Seek(End);
	}

	friend FArchive& operator<<(FArchive& Ar, FInstancedStruct& Struct)
	{
		const FGuid VersionGuid(int32_t(0xE21E1CAA), int32_t(0xAF47425E), int32_t(0x89BF6AD4), 0x4C44A8BB);
		if (Ar.CustomVer(VersionGuid) < 0 && Ar.UEVer() < EUnrealEngineObjectUE5Version::DATA_RESOURCES)
		{
			const auto HeaderOffset = Ar.Tell();
			uint32_t Header = 0;
			if (Ar.CanRead(sizeof(Header)))
				Ar << Header;
			if (Header != 0xABABABAB)
				Ar.Seek(HeaderOffset);
			// Runtime/Core/Public/Serialization/Archive.h: FArchive::Seek.
			Ar.SeekCur(1);
		}
		Ar << Struct.ScriptStruct;
		Struct.SerializePayload(Ar);
		return Ar;
	}
};

// Runtime/CoreUObject/Private/StructUtils/InstancedStructContainer.cpp: serialized type table and sized payloads.
export template <typename Tag>
struct TInstancedStructArray
{
	uint8_t Version = 0;
	std::vector<FInstancedStruct> Items;

	friend FArchive& operator<<(FArchive& Ar, TInstancedStructArray& Value)
	{
		Ar << Value.Version;
		// Runtime/Core/Public/Containers/Array.h: serialized TArray count.
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(8)))
			throw std::runtime_error("Invalid native array count");
		Value.Items.resize(Count);
		for (auto& Item : Value.Items)
			Ar << Item.ScriptStruct;
		for (auto& Item : Value.Items)
			Item.SerializePayload(Ar);
		return Ar;
	}
};

export using FInstancedStructContainer = TInstancedStructArray<struct FInstancedStructContainerTag>;
export using FInstancedStructArray = TInstancedStructArray<struct FInstancedStructArrayTag>;

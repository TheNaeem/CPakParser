export module InstancedStruct;

import CPakParser.Core;
// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: FInstancedStruct::Serialize.
import CPakParser.Versions.PackageFileVersion;

export struct FInstancedStruct
{
private:
	enum FInstancedStructCustomVersion
	{
		// Before any version changes were made
		CustomVersionAdded = 0,

		// -----<new versions can be added above this line>-----
		VersionPlusOne,
		LatestVersion = VersionPlusOne - 1
	};

public:

	FInstancedStruct() = default;

    friend inline FArchive& operator<<(FArchive& Ar, FInstancedStruct& Struct)
    {
		// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: only the legacy layout has a version byte.
		const auto CustomVersion = Ar.CustomVer(FGuid(int32_t(0xE21E1CAA), int32_t(0xAF47425E), int32_t(0x89BF6AD4), 0x4C44A8BB));
		if (CustomVersion < FInstancedStructCustomVersion::CustomVersionAdded
			&& Ar.UEVer() < EUnrealEngineObjectUE5Version::DATA_RESOURCES)
		{
			const int64_t HeaderOffset = Ar.Tell();
			uint32_t Header = 0;
			Ar << Header;

			constexpr uint32_t LegacyEditorHeader = 0xABABABAB;
			if (Header != LegacyEditorHeader)
			{
				Ar.Seek(HeaderOffset);
			}

			uint8_t Version = 0;
			Ar << Version;
		}

		Ar << Struct.ScriptStruct;

		int32_t SerialSize = 0;
		Ar << SerialSize;

		if (!Struct.ScriptStruct and SerialSize > 0)
		{
			Ar.SeekCur(SerialSize);
		}
		else if (Struct.ScriptStruct)
		{
			Struct.ScriptStruct->SerializeItem(Ar);
		}
		
        return Ar;
    }

	UStructPtr ScriptStruct = nullptr;
};
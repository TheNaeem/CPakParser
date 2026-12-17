export module CPakParser.Structs.DataCache;

import CPakParser.Core;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import <vector>;

// Plugins/Experimental/GameplayDataCache/Source/GameplayDataCache: FDataCacheDuplicatedObjectData.
export struct FDataCacheDuplicatedObjectData
{
	uint8_t Version = 0;
	std::string ObjectClassPath;
	std::string ObjectOuterPath;
	FName ObjectName;
	uint32_t ObjectPersistentFlag = 0;
	std::vector<uint8_t> ObjectData;

	friend FArchive& operator<<(FArchive& Ar, FDataCacheDuplicatedObjectData& Value)
	{
		Ar << Value.Version;
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(Value.ObjectClassPath) || !Ar.ReadString(Value.ObjectOuterPath))
			throw std::runtime_error("Invalid serialized string");
		Ar << Value.ObjectName << Value.ObjectPersistentFlag;
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.ObjectData);
		return Ar;
	}
};

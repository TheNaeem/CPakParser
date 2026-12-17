export module CPakParser.PCG.Data;

import CPakParser.Core;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import CPakParser.Package.Index;
import CPakParser.Structs.InstancedStruct;
import <vector>;

// Plugins/PCG/Source/PCG/Public/PCGData.h: FPCGDataPtrWrapper.
export struct FPCGDataPtrWrapper
{
	FPackageIndex Data;

	friend FArchive& operator<<(FArchive& Ar, FPCGDataPtrWrapper& Value)
	{
		return Ar << Value.Data;
	}
};
// Plugins/PCG/Source/PCG/Public/Data/PCGSourceData.h: FPCGSourceDataStorageKey.
export struct FPCGSourceDataStorageKey
{
	FName Label;
	uint64_t Hash = 0;

	friend FArchive& operator<<(FArchive& Ar, FPCGSourceDataStorageKey& Value)
	{
		return Ar << Value.Label << Value.Hash;
	}
};
// Plugins/PCG/Source/PCG/Public/Data/PCGSourceData.h: FPCGSourceDataContainer.
export struct FPCGSourceDataContainer
{
	uint32_t DirtyGeneration = 0;
	std::vector<std::pair<FPCGSourceDataStorageKey, FInstancedStruct>> DataStorage;

	friend FArchive& operator<<(FArchive& Ar, FPCGSourceDataContainer& Value)
	{
		Ar << Value.DirtyGeneration;
		// Runtime/Core/Public/Containers/Array.h: serialized TArray count.
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(24)))
			throw std::runtime_error("Invalid native array count");
		Value.DataStorage.resize(Count);
		for (auto& Entry : Value.DataStorage)
		{
			Ar << Entry.first << Entry.second.ScriptStruct;
			Entry.second.SerializePayload(Ar);
		}
		return Ar;
	}
};

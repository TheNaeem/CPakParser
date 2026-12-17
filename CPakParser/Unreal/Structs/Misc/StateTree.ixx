export module CPakParser.Structs.StateTree;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
import CPakParser.Versions.NativeStructs;

// Plugins/Runtime/StateTree/Source/StateTreeModule/Private/StateTreeInstanceData.cpp: FStateTreeInstanceData::Serialize.
export struct FStateTreeInstanceData
{
	UObjectPtr Data;

	friend FArchive& operator<<(FArchive& Ar, FStateTreeInstanceData& Value)
	{
		const bool bHasStorage = FNativeStructVersion::StateTreeInstanceStorageCustomVersion(Ar)
			>= FNativeStructVersion::AddedCustomSerialization;
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Data = ReadStructProperties(Ar, bHasStorage ? "StateTreeInstanceStorage" : "StateTreeInstanceData");
		return Ar;
	}
};

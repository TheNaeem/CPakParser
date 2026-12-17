export module CPakParser.AI.WorldCondition;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
import CPakParser.Versions.NativeStructs;

// Plugins/Runtime/WorldConditions/Source/WorldConditions/Private/WorldConditionTypes.cpp: FWorldConditionQueryDefinition::Serialize.
export struct FWorldConditionQueryDefinition
{
	UObjectPtr Properties;
	UObjectPtr SharedDefinition;

	friend FArchive& operator<<(FArchive& Ar, FWorldConditionQueryDefinition& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "WorldConditionQueryDefinition");
		if (FNativeStructVersion::WorldConditionCustomVersion(Ar) >= FNativeStructVersion::StructSharedDefinition)
		{
			bool bHasSharedDefinition = false;
			Ar << bHasSharedDefinition;
			if (bHasSharedDefinition)
				// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
				Value.SharedDefinition = ReadStructProperties(Ar, "WorldConditionQuerySharedDefinition");
		}
		return Ar;
	}
};

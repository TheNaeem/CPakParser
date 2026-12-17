export module CPakParser.Chaos.CacheEventTrack;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
import CPakParser.Reflection.ArrayProperty;
import <vector>;

// Plugins/Experimental/ChaosCaching/Source/ChaosCaching/Public/Chaos/CacheEvents.h: FCacheEventTrack.
export struct FCacheEventTrack
{
	UObjectPtr Properties;
	std::vector<UObjectPtr> Events;

	friend FArchive& operator<<(FArchive& Ar, FCacheEventTrack& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "CacheEventTrack");
		auto Struct = Value.Properties->TryGetProperty<UObjectPtr>("Struct");
		auto* Timestamps = dynamic_cast<FArrayProperty::Value*>(Value.Properties->FindSerializedProperty("Timestamps"));
		if (Struct && Timestamps && *Struct)
		{
			for (size_t Index = 0; Index < Timestamps->Array.size(); ++Index)
				// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
				Value.Events.push_back(ReadStructProperties(Ar, *Struct));
		}
		return Ar;
	}
};

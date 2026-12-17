export module CPakParser.Fortnite.Structs;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Math.Transform;
import CPakParser.Package.Index;
import CPakParser.Misc.FGuid;
import <array>;
import <vector>;

// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects/FConnectivityCube.cs; bit arrays use Runtime/Core/Public/Containers/BitArray.h.
export struct FFortConnectivityFace
{
	int32_t NumBits = 0;
	std::vector<uint32_t> Words;

	friend FArchive& operator<<(FArchive& Ar, FFortConnectivityFace& Value)
	{
		// Runtime/Core/Public/Serialization/Archive.h: archive bounds.
		if (!Ar.CanRead(sizeof(Value.NumBits)))
			throw std::runtime_error("Truncated native struct");
		Ar << Value.NumBits;
		if (Value.NumBits < 0)
			throw std::runtime_error("Invalid Fortnite connectivity face");
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Words, int32_t((int64_t(Value.NumBits) + 31) / 32));
		return Ar;
	}
};
// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects/FConnectivityCube.cs.
export struct FConnectivityCube
{
	std::array<FFortConnectivityFace, 6> Faces;

	friend FArchive& operator<<(FArchive& Ar, FConnectivityCube& Value)
	{
		for (auto& Face : Value.Faces)
			Ar << Face;
		return Ar;
	}
};
// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects/FFortActorRecord.cs.
export struct FFortActorRecord
{
	FGuid ActorGuid;
	uint8_t ActorState = 0;
	FPackageIndex ActorClass;
	FTransform Transform;
	bool bSpawnedActor = false;
	std::vector<uint8_t> ActorData;

	friend FArchive& operator<<(FArchive& Ar, FFortActorRecord& Value)
	{
		Ar << Value.ActorGuid << Value.ActorState << Value.ActorClass << Value.Transform << Value.bSpawnedActor;
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.ActorData);
		return Ar;
	}
};
// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects/FGameplayEventFunction.cs.
export struct FGameplayEventFunction
{
	UObjectPtr Properties;
	std::vector<UObjectPtr> Functions;

	friend FArchive& operator<<(FArchive& Ar, FGameplayEventFunction& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "GameplayEventFunction");
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(1)))
			throw std::runtime_error("Invalid native array count");
		Value.Functions.resize(Count);
		for (auto& Function : Value.Functions)
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Function = ReadStructProperties(Ar, "GameplayEventHandlerFunctions");
		return Ar;
	}
};

// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects/FGameplayEventFunction.cs.
export struct FGameplayEventDescriptor
{
	UObjectPtr Properties;
	std::vector<UObjectPtr> Functions;

	friend FArchive& operator<<(FArchive& Ar, FGameplayEventDescriptor& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "GameplayEventDescriptor");
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(1)))
			throw std::runtime_error("Invalid native array count");
		Value.Functions.resize(Count);
		for (auto& Function : Value.Functions)
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Function = ReadStructProperties(Ar, "GameplayEventDefinition");
		return Ar;
	}
};
// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects (FScriptStruct remote ID case).
export struct FRemoteServerId
{
	uint32_t Value = 0;

	friend FArchive& operator<<(FArchive& Ar, FRemoteServerId& Value)
	{
		return Ar << Value.Value;
	}
};

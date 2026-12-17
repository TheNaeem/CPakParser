export module CPakParser.ControlRig.Override;

import CPakParser.Core;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Package.Index;
import CPakParser.Paths.SoftObjectPath;
import <vector>;

// Plugins/Animation/ControlRig/Source/ControlRig/Private/ControlRigOverride.cpp: FControlRigOverrideValue::FPropertyInfo.
export struct FControlRigOverridePropertyInfo
{
	FPackageIndex Owner;
	std::vector<FName> Path;
	FPackageIndex ResolvedOwner;
	int32_t ArrayIndex = -1;

	friend FArchive& operator<<(FArchive& Ar, FControlRigOverridePropertyInfo& Value)
	{
		Ar << Value.Owner;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.Path;
		if (FNativeStructVersion::ReleaseObjectVersion(Ar) >= FNativeStructVersion::FFieldPathOwnerSerialization
			|| FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::FortniteFFieldPathOwnerSerialization)
			Ar << Value.ResolvedOwner;
		return Ar << Value.ArrayIndex;
	}
};
// Plugins/Animation/ControlRig/Source/ControlRig/Private/ControlRigOverride.cpp: FControlRigOverrideValue::Serialize.
export struct FControlRigOverrideValue
{
	FName SubjectKey;
	std::vector<FControlRigOverridePropertyInfo> Properties;
	FSoftObjectPath OwnerStructPath;
	std::string TransientOwnerStruct;
	std::string PropertyPath;
	std::vector<uint8_t> Data;
	int32_t SerializedPropertySize = 0;
	uint32_t PropertyHash = 0;

	friend FArchive& operator<<(FArchive& Ar, FControlRigOverrideValue& Value)
	{
		bool bHasSubject = false;
		Ar << bHasSubject;
		if (bHasSubject)
			Ar << Value.SubjectKey;
		const auto Version = FNativeStructVersion::ControlRigObjectVersion(Ar);
		if (Version >= FNativeStructVersion::OverridesStorePathAndLeafPropertyOnly)
		{
			bool bTransient = false;
			if (Version >= FNativeStructVersion::OverridesStoreTransientOwnerStructByName)
				Ar << bTransient;
			if (bTransient)
			{
				// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
				if (!Ar.ReadString(Value.TransientOwnerStruct))
					throw std::runtime_error("Invalid serialized string");
			}
			else
				Ar << Value.OwnerStructPath;
			bool bHasPropertyPath = false;
			Ar << bHasPropertyPath;
			// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
			if (bHasPropertyPath && !Ar.ReadString(Value.PropertyPath))
				throw std::runtime_error("Invalid serialized string");
		}
		else
		{
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Value.Properties;
		}

		const auto OffsetStart = Ar.Tell();
		int64_t OffsetForData = 0;
		Ar << OffsetForData;
		if (!OffsetForData)
			return Ar;
		if (OffsetForData < sizeof(OffsetForData) || OffsetForData > Ar.TotalSize() - OffsetStart)
			throw std::runtime_error("Invalid Control Rig override size");

		const auto End = OffsetStart + OffsetForData;
		if (!Value.PropertyPath.empty() || !Value.Properties.empty())
		{
			if (Version >= FNativeStructVersion::OverridesStoreLeafPropertyHashOnly)
				Ar << Value.PropertyHash;
			else if (Version >= FNativeStructVersion::OverridesStoreTOCDataForProperties)
				Ar << Value.SerializedPropertySize << Value.PropertyHash;
		}
		const auto DataSize = End - Ar.Tell();
		if (DataSize > INT32_MAX)
			throw std::runtime_error("Control Rig override exceeds the supported size");
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Data, static_cast<int32_t>(DataSize));
		return Ar;
	}
};
// Plugins/Animation/ControlRig/Source/ControlRig/Private/ControlRigOverride.cpp: FControlRigOverrideContainer::Serialize.
export struct FControlRigOverrideContainer
{
	bool bUsesKeyForSubject = false;
	std::vector<FControlRigOverrideValue> Values;

	friend FArchive& operator<<(FArchive& Ar, FControlRigOverrideContainer& Value)
	{
		Ar << Value.bUsesKeyForSubject;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.Values;
		return Ar;
	}
};

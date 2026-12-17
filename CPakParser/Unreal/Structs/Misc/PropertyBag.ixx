export module CPakParser.Structs.PropertyBag;

import CPakParser.Core;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Package.Index;
import CPakParser.Misc.FGuid;
import <vector>;

// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FPropertyBagPropertyDescMetaData.
export struct FPropertyBagPropertyDescMetaData
{
	FName Key;
	std::string Value;

	friend FArchive& operator<<(FArchive& Ar, FPropertyBagPropertyDescMetaData& Value)
	{
		Ar << Value.Key;
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(Value.Value))
			throw std::runtime_error("Invalid serialized string");
		return Ar;
	}
};
// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FPropertyBagPropertyDesc::Serialize.
export struct FPropertyBagPropertyDesc
{
	FPackageIndex ValueTypeObject;
	FGuid Id;
	FName Name;
	uint8_t ValueType = 0;
	std::vector<uint8_t> ContainerTypes;
	std::vector<FPropertyBagPropertyDescMetaData> MetaData;
	FPackageIndex MetaClass;
	uint64_t PropertyFlags = 0;
	uint8_t KeyType = 0;
	FPackageIndex KeyTypeObject;

	friend FArchive& operator<<(FArchive& Ar, FPropertyBagPropertyDesc& Value)
	{
		Ar << Value.ValueTypeObject << Value.Id << Value.Name << Value.ValueType;
		const auto Version = FNativeStructVersion::PropertyBagCustomVersion(Ar);
		if (Version < FNativeStructVersion::ContainerTypes)
		{
			uint8_t ContainerType = 0;
			Ar << ContainerType;
			if (ContainerType)
				Value.ContainerTypes.push_back(ContainerType);
		}
		else
		{
			uint8_t NumContainerTypes = 0;
			Ar << NumContainerTypes;
			// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
			Ar.BulkSerializeArray(Value.ContainerTypes, NumContainerTypes);
		}

		bool bHasMetaData = false;
		Ar << bHasMetaData;
		if (bHasMetaData)
		{
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Value.MetaData;
			if (Version >= FNativeStructVersion::MetaClass)
				Ar << Value.MetaClass;
		}
		if (Version >= FNativeStructVersion::PropertyFlags)
			Ar << Value.PropertyFlags;
		if (Version >= FNativeStructVersion::KeyTypes)
			Ar << Value.KeyType << Value.KeyTypeObject;
		return Ar;
	}
};
// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FInstancedPropertyBag::Serialize.
export struct FInstancedPropertyBag
{
	std::vector<FPropertyBagPropertyDesc> PropertyDescs;
	std::vector<uint8_t> Payload;

	friend FArchive& operator<<(FArchive& Ar, FInstancedPropertyBag& Value)
	{
		uint8_t Version = 1;
		if (FNativeStructVersion::PropertyBagCustomVersion(Ar) < FNativeStructVersion::ContainerTypes)
			Ar << Version;
		bool bHasData = false;
		Ar << bHasData;
		if (!bHasData)
			return Ar;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.PropertyDescs;
		if (Version == 0 && !Value.PropertyDescs.empty())
			throw std::runtime_error("Unsized legacy property bag is unsupported");
		if (Version >= 1)
			// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
			Ar.BulkSerializeArray(Value.Payload);
		return Ar;
	}
};

// Runtime/CoreUObject/Private/StructUtils/OverridablePropertyBag.cpp: FInstancedOverridablePropertyBag::Serialize.
export struct FInstancedOverridablePropertyBag : FInstancedPropertyBag
{
	std::vector<FGuid> OverriddenPropertyIds;

	friend FArchive& operator<<(FArchive& Ar, FInstancedOverridablePropertyBag& Value)
	{
		if (FNativeStructVersion::OverridablePropertyBagCustomVersion(Ar) < FNativeStructVersion::FixSerializer)
			throw std::runtime_error("Legacy overridable property bag requires tagged property serialization");
		Ar << static_cast<FInstancedPropertyBag&>(Value);
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.OverriddenPropertyIds;
		return Ar;
	}
};

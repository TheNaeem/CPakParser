export module CPakParser.EdGraph.PinType;

import CPakParser.Core;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Package.Index;
import CPakParser.Misc.FGuid;
// CPakParser reports an invalid legacy pin name. No Unreal equivalent.
import <stdexcept>;

// Runtime/Engine/Private/EdGraph/EdGraphPin.cpp: legacy pin categories were stored as strings.
inline void ReadPinCategories(FArchive& Ar, FName& Category, FName& SubCategory)
{
	if (FNativeStructVersion::FrameworkObjectVersion(Ar) >= FNativeStructVersion::PinsStoreFName)
		Ar << Category << SubCategory;
	else
	{
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		std::string CategoryName, SubCategoryName;
		if (!Ar.ReadString(CategoryName) || !Ar.ReadString(SubCategoryName))
			throw std::runtime_error("Invalid legacy pin name");
		Category = CategoryName;
		SubCategory = SubCategoryName;
	}
	if (Ar.UEVer() < VER_UE4_ADDED_SOFT_OBJECT_PATH)
	{
		if (Category.GetString() == "asset")
			Category = "softobject";
		else if (Category.GetString() == "assetclass")
			Category = "softclass";
	}
}
// Runtime/Engine/Classes/EdGraph/EdGraphPin.h: FEdGraphTerminalType.
export struct FEdGraphTerminalType
{
	FName Category;
	FName SubCategory;
	FPackageIndex SubCategoryObject;
	bool bIsConst = false;
	bool bIsWeakPointer = false;
	bool bIsUObjectWrapper = false;

	friend FArchive& operator<<(FArchive& Ar, FEdGraphTerminalType& Value)
	{
		ReadPinCategories(Ar, Value.Category, Value.SubCategory);
		Ar << Value.SubCategoryObject << Value.bIsConst << Value.bIsWeakPointer;
		if (FNativeStructVersion::ReleaseObjectVersion(Ar) >= FNativeStructVersion::PinTypeIncludesUObjectWrapperFlag)
			Ar << Value.bIsUObjectWrapper;
		return Ar;
	}
};
// Runtime/Engine/Classes/Engine/MemberReference.h: FSimpleMemberReference.
export struct FSimpleMemberReference
{
	FPackageIndex MemberParent;
	FName MemberName;
	FGuid MemberGuid;

	friend FArchive& operator<<(FArchive& Ar, FSimpleMemberReference& Value)
	{
		return Ar << Value.MemberParent << Value.MemberName << Value.MemberGuid;
	}
};
// Runtime/Engine/Classes/EdGraph/EdGraphPin.h: FEdGraphPinType.
export struct FEdGraphPinType
{
	FName PinCategory;
	FName PinSubCategory;
	FPackageIndex PinSubCategoryObject;
	FEdGraphTerminalType PinValueType;
	uint8_t ContainerType = 0;
	FSimpleMemberReference PinSubCategoryMemberReference;
	bool bIsReference = false;
	bool bIsConst = false;
	bool bIsWeakPointer = false;
	bool bIsUObjectWrapper = false;
	bool bSerializeAsSinglePrecisionFloat = false;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return Ar.UEVer() >= VER_UE4_EDGRAPHPINTYPE_SERIALIZATION;
	}

	friend FArchive& operator<<(FArchive& Ar, FEdGraphPinType& Value)
	{
		ReadPinCategories(Ar, Value.PinCategory, Value.PinSubCategory);
		Ar << Value.PinSubCategoryObject;
		constexpr uint8_t Map = 3;
		if (FNativeStructVersion::FrameworkObjectVersion(Ar) >= FNativeStructVersion::EdGraphPinContainerType)
		{
			Ar << Value.ContainerType;
			if (Value.ContainerType == Map)
				Ar << Value.PinValueType;
		}
		else
		{
			bool bIsMap = false, bIsSet = false, bIsArray = false;
			if (FNativeStructVersion::BlueprintsObjectVersion(Ar) >= FNativeStructVersion::AdvancedContainerSupport)
			{
				Ar << bIsMap;
				if (bIsMap)
					Ar << Value.PinValueType;
				Ar << bIsSet;
			}
			Ar << bIsArray;
			if (bIsArray)
				Value.ContainerType = 1;
			else if (bIsSet)
				Value.ContainerType = 2;
			else if (bIsMap)
				Value.ContainerType = Map;
		}

		Ar << Value.bIsReference << Value.bIsWeakPointer;
		if (Ar.UEVer() >= VER_UE4_MEMBERREFERENCE_IN_PINTYPE)
			Ar << Value.PinSubCategoryMemberReference;
		if (Ar.UEVer() >= VER_UE4_SERIALIZE_PINTYPE_CONST)
			Ar << Value.bIsConst;
		if (FNativeStructVersion::ReleaseObjectVersion(Ar) >= FNativeStructVersion::PinTypeIncludesUObjectWrapperFlag)
			Ar << Value.bIsUObjectWrapper;
		if (!Ar.IsFilterEditorOnly())
		{
			if (FNativeStructVersion::UE5ReleaseStreamObjectVersion(Ar) >= FNativeStructVersion::SerializeFloatPinDefaultValuesAsSinglePrecision)
				Ar << Value.bSerializeAsSinglePrecisionFloat;
			else
				Value.bSerializeAsSinglePrecisionFloat = Value.PinCategory.GetString() == "float";
		}
		return Ar;
	}
};

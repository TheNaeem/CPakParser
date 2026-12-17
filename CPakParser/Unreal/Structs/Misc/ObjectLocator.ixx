export module CPakParser.Structs.ObjectLocator;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;

// Runtime/UniversalObjectLocator/Private/UniversalObjectLocatorFragment.cpp: FUniversalObjectLocatorFragment::Serialize.
export struct FUniversalObjectLocatorFragment
{
	FName FragmentTypeId;
	UObjectPtr Fragment;

	friend FArchive& operator<<(FArchive& Ar, FUniversalObjectLocatorFragment& Value)
	{
		Ar << Value.FragmentTypeId;
		const auto& Id = Value.FragmentTypeId.GetString();
		if (Id.empty() || Id == "None")
			return Ar;
		if (Id == "actor")
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Value.Fragment = ReadStructProperties(Ar, "DirectPathObjectLocator");
		else if (Id == "animinst")
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Value.Fragment = ReadStructProperties(Ar, "AnimInstanceLocatorFragment");
		else if (Id == "subobj")
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Value.Fragment = ReadStructProperties(Ar, "SubObjectLocator");
		else if (Id == "ls_lazy_obj_ptr")
			// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
			Value.Fragment = ReadStructProperties(Ar, "LegacyLazyObjectPtrFragment");
		else
			throw std::runtime_error("Unknown object locator fragment: " + Id);
		return Ar;
	}
};

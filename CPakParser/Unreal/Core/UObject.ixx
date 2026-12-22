module;

#include "Defines.h"

export module CPakParser.Core:UObject;

// CPakParser module ownership. No Unreal equivalent.
import :ArchiveDeclarations;
import :FProperty;
import <string>;
import <string_view>;
import <vector>;
export import CPakParser.Core.TObjectPtr;

export class UObject;
export class UClass;
export class UStruct;

export typedef TObjectPtr<UObject> UObjectPtr;
export typedef TObjectPtr<UClass> UClassPtr;
export typedef TObjectPtr<UStruct> UStructPtr;

export class UObject : public std::enable_shared_from_this<UObject>
{
public:

	UObject() = default;
	// Runtime/CoreUObject/Public/UObject/ObjectPtr.h: base type for object pointer conversions.
	using PropertyObjectBase = UObject;

	friend class UZenPackage;
	friend struct FUnversionedSerializer;

	enum Flags
	{
		RF_NoFlags = 0x0,
		RF_Public = 0x1,
		RF_Standalone = 0x2,
		RF_MarkAsNative = 0x4,
		RF_Transactional = 0x8,
		RF_ClassDefaultObject = 0x10,
		RF_ArchetypeObject = 0x20,
		RF_Transient = 0x40,
		RF_MarkAsRootSet = 0x80,
		RF_TagGarbageTemp = 0x100,
		RF_NeedInitialization = 0x200,
		RF_NeedLoad = 0x400,
		RF_KeepForCooker = 0x800,
		RF_NeedPostLoad = 0x1000,
		RF_NeedPostLoadSubobjects = 0x2000,
		RF_NewerVersionExists = 0x4000,
		RF_BeginDestroyed = 0x8000,
		RF_FinishDestroyed = 0x10000,
		RF_BeingRegenerated = 0x20000,
		RF_DefaultSubObject = 0x40000,
		RF_WasLoaded = 0x80000,
		RF_TextExportTransient = 0x100000,
		RF_LoadCompleted = 0x200000,
		RF_InheritableComponentTemplate = 0x400000,
		RF_DuplicateTransient = 0x800000,
		RF_StrongRefOnFrame = 0x1000000,
		RF_NonPIEDuplicateTransient = 0x2000000,
		RF_Dynamic = 0x4000000,
		RF_WillBeLoaded = 0x8000000,
		RF_HasExternalPackage = 0x10000000,
	};

protected:

	UClassPtr Class;
	UObjectPtr Outer;
	std::string Name;
	Flags ObjectFlags;
	// The package that owns this export. Null for objects that own themselves. No Unreal equivalent.
	UObject* OwningPackage = nullptr;
	std::vector<std::pair<const std::string&, TUniquePtr<class IPropValue>>> PropertyValues;

	template <typename T = UObject>
	__forceinline TObjectPtr<T> This()
	{
		return std::dynamic_pointer_cast<T>(shared_from_this());
	}

public:

	// Getters

	__forceinline std::string GetName()
	{
		return Name;
	}

	// CPakParser reads the name without copying it. No Unreal equivalent.
	__forceinline const std::string& GetNameString() const
	{
		return Name;
	}

	__forceinline UClassPtr GetClass()
	{
		return Retain(Class);
	}

	__forceinline UObjectPtr GetOuter()
	{
		return Retain(Outer);
	}

	// CPakParser keeps the whole package alive while a caller holds one of its objects. No Unreal equivalent.
	template <typename T>
	static TObjectPtr<T> Retain(const TObjectPtr<T>& Object)
	{
		if (!Object.IsUnowned())
			return Object;
		UObject* Owner = Object->OwningPackage ? Object->OwningPackage : Object.Get();
		return TSharedPtr<T>(Owner->shared_from_this(), Object.Get());
	}

	// Setters

	__forceinline void SetName(std::string& Val)
	{
		Name = Val;
	}

	__forceinline void SetClass(UClassPtr Val)
	{
		Class = Val;
	}

	__forceinline void SetOuter(UObjectPtr Val)
	{
		Outer = Val;
	}

	// Flags

	__forceinline void SetFlags(Flags NewFlags)
	{
		ObjectFlags = static_cast<Flags>(ObjectFlags & NewFlags);
	}

	__forceinline void SetFlagsTo(Flags NewFlags)
	{
		ObjectFlags = NewFlags;
	}

	__forceinline Flags GetFlags()
	{
		return ObjectFlags;
	}

	__forceinline void ClearFlags(Flags NewFlags)
	{
		ObjectFlags = static_cast<Flags>(ObjectFlags & ~NewFlags);
	}

	__forceinline bool HasAnyFlags(Flags FlagsToCheck) const
	{
		return (ObjectFlags & FlagsToCheck) != 0;
	}

	__forceinline bool IsLoaded()
	{
		return ObjectFlags & RF_WasLoaded;
	}

	virtual void Load() { }

	virtual void Serialize(FArchive& Ar);

	// CPakParser lists the serialized properties. A null value was serialized as zero. No Unreal equivalent.
	const auto& GetPropertyValues() const
	{
		return PropertyValues;
	}

	// CPakParser exposes parsed properties to native readers. No Unreal equivalent.
	IPropValue* FindSerializedProperty(std::string_view PropertyName) const
	{
		for (auto& Property : PropertyValues)
		{
			if (Property.second && Property.first == PropertyName)
				return Property.second.get();
		}
		return nullptr;
	}

	// CPakParser retrieves decoded export values by name. No Unreal equivalent.
	template <typename T>
	std::optional<T> TryGetProperty(std::string_view PropertyName) const
	{
		if (const auto* Property = FindSerializedProperty(PropertyName))
			return Property->TryGetValue<T>();

		return std::nullopt;
	}

	template <typename T>
	inline T GetProperty(std::string_view PropertyName) const
	{
		return TryGetProperty<T>(PropertyName).value();
	}

	std::optional<const IPropValue*> TryGetProperty(std::string_view PropertyName) const
	{
		if (const auto* Property = FindSerializedProperty(PropertyName))
			return std::make_optional(Property);

		return std::nullopt;
	}

	inline const IPropValue* GetProperty(std::string_view PropertyName) const
	{
		return TryGetProperty(PropertyName).value_or(nullptr);
	}
};

// put structs and objects in the same file cause module forward declarations are finicky

export class UStruct : public UObject
{
public:

	friend class UObject;
	friend class Mappings;

	~UStruct();

private:

	UStructPtr Super;
	FProperty* PropertyLink = nullptr;

public:

	void SetSuper(UStructPtr Val);
	const UStructPtr& GetSuper() const { return Super; } // By reference, since threads loading packages share one reference count

	__forceinline FProperty* GetPropertyLink()
	{
		return PropertyLink;
	}

	void SerializeScriptProperties(FArchive& Ar, UObjectPtr Object);
	TUniquePtr<IPropValue> SerializeItem(FArchive& Ar);
};


export class UClass : public UStruct
{
public:

	friend class UObject;
};

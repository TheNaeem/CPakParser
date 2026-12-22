module;

#include "Core/Defines.h"

export module CPakParser.Reflection.StructProperty;

import CPakParser.Core;

export class FStructProperty : public FProperty
{
public:

	friend class FPropertyFactory;

	struct Value : public IPropValue
	{
	public:

		UObjectPtr StructObject;

		EPropertyType GetType() const override { return EPropertyType::StructProperty; }

		// Runtime/CoreUObject/Public/UObject/ObjectPtr.h: type-checked object pointer casts.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.PlaceObject && Type.PlaceObject(nullptr, &StructObject);
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Type.PlaceObject && Type.PlaceObject(OutBuffer, &StructObject);
		}
	};

	template <typename StructType>
	struct NativeValue : public IPropValue
	{
	public:

		StructType Value;

		EPropertyType GetType() const override { return EPropertyType::StructProperty; }

		FNativeStructView GetNativeStruct() const override
		{
			return { &Value, sizeof(StructType), &typeid(StructType), std::is_trivially_copyable_v<StructType> };
		}

		// Runtime/CoreUObject/Private/UObject/Class.cpp: UScriptStruct::CopyScriptStruct.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<StructType>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Type.Copy(OutBuffer, Value);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		return Struct->SerializeItem(Ar);
	}

private:

	UStructPtr Struct;
};

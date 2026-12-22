module;

#include "Core/Defines.h"

export module CPakParser.Reflection.MapProperty;

import CPakParser.Core;
// CPakParser stores decoded container entries and reports invalid counts. No Unreal equivalent.
import <vector>;
import <utility>;

export class FMapProperty : public FProperty
{
public:

	friend class FPropertyFactory;

	~FMapProperty() override
	{
		delete KeyType;
		delete ValueType;
	}

private:

	FProperty* KeyType = nullptr;
	FProperty* ValueType = nullptr;

public:

	class Value : public IPropValue
	{
	public:

		std::vector<std::pair<TUniquePtr<IPropValue>, TUniquePtr<IPropValue>>> Entries;

		EPropertyType GetType() const override { return EPropertyType::MapProperty; }

		// CPakParser converts decoded map entries to the requested C++ container. No Unreal equivalent.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Kind == EPropertyType::MapProperty && Type.Insert;
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (!IsAcceptableType(Type))
				return false;

			for (const auto& [Key, Value] : Entries)
			{
				if (!Key || !Value || !Type.Insert(OutBuffer, *Key, Value.get()))
					return false;
			}
			return true;
		}
	};

	// Runtime/CoreUObject/Private/UObject/PropertyMap.cpp: FMapProperty::SerializeItem.
	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		int32_t NumToRemove = 0;
		Ar << NumToRemove;
		Ar.CheckCount(NumToRemove);

		for (; NumToRemove > 0; --NumToRemove)
			KeyType->Serialize(Ar);

		int32_t NumEntries = 0;
		Ar << NumEntries;
		Ar.CheckCount(NumEntries);

		Ret->Entries.resize(NumEntries);
		for (auto& [Key, Value] : Ret->Entries)
		{
			Key = KeyType->Serialize(Ar);
			Value = ValueType->Serialize(Ar);
		}

		return Ret;
	}

	__forceinline FProperty* GetKeyProp()
	{
		return KeyType;
	}

	__forceinline FProperty* GetValueProp()
	{
		return ValueType;
	}
};
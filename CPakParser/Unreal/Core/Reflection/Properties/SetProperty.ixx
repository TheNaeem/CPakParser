module;

#include "Core/Defines.h"

export module CPakParser.Reflection.SetProperty;

import CPakParser.Core;
// CPakParser stores decoded container entries and reports invalid counts. No Unreal equivalent.
import <vector>;

export class FSetProperty : public FProperty
{
public:

	friend class FPropertyFactory;

	~FSetProperty() override { delete ElementType; }

private:

	FProperty* ElementType = nullptr;

public:

	class Value : public IPropValue
	{
	public:

		std::vector<TUniquePtr<IPropValue>> Set;

		EPropertyType GetType() const override { return EPropertyType::SetProperty; }

		// CPakParser converts decoded set elements to the requested C++ container. No Unreal equivalent.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Kind == EPropertyType::SetProperty && Type.Insert;
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (!IsAcceptableType(Type))
				return false;

			for (const auto& Element : Set)
			{
				if (!Element || !Type.Insert(OutBuffer, *Element, nullptr))
					return false;
			}
			return true;
		}
	};

	// Runtime/CoreUObject/Private/UObject/PropertySet.cpp: FSetProperty::SerializeItem.
	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		int32_t NumToRemove = 0;
		Ar << NumToRemove;
		Ar.CheckCount(NumToRemove);

		for (; NumToRemove > 0; --NumToRemove)
			ElementType->Serialize(Ar);

		int32_t NumEntries = 0;
		Ar << NumEntries;
		Ar.CheckCount(NumEntries);

		Ret->Set.resize(NumEntries);
		for (auto& Element : Ret->Set)
			Element = ElementType->Serialize(Ar);

		return Ret;
	}

	__forceinline FProperty* GetElementType()
	{
		return ElementType;
	}
};
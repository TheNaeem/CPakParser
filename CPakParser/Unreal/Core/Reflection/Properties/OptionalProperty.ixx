module;

#include "Core/Defines.h"

export module CPakParser.Reflection.OptionalProperty;

import CPakParser.Core;

export class FOptionalProperty : public FProperty
{
public:

	explicit FOptionalProperty(FProperty* InElementType) : ElementType(InElementType)
	{
	}

	__forceinline FProperty* GetElementType() const
	{
		return ElementType.get();
	}

	// CPakParser exposes an unset value as an empty std::optional. No Unreal equivalent.
	struct Value : public IPropValue
	{
		TUniquePtr<IPropValue> Element;

		EPropertyType GetType() const override { return EPropertyType::OptionalProperty; }

		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Kind == EPropertyType::OptionalProperty && Type.Insert;
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return IsAcceptableType(Type) && (!Element || Type.Insert(OutBuffer, *Element, nullptr));
		}
	};

	// Runtime/CoreUObject/Private/UObject/PropertyOptional.cpp: FOptionalProperty::SerializeItem.
	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		bool bIsSet = false;
		Ar << bIsSet;
		if (bIsSet)
		{
			Ret->Element = ElementType->Serialize(Ar);
			if (!Ret->Element)
				return nullptr;
		}
		return Ret;
	}

private:

	TUniquePtr<FProperty> ElementType;
};

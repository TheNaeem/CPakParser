module;

#include "Core/Defines.h"

export module CPakParser.Reflection.ObjectProperty;

import CPakParser.Core;

export class FObjectProperty : public FProperty
{
public:

	struct Value : public IPropValue
	{
	public:

		UObjectPtr Object;

		EPropertyType GetType() const override { return EPropertyType::ObjectProperty; }

		// Runtime/CoreUObject/Public/UObject/ObjectPtr.h: type-checked object pointer casts.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.PlaceObject && Type.PlaceObject(nullptr, &Object);
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Type.PlaceObject && Type.PlaceObject(OutBuffer, &Object);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Object;

		return std::move(Ret);
	}
};

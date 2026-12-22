module;

#include "Core/Defines.h"

export module CPakParser.Reflection.StrProperty;

import CPakParser.Core;
import <string>;

export class FStrProperty : public FProperty
{
public:

	class Value : public IPropValue
	{
	public:

		std::string Str;

		EPropertyType GetType() const override { return EPropertyType::StrProperty; }

		// Runtime/CoreUObject/Public/UObject/UnrealType.h: FStrProperty.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<std::string>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Type.Copy(OutBuffer, Str);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Str;

		return std::move(Ret);
	}
};
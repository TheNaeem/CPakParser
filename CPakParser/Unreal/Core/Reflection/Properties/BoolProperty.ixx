module;

#include "Core/Defines.h"

export module CPakParser.Reflection.BoolProperty;

export import CPakParser.Core;

export class FBoolProperty : public FProperty
{
public:

	struct Value : public IPropValue
	{
		bool Val = false;

		EPropertyType GetType() const override { return EPropertyType::BoolProperty; }

		// Runtime/CoreUObject/Public/UObject/UnrealType.h: FBoolProperty::GetPropertyValue.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<bool>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Type.Copy(OutBuffer, Val);
		}
	};

	TUniquePtr<IPropValue> Serialize(class FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();

		uint8_t ByteValue;
		Ar << ByteValue;

		Ret->Val = ByteValue;

		return std::move(Ret);
	}
};
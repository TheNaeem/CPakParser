module;

#include "Core/Defines.h"

export module CPakParser.Reflection.NameProperty;

import CPakParser.Core;
import CPakParser.Core.FName;

export class FNameProperty : public FProperty
{
public:

	class Value : public IPropValue
	{
	public:

		FName Name;

		EPropertyType GetType() const override { return EPropertyType::NameProperty; }

		// Runtime/Core/Public/UObject/NameTypes.h: FName::ToString.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<FName>() || Type.Is<std::string>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (Type.Is<std::string>())
				return Type.Copy(OutBuffer, Name.ToString());

			return Type.Copy(OutBuffer, Name);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Name;

		return std::move(Ret);
	}
};
module;

#include "Core/Defines.h"

export module CPakParser.Reflection.TextProperty;

import CPakParser.Core;
import CPakParser.Localization.Text;

export class FTextProperty : public FProperty
{
public:

	class Value : public IPropValue
	{
	public:

		FText Text;

		EPropertyType GetType() const override { return EPropertyType::TextProperty; }

		// Runtime/Core/Public/Internationalization/Text.h: FText::ToString.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<FText>() || Type.Is<std::string>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (Type.Is<std::string>())
				return Type.Copy(OutBuffer, Text.ToString());

			return Type.Copy(OutBuffer, Text);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Text;

		return std::move(Ret);
	}
};
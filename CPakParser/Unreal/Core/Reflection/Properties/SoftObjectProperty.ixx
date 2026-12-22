module;

#include "Core/Defines.h"

export module CPakParser.Reflection.SoftObjectProperty;

import CPakParser.Core;
import CPakParser.Paths.SoftObjectPath;

export class FSoftObjectProperty : public FProperty
{
public:

	class Value : public IPropValue
	{
	public:

		FSoftObjectPath Path;

		EPropertyType GetType() const override { return EPropertyType::SoftObjectProperty; }

		// Runtime/CoreUObject/Private/UObject/SoftObjectPath.cpp: FSoftObjectPath::ToString.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<FSoftObjectPath>() || Type.Is<std::string>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (Type.Is<std::string>())
				return Type.Copy(OutBuffer, Path.ToString());

			return Type.Copy(OutBuffer, Path);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Archive) override
	{
		auto Ret = std::make_unique<Value>();
		Archive << Ret->Path;

		return std::move(Ret);
	}
};
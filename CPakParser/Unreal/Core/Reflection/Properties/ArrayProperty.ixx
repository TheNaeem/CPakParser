module;

#include "Core/Defines.h"

export module CPakParser.Reflection.ArrayProperty;

export import CPakParser.Core;
import <vector>;
// CPakParser reports invalid array counts with exceptions. No Unreal equivalent.
import <stdexcept>;

export class FArrayProperty : public FProperty
{
public:

	friend class FPropertyFactory;

	struct Value : public IPropValue
	{
	public:

		std::vector<TUniquePtr<class IPropValue>> Array;

		// CPakParser converts decoded array elements to the requested C++ container. No Unreal equivalent.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Kind == EPropertyType::ArrayProperty && Type.Insert;
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (!IsAcceptableType(Type))
				return false;

			for (const auto& Element : Array)
			{
				if (!Element || !Type.Insert(OutBuffer, *Element, nullptr))
					return false;
			}
			return true;
		}
	};

	TUniquePtr<class IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<FArrayProperty::Value>();

		if (Ar.UseUnversionedPropertySerialization())
		{
			// Runtime/CoreUObject/Private/UObject/PropertyArray.cpp: FArrayProperty::SerializeItem.
			int32_t ArrayCount = 0;
			Ar << ArrayCount;
			if (ArrayCount < 0)
				throw std::runtime_error("Invalid property array count");

			Ret->Array.resize(ArrayCount);

			for (auto& Element : Ret->Array)
				Element = ElementType->Serialize(Ar);

			return std::move(Ret);
		}

		return nullptr; // TODO: property tag crap
	}

private:

	FProperty* ElementType;

public:

	__forceinline FProperty* GetElementType()
	{
		return ElementType;
	}
};
module;

#include "Core/Defines.h"

export module CPakParser.Reflection.ArrayProperty;

export import CPakParser.Core;
import <vector>;

export class FArrayProperty : public FProperty
{
public:

	friend class FPropertyFactory;

	~FArrayProperty() override { delete ElementType; }

	struct Value : public IPropValue
	{
	public:

		std::vector<TUniquePtr<class IPropValue>> Array;

		EPropertyType GetType() const override { return EPropertyType::ArrayProperty; }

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
			Ar.CheckCount(ArrayCount);

			Ret->Array.resize(ArrayCount);

			for (auto& Element : Ret->Array)
				Element = ElementType->Serialize(Ar);

			return std::move(Ret);
		}

		return nullptr; // TODO: property tag crap
	}

private:

	FProperty* ElementType = nullptr;

public:

	__forceinline FProperty* GetElementType()
	{
		return ElementType;
	}
};
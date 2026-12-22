module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

export module CPakParser.Reflection.EnumProperty;

import CPakParser.Core;
import <string>;
import <vector>;
import CPakParser.Core.FName;
import CPakParser.Map;

export struct FReflectedEnum // traits that can be shared across multiple instances of the same enum property
{
	std::vector<std::string> Enum;
	std::string EnumName;
	TMap<int64_t, uint16_t> ExplicitValueIndices;
};

export class FEnumProperty : public FProperty
{
public:

	friend class FPropertyFactory;

	~FEnumProperty() override { delete UnderlyingProp; }

	struct Value : public IPropValue
	{
		TUniquePtr<IPropValue> Number;
		std::string EnumName;

		EPropertyType GetType() const override { return EPropertyType::EnumProperty; }

		// Runtime/CoreUObject/Private/UObject/EnumProperty.cpp: FEnumProperty uses an underlying numeric property.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			if (Type.Is<FName>() || Type.Is<std::string>())
				return !EnumName.empty();

			return Number && Number->IsAcceptableType(Type);
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (!EnumName.empty())
			{
				if (Type.Is<FName>())
				{
					*static_cast<FName*>(OutBuffer) = EnumName;
					return true;
				}
				if (Type.Is<std::string>())
					return Type.Copy(OutBuffer, EnumName);
			}
			return Number && Number->PlaceValue(Type, OutBuffer);
		}
	};

private:

	TSharedPtr<FReflectedEnum> Enum;
	// Runtime/CoreUObject/Private/UObject/EnumProperty.cpp: FEnumProperty uses an underlying numeric property.
	FProperty* UnderlyingProp = nullptr;

public:

	__forceinline FProperty* GetUnderlying()
	{
		return UnderlyingProp;
	}

	// CPakParser mappings may omit enum metadata. No Unreal equivalent.
	__forceinline std::vector<std::string> GetValues()
	{
		return Enum ? Enum->Enum : std::vector<std::string>{};
	}

	__forceinline std::string GetEnumName()
	{
		return Enum ? Enum->EnumName : std::string{};
	}

	// Runtime/CoreUObject/Private/Serialization/UnversionedPropertySerialization.cpp: enum values use their underlying integer.
	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		if (!UnderlyingProp)
			return nullptr;

		auto Ret = std::make_unique<Value>();
		Ret->Number = UnderlyingProp->Serialize(Ar);
		if (!Ret->Number)
			return nullptr;
		if (!Enum)
			return Ret;

		auto Number = Ret->Number->TryGetValue<int64_t>();
		if (!Number)
			return Ret;

		uint64_t EnumIndex = static_cast<uint64_t>(*Number);
		if (!Enum->ExplicitValueIndices.empty())
		{
			auto Entry = Enum->ExplicitValueIndices.find(*Number);
			if (Entry == Enum->ExplicitValueIndices.end())
				return Ret;
			EnumIndex = Entry->second;
		}
		if (EnumIndex < Enum->Enum.size())
			Ret->EnumName = Enum->Enum[EnumIndex];

		return Ret;
	}
};

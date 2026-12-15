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

	struct Value : public IPropValue
	{
		int64_t BinaryValue = 0;
		std::string EnumName;

		__forceinline bool IsAcceptableType(EPropertyType Type) override
		{
			return
				Type == EPropertyType::StrProperty or
				Type == EPropertyType::NameProperty;
		}

		__forceinline void PlaceValue(EPropertyType Type, void* OutBuffer) override
		{
			if (Type == EPropertyType::NameProperty)
			{
				*((FName*)OutBuffer) = EnumName;
			}
			else if (Type == EPropertyType::StrProperty)
			{
				*((std::string*)OutBuffer) = EnumName;
			}
		}
	};

private:

	TSharedPtr<FReflectedEnum> Enum;
	FProperty* UnderlyingProp;

public:

	__forceinline FProperty* GetUnderlying()
	{
		return UnderlyingProp;
	}

	__forceinline std::vector<std::string> GetValues()
	{
		return Enum->Enum;
	}

	__forceinline std::string GetEnumName()
	{
		return Enum->EnumName;
	}

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();

		if (Enum and UnderlyingProp)
		{
			auto EnumVal = UnderlyingProp->Serialize(Ar);
			auto IntValOpt = EnumVal->TryGetValue<int64_t>();

			if (!IntValOpt.has_value())
				return nullptr;

			const int64_t EnumValue = IntValOpt.value();
			uint64_t EnumIndex = static_cast<uint64_t>(EnumValue);
			if (!Enum->ExplicitValueIndices.empty())
			{
				auto Entry = Enum->ExplicitValueIndices.find(EnumValue);
				if (Entry == Enum->ExplicitValueIndices.end())
					return nullptr;
				EnumIndex = Entry->second;
			}

			if (EnumIndex >= Enum->Enum.size())
				return nullptr;

			Ret->EnumName = Enum->Enum[EnumIndex];
		}

		return std::move(Ret);
	}
};

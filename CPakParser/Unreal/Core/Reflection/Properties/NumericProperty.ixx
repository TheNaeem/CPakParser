module;

#include "Core/Defines.h"

export module CPakParser.Reflection.NumericProperty;

import CPakParser.Core;

// CPakParser checks bounds when converting a decoded number. No Unreal equivalent.
import <cmath>;
import <limits>;
import <type_traits>;
import <utility>;

export template <typename NumType, EPropertyType NumPropType>
class TNumericProperty : public FProperty
{
public:

	class Value : public IPropValue
	{
	public:

		NumType Val = 0;

		EPropertyType GetType() const override { return NumPropType; }

		// Runtime/CoreUObject/Public/UObject/UnrealType.h: FNumericProperty value access.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Convert(Type, nullptr);
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Convert(Type, OutBuffer);
		}

	private:

		bool Convert(const FPropertyValueType& Type, void* OutBuffer) const
		{
			return TryPlace<NumType>(Type, OutBuffer) ||
				TryPlace<uint8_t>(Type, OutBuffer) || TryPlace<int8_t>(Type, OutBuffer) ||
				TryPlace<uint16_t>(Type, OutBuffer) || TryPlace<int16_t>(Type, OutBuffer) ||
				TryPlace<uint32_t>(Type, OutBuffer) || TryPlace<int32_t>(Type, OutBuffer) ||
				TryPlace<uint64_t>(Type, OutBuffer) || TryPlace<int64_t>(Type, OutBuffer) ||
				TryPlace<float>(Type, OutBuffer) || TryPlace<double>(Type, OutBuffer);
		}

		template <typename T>
		bool TryPlace(const FPropertyValueType& Type, void* OutBuffer) const
		{
			if (!Type.Is<T>())
				return false;

			if constexpr (std::is_integral_v<T> && std::is_integral_v<NumType>)
			{
				if (!std::in_range<T>(Val))
					return false;
			}
			else if constexpr (std::is_integral_v<T>)
			{
				const auto Truncated = std::trunc(static_cast<double>(Val));
				const auto UpperBound = std::ldexp(1., std::numeric_limits<T>::digits);
				const auto LowerBound = std::is_signed_v<T> ? -UpperBound : 0.;
				if (!(Truncated >= LowerBound && Truncated < UpperBound))
					return false;
			}
			else if constexpr (std::is_floating_point_v<NumType> && sizeof(T) < sizeof(NumType))
			{
				if (std::isfinite(Val) && std::abs(Val) > std::numeric_limits<T>::max())
					return false;
			}

			if (OutBuffer)
				*static_cast<T*>(OutBuffer) = static_cast<T>(Val);
			return true;
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Val;

		return std::move(Ret);
	}
};

export typedef TNumericProperty<float, EPropertyType::FloatProperty> FFloatProperty;
export typedef TNumericProperty<double, EPropertyType::DoubleProperty> FDoubleProperty;
export typedef TNumericProperty<int8_t, EPropertyType::Int8Property> FInt8Property;
export typedef TNumericProperty<int16_t, EPropertyType::Int16Property> FInt16Property;
export typedef TNumericProperty<int32_t, EPropertyType::IntProperty> FIntProperty;
export typedef TNumericProperty<int64_t, EPropertyType::Int64Property> FInt64Property;
export typedef TNumericProperty<uint16_t, EPropertyType::UInt16Property> FUInt16Property;
export typedef TNumericProperty<uint32_t, EPropertyType::UInt32Property> FUInt32Property;
export typedef TNumericProperty<uint64_t, EPropertyType::UInt64Property> FUInt64Property;

// Runtime/CoreUObject/Private/UObject/PropertyByte.cpp: a byte without enum metadata uses numeric serialization.
export typedef TNumericProperty<uint8_t, EPropertyType::ByteProperty> FByteProperty;

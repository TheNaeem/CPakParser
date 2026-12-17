module;

#include "Dataminer/VersionConstants.h"

export module CPakParser.Math.PerPlatform;

import CPakParser.Core;
// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
import CPakParser.Math.FrameRate;
import CPakParser.Core.FName;
import <utility>;
import <vector>;

// Runtime/Engine/Public/PerPlatformProperties.h: cooked defaults and per-platform overrides.
export template<typename _StructType, typename _ValueType>
struct TPerPlatformProperty
{
	typedef _ValueType ValueType;
	typedef _StructType StructType;

	_ValueType GetDefault() const
	{
		// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty::GetDefault.
		const _StructType* This = static_cast<const _StructType*>(this);
		return This->Default;
	}

	_ValueType GetValue() const
	{
		// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty::GetValue.
		return GetDefault();
	}

	bool bCooked = false;
	std::vector<std::pair<FName, _ValueType>> PerPlatform;

	template<typename OStructType, typename OValueType>
	friend FArchive& operator<<(FArchive& Ar, TPerPlatformProperty<OStructType, OValueType>& Property)
	{
		OStructType* This = static_cast<OStructType*>(&Property);
		// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty::Serialize.
		Ar << Property.bCooked << This->Default;
		if (!Property.bCooked && (Ar.UEVer().ToValue() >= UE5_8 || Ar.IsFilterEditorOnly()))
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Property.PerPlatform;

		return Ar;
	}
};

// Runtime/Engine/Public/PerPlatformProperties.h: the per-platform struct variants.
export template<typename T, typename Tag = void>
struct TPerPlatformValue : public TPerPlatformProperty<TPerPlatformValue<T, Tag>, T>
{
	T Default{};
};

export using FPerPlatformBool = TPerPlatformValue<bool>;
export using FPerPlatformInt = TPerPlatformValue<int32_t>;
export using FPerPlatformFrameRate = TPerPlatformValue<FFrameRate>;
export using FPerPlatformFString = TPerPlatformValue<std::string>;
export using FPerPlatformERigLogicFloatingPointType = TPerPlatformValue<int32_t, struct FRigLogicFloatingPointTypeTag>;
export using FPerPlatformERigLogicCalculationType = TPerPlatformValue<int32_t, struct FRigLogicCalculationTypeTag>;

export struct FPerPlatformFloat : public TPerPlatformProperty<FPerPlatformFloat, float>
{
	float Default;

	FPerPlatformFloat()
	: Default(0.f)
	{
	}

	FPerPlatformFloat(float InDefaultValue)
	: Default(InDefaultValue)
	{
	}
};

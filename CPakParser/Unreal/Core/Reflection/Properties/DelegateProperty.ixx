module;

#include "Core/Defines.h"

export module CPakParser.Reflection.DelegateProperty;

export import CPakParser.Core;
import CPakParser.Delegates.MulticastScriptDelegate;

export struct FDelegateProperty : public FProperty
{
	struct Value : public IPropValue
	{
		FScriptDelegate Delegate;

		EPropertyType GetType() const override { return EPropertyType::DelegateProperty; }

		// Runtime/Core/Public/UObject/ScriptDelegates.h: TScriptDelegate::GetFunctionName.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<FScriptDelegate>() || Type.Is<std::string>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			if (Type.Is<std::string>())
				return Type.Copy(OutBuffer, Delegate.GetFunctionName());

			return Type.Copy(OutBuffer, Delegate);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Delegate;

		return std::move(Ret);
	}
};

export struct FMulticastDelegateProperty : public FProperty
{
	struct Value : public IPropValue
	{
		FMulticastScriptDelegate Delegate;

		EPropertyType GetType() const override { return EPropertyType::MulticastDelegateProperty; }

		// Runtime/Core/Public/UObject/ScriptDelegates.h: TMulticastScriptDelegate.
		bool IsAcceptableType(const FPropertyValueType& Type) const override
		{
			return Type.Is<FMulticastScriptDelegate>();
		}

		bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const override
		{
			return Type.Copy(OutBuffer, Delegate);
		}
	};

	TUniquePtr<IPropValue> Serialize(FArchive& Ar) override
	{
		auto Ret = std::make_unique<Value>();
		Ar << Ret->Delegate;

		return std::move(Ret);
	}
};
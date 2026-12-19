export module CPakParser.Delegates.ScriptDelegate;

import CPakParser.Core;
import CPakParser.Core.FName;

export class FScriptDelegate
{
	UObjectPtr Object;
	FName FunctionName;

public:

	friend class FArchive& operator<<(FArchive& Ar, FScriptDelegate& Delegate)
	{
		return Ar << Delegate.Object << Delegate.FunctionName;
	}

	// Runtime/Core/Public/UObject/ScriptDelegates.h: TScriptDelegate::GetFunctionName.
	__forceinline std::string GetFunctionName() const
	{
		return FunctionName.ToString();
	}

	__forceinline UObjectPtr GetObject()
	{
		return Object;
	}
};

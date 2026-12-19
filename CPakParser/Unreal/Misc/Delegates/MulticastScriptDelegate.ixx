export module CPakParser.Delegates.MulticastScriptDelegate;

export import CPakParser.Delegates.ScriptDelegate;
import CPakParser.Core;
import <vector>;

export class FMulticastScriptDelegate
{
public:

	// Runtime/Core/Public/UObject/ScriptDelegates.h: TMulticastScriptDelegate::GetInvocationList.
	__forceinline const std::vector<FScriptDelegate>& GetInvocationList() const
	{
		return InvocationList;
	}

	friend class FArchive& operator<<(FArchive& Ar, FMulticastScriptDelegate& Delegate)
	{
		return Ar << Delegate.InvocationList;
	}

protected:

	std::vector<FScriptDelegate> InvocationList;
};

export module CPakParser.Curves.KeyHandleMap;

import CPakParser.Core;

// Runtime/Engine/Public/Curves/KeyHandle.h: FKeyHandleMap is transient and has no cooked payload.
export struct FKeyHandleMap
{
	friend FArchive& operator<<(FArchive& Ar, FKeyHandleMap&)
	{
		return Ar;
	}
};

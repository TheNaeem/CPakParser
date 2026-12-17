export module CPakParser.Structs.NetId;

import CPakParser.Core;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;

// Runtime/Engine/Private/OnlineReplStructs.cpp: FUniqueNetIdRepl::Serialize.
export struct FUniqueNetIdRepl
{
	int32_t Size = 0;
	FName Type;
	std::string UniqueId;

	friend FArchive& operator<<(FArchive& Ar, FUniqueNetIdRepl& Value)
	{
		Ar << Value.Size;
		if (Value.Size > 0)
		{
			Ar << Value.Type;
			// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
			if (!Ar.ReadString(Value.UniqueId))
				throw std::runtime_error("Invalid serialized string");
		}
		return Ar;
	}
};

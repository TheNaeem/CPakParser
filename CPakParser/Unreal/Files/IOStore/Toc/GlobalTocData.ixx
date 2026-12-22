module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:GlobalTocData;

import :ForwardDeclarations;
import CPakParser.IOStore.ScriptObjectEntry;
import CPakParser.Map;
import CPakParser.Names.NameMap;
import CPakParser.Package.ObjectIndex;

export struct FGlobalTocData // inspired by the CUE4Parse IoGlobalData class. huge shoutout to them
{
	FNameMap NameMap;
	TMap<FPackageObjectIndex, FScriptObjectEntry> ScriptObjectByGlobalIdMap;

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: script object metadata.
	bool Serialize(const TSharedPtr<FIoStoreReader>& Reader);
};

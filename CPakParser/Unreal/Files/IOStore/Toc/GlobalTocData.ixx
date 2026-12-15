module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

export module CPakParser.IOStore.GlobalTocData;

import CPakParser.Core.ForwardDeclarations;
import CPakParser.IOStore.ScriptObjectEntry;
import CPakParser.Map;
import CPakParser.Names.NameMap;
import CPakParser.Package.ObjectIndex;

export struct FGlobalTocData // inspired by the CUE4Parse IoGlobalData class. huge shoutout to them
{
	FNameMap NameMap;
	TMap<FPackageObjectIndex, FScriptObjectEntry> ScriptObjectByGlobalIdMap;

	void Serialize(TSharedPtr<FIoStoreReader> Reader);
};

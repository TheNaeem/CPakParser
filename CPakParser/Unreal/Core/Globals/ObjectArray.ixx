module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:ObjectArray;

import :GlobalTocData;
import CPakParser.Core;
import CPakParser.Map;
import CPakParser.Package.ObjectIndex;
import <atomic>;
import <shared_mutex>;
import <string>;

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FGlobalImportStore.
// Owns the mapped types and script objects shared by every package. Any number of threads can load packages with it once
// the mappings and global.utoc are loaded.
export class FObjectArray
{
public:

	bool LoadMappings(const std::string& UsmapPath);
	void Link(const FGlobalTocData& InGlobalToc); // Every load calls this. Only the first one does any work

	UObjectPtr FindScriptObject(FPackageObjectIndex Index);
	UStructPtr FindStruct(const std::string& Name) const;
	TMap<std::string, UObjectPtr> GetObjects();

private:

	UObjectPtr FindOrCreateScriptObject(FPackageObjectIndex Index);

	const FGlobalTocData* GlobalToc = nullptr;
	std::atomic<bool> bLinked = false;
	TMap<std::string, UObjectPtr> MappedTypes; // Never changes once linked, so reads need no lock
	std::shared_mutex ScriptObjectsLock;
	TMap<FPackageObjectIndex, UObjectPtr> ScriptObjects; // Created on first use, since packages need few of them
};

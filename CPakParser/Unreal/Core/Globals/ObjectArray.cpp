module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <mutex>
#include <shared_mutex>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Core.GlobalContext;

import CPakParser.IOStore.ScriptObjectEntry;

// CPakParser reads types from a usmap file. No Unreal equivalent.
bool FObjectArray::LoadMappings(const std::string& UsmapPath)
{
	std::unique_lock Lock(ScriptObjectsLock);
	bLinked = false;
	ScriptObjects.clear(); // Some of these may be mapped now
	return Mappings::RegisterTypesFromUsmap(UsmapPath, MappedTypes);
}

// CPakParser gives mapped types the outers that usmap files leave out, before other threads can see them. No Unreal equivalent.
void FObjectArray::Link(const FGlobalTocData& InGlobalToc)
{
	if (bLinked.load(std::memory_order_acquire))
		return;
	std::unique_lock Lock(ScriptObjectsLock);
	if (bLinked.load(std::memory_order_relaxed))
		return;

	GlobalToc = &InGlobalToc;
	const auto& Entries = GlobalToc->ScriptObjectByGlobalIdMap;
	for (const auto& [Index, Entry] : Entries)
	{
		const auto Mapped = MappedTypes.find(GlobalToc->NameMap.GetName(Entry.MappedName));
		if (Mapped != MappedTypes.end() && !Mapped->second->GetOuter())
			Mapped->second->SetOuter(FindOrCreateScriptObject(Entry.OuterIndex));
	}
	bLinked.store(!Entries.empty(), std::memory_order_release); // global.utoc may still be mounted later
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FGlobalImportStore::FindScriptImportObject.
UObjectPtr FObjectArray::FindScriptObject(FPackageObjectIndex Index)
{
	{
		std::shared_lock Lock(ScriptObjectsLock);
		if (const auto It = ScriptObjects.find(Index); It != ScriptObjects.end())
			return It->second;
	}
	std::unique_lock Lock(ScriptObjectsLock);
	return FindOrCreateScriptObject(Index);
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FScriptObjectEntry. The caller holds ScriptObjectsLock.
UObjectPtr FObjectArray::FindOrCreateScriptObject(FPackageObjectIndex Index)
{
	if (const auto It = ScriptObjects.find(Index); It != ScriptObjects.end())
		return It->second;

	const auto Entry = GlobalToc->ScriptObjectByGlobalIdMap.find(Index);
	if (Entry == GlobalToc->ScriptObjectByGlobalIdMap.end())
		return nullptr;

	auto Name = GlobalToc->NameMap.GetName(Entry->second.MappedName);
	UObjectPtr Object;
	if (const auto Mapped = MappedTypes.find(Name); Mapped != MappedTypes.end())
	{
		Object = Mapped->second;
	}
	else
	{
		// The entry does not say what kind of object it is. UClass works wherever a class, struct or object is expected.
		Object = UObjectPtr(std::make_shared<UClass>());
		Object->SetName(Name);
		Object->SetFlagsTo(UObject::RF_NeedLoad);
		Object->SetOuter(FindOrCreateScriptObject(Entry->second.OuterIndex));
	}
	ScriptObjects.emplace(Index, Object);
	return Object;
}

// CPakParser resolves named structs from the mappings. No Unreal equivalent.
UStructPtr FObjectArray::FindStruct(const std::string& Name) const
{
	const auto It = MappedTypes.find(Name);
	return It == MappedTypes.end() ? UStructPtr() : UStructPtr(It->second);
}

// CPakParser lists the shared objects by name, preferring mapped types. No Unreal equivalent.
TMap<std::string, UObjectPtr> FObjectArray::GetObjects()
{
	std::shared_lock Lock(ScriptObjectsLock);
	auto Objects = MappedTypes;
	for (auto& [Index, Object] : ScriptObjects)
		Objects.try_emplace(Object->GetName(), Object);
	return Objects;
}

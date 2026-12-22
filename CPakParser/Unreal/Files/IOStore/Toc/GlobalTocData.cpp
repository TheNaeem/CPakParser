module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Core.GlobalContext;

import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.IOStore.ScriptObjectEntry;
import CPakParser.Names.MappedName;
import CPakParser.Serialization.MemoryReader;

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FGlobalImportStore script objects. A container without any is valid.
bool FGlobalTocData::Serialize(const TSharedPtr<FIoStoreReader>& Reader)
{
	auto ChunkId = FIoChunkId(0, 0, EIoChunkType::ScriptObjects); // when in doubt, check the Describe function
	auto OaL = Reader->GetToc()->GetOffsetAndLength(ChunkId);

	if (!OaL.IsValid()) return true;
	auto ScriptObjectsBuffer = Reader->Read(OaL);

	if (!ScriptObjectsBuffer)
		return false;

	auto ScriptObjectsReader = FMemoryReader(ScriptObjectsBuffer.get(), OaL.GetLength());

	NameMap.Serialize(ScriptObjectsReader, FMappedName::EType::Global);

	int32_t NumScriptObjects = 0;
	if (!ScriptObjectsReader.CanRead(sizeof(NumScriptObjects))) return false;
	ScriptObjectsReader << NumScriptObjects;
	if (NumScriptObjects < 0 || !ScriptObjectsReader.CanRead(int64_t(NumScriptObjects) * sizeof(FScriptObjectEntry)))
		return false;

	auto ScriptObjectEntries = (FScriptObjectEntry*)(ScriptObjectsBuffer.get() + ScriptObjectsReader.Tell());

	ScriptObjectByGlobalIdMap.reserve(NumScriptObjects);

	for (int32_t i = 0; i < NumScriptObjects; i++)
	{
		auto& ScriptObjectEntry = ScriptObjectEntries[i];

		ScriptObjectByGlobalIdMap.insert_or_assign(ScriptObjectEntry.GlobalIndex, ScriptObjectEntry);
	}
	return true;
}

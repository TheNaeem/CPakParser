module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
// CPakParser checks the deferred factory's return type. No Unreal equivalent.
#include <concepts>

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: load export bundles by package ID.
export module CPakParser.IOStore.PackageReader;

import CPakParser.Core.GlobalContext;
import CPakParser.Files.ExportState;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.OffsetAndLength;
import <string>;

export class FIoPackageReader
{
public:
	FIoPackageReader(TSharedPtr<GContext> InContext, std::string PackageName);
	UPackagePtr Read(FExportState& State) const;

	// CPakParser lets types with a deferred factory delay the remote read. No Unreal equivalent.
	template <typename T>
	TObjectPtr<T> LoadObject(const std::string& Name)
	{
		if (!Range.IsValid())
			return nullptr;
		if constexpr (requires { { T::CreateDeferred(*this, Name) } -> std::same_as<TObjectPtr<T>>; })
		{
			if (!Source)
				return T::CreateDeferred(*this, Name);
		}

		// CPakParser requests one IoStore export. No Unreal equivalent.
		auto State = FExportState::ForObject<T>(Name);
		auto Package = Read(State);
		return Package ? Package->GetFirstExport().As<T>() : nullptr;
	}

private:
	TSharedPtr<GContext> Context;
	FIoChunkId Chunk;
	TSharedPtr<FIoStoreReader> Source;
	FIoOffsetAndLength Range;
};

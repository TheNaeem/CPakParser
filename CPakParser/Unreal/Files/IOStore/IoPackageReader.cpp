module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: export bundle lookup.
module CPakParser.IOStore.PackageReader;

import CPakParser.Package.Id;
import CPakParser.IOStore.OnDemand;
import CPakParser.Serialization.MemoryReader;

FIoPackageReader::FIoPackageReader(TSharedPtr<GContext> InContext, std::string PackageName)
	: Context(std::move(InContext)), Chunk(FPackageId(std::move(PackageName)).Value(), 0, EIoChunkType::ExportBundleData)
{
	Source = Context->FilesManager.FindIoStoreChunk(Chunk, Range);
	if (!Source && Context->OnDemandStore)
		Range.SetLength(Context->OnDemandStore->GetChunkSize(Chunk));
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FAsyncPackage2::Event_ProcessPackageSummary.
UPackagePtr FIoPackageReader::Read(FExportState& State) const
{
	// Runtime/Core/Private/IO/IoDispatcher.cpp: prefer a local backend mounted after the soft lookup.
	auto LocalRange = Range;
	auto LocalSource = Source;
	if (!LocalSource)
	{
		auto LocalChunk = Chunk;
		LocalSource = Context->FilesManager.FindIoStoreChunk(LocalChunk, LocalRange);
	}
	if (LocalSource)
	{
		auto Bytes = LocalSource->Read(LocalRange);
		if (!Bytes)
			return nullptr;
		FMemoryReader Reader(Bytes.get(), LocalRange.GetLength());
		return FIoStoreToc::CreateZenPackage(Reader, Context, State, Chunk, LocalSource, LocalRange);
	}

	// Runtime/CoreUObject/Private/Serialization/BulkDataStreaming.cpp: retain inline payloads for later reads.
	const auto Size = Range.GetLength();
	if (!Size || !Context->OnDemandStore)
		return nullptr;
	auto Bytes = std::make_shared<std::vector<uint8_t>>(Size);
	if (!Context->OnDemandStore->Read(Chunk, 0, Size, Bytes->data()))
		return nullptr;
	FMemoryReader Reader(Bytes->data(), Size);
	return FIoStoreToc::CreateZenPackage(Reader, Context, State, Chunk, {}, Range, std::move(Bytes));
}

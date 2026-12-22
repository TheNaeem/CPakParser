module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:IoStoreToc;

import :ForwardDeclarations;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Encryption.AES;
import CPakParser.Files.ExportState;
import :FileEntry;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.TocResource;
import CPakParser.Map;
import :Package;

// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
export UObjectPtr ReadStructProperties(FArchive& Ar, UStructPtr Struct);
export UObjectPtr ReadStructProperties(FArchive& Ar, const std::string& Name);

export class FIoStoreToc : public IDiskFile
{
public:

	FIoStoreToc() = default; // never use this

	FIoStoreToc(std::string& TocFilePath);
	FIoStoreToc(TSharedPtr<FIoStoreTocResource> TocRsrc);

	FAESKey& GetEncryptionKey();
	TSharedPtr<FIoStoreTocResource> GetResource();
	std::string GetDiskPath() override;
	void SetKey(FAESKey& InKey);
	void SetReader(TSharedPtr<FIoStoreReader> InReader);
	int32_t GetTocEntryIndex(FIoChunkId& ChunkId);

	FIoOffsetAndLength GetOffsetAndLength(FIoChunkId& ChunkId); 
	std::vector<uint8_t> ReadEntry(FFileEntryInfo& Entry) override;
	bool MountDirectoryIndex(FGameFileManager& GameFiles) override;
	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive uses the package chunk ID.
	UPackagePtr CreatePackage(FArchive& Ar, FFileEntryInfo& Entry, TSharedPtr<GContext> Context, FExportState& ExportState) override;
	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: process package data from an I/O dispatcher backend.
	static UPackagePtr CreateZenPackage(FArchive& Ar, TSharedPtr<GContext> Context, FExportState& ExportState,
		FIoChunkId Chunk, const TSharedPtr<FIoStoreReader>& Source = {}, FIoOffsetAndLength Range = {},
		TSharedPtr<const std::vector<uint8_t>> PackageBytes = {});

private:

	FAESKey Key;
	TSharedPtr<FIoStoreTocResource> Toc;
	TSharedPtr<FIoStoreReader> Reader;
	TMap<FIoChunkId, int32_t> ChunkIdToIndex;
};

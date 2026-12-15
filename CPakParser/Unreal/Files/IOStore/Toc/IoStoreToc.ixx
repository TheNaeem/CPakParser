module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

export module CPakParser.IOStore.Toc;

import CPakParser.Core.ForwardDeclarations;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Encryption.AES;
import CPakParser.Files.ExportState;
import CPakParser.Files.FileEntry;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.TocResource;
import CPakParser.Map;
import CPakParser.Package;

export extern "C++"
{
class FIoStoreToc : public IDiskFile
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
	UPackagePtr CreatePackage(FArchive& Ar, TSharedPtr<GContext> Context, FExportState& ExportState) override;

private:

	FAESKey Key;
	TSharedPtr<FIoStoreTocResource> Toc;
	TSharedPtr<FIoStoreReader> Reader;
	TMap<FIoChunkId, int32_t> ChunkIdToIndex;
};
}

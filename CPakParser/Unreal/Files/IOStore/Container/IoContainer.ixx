module;

#include "Core/Defines.h"

export module CPakParser.IOStore.Container;

export import CPakParser.IOStore.ContainerHeader;
import CPakParser.Encryption.AES;
import CPakParser.IOStore.TocResource;
import CPakParser.Core;
import CPakParser.Files.Provider;
import CPakParser.Serialization.BorrowedArchive;
import <string>;
import <vector>;

// Runtime/PakFile/Internal/IoDispatcherFileBackendTypes.h: FFileIoStoreContainerFilePartition.
export struct FFileIoStoreContainerFilePartition
{
	bool OpenContainer(std::string Path, const TSharedPtr<IFileProvider>& Provider);
	bool Read(uint64_t Offset, uint64_t Length, uint8_t* OutBuffer);

	// Each concurrent read borrows its own reader, so one slow read never blocks the others.
	TUniquePtr<FPakReaderCollection> Readers;
	uint64_t FileSize = 0;
};

export struct FFileIoStoreContainerFile
{
	FFileIoStoreContainerFile() = default;
	FFileIoStoreContainerFile(FFileIoStoreContainerFile&&) = default;
	FFileIoStoreContainerFile(const FFileIoStoreContainerFile&) = delete;

	FFileIoStoreContainerFile& operator=(FFileIoStoreContainerFile&&) = default;
	FFileIoStoreContainerFile& operator=(const FFileIoStoreContainerFile&) = delete;

	FIoContainerHeader Header;
	TSharedPtr<FIoStoreTocResource> TocResource;
	std::string FilePath;
	FAESKey EncryptionKey;
	std::vector<FFileIoStoreContainerFilePartition> Partitions;
};

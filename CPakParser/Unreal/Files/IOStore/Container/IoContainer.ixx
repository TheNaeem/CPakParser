module;

#include "Core/Defines.h"

export module CPakParser.IOStore.Container;

export import CPakParser.IOStore.ContainerHeader;
import CPakParser.Encryption.AES;
import CPakParser.IOStore.TocResource;
import CPakParser.Core;
import <string>;
import <vector>;

export struct FFileIoStoreContainerFilePartition
{
	FFileIoStoreContainerFilePartition() = default;
	FFileIoStoreContainerFilePartition(FFileIoStoreContainerFilePartition&&) = default;
	FFileIoStoreContainerFilePartition(const FFileIoStoreContainerFilePartition&) = delete;

	FFileIoStoreContainerFilePartition& operator=(FFileIoStoreContainerFilePartition&&) = default;
	FFileIoStoreContainerFilePartition& operator=(const FFileIoStoreContainerFilePartition&) = delete;

	bool OpenContainer(const char* ContainerFilePath);

	FUniqueAr Ar;
	uint64_t FileSize = 0;
	uint32_t ContainerFileIndex = 0;
	std::string FilePath;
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

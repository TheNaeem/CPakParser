module;

#include "Core/Defines.h"

module CPakParser.IOStore.Container;

// Runtime/PakFile/Private/IoDispatcherFileBackend.cpp: FFileIoStoreReader::Initialize opens each partition.
bool FFileIoStoreContainerFilePartition::OpenContainer(std::string Path, const TSharedPtr<IFileProvider>& Provider)
{
	Readers = std::make_unique<FPakReaderCollection>(std::move(Path), Provider);

	auto Reader = Readers->BorrowReader();
	if (!Reader)
		return false;

	FileSize = Reader->TotalSize();
	return Reader->IsValid();
}

// Runtime/PakFile/Private/IoDispatcherFileBackend.cpp: FFileIoStore::ReadBlocks.
bool FFileIoStoreContainerFilePartition::Read(uint64_t Offset, uint64_t Length, uint8_t* OutBuffer)
{
	if (Offset > FileSize || Length > FileSize - Offset)
		return false;

	auto Reader = Readers->BorrowReader();
	if (!Reader)
		return false;

	if (Reader->Tell() != Offset)
		Reader->Seek(Offset);
	Reader->Serialize(OutBuffer, Length);
	return Reader->IsValid();
}

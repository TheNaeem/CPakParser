module;

#include <filesystem>

module CPakParser.IOStore.Container;

import CPakParser.Serialization.FileReader;

bool FFileIoStoreContainerFilePartition::OpenContainer(const char* ContainerFilePath)
{
	auto Reader = std::make_unique<FFileReader>(ContainerFilePath);
	if (!Reader->IsValid())
		return false;
	FileSize = Reader->TotalSize();
	if (!Reader->IsValid())
		return false;
	Ar = std::move(Reader);

	return true;
}

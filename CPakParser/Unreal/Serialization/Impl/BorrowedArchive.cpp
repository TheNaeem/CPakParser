#include "Misc/Multithreading/Lock.h"

import CPakParser.Serialization.BorrowedArchive;
import CPakParser.Files.Provider;
import <memory>;

FBorrowedArchive::FBorrowedArchive(FArchive* InArchive, FPakReaderCollection* InOwner)
	: Archive(InArchive), Owner(InOwner)
{
}

FBorrowedArchive::~FBorrowedArchive()
{
	if (Archive && Owner)
	{
		Owner->ReturnReader(Archive);
		Archive = nullptr;
	}
}

FBorrowedArchive::operator bool() const { return Archive != nullptr; }
bool FBorrowedArchive::operator==(nullptr_t) { return Archive == nullptr; }
bool FBorrowedArchive::operator!=(nullptr_t) { return Archive != nullptr; }
FArchive* FBorrowedArchive::operator->() { return Archive; }
FArchive& FBorrowedArchive::GetArchive() { return *Archive; }

FPakReaderCollection::FPakReaderCollection(std::string InPakFilePath, std::shared_ptr<IFileProvider> InProvider)
	: Provider(std::move(InProvider)), PakFilePath(std::move(InPakFilePath))
{
}

FPakReaderCollection::~FPakReaderCollection()
{
	for (auto Reader : Readers)
		delete Reader;
}

// Runtime/PakFile/Private/PakFile.cpp: FPakFile::GetSharedReader. Only the idle reader list needs locking.
FBorrowedArchive FPakReaderCollection::BorrowReader()
{
	{
		SCOPE_LOCK(CriticalSection);
		if (!Readers.empty())
		{
			auto* PakReader = Readers.back();
			Readers.pop_back();
			return FBorrowedArchive(PakReader, this);
		}
	}

	return FBorrowedArchive(Provider->OpenRead(PakFilePath).release(), this);
}

// Runtime/PakFile/Private/PakFile.cpp: FPakFile::GetSharedReader.
void FPakReaderCollection::ReturnReader(FArchive* SharedReader)
{
	if (!SharedReader->IsValid())
	{
		delete SharedReader;
		return;
	}

	SCOPE_LOCK(CriticalSection);
	Readers.push_back(SharedReader);
}

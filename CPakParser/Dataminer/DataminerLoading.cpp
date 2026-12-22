module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <future>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Core.GlobalContext;
import CPakParser.Core;
import CPakParser.Files.SerializableFile;
import CPakParser.Logging;

bool Dataminer::LoadTypeMappings(std::string UsmapFilePath)
{
	return Context->ObjectArray.LoadMappings(UsmapFilePath);
}

std::future<bool> Dataminer::LoadTypeMappingsAsync(std::string UsmapFilePath)
{
	return std::async(std::launch::async, &Dataminer::LoadTypeMappings, this, UsmapFilePath);
}

void Dataminer::SerializeFileInternal(FGameFilePath& FilePath, TSharedPtr<ISerializableFile> OutFile)
{
	// CPakParser rejects missing files before opening a reader. No Unreal equivalent.
	auto Entry = Context->FilesManager.FindFile(FilePath);
	if (!Entry.IsValid())
		return;
	auto Reader = Entry.CreateReader();

	if (!Reader)
		return;

	OutFile->Serialize(*Reader);
}

UPackagePtr Dataminer::LoadPackage(FGameFilePath Path)
{
	// CPakParser defaults to loading all exports. No Unreal equivalent.
	FExportState State;
	return LoadPackage(std::move(Path), State);
}

UPackagePtr Dataminer::LoadPackage(FFileEntryInfo& Entry)
{
	// CPakParser defaults to loading all exports. No Unreal equivalent.
	FExportState State;
	return LoadPackage(Entry, State);
}

UPackagePtr Dataminer::LoadPackage(FGameFilePath Path, FExportState& State)
{
	// Runtime/Core/Private/IO/PackageId.cpp: FPackageId::FromName.
	if (!Path.IsValid())
		return nullptr;
	if (Path.Directory.starts_with('/'))
		return FIoPackageReader(Context, std::move(Path.Directory) + Path.FileName).Read(State);

	// CPakParser already owns a normalized path. No Unreal equivalent.
	Path.FileName += ".uasset";
	auto Entry = Context->FilesManager.FindFile(Path);

	return LoadPackage(Entry, State);
}

UPackagePtr Dataminer::LoadPackage(FFileEntryInfo& Entry, FExportState& State)
{
	// CPakParser rejects an unowned entry before opening its reader. No Unreal equivalent.
	if (!Entry.IsValid())
		return nullptr;
	auto Reader = Entry.CreateReader();

	if (!Reader)
	{
		LogError("Could not create reader");
		return nullptr;
	}

	// CPakParser passes the source entry to the package reader. No Unreal equivalent.
	return Entry.GetAssociatedFile()->CreatePackage(*Reader, Entry, Context, State);
}

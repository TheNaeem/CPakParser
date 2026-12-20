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
	return Mappings::RegisterTypesFromUsmap(UsmapFilePath, Context->ObjectArray);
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
	FExportState State;
	State.LoadTargetOnly = false;

	return LoadPackage(Path, State);
}

UPackagePtr Dataminer::LoadPackage(FFileEntryInfo& Entry)
{
	FExportState State;
	State.LoadTargetOnly = false;

	return LoadPackage(Entry, State);
}

UPackagePtr Dataminer::LoadPackage(FGameFilePath Path, FExportState& State)
{
	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: load a long package name by ID.
	if (!Path.IsValid())
		return nullptr;
	if (Path.Directory.starts_with('/'))
		return FIoPackageReader(Context, Path.Directory + Path.FileName).Read(State);

	auto AssetPath = Path.WithExtension(".uasset");
	auto Entry = Context->FilesManager.FindFile(AssetPath);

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

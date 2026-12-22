module;

#include "Core/Defines.h"
#include "Misc/Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"
#include <algorithm>
#include <execution>
#include <functional>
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

// CPakParser loads many paths in parallel. No Unreal equivalent.
void Dataminer::LoadInParallel(const std::vector<std::string>& Paths, const std::function<bool(size_t)>& Load)
{
	std::mutex LogCritSection;
	std::for_each(std::execution::par, Paths.begin(), Paths.end(), [&](const std::string& Path)
	{
		try
		{
			if (Load(&Path - Paths.data()))
				return;
			SCOPE_LOCK(LogCritSection);
			LogError("Could not find %s", Path.c_str());
		}
		catch (const std::exception& Error) // An exception leaving a parallel algorithm would terminate the process
		{
			SCOPE_LOCK(LogCritSection);
			LogError("Could not load %s: %s", Path.c_str(), Error.what());
		}
	});
}

// CPakParser loads many packages in parallel. No Unreal equivalent.
std::vector<UPackagePtr> Dataminer::LoadPackages(const std::vector<std::string>& Paths)
{
	std::vector<UPackagePtr> Packages(Paths.size());
	LoadInParallel(Paths, [&](size_t Index)
	{
		Packages[Index] = LoadPackage(FGameFilePath(Paths[Index]));
		return static_cast<bool>(Packages[Index]);
	});
	std::erase_if(Packages, [](const UPackagePtr& Package) { return !Package; });
	return Packages;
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

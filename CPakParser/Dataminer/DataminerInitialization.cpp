module;

#include "Core/Defines.h"
#include "Misc/Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"
#include <filesystem>
#include <future>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Logging;
import CPakParser.Core.GlobalContext;

Dataminer::Dataminer(const char* PaksFolderDir) :
	PaksDirectory(PaksFolderDir),
	Context(std::make_shared<GContext>())
{
}

bool Dataminer::Initialize()
{
	if (bIsInitialized) return true;

	if (!std::filesystem::is_directory(PaksDirectory))
	{
		LogError("Invalid paks directory %s", PaksDirectory.c_str());
		return false;
	}

	auto GlobalUTocPath = std::filesystem::path(PaksDirectory) /= "global.utoc";

	std::future<void> GlobalMountTask;

	if (std::filesystem::exists(GlobalUTocPath))
	{
		GlobalMountTask = std::async(std::launch::async, [this, &GlobalUTocPath]()
			{
				Log("Mounting global.utoc");

				MountToc(GlobalUTocPath.string());
			});
	}

	this->MountAllPakFiles();

	if (GlobalMountTask.valid())
		GlobalMountTask.get();

	return bIsInitialized = true;
}

bool Dataminer::SubmitKey(const char* AesKeyString, const char* GuidString)
{
	if (!AesKeyString)
		return false;
	auto Guid = GuidString ? FGuid(GuidString) : FGuid();
	auto Key = FAESKey(AesKeyString);
	if (!Key.IsValid())
		return false;

	if (Context->EncryptionKeyManager.HasKey(Guid))
	{
		LogWarn("Attempting to register a key with a GUID that has already been registered.");
		return false;
	}

	Context->EncryptionKeyManager.AddKey(Guid, Key);

	if (!bIsInitialized) return true; // if the pak manager hasn't been initialized yet, the key will get cached and used when the dataminer gets initialized

	std::vector<std::string> Paths;
	{
		SCOPE_LOCK(MountCritSection);
		for (const auto& [Path, KeyGuid] : PendingMounts)
			if (KeyGuid == Guid)
				Paths.push_back(Path);
		for (const auto& Path : Paths)
			PendingMounts.erase(Path);
	}

	bool bMounted = false;
	for (const auto& Path : Paths)
		bMounted |= Path.ends_with(".utoc") ? !!MountToc(Path) : MountPak(Path);
	return bMounted;
}

void Dataminer::SetVersionUE5(int Version)
{
	Context->GPackageFileUEVersion = FPackageFileVersion(522, Version);
}

void Dataminer::SetVersionUE4(int Version)
{
	Context->GPackageFileUEVersion = FPackageFileVersion::CreateUE4Version(Version);
}

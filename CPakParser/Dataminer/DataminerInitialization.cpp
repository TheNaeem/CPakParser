module;

#include "Core/Defines.h"
#include "Misc/Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"
#include <algorithm>
#include <functional>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Logging;
import CPakParser.Core.GlobalContext;

// CPakParser reads archives through a file provider. No Unreal equivalent.
Dataminer::Dataminer(const char* PaksFolderDir) :
	Context(std::make_shared<GContext>()), PaksDirectory(PaksFolderDir)
{
	Context->Provider = std::make_shared<FLocalFileProvider>(PaksDirectory);
}

Dataminer::Dataminer(TSharedPtr<IFileProvider> Provider) :
	Context(std::make_shared<GContext>())
{
	Context->Provider = std::move(Provider);
}

Dataminer::Dataminer(std::span<const uint8_t> Manifest, FBuildPatchOptions Options)
	: Dataminer(std::make_shared<FBuildPatchProvider>(Manifest, std::move(Options)))
{
}

// CPakParser startup. No Unreal equivalent.
bool Dataminer::Initialize()
{
	if (bIsInitialized) return true;
	if (!Context->Provider || !Context->Provider->IsValid())
	{
		LogError("Invalid game file provider");
		return false;
	}
	return bIsInitialized = true;
}

bool Dataminer::InitializeAndMount()
{
	if (!Initialize())
		return false;
	MountAllPakFiles();
	return true;
}

// CPakParser reports file names while mounting. No Unreal equivalent.
void Dataminer::SetFileCallback(std::function<void(const std::string&)> Callback)
{
	SCOPE_LOCK(MountCritSection);
	Context->FilesManager.FileCallback = std::move(Callback);
}

bool Dataminer::SubmitKey(const char* AesKeyString, const char* GuidString)
{
	if (!AesKeyString)
		return false;
	FGuid Guid;
	if (GuidString && !FGuid::Parse(GuidString, Guid))
	{
		LogError("Invalid encryption key GUID: %s", GuidString);
		return false;
	}
	auto Key = FAESKey(AesKeyString);
	if (!Key.IsValid())
		return false;

	// CPakParser mounts the archives that were waiting for this key. No Unreal equivalent.
	std::vector<std::string> Paths;
	{
		SCOPE_LOCK(MountCritSection);
		for (const auto& [Path, KeyGuid] : PendingMounts)
			if (KeyGuid == Guid)
				Paths.push_back(Path);

		// Archives still waiting on a registered key mean that key was wrong, so it can be replaced.
		if (Paths.empty() && Context->EncryptionKeyManager.HasKey(Guid))
		{
			LogWarn("Attempting to register a key with a GUID that has already been registered.");
			return false;
		}
		Context->EncryptionKeyManager.AddKey(Guid, Key);
		for (const auto& Path : Paths)
			PendingMounts.erase(Path);
	}
	if (Paths.empty() && bIsInitialized)
		LogWarn("No archive is waiting for this encryption key");
	std::sort(Paths.begin(), Paths.end()); // PendingMounts is unordered, but mount order decides overrides

	return Paths.empty() || MountArchives(std::move(Paths)) != 0;
}

void Dataminer::SetVersionUE5(int Version)
{
	Context->GPackageFileUEVersion = FPackageFileVersion(522, Version);
}

void Dataminer::SetVersionUE4(int Version)
{
	Context->GPackageFileUEVersion = FPackageFileVersion::CreateUE4Version(Version);
}

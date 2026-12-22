module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <filesystem>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Core.GlobalContext;
import CPakParser.Compression.Oodle;
import CPakParser.Logging;
import CPakParser.IOStore.OnDemand;
// getters and setters

static const std::string BaseMountPoint("../../../");

// CPakParser snapshots on-demand options when it mounts the first manifest. No Unreal equivalent for the parser API.
struct FOnDemandOptions
{
	std::filesystem::path CacheOverride;
	std::string HostOverride;
	bool bCaching = true;
};
static std::mutex OnDemandOptionsLock;
static FOnDemandOptions OnDemandOptions;

void Dataminer::Options::WithIoCacheLocation(const char* Directory)
{
	std::lock_guard Lock(OnDemandOptionsLock);
	OnDemandOptions.CacheOverride = Directory ? std::filesystem::path(Directory) : std::filesystem::path{};
}

void Dataminer::Options::WithIoCaching(bool bEnableCaching)
{
	std::lock_guard Lock(OnDemandOptionsLock);
	OnDemandOptions.bCaching = bEnableCaching;
}

void Dataminer::Options::WithOnDemandHost(const char* BaseUrl)
{
	std::lock_guard Lock(OnDemandOptionsLock);
	OnDemandOptions.HostOverride = BaseUrl ? BaseUrl : "";
}

// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: initialize the install cache and dispatcher.
void Dataminer::InitializeOnDemand()
{
	FOnDemandOptions Settings;
	{
		std::lock_guard Lock(OnDemandOptionsLock);
		Settings = OnDemandOptions;
	}
	Context->OnDemandStore = std::make_shared<FOnDemandIoStore>(Context->Provider, Settings.bCaching, Settings.CacheOverride, std::move(Settings.HostOverride));
}

void Dataminer::Options::WithLogging(bool bEnableLogging)
{
	LOGGING_ENABLED = bEnableLogging;
}

void Dataminer::Options::WithOodleDecompressor(const char* OodleDllPath)
{
	Oodle::LoadDLL(OodleDllPath);
}

std::vector<TSharedPtr<IDiskFile>> Dataminer::GetMountedFiles()
{
	std::lock_guard Lock(MountCritSection);
	return MountedFiles;
}

TMap<FGuid, std::string> Dataminer::GetUnmountedPaks()
{
	std::lock_guard Lock(MountCritSection);
	TMap<FGuid, std::string> Paks;
	for (const auto& [Path, Guid] : PendingMounts)
		Paks.try_emplace(Guid, Path);
	return Paks;
}

FDirectoryIndex Dataminer::Files()
{
	return Context->FilesManager.GetFiles();
}

TMap<std::string, UObjectPtr> Dataminer::GetObjectArray()
{
	return Context->ObjectArray.GetObjects();
}

FPakDirectory Dataminer::GetDirectory(std::string InDirectory)
{
	return Context->FilesManager.GetDirectory(InDirectory);
}

std::optional<FPakDirectory> Dataminer::TryGetDirectory(std::string InDirectory)
{
	if (!InDirectory.starts_with(BaseMountPoint))
		InDirectory = BaseMountPoint + InDirectory;

	return Context->FilesManager.TryGetDirectory(InDirectory);
}

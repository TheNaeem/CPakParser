module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Core.GlobalContext;
import CPakParser.Compression.Oodle;
import CPakParser.Logging;
// getters and setters

static const std::string BaseMountPoint("../../../");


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
	return Context->ObjectArray;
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

module;

#include "Core/Defines.h"
#include "Misc/Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"
#include <algorithm>
#include <execution>
#include <filesystem>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Logging;
import CPakParser.Core.GlobalContext;
import CPakParser.IOStore.TocResource;
import CPakParser.Core;
import CPakParser.Paks.PakFile;
import CPakParser.IOStore.OnDemand;

void Dataminer::DeferMount(const std::string& Path, const FGuid& Guid)
{
	SCOPE_LOCK(MountCritSection);
	PendingMounts.insert_or_assign(Path, Guid);
	LogWarn("Deferring mount until a working encryption key is registered: %s", Path.c_str());
}

// Runtime/PakFile/Private/IPlatformFilePak.cpp: FPakPlatformFile::Mount.
TSharedPtr<IDiskFile> Dataminer::OpenPak(const std::string& InPakFilePath)
{
	Log("Opening PAK file %s", InPakFilePath.c_str());

	auto Pak = std::make_shared<FPakFile>(InPakFilePath, Context);
	if (!Pak->Initialize(false))
	{
		LogError("Could not read PAK footer: %s", InPakFilePath.c_str());
		return nullptr;
	}

	const auto& Info = Pak->GetInfo();
	if ((Info.bEncryptedIndex || Info.EncryptionKeyGuid.IsValid()) && !Context->EncryptionKeyManager.HasKey(Info.EncryptionKeyGuid))
	{
		DeferMount(InPakFilePath, Info.EncryptionKeyGuid);
		return nullptr;
	}

	if (!Pak->LoadIndex())
	{
		LogError("Could not read PAK index: %s", InPakFilePath.c_str());
		if (Info.bEncryptedIndex)
			DeferMount(InPakFilePath, Info.EncryptionKeyGuid); // The key may be wrong
		return nullptr;
	}
	return Pak;
}

// Runtime/PakFile/Private/IoDispatcherFileBackend.cpp: FFileIoStore::Mount.
TSharedPtr<IDiskFile> Dataminer::OpenToc(const std::string& InTocPath)
{
	Log("Opening TOC %s", InTocPath.c_str());

	auto TocArchive = Context->Provider->OpenRead(InTocPath);
	auto Resource = std::make_shared<FIoStoreTocResource>(InTocPath);
	if (!TocArchive || !Resource->ReadHeader(*TocArchive))
	{
		LogError("Could not read TOC header: %s", InTocPath.c_str());
		return nullptr;
	}

	FAESKey Key;
	if (Resource->Header.IsEncrypted()
		&& (!Context->EncryptionKeyManager.GetKey(Resource->Header.EncryptionKeyGuid, Key) || !Key.IsValid()))
	{
		DeferMount(InTocPath, Resource->Header.EncryptionKeyGuid);
		return nullptr;
	}

	Resource->ReadTables(*TocArchive, EIoStoreTocReadOptions::ReadDirectoryIndex);
	if (!Resource->bIsValid)
	{
		LogError("Could not read TOC tables: %s", InTocPath.c_str());
		return nullptr;
	}

	// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::DecryptSections
	if (!Resource->EncryptedChunkIds.empty())
	{
		auto ChunkIdBytes = std::move(Resource->EncryptedChunkIds);
		if (!Key.DecryptData(ChunkIdBytes.data(), ChunkIdBytes.size(), Resource->Header.EncryptionMethod, &*Resource->TocRuntimeIV))
		{
			LogError("Could not decrypt IoStore TOC chunk IDs: %s", InTocPath.c_str());
			return nullptr;
		}
		Resource->ChunkIds.resize(Resource->Header.TocEntryCount);
		memcpyfst(Resource->ChunkIds.data(), ChunkIdBytes.data(), Resource->ChunkIds.size() * sizeof(FIoChunkId));
	}

	auto Toc = std::make_shared<FIoStoreToc>(Resource);
	Toc->SetKey(Key);
	auto Reader = std::make_shared<FIoStoreReader>(Toc);
	const bool bGlobal = std::filesystem::path(InTocPath).filename() == "global.utoc";
	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: the global container holds the script objects.
	if (!Reader->Initialize(Context->Provider, Key, bGlobal) || (bGlobal && !Context->GlobalToc.Serialize(Reader)))
	{
		LogError("Could not open TOC containers: %s", InTocPath.c_str());
		if (Resource->Header.IsEncrypted())
			DeferMount(InTocPath, Resource->Header.EncryptionKeyGuid); // The key may be wrong
		return nullptr;
	}
	Toc->SetReader(Reader);
	return Toc;
}

// CPakParser skips archives that are already mounted. No Unreal equivalent.
bool Dataminer::IsArchiveMounted(const std::string& Path)
{
	SCOPE_LOCK(MountCritSection);
	return std::any_of(MountedFiles.begin(), MountedFiles.end(), [&](const auto& File) { return File->GetDiskPath() == Path; });
}

// CPakParser opens archives in parallel, then adds their entries in order since later mounts override earlier ones. No Unreal equivalent.
size_t Dataminer::MountArchives(std::vector<std::string> Paths)
{
	std::stable_partition(Paths.begin(), Paths.end(), [](const std::string& Path) { return Path.ends_with(".pak"); });

	std::vector<TSharedPtr<IDiskFile>> Archives(Paths.size());
	std::transform(std::execution::par, Paths.begin(), Paths.end(), Archives.begin(), [this](const std::string& Path) -> TSharedPtr<IDiskFile>
	{
		try
		{
			return Path.ends_with(".pak") ? OpenPak(Path) : OpenToc(Path);
		}
		catch (const std::exception& Error) // An exception leaving a parallel algorithm would terminate the process
		{
			LogError("Could not open %s: %s", Path.c_str(), Error.what());
			return nullptr;
		}
	});

	SCOPE_LOCK(MountCritSection);
	size_t Mounted = 0;
	for (auto& Archive : Archives)
	{
		if (!Archive)
			continue;
		if (!Archive->MountDirectoryIndex(Context->FilesManager))
		{
			LogError("Could not read directory index: %s", Archive->GetDiskPath().c_str());
			continue;
		}
		Log("Successfully mounted %s", Archive->GetDiskPath().c_str());
		MountedFiles.push_back(std::move(Archive));
		++Mounted;
	}
	return Mounted;
}

// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: mount an on-demand TOC, creating the store on first use.
bool Dataminer::MountOnDemandToc(const std::string& Path)
{
	if (!Context->OnDemandStore)
		InitializeOnDemand();
	if (!Context->OnDemandStore->Mount(Path))
	{
		LogWarn("Could not mount on-demand TOC %s", Path.c_str());
		return false;
	}
	Log("Successfully mounted on-demand TOC %s", Path.c_str());
	return true;
}

// CPakParser selective mounting API. No Unreal equivalent.
bool Dataminer::MountFile(const std::string& Path)
{
	if (!bIsInitialized)
		return false;

	const auto FullPath = Context->Provider->ResolvePath(Path);
	if (FullPath.ends_with(".uondemandtoc"))
		return MountOnDemandToc(FullPath);
	if (!FullPath.ends_with(".pak") && !FullPath.ends_with(".utoc"))
		return false;
	return IsArchiveMounted(FullPath) || MountArchives({ FullPath }) != 0;
}

// Runtime/PakFile/Private/IPlatformFilePak.cpp: FPakPlatformFile::MountAllPakFiles.
void Dataminer::MountAllPakFiles()
{
	if (!bIsInitialized)
		return;

	std::vector<std::string> Archives;
	std::vector<std::string> OnDemandTocs;
	for (auto& Path : Context->Provider->GetFiles())
	{
		if (Path.ends_with(".uondemandtoc"))
			OnDemandTocs.push_back(std::move(Path));
		else if ((Path.ends_with(".pak") || Path.ends_with(".utoc")) && !IsArchiveMounted(Path))
			Archives.push_back(std::move(Path));
	}

	MountArchives(std::move(Archives));
	for (const auto& Path : OnDemandTocs)
		MountOnDemandToc(Path);
	Log("Finished mounting available archives");
}

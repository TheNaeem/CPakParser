#include "Core/Defines.h"
#include "Misc/Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"
#include <filesystem>

import CPakParser.Logging;
import CPakParser.Dataminer;
import CPakParser.Core.GlobalContext;
import CPakParser.IOStore.Reader;
import CPakParser.IOStore.Toc;
import CPakParser.IOStore.TocResource;
import CPakParser.IOStore.GlobalTocData;
import CPakParser.Core;
import CPakParser.Paks.PakFile;

void Dataminer::OnPakMounted(TSharedPtr<FPakFile> Pak)
{
	SCOPE_LOCK(MountCritSection);

	Pak->SetIsMounted(true);

	Log("Successfully mounted PAK file %s", Pak->GetDiskPath().c_str());

	MountedFiles.push_back(Pak);
}

void Dataminer::DeferMount(const std::string& Path, const FGuid& Guid)
{
	SCOPE_LOCK(MountCritSection);
	PendingMounts.insert_or_assign(Path, Guid);
	LogWarn("Deferring mount until the encryption key is registered: %s", Path.c_str());
}

bool Dataminer::MountPak(std::string InPakFilePath, bool bLoadIndex)
{
	Log("Mounting PAK file %s", InPakFilePath.c_str());

	auto Pak = std::make_shared<FPakFile>(InPakFilePath, Context);
	if (!Pak->Initialize(false))
	{
		LogError("Could not read PAK footer: %s", InPakFilePath.c_str());
		return false;
	}

	const auto& Info = Pak->GetInfo();
	if ((Info.bEncryptedIndex || Info.EncryptionKeyGuid.IsValid()) && !Context->EncryptionKeyManager.HasKey(Info.EncryptionKeyGuid))
	{
		DeferMount(InPakFilePath, Info.EncryptionKeyGuid);
		return false;
	}

	if (bLoadIndex && !Pak->LoadIndex())
	{
		LogError("Could not read PAK index: %s", InPakFilePath.c_str());
		return false;
	}

	OnPakMounted(Pak);
	return true;
}

TSharedPtr<FIoStoreReader> Dataminer::MountToc(std::string InTocPath)
{
	Log("Mounting TOC %s", InTocPath.c_str());

	auto Resource = std::make_shared<FIoStoreTocResource>(InTocPath, EIoStoreTocReadOptions::ReadDirectoryIndex);
	if (!Resource->bIsValid)
		return nullptr;

	FAESKey Key;
	if (Resource->Header.IsEncrypted()
		&& (!Context->EncryptionKeyManager.GetKey(Resource->Header.EncryptionKeyGuid, Key) || !Key.IsValid()))
	{
		DeferMount(InTocPath, Resource->Header.EncryptionKeyGuid);
		return nullptr;
	}

	auto Toc = std::make_shared<FIoStoreToc>(Resource);
	Toc->SetKey(Key);
	auto Reader = std::make_shared<FIoStoreReader>(Toc);
	const bool bGlobal = std::filesystem::path(InTocPath).filename() == "global.utoc";
	if (!Reader->Initialize(Key, bGlobal))
	{
		LogError("Could not mount TOC %s", InTocPath.c_str());
		return nullptr;
	}
	if (bGlobal)
		Context->GlobalToc.Serialize(Reader);
	Toc->SetReader(Reader);
	Reader->MountDirectoryIndex(Context->FilesManager);
	{
		SCOPE_LOCK(MountCritSection);
		MountedFiles.push_back(Toc);
	}
	Log("Successfully mounted TOC %s", InTocPath.c_str());
	return Reader;
}

void Dataminer::MountAllPakFiles()
{
	std::vector<std::filesystem::path> PakFiles;
	std::vector<std::filesystem::path> TocFiles;
	for (auto& File : std::filesystem::directory_iterator(PaksDirectory))
	{
		if (File.path().extension() == ".pak")
			PakFiles.push_back(File.path());
		else if (File.path().extension() == ".utoc" && File.path().filename() != "global.utoc")
			TocFiles.push_back(File.path());
	}

	flat_hash_set<std::filesystem::path> MountedNames;
	for (const auto& File : GetMountedFiles())
		MountedNames.insert(File->GetDiskPath());

	// TODO: asynchronous mounting

	for (const auto& PakPath : PakFiles)
		if (!MountedNames.contains(PakPath))
			MountPak(PakPath.string());
	for (const auto& TocPath : TocFiles)
		if (!MountedNames.contains(TocPath))
			MountToc(TocPath.string());

	Log("Finished mounting available archives");
}

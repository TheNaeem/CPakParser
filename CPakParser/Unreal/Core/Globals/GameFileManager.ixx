module;

#include "../Defines.h"
#include "GameFileManagerConfig.h"
#include "parallel_hashmap/phmap.h"
#include <functional>

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:GameFileManager;

import :FileEntry;
import CPakParser.Core;
import CPakParser.Files.GameFilePath;
import CPakParser.Map;
import <optional>;
import <string>;
import <vector>;
// Runtime/Core/Private/IO/IoDispatcher.cpp: mounted chunk backends.
import :ForwardDeclarations;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.OffsetAndLength;
import <shared_mutex>;

#if HASH_DIRECTORY_INDEX

export typedef std::vector<std::pair<std::string, FFileEntryInfo>> FGameFileCollection;
export typedef TMap<uint32_t, FFileEntryInfo> FPakDirectory;
export typedef parallel_flat_hash_map<uint32_t, FPakDirectory> FDirectoryIndex;

#else

export typedef std::vector<std::pair<std::string, FFileEntryInfo>> FGameFileCollection;
export typedef TMap<std::string, FFileEntryInfo> FPakDirectory;
export typedef parallel_flat_hash_map<std::string, FPakDirectory> FDirectoryIndex;

#endif

export class FGameFileManager // TODO: FDirectoryIterator, FGameFileViewer
{
public:

	void Reserve(size_t Count);

	FFileEntryInfo FindFile(std::string& Directory, std::string& FileName);
	FFileEntryInfo FindFile(FGameFilePath& Path);
	FPakDirectory GetDirectory(std::string& Directory);
	FGameFileCollection GetFilesByExtension(std::string Ext);
	FDirectoryIndex GetFiles();
	bool DirectoryExists(std::string& Dir);
	std::optional<FPakDirectory> TryGetDirectory(std::string& Dir);

	// Runtime/Core/Private/IO/IoDispatcher.cpp: mounted chunk backends.
	void RegisterIoStoreReader(const TSharedPtr<FIoStoreReader>& Reader);
	// Runtime/Core/Private/IO/IoDispatcher.cpp: search the other backends after checking the source container.
	TSharedPtr<FIoStoreReader> FindIoStoreChunk(FIoChunkId& Chunk, FIoOffsetAndLength& Range, const FIoStoreReader* Skip = nullptr);

	void SerializePakIndexes(FArchive& Ar, std::string& MountPoint, TSharedPtr<IDiskFile> AssociatedPak);

	// CPakParser mounting. No Unreal equivalent.
	// Archives add a directory's files through one lookup, because hashing the path again for each file dominates mounting.
	FPakDirectory& AddDirectory(std::string& Directory);
	static void AddFile(FPakDirectory& Directory, std::string& FileName, FFileEntryInfo EntryInfo);
	// CPakParser passes on each full path while mounting, since the library only keeps hashes. No Unreal equivalent.
	void ReportFile(const std::string& Directory, const std::string& FileName) const
	{
		if (FileCallback)
			FileCallback(Directory + FileName);
	}

	std::function<void(const std::string&)> FileCallback;

private:

	FDirectoryIndex FileLibrary;
	// Runtime/Core/Private/IO/IoDispatcher.cpp: mounted chunk backends.
	std::shared_mutex IoStoreReadersLock; // Lookups share it, mounting takes it exclusively
	std::vector<TWeakPtr<FIoStoreReader>> IoStoreReaders;
};

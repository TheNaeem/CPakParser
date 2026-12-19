module;

#include "../Defines.h"
#include "GameFileManagerConfig.h"
#include "parallel_hashmap/phmap.h"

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
import <mutex>;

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

#if HASH_DIRECTORY_INDEX
	void AddFile(std::string& FileDir, std::string& FileName, FFileEntryInfo EntryInfo);
#else
	__forceinline void AddFile(std::string& FileDir, std::string& FileName, FFileEntryInfo EntryInfo)
	{
		if (!FileLibrary.contains(FileDir))
		{
			FileLibrary.insert_or_assign(FileDir, FPakDirectory());
		}

		FileLibrary[FileDir].insert_or_assign(FileName, EntryInfo);
	}
#endif

private:

	FDirectoryIndex FileLibrary;
	// Runtime/Core/Private/IO/IoDispatcher.cpp: mounted chunk backends.
	std::mutex IoStoreReadersLock;
	std::vector<TWeakPtr<FIoStoreReader>> IoStoreReaders;
};

module;

#include "Core/Defines.h"

export module CPakParser.Paks.PakFile;

// CPakParser module ownership. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
import CPakParser.Files.ExportState;
import CPakParser.Paks.PakEntryLocation;
import CPakParser.Paks.PakInfo;
import CPakParser.Serialization.BorrowedArchive;
import CPakParser.Paks.PakEntry;
import CPakParser.Hashing.ShaHash;
import CPakParser.Encryption.AES;

import <vector>;
import <mutex>;

export class FPakFile final : public std::enable_shared_from_this<FPakFile>, public IDiskFile
{
public:

	FPakFile(std::string FilePath, TSharedPtr<class GContext> Context);

	enum class ECacheType : uint8_t
	{
		Shared,
		Individual,
	};

	bool Initialize(bool bLoadIndex);
	bool LoadIndex();

private:

	bool LoadIndex(FArchive& Reader);
	bool LoadIndexInternal(FArchive& Reader);
	bool ReadIndex(FArchive& Reader, int64_t Offset, int64_t Size, const FIoEncryptionIV& IV, const FSHAHash& Hash, std::vector<uint8_t>& Data);
	bool LoadFlatDirectoryIndex(std::vector<uint8_t>& Data, FGameFileManager& GameFiles);
	FPakEntry CreateEntry(FPakEntryLocation& Location);

	std::string PakFilePath; // TODO: what do i need?
	std::mutex CriticalSection;
	FPakInfo Info;
	std::string MountPoint;
	std::vector<FPakEntry> Files;
	std::vector<uint8_t> EncodedPakEntries;
	std::vector<uint8_t> DirectoryIndexData; // Until MountDirectoryIndex
	uint64_t PathHashSeed;
	int32_t NumEntries;
	int64_t CachedTotalSize;
	bool bIsValid;
	bool bHasPathHashIndex;
	bool bHasFullDirectoryIndex;
	ECacheType CacheType;
	int32_t	CacheIndex;
	bool UnderlyingCacheTrimDisabled;
	bool bIsMounted = false;
	TSharedPtr<class GContext> Context;
	FPakReaderCollection Readers;

public:

	__forceinline FPakInfo& GetInfo()
	{
		return Info;
	}

	__forceinline std::string GetDiskPath() override
	{
		return PakFilePath;
	}

	__forceinline bool IsMounted()
	{
		return bIsMounted;
	}

	__forceinline FBorrowedArchive GetSharedReader()
	{
		return Readers.BorrowReader();
	}

	// CPakParser package interface. No Unreal equivalent.
	UPackagePtr CreatePackage(FArchive& Ar, FFileEntryInfo& Entry, TSharedPtr<GContext> Context, FExportState& ExportState) override
	{
		return nullptr; // TODO:
	}

	std::vector<uint8_t> ReadEntry(struct FFileEntryInfo& Entry) override;
	bool MountDirectoryIndex(FGameFileManager& GameFiles) override;
};

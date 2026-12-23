#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <Windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

import CPakParser.Core.GlobalContext;
import CPakParser.Map;
import CPakParser.Encryption.AES;
import CPakParser.Misc.FGuid;
import CPakParser.Paks.PakEntry;
import CPakParser.Paks.PakFile;
import CPakParser.Paks.PakEntryLocation;
import CPakParser.Paks.PakInfo;
import CPakParser.Paks.PakReader;
import CPakParser.Hashing.ShaHash;
import CPakParser.Serialization.FileReader;
import CPakParser.Serialization.MemoryReader;
import CPakParser.Logging;

typedef TMap<uint64_t, FPakEntryLocation> FPathHashIndex;

//TODO: right now im just directly porting engine code, but once I have everything laid out, I should refactor it to be more practical for my usage of it

static void DecodePakEntry(const uint8_t* SourcePtr, FPakEntry& OutEntry, FPakInfo& InInfo)
{
	auto Val = *(uint32_t*)SourcePtr;
	SourcePtr += sizeof(uint32_t);

	uint32_t CompressionBlockSize = 0;
	if ((Val & 0x3f) == 0x3f)
	{
		CompressionBlockSize = *(uint32_t*)SourcePtr;
		SourcePtr += sizeof(uint32_t);
	}
	else
	{
		CompressionBlockSize = ((Val & 0x3f) << 11);
	}

	OutEntry.CompressionMethodIndex = (Val >> 23) & 0x3f;

	bool bIsOffset32BitSafe = (Val & (1 << 31)) != 0;
	if (bIsOffset32BitSafe)
	{
		OutEntry.Offset = *(uint32_t*)SourcePtr;
		SourcePtr += sizeof(uint32_t);
	}
	else
	{
		memcpyfst(&OutEntry.Offset, SourcePtr, sizeof(int64_t));
		SourcePtr += sizeof(int64_t);
	}

	bool bIsUncompressedSize32BitSafe = (Val & (1 << 30)) != 0;
	if (bIsUncompressedSize32BitSafe)
	{
		OutEntry.UncompressedSize = *(uint32_t*)SourcePtr;
		SourcePtr += sizeof(uint32_t);
	}
	else
	{
		memcpyfst(&OutEntry.UncompressedSize, SourcePtr, sizeof(int64_t));
		SourcePtr += sizeof(int64_t);
	}

	OutEntry.SetEncrypted((Val & (1 << 22)) != 0);
	if (OutEntry.IsEncrypted() && InInfo.EncryptionMethod == EIoEncryptionMethod::AES_CTR)
	{
		memcpyfst(OutEntry.EncryptionIV.Bytes, SourcePtr, sizeof(OutEntry.EncryptionIV.Bytes));
		SourcePtr += sizeof(OutEntry.EncryptionIV.Bytes);
	}

	if (OutEntry.CompressionMethodIndex != 0)
	{
		bool bIsSize32BitSafe = (Val & (1 << 29)) != 0;
		if (bIsSize32BitSafe)
		{
			OutEntry.Size = *(uint32_t*)SourcePtr;
			SourcePtr += sizeof(uint32_t);
		}
		else
		{
			memcpyfst(&OutEntry.Size, SourcePtr, sizeof(int64_t));
			SourcePtr += sizeof(int64_t);
		}
	}
	else
	{
		OutEntry.Size = OutEntry.UncompressedSize;
	}

	uint32_t CompressionBlocksCount = (Val >> 6) & 0xffff;
	OutEntry.CompressionBlocks.resize(CompressionBlocksCount);

	OutEntry.CompressionBlockSize = 0;
	if (CompressionBlocksCount > 0)
	{
		OutEntry.CompressionBlockSize = CompressionBlockSize;

		if (CompressionBlocksCount == 1)
		{
			OutEntry.CompressionBlockSize = OutEntry.UncompressedSize;
		}
	}

	OutEntry.SetDeleteRecord(false);

	int64_t BaseOffset = InInfo.HasRelativeCompressedChunkOffsets() ? 0 : OutEntry.Offset;

	if (OutEntry.CompressionBlocks.size() == 1 && !OutEntry.IsEncrypted())
	{
		FPakCompressedBlock& CompressedBlock = OutEntry.CompressionBlocks[0];
		CompressedBlock.CompressedStart = BaseOffset + OutEntry.GetSerializedSize(InInfo.Version);
		CompressedBlock.CompressedEnd = CompressedBlock.CompressedStart + OutEntry.Size;
	}
	else if (OutEntry.CompressionBlocks.size() > 0)
	{
		auto CompressionBlockSizePtr = (uint32_t*)SourcePtr;

		uint64_t CompressedBlockAlignment = OutEntry.IsEncrypted() ? FAESKey::AESBlockSize : 1;

		int64_t CompressedBlockOffset = BaseOffset + OutEntry.GetSerializedSize(InInfo.Version);
		for (int CompressionBlockIndex = 0; CompressionBlockIndex < OutEntry.CompressionBlocks.size(); ++CompressionBlockIndex)
		{
			FPakCompressedBlock& CompressedBlock = OutEntry.CompressionBlocks[CompressionBlockIndex];
			CompressedBlock.CompressedStart = CompressedBlockOffset;
			CompressedBlock.CompressedEnd = CompressedBlockOffset + *CompressionBlockSizePtr++;
			CompressedBlockOffset += Align(CompressedBlock.CompressedEnd - CompressedBlock.CompressedStart, CompressedBlockAlignment);
		}
	}
}

FPakEntry FPakFile::CreateEntry(FPakEntryLocation& Location)
{
	if (Location.IsInvalid())
		return FPakEntry();

	auto EncodedOffset = Location.GetAsOffsetIntoEncoded();

	if (EncodedOffset >= 0)
	{
		if (EncodedOffset >= EncodedPakEntries.size())
			return FPakEntry();
		FPakEntry Ret;
		DecodePakEntry(EncodedPakEntries.data() + EncodedOffset, Ret, Info);
		return Ret;
	}

	auto ListIdx = Location.GetAsListIndex();
	return ListIdx >= 0 && ListIdx < Files.size() ? Files[ListIdx] : FPakEntry();
}

int32_t GetPakchunkIndexFromPakFile(std::string InFilename)
{
	const std::string ChunkIdentifier = "pakchunk";
	int32_t Ret = INDEX_NONE;

	int NumIdx = ChunkIdentifier.length();

	if (!InFilename.starts_with(ChunkIdentifier) && !isdigit(InFilename[NumIdx]))
		return Ret;

	return atoi(&ChunkIdentifier.c_str()[NumIdx]);
}

std::vector<uint8_t> FPakFile::ReadEntry(FFileEntryInfo& EntryInfo)
{
	auto& PakEntryLoc = *static_cast<FPakEntryLocation*>(&EntryInfo);
	auto Entry = CreateEntry(PakEntryLoc);
	if (Entry.Offset < 0 || Entry.Size < 0)
		return {};

	FUniqueAr PakReader = nullptr;

	if (Entry.IsEncrypted())
	{
		PakReader = std::make_unique<FPakReader<FPakSimpleEncryption>>(shared_from_this(), std::move(Entry), Context->EncryptionKeyManager);
	}
	else PakReader = std::make_unique<FPakReader<>>(shared_from_this(), std::move(Entry), Context->EncryptionKeyManager);

	auto Size = PakReader->TotalSize();

	std::vector<uint8_t> Buffer(Size);
	PakReader->Serialize(Buffer.data(), Size);
	if (!PakReader->IsValid()) return {};

	return Buffer;
}

bool FPakFile::ReadIndex(FArchive& Reader, int64_t Offset, int64_t Size, const FIoEncryptionIV& IV, const FSHAHash& Hash, std::vector<uint8_t>& Data)
{
	if (Offset < 0 || Size <= 0 || Size > MAX_int32 || Offset > CachedTotalSize - Size)
		return false;

	Reader.Seek(Offset);
	Data.resize(Size);
	Reader.Serialize(Data.data(), Size);
	if (!Reader.IsValid() || Reader.Tell() != Offset + Size)
		return false;

	if (Info.bEncryptedIndex)
	{
		FAESKey Key;
		if (!Context->EncryptionKeyManager.GetKey(Info.EncryptionKeyGuid, Key)
			|| !Key.DecryptData(Data.data(), Data.size(), Info.EncryptionMethod, &IV))
			return false;
	}

	FSHAHash Actual;
	return BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, Data.data(), ULONG(Data.size()), Actual.Hash, sizeof(Actual.Hash)) == 0 && Hash == Actual;
}

bool FPakFile::LoadIndexInternal(FArchive& Reader)
{
	bHasPathHashIndex = false;
	bHasFullDirectoryIndex = false;

	std::vector<uint8_t> PrimaryIndexData;
	if (!ReadIndex(Reader, Info.IndexOffset, Info.IndexSize, Info.IndexIV, Info.IndexHash, PrimaryIndexData))
		return false;

	FMemoryReader Ar(PrimaryIndexData);
	if (!Ar.ReadString(MountPoint) || !Ar.CanRead(sizeof(NumEntries) + sizeof(PathHashSeed)))
		return false;
	if (!MountPoint.empty() && MountPoint.back() != '/')
		MountPoint += "/";
	Ar << NumEntries << PathHashSeed;
	if (NumEntries < 0)
		return false;

	struct FSecondaryIndex
	{
		int64_t Offset = INDEX_NONE;
		int64_t Size = 0;
		FSHAHash Hash;
	};
	auto ReadSecondaryLocation = [&Ar](FSecondaryIndex& Index)
	{
		bool bPresent = false;
		if (!Ar.CanRead(sizeof(uint32_t)))
			return false;
		Ar << bPresent;
		if (!bPresent)
			return true;
		if (!Ar.CanRead(sizeof(Index.Offset) + sizeof(Index.Size) + sizeof(Index.Hash)))
			return false;
		Ar << Index.Offset << Index.Size << Index.Hash;
		return true;
	};

	FSecondaryIndex PathIndex, FullIndex;
	if (!ReadSecondaryLocation(PathIndex) || !ReadSecondaryLocation(FullIndex)
		|| !Ar.ReadBulkArray(EncodedPakEntries) || !Ar.CanRead(sizeof(int32_t)))
		return false;

	int32_t FilesNum = 0;
	Ar << FilesNum;
	if (FilesNum < 0 || !Ar.CanRead(int64_t(FilesNum) * FPakEntry().GetSerializedSize(Info.Version)))
		return false;
	Files.resize(FilesNum);
	for (auto& Entry : Files)
		Entry.Serialize(Ar, Info.Version);
	if (Info.EncryptionMethod == EIoEncryptionMethod::AES_CTR)
	{
		if (!Ar.CanRead(int64_t(FilesNum) * sizeof(FIoEncryptionIV)))
			return false;
		for (auto& Entry : Files)
			Ar.Serialize(Entry.EncryptionIV.Bytes, sizeof(Entry.EncryptionIV.Bytes));
	}

	// CPakParser keeps the decrypted directory bytes until the pak's turn to mount. No Unreal equivalent.
	if (FullIndex.Offset != INDEX_NONE)
		return bHasFullDirectoryIndex = ReadIndex(Reader, FullIndex.Offset, FullIndex.Size, Info.FullDirectoryIndexIV, FullIndex.Hash, DirectoryIndexData);
	if (PathIndex.Offset != INDEX_NONE)
		return bHasPathHashIndex = ReadIndex(Reader, PathIndex.Offset, PathIndex.Size, Info.PathHashIndexIV, PathIndex.Hash, DirectoryIndexData);
	return NumEntries == 0;
}

// Runtime/PakFile/Private/PakFile.cpp: FPakFile::LoadIndexInternal.
bool FPakFile::MountDirectoryIndex(FGameFileManager& GameFiles)
{
	auto Data = std::move(DirectoryIndexData);
	if (bHasFullDirectoryIndex && Info.Version >= FPakInfo::PakFile_Version_SortedDirectoryIndex)
		return bIsMounted = LoadFlatDirectoryIndex(Data, GameFiles);

	FMemoryReader Ar(Data);
	if (bHasPathHashIndex)
	{
		int32_t HashCount = 0;
		if (!Ar.CanRead(sizeof(HashCount)))
			return false;
		Ar << HashCount;
		const auto HashBytes = int64_t(HashCount) * (sizeof(uint64_t) + sizeof(int32_t));
		if (HashCount < 0 || !Ar.CanRead(HashBytes + sizeof(int32_t)))
			return false;
		Ar.SeekCur(HashBytes);
	}
	if (bHasFullDirectoryIndex || bHasPathHashIndex)
		GameFiles.SerializePakIndexes(Ar, MountPoint, shared_from_this());
	return bIsMounted = true;
}

// Runtime/PakFile/Private/PakFile.cpp: FPakFlatDirectoryIndex.
bool FPakFile::LoadFlatDirectoryIndex(std::vector<uint8_t>& Data, FGameFileManager& GameFiles)
{
	FMemoryReader Ar(Data);
	int32_t Magic = 0, NumDirs = 0, NumFiles = 0, Restart = 0, DirBytes = 0, FileBytes = 0, NumHashes = 0;
	// Runtime/PakFile/Private/PakFile.cpp: FPakFlatDirectoryIndex::Construct aligns the hash table to 8 bytes.
	if (!Ar.CanRead(8 * sizeof(int32_t)))
		return false;
	Ar << Magic << NumDirs << NumFiles << Restart << DirBytes << FileBytes << NumHashes;
	Ar.SeekCur<int32_t>();
	if (Magic != 0x50464451 || NumDirs < 0 || NumFiles < 0 || Restart <= 0 || DirBytes < 0 || FileBytes < 0 || NumHashes < 0)
		return false;

	const auto NumAnchors = (int64_t(NumDirs) + Restart - 1) / Restart;
	const auto HashAndAnchorBytes = int64_t(NumHashes) * (sizeof(uint64_t) + sizeof(int32_t)) + (NumAnchors + 1) * sizeof(int32_t);
	const auto TableBytes = HashAndAnchorBytes + (int64_t(NumDirs) + 2 * int64_t(NumFiles) + 2) * sizeof(int32_t);
	if (!Ar.CanRead(TableBytes + DirBytes + FileBytes))
		return false;
	Ar.SeekCur(HashAndAnchorBytes);
	auto DirFileStarts = reinterpret_cast<const int32_t*>(Ar.GetBufferCur());
	auto FileNameOffsets = DirFileStarts + NumDirs + 1;
	auto Locations = FileNameOffsets + NumFiles + 1;
	auto DirNames = reinterpret_cast<const uint8_t*>(Locations + NumFiles);
	auto FileNames = reinterpret_cast<const char*>(DirNames + DirBytes);
	if (DirFileStarts[0] != 0 || DirFileStarts[NumDirs] != NumFiles || FileNameOffsets[0] != 0 || FileNameOffsets[NumFiles] != FileBytes)
		return false;
	for (int32_t File = 0; File < NumFiles; ++File)
		if (FileNameOffsets[File] > FileNameOffsets[File + 1])
			return false;

	FMemoryReader Names(const_cast<uint8_t*>(DirNames), DirBytes);
	std::vector<std::string> Paths;
	Paths.reserve(NumDirs);
	std::string Path;
	for (int32_t Dir = 0; Dir < NumDirs; ++Dir)
	{
		int32_t Shared = 0, Suffix = 0;
		if (DirFileStarts[Dir] > DirFileStarts[Dir + 1] || !Names.CanRead(2 * sizeof(int32_t)))
			return false;
		Names << Shared << Suffix;
		if (Shared < 0 || size_t(Shared) > Path.size() || !Names.CanRead(Suffix))
			return false;
		Path.resize(size_t(Shared) + Suffix);
		Names.Serialize(Path.data() + Shared, Suffix);
		Paths.push_back(MountPoint + Path);
	}

	GameFiles.Reserve(NumDirs);
	for (int32_t Dir = 0; Dir < NumDirs; ++Dir)
	{
		if (DirFileStarts[Dir] == DirFileStarts[Dir + 1])
			continue;
		auto& Directory = GameFiles.AddDirectory(Paths[Dir]);
		for (int32_t File = DirFileStarts[Dir]; File < DirFileStarts[Dir + 1]; ++File)
		{
			const auto Location = Locations[File];
			if (Location == FPakEntryLocation::Invalid || Location > FPakEntryLocation::MaxIndex)
				continue;

			FFileEntryInfo Info(Location);
			Info.SetOwningFile(this);
			std::string Name(FileNames + FileNameOffsets[File], FileNameOffsets[File + 1] - FileNameOffsets[File]);
			GameFiles.AddFile(Directory, Name, Info);
			GameFiles.ReportFile(Paths[Dir], Name); // No Unreal equivalent
		}
	}
	return true;
}

bool FPakFile::LoadIndex(FArchive& Reader)
{
	if (Info.Version >= FPakInfo::PakFile_Version_PathHashIndex)
	{
		return LoadIndexInternal(Reader);
	}
	
	//TODO: LoadLegacyIndex

	return false;
}

bool FPakFile::LoadIndex()
{
	auto Reader = GetSharedReader();
	return bIsValid && Reader && LoadIndex(Reader.GetArchive());
}

FPakFile::FPakFile(std::string FilePath, TSharedPtr<GContext> InContext)
	: PakFilePath(FilePath)
	, PathHashSeed(0)
	, NumEntries(0)
	, CachedTotalSize(0)
	, bIsValid(false)
	, bHasPathHashIndex(false)
	, bHasFullDirectoryIndex(false)
	, CacheType(FPakFile::ECacheType::Shared)
	, CacheIndex(-1)
	, UnderlyingCacheTrimDisabled(false)
	, bIsMounted(false)
	, Context(InContext)
	, Readers(std::move(FilePath), InContext->Provider)
{
}

bool FPakFile::Initialize(bool bLoadIndex)
{
	bIsValid = false;
	auto Reader = Readers.BorrowReader();

	if (!Reader) return false;

	CachedTotalSize = Reader->TotalSize();

	int32_t CompatibleVersion = FPakInfo::PakFile_Version_Latest + 1;

	do
	{
		CompatibleVersion--;

		auto InfoPos = CachedTotalSize - Info.GetSerializedSize(CompatibleVersion);

		if (InfoPos < 0) continue;
		Info = FPakInfo();

		Reader->Seek(InfoPos);

		Info.Serialize(Reader.GetArchive(), CompatibleVersion);
		if (!Reader->IsValid()) return false;

		if (Info.Magic == FPakInfo::PakFile_Magic)
		{
			break;
		}
	} while (CompatibleVersion >= FPakInfo::PakFile_Version_Initial);

	if (Info.Magic != FPakInfo::PakFile_Magic || CompatibleVersion < FPakInfo::PakFile_Version_Initial)
		return false;
	bIsValid = true;
	return !bLoadIndex || LoadIndex(Reader.GetArchive());
}

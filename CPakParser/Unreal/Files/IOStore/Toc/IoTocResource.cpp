#include "Core/Defines.h"

import CPakParser.IOStore.TocResource;
import CPakParser.Core;
import CPakParser.Serialization.FileReader;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Hashing.ShaHash;
import CPakParser.Encryption.AES;
import CPakParser.Logging;

enum class EIoStoreTocVersion : uint8_t
{
	Invalid = 0,
	Initial,
	DirectoryIndex,
	PartitionSize,
	PerfectHash,
	PerfectHashWithOverflow,
	OnDemandMetaData,
	RemovedOnDemandMetaData,
	ReplaceIoChunkHashWithIoHash,
	AddedSourceHashes,
	ContainerEncryptionMethod,
	TocPatchFlags,
	EncryptedTocSections,
	LatestPlusOne,
	Latest = LatestPlusOne - 1
};

bool FIoStoreTocHeader::IsEncrypted() const
{
	return EnumHasAnyFlags(ContainerFlags, EIoContainerFlags::Encrypted);
}

FIoStoreTocResource::FIoStoreTocResource(std::string Path, EIoStoreTocReadOptions ReadOptions)
	: TocPath(std::move(Path))
{
	FFileReader Reader(TocPath.c_str());
	if (ReadHeader(Reader)) ReadTables(Reader, ReadOptions);
}

// Runtime/Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read.
bool FIoStoreTocResource::ReadHeader(FArchive& Reader)
{
	static_assert(sizeof(FIoStoreTocHeader) == 144);
	Reader.Serialize(&Header, sizeof(Header));
	return Reader.IsValid() && Header.CheckMagic();
}

// Runtime/Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read.
void FIoStoreTocResource::ReadTables(FArchive& TocFileReader, EIoStoreTocReadOptions ReadOptions)
{
	const auto& TocFilePath = TocPath;
	// No Unreal equivalent. Try the known layout even when the TOC version is unknown.
	if (Header.Version < static_cast<uint8_t>(EIoStoreTocVersion::Initial) || Header.Version > static_cast<uint8_t>(EIoStoreTocVersion::Latest))
	{
		LogWarn("Unsupported IoStore TOC version %u, attempting to read %s", static_cast<unsigned>(Header.Version), TocFilePath.c_str());
	}
	// Core/Private/IO/IoStore.cpp: ValidateTocHeader
	if (Header.TocHeaderSize != sizeof(Header) || Header.TocCompressedBlockEntrySize != sizeof(FIoStoreTocCompressedBlockEntry))
	{
		LogWarn("Unexpected IoStore TOC header or compression block entry size: %s", TocFilePath.c_str());
	}

	if (Header.Version < static_cast<uint8_t>(EIoStoreTocVersion::ContainerEncryptionMethod))
	{
		Header.EncryptionMethod = Header.IsEncrypted() ? EIoEncryptionMethod::AES : EIoEncryptionMethod::None;
		Header.EncryptionIVCount = 0;
	}
	const bool bIndexed = EnumHasAnyFlags(Header.ContainerFlags, EIoContainerFlags::Indexed);
	const bool bCtr = Header.EncryptionMethod == EIoEncryptionMethod::AES_CTR;
	// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read
	const bool bTocSectionsLayout = Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::EncryptedTocSections);
	const bool bEncryptedTocSections = bTocSectionsLayout && Header.IsEncrypted() && bCtr;
	const auto ExpectedIVCount = bCtr ? uint64_t(Header.TocCompressedBlockEntryCount) + (bIndexed && !bTocSectionsLayout) : 0;
	if (ExpectedIVCount != Header.EncryptionIVCount || (Header.IsEncrypted()
		? !bCtr && Header.EncryptionMethod != EIoEncryptionMethod::AES
		: Header.EncryptionMethod != EIoEncryptionMethod::None))
	{
		LogError("Invalid IoStore encryption method or IV count: %s", TocFilePath.c_str());
		return;
	}

	constexpr uint64_t LegacyMetaEntrySize = 32 + 1; // FIoChunkHash and flags
	constexpr uint64_t MetaEntrySize = 20 + 1 + 3; // FIoHash, flags, and padding
	constexpr uint64_t SourceHashEntrySize = 12 + 20; // Chunk ID and FIoHash
	const uint64_t TocMetaSize = Header.TocEntryCount *
		(Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::ReplaceIoChunkHashWithIoHash) ? MetaEntrySize : LegacyMetaEntrySize);
	const uint64_t SourceHashesSize = Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::AddedSourceHashes)
		? uint64_t(Header.TocSourceHashCount) * SourceHashEntrySize : 0;
	// Core/Private/IO/IoStore.cpp: AreTocSectionSizesValid
	const uint64_t ChunkIdsSize = uint64_t(Header.TocEntryCount) * sizeof(FIoChunkId);
	const auto SectionAlignment = bEncryptedTocSections ? FAESKey::AESBlockSize : 1;
	if (bTocSectionsLayout && (Header.ChunkIdsSize != Align(ChunkIdsSize, SectionAlignment)
		|| Header.ChunkMetaDataSize != Align(TocMetaSize, SectionAlignment)
		|| Header.SourceHashesSize != Align(SourceHashesSize, SectionAlignment)
		|| (bIndexed && Header.DirectoryIndexSize % SectionAlignment)))
	{
		LogError("Invalid IoStore TOC section sizes: %s", TocFilePath.c_str());
		return;
	}
	// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read
	const uint64_t TocTailSize = bTocSectionsLayout ? uint64_t(Header.ChunkMetaDataSize) + Header.SourceHashesSize : TocMetaSize + SourceHashesSize;
	const int64_t TocFileSize = TocFileReader.TotalSize();
	if (TocFileSize < static_cast<int64_t>(sizeof(Header) + Header.DirectoryIndexSize + TocTailSize))
	{
		LogError("IoStore TOC directory and metadata exceed the file size: %s", TocFilePath.c_str());
		return;
	}

	const bool bReadDirectoryIndex = EnumHasAnyFlags(ReadOptions, EIoStoreTocReadOptions::ReadDirectoryIndex);
	const uint64_t TocSizeWithDirectory = TocFileSize - sizeof(Header) - TocTailSize;
	const uint64_t TocSizeWithoutDirectory = TocSizeWithDirectory - Header.DirectoryIndexSize;

	uint32_t PerfectHashSeedsCount = 0;
	uint32_t ChunksWithoutPerfectHashCount = 0;

	if (Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::PerfectHashWithOverflow))
	{
		PerfectHashSeedsCount = Header.TocChunkPerfectHashSeedsCount;
		ChunksWithoutPerfectHashCount = Header.TocChunksWithoutPerfectHashCount;
	}
	else if (Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::PerfectHash))
	{
		PerfectHashSeedsCount = Header.TocChunkPerfectHashSeedsCount;
	}

	const auto NamesSize = uint64_t(Header.CompressionMethodNameCount) * Header.CompressionMethodNameLength;
	// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read
	const auto PerfectHashSize = (uint64_t(PerfectHashSeedsCount) + ChunksWithoutPerfectHashCount) * sizeof(int32_t);
	const auto TablesSize = (bTocSectionsLayout ? Header.ChunkIdsSize : ChunkIdsSize)
		+ uint64_t(Header.TocEntryCount) * sizeof(FIoOffsetAndLength)
		+ PerfectHashSize
		+ uint64_t(Header.TocCompressedBlockEntryCount) * sizeof(FIoStoreTocCompressedBlockEntry)
		+ (uint64_t(Header.EncryptionIVCount) + (bEncryptedTocSections ? 2 : 0)) * sizeof(FIoEncryptionIV);
	if (TablesSize > TocSizeWithoutDirectory || NamesSize > TocSizeWithoutDirectory - TablesSize
		|| (Header.CompressionMethodNameCount && !Header.CompressionMethodNameLength)
		|| Header.TocEntryCount > MAX_int32 || Header.TocCompressedBlockEntryCount > MAX_int32
		|| Header.EncryptionIVCount > MAX_int32 || PerfectHashSeedsCount > MAX_int32 || ChunksWithoutPerfectHashCount > MAX_int32)
	{
		LogError("Invalid IoStore TOC tables: %s", TocFilePath.c_str());
		return;
	}

	// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read
	if (bEncryptedTocSections)
	{
		EncryptedChunkIds.resize(Header.ChunkIdsSize);
		TocFileReader.Serialize(EncryptedChunkIds.data(), EncryptedChunkIds.size());
	}
	else
	{
		TocFileReader.BulkSerializeArray(ChunkIds, Header.TocEntryCount);
	}
	TocFileReader.BulkSerializeArray(ChunkOffsetLengths, Header.TocEntryCount);

	if (!TocFileReader.IsValid())
		return;
	TocFileReader.SeekCur(PerfectHashSize); // FIoStoreToc builds its own chunk lookup

	TocFileReader.BulkSerializeArray(CompressionBlocks, Header.TocCompressedBlockEntryCount);
	TocFileReader.BulkSerializeArray(EncryptionIVs, Header.EncryptionIVCount);

	// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::Read
	if (bEncryptedTocSections)
	{
		TocFileReader.Serialize(&TocRuntimeIV.emplace(), sizeof(FIoEncryptionIV));
		if (!TocFileReader.IsValid()) return;
		TocFileReader.SeekCur(sizeof(FIoEncryptionIV)); // Tooling IV
	}

	if (!TocFileReader.IsValid()) return;
	std::vector<char> Names(NamesSize);
	if (NamesSize) TocFileReader.Serialize(Names.data(), NamesSize);
	if (!TocFileReader.IsValid()) return;
	CompressionMethods.reserve(Header.CompressionMethodNameCount + 1);
	CompressionMethods.emplace_back();
	for (size_t Offset = 0; Offset < NamesSize; Offset += Header.CompressionMethodNameLength)
	{
		const auto* Name = Names.data() + Offset;
		const auto* End = static_cast<const char*>(memchr(Name, 0, Header.CompressionMethodNameLength));
		if (!End) return;
		CompressionMethods.emplace_back(Name, End);
	}

	// Signatures and patch flags are skipped, so a remote provider never fetches them.
	uint64_t DirectoryIndexOffset = TablesSize + NamesSize;
	if (EnumHasAnyFlags(Header.ContainerFlags, EIoContainerFlags::Signed))
	{
		if (TocSizeWithoutDirectory - DirectoryIndexOffset < sizeof(uint32_t)) return;
		uint32_t HashSize = 0;
		TocFileReader << HashSize;
		if (!TocFileReader.IsValid()) return;
		DirectoryIndexOffset += sizeof(HashSize) + uint64_t(HashSize) * (bEncryptedTocSections ? 3 : 2)
			+ sizeof(FSHAHash) * uint64_t(Header.TocCompressedBlockEntryCount);
	}
	if (Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::TocPatchFlags)
		&& EnumHasAnyFlags(Header.ContainerFlags, EIoContainerFlags::Patch))
		DirectoryIndexOffset += Header.TocEntryCount;
	if (DirectoryIndexOffset > TocSizeWithoutDirectory)
	{
		LogError("IoStore TOC directory offset exceeds the available data: %s", TocFilePath.c_str());
		return;
	}

	if (bReadDirectoryIndex && bIndexed && Header.DirectoryIndexSize)
	{
		TocFileReader.Seek(sizeof(Header) + DirectoryIndexOffset);
		DirectoryIndexBuffer.resize(Header.DirectoryIndexSize);
		TocFileReader.Serialize(DirectoryIndexBuffer.data(), DirectoryIndexBuffer.size());
		if (!TocFileReader.IsValid()) return;
	}

	if (Header.Version < static_cast<uint8_t>(EIoStoreTocVersion::PartitionSize))
	{
		Header.PartitionCount = 1;
		Header.PartitionSize = MAX_uint64;
	}

	bIsValid = Header.CompressionBlockSize > 0 && Header.PartitionSize > 0;
	Log("Successfully processed TOC header %s", TocFilePath.c_str());
}

uint64_t FIoStoreTocResource::HashChunkIdWithSeed(int32_t Seed, const FIoChunkId& ChunkId)
{
	const uint8_t* Data = ChunkId.GetData();
	const uint32_t DataSize = ChunkId.GetSize();
	uint64_t Hash = Seed ? static_cast<uint64_t>(Seed) : 0xcbf29ce484222325;

	for (uint32_t Index = 0; Index < DataSize; ++Index)
	{
		Hash = (Hash * 0x00000100000001B3) ^ Data[Index];
	}

	return Hash;
}

#include "Core/Defines.h"

import CPakParser.IOStore.TocResource;
import CPakParser.Serialization.FileReader;
import CPakParser.Serialization.MemoryReader;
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
	LatestPlusOne,
	Latest = LatestPlusOne - 1
};

bool FIoStoreTocHeader::IsEncrypted() const
{
	return EnumHasAnyFlags(ContainerFlags, EIoContainerFlags::Encrypted);
}

FIoStoreTocResource::FIoStoreTocResource(std::string TocFilePath, EIoStoreTocReadOptions ReadOptions)
{
	this->TocPath = TocFilePath;

	auto TocFileReader = FFileReader(TocFilePath.c_str());

	if (!TocFileReader.IsValid())
	{
		LogError("Failed to open IoStore TOC file %s", TocFilePath.c_str());
		return;
	}

	TocFileReader.Serialize(&Header, sizeof(FIoStoreTocHeader));

	if (!TocFileReader.IsValid() || !Header.CheckMagic())
	{
		LogError("Could not read TOC file magic %s", TocFilePath.c_str());
		return;
	}

	static_assert(sizeof(FIoStoreTocHeader) == 144);
	if (Header.Version < static_cast<uint8_t>(EIoStoreTocVersion::Initial) || Header.Version > static_cast<uint8_t>(EIoStoreTocVersion::Latest)
		|| Header.TocHeaderSize != sizeof(Header) || Header.TocCompressedBlockEntrySize != sizeof(FIoStoreTocCompressedBlockEntry))
	{
		LogError("Unsupported IoStore TOC version or header size: %s", TocFilePath.c_str());
		return;
	}

	if (Header.Version < static_cast<uint8_t>(EIoStoreTocVersion::ContainerEncryptionMethod))
	{
		Header.EncryptionMethod = Header.IsEncrypted() ? EIoEncryptionMethod::AES : EIoEncryptionMethod::None;
		Header.EncryptionIVCount = 0;
	}
	const bool bIndexed = EnumHasAnyFlags(Header.ContainerFlags, EIoContainerFlags::Indexed);
	const bool bCtr = Header.EncryptionMethod == EIoEncryptionMethod::AES_CTR;
	const auto ExpectedIVCount = bCtr ? uint64_t(Header.TocCompressedBlockEntryCount) + bIndexed : 0;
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
	const uint64_t TocTailSize = TocMetaSize + SourceHashesSize;
	const int64_t TocFileSize = TocFileReader.TotalSize();
	if (TocFileSize < static_cast<int64_t>(sizeof(Header) + Header.DirectoryIndexSize + TocTailSize))
	{
		LogError("IoStore TOC directory and metadata exceed the file size: %s", TocFilePath.c_str());
		return;
	}

	const bool bReadDirectoryIndex = EnumHasAnyFlags(ReadOptions, EIoStoreTocReadOptions::ReadDirectoryIndex);
	const uint64_t TocSizeWithDirectory = TocFileSize - sizeof(Header) - TocTailSize;
	const uint64_t TocSizeWithoutDirectory = TocSizeWithDirectory - Header.DirectoryIndexSize;
	const uint64_t TocSize = bReadDirectoryIndex ? TocSizeWithDirectory : TocSizeWithoutDirectory;

	auto TocBuffer = std::make_unique<uint8_t[]>(TocSize);
	TocFileReader.Serialize(TocBuffer.get(), TocSize);
	if (!TocFileReader.IsValid())
	{
		LogError("Failed to read IoStore TOC file %s", TocFilePath.c_str());
		return;
	}

	auto TocMemReader = FMemoryReader(TocBuffer.get(), TocSize);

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
	const auto TablesSize = uint64_t(Header.TocEntryCount) * (sizeof(FIoChunkId) + sizeof(FIoOffsetAndLength))
		+ (uint64_t(PerfectHashSeedsCount) + ChunksWithoutPerfectHashCount) * sizeof(int32_t)
		+ uint64_t(Header.TocCompressedBlockEntryCount) * sizeof(FIoStoreTocCompressedBlockEntry)
		+ uint64_t(Header.EncryptionIVCount) * sizeof(FIoEncryptionIV);
	if (TablesSize > TocSizeWithoutDirectory || NamesSize > TocSizeWithoutDirectory - TablesSize
		|| (Header.CompressionMethodNameCount && !Header.CompressionMethodNameLength)
		|| Header.TocEntryCount > MAX_int32 || Header.TocCompressedBlockEntryCount > MAX_int32
		|| Header.EncryptionIVCount > MAX_int32 || PerfectHashSeedsCount > MAX_int32 || ChunksWithoutPerfectHashCount > MAX_int32)
	{
		LogError("Invalid IoStore TOC tables: %s", TocFilePath.c_str());
		return;
	}

	TocMemReader.BulkSerializeArray(ChunkIds, Header.TocEntryCount);
	TocMemReader.BulkSerializeArray(ChunkOffsetLengths, Header.TocEntryCount);

	if (PerfectHashSeedsCount)
	{
		TocMemReader.BulkSerializeArray(ChunkPerfectHashSeeds, PerfectHashSeedsCount);
	}

	if (ChunksWithoutPerfectHashCount)
	{
		TocMemReader.BulkSerializeArray(ChunkIndicesWithoutPerfectHash, ChunksWithoutPerfectHashCount);
	}

	TocMemReader.BulkSerializeArray(CompressionBlocks, Header.TocCompressedBlockEntryCount);
	TocMemReader.BulkSerializeArray(EncryptionIVs, Header.EncryptionIVCount);

	CompressionMethods.reserve(Header.CompressionMethodNameCount + 1);
	CompressionMethods.push_back({});

	for (uint32_t CompressonNameIndex = 0; CompressonNameIndex < Header.CompressionMethodNameCount; CompressonNameIndex++)
	{
		auto Name = reinterpret_cast<const char*>(TocMemReader.GetBufferCur()) + uint64_t(CompressonNameIndex) * Header.CompressionMethodNameLength;
		auto End = static_cast<const char*>(memchr(Name, 0, Header.CompressionMethodNameLength));
		if (!End)
			return;
		CompressionMethods.emplace_back(Name, End);
	}

	TocMemReader.SeekCur(NamesSize);

	bool bIsSigned = EnumHasAnyFlags(Header.ContainerFlags, EIoContainerFlags::Signed);
	if (bIsSigned)
	{
		if (TocSizeWithoutDirectory - TocMemReader.Tell() < sizeof(uint32_t))
			return;
		uint32_t HashSize = 0;
		TocMemReader << HashSize;

		TocMemReader.SeekCur(uint64_t(HashSize) * 2 + (sizeof(FSHAHash) * Header.TocCompressedBlockEntryCount));

		//TODO: get chunk block signatures
	}

	if (Header.Version >= static_cast<uint8_t>(EIoStoreTocVersion::TocPatchFlags) &&
		EnumHasAnyFlags(Header.ContainerFlags, EIoContainerFlags::Patch))
	{
		TocMemReader.SeekCur(Header.TocEntryCount); // One patch flag byte per chunk
	}

	const uint64_t DirectoryIndexOffset = TocMemReader.Tell();
	if (DirectoryIndexOffset > TocSizeWithoutDirectory)
	{
		LogError("IoStore TOC directory offset exceeds the available data: %s", TocFilePath.c_str());
		return;
	}

	if (bReadDirectoryIndex && bIndexed && Header.DirectoryIndexSize > 0)
	{
		auto Buf = TocMemReader.GetBufferCur();

		this->DirectoryIndexBuffer = std::vector<uint8_t>(Buf, Buf + Header.DirectoryIndexSize);
	}

	if (EnumHasAnyFlags(ReadOptions, EIoStoreTocReadOptions::ReadTocMeta))
	{
		TocFileReader.Seek(sizeof(Header) + DirectoryIndexOffset + Header.DirectoryIndexSize + TocTailSize);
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

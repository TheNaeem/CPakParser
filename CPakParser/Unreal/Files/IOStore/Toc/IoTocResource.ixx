module;

#include "Core/Defines.h"

export module CPakParser.IOStore.TocResource;

import CPakParser.Core;
import CPakParser.IOStore.ContainerId;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Misc.FGuid;
import CPakParser.IOStore.TocCompressedBlock;
import CPakParser.Encryption.AES;
import <optional>; // FIoStoreTocResourceView::TocSectionIVs in Core/Internal/IO/IoStore.h
import <string>;
import <vector>;

export enum class EIoStoreTocReadOptions
{
	Default,
	ReadDirectoryIndex = (1 << 0),
	ReadTocMeta = (1 << 1),
	ReadAll = ReadDirectoryIndex | ReadTocMeta
};

export enum class EIoContainerFlags : uint8_t
{
	None,
	Compressed = (1 << 0),
	Encrypted = (1 << 1),
	Signed = (1 << 2),
	Indexed = (1 << 3),
	Patch = (1 << 5),
};

ENUM_CLASS_FLAGS(EIoContainerFlags);

export struct FIoStoreTocHeader
{
	static constexpr char TocMagicImg[] = "-==--==--==--==-";

	uint8_t TocMagic[16];
	uint8_t	Version;
	uint8_t	Reserved0 = 0;
	uint16_t Reserved1 = 0;
	uint32_t TocHeaderSize;
	uint32_t TocEntryCount;
	uint32_t TocCompressedBlockEntryCount;
	uint32_t TocCompressedBlockEntrySize;
	uint32_t CompressionMethodNameCount;
	uint32_t CompressionMethodNameLength;
	uint32_t CompressionBlockSize;
	uint32_t DirectoryIndexSize;
	uint32_t PartitionCount = 0;
	FIoContainerId ContainerId;
	FGuid EncryptionKeyGuid;
	EIoContainerFlags ContainerFlags;
	EIoEncryptionMethod EncryptionMethod = EIoEncryptionMethod::None;
	uint16_t Reserved4 = 0;
	uint32_t TocChunkPerfectHashSeedsCount = 0;
	uint64_t PartitionSize = 0;
	uint32_t TocChunksWithoutPerfectHashCount = 0;
	uint32_t TocSourceHashCount = 0;
	uint32_t EncryptionIVCount = 0;
	// Core/Internal/IO/IoStore.h: FIoStoreTocHeader
	uint32_t ChunkIdsSize = 0;
	uint32_t ChunkMetaDataSize = 0;
	uint32_t SourceHashesSize = 0;
	uint64_t Reserved9[3] = { 0 };

	bool CheckMagic() const
	{
		return memcmp(TocMagic, TocMagicImg, sizeof TocMagic) == 0;
	}

	bool IsEncrypted() const;
};

export struct FIoStoreTocResource
{
	FIoStoreTocResource(std::string TocFilePath, EIoStoreTocReadOptions ReadOptions);
	explicit FIoStoreTocResource(std::string Path) : TocPath(std::move(Path)) {}

	// Split so an encrypted container can be deferred after reading only its header.
	bool ReadHeader(FArchive& Reader);
	void ReadTables(FArchive& Reader, EIoStoreTocReadOptions ReadOptions);

	enum { CompressionMethodNameLen = 32 };

	std::string TocPath;
	FIoStoreTocHeader Header{};
	bool bIsValid = false;
	std::vector<FIoChunkId> ChunkIds;
	std::vector<FIoOffsetAndLength> ChunkOffsetLengths;
	std::vector<FIoStoreTocCompressedBlockEntry> CompressionBlocks;
	std::vector<FIoEncryptionIV> EncryptionIVs;
	// Core/Internal/IO/IoStore.h: FIoStoreTocResourceView
	std::optional<FIoEncryptionIV> TocRuntimeIV;
	std::vector<uint8_t> EncryptedChunkIds;
	std::vector<std::string> CompressionMethods;
	std::vector<uint8_t> DirectoryIndexBuffer;

	static uint64_t HashChunkIdWithSeed(int32_t Seed, const FIoChunkId& ChunkId);

	__forceinline const std::string& GetBlockCompressionMethod(FIoStoreTocCompressedBlockEntry& Block)
	{
		return CompressionMethods[Block.GetCompressionMethodIndex()];
	}
};

module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <utility>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Core.GlobalContext;

import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.Container;
import CPakParser.IOStore.DirectoryIndex;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Files.Provider;
import CPakParser.Serialization.MemoryReader;
import CPakParser.Compression.Oodle;
import CPakParser.IOStore.TocResource;
import CPakParser.IOStore.TocCompressedBlock;
import CPakParser.Encryption.AES;
import CPakParser.Logging;

bool FIoStoreReader::IsEncrypted() const
{
	return Container.TocResource->Header.IsEncrypted();
}

FIoStoreReader::FIoStoreReader(TSharedPtr<FIoStoreToc> InToc)
	: Toc(InToc)
{
	Container.TocResource = InToc->GetResource();
	Container.FilePath = Container.TocResource->TocPath;
	Container.FilePath.resize(Container.FilePath.size() - sizeof(".utoc") + 1);
}

bool FIoStoreReader::ReadContainerHeader(bool bAllowMissing)
{
	auto& TocResource = *Container.TocResource;
	FIoChunkId ChunkId(TocResource.Header.ContainerId.Value(), 0, EIoChunkType::ContainerHeader);
	auto OffsetAndLength = Toc.lock()->GetOffsetAndLength(ChunkId);
	if (!OffsetAndLength.IsValid())
		return bAllowMissing;

	auto Buffer = Read(OffsetAndLength);
	if (!Buffer)
		return false;

	FMemoryReader Ar(Buffer.get(), OffsetAndLength.GetLength());
	Ar << Container.Header;
	return Container.Header.IsValid() && Container.Header.ContainerId.Value() == TocResource.Header.ContainerId.Value();
}

TUniquePtr<uint8_t[]> FIoStoreReader::Read(FIoChunkId ChunkId)
{
	auto OffsetAndLength = Toc.lock()->GetOffsetAndLength(ChunkId);
	return OffsetAndLength.IsValid() ? Read(OffsetAndLength) : nullptr;
}

// Runtime/PakFile/Private/IoDispatcherFileBackend.cpp: FFileIoStore::ReadBlocks and FFileIoStore::ScatterBlock.
bool FIoStoreReader::Read(uint64_t Offset, uint64_t Length, uint8_t* OutBuffer)
{
	const auto& TocResource = *Container.TocResource;
	const auto& Header = TocResource.Header;
	const auto& Blocks = TocResource.CompressionBlocks;
	const uint64_t BlockSize = Header.CompressionBlockSize;
	if (Length == 0)
		return true;
	if (Offset > MAX_uint64 - Length || (Offset + Length - 1) / BlockSize >= Blocks.size())
		return false;

	const bool bEncrypted = Header.IsEncrypted();
	const auto LastBlock = (Offset + Length - 1) / BlockSize;
	const auto GetStoredSize = [bEncrypted](const FIoStoreTocCompressedBlockEntry& Block) -> uint64_t
	{
		return bEncrypted ? Align(Block.GetCompressedSize(), FAESKey::AESBlockSize) : Block.GetCompressedSize();
	};
	const auto IsRaw = [bEncrypted](const FIoStoreTocCompressedBlockEntry& Block)
	{
		return !bEncrypted && !Block.GetCompressionMethodIndex();
	};

	TUniquePtr<uint8_t[]> Stored;
	TUniquePtr<uint8_t[]> Decompressed;
	uint64_t StoredCapacity = 0;
	for (auto BlockIndex = Offset / BlockSize; BlockIndex <= LastBlock;)
	{
		const auto RunStart = Blocks[BlockIndex].GetOffset();
		const auto PartitionOffset = RunStart % Header.PartitionSize;
		const auto PartitionIndex = RunStart / Header.PartitionSize;
		if (PartitionIndex >= Container.Partitions.size())
			return false;
		auto& Partition = Container.Partitions[PartitionIndex];

		// A chunk's blocks are normally stored back to back. Fetching them as one run saves a read per block,
		// and lets a manifest-backed partition download the BuildPatch chunks under the run in parallel.
		constexpr uint64_t MaxRunSize = 8 << 20;
		const bool bRawRun = IsRaw(Blocks[BlockIndex]);
		auto RunSize = GetStoredSize(Blocks[BlockIndex]);
		auto RunEnd = BlockIndex + 1;
		for (; RunEnd <= LastBlock; ++RunEnd)
		{
			if (Blocks[RunEnd - 1].GetUncompressedSize() != BlockSize) // Only a chunk's last block can be short
				return false;
			const auto& Next = Blocks[RunEnd];
			const auto NextStart = Align(RunSize, FAESKey::AESBlockSize);
			const auto NextEnd = NextStart + GetStoredSize(Next);
			if (IsRaw(Next) != bRawRun || Next.GetOffset() != RunStart + NextStart || PartitionOffset + NextEnd > Header.PartitionSize
				|| (bRawRun ? NextStart != RunSize : NextEnd > MaxRunSize))
				break;
			RunSize = NextEnd;
		}

		// Uncompressed blocks go straight into the caller's buffer.
		if (bRawRun)
		{
			for (; BlockIndex < RunEnd; ++BlockIndex)
				if (Blocks[BlockIndex].GetCompressedSize() != Blocks[BlockIndex].GetUncompressedSize())
					return false;

			const auto OffsetInBlock = Offset % BlockSize;
			if (OffsetInBlock >= RunSize)
				return false;
			const auto CopySize = std::min(Length, RunSize - OffsetInBlock);
			if (!Partition.Read(PartitionOffset + OffsetInBlock, CopySize, OutBuffer))
				return false;
			Length -= CopySize;
			Offset += CopySize;
			OutBuffer += CopySize;
			continue;
		}

		if (StoredCapacity < RunSize)
		{
			Stored = std::make_unique_for_overwrite<uint8_t[]>(RunSize);
			StoredCapacity = RunSize;
		}
		if (!Partition.Read(PartitionOffset, RunSize, Stored.get()))
			return false;

		for (; BlockIndex < RunEnd; ++BlockIndex)
		{
			const auto& Block = Blocks[BlockIndex];
			const auto MethodIndex = Block.GetCompressionMethodIndex();
			const auto CompressedSize = Block.GetCompressedSize();
			const uint64_t UncompressedSize = Block.GetUncompressedSize();
			const auto OffsetInBlock = Offset % BlockSize;
			if (CompressedSize == 0 || OffsetInBlock >= UncompressedSize || UncompressedSize > BlockSize)
				return false;

			auto* Source = Stored.get() + (Block.GetOffset() - RunStart);
			if (bEncrypted)
			{
				const auto IV = Header.EncryptionMethod == EIoEncryptionMethod::AES_CTR ? &TocResource.EncryptionIVs[BlockIndex] : nullptr;
				if (!Container.EncryptionKey.DecryptData(Source, GetStoredSize(Block), Header.EncryptionMethod, IV))
					return false;
			}

			const auto CopySize = std::min(Length, UncompressedSize - OffsetInBlock);
			if (!MethodIndex)
			{
				if (CompressedSize != UncompressedSize)
					return false;
				memcpyfst(OutBuffer, Source + OffsetInBlock, CopySize);
			}
			else
			{
				if (MethodIndex >= TocResource.CompressionMethods.size() || TocResource.CompressionMethods[MethodIndex] != "Oodle")
					return false;

				const bool bWholeBlock = CopySize == UncompressedSize;
				if (!bWholeBlock && !Decompressed)
					Decompressed = std::make_unique_for_overwrite<uint8_t[]>(BlockSize);
				auto* Target = bWholeBlock ? OutBuffer : Decompressed.get();
				if (!Oodle::Decompress(Source, CompressedSize, Target, UncompressedSize))
					return false;
				if (!bWholeBlock)
					memcpyfst(OutBuffer, Target + OffsetInBlock, CopySize);
			}
			Length -= CopySize;
			Offset += CopySize;
			OutBuffer += CopySize;
		}
	}
	return Length == 0; // A short last block leaves bytes unread
}

static bool ValidateDirectoryIndex(const FIoDirectoryIndexResource& Index, size_t ChunkCount)
{
	constexpr uint32_t Invalid = ~uint32_t(0);
	if (Index.DirectoryEntries.empty())
		return Index.FileEntries.empty();

	std::vector<uint8_t> VisitedDirs(Index.DirectoryEntries.size());
	std::vector<uint8_t> VisitedFiles(Index.FileEntries.size());
	std::vector<uint32_t> Pending{0};
	while (!Pending.empty())
	{
		auto Directory = Pending.back();
		Pending.pop_back();
		if (Directory >= VisitedDirs.size() || VisitedDirs[Directory]++)
			return false;

		auto& Entry = Index.DirectoryEntries[Directory];
		if (Entry.Name >= Index.StringTable.size() && (Directory || Entry.Name != Invalid))
			return false;
		if (Entry.NextSiblingEntry != Invalid)
			Pending.push_back(Entry.NextSiblingEntry);
		if (Entry.FirstChildEntry != Invalid)
			Pending.push_back(Entry.FirstChildEntry);
		for (auto File = Entry.FirstFileEntry; File != Invalid; File = Index.FileEntries[File].NextFileEntry)
		{
			if (File >= VisitedFiles.size() || VisitedFiles[File]++)
				return false;
			auto& FileEntry = Index.FileEntries[File];
			if (FileEntry.Name >= Index.StringTable.size() || FileEntry.UserData >= ChunkCount)
				return false;
		}
	}
	return true;
}

// Runtime/PakFile/Private/IoDispatcherFileBackend.cpp: FFileIoStoreReader::Initialize.
bool FIoStoreReader::Initialize(const TSharedPtr<IFileProvider>& Provider, const FAESKey& Key, bool bAllowMissingHeader)
{
	auto& TocResource = *Container.TocResource;
	const auto& Header = TocResource.Header;
	Container.EncryptionKey = Key;
	if (!TocResource.bIsValid || (Header.IsEncrypted() && !Key.IsValid()))
		return false;

	Container.Partitions.resize(Header.PartitionCount);
	for (uint32_t Index = 0; Index < Header.PartitionCount; ++Index)
	{
		auto& Partition = Container.Partitions[Index];
		auto Path = Container.FilePath;
		if (Index)
			Path += "_s" + std::to_string(Index);
		Path += ".ucas";
		if (!Partition.OpenContainer(Path, Provider))
		{
			LogError("Failed to open IoStore container file %s", Path.c_str());
			return false;
		}
	}

	auto& IndexBytes = TocResource.DirectoryIndexBuffer;
	if (!IndexBytes.empty())
	{
		// Core/Private/IO/IoStore.cpp: FIoStoreTocResourceView::DecryptSections
		const FIoEncryptionIV* IV = nullptr;
		uint64_t StartOffset = 0;
		if (TocResource.TocRuntimeIV)
		{
			IV = &*TocResource.TocRuntimeIV;
			StartOffset = Header.ChunkIdsSize;
		}
		else if (Header.EncryptionMethod == EIoEncryptionMethod::AES_CTR)
		{
			IV = &TocResource.EncryptionIVs.back();
		}
		if (Header.IsEncrypted() && !Key.DecryptData(IndexBytes.data(), IndexBytes.size(), Header.EncryptionMethod, IV, StartOffset))
			return false;
		FMemoryReader Ar(IndexBytes);
		if (!DirectoryIndex.Read(Ar) || !ValidateDirectoryIndex(DirectoryIndex, Header.TocEntryCount))
		{
			LogError("Invalid IoStore directory index: %s", TocResource.TocPath.c_str());
			return false;
		}
	}

	return ReadContainerHeader(bAllowMissingHeader);
}

void FIoStoreReader::MountDirectoryIndex(FGameFileManager& GameFiles)
{
	// Runtime/Core/Private/IO/IoDispatcher.cpp: register the backend even without a directory index.
	GameFiles.RegisterIoStoreReader(shared_from_this());
	if (DirectoryIndex.DirectoryEntries.empty())
		return;

	constexpr uint32_t Invalid = ~uint32_t(0);
	auto TocPtr = Toc.lock();
	GameFiles.Reserve(DirectoryIndex.DirectoryEntries.size()); // The library is keyed by directory
	std::vector<std::pair<uint32_t, std::string>> Pending{{0, DirectoryIndex.MountPoint}};
	while (!Pending.empty())
	{
		auto [Directory, Path] = std::move(Pending.back());
		Pending.pop_back();
		auto& Entry = DirectoryIndex.DirectoryEntries[Directory];
		if (Entry.NextSiblingEntry != Invalid)
			Pending.emplace_back(Entry.NextSiblingEntry, Path);
		if (Entry.Name != Invalid)
			Path += DirectoryIndex.StringTable[Entry.Name] + "/";
		if (Entry.FirstChildEntry != Invalid)
			Pending.emplace_back(Entry.FirstChildEntry, Path);
		if (Entry.FirstFileEntry == Invalid)
			continue;
		auto& Files = GameFiles.AddDirectory(Path);
		for (auto File = Entry.FirstFileEntry; File != Invalid; File = DirectoryIndex.FileEntries[File].NextFileEntry)
		{
			auto& FileEntry = DirectoryIndex.FileEntries[File];
			FFileEntryInfo Info(FileEntry.UserData);
			Info.SetOwningFile(TocPtr.get());
			GameFiles.AddFile(Files, DirectoryIndex.StringTable[FileEntry.Name], Info);
			GameFiles.ReportFile(Path, DirectoryIndex.StringTable[FileEntry.Name]); // No Unreal equivalent
		}
	}
	DirectoryIndex = {};
}

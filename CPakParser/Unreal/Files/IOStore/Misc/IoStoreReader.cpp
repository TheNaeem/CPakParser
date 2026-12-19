module;

#include "Core/Defines.h"
#include "Misc/Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"
#include <utility>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Core.GlobalContext;

import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.Container;
import CPakParser.IOStore.DirectoryIndex;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Serialization.FileReader;
import CPakParser.Serialization.MemoryReader;
import CPakParser.Compression.Oodle;
import CPakParser.IOStore.TocResource;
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

bool FIoStoreReader::Read(uint64_t Offset, uint64_t Length, uint8_t* OutBuffer)
{
	auto& TocResource = *Container.TocResource;
	const auto& Header = TocResource.Header;
	const auto BlockSize = Header.CompressionBlockSize;
	if (Length == 0)
		return true;
	if (Offset > MAX_uint64 - Length || (Offset + Length - 1) / BlockSize >= TocResource.CompressionBlocks.size())
		return false;

	std::vector<uint8_t> Compressed;
	std::vector<uint8_t> Decompressed;
	const bool bEncrypted = Header.IsEncrypted();
	for (auto BlockIndex = Offset / BlockSize; Length; ++BlockIndex)
	{
		auto& Block = TocResource.CompressionBlocks[BlockIndex];
		const auto MethodIndex = Block.GetCompressionMethodIndex();
		const auto CompressedSize = Block.GetCompressedSize();
		const auto UncompressedSize = Block.GetUncompressedSize();
		const auto OffsetInBlock = Offset % BlockSize;
		if (MethodIndex >= TocResource.CompressionMethods.size() || OffsetInBlock >= UncompressedSize || UncompressedSize > BlockSize)
			return false;

		const auto CopySize = std::min(Length, UncompressedSize - OffsetInBlock);
		if (CopySize < Length && UncompressedSize != BlockSize)
			return false;

		const auto RawSize = bEncrypted ? Align(CompressedSize, FAESKey::AESBlockSize) : CompressedSize;
		const auto PartitionIndex = Block.GetOffset() / Header.PartitionSize;
		const auto PartitionOffset = Block.GetOffset() % Header.PartitionSize;
		if (PartitionIndex >= Container.Partitions.size() || RawSize == 0)
			return false;

		if (!MethodIndex && CompressedSize != UncompressedSize)
			return false;
		if (!MethodIndex && !bEncrypted)
		{
			if (!ReadPartition(uint32_t(PartitionIndex), PartitionOffset + OffsetInBlock, CopySize, OutBuffer))
				return false;
		}
		else
		{
			Compressed.resize(RawSize);
			if (!ReadPartition(uint32_t(PartitionIndex), PartitionOffset, RawSize, Compressed.data()))
				return false;
			if (bEncrypted)
			{
				auto IV = Header.EncryptionMethod == EIoEncryptionMethod::AES_CTR ? &TocResource.EncryptionIVs[BlockIndex] : nullptr;
				if (!Container.EncryptionKey.DecryptData(Compressed.data(), RawSize, Header.EncryptionMethod, IV))
					return false;
			}

			if (!MethodIndex)
				memcpyfst(OutBuffer, Compressed.data() + OffsetInBlock, CopySize);
			else
			{
				const auto& Method = TocResource.CompressionMethods[MethodIndex];
				if (Method != "Oodle")
					return false;

				auto Target = OutBuffer;
				if (OffsetInBlock || CopySize != UncompressedSize)
				{
					Decompressed.resize(UncompressedSize);
					Target = Decompressed.data();
				}
				if (!Oodle::Decompress(Compressed.data(), CompressedSize, Target, UncompressedSize))
					return false;
				if (Target != OutBuffer)
					memcpyfst(OutBuffer, Target + OffsetInBlock, CopySize);
			}
		}
		Length -= CopySize;
		Offset += CopySize;
		OutBuffer += CopySize;
	}
	return true;
}

bool FIoStoreReader::ReadPartition(uint32_t PartitionIndex, uint64_t Offset, uint64_t Length, uint8_t* OutBuffer)
{
	auto& Partition = Container.Partitions[PartitionIndex];
	if (Offset > Partition.FileSize || Length > Partition.FileSize - Offset)
		return false;
	SCOPE_LOCK(Lock);
	auto& Reader = static_cast<FFileReader&>(*Partition.Ar);
	if (Reader.Tell() != Offset)
		Reader.Seek(Offset);
	Reader.Serialize(OutBuffer, Length);
	return Reader.IsValid();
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

bool FIoStoreReader::Initialize(const FAESKey& Key, bool bAllowMissingHeader)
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
		if (!Partition.OpenContainer(Path.c_str()))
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
	GameFiles.Reserve(DirectoryIndex.FileEntries.size());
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
		for (auto File = Entry.FirstFileEntry; File != Invalid; File = DirectoryIndex.FileEntries[File].NextFileEntry)
		{
			auto& FileEntry = DirectoryIndex.FileEntries[File];
			FFileEntryInfo Info(FileEntry.UserData);
			Info.SetOwningFile(TocPtr.get());
			GameFiles.AddFile(Path, DirectoryIndex.StringTable[FileEntry.Name], Info);
		}
	}
	DirectoryIndex = {};
}

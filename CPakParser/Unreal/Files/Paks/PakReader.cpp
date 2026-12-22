module;

#include "Core/Defines.h"
#include <algorithm>
#include <atomic>
#include <execution>
#include <memory>

module CPakParser.Paks.PakReader;

import CPakParser.Compression;
import CPakParser.Encryption.EncryptionKeyManager;
import CPakParser.Misc.FGuid;
import CPakParser.Paks.PakEntry;
import CPakParser.Paks.PakFile;
import CPakParser.Paks.PakInfo;

// Runtime/PakFile/Private/IPlatformFilePak.cpp: FPakCompressedReaderPolicy::FPakCompressedReaderPolicy.
template <typename T>
FPakReader<T>::FPakReader(TSharedPtr<FPakFile> PakFile, FPakEntry InEntry, FEncryptionKeyManager& EncryptionKeyManager) :
	KeyManager(EncryptionKeyManager),
	ReadPos(0),
	Pak(std::move(PakFile)),
	Entry(std::move(InEntry)),
	bCompressed(Entry.CompressionMethodIndex != 0 && Pak->GetInfo().Version >= FPakInfo::PakFile_Version_CompressionEncryption)
{
	OffsetToFile = Entry.Offset + Entry.GetSerializedSize(Pak->GetInfo().Version);
}

template <typename T>
int64_t FPakReader<T>::Tell()
{
	return ReadPos;
}

template <typename T>
int64_t FPakReader<T>::TotalSize()
{
	return bCompressed ? Entry.UncompressedSize : Entry.Size;
}

template <typename T>
void FPakReader<T>::Seek(int64_t InPos)
{
	ReadPos = InPos;
}

// Runtime/PakFile/Private/IPlatformFilePak.cpp: FPakFileHandle::Read.
template <typename Encryption>
bool FPakReader<Encryption>::SerializeInternal(void* V, int64_t Length)
{
	const auto& Info = Pak->GetInfo();
	const constexpr int64_t Alignment = (int64_t)Encryption::Alignment;
	const constexpr int64_t AlignmentMask = ~(Alignment - 1);
	uint8_t TempBuffer[Alignment];

	auto Reader = Pak->GetSharedReader();
	if (!Reader) return false;

	if (Encryption::AlignReadRequest(ReadPos) != ReadPos)
	{
		int64_t Start = ReadPos & AlignmentMask;
		int64_t Offset = ReadPos - Start;
		int64_t CopySize = std::min(Alignment - Offset, Length);

		Reader->Seek(OffsetToFile + Start);
		Reader->Serialize(TempBuffer, Alignment);
		if (!Reader->IsValid()) return false;

		Encryption::DecryptBlock(TempBuffer, Alignment, Info, KeyManager, Entry.EncryptionIV, Start);
		memcpyfst(V, TempBuffer + Offset, CopySize);

		V = (void*)((uint8_t*)V + CopySize);
		ReadPos += CopySize;
		Length -= CopySize;
	}
	else
	{
		Reader->Seek(OffsetToFile + ReadPos);
	}

	int64_t CopySize = Length & AlignmentMask;
	Reader->Serialize(V, CopySize);
	if (!Reader->IsValid()) return false;
	Encryption::DecryptBlock(static_cast<uint8_t*>(V), CopySize, Info, KeyManager, Entry.EncryptionIV, ReadPos);
	Length -= CopySize;
	V = (void*)((uint8_t*)V + CopySize);

	if (Length > 0)
	{
		Reader->Serialize(TempBuffer, Alignment);
		if (!Reader->IsValid()) return false;
		Encryption::DecryptBlock(TempBuffer, Alignment, Info, KeyManager, Entry.EncryptionIV, ReadPos + CopySize);
		memcpyfst(V, TempBuffer, Length);
	}
	return true;
}

// Runtime/PakFile/Private/IPlatformFilePak.cpp: FPakCompressedReaderPolicy::Serialize.
template <typename Encryption>
bool FPakReader<Encryption>::SerializeInternalCompressed(void* V, int64_t Length)
{
	const auto& Info = Pak->GetInfo();
	const auto& Blocks = Entry.CompressionBlocks;
	const int64_t BlockSize = Entry.CompressionBlockSize;
	if (!BlockSize || BlockSize > MAX_int32 || Entry.CompressionMethodIndex >= Info.CompressionMethods.size())
		return false;

	const auto& CompressionMethod = Info.CompressionMethods[Entry.CompressionMethodIndex];
	const auto MaxCompressedSize = std::min<int64_t>(FCompression::GetMaximumCompressedSize(CompressionMethod, int32_t(BlockSize)), MAX_int32);
	const auto BaseOffset = Info.HasRelativeCompressedChunkOffsets() ? Entry.Offset : 0;
	const auto ReadEnd = ReadPos + Length;
	const auto EndBlock = size_t((ReadEnd - 1) / BlockSize) + 1;
	if (EndBlock > Blocks.size())
		return false;

	auto PakReader = Pak->GetSharedReader();
	if (!PakReader) return false;

	TUniquePtr<uint8_t[]> Stored;
	int64_t StoredCapacity = 0;
	for (auto BlockIndex = size_t(ReadPos / BlockSize); BlockIndex < EndBlock;)
	{
		// Blocks are normally stored back to back. Fetching them as one run saves a read per block,
		// and lets a manifest-backed pak download the BuildPatch chunks under the run in parallel.
		constexpr int64_t MaxRunSize = 8 << 20;
		const auto RunStart = Blocks[BlockIndex].CompressedStart;
		if (RunStart < 0) return false;
		int64_t RunSize = 0;
		auto RunEnd = BlockIndex;
		for (; RunEnd < EndBlock; ++RunEnd)
		{
			const auto& Block = Blocks[RunEnd];
			const auto CompressedSize = Block.CompressedEnd - Block.CompressedStart;
			if (CompressedSize <= 0 || CompressedSize > MaxCompressedSize) return false;
			const auto StoredSize = Encryption::AlignReadRequest(CompressedSize);
			if (RunSize && (Block.CompressedStart != RunStart + RunSize || RunSize + StoredSize > MaxRunSize))
				break;
			RunSize += StoredSize;
		}

		if (StoredCapacity < RunSize)
		{
			Stored = std::make_unique_for_overwrite<uint8_t[]>(RunSize);
			StoredCapacity = RunSize;
		}
		PakReader->Seek(BaseOffset + RunStart);
		PakReader->Serialize(Stored.get(), RunSize);
		if (!PakReader->IsValid()) return false;
		Encryption::DecryptBlock(Stored.get(), RunSize, Info, KeyManager, Entry.EncryptionIV, BaseOffset + RunStart - OffsetToFile);

		// Each block fills its own part of the output, so a run decompresses in parallel.
		std::atomic<bool> bDecompressed = true;
		std::for_each(std::execution::par, Blocks.data() + BlockIndex, Blocks.data() + RunEnd, [&](const FPakCompressedBlock& Block)
		{
			const auto RawStart = (&Block - Blocks.data()) * BlockSize;
			const auto RawSize = std::min(Entry.UncompressedSize - RawStart, BlockSize);
			const auto CopyStart = std::max(ReadPos, RawStart);
			const auto CopySize = std::min(ReadEnd, RawStart + RawSize) - CopyStart;
			auto* Out = static_cast<uint8_t*>(V) + (CopyStart - ReadPos);

			TUniquePtr<uint8_t[]> Partial;
			if (CopySize != RawSize)
				Partial = std::make_unique_for_overwrite<uint8_t[]>(RawSize);
			auto* Raw = Partial ? Partial.get() : Out;
			if (!FCompression::DecompressMemory(CompressionMethod, Raw, int32_t(RawSize),
				Stored.get() + (Block.CompressedStart - RunStart), int32_t(Block.CompressedEnd - Block.CompressedStart)))
				bDecompressed = false;
			else if (Partial)
				memcpyfst(Out, Raw + (CopyStart - RawStart), CopySize);
		});
		if (!bDecompressed) return false;
		BlockIndex = RunEnd;
	}
	return true;
}

// Runtime/PakFile/Private/IPlatformFilePak.cpp: FPakFileHandle::Read.
template <typename T>
void FPakReader<T>::Serialize(void* V, int64_t Length)
{
	if (!bValid || ReadPos < 0 || Length < 0 || Length > TotalSize() - ReadPos)
	{
		bValid = false;
		return;
	}
	if (!Length) return;

	const auto Start = ReadPos;
	bValid = bCompressed ? SerializeInternalCompressed(V, Length) : SerializeInternal(V, Length);
	ReadPos = bValid ? Start + Length : Start;
}

template class FPakReader<FPakNoEncryption>;
template class FPakReader<FPakSimpleEncryption>;

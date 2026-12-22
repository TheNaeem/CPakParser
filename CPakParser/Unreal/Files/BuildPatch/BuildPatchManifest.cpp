module;
#include <algorithm>
#include <format>
#include <memory>
#include "parallel_hashmap/phmap.h"
#include <openssl/sha.h>
#include <openssl/evp.h>

module CPakParser.BuildPatch.Manifest;
import CPakParser.Compression.Zlib;
import CPakParser.Serialization.MemoryReader;
import CPakParser.Misc.FGuid;
import CPakParser.Map;

namespace BuildPatch
{
	// CPakParser bounds the allocations a manifest can request. No Unreal equivalent.
	constexpr uint32_t MaxManifestSize = 512u << 20;
	constexpr uint32_t MaxChunkSize = 64u << 20;

	// Runtime/Online/BuildPatchServices/Private/Data/ManifestData.cpp: the size, version and count that start each data list.
	static bool ReadListHeader(FMemoryReader& Ar, int64_t Start, int64_t RawSize, uint32_t MinElementSize, uint32_t& Count)
	{
		Ar.SetLimitSize(RawSize);
		Ar.Seek(Start);
		if (!Ar.CanRead(9))
			return false;

		uint32_t DataSize;
		uint8_t DataVersion;
		Ar << DataSize << DataVersion << Count;
		if (DataSize < 9 || DataSize > RawSize - Start || Count > (DataSize - 9) / MinElementSize)
			return false;

		// Later versions append fields, so readers stop at the list's end instead of checking its version.
		Ar.SetLimitSize(Start + DataSize);
		return true;
	}

	// CPakParser skips strings that no caller needs. No Unreal equivalent.
	static bool SkipString(FMemoryReader& Ar)
	{
		int32_t Count;
		if (!Ar.CanRead(sizeof(Count)))
			return false;
		Ar << Count;

		const auto Size = Count < 0 ? -int64_t(Count) * 2 : Count;
		if (!Ar.CanRead(Size))
			return false;
		Ar.SeekCur(Size);
		return true;
	}

	// Runtime/Online/BuildPatchServices/Private/Data/ManifestData.cpp: operator<<(FArchive&, FChunkDataList&).
	static bool ReadChunkList(FMemoryReader& Ar, uint32_t Count, std::vector<FChunkInfo>& Chunks)
	{
		Chunks.resize(Count);
		for (auto& Chunk : Chunks) Ar << Chunk.Guid;
		for (auto& Chunk : Chunks) Ar << Chunk.Hash;
		for (auto& Chunk : Chunks) Ar.Serialize(Chunk.Sha.data(), Chunk.Sha.size());
		for (auto& Chunk : Chunks) Ar << Chunk.Group;
		for (auto& Chunk : Chunks) Ar << Chunk.WindowSize;
		for (auto& Chunk : Chunks) Ar << Chunk.FileSize;

		return std::all_of(Chunks.begin(), Chunks.end(), [](const FChunkInfo& Chunk)
			{
				return Chunk.WindowSize && Chunk.WindowSize <= MaxChunkSize && Chunk.FileSize && Chunk.FileSize <= MaxChunkSize + 1024;
			});
	}

	// Runtime/Online/BuildPatchServices/Private/Data/ManifestData.cpp: operator<<(FArchive&, FFileManifestList&).
	static bool ReadFileList(FMemoryReader& Ar, uint32_t Count, const std::vector<FChunkInfo>& Chunks, std::vector<FFileManifest>& Files)
	{
		Files.resize(Count);
		for (auto& File : Files)
		{
			if (!Ar.ReadString(File.Name) || File.Name.empty())
				return false;
			std::replace(File.Name.begin(), File.Name.end(), '\\', '/');
		}

		for (uint32_t Index = 0; Index < Count; ++Index) // Symlink targets
			if (!SkipString(Ar))
				return false;

		constexpr int64_t HashAndFlagsSize = 20 + 1;
		if (!Ar.CanRead(HashAndFlagsSize * Count))
			return false;
		Ar.SeekCur(HashAndFlagsSize * Count);

		for (uint32_t Index = 0; Index < Count; ++Index) // Install tags
		{
			uint32_t TagCount;
			if (!Ar.CanRead(sizeof(TagCount)))
				return false;
			Ar << TagCount;
			while (TagCount--)
				if (!SkipString(Ar))
					return false;
		}

		TMap<FGuid, uint32_t> ChunkIndices;
		ChunkIndices.reserve(Chunks.size());
		for (uint32_t Index = 0; Index < Chunks.size(); ++Index)
			ChunkIndices.emplace(Chunks[Index].Guid, Index);

		// Runtime/Online/BuildPatchServices/Private/Data/ChunkData.cpp: operator<<(FArchive&, FChunkPart&).
		struct FPartRecord
		{
			uint32_t DataSize;
			FGuid Guid;
			uint32_t Offset, Size;
		};
		static_assert(sizeof(FPartRecord) == 28);

		for (auto& File : Files)
		{
			uint32_t PartCount;
			if (!Ar.CanRead(sizeof(PartCount)))
				return false;
			Ar << PartCount;
			if (!Ar.CanRead(int64_t(PartCount) * sizeof(FPartRecord)))
				return false;

			File.Parts.reserve(PartCount);
			while (PartCount--)
			{
				FPartRecord Part;
				if (!Ar.CanRead(sizeof(Part)))
					return false;
				Ar.Serialize(&Part, sizeof(Part));
				if (Part.DataSize < sizeof(Part))
					return false;
				Ar.SeekCur(Part.DataSize - sizeof(Part));

				const auto Chunk = ChunkIndices.find(Part.Guid);
				if (Chunk == ChunkIndices.end() || !Part.Size || uint64_t(Part.Offset) + Part.Size > Chunks[Chunk->second].WindowSize)
					return false;
				File.Parts.push_back({ File.Size, Chunk->second, Part.Offset, Part.Size });
				File.Size += Part.Size;
			}
		}
		return true;
	}

	// Runtime/Online/BuildPatchServices/Private/Data/ManifestData.cpp: FManifestHeader and FManifestData::Serialize.
	bool FManifest::Read(std::span<const uint8_t> Bytes)
	{
		constexpr uint32_t Magic = 0x44BEC00C;
		constexpr uint32_t HeaderSizeBinary = 41, HeaderSizeEncryptionSupport = 73;
		constexpr uint8_t StoredCompressed = 1;
		const auto IsSupported = [](EFeatureLevel Level)
		{
			return Level >= EFeatureLevel::StoredAsBinaryData && Level <= EFeatureLevel::Latest;
		};

		if (Bytes.size() < HeaderSizeBinary)
			return false;

		uint32_t FileMagic, HeaderSize, RawSize, StoredSize;
		std::array<uint8_t, 20> ExpectedHash, Hash;
		uint8_t StoredAs;
		EFeatureLevel Version;

		FMemoryReader Header(const_cast<uint8_t*>(Bytes.data()), Bytes.size());
		Header << FileMagic << HeaderSize << RawSize << StoredSize;
		Header.Serialize(ExpectedHash.data(), ExpectedHash.size());
		Header << StoredAs;
		Header.Serialize(&Version, sizeof(Version));

		if (FileMagic != Magic || !IsSupported(Version) || StoredAs > StoredCompressed
			|| HeaderSize < (Version >= EFeatureLevel::ChunkEncryptionSupport ? HeaderSizeEncryptionSupport : HeaderSizeBinary)
			|| HeaderSize > Bytes.size() || StoredSize != Bytes.size() - HeaderSize || RawSize > MaxManifestSize)
			return false;

		auto* Raw = const_cast<uint8_t*>(Bytes.data()) + HeaderSize;
		std::unique_ptr<uint8_t[]> Decompressed;
		if (StoredAs == StoredCompressed)
		{
			Decompressed = std::make_unique_for_overwrite<uint8_t[]>(RawSize);
			if (!Zlib::Decompress(Raw, StoredSize, Decompressed.get(), RawSize))
				return false;
			Raw = Decompressed.get();
		}
		else if (StoredSize != RawSize)
			return false;

		if (!SHA1(Raw, RawSize, Hash.data()) || Hash != ExpectedHash)
			return false;

		// Runtime/Online/BuildPatchServices/Private/Data/ManifestData.cpp: operator<<(FArchive&, FManifestMeta&).
		FMemoryReader Ar(Raw, RawSize);
		FManifest Parsed;
		uint32_t MetaSize, AppId, Count;
		uint8_t MetaVersion, bIsFileData;
		if (!Ar.CanRead(14))
			return false;
		Ar << MetaSize << MetaVersion;
		Ar.Serialize(&Parsed.FeatureLevel, sizeof(Parsed.FeatureLevel));
		Ar << bIsFileData << AppId;
		if (MetaSize > RawSize || bIsFileData || !IsSupported(Parsed.FeatureLevel) || !Ar.ReadString(Parsed.AppName))
			return false;

		constexpr uint32_t MinChunkSize = 57, MinFileSize = 37;
		if (!ReadListHeader(Ar, MetaSize, RawSize, MinChunkSize, Count) || !ReadChunkList(Ar, Count, Parsed.Chunks)
			|| !ReadListHeader(Ar, Ar.TotalSize(), RawSize, MinFileSize, Count) || !ReadFileList(Ar, Count, Parsed.Chunks, Parsed.Files))
			return false;

		*this = std::move(Parsed);
		return true;
	}

	// Runtime/Online/BuildPatchServices/Private/BuildPatchUtil.cpp: ToMiniUriString.
	template <typename T>
	static std::string ToMiniUriString(const T& Value)
	{
		unsigned char Text[(sizeof(T) + 2) / 3 * 4 + 1];
		EVP_EncodeBlock(Text, reinterpret_cast<const unsigned char*>(&Value), sizeof(T));
		std::string Result(reinterpret_cast<char*>(Text), (sizeof(T) * 8 + 5) / 6); // Drop the padding
		std::replace(Result.begin(), Result.end(), '+', '-');
		std::replace(Result.begin(), Result.end(), '/', '_');
		return Result;
	}

	// Runtime/Online/BuildPatchServices/Private/BuildPatchUtil.cpp: GetChunkNewFilename.
	std::string FManifest::ChunkPath(const FChunkInfo& Chunk) const
	{
		const auto& Id = Chunk.Guid;
		if (FeatureLevel >= EFeatureLevel::ChunksStoredBySecret)
			return std::format("ChunksV5/plain/{:02}/{}_{}.chunk", Chunk.Group, ToMiniUriString(Chunk.Hash), ToMiniUriString(Id));

		const int Version = FeatureLevel < EFeatureLevel::VariableSizeChunksWithoutWindowSizeChunkInfo ? 3
			: FeatureLevel < EFeatureLevel::ChunkEncryptionSupport ? 4 : 5;
		return std::format("ChunksV{}/{:02}/{:016X}_{:08X}{:08X}{:08X}{:08X}.chunk", Version, Chunk.Group,
			Chunk.Hash, uint32_t(Id.A), uint32_t(Id.B), uint32_t(Id.C), uint32_t(Id.D));
	}
}

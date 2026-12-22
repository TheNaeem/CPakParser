module;
#include <algorithm>
#include <array>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <future>
#include <list>
#include <mutex>
#include <span>
#include <thread>
#include <unordered_map>
#include <openssl/sha.h>

module CPakParser.BuildPatch.ChunkStore;
import CPakParser.Compression.Zlib;
import CPakParser.Files.ChunkCache;
import CPakParser.Http;
import CPakParser.Logging;
import CPakParser.Misc.FGuid;
import CPakParser.Serialization.MemoryReader;

namespace BuildPatch
{
	// Runtime/Online/BuildPatchServices/Private/Data/ChunkData.cpp: operator<<(FArchive&, FChunkHeader&) and CheckChunkHash.
	static FChunkStore::FData DecodeChunk(const FChunkInfo& Info, std::span<uint8_t> Bytes)
	{
		constexpr uint32_t ChunkMagic = 0xB1FE3AA2;
		constexpr uint32_t HeaderSizes[] = { 0, 41, 62, 66, 98 }; // By version
		constexpr uint32_t StoresDataSizeUncompressed = 3;
		constexpr uint8_t StoredCompressed = 1;

		FMemoryReader Ar(Bytes.data(), Bytes.size());
		if (!Ar.CanRead(HeaderSizes[1]))
			return nullptr;

		uint32_t Magic, Version, HeaderSize, StoredSize;
		FGuid Guid;
		uint64_t RollingHash;
		uint8_t StoredAs;
		Ar << Magic << Version << HeaderSize << StoredSize << Guid << RollingHash << StoredAs;
		if (Magic != ChunkMagic || !Version || Version >= std::size(HeaderSizes) || HeaderSize < HeaderSizes[Version]
			|| HeaderSize > Bytes.size() || StoredSize != Bytes.size() - HeaderSize || Guid != Info.Guid || StoredAs > StoredCompressed)
			return nullptr;

		uint32_t RawSize = 1 << 20;
		if (Version >= StoresDataSizeUncompressed)
		{
			Ar.SeekCur(sizeof(Info.Sha) + sizeof(uint8_t)); // Hash and hash type. The manifest's hash is used instead.
			Ar << RawSize;
		}
		// A manifest can reference a shorter window than the stored chunk.
		if (RawSize < Info.WindowSize || RawSize > 64u << 20)
			return nullptr;

		auto Data = std::make_shared_for_overwrite<uint8_t[]>(RawSize);
		const auto* Payload = Bytes.data() + HeaderSize;
		if (StoredAs == StoredCompressed)
		{
			if (!Zlib::Decompress(Payload, StoredSize, Data.get(), RawSize))
				return nullptr;
		}
		else
		{
			if (StoredSize != RawSize)
				return nullptr;
			std::copy_n(Payload, RawSize, Data.get());
		}

		std::array<uint8_t, 20> Hash;
		return SHA1(Data.get(), RawSize, Hash.data()) && Hash == Info.Sha ? Data : nullptr;
	}

	// Runtime/Online/BuildPatchServices/Public/BuildPatchSettings.h: CloudDirectories.
	FChunkStore::FChunkStore(FManifest InManifest, FBuildPatchOptions Options)
		: Manifest(std::move(InManifest))
		, CacheDirectory(std::move(Options.CacheDirectory))
		, MemoryCacheSize(Options.MemoryCacheSize)
	{
		if (Options.CloudDirectories.empty() && Manifest.AppName == "FortniteReleaseBuilds")
			Options.CloudDirectories = {
				"https://egs-cloudfront-chunks.epicgamescdn.com/Builds/Fortnite/CloudDir",
				"https://epicgames-download1.akamaized.net/Builds/Fortnite/CloudDir",
				"https://egdownload.fastly-edge.com/Builds/Fortnite/CloudDir"
			};

		for (auto& Url : Options.CloudDirectories)
		{
			if (!FHttp::IsValidBaseUrl(Url))
			{
				LogError("Ignoring invalid cloud directory %s", Url.c_str());
				continue;
			}
			if (!Url.ends_with('/'))
				Url += '/';
			CloudDirectories.push_back(std::move(Url));
		}

		const auto WorkerCount = std::clamp(Options.ParallelDownloads, 1u, 32u);
		Workers.reserve(WorkerCount);
		for (uint32_t Index = 0; Index < WorkerCount; ++Index)
			Workers.emplace_back(&FChunkStore::RunWorker, this);
	}

	// CPakParser abandons queued chunks. Every reader owns the store, so nothing can be waiting on them. No Unreal equivalent.
	FChunkStore::~FChunkStore()
	{
		{
			std::lock_guard Guard(Lock);
			bStopping = true;
		}
		WorkAvailable.notify_all();
		Workers.clear();
	}

	// Runtime/Online/BuildPatchServices/Private/Installer/ChunkSource.h: IChunkSource::Get.
	FChunkStore::FRequest FChunkStore::Request(uint32_t ChunkIndex)
	{
		std::lock_guard Guard(Lock);
		auto [It, bAdded] = Chunks.try_emplace(ChunkIndex);
		auto& Chunk = It->second;
		if (bAdded)
		{
			Chunk.Recency = RecentChunks.end();
			Chunk.Request = Pending.emplace_back(ChunkIndex, std::promise<FData>()).second.get_future().share();
			WorkAvailable.notify_one();
		}
		else if (Chunk.Recency != RecentChunks.end())
			RecentChunks.splice(RecentChunks.end(), RecentChunks, Chunk.Recency);
		return Chunk.Request;
	}

	// CPakParser worker. Buffer holds the encoded chunk and is reused between chunks. No Unreal equivalent.
	void FChunkStore::RunWorker()
	{
		std::vector<uint8_t> Buffer;
		std::unique_lock Guard(Lock);
		for (;;)
		{
			WorkAvailable.wait(Guard, [this] { return bStopping || !Pending.empty(); });
			if (bStopping)
				return;

			auto [ChunkIndex, Result] = std::move(Pending.front());
			Pending.pop_front();
			Guard.unlock();

			FData Data;
			bool bDownloaded = false;
			try
			{
				Data = LoadCached(ChunkIndex, Buffer);
				if (!Data)
				{
					Data = Download(ChunkIndex, Buffer);
					bDownloaded = Data != nullptr;
				}
			}
			catch (const std::exception& Error)
			{
				LogError("Could not load BuildPatch chunk %u: %s", ChunkIndex, Error.what());
			}

			Guard.lock();
			if (Data)
				AddToCache(ChunkIndex);
			else
				Chunks.erase(ChunkIndex); // The next request retries
			Guard.unlock();
			Result.set_value(std::move(Data));

			// The reader already has its data, so it never waits for the disk write.
			if (bDownloaded && !CacheDirectory.empty())
				SaveChunk(CacheDirectory / Manifest.ChunkPath(Manifest.Chunks[ChunkIndex]), Buffer);
			Guard.lock();
		}
	}

	// CPakParser keeps the most recently used chunks within the memory budget. No Unreal equivalent.
	void FChunkStore::AddToCache(uint32_t ChunkIndex)
	{
		Chunks.find(ChunkIndex)->second.Recency = RecentChunks.insert(RecentChunks.end(), ChunkIndex);
		CachedBytes += Manifest.Chunks[ChunkIndex].WindowSize;
		while (CachedBytes > MemoryCacheSize)
		{
			CachedBytes -= Manifest.Chunks[RecentChunks.front()].WindowSize;
			Chunks.erase(RecentChunks.front());
			RecentChunks.pop_front();
		}
	}

	// CPakParser verifies cached chunks like downloaded ones. No Unreal equivalent.
	FChunkStore::FData FChunkStore::LoadCached(uint32_t ChunkIndex, std::vector<uint8_t>& Buffer) const
	{
		if (CacheDirectory.empty())
			return nullptr;

		const auto& Info = Manifest.Chunks[ChunkIndex];
		Buffer.resize(Info.FileSize);
		return LoadChunk(CacheDirectory / Manifest.ChunkPath(Info), Buffer) ? DecodeChunk(Info, Buffer) : nullptr;
	}

	// Runtime/Online/BuildPatchServices/Private/Installer/CloudChunkSource.cpp: try each cloud directory.
	FChunkStore::FData FChunkStore::Download(uint32_t ChunkIndex, std::vector<uint8_t>& Buffer) const
	{
		const auto& Info = Manifest.Chunks[ChunkIndex];
		const auto Path = Manifest.ChunkPath(Info);
		Buffer.resize(Info.FileSize);
		for (const auto& Directory : CloudDirectories)
		{
			if (!FHttp::Get(Directory + Path, Buffer))
				continue;
			if (auto Data = DecodeChunk(Info, Buffer))
				return Data;
			LogWarn("BuildPatch chunk failed verification: %s%s", Directory.c_str(), Path.c_str());
		}
		return nullptr;
	}
}

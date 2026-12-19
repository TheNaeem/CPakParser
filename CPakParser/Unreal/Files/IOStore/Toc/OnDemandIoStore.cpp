module;

#define NOMINMAX
#include <Windows.h>
#include <ShlObj.h>
#include <winhttp.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>
#include "BLAKE3/blake3.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "winhttp.lib")

module CPakParser.IOStore.OnDemand;

import CPakParser.Compression.Oodle;
import CPakParser.Logging;

namespace
{
	// Runtime/Experimental/IoStore/OnDemandCore/Internal/IO/Serialization/OnDemandContainerToc.h: V2 disk records.
	struct FStringEntry { uint32_t Offset, Size; };
	struct FTocHeader
	{
		char Signature[16];
		uint16_t Major, Minor;
		uint32_t Padding;
		uint64_t Timestamp;
		FStringEntry Build, Platform, ChunksDirectory, HostGroup, Compression;
		uint32_t StringBytes, ContainerCount;
	};
	struct FContainerEntry
	{
		uint8_t Guid[16];
		uint64_t Id;
		FStringEntry Name;
		uint32_t HeaderSize, DataOffset, DataSize, ChunkCount, BlockCount, BlockSize, TagCount, TagIndexCount;
		uint8_t TocHash[20];
		uint32_t Flags, FileFlags, PartitionCount;
		uint32_t LookupSize, LookupCount, LookupBits, AttachedCount, AttachedOffset, AttachedSize;
		uint8_t Padding[8];
	};
	struct FPartition { std::array<uint8_t, 20> Hash; uint32_t Size; };
	using FChunkHash = std::array<uint8_t, 12>;
	struct FChunkEntry
	{
		FChunkHash Hash;
		uint32_t Partition, Offset, RawSize, EncodedSize, BlockOffsetOrSize, BlockCountOrHash;
	};
	struct FAttachedChunk { FIoChunkId Id; uint32_t Offset, Size; };
	constexpr uint64_t TocHeaderSize = 128;

	static_assert(sizeof(FTocHeader) == 80 && sizeof(FContainerEntry) == 128 && sizeof(FPartition) == 24
		&& sizeof(FIoChunkId) == 12 && sizeof(FChunkEntry) == 36 && sizeof(FAttachedChunk) == 20);

	// Runtime/Experimental/IoStore/OnDemandCore/Private/Serialization/OnDemandContainerToc.cpp: sorted chunk IDs.
	bool LessChunk(const FIoChunkId& A, const FIoChunkId& B)
	{
		return std::memcmp(A.GetData(), B.GetData(), A.GetSize()) < 0;
	}

	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: host group and chunk directory.
	struct FEndpoint
	{
		std::wstring Host, Path;
		INTERNET_PORT Port = 0;
		bool bSecure = false;
	};

	FEndpoint ParseEndpoint(const std::string& Url)
	{
		if (Url.empty())
			return {};
		const std::wstring WideUrl(Url.begin(), Url.end());
		URL_COMPONENTS Parts{};
		Parts.dwStructSize = sizeof Parts;
		Parts.dwHostNameLength = Parts.dwUrlPathLength = Parts.dwExtraInfoLength = DWORD(-1);
		if (!WinHttpCrackUrl(WideUrl.c_str(), 0, 0, &Parts) || !Parts.dwHostNameLength || Parts.dwExtraInfoLength)
			return {};
		FEndpoint Endpoint;
		Endpoint.Host.assign(Parts.lpszHostName, Parts.dwHostNameLength);
		Endpoint.bSecure = Parts.nScheme == INTERNET_SCHEME_HTTPS;
		if (!Endpoint.bSecure && (Parts.nScheme != INTERNET_SCHEME_HTTP || (Endpoint.Host != L"127.0.0.1" && Endpoint.Host != L"localhost")))
			return {};
		Endpoint.Port = Parts.nPort;
		if (Parts.dwUrlPathLength)
			Endpoint.Path.assign(Parts.lpszUrlPath, Parts.dwUrlPathLength);
		return Endpoint;
	}

	struct FContainer
	{
		std::filesystem::path Toc;
		FEndpoint Endpoint;
		std::vector<FPartition> Partitions;
		std::vector<FIoChunkId> Ids;
		std::vector<FChunkEntry> Chunks;
		std::vector<uint32_t> BlockSizes;
		std::vector<FAttachedChunk> Attached;
		uint64_t AttachedOffset = 0;
		uint32_t AttachedSize = 0;
		uint32_t BlockSize = 0;
		bool bOodle = false;

		const FChunkEntry* Find(const FIoChunkId& Id) const
		{
			const auto It = std::lower_bound(Ids.begin(), Ids.end(), Id, LessChunk);
			return It != Ids.end() && *It == Id ? &Chunks[It - Ids.begin()] : nullptr;
		}
	};

	// Runtime/Experimental/IoStore/OnDemandCore/Internal/IO/GenericHash.h: FHash96.
	template<typename Char, size_t N>
	std::basic_string<Char> Hex(const std::array<uint8_t, N>& Bytes)
	{
		constexpr char Digits[] = "0123456789abcdef";
		std::basic_string<Char> Result(N * 2, '0');
		for (size_t I = 0; I < N; ++I)
		{
			Result[I * 2] = Digits[Bytes[I] >> 4];
			Result[I * 2 + 1] = Digits[Bytes[I] & 15];
		}
		return Result;
	}

	bool VerifyChunk(const FChunkHash& Expected, const uint8_t* Bytes, size_t Size)
	{
		FChunkHash Actual;
		blake3_hasher Hasher;
		blake3_hasher_init(&Hasher);
		blake3_hasher_update(&Hasher, Bytes, Size);
		blake3_hasher_finalize(&Hasher, Actual.data(), Actual.size());
		return Actual == Expected;
	}

	uint64_t AlignBlock(uint64_t Size) { return (Size + 15) & ~uint64_t(15); }

	// CPakParser reads only the requested range from a cache file or manifest. No Unreal equivalent.
	bool ReadFileRange(const std::filesystem::path& File, uint64_t Offset, uint8_t* Data, size_t Size)
	{
		std::ifstream Stream(File, std::ios::binary | std::ios::ate);
		const auto FileSize = Stream.tellg();
		return FileSize >= 0 && Offset <= uint64_t(FileSize) && Size <= uint64_t(FileSize) - Offset
			&& bool(Stream.seekg(Offset).read(reinterpret_cast<char*>(Data), Size));
	}

	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandConfig.cpp: GetInstallCacheDirectory.
	std::filesystem::path FortniteInstallCache()
	{
		PWSTR LocalAppData = nullptr;
		if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DONT_VERIFY | KF_FLAG_NO_PACKAGE_REDIRECTION,
			nullptr, &LocalAppData)))
			return {};
		const std::filesystem::path Path(LocalAppData);
		CoTaskMemFree(LocalAppData);
		return Path / L"FortniteGame/Saved/PersistentDownloadDir/IoStore/InstallCache";
	}

	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandInstallCache.cpp: FCasLocation and FCasJournal::Replay.
	struct FCacheLocation { uint32_t Block, Offset; uint8_t Type; };
	struct FCacheHash
	{
		size_t operator()(const FChunkHash& Hash) const noexcept
		{
			size_t Value;
			std::memcpy(&Value, Hash.data(), sizeof Value);
			return Value;
		}
	};
	using FCacheIndex = std::unordered_map<FChunkHash, FCacheLocation, FCacheHash>;

	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandInstallCache.cpp: FCasSnapshot::Load and FCasState.
	void ReadCacheSnapshot(const std::filesystem::path& Root, FCacheIndex& Index)
	{
		std::ifstream Stream(Root / L"cas.snp", std::ios::binary | std::ios::ate);
		const auto End = Stream.tellg();
		char Header[32], Footer[16];
		if (End < 48 || !Stream.seekg(0).read(Header, sizeof Header)
			|| std::memcmp(Header, "+SNAPSHOTHEADER+", 16)
			|| !Stream.seekg(End - std::streamoff(sizeof Footer)).read(Footer, sizeof Footer)
			|| std::memcmp(Footer, "+SNAPSHOTFOOTER+", 16))
			return;
		uint32_t Version;
		std::memcpy(&Version, Header + 16, sizeof Version);
		if (Version < 1 || Version > 11)
			return;

		Stream.seekg(sizeof Header);
		const auto Read = [&Stream](auto& Value)
		{
			return bool(Stream.read(reinterpret_cast<char*>(&Value), sizeof Value));
		};
		const auto Skip = [&](uint64_t Size)
		{
			const auto Remaining = End - std::streamoff(sizeof Footer) - Stream.tellg();
			return Remaining >= 0 && Size <= uint64_t(Remaining) && bool(Stream.seekg(Size, std::ios::cur));
		};
		const auto SkipArray = [&](size_t ElementSize)
		{
			uint32_t Count;
			return Read(Count) && Skip(uint64_t(Count) * ElementSize);
		};

		uint32_t Stores = 1;
		if (Version >= 5 && (!Read(Stores) || Stores > 4))
			return;
		FCacheIndex Snapshot;
		for (uint32_t Store = 0; Store < Stores; ++Store)
		{
			if (!SkipArray(4 + (Version < 7 ? 8 : 0) + (Version >= 2 ? 8 : 0)))
				return;
			struct FLocation { FChunkHash Hash; uint32_t Block, Offset; };
			static_assert(sizeof(FLocation) == 20);
			const auto Remaining = End - std::streamoff(sizeof Footer) - Stream.tellg();
			uint32_t Count;
			if (Remaining < 4 || !Read(Count) || Count > uint64_t(Remaining - 4) / sizeof(FLocation))
				return;
			std::vector<FLocation> Locations(Count);
			if (!Stream.read(reinterpret_cast<char*>(Locations.data()), Locations.size() * sizeof(FLocation))
				|| (Version >= 6 && !SkipArray(14)) || !Skip(4))
				return;
			uint8_t Type = 0;
			if ((Version >= 5 && (!Read(Type) || Type >= 4))
				|| (Version >= 10 && !Skip(8)) || (Version >= 11 && !Skip(8)))
				return;
			for (const auto& Location : Locations)
				if (Location.Block && Location.Offset != UINT32_MAX)
					Snapshot.insert_or_assign(Location.Hash, FCacheLocation{Location.Block, Location.Offset, Type});
		}
		if (Stream.tellg() == End - std::streamoff(sizeof Footer))
			Index = std::move(Snapshot);
	}

	void ReadCacheJournal(const std::filesystem::path& Root, FCacheIndex& Index)
	{
		struct FRecord
		{
			uint8_t Kind, Type;
			uint16_t Metadata;
			uint32_t Block, Offset;
			FChunkHash Hash;
		};
		static_assert(sizeof(FRecord) == 24);

		std::ifstream Stream(Root / L"cas.jrn", std::ios::binary | std::ios::ate);
		const auto End = Stream.tellg();
		if (End < 48 || (End - std::streamoff(48)) % sizeof(FRecord))
			return;
		char Header[32], Footer[16];
		// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandInstallCache.cpp: FCasJournal::Replay.
		if (!Stream.seekg(0).read(Header, sizeof Header))
			return;
		uint32_t Version;
		std::memcpy(&Version, Header + 16, sizeof Version);
		if (std::memcmp(Header, "CASJOURNALHEADER", 16) || Version < 1 || Version > 8
			|| !Stream.seekg(End - std::streamoff(16)).read(Footer, sizeof Footer)
			|| std::memcmp(Footer, "CASJOURNALFOOTER", 16))
			return;
		Stream.seekg(sizeof Header);
		for (auto Pos = std::streamoff(sizeof Header); Pos < End - std::streamoff(sizeof Footer); Pos += sizeof(FRecord))
		{
			FRecord Record;
			if (!Stream.read(reinterpret_cast<char*>(&Record), sizeof Record))
				break;
			if (Record.Kind == 1)
			{
				if (Record.Block && Record.Offset != UINT32_MAX)
					Index.insert_or_assign(Record.Hash, FCacheLocation{Record.Block, Record.Offset, Record.Type});
				else
					Index.erase(Record.Hash);
			}
			else if (Record.Kind == 3)
				std::erase_if(Index, [&](const auto& Item) { return Item.second.Block == Record.Block && Item.second.Type == Record.Type; });
			else if (Record.Kind == 5)
			{
				Index.clear();
				break;
			}
		}
	}

	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandInstallCache.cpp: FCas::GetBlockFilename.
	std::filesystem::path CacheBlockPath(const std::filesystem::path& Root, const FCacheLocation& Location)
	{
		static constexpr const wchar_t* Directories[] = {L"blocks", L"mmap", L"gfp", L"gfpshared"};
		if (Location.Type >= std::size(Directories))
			return {};
		const std::array<uint8_t, 4> Block = {uint8_t(Location.Block >> 24), uint8_t(Location.Block >> 16),
			uint8_t(Location.Block >> 8), uint8_t(Location.Block)};
		return Root / Directories[Location.Type] / (Hex<wchar_t>(Block) + L".ucas");
	}

	// CPakParser keeps its downloaded chunks in separate files. No Unreal equivalent.
	void SaveChunk(const std::filesystem::path& File, std::span<const uint8_t> Data)
	{
		const auto Directory = File.parent_path();
		wchar_t Temp[MAX_PATH];
		if (!GetTempFileNameW(Directory.c_str(), L"cpi", 0, Temp))
		{
			std::error_code Error;
			if (!std::filesystem::create_directories(Directory, Error)
				&& (Error || !std::filesystem::is_directory(Directory, Error)))
				return;
			if (!GetTempFileNameW(Directory.c_str(), L"cpi", 0, Temp))
				return;
		}
		std::ofstream Stream(std::filesystem::path(Temp), std::ios::binary);
		Stream.write(reinterpret_cast<const char*>(Data.data()), Data.size());
		Stream.close();
		if (!Stream || !MoveFileExW(Temp, File.c_str(), MOVEFILE_REPLACE_EXISTING))
			DeleteFileW(Temp);
	}

	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandContentInstaller.cpp: issue a partition range request.
	bool FetchRange(const FEndpoint& Endpoint, const FPartition& Partition, uint64_t Offset, std::span<uint8_t> Data)
	{
		using FHttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
		static const FHttpHandle Session(WinHttpOpen(L"CPakParser", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
			WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), WinHttpCloseHandle);
		if (!Session)
			return false;
		const FHttpHandle Connection(WinHttpConnect(Session.get(), Endpoint.Host.c_str(), Endpoint.Port, 0), WinHttpCloseHandle);
		if (!Connection)
			return false;
		const auto Hash = Hex<wchar_t>(Partition.Hash);
		auto Object = Endpoint.Path;
		Object.append(L"/").append(Hash, 0, 2).append(L"/").append(Hash).append(L".iopart");
		const FHttpHandle Request(WinHttpOpenRequest(Connection.get(), L"GET", Object.c_str(), nullptr,
			WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, Endpoint.bSecure ? WINHTTP_FLAG_SECURE : 0), WinHttpCloseHandle);
		if (!Request)
			return false;
		WinHttpSetTimeouts(Request.get(), 5000, 5000, 10000, 10000);
		const auto Range = std::to_wstring(Offset) + L"-" + std::to_wstring(Offset + Data.size() - 1);
		const auto Header = L"Range: bytes=" + Range + L"\r\n";
		if (!WinHttpSendRequest(Request.get(), Header.c_str(), DWORD(Header.size()),
			WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(Request.get(), nullptr))
			return false;

		DWORD Status = 0, StatusSize = sizeof Status;
		wchar_t ContentRange[128]{};
		DWORD RangeSize = sizeof ContentRange;
		if (!WinHttpQueryHeaders(Request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
			WINHTTP_HEADER_NAME_BY_INDEX, &Status, &StatusSize, WINHTTP_NO_HEADER_INDEX) || Status != 206
			|| !WinHttpQueryHeaders(Request.get(), WINHTTP_QUERY_CONTENT_RANGE, WINHTTP_HEADER_NAME_BY_INDEX,
				ContentRange, &RangeSize, WINHTTP_NO_HEADER_INDEX)
			|| ContentRange != L"bytes " + Range + L"/" + std::to_wstring(Partition.Size))
			return false;

		size_t Read = 0;
		while (Read < Data.size())
		{
			DWORD Count;
			if (!WinHttpReadData(Request.get(), Data.data() + Read, DWORD(Data.size() - Read), &Count) || !Count)
				return false;
			Read += Count;
		}
		uint8_t Extra;
		DWORD Count;
		return WinHttpReadData(Request.get(), &Extra, 1, &Count) && Count == 0;
	}
}

struct FOnDemandIoStore::FState
{
	std::filesystem::path Cache, FortniteCache;
	FCacheIndex NativeIndex;
	std::string HostOverride;
	std::vector<FContainer> Containers;
};

// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandConfig.cpp: local install cache location.
FOnDemandIoStore::FOnDemandIoStore(bool bCaching, const std::filesystem::path& CacheOverride, std::string HostOverride)
	: State(std::make_unique<FState>())
{
	State->HostOverride = std::move(HostOverride);
	while (State->HostOverride.ends_with('/'))
		State->HostOverride.pop_back();
	if (!bCaching)
		return;

	std::error_code Error;
	if (CacheOverride.empty())
		State->FortniteCache = FortniteInstallCache();
	if (!State->FortniteCache.empty() && std::filesystem::is_directory(State->FortniteCache, Error))
	{
		ReadCacheSnapshot(State->FortniteCache, State->NativeIndex);
		ReadCacheJournal(State->FortniteCache, State->NativeIndex);
	}
	else
		State->FortniteCache.clear();

	const auto CachePath = !CacheOverride.empty() ? CacheOverride
		: State->FortniteCache.empty() ? std::filesystem::path(L"IoCache") : State->FortniteCache / L"CPakParser";
	Error.clear();
	State->Cache = std::filesystem::absolute(CachePath, Error);
	if (Error)
		State->Cache.clear();
	else if (State->FortniteCache.empty() || !CacheOverride.empty())
		std::filesystem::create_directories(State->Cache, Error);
}

FOnDemandIoStore::~FOnDemandIoStore() = default;

// Runtime/Experimental/IoStore/OnDemandCore/Private/Serialization/OnDemandContainerToc.cpp: V2 reader.
bool FOnDemandIoStore::Mount(const std::filesystem::path& Path)
{
	constexpr char Signature[] = "UE ON-DEMAND TOC";
	std::ifstream Ar(Path, std::ios::binary | std::ios::ate);
	const auto Size = Ar.tellg();
	FTocHeader Header;
	char Footer[16];
	if (Size < std::streamoff(TocHeaderSize + sizeof Footer)
		|| !Ar.seekg(0).read(reinterpret_cast<char*>(&Header), sizeof Header)
		|| std::memcmp(Header.Signature, Signature, 16) || Header.Major != 1 || Header.Minor != 2
		|| !Ar.seekg(Size - std::streamoff(sizeof Footer)).read(Footer, sizeof Footer)
		|| std::memcmp(Footer, Signature, 16))
		return false;

	const auto DataEnd = uint64_t(Size) - sizeof Footer;
	const uint64_t DataStart = TocHeaderSize + Header.StringBytes + uint64_t(Header.ContainerCount) * sizeof(FContainerEntry);
	if (DataStart > DataEnd)
		return false;

	std::string Strings(Header.StringBytes, '\0');
	std::vector<FContainerEntry> Entries(Header.ContainerCount);
	if (!Ar.seekg(TocHeaderSize).read(Strings.data(), Strings.size())
		|| !Ar.read(reinterpret_cast<char*>(Entries.data()), Entries.size() * sizeof(FContainerEntry)))
		return false;
	const auto GetString = [&](FStringEntry Entry)
	{
		if (Entry.Offset > Strings.size() || Entry.Size > Strings.size() - Entry.Offset)
			return std::string{};
		return Strings.substr(Entry.Offset, Entry.Size);
	};
	const auto Compression = GetString(Header.Compression);
	if (Compression != "Oodle" && Compression != "None" && !Compression.empty())
		return false;
	auto ChunksDirectory = GetString(Header.ChunksDirectory);
	if (!ChunksDirectory.empty() && ChunksDirectory.front() != '/')
		ChunksDirectory.insert(ChunksDirectory.begin(), '/');
	if (ChunksDirectory.ends_with('/'))
		ChunksDirectory.pop_back();
	ChunksDirectory += "/chunks";
	const auto HostGroup = GetString(Header.HostGroup);
	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: set the chunk URL at mount.
	auto Endpoint = ParseEndpoint(!State->HostOverride.empty() ? State->HostOverride
		: HostGroup == "BPS" ? "https://egdownload.fastly-edge.com" : "");
	Endpoint.Path.append(ChunksDirectory.begin(), ChunksDirectory.end());
	const auto ReadArray = [&Ar](auto& Array, uint32_t Count)
	{
		Array.resize(Count);
		return bool(Ar.read(reinterpret_cast<char*>(Array.data()), Array.size() * sizeof(Array[0])));
	};

	std::vector<FContainer> Containers;
	for (const auto& Entry : Entries)
	{
		// FOnDemandContainerEntryFlags and EIoContainerFlags. Current Fortnite IAD/IAS payloads are unencrypted.
		if (!(Entry.Flags & 3) || (Entry.FileFlags & 2))
			continue;
		const auto Start = DataStart + Entry.DataOffset;
		const auto TableBytes = uint64_t(Entry.PartitionCount) * sizeof(FPartition)
			+ uint64_t(Entry.ChunkCount) * (sizeof(FIoChunkId) + sizeof(FChunkEntry))
			+ uint64_t(Entry.BlockCount) * (2 * sizeof(uint32_t))
			+ uint64_t(Entry.TagCount) * 16 + uint64_t(Entry.TagIndexCount) * sizeof(uint32_t);
		if (Start > DataEnd || Entry.DataSize > DataEnd - Start || Entry.HeaderSize > Entry.DataSize
			|| TableBytes > Entry.DataSize - Entry.HeaderSize || !Entry.BlockSize || Entry.BlockSize > INT32_MAX)
			return false;

		auto& Container = Containers.emplace_back();
		Container.Endpoint = Endpoint;
		Container.bOodle = Compression == "Oodle";
		Container.BlockSize = Entry.BlockSize;
		if (!Ar.seekg(Start) || !ReadArray(Container.Partitions, Entry.PartitionCount)
			|| !ReadArray(Container.Ids, Entry.ChunkCount) || !ReadArray(Container.Chunks, Entry.ChunkCount)
			|| !ReadArray(Container.BlockSizes, Entry.BlockCount)
			|| !std::is_sorted(Container.Ids.begin(), Container.Ids.end(), LessChunk))
			return false;

		if (Entry.AttachedCount)
		{
			// Runtime/Experimental/IoStore/OnDemandCore/Private/Serialization/OnDemandContainerToc.cpp: attachment table.
			Container.Toc = Path;
			Container.AttachedOffset = DataStart + Entry.AttachedOffset;
			Container.AttachedSize = Entry.AttachedSize;
			if (Container.AttachedOffset > DataEnd || Entry.AttachedSize > DataEnd - Container.AttachedOffset
				|| uint64_t(Entry.AttachedCount) * sizeof(FAttachedChunk) > Entry.AttachedSize
				|| !Ar.seekg(Container.AttachedOffset) || !ReadArray(Container.Attached, Entry.AttachedCount)
				|| !std::is_sorted(Container.Attached.begin(), Container.Attached.end(),
					[](const FAttachedChunk& A, const FAttachedChunk& B) { return LessChunk(A.Id, B.Id); }))
				return false;
		}
	}

	if (Containers.empty())
		return false;
	for (auto& Container : Containers)
		State->Containers.push_back(std::move(Container));
	return true;
}

// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: index lookup without reading chunk data.
uint32_t FOnDemandIoStore::GetChunkSize(const FIoChunkId& Id) const
{
	for (auto It = State->Containers.rbegin(); It != State->Containers.rend(); ++It)
		if (const auto* Chunk = It->Find(Id))
			return Chunk->RawSize;
	return 0;
}

// Runtime/Core/Private/IO/IoChunkEncoding.cpp: decode 16-byte-aligned blocks into the requested raw range.
bool FOnDemandIoStore::Read(const FIoChunkId& Id, uint64_t Offset, uint64_t Size, uint8_t* Out) const
{
	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: prefer the newest matching container.
	uint32_t ExpectedChunkSize = 0;
	for (auto It = State->Containers.rbegin(); It != State->Containers.rend(); ++It)
	{
		const auto& Container = *It;
		const auto* Chunk = Container.Find(Id);
		if (!Chunk)
			continue;
		if (!ExpectedChunkSize)
		{
			ExpectedChunkSize = Chunk->RawSize;
			if (Offset > ExpectedChunkSize || Size > ExpectedChunkSize - Offset)
				return false;
		}
		if (Chunk->RawSize != ExpectedChunkSize)
			continue;
		if (!Size)
			return true;

		const bool bMultiple = (Chunk->BlockOffsetOrSize >> 31) != 0;
		const uint32_t BlockIndex = Chunk->BlockOffsetOrSize & 0x7fffffff;
		const uint32_t BlockCount = bMultiple ? Chunk->BlockCountOrHash : 1;
		if (BlockCount != (uint64_t(Chunk->RawSize) + Container.BlockSize - 1) / Container.BlockSize
			|| (bMultiple && (BlockIndex > Container.BlockSizes.size() || BlockCount > Container.BlockSizes.size() - BlockIndex)))
			continue;
		const auto EncodedSize = [&](uint32_t Block)
		{
			return bMultiple ? Container.BlockSizes[BlockIndex + Block] : BlockIndex;
		};
		const uint64_t DiskSize = AlignBlock(Chunk->EncodedSize);
		uint64_t BlockBytes = 0;
		for (uint32_t Block = 0; Block < BlockCount; ++Block)
			BlockBytes += AlignBlock(EncodedSize(Block));
		if (!DiskSize || DiskSize != BlockBytes || DiskSize > UINT32_MAX)
			continue;

		// CPakParser fills the entire buffer before it hashes or decodes a chunk. No Unreal equivalent.
		const auto Bytes = std::make_unique_for_overwrite<uint8_t[]>(DiskSize);
		const std::span<uint8_t> Encoded(Bytes.get(), DiskSize);
		const auto ReadVerified = [&](const std::filesystem::path& File, uint64_t Start)
		{
			return !File.empty() && ReadFileRange(File, Start, Encoded.data(), Encoded.size())
				&& VerifyChunk(Chunk->Hash, Encoded.data(), Encoded.size());
		};
		bool bRead = false;
		// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandInstallCache.cpp: Resolve and ResolveFromCas.
		const auto Attached = std::lower_bound(Container.Attached.begin(), Container.Attached.end(), Id,
			[](const FAttachedChunk& Item, const FIoChunkId& Value) { return LessChunk(Item.Id, Value); });
		if (Attached != Container.Attached.end() && Attached->Id == Id && Attached->Size == DiskSize
			&& Attached->Offset >= Container.Attached.size() * sizeof(FAttachedChunk)
			&& Attached->Offset <= Container.AttachedSize && DiskSize <= Container.AttachedSize - Attached->Offset)
			bRead = ReadVerified(Container.Toc, Container.AttachedOffset + Attached->Offset);
		if (!bRead)
		{
			const auto Native = State->NativeIndex.find(Chunk->Hash);
			if (Native != State->NativeIndex.end())
				bRead = ReadVerified(CacheBlockPath(State->FortniteCache, Native->second), Native->second.Offset);
		}
		std::filesystem::path CacheFile;
		if (!bRead && !State->Cache.empty())
		{
			CacheFile = State->Cache / Hex<wchar_t>(Chunk->Hash);
			bRead = ReadVerified(CacheFile, 0);
		}

		if (!bRead && Chunk->Partition < Container.Partitions.size() && !Container.Endpoint.Host.empty())
		{
			const auto& Partition = Container.Partitions[Chunk->Partition];
			if (Chunk->Offset <= Partition.Size && DiskSize <= Partition.Size - Chunk->Offset)
			{
				bRead = FetchRange(Container.Endpoint, Partition, Chunk->Offset, Encoded)
					&& VerifyChunk(Chunk->Hash, Encoded.data(), Encoded.size());
				if (bRead && !CacheFile.empty())
					SaveChunk(CacheFile, Encoded);
			}
		}
		if (!bRead)
			continue;

		uint64_t EncodedOffset = 0;
		std::unique_ptr<uint8_t[]> Partial;
		for (uint32_t Block = 0; Block < BlockCount; ++Block)
		{
			const auto Start = uint64_t(Block) * Container.BlockSize;
			const auto RawSize = std::min<uint64_t>(Container.BlockSize, Chunk->RawSize - Start);
			const auto Compressed = EncodedSize(Block);
			const auto* Source = Encoded.data() + EncodedOffset;
			EncodedOffset += AlignBlock(Compressed);
			const auto Begin = std::max(Offset, Start);
			const auto End = std::min(Offset + Size, Start + RawSize);
			if (Begin >= End)
				continue;
			if (Compressed == RawSize)
				std::memcpy(Out + Begin - Offset, Source + Begin - Start, End - Begin);
			else if (Compressed == 0 || Compressed > RawSize || !Container.bOodle)
				return false;
			else if (End - Begin == RawSize)
			{
				if (!Oodle::Decompress(Source, Compressed, Out + Begin - Offset, RawSize))
					return false;
			}
			else
			{
				// Runtime/Core/Private/IO/IoChunkEncoding.cpp: only a partial output block needs scratch space.
				if (!Partial)
					Partial = std::make_unique_for_overwrite<uint8_t[]>(RawSize);
				if (!Oodle::Decompress(Source, Compressed, Partial.get(), RawSize))
					return false;
				std::memcpy(Out + Begin - Offset, Partial.get() + Begin - Start, End - Begin);
			}
		}
		return true;
	}
	return false;
}

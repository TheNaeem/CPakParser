export module CPakParser.IOStore.OnDemand;

import CPakParser.IOStore.ChunkId;
import CPakParser.Files.Provider;
import <memory>;
import <string>;
import <filesystem>;
import <cstdint>;

// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: manifest lookup and on-demand reads.
export class FOnDemandIoStore
{
public:
	FOnDemandIoStore(std::shared_ptr<IFileProvider> Provider, bool bCaching, const std::filesystem::path& CacheOverride, std::string HostOverride);
	~FOnDemandIoStore();

	bool Mount(const std::string& Path); // True if the TOC is already mounted
	uint32_t GetChunkSize(const FIoChunkId& Id) const;
	bool Read(const FIoChunkId& Id, uint64_t Offset, uint64_t Size, uint8_t* Out) const;

private:
	struct FState;
	std::unique_ptr<FState> State;
};

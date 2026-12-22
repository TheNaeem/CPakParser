module;
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <future>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

export module CPakParser.BuildPatch.ChunkStore;
export import CPakParser.BuildPatch.Manifest;

// CPakParser download policy for manifest readers. No Unreal equivalent.
export struct FBuildPatchOptions
{
	std::vector<std::string> CloudDirectories;
	std::string CacheDirectory = "BuildPatchCache"; // Empty disables the disk cache
	size_t MemoryCacheSize = 256 << 20; // Decoded bytes kept for later reads
	uint32_t ParallelDownloads = 8;
};

export namespace BuildPatch
{
	// Runtime/Online/BuildPatchServices/Private/Installer/ChunkStore.h: IChunkStore.
	// Worker threads load chunks from disk or the cloud, and callers asking for the same chunk share one request.
	class FChunkStore
	{
	public:

		using FData = std::shared_ptr<const uint8_t[]>; // Null when the chunk could not be loaded
		using FRequest = std::shared_future<FData>;

		FChunkStore(FManifest InManifest, FBuildPatchOptions Options);
		~FChunkStore();

		const FManifest& GetManifest() const { return Manifest; }
		FRequest Request(uint32_t ChunkIndex);

	private:

		struct FCachedChunk
		{
			FRequest Request;
			std::list<uint32_t>::iterator Recency; // RecentChunks.end() while the chunk is loading
		};

		void RunWorker();
		FData LoadCached(uint32_t ChunkIndex, std::vector<uint8_t>& Buffer) const;
		FData Download(uint32_t ChunkIndex, std::vector<uint8_t>& Buffer) const;
		void AddToCache(uint32_t ChunkIndex);

		const FManifest Manifest;
		std::vector<std::string> CloudDirectories;
		const std::filesystem::path CacheDirectory;
		const size_t MemoryCacheSize;

		std::mutex Lock;
		std::condition_variable WorkAvailable;
		bool bStopping = false;
		std::deque<std::pair<uint32_t, std::promise<FData>>> Pending;
		std::unordered_map<uint32_t, FCachedChunk> Chunks;
		std::list<uint32_t> RecentChunks; // Most recently used last
		size_t CachedBytes = 0;
		std::vector<std::jthread> Workers;
	};
}

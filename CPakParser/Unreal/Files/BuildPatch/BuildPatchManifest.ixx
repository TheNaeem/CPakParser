module;
#include <array>
#include <span>
#include <string>
#include <vector>

export module CPakParser.BuildPatch.Manifest;
import CPakParser.Misc.FGuid;

export namespace BuildPatch
{
	// Runtime/Online/BuildPatchServices/Public/BuildPatchFeatureLevel.h: EFeatureLevel. Only the levels that change parsing.
	enum class EFeatureLevel : uint32_t
	{
		StoredAsBinaryData = 14,
		VariableSizeChunksWithoutWindowSizeChunkInfo = 15,
		ChunkEncryptionSupport = 22,
		ChunksStoredBySecret = 23,
		Latest = 24
	};

	// Runtime/Online/BuildPatchServices/Private/Data/ChunkData.h: FChunkInfo.
	struct FChunkInfo
	{
		FGuid Guid;
		uint64_t Hash;
		std::array<uint8_t, 20> Sha;
		uint8_t Group;
		uint32_t WindowSize;
		uint64_t FileSize;
	};

	// Runtime/Online/BuildPatchServices/Private/Data/ChunkData.h: FChunkPart.
	struct FChunkPart
	{
		int64_t FileOffset;
		uint32_t ChunkIndex, Offset, Size;
	};

	// Runtime/Online/BuildPatchServices/Private/Data/ManifestData.h: FFileManifest.
	struct FFileManifest
	{
		std::string Name;
		int64_t Size = 0;
		std::vector<FChunkPart> Parts;
	};

	// Runtime/Online/BuildPatchServices/Private/BuildPatchManifest.h: FBuildPatchAppManifest.
	struct FManifest
	{
		EFeatureLevel FeatureLevel = EFeatureLevel::Latest;
		std::string AppName;
		std::vector<FChunkInfo> Chunks;
		std::vector<FFileManifest> Files;

		bool Read(std::span<const uint8_t> Bytes);
		std::string ChunkPath(const FChunkInfo& Chunk) const;
	};
}

module;
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

export module CPakParser.BuildPatch.Provider;
export import CPakParser.Files.Provider;
export import CPakParser.BuildPatch.ChunkStore;

// Runtime/Online/BuildPatchServices/Public/Interfaces/IBuildManifest.h: IBuildManifest.
export class FBuildPatchProvider final : public IFileProvider
{
public:

	explicit FBuildPatchProvider(std::span<const uint8_t> ManifestBytes, FBuildPatchOptions Options = {});

	bool IsValid() const override { return Store != nullptr; }
	std::vector<std::string> GetFiles() const override;
	std::string ResolvePath(const std::string& Path) const override;
	FUniqueAr OpenRead(const std::string& Path) const override;

private:

	const BuildPatch::FFileManifest* FindFile(std::string Path) const;

	std::shared_ptr<BuildPatch::FChunkStore> Store;
	// Full paths and unique filenames. The keys point into the store's manifest, and an ambiguous filename maps to null.
	std::unordered_map<std::string_view, const BuildPatch::FFileManifest*> Files;
};

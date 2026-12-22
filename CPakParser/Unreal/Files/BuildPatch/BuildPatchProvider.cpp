module;
#include <algorithm>
#include <array>
#include <cstring>
#include <future>

module CPakParser.BuildPatch.Provider;
import CPakParser.Logging;

namespace BuildPatch
{
	// Runtime/Online/BuildPatchServices/Private/BuildPatchFileConstructor.cpp: assemble file bytes from chunk parts.
	class FBuildPatchReader final : public FArchive
	{
	public:

		FBuildPatchReader(std::shared_ptr<FChunkStore> InStore, const FFileManifest& InFile)
			: Store(std::move(InStore)), File(InFile)
		{
		}

		bool IsValid() override { return bValid; }
		int64_t TotalSize() override { return File.Size; }
		int64_t Tell() override { return Position; }

		void Seek(int64_t InPos) override
		{
			bValid = InPos >= 0 && InPos <= File.Size;
			if (bValid)
				Position = InPos;
		}

		void Serialize(void* V, int64_t Length) override
		{
			if (!bValid || Length < 0 || Length > File.Size - Position)
			{
				bValid = false;
				return;
			}

			// Small sequential reads, such as header fields, mostly stay inside the last chunk.
			auto* Out = static_cast<uint8_t*>(V);
			if (LastPart && Position >= LastPart->FileOffset && Position + Length <= LastPart->FileOffset + LastPart->Size)
			{
				if (const auto Data = LastData.lock())
				{
					CopyPart(*LastPart, Data.get(), Out, Length);
					return;
				}
			}
			if (Length)
				bValid = ReadParts(Out, Length);
		}

	private:

		void CopyPart(const FChunkPart& Part, const uint8_t* Data, uint8_t* Out, int64_t Length)
		{
			std::memcpy(Out, Data + Part.Offset + (Position - Part.FileOffset), Length);
			Position += Length;
		}

		// Keeps a window of requests in flight ahead of the copy, so large reads download in parallel with bounded memory.
		bool ReadParts(uint8_t* Out, int64_t Length)
		{
			constexpr size_t WindowSize = 32;
			std::array<FChunkStore::FRequest, WindowSize> Window;

			const auto End = Position + Length;
			auto Index = size_t(std::upper_bound(File.Parts.begin(), File.Parts.end(), Position,
				[](int64_t Offset, const FChunkPart& Part) { return Offset < Part.FileOffset; }) - File.Parts.begin()) - 1;

			for (auto Next = Index; Position < End; ++Index)
			{
				for (; Next < Index + WindowSize && Next < File.Parts.size() && File.Parts[Next].FileOffset < End; ++Next)
					Window[Next % WindowSize] = Store->Request(File.Parts[Next].ChunkIndex);

				const auto& Part = File.Parts[Index];
				const auto& Data = Window[Index % WindowSize].get();
				if (!Data)
				{
					LogError("BuildPatch chunk %u is unavailable for %s", Part.ChunkIndex, File.Name.c_str());
					return false;
				}

				const auto Size = std::min(End, Part.FileOffset + Part.Size) - Position;
				CopyPart(Part, Data.get(), Out, Size);
				Out += Size;
				LastPart = &Part;
				LastData = Data;
			}
			return true;
		}

		std::shared_ptr<FChunkStore> Store;
		const FFileManifest& File; // Owned by Store
		int64_t Position = 0;
		bool bValid = true;
		const FChunkPart* LastPart = nullptr;
		std::weak_ptr<const uint8_t[]> LastData; // Weak so idle readers don't hold chunks past the cache budget
	};
}

// Runtime/Online/BuildPatchServices/Private/BuildPatchManifest.cpp: FBuildPatchAppManifest::InitLookups.
FBuildPatchProvider::FBuildPatchProvider(std::span<const uint8_t> ManifestBytes, FBuildPatchOptions Options)
{
	BuildPatch::FManifest Manifest;
	if (!Manifest.Read(ManifestBytes))
	{
		LogError("Unsupported or corrupt BuildPatch manifest");
		return;
	}
	Store = std::make_shared<BuildPatch::FChunkStore>(std::move(Manifest), std::move(Options));

	const auto& ManifestFiles = Store->GetManifest().Files;
	Files.reserve(ManifestFiles.size() * 2);
	for (const auto& File : ManifestFiles)
		Files.emplace(File.Name, &File);
	for (const auto& File : ManifestFiles)
	{
		const auto Slash = File.Name.rfind('/');
		if (Slash == std::string::npos)
			continue;
		auto [It, bAdded] = Files.try_emplace(std::string_view(File.Name).substr(Slash + 1), &File);
		if (!bAdded && It->second && It->second->Name != It->first) // A root file keeps its own name
			It->second = nullptr;
	}
}

// Runtime/Online/BuildPatchServices/Public/Interfaces/IBuildManifest.h: GetBuildFileList.
std::vector<std::string> FBuildPatchProvider::GetFiles() const
{
	std::vector<std::string> Paths;
	if (!Store)
		return Paths;

	Paths.reserve(Store->GetManifest().Files.size());
	for (const auto& File : Store->GetManifest().Files)
		Paths.push_back(File.Name);
	return Paths;
}

// Runtime/Online/BuildPatchServices/Private/BuildPatchManifest.cpp: FBuildPatchAppManifest::GetFileManifest.
const BuildPatch::FFileManifest* FBuildPatchProvider::FindFile(std::string Path) const
{
	std::replace(Path.begin(), Path.end(), '\\', '/');
	const auto It = Files.find(Path);
	return It == Files.end() ? nullptr : It->second;
}

// CPakParser expands a unique filename to its manifest path. No Unreal equivalent.
std::string FBuildPatchProvider::ResolvePath(const std::string& Path) const
{
	const auto* File = FindFile(Path);
	return File ? File->Name : std::string();
}

// Runtime/Core/Public/GenericPlatform/GenericPlatformFile.h: IPlatformFile::OpenRead.
FUniqueAr FBuildPatchProvider::OpenRead(const std::string& Path) const
{
	const auto* File = FindFile(Path);
	return File ? std::make_unique<BuildPatch::FBuildPatchReader>(Store, *File) : nullptr;
}

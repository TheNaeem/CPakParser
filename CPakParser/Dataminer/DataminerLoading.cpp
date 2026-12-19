module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <future>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Dataminer;

import CPakParser.Core.GlobalContext;
import CPakParser.Core;
import CPakParser.Files.SerializableFile;
import CPakParser.Logging;
// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: resolve export-bundle chunks by package ID.
import CPakParser.IOStore.OnDemand;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.Package.Id;
import CPakParser.Serialization.MemoryReader;

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: read the export bundle from the selected backend.
static TObjectPtr<UTexture2D> ReadIoTexture(const TSharedPtr<GContext>& Context, FIoChunkId Chunk, const std::string& Name,
	const TSharedPtr<FIoStoreReader>& Source, FIoOffsetAndLength Range, uint32_t OnDemandSize = 0)
{
	TUniquePtr<uint8_t[]> LocalBytes;
	TSharedPtr<std::vector<uint8_t>> OnDemandBytes;
	uint8_t* Bytes;
	uint64_t Size;
	if (Source)
	{
		LocalBytes = Source->Read(Range);
		if (!LocalBytes)
			return nullptr;
		Bytes = LocalBytes.get();
		Size = Range.GetLength();
	}
	else
	{
		OnDemandBytes = std::make_shared<std::vector<uint8_t>>(OnDemandSize);
		Bytes = OnDemandBytes->data();
		Size = OnDemandSize;
		if (!Context->OnDemandStore->Read(Chunk, 0, Size, Bytes))
			return nullptr;
	}
	FMemoryReader Reader(Bytes, Size);
	FExportState State;
	State.TargetObject = std::make_shared<UTexture2D>();
	State.TargetObjectName = Name;
	State.LoadTargetOnly = true;
	auto Package = FIoStoreToc::CreateZenPackage(Reader, Context, State, Chunk, Source, Range, std::move(OnDemandBytes));
	return Package ? Package->GetExportByName(Name).As<UTexture2D>() : nullptr;
}

// Runtime/Engine/Private/StreamableManager.cpp: resolve an on-demand soft path when the caller needs it.
class FDeferredTexture2D final : public UTexture2D
{
public:
	FDeferredTexture2D(TSharedPtr<GContext> InContext, FIoChunkId InChunk, uint32_t InSize, std::string InName)
		: Context(std::move(InContext)), Chunk(InChunk), Size(InSize)
	{
		Name = std::move(InName);
	}

	std::vector<uint8_t> Decode() const override
	{
		auto Texture = Resolve();
		return Texture ? Texture->Decode() : std::vector<uint8_t>{};
	}

	std::vector<uint8_t> DecodeMip(size_t MipIndex) const override
	{
		auto Texture = Resolve();
		return Texture ? Texture->DecodeMip(MipIndex) : std::vector<uint8_t>{};
	}

private:
	TObjectPtr<UTexture2D> Resolve() const
	{
		std::lock_guard Lock(ResolveLock);
		if (!DecodedTexture)
		{
			// Runtime/Core/Private/IO/IoDispatcher.cpp: prefer a local backend if it mounted after the soft lookup.
			auto PackageChunk = Chunk;
			FIoOffsetAndLength Range;
			const auto Source = Context->FilesManager.FindIoStoreChunk(PackageChunk, Range);
			DecodedTexture = ReadIoTexture(Context, PackageChunk, Name, Source, Range, Size);
		}
		return DecodedTexture;
	}

	TSharedPtr<GContext> Context;
	FIoChunkId Chunk;
	uint32_t Size;
	mutable std::mutex ResolveLock;
	mutable TObjectPtr<UTexture2D> DecodedTexture;
};

bool Dataminer::LoadTypeMappings(std::string UsmapFilePath)
{
	return Mappings::RegisterTypesFromUsmap(UsmapFilePath, Context->ObjectArray);
}

std::future<bool> Dataminer::LoadTypeMappingsAsync(std::string UsmapFilePath)
{
	return std::async(std::launch::async, &Dataminer::LoadTypeMappings, this, UsmapFilePath);
}

void Dataminer::SerializeFileInternal(FGameFilePath& FilePath, TSharedPtr<ISerializableFile> OutFile)
{
	auto Entry = Context->FilesManager.FindFile(FilePath);
	auto Reader = Entry.CreateReader();

	if (!Reader)
		return;

	OutFile->Serialize(*Reader);
}

UPackagePtr Dataminer::LoadPackage(FGameFilePath Path)
{
	FExportState State;
	State.LoadTargetOnly = false;

	return LoadPackage(Path, State);
}

UPackagePtr Dataminer::LoadPackage(FFileEntryInfo& Entry)
{
	FExportState State;
	State.LoadTargetOnly = false;

	return LoadPackage(Entry, State);
}

UPackagePtr Dataminer::LoadPackage(FGameFilePath Path, FExportState& State)
{
	auto AssetPath = Path.WithExtension(".uasset");
	auto Entry = Context->FilesManager.FindFile(AssetPath);

	return Entry.IsValid() ? LoadPackage(Entry, State) : nullptr;
}

UPackagePtr Dataminer::LoadPackage(FFileEntryInfo& Entry, FExportState& State)
{
	auto Reader = Entry.CreateReader();

	if (!Reader)
	{
		LogError("Could not create reader");
		return nullptr;
	}

	// CPakParser passes the source entry to the package reader. No Unreal equivalent.
	return Entry.GetAssociatedFile()->CreatePackage(*Reader, Entry, Context, State);
}

// Runtime/Engine/Private/StreamableManager.cpp: keep on-demand reads behind the requested load.
TObjectPtr<UTexture2D> Dataminer::LoadTexture(FSoftObjectPath Path)
{
	auto AssetPath = Path.GetAssetPath();
	return LoadTexture(AssetPath.GetPackageName(), AssetPath.GetAssetName());
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: select the backend for an export-bundle chunk.
TObjectPtr<UTexture2D> Dataminer::LoadTexture(std::string PackageName, std::string Name)
{
	if (!PackageName.starts_with('/') || Name.empty())
		return nullptr;
	auto Chunk = FIoChunkId(FPackageId(std::move(PackageName)).Value(), 0, EIoChunkType::ExportBundleData);

	FIoOffsetAndLength Range;
	const auto Source = Context->FilesManager.FindIoStoreChunk(Chunk, Range);
	if (!Source)
	{
		const auto& Store = Context->OnDemandStore;
		const auto Size = Store ? Store->GetChunkSize(Chunk) : 0;
		return Size ? TObjectPtr<UTexture2D>(std::make_shared<FDeferredTexture2D>(Context, Chunk, Size, std::move(Name))) : nullptr;
	}

	return ReadIoTexture(Context, Chunk, Name, Source, Range);
}

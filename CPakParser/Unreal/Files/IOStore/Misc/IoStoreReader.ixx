module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:IoStoreReader;

import :ForwardDeclarations;
import CPakParser.Encryption.AES;
import CPakParser.IOStore.Container;
import CPakParser.IOStore.DirectoryIndex;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.IOStore.ChunkId;
import CPakParser.Map;
import CPakParser.Files.Provider;

export class FIoStoreReader : public std::enable_shared_from_this<FIoStoreReader>
{
public:

	FIoStoreReader(TSharedPtr<FIoStoreToc> InToc);

	bool Initialize(const TSharedPtr<IFileProvider>& Provider, const FAESKey& Key, bool bAllowMissingHeader = false);
	void MountDirectoryIndex(FGameFileManager& GameFiles);

	TUniquePtr<uint8_t[]> Read(FIoChunkId ChunkId);
	bool Read(uint64_t Offset, uint64_t Length, uint8_t* OutBuffer);
	bool IsEncrypted() const;
	
	inline TUniquePtr<uint8_t[]> Read(uint64_t Offset, uint64_t Length)
	{
		// Read fills the whole buffer or fails. No Unreal equivalent.
		auto Ret = std::make_unique_for_overwrite<uint8_t[]>(Length);
		if (!Read(Offset, Length, Ret.get()))
			return nullptr;

		return Ret;
	}

	inline TUniquePtr<uint8_t[]> Read(FIoOffsetAndLength& OffsetAndLength)
	{
		return OffsetAndLength.IsValid() ? Read(OffsetAndLength.GetOffset(), OffsetAndLength.GetLength()) : nullptr;
	}

	__forceinline FFileIoStoreContainerFile& GetContainer()
	{
		return Container;
	}

	__forceinline TSharedPtr<FIoStoreToc> GetToc()
	{
		return Toc.lock();
	}

	//FZenPackageHeaderData ReadZenPackageHeader(FSharedAr Ar);

private:

	bool ReadContainerHeader(bool bAllowMissing);

	FIoDirectoryIndexResource DirectoryIndex;
	FFileIoStoreContainerFile Container;
	TWeakPtr<FIoStoreToc> Toc;
};

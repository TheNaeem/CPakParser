module;

#include "Core/Defines.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:FileEntry;

export import :DiskFile;
import CPakParser.Core;
import CPakParser.Serialization.MemoryReader;

import <string>;
import <vector>;

export struct FFileEntryInfo
{
	FFileEntryInfo()
	{
		Entry.TocIndex = 0;
	};

	FFileEntryInfo(uint32_t InIndex) { Entry.TocIndex = InIndex; }
	FFileEntryInfo(int32_t InIndex) { Entry.PakIndex = InIndex; }

	friend FArchive& operator<<(FArchive& Ar, FFileEntryInfo& Info)
	{
		return Ar << Info.Entry.PakIndex;
	}

	// CPakParser treats an owned entry at index zero as valid. No Unreal equivalent.
	__forceinline bool IsValid()
	{
		return AssociatedFile != nullptr;
	}

	__forceinline void SetOwningFile(IDiskFile* DiskFile)
	{
		AssociatedFile = DiskFile;
	}

	__forceinline std::string GetDiskFilePath()
	{
		return AssociatedFile->GetDiskPath();
	}

	__forceinline IDiskFile* GetAssociatedFile()
	{
		return AssociatedFile;
	}

	__forceinline uint32_t GetTocIndex()
	{
		return Entry.TocIndex;
	}

	__forceinline int32_t GetPakIndex()
	{
		return Entry.PakIndex;
	}

	__forceinline std::vector<uint8_t> LoadBuffer()
	{
		return GetAssociatedFile()->ReadEntry(*this);
	}

	__forceinline TSharedPtr<FArchive> CreateReader()
	{
		auto Buf = LoadBuffer();

		if (Buf.empty())
			return nullptr;

		// CPakParser transfers ownership of the loaded entry. No Unreal equivalent.
		return std::make_shared<FBufferReader>(std::move(Buf));
	}

protected:

	union
	{
		int32_t PakIndex;
		uint32_t TocIndex;
	}Entry;

	// CPakParser leaves entries returned by a failed lookup unowned. No Unreal equivalent.
	IDiskFile* AssociatedFile = nullptr; // TODO: make this an int index
};

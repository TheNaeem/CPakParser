module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
// CPakParser reports missing export mappings. No Unreal equivalent.
#include <stdexcept>

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Core.GlobalContext;

import CPakParser.Encryption.AES;
import CPakParser.IOStore.ChunkId;
import CPakParser.IOStore.Container;
import CPakParser.IOStore.OffsetAndLength;
import CPakParser.IOStore.TocResource;
// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: external bulk data can be on demand.
import CPakParser.IOStore.OnDemand;
import CPakParser.Package.Index;
// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: package-store lookup.
import CPakParser.Package.Id;
import CPakParser.Misc.FGuid;
import CPakParser.Logging;
import CPakParser.Package.Flags;
import CPakParser.Zen.Package;
import CPakParser.Zen.Data;
import CPakParser.Serialization.MemoryReader;
import CPakParser.Core.FName;
import CPakParser.Files.ExportState;
import CPakParser.Names.MappedName;
import CPakParser.Package.ObjectIndex;
import CPakParser.Versions.PackageFileVersion;
// Runtime/Core/Public/Serialization/Archive.h: FArchive::SerializeBulkData.
import <functional>;

class FIoExportArchive : public FMemoryReader
{
public:

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::SerializeBulkData.
	FIoExportArchive(uint8_t* InBytes, size_t Size, FZenPackageData& InPackageData, GContext& InContext,
		const TSharedPtr<FIoStoreReader>& InSourceReader, FIoChunkId InPackageChunk, FIoOffsetAndLength InPackageRange,
		TSharedPtr<const std::vector<uint8_t>> InPackageBytes)
		: FMemoryReader(InBytes, Size), PackageData(InPackageData), Context(InContext)
		, SourceReader(InSourceReader), PackageChunk(InPackageChunk), PackageRange(InPackageRange)
		, PackageBytes(std::move(InPackageBytes))
	{
	}

	FArchive& operator<<(FName& Name) override;

	// Runtime/Core/Public/Serialization/MemoryReader.h: FMemoryReaderView::Serialize sets an error when data runs out.
	void Serialize(void* Data, int64_t Num) override
	{
		if (!CanRead(Num))
			throw std::runtime_error("Read past the end of the export");
		FMemoryReader::Serialize(Data, Num);
	}

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::SerializeBulkData.
	bool SerializeBulkData(uint64_t& Size, std::function<bool(uint8_t*)>& ReadPayload, int32_t ElementSize) override;

	virtual FArchive& operator<<(UObjectPtr& Object) override
	{
		auto& Ar = *this;

		FPackageIndex Index;
		Ar << Index;

		if (Index.IsNull())
		{
			Object = UObjectPtr(nullptr);
			return *this;
		}

		if (Index.IsExport())
		{
			auto ExportIndex = Index.ToExport();
			if (ExportIndex < PackageData.Exports.size())
			{
				Object = PackageData.GetExportReference(ExportIndex);
			}
			else LogError("Export index read is not a valid index.");

			return *this;
		}

		auto& ImportMap = PackageData.Header.ImportMap;

		if (Index.IsImport() && Index.ToImport() < ImportMap.size())
		{
			Object = UZenPackage::IndexToObject(PackageData, ImportMap[Index.ToImport()]);
		}
		else LogError("Bad object import index.");

		return *this;
	}

	FZenPackageData& PackageData;

	// CPakParser mapping lookup state. No Unreal equivalent.
	GContext& Context;

private:
	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::SerializeBulkData.
	TSharedPtr<FIoStoreReader> SourceReader;
	FIoChunkId PackageChunk;
	FIoOffsetAndLength PackageRange;
	TSharedPtr<const std::vector<uint8_t>> PackageBytes;
};

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::SerializeBulkMeta and SerializeBulkData.
bool FIoExportArchive::SerializeBulkData(uint64_t& Size, std::function<bool(uint8_t*)>& ReadPayload, int32_t ElementSize)
{
	constexpr uint32_t PayloadAtEndOfFile = 1 << 0;
	constexpr uint32_t SerializeCompressed = 1 << 1;
	constexpr uint32_t Unused = 1 << 5;
	constexpr uint32_t OptionalPayload = 1 << 11;
	constexpr uint32_t MemoryMappedPayload = 1 << 12;
	constexpr uint32_t Size64Bit = 1 << 13;
	constexpr uint32_t DuplicateNonOptionalPayload = 1 << 14;
	constexpr uint32_t BadDataVersion = 1 << 15;

	auto& Header = PackageData.Header;
	FBulkDataMapEntry Bulk{};
	int64_t SizeOnDisk = 0;
	if (!Header.BulkDataMap.empty())
	{
		int32_t Index = 0;
		if (!CanRead(sizeof(Index)))
			return false;
		*this << Index;
		if (Index < 0 || size_t(Index) >= Header.BulkDataMap.size())
			return false;
		Bulk = Header.BulkDataMap[Index];
		SizeOnDisk = Bulk.SerialSize;
	}
	else
	{
		// Runtime/CoreUObject/Private/Serialization/BulkData.cpp: FBulkMetaResource.
		if (!CanRead(sizeof(Bulk.Flags)))
			return false;
		*this << Bulk.Flags;
		const bool b64Bit = (Bulk.Flags & Size64Bit) != 0;
		const int64_t SizeFieldBytes = b64Bit ? sizeof(int64_t) : sizeof(int32_t);
		if (!CanRead(2 * SizeFieldBytes + sizeof(Bulk.SerialOffset)))
			return false;
		int64_t ElementCount = 0;
		if (b64Bit)
			*this << ElementCount << SizeOnDisk;
		else
		{
			int32_t Count = 0;
			int32_t DiskBytes = 0;
			*this << Count << DiskBytes;
			ElementCount = Count;
			SizeOnDisk = DiskBytes;
		}
		*this << Bulk.SerialOffset;
		if (ElementCount < 0 || ElementCount > INT64_MAX / ElementSize || SizeOnDisk < 0)
			return false;
		Bulk.SerialSize = ElementCount * ElementSize;
		if (Bulk.Flags & BadDataVersion)
		{
			if (!CanRead(sizeof(uint16_t)))
				return false;
			SeekCur<uint16_t>();
		}
		if (Bulk.Flags & DuplicateNonOptionalPayload)
		{
			const auto DuplicatePrefixSize = sizeof(uint32_t) + SizeFieldBytes;
			if (!CanRead(DuplicatePrefixSize + sizeof(Bulk.DuplicateSerialOffset)))
				return false;
			SeekCur(DuplicatePrefixSize);
			*this << Bulk.DuplicateSerialOffset;
		}
	}

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: inline and streamed bulk data.
	if (Bulk.SerialSize < 0)
		return false;
	if (!Bulk.SerialSize || (Bulk.Flags & Unused))
		return true;
	auto Reader = SourceReader;
	auto Range = PackageRange;
	FIoChunkId Chunk = PackageChunk;
	const bool bInline = !(Bulk.Flags & PayloadAtEndOfFile);
	if (bInline)
	{
		if (!Header.bHasInlineBulkDataSection)
		{
			if (!CanRead(SizeOnDisk))
				return false;
			Bulk.SerialOffset = Header.PackageSummary.HeaderSize + Tell();
			SeekCur(SizeOnDisk);
		}
	}
	else
	{
		// Runtime/Core/Private/IO/IoDispatcher.cpp: check the package's container, then other mounted backends.
		const auto SourceToc = SourceReader ? SourceReader->GetToc() : nullptr;
		const auto FindRange = [&](EIoChunkType Type)
		{
			Chunk = PackageChunk.WithBulkType(Type, Bulk.CookedIndex);
			if (SourceToc)
			{
				Range = SourceToc->GetOffsetAndLength(Chunk);
				if (Range.IsValid())
				{
					Reader = SourceReader;
					return true;
				}
			}
			Reader = Context.FilesManager.FindIoStoreChunk(Chunk, Range, SourceReader.get());
			if (Reader)
				return true;
			// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: resolve metadata without reading the payload.
			const auto& Store = Context.OnDemandStore;
			Range = {};
			Range.SetLength(Store ? Store->GetChunkSize(Chunk) : 0);
			return Range.IsValid();
		};
		const auto Type = (Bulk.Flags & MemoryMappedPayload) ? EIoChunkType::MemoryMappedBulkData
			: (Bulk.Flags & OptionalPayload) ? EIoChunkType::OptionalBulkData : EIoChunkType::BulkData;
		if ((Bulk.Flags & DuplicateNonOptionalPayload) && FindRange(EIoChunkType::OptionalBulkData))
		{
			Bulk.SerialOffset = Bulk.DuplicateSerialOffset;
		}
		else if (!FindRange(Type))
			return true;
	}
	if (!Range.IsValid() || (Bulk.Flags & SerializeCompressed))
		return true;
	if (Bulk.SerialOffset < 0 || uint64_t(Bulk.SerialOffset) > Range.GetLength()
		|| uint64_t(Bulk.SerialSize) > Range.GetLength() - Bulk.SerialOffset)
		return false;

	// Runtime/CoreUObject/Private/Serialization/BulkDataStreaming.cpp: defer reading the payload.
	Size = Bulk.SerialSize;
	if (Reader)
		ReadPayload = [Reader = std::move(Reader), Offset = Range.GetOffset() + Bulk.SerialOffset, Size](uint8_t* Out)
		{
			return Reader->Read(Offset, Size, Out);
		};
	else if (bInline && PackageBytes)
		ReadPayload = [Bytes = PackageBytes, Offset = uint64_t(Bulk.SerialOffset), Size](uint8_t* Out)
		{
			memcpyfst(Out, Bytes->data() + Offset, Size);
			return true;
		};
	else
		ReadPayload = [Store = Context.OnDemandStore, Chunk, Offset = uint64_t(Bulk.SerialOffset), Size](uint8_t* Out)
		{
			return Store && Store->Read(Chunk, Offset, Size, Out);
		};
	return true;
}

// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
UObjectPtr ReadStructProperties(FArchive& Ar, UStructPtr Struct)
{
	if (!Struct || !Ar.UseUnversionedPropertySerialization())
		throw std::runtime_error("Struct needs unversioned property mappings");

	UObjectPtr Value = std::make_shared<UObject>();
	Value->SetClass(Struct);
	Struct->SerializeScriptProperties(Ar, Value);
	return Value;
}

// CPakParser resolves named structs from the package's mappings. No Unreal equivalent.
UObjectPtr ReadStructProperties(FArchive& Ar, const std::string& Name)
{
	if (auto* ExportAr = dynamic_cast<FIoExportArchive*>(&Ar))
	{
		if (auto Struct = ExportAr->Context.ObjectArray.FindStruct(Name))
			return ReadStructProperties(Ar, std::move(Struct));
	}
	throw std::runtime_error("Missing struct mapping: " + Name);
}

FIoStoreToc::FIoStoreToc(std::string& TocFilePath)
	: FIoStoreToc(std::make_shared<FIoStoreTocResource>(TocFilePath, EIoStoreTocReadOptions::ReadAll))
{
}

FIoStoreToc::FIoStoreToc(TSharedPtr<FIoStoreTocResource> TocRsrc) : Toc(TocRsrc)
{
	if (!Toc->bIsValid)
		return;
	ChunkIdToIndex.reserve(Toc->ChunkIds.size());

	for (size_t i = 0; i < Toc->ChunkIds.size(); i++)
	{
		ChunkIdToIndex.insert_or_assign(Toc->ChunkIds[i], i);
	}
}

FAESKey& FIoStoreToc::GetEncryptionKey()
{
	return Key;
}

TSharedPtr<FIoStoreTocResource> FIoStoreToc::GetResource()
{
	return Toc;
}

std::string FIoStoreToc::GetDiskPath()
{
	return Toc->TocPath;
}

void FIoStoreToc::SetKey(FAESKey& InKey)
{
	Key = InKey;
}

void FIoStoreToc::SetReader(TSharedPtr<class FIoStoreReader> InReader)
{
	Reader = InReader;
}

// Runtime/PakFile/Private/IoDispatcherFileBackend.cpp: FFileIoStore::Mount.
bool FIoStoreToc::MountDirectoryIndex(FGameFileManager& GameFiles)
{
	Reader->MountDirectoryIndex(GameFiles);
	return true;
}

// Runtime/Core/Private/IO/IoStore.cpp: FIoStoreTocResource::GetTocEntryIndex.
int32_t FIoStoreToc::GetTocEntryIndex(struct FIoChunkId& ChunkId)
{
	const auto It = ChunkIdToIndex.find(ChunkId);
	return It == ChunkIdToIndex.end() ? INDEX_NONE : It->second;
}

// Runtime/Core/Private/IO/IoStore.cpp: FIoStoreTocResource::GetTocEntryIndex.
FIoOffsetAndLength FIoStoreToc::GetOffsetAndLength(FIoChunkId& ChunkId)
{
	const auto Index = GetTocEntryIndex(ChunkId);
	return Index == INDEX_NONE ? FIoOffsetAndLength() : Toc->ChunkOffsetLengths[Index];
}

std::vector<uint8_t> FIoStoreToc::ReadEntry(FFileEntryInfo& Entry)
{
	std::vector<uint8_t> RetBuf;

	if (Entry.GetTocIndex() >= Toc->ChunkOffsetLengths.size())
	{
		LogError("Invalid entry toc index.");
		return RetBuf;
	}

	auto& OaL = Toc->ChunkOffsetLengths[Entry.GetTocIndex()];

	RetBuf.resize(OaL.GetLength());

	if (!Reader->Read(OaL.GetOffset(), OaL.GetLength(), RetBuf.data()))
		return {};

	return RetBuf;
}

// Runtime/CoreUObject/Private/Serialization/ZenPackageHeader.cpp: MakeLegacyView.
template<typename T>
static bool ReadZenArray(FArchive& Ar, std::vector<T>& Values, int64_t Offset, int64_t Size)
{
	if (Offset < 0 || Size < 0 || Size > Ar.TotalSize() - Offset || Size % sizeof(T) || Size / sizeof(T) > MAX_int32)
		return false;
	Ar.Seek(Offset);
	Ar.BulkSerializeArray(Values, static_cast<int32_t>(Size / sizeof(T)));
	return true;
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: operator<< for FZenPackageVersioningInfo.
static bool ReadZenVersioningInfo(FArchive& Ar, FZenPackageVersioningInfo& Info)
{
	if (!Ar.CanRead(sizeof(EZenPackageVersion) + 4 * sizeof(int32_t)))
		return false;
	Ar.Serialize(&Info.ZenVersion, sizeof(EZenPackageVersion));
	Ar << Info.PackageVersion << Info.LicenseeVersion;

	int32_t Count = 0;
	Ar << Count;
	if (Count < 0 || !Ar.CanRead(int64_t(Count) * (sizeof(FGuid) + sizeof(int32_t))))
		return false;
	Ar.SeekCur(-int64_t(sizeof(Count)));
	Info.CustomVersions.Serialize(Ar);
	return true;
}

// Runtime/CoreUObject/Public/Serialization/AsyncLoading2.h: FCellExportMapEntry.
static constexpr int64_t ZenCellExportSize = 40;

// Runtime/CoreUObject/Private/Serialization/ZenPackageHeader.cpp: MakeLegacyView.
static bool ReadFixedZenPackageHeader(FMemoryReader& Ar, FZenPackageHeaderData& Header,
	const FPackageFileVersion& DefaultVersion, uint32_t& CellExportCount)
{
	auto& Summary = Header.PackageSummary;
	// UE5.0–5.2 store GraphDataOffset in the first dependency offset's slot.
	const auto SummarySize = Header.bLegacyExportOrder
		? sizeof(FZenPackageSummary) - 2 * sizeof(int32_t) : sizeof(FZenPackageSummary);
	if (!Ar.CanRead(SummarySize))
		return false;
	Ar.Serialize(&Summary, SummarySize);
	const int64_t PrefixEnd = Summary.ImportedPublicExportHashesOffset;
	if (Summary.bHasVersioningInfo > 1 || PrefixEnd < int64_t(SummarySize)
		|| PrefixEnd > Summary.HeaderSize || Summary.HeaderSize > Ar.TotalSize())
		return false;

	auto* Bytes = static_cast<uint8_t*>(Ar.Data());
	FMemoryReader Prefix(Bytes + SummarySize, PrefixEnd - SummarySize);
	if (Summary.bHasVersioningInfo && !ReadZenVersioningInfo(Prefix, Header.VersioningInfo))
		return false;

	const auto& PackageVersion = Summary.bHasVersioningInfo ? Header.VersioningInfo.PackageVersion : DefaultVersion;
	int32_t CellImportMapOffset = Summary.ExportBundleEntriesOffset;
	int32_t CellExportMapOffset = Summary.ExportBundleEntriesOffset;
	if (PackageVersion >= EUnrealEngineObjectUE5Version::VERSE_CELLS)
	{
		if (!Prefix.CanRead(2 * sizeof(int32_t)))
			return false;
		Prefix << CellImportMapOffset << CellExportMapOffset;
	}

	Header.NameMap.Serialize(Prefix, FMappedName::EType::Package);
	if (Summary.Name.GetIndex() >= uint32_t(Header.NameMap.Num()))
		return false;

	// UE5.3 wrote the size directly. Later fixed headers can prepend a pad count and pad bytes.
	if (Prefix.Tell() < Prefix.TotalSize() && PackageVersion >= EUnrealEngineObjectUE5Version::DATA_RESOURCES
		&& (!Summary.bHasVersioningInfo || Header.VersioningInfo.ZenVersion < EZenPackageVersion::InlineBulkDataSection))
	{
		uint64_t Size = 0;
		if (!Prefix.CanRead(sizeof(Size)))
			return false;
		Prefix << Size;
		if (Size != Prefix.TotalSize() - Prefix.Tell())
		{
			if (Size >= sizeof(uint64_t) || !Prefix.CanRead(Size + sizeof(Size)))
				return false;
			Prefix.SeekCur(Size);
			Prefix << Size;
		}
		if (Size != Prefix.TotalSize() - Prefix.Tell()
			|| !ReadZenArray(Prefix, Header.BulkDataMap, Prefix.Tell(), Size))
			return false;
	}

		const int64_t CellExportBytes = int64_t(Summary.ExportBundleEntriesOffset) - CellExportMapOffset;
	if (CellImportMapOffset > CellExportMapOffset || CellExportBytes < 0 || CellExportBytes % ZenCellExportSize)
		return false;

	CellExportCount = uint32_t(CellExportBytes / ZenCellExportSize);

	FMemoryReader Maps(Bytes, Summary.HeaderSize);
	if (!ReadZenArray(Maps, Header.ImportedPublicExportHashes, PrefixEnd, Summary.ImportMapOffset - PrefixEnd)
		|| !ReadZenArray(Maps, Header.ImportMap, Summary.ImportMapOffset, int64_t(Summary.ExportMapOffset) - Summary.ImportMapOffset)
		|| !ReadZenArray(Maps, Header.ExportMap, Summary.ExportMapOffset, int64_t(CellImportMapOffset) - Summary.ExportMapOffset)
		|| !ReadZenArray(Maps, Header.ExportBundleEntries, Summary.ExportBundleEntriesOffset,
			int64_t(Summary.DependencyBundleHeadersOffset) - Summary.ExportBundleEntriesOffset))
		return false;

	if (!Header.bLegacyExportOrder && (int64_t(Summary.ImportedPackageNamesOffset) > Summary.HeaderSize
		|| !ReadZenArray(Maps, Header.DependencyBundleHeaders, Summary.DependencyBundleHeadersOffset,
			int64_t(Summary.DependencyBundleEntriesOffset) - Summary.DependencyBundleHeadersOffset)
		|| !ReadZenArray(Maps, Header.DependencyBundleEntries, Summary.DependencyBundleEntriesOffset,
			int64_t(Summary.ImportedPackageNamesOffset) - Summary.DependencyBundleEntriesOffset)))
		return false;

	return true;
}

// Runtime/CoreUObject/Private/UObject/PackageOffsetTable.cpp: FPackageOffsetTable::FEntry and FHeader.
struct FZenOffsetTableEntry
{
	char FourCc[4];
	uint8_t Version;
	uint8_t EntrySize;
	uint8_t OffsetHigh;
	uint8_t SizeHigh;
	uint32_t OffsetLow;
	uint32_t SizeLow;

	int64_t Offset() const { return (int64_t(OffsetHigh) << 32) | OffsetLow; }
	int64_t Size() const { return (int64_t(SizeHigh) << 32) | SizeLow; }
};
static_assert(sizeof(FZenOffsetTableEntry) == 16);

// Runtime/CoreUObject/Private/Serialization/ZenPackageHeader.cpp: UE::ZenPackageHeader::Private::MakeView.
static bool ReadOffsetTableZenPackageHeader(FMemoryReader& Ar, FZenPackageHeaderData& Header, uint32_t& CellExportCount)
{
	auto& Summary = Header.PackageSummary;
	Summary.bHasVersioningInfo = 0;
	Ar << Summary.HeaderSize << Summary.Name << Summary.PackageFlags;

	const auto TableStart = Ar.Tell();
	FZenOffsetTableEntry Table;
	Ar.Serialize(&Table, sizeof(Table));
	const auto TableEnd = TableStart + Table.Size();
	if (Table.Version != 1 || Table.EntrySize != sizeof(Table) || Table.Size() < sizeof(Table)
		|| Table.Size() % sizeof(Table) || TableEnd > Summary.HeaderSize || Summary.HeaderSize > Ar.TotalSize())
		return false;

	auto* Bytes = static_cast<uint8_t*>(Ar.Data());
	FMemoryReader HeaderAr(Bytes, Summary.HeaderSize);
	auto FindRow = [&](const char* FourCc, FZenOffsetTableEntry& Row)
	{
		HeaderAr.Seek(TableStart + sizeof(Table));
		while (HeaderAr.Tell() < TableEnd)
		{
			HeaderAr.Serialize(&Row, sizeof(Row));
			if (memcmp(Row.FourCc, FourCc, sizeof(Row.FourCc)) == 0)
				return true;
		}
		return false;
	};
	auto IsHeaderRow = [&](const FZenOffsetTableEntry& Row)
	{
		return (!Row.Size() || Row.Offset() >= TableEnd) && Row.Offset() <= Summary.HeaderSize
			&& Row.Size() <= Summary.HeaderSize - Row.Offset();
	};
	auto ReadRow = [&](const char* FourCc, auto& Values)
	{
		FZenOffsetTableEntry Row;
		return FindRow(FourCc, Row) && IsHeaderRow(Row) && ReadZenArray(HeaderAr, Values, Row.Offset(), Row.Size());
	};

	FZenOffsetTableEntry Row;
	if (FindRow("zver", Row))
	{
		if (!IsHeaderRow(Row))
			return false;
		FMemoryReader VersionAr(Bytes + Row.Offset(), Row.Size());
		if (!ReadZenVersioningInfo(VersionAr, Header.VersioningInfo) || VersionAr.Tell() != Row.Size())
			return false;
		Summary.bHasVersioningInfo = 1;
	}

	if (!FindRow("znam", Row) || !IsHeaderRow(Row))
		return false;
	FMemoryReader NameAr(Bytes + Row.Offset(), Row.Size());
	Header.NameMap.Serialize(NameAr, FMappedName::EType::Package);
	if (NameAr.Tell() != Row.Size())
		return false;

	if (FindRow("zcem", Row))
	{
		if (!IsHeaderRow(Row) || Row.Size() % ZenCellExportSize)
			return false;
		CellExportCount = uint32_t(Row.Size() / ZenCellExportSize);
	}
	if (Ar.TotalSize() > Summary.HeaderSize && FindRow("zbdm", Row)
		&& (Row.Offset() < Summary.HeaderSize || !ReadZenArray(Ar, Header.BulkDataMap, Row.Offset(), Row.Size())))
		return false;

	return ReadRow("zieh", Header.ImportedPublicExportHashes)
		&& ReadRow("zimp", Header.ImportMap)
		&& ReadRow("zexp", Header.ExportMap)
		&& ReadRow("zebe", Header.ExportBundleEntries)
		&& ReadRow("zdbh", Header.DependencyBundleHeaders)
		&& ReadRow("zdbe", Header.DependencyBundleEntries);
}

// Runtime/CoreUObject/Private/Serialization/ZenPackageHeader.cpp: FZenPackageHeader::MakeView.
static bool ReadZenPackageHeader(FMemoryReader& Ar, FZenPackageHeaderData& Header,
	FIoContainerHeader* Container, const FPackageFileVersion& DefaultVersion)
{
	constexpr int64_t OffsetTableStart = 16;
	if (!Ar.CanRead(OffsetTableStart + sizeof(FZenOffsetTableEntry)))
		return false;

	auto* Bytes = static_cast<uint8_t*>(Ar.Data());
	const bool bHasOffsetTable = memcmp(Bytes + OffsetTableStart, "SPOT", 4) == 0;
	// Runtime/CoreUObject/Private/Serialization/ZenPackageHeader.cpp: ReadFromOffsetTable.
	Header.bHasInlineBulkDataSection = bHasOffsetTable;
	Header.bLegacyExportOrder = !bHasOffsetTable && (Container && Container->IsValid()
		? Container->SerializedVersion < EIoContainerHeaderVersion::NoExportInfo
		: DefaultVersion < EUnrealEngineObjectUE5Version::DATA_RESOURCES);
	uint32_t CellExportCount = 0;
	const bool bReadHeader = bHasOffsetTable ? ReadOffsetTableZenPackageHeader(Ar, Header, CellExportCount)
		: ReadFixedZenPackageHeader(Ar, Header, DefaultVersion, CellExportCount);
	auto& Summary = Header.PackageSummary;
	if (!bReadHeader || Summary.Name.GetIndex() >= uint32_t(Header.NameMap.Num()))
		return false;

	Header.ExportCount = static_cast<uint32_t>(Header.ExportMap.size());
	const auto TotalExportCount = Header.ExportMap.size() + CellExportCount;
	if (Header.ExportBundleEntries.size() != TotalExportCount * FExportBundleEntry::ExportCommandType_Count)
		return false;

	const auto ExportDataSize = uint64_t(Ar.TotalSize() - Summary.HeaderSize);
	uint64_t LegacyOffset = 0;
	for (const auto& Entry : Header.ExportBundleEntries)
	{
		if (Entry.LocalExportIndex >= TotalExportCount || Entry.CommandType >= FExportBundleEntry::ExportCommandType_Count)
			return false;
		if (Entry.LocalExportIndex >= Header.ExportCount || Entry.CommandType != FExportBundleEntry::ExportCommandType_Serialize)
			continue;
		const auto& Export = Header.ExportMap[Entry.LocalExportIndex];
		const auto Offset = Header.bLegacyExportOrder ? LegacyOffset : Export.CookedSerialOffset;
		if (Offset > ExportDataSize || Export.CookedSerialSize > ExportDataSize - Offset)
			return false;
		if (Header.bLegacyExportOrder)
			LegacyOffset += Export.CookedSerialSize;
	}

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: package initialization uses the package-store entry.
	Header.PackageName = Header.NameMap.GetName(Summary.Name);
	if (Container)
	{
		const auto StoreEntry = Container->PackageStore.find(FPackageId(Header.PackageName));
		if (StoreEntry != Container->PackageStore.end() && StoreEntry->second->ImportedPackages.Num())
		{
			const auto& Imported = StoreEntry->second->ImportedPackages;
			Header.ImportedPackageIds.assign(Imported.Data(), Imported.Data() + Imported.Num());
		}
	}
	Header.AllExportDataPtr = Bytes + Summary.HeaderSize;
	return true;
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FAsyncPackage2::Event_ProcessPackageSummary.
UPackagePtr FIoStoreToc::CreatePackage(FArchive& Ar, FFileEntryInfo& Entry, TSharedPtr<class GContext> Context, FExportState& ExportState)
{
	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: keep the source package chunk for bulk reads.
	const auto TocIndex = Entry.GetTocIndex();
	if (TocIndex >= Toc->ChunkIds.size() || TocIndex >= Toc->ChunkOffsetLengths.size())
		return nullptr;
	return CreateZenPackage(Ar, std::move(Context), ExportState, Toc->ChunkIds[TocIndex], Reader, Toc->ChunkOffsetLengths[TocIndex]);
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: process package bytes from either IoStore backend.
UPackagePtr FIoStoreToc::CreateZenPackage(FArchive& Ar, TSharedPtr<GContext> Context, FExportState& ExportState,
	FIoChunkId Chunk, const TSharedPtr<FIoStoreReader>& Source, FIoOffsetAndLength Range,
	TSharedPtr<const std::vector<uint8_t>> PackageBytes)
{
	auto* Bytes = static_cast<uint8_t*>(Ar.Data());
	if (!Bytes || !Ar.CanRead(1))
		return nullptr;
	FMemoryReader PackageAr(Bytes + Ar.Tell(), Ar.TotalSize() - Ar.Tell());
	if (!Source)
		Range.SetLength(PackageAr.TotalSize());

	FZenPackageData PackageData;
	PackageData.ExportState = ExportState;
	Context->ObjectArray.Link(Context->GlobalToc);
	PackageData.ObjectArray = &Context->ObjectArray;
	auto* ContainerHeader = Source ? &Source->GetContainer().Header : nullptr;
	if (!ReadZenPackageHeader(PackageAr, PackageData.Header, ContainerHeader, Context->GPackageFileUEVersion))
	{
		LogError("Invalid or unsupported Zen package header");
		return nullptr;
	}
	// CPakParser selects the primary export for an indexed entry without an object name. No Unreal equivalent.
	if (PackageData.ExportState.LoadTargetOnly && PackageData.ExportState.TargetObjectName.empty())
	{
		const auto& Name = PackageData.Header.PackageName;
		PackageData.ExportState.TargetObjectName = Name.substr(Name.find_last_of('/') + 1);
	}
	const auto ExportDataSize = PackageAr.TotalSize() - PackageData.Header.PackageSummary.HeaderSize;

	TObjectPtr<UZenPackage> Package = PackageData.Package = std::make_shared<UZenPackage>(PackageData.Header, Context);

	// CPakParser mapping lookup uses the same context as the package. No Unreal equivalent.
	PackageData.Reader = std::make_unique<FIoExportArchive>(PackageData.Header.AllExportDataPtr, ExportDataSize, PackageData, *Context,
		Source, Chunk, Range, std::move(PackageBytes));
	PackageData.Reader->SetUnversionedProperties(PackageData.HasFlags(PKG_UnversionedProperties));
	PackageData.Reader->SetFilterEditorOnly(PackageData.HasFlags(PKG_FilterEditorOnly));

	Log("Loading package %s", PackageData.Header.PackageName.c_str());

	auto& PackageVer = PackageData.Header.VersioningInfo.PackageVersion;

	if (PackageVer.IsValid())
	{
		// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: export archives use the package's versioning info.
		PackageData.Reader->SetUEVer(PackageVer);
		PackageData.Reader->GetCustomVersions() = PackageData.Header.VersioningInfo.CustomVersions;
	}
	else
	{
		PackageData.Reader->SetUEVer(Context->GPackageFileUEVersion);
	}

	Package->ProcessExports(PackageData);

	return Package;
}

// MSVC v145 can fail to instantiate std::vector<FName> if this body appears earlier.
inline FArchive& FIoExportArchive::operator<<(FName& Name)
{
	FArchive& Ar = *this;

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::operator<<(FName&).
	if (!Ar.CanRead(2 * sizeof(uint32_t)))
	{
		Name = FName();
		return Ar;
	}
	uint32_t NameIndex;
	Ar << NameIndex;
	uint32_t Number = 0;
	Ar << Number;

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::HandleBadNameIndex.
	if (NameIndex >= uint32_t(PackageData.Header.NameMap.Num()))
	{
		Name = FName();
		return Ar;
	}

	auto MappedName = FMappedName::Create(NameIndex, Number, FMappedName::EType::Package);

	auto NameStr = PackageData.Header.NameMap.GetName(MappedName);

	if (NameStr.empty())
	{
		LogWarn("Name serialized with FIoExportArchive is empty or invalid");
	}

	Name = NameStr;

	return *this;
}

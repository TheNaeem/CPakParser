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

class FIoExportArchive : public FMemoryReader
{
public:

	// CPakParser passes package mappings to nested serializers. No Unreal equivalent.
	FIoExportArchive(uint8_t* InBytes, size_t Size, FZenPackageData& InPackageData, GContext& InContext)
		: FMemoryReader(InBytes, Size), PackageData(InPackageData), Context(InContext)
	{
	}

	FArchive& operator<<(FName& Name) override;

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
				Object = PackageData.Exports[ExportIndex].Object;
			}
			else LogError("Export index read is not a valid index.");

			return *this;
		}

		auto& ImportMap = PackageData.Header.ImportMap;

		if (Index.IsImport() && Index.ToImport() < ImportMap.size())
		{
			Object = PackageData.Package->IndexToObject(
				PackageData.Header,
				PackageData.Exports,
				PackageData.Header.ImportMap[Index.ToImport()]);
		}
		else LogError("Bad object import index.");

		return *this;
	}

	FZenPackageData& PackageData;

	// CPakParser mapping lookup state. No Unreal equivalent.
	GContext& Context;
};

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
		auto& Objects = ExportAr->Context.ObjectArray;
		const auto It = Objects.find(Name);
		if (It != Objects.end())
			return ReadStructProperties(Ar, It->second);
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

int32_t FIoStoreToc::GetTocEntryIndex(struct FIoChunkId& ChunkId)
{
	return ChunkIdToIndex[ChunkId];
}

FIoOffsetAndLength FIoStoreToc::GetOffsetAndLength(FIoChunkId& ChunkId)
{
	if (!ChunkIdToIndex.contains(ChunkId))
		return FIoOffsetAndLength();

	auto Index = ChunkIdToIndex[ChunkId];

	return Toc->ChunkOffsetLengths[Index];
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
	FIoContainerHeader& Container, const FPackageFileVersion& DefaultVersion)
{
	constexpr int64_t OffsetTableStart = 16;
	if (!Ar.CanRead(OffsetTableStart + sizeof(FZenOffsetTableEntry)))
		return false;

	auto* Bytes = static_cast<uint8_t*>(Ar.Data());
	const bool bHasOffsetTable = memcmp(Bytes + OffsetTableStart, "SPOT", 4) == 0;
	Header.bLegacyExportOrder = !bHasOffsetTable && (Container.IsValid()
		? Container.SerializedVersion < EIoContainerHeaderVersion::NoExportInfo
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
	const auto StoreEntry = Container.PackageStore.find(FPackageId(Header.PackageName));
	if (StoreEntry != Container.PackageStore.end() && StoreEntry->second->ImportedPackages.Num())
	{
		const auto& Imported = StoreEntry->second->ImportedPackages;
		Header.ImportedPackageIds.assign(Imported.Data(), Imported.Data() + Imported.Num());
	}
	Header.AllExportDataPtr = Bytes + Summary.HeaderSize;
	return true;
}

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FAsyncPackage2::Event_ProcessPackageSummary.
UPackagePtr FIoStoreToc::CreatePackage(FArchive& Ar, TSharedPtr<class GContext> Context, FExportState& ExportState)
{
	auto* Bytes = static_cast<uint8_t*>(Ar.Data());
	if (!Bytes || !Ar.CanRead(1))
		return nullptr;
	FMemoryReader PackageAr(Bytes + Ar.Tell(), Ar.TotalSize() - Ar.Tell());

	FZenPackageData PackageData;
	PackageData.ExportState = ExportState;
	if (!ReadZenPackageHeader(PackageAr, PackageData.Header, Reader->GetContainer().Header, Context->GPackageFileUEVersion))
	{
		LogError("Invalid or unsupported Zen package header");
		return nullptr;
	}
	const auto ExportDataSize = PackageAr.TotalSize() - PackageData.Header.PackageSummary.HeaderSize;

	TObjectPtr<UZenPackage> Package = PackageData.Package = std::make_shared<UZenPackage>(PackageData.Header, Context);

	// CPakParser mapping lookup uses the same context as the package. No Unreal equivalent.
	PackageData.Reader = std::make_unique<FIoExportArchive>(PackageData.Header.AllExportDataPtr, ExportDataSize, PackageData, *Context);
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

	uint32_t NameIndex;
	Ar << NameIndex;
	uint32_t Number = 0;
	Ar << Number;

	auto MappedName = FMappedName::Create(NameIndex, Number, FMappedName::EType::Package);

	auto NameStr = PackageData.Header.NameMap.GetName(MappedName);

	if (NameStr.empty())
	{
		LogWarn("Name serialized with FIoExportArchive is empty or invalid");
	}

	Name = NameStr;

	return *this;
}

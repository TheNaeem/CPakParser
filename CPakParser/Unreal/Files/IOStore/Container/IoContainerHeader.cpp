module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

module CPakParser.IOStore.ContainerHeader;

import CPakParser.Map;
import CPakParser.Core;
import CPakParser.Logging;

namespace
{
	using Version = EIoContainerHeaderVersion;

	static_assert(sizeof(FFilePackageStoreEntry) == 16);
	static_assert(sizeof(FLegacyFilePackageStoreEntry) == 24);
	static_assert(sizeof(FIoContainerHeaderLocalizedPackage) == 16);
	static_assert(sizeof(FIoContainerHeaderPackageRedirect) == 24);

	bool CanRead(FArchive& Ar, int64_t Bytes, int64_t End)
	{
		return Ar.Tell() >= 0 && Bytes >= 0 && Bytes <= End - Ar.Tell();
	}

	template<typename T>
	bool ReadArray(FArchive& Ar, std::vector<T>& Values, int32_t Count, int64_t End)
	{
		if (!CanRead(Ar, int64_t(Count) * int64_t(sizeof(T)), End))
			return false;

		Ar.BulkSerializeArray(Values, Count);
		return true;
	}

	template<typename T>
	bool ReadArray(FArchive& Ar, std::vector<T>& Values, int64_t End)
	{
		int32_t Count = 0;
		if (!CanRead(Ar, sizeof(Count), End))
			return false;

		Ar << Count;
		return ReadArray(Ar, Values, Count, End);
	}

	bool ReadPackageArrays(FArchive& Ar, std::vector<FPackageId>& PackageIds, std::vector<uint8_t>& StoreEntries, Version HeaderVersion)
	{
		const auto End = Ar.TotalSize();
		if (HeaderVersion < Version::AlignedArrays)
			return ReadArray(Ar, PackageIds, End) && ReadArray(Ar, StoreEntries, End);

		int32_t PackageCount = 0, StoreSize = 0;
		if (!CanRead(Ar, sizeof(PackageCount) + sizeof(StoreSize), End))
			return false;

		Ar << PackageCount << StoreSize;
		return StoreSize % 8 == 0 && ReadArray(Ar, PackageIds, PackageCount, End) && ReadArray(Ar, StoreEntries, StoreSize, End);
	}

	bool ReadNameTables(FArchive& Ar, FIoContainerHeader& Header)
	{
		const auto End = Ar.TotalSize();
		auto& RefOnlyIds = Header.RefOnlyPackages.PackageIds;
		if (Header.SerializedVersion < Version::AlignedArrays)
		{
			return ReadArray(Ar, Header.LocalizedPackages, End) && ReadArray(Ar, Header.PackageRedirects, End)
				&& (Header.SerializedVersion < Version::RefOnlyPackages || ReadArray(Ar, RefOnlyIds, End));
		}

		Ar.Seek(Align(Ar.Tell(), 8));
		int32_t LocalizedCount = 0, RedirectCount = 0, RefOnlyCount = 0;
		uint32_t Reserved = 0;
		if (!CanRead(Ar, sizeof(LocalizedCount) + sizeof(RedirectCount) + sizeof(RefOnlyCount) + sizeof(Reserved), End))
			return false;

		Ar << LocalizedCount << RedirectCount << RefOnlyCount << Reserved;
		return Reserved == 0 && ReadArray(Ar, Header.LocalizedPackages, LocalizedCount, End)
			&& ReadArray(Ar, Header.PackageRedirects, RedirectCount, End) && ReadArray(Ar, RefOnlyIds, RefOnlyCount, End);
	}

	bool ReadReferenceGraph(FArchive& Ar, FIoContainerHeaderReferenceGraph& Graph, int64_t End)
	{
		return ReadArray(Ar, Graph.PackageIds, End) && ReadArray(Ar, Graph.PackageIndices, End);
	}

	bool ReadSoftReferences(FArchive& Ar, FIoContainerHeaderSoftPackageReferences& References, int64_t End)
	{
		if (!CanRead(Ar, sizeof(uint32_t), End))
			return false;

		Ar << References.bContainsSoftPackageReferences;
		return !References.bContainsSoftPackageReferences || ReadReferenceGraph(Ar, References, End);
	}

	bool ReadHeader(FArchive& Ar, FIoContainerHeader& Header, std::vector<uint8_t>& StoreEntriesData)
	{
		const auto End = Ar.TotalSize();
		uint32_t Signature = 0, VersionNumber = 0;
		if (!CanRead(Ar, sizeof(Signature) + sizeof(VersionNumber) + sizeof(FIoContainerId), End))
			return false;

		Ar << Signature << VersionNumber;
		if (Signature != FIoContainerHeader::Signature)
			return false;

		const auto HeaderVersion = static_cast<Version>(VersionNumber);
		if (HeaderVersion < Version::LocalizedPackages || HeaderVersion > Version::Latest)
			return false;

		Header.SerializedVersion = HeaderVersion;
		Ar << Header.ContainerId;
		if (HeaderVersion == Version::LocalizedPackages)
		{
			if (!CanRead(Ar, sizeof(uint32_t), End))
				return false;
			Ar.SeekCur<uint32_t>(); // Package count is repeated in the package ID array.
		}

		if (!ReadPackageArrays(Ar, Header.PackageIds, StoreEntriesData, HeaderVersion)
			|| (HeaderVersion >= Version::OptionalSegmentPackages
				&& !ReadPackageArrays(Ar, Header.OptionalSegmentPackageIds, Header.OptionalSegmentStoreEntries, HeaderVersion))
			|| !LoadNameBatch(Ar, Header.RedirectsNameMap) || !ReadNameTables(Ar, Header))
			return false;

		if (HeaderVersion == Version::SoftPackageReferences)
			return ReadSoftReferences(Ar, Header.SoftPackageReferences, End);
		if (HeaderVersion < Version::SoftPackageReferencesOffset)
			return true;

		auto& SerialInfo = Header.SoftPackageReferencesSerialInfo;
		if (!CanRead(Ar, sizeof(SerialInfo.Offset) + sizeof(SerialInfo.Size), End))
			return false;
		Ar << SerialInfo.Offset << SerialInfo.Size;
		if (SerialInfo.Size <= 0)
			return HeaderVersion < Version::AlignedArrays;
		if (SerialInfo.Offset < Ar.Tell() || SerialInfo.Offset > End - SerialInfo.Size)
			return false;

		Ar.Seek(SerialInfo.Offset + SerialInfo.Size);
		return true;
	}

	bool IsStoreViewInBounds(const FFilePackageStoreEntryArrayView& View, const uint8_t* Data, size_t Size, size_t PayloadOffset, size_t ElementSize)
	{
		if (View.Num() == 0)
			return true;
		const auto Offset = size_t(reinterpret_cast<const uint8_t*>(&View) - Data) + View.Offset();
		return Offset >= PayloadOffset && Offset <= Size && View.Num() <= (Size - Offset) / ElementSize;
	}

	bool BuildPackageStore(FIoContainerHeader& Header, std::vector<uint8_t>& StoreEntriesData)
	{
		const bool bLegacy = Header.SerializedVersion < Version::NoExportInfo;
		const size_t EntrySize = bLegacy ? sizeof(FLegacyFilePackageStoreEntry) : sizeof(FFilePackageStoreEntry);
		const size_t Count = Header.PackageIds.size();
		if (Count > StoreEntriesData.size() / EntrySize || Header.OptionalSegmentPackageIds.size() > Header.OptionalSegmentStoreEntries.size() / EntrySize)
			return false;

		auto* Data = StoreEntriesData.data();
		Header.PackageStore.reserve(Count);
		for (size_t i = 0; i < Count; i++)
		{
			auto* Entry = bLegacy ? &reinterpret_cast<FLegacyFilePackageStoreEntry*>(Data)[i].Entry
				: &reinterpret_cast<FFilePackageStoreEntry*>(Data)[i];
			if (!IsStoreViewInBounds(Entry->ImportedPackages, Data, StoreEntriesData.size(), Count * EntrySize, sizeof(FPackageId))
				|| !IsStoreViewInBounds(Entry->ShaderMapHashes, Data, StoreEntriesData.size(), Count * EntrySize, sizeof(uint64_t)))
				return false;
			Header.PackageStore.insert_or_assign(Header.PackageIds[i], Entry);
		}
		return true;
	}
}

FArchive& operator<<(FArchive& Ar, FIoContainerHeader& ContainerHeader)
{
	FIoContainerHeader Header;
	if (ReadHeader(Ar, Header, Header.StoreEntriesData) && BuildPackageStore(Header, Header.StoreEntriesData))
		ContainerHeader = std::move(Header);
	else
		LogWarn("Invalid or unsupported IoStore container header.");
	return Ar;
}

bool FIoContainerHeader::ReadSoftPackageReferences(FArchive& Ar)
{
	const auto& [Offset, Size] = SoftPackageReferencesSerialInfo;
	if (SerializedVersion < Version::SoftPackageReferencesOffset || Offset < 0 || Size <= 0 || Offset > Ar.TotalSize() - Size)
		return false;

	const auto SavedOffset = Ar.Tell();
	const auto End = Offset + Size;
	Ar.Seek(Offset);
	FIoContainerHeaderSoftPackageReferences References;
	FIoContainerHeaderReferenceGraph RefOnlyReferences;
	bool bRead = ReadSoftReferences(Ar, References, End);
	if (bRead && References.bContainsSoftPackageReferences && !RefOnlyPackages.PackageIds.empty())
	{
		if (SerializedVersion >= Version::AlignedArrays)
		{
			const auto PackageIdsOffset = Ar.Tell() - Offset + int64_t(sizeof(int32_t));
			Ar.SeekCur(Align(PackageIdsOffset, 8) - PackageIdsOffset);
		}
		bRead = ReadReferenceGraph(Ar, RefOnlyReferences, End);
	}
	Ar.Seek(SavedOffset);
	if (bRead)
	{
		SoftPackageReferences = std::move(References);
		RefOnlyPackages.SoftPackageReferences = std::move(RefOnlyReferences);
	}
	return bRead;
}

const FLegacyFilePackageStoreEntry* FIoContainerHeader::FindLegacyPackageStoreEntry(const FPackageId& PackageId) const
{
	if (SerializedVersion >= Version::NoExportInfo)
		return nullptr;
	const auto It = PackageStore.find(PackageId);
	return It == PackageStore.end() ? nullptr : reinterpret_cast<const FLegacyFilePackageStoreEntry*>(
		reinterpret_cast<const uint8_t*>(It->second) - 2 * sizeof(int32_t));
}

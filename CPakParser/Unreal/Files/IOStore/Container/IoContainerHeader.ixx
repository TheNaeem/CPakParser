module;

#include "parallel_hashmap/phmap.h"

export module CPakParser.IOStore.ContainerHeader;

import CPakParser.Map;
import CPakParser.Package.Id;
import CPakParser.Names.MappedName;
import CPakParser.IOStore.ContainerId;

export class FFilePackageStoreEntryArrayView
{
	uint32_t ArrayNum = 0;
	uint32_t OffsetToDataFromThis = 0;

public:
	__forceinline uint32_t Num() const { return ArrayNum; }
	__forceinline uint32_t Offset() const { return OffsetToDataFromThis; }
	__forceinline const uint8_t* Data() const { return reinterpret_cast<const uint8_t*>(this) + OffsetToDataFromThis; }
	__forceinline uint8_t* Data() { return reinterpret_cast<uint8_t*>(this) + OffsetToDataFromThis; }
};

export template<typename T>
class TFilePackageStoreEntryCArrayView : public FFilePackageStoreEntryArrayView
{
public:
	__forceinline const T* Data() const { return reinterpret_cast<const T*>(FFilePackageStoreEntryArrayView::Data()); }
	__forceinline T* Data() { return reinterpret_cast<T*>(FFilePackageStoreEntryArrayView::Data()); }

	__forceinline const T* begin() const { return Data(); }
	__forceinline T* begin() { return Data(); }

	__forceinline const T* end() const { return Data() + ArrayNum; }
	__forceinline T* end() { return Data() + ArrayNum; }

	__forceinline const T& operator[](uint32_t Index) const { return Data()[Index]; }
	__forceinline T& operator[](uint32_t Index) { return Data()[Index]; }
};

export struct FFilePackageStoreEntry
{
	TFilePackageStoreEntryCArrayView<FPackageId> ImportedPackages;
	FFilePackageStoreEntryArrayView ShaderMapHashes; // Hash width depends on the engine, so expose the payload as bytes.
};

export struct FLegacyFilePackageStoreEntry
{
	int32_t ExportCount;
	int32_t ExportBundleCount;
	FFilePackageStoreEntry Entry;
};

export struct FIoContainerHeaderPackageRedirect
{
	FPackageId SourcePackageId;
	FPackageId TargetPackageId;
	FMappedName SourcePackageName;
};

export struct FIoContainerHeaderLocalizedPackage
{
	FPackageId SourcePackageId;
	FMappedName SourcePackageName;
};

export enum class EIoContainerHeaderVersion : uint32_t
{
	Initial = 0,
	LocalizedPackages = 1,
	OptionalSegmentPackages = 2,
	NoExportInfo = 3,
	SoftPackageReferences = 4,
	SoftPackageReferencesOffset = 5,
	RefOnlyPackages = 6,
	AlignedArrays = 7,

	LatestPlusOne,
	Latest = LatestPlusOne - 1
};

export struct FIoContainerHeaderReferenceGraph
{
	std::vector<FPackageId> PackageIds;
	std::vector<uint8_t> PackageIndices;
};

export struct FIoContainerHeaderSoftPackageReferences : FIoContainerHeaderReferenceGraph
{
	bool bContainsSoftPackageReferences = false;
};

export struct FIoContainerHeaderRefOnlyPackages
{
	std::vector<FPackageId> PackageIds;
	FIoContainerHeaderReferenceGraph SoftPackageReferences;
};

export struct FIoContainerHeaderSerialInfo
{
	int64_t Offset = -1;
	int64_t Size = -1;
};

export struct FIoContainerHeader
{
	enum
	{
		Signature = 0x496f436e
	};

	using Version = EIoContainerHeaderVersion;

	TMap<FPackageId, FFilePackageStoreEntry*> PackageStore;
	FIoContainerId ContainerId;
	std::vector<FPackageId> PackageIds;
	std::vector<FPackageId> OptionalSegmentPackageIds;
	std::vector<uint8_t> OptionalSegmentStoreEntries;
	std::vector<std::string> RedirectsNameMap;
	std::vector<struct FIoContainerHeaderLocalizedPackage> LocalizedPackages;
	std::vector<struct FIoContainerHeaderPackageRedirect> PackageRedirects;
	EIoContainerHeaderVersion SerializedVersion = EIoContainerHeaderVersion::Initial;
	FIoContainerHeaderSerialInfo SoftPackageReferencesSerialInfo;
	FIoContainerHeaderSoftPackageReferences SoftPackageReferences;
	FIoContainerHeaderRefOnlyPackages RefOnlyPackages;

	friend FArchive& operator<<(FArchive& Ar, FIoContainerHeader& ContainerHeader);
	bool ReadSoftPackageReferences(FArchive& Ar);
	const FLegacyFilePackageStoreEntry* FindLegacyPackageStoreEntry(const FPackageId& PackageId) const;

	__forceinline bool IsValid()
	{
		return ContainerId.IsValid();
	}

private:

	std::vector<uint8_t> StoreEntriesData;
};

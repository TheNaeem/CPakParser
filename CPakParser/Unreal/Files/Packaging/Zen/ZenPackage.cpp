module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <string>

module CPakParser.Zen.Package;

import CPakParser.Core.GlobalContext;
import CPakParser.Logging;
import CPakParser.Core;
import CPakParser.Package.ObjectIndex;
import CPakParser.Packaging.LazyPackage;
import CPakParser.Zen.Data;
// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FExportArchive::ExportBufferBegin.
import CPakParser.Serialization.MemoryReader;
import CPakParser.Structs.LevelSaveRecord;

// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: FAsyncPackage2::EventDrivenIndexToObject.
UObjectPtr UZenPackage::IndexToObject(const FZenPackageData& PackageData, FPackageObjectIndex Index)
{
	if (Index.IsNull())
		return {};

	if (Index.IsExport())
	{
		return PackageData.GetExportReference(Index.ToExport());
	}

	if (Index.IsScriptImport())
	{
		return PackageData.ObjectArray->FindScriptObject(Index);
	}

	const auto& PackageIds = PackageData.Header.ImportedPackageIds;
	if (Index.IsPackageImport() && Index.GetImportedPackageIndex() < PackageIds.size())
	{
		return UObjectPtr(std::make_shared<ULazyPackageObject>(PackageIds[Index.GetImportedPackageIndex()]));
	}

	return {};
}

void UZenPackage::ProcessExports(FZenPackageData& PackageData)
{
	PackageData.Exports.resize(PackageData.Header.ExportCount);

	for (size_t i = 0; i < PackageData.Exports.size(); i++)
	{
		if (!PackageData.Exports[i].Object)
			PackageData.Exports[i].Object = std::make_shared<UObject>();
	}
	Exports.reserve(PackageData.ExportState.LoadTargetOnly ? 1 : PackageData.Exports.size());

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: CreateRuntimeExports and FExportArchive::ExportBufferBegin.
	auto& Header = PackageData.Header;
	uint64_t ExportOffset = 0;

	for (size_t i = 0; i < Header.ExportBundleEntries.size(); i++)
	{
		auto& ExportBundle = Header.ExportBundleEntries[i];
		if (ExportBundle.LocalExportIndex >= Header.ExportCount)
			continue; // Verse cells follow UObject exports in the same command list.

		if (ExportBundle.CommandType == FExportBundleEntry::ExportCommandType_Create)
		{
			CreateExport(PackageData, PackageData.Exports, ExportBundle.LocalExportIndex);
			continue;
		}

		if (ExportBundle.CommandType != FExportBundleEntry::ExportCommandType_Serialize)
			continue;

		const auto& ExportMapEntry = Header.ExportMap[ExportBundle.LocalExportIndex];
		PackageData.Reader->Seek(Header.bLegacyExportOrder ? ExportOffset : ExportMapEntry.CookedSerialOffset);
		if (Header.bLegacyExportOrder)
			ExportOffset += ExportMapEntry.CookedSerialSize;

		auto Export = TrySerializeExport(PackageData, ExportBundle.LocalExportIndex);

		if (Export.has_value())
		{
			Exports.push_back(std::move(*Export));
			PackageData.Exports[ExportBundle.LocalExportIndex].bSerialized = true;
		}
	}

	// CPakParser keeps every export that another one can point at. No Unreal equivalent.
	if (!PackageData.ExportState.LoadTargetOnly)
	{
		for (auto& Export : PackageData.Exports)
		{
			if (!Export.bSerialized)
				UnserializedExports.push_back(std::move(Export.Object));
		}
	}
}

void UZenPackage::CreateExport(FZenPackageData& PackageData, std::vector<FExportObject>& Exports, int32_t LocalExportIndex) // TODO: make it return object of passed in type
{
	auto& Header = PackageData.Header;
	auto& Export = Header.ExportMap[LocalExportIndex];
	auto& ObjectName = Header.NameMap.GetName(Export.ObjectName);

	bool IsTargetObject = ObjectName == PackageData.ExportState.TargetObjectName;

	if (IsTargetObject)
	{
		Exports[LocalExportIndex].Object = PackageData.ExportState.TargetObject;
	}
	else if (PackageData.ExportState.LoadTargetOnly)
		return;
	
	UObjectPtr& Object = Exports[LocalExportIndex].Object;
	auto& TemplateObject = Exports[LocalExportIndex].TemplateObject;

	Object->OwningPackage = this;
	TemplateObject = IndexToObject(PackageData, Export.TemplateIndex);

	if (!TemplateObject)
	{
		LogError("Template object could not be loaded for zen package.");
		return;
	}

	Object->Name = ObjectName;

	if (!Object->Class)
		Object->Class = IndexToObject(PackageData, Export.ClassIndex).As<UClass>();

	if (!Object->Outer)
		Object->Outer = Export.OuterIndex.IsNull() ? UObjectPtr::Unowned(this) : IndexToObject(PackageData, Export.OuterIndex);

	if (UStructPtr Struct = Object.As<UStruct>())
	{
		if (!Struct->GetSuper())
			Struct->SetSuper(IndexToObject(PackageData, Export.SuperIndex).As<UStruct>());
	}

	Object->ObjectFlags = UObject::Flags(Export.ObjectFlags | RF_NeedLoad | RF_NeedPostLoad | RF_NeedPostLoadSubobjects | RF_WasLoaded); // TODO; remove flags lol idk why i put this here
}

std::optional<UObjectPtr> UZenPackage::TrySerializeExport(FZenPackageData& PackageData, int32_t LocalExportIndex)
{
	auto& Export = PackageData.Header.ExportMap[LocalExportIndex];
	auto& ExportObject = PackageData.Exports[LocalExportIndex];
	UObjectPtr& Object = ExportObject.Object;

	if (PackageData.ExportState.LoadTargetOnly and Object != PackageData.ExportState.TargetObject)
		return std::nullopt;

	Object->ClearFlags(RF_NeedLoad);

	/*if (Object->HasAnyFlags(RF_ClassDefaultObject)) // TODO
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(SerializeDefaultObject);
		Object->GetClass()->SerializeDefaultObject(Object, Ar);
	}*/

	// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: bound the archive to the current export.
	auto& Reader = static_cast<FMemoryReader&>(*PackageData.Reader);
	const auto PackageLimit = Reader.TotalSize();
	Reader.SetLimitSize(Reader.Tell() + Export.CookedSerialSize);
	// FortniteGame ULevelSaveRecord::Serialize: a custom header comes before the properties. No public Unreal source.
	for (const UStruct* Struct = Object->Class.Get(); Struct; Struct = Struct->GetSuper().Get())
	{
		if (Struct->Name == "LevelSaveRecord")
		{
			FLevelSaveRecordHeader Header;
			Reader << Header;
			break;
		}
	}

	Object->Serialize(Reader);
	Reader.SetLimitSize(PackageLimit);

	Log("Serialized export %s", Object->Name.c_str());

	return Object;
}

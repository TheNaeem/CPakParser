module;

#include "Core/Defines.h"

export module CPakParser.Zen.Package;

// CPakParser module ownership. No Unreal equivalent.
export import CPakParser.Core.GlobalContext;
export import CPakParser.Files.ExportState;
import CPakParser.Core;
import CPakParser.Zen.Data;
import <vector>;

export struct FExportObject
{
	UObjectPtr Object;
	UObjectPtr TemplateObject;
	bool bSerialized = false;
};

export struct FZenPackageData
{
	TObjectPtr<class UZenPackage> Package;
	FObjectArray* ObjectArray = nullptr;
	FSharedAr Reader;
	FExportState ExportState;
	FZenPackageHeaderData Header;
	std::vector<FExportObject> Exports;

	// The package owns its exports, so references between them are unowned. A partial load leaves the other exports blank and
	// does not keep them, so those references own them. No Unreal equivalent.
	__forceinline UObjectPtr GetExportReference(size_t Index) const
	{
		const auto& Object = Exports[Index].Object;
		if (ExportState.LoadTargetOnly && Object.Get() != ExportState.TargetObject.Get())
			return Object;
		return UObjectPtr::Unowned(Object.Get());
	}

	__forceinline bool HasFlags(uint32_t Flags)
	{
		return Header.HasFlags(Flags);
	}
};

export class UZenPackage : public UPackage
{
public:

	UZenPackage(FZenPackageHeaderData& InHeader, TSharedPtr<GContext>& InContext)
	{
		Name = InHeader.PackageName;
		Context = InContext;
	}

	void ProcessExports(FZenPackageData& PackageData);
	void CreateExport(FZenPackageData& PackageData, std::vector<FExportObject>& Exports, int32_t LocalExportIndex);
	std::optional<UObjectPtr> TrySerializeExport(FZenPackageData& PackageData, int32_t LocalExportIndex);

	static UObjectPtr IndexToObject(const FZenPackageData& PackageData, FPackageObjectIndex Index);
};
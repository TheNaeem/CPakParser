module;

#include "Core/Defines.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:Package;

import :ForwardDeclarations;
export import CPakParser.Core;

export typedef TObjectPtr<class UPackage> UPackagePtr;

export class UPackage : public UObject 
{
protected:

	TWeakPtr<GContext> Context;
	std::vector<UObjectPtr> Exports;
	std::vector<UObjectPtr> UnserializedExports; // Other exports can still point at these

	// CPakParser keeps the package alive while a caller holds one of its exports. No Unreal equivalent.
	__forceinline UObjectPtr RetainExport(const UObjectPtr& Export)
	{
		return TSharedPtr<UObject>(shared_from_this(), Export.Get());
	}

public:

	// The exports refer to each other and to the package, so hold the package while using them.
	__forceinline std::vector<UObjectPtr>& GetExports()
	{
		return Exports;
	}

	__forceinline UObjectPtr GetFirstExport()
	{
		return Exports.size() ? RetainExport(Exports[0]) : nullptr;
	}

	__forceinline UObjectPtr GetExportByName(std::string_view InName)
	{
		for (auto&& Export : Exports)
		{ 
			if (Export->GetNameString() == InName)
				return RetainExport(Export);
		}

		return nullptr;
	}
};

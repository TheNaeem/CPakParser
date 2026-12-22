export module CPakParser.Files.ExportState;

import CPakParser.Core;
import <string>;
// CPakParser allocates the selected export once per load. No Unreal equivalent.
import <memory>;

export struct FExportState
{
	UObjectPtr TargetObject = nullptr;
	std::string TargetObjectName = {};
	bool LoadTargetOnly = false;

	// CPakParser constructs the selected export directly in the load state. No Unreal equivalent.
	template <typename T>
	static FExportState ForObject(const std::string& Name)
	{
		return { UObjectPtr(std::make_shared<T>()), Name, true };
	}
};

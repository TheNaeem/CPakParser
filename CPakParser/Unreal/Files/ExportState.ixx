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

	// CPakParser uses the same target selection for indexed and IoStore loads. No Unreal equivalent.
	template <typename T>
	static FExportState ForObject(const std::string& Name)
	{
		FExportState State;
		State.TargetObject = std::make_shared<T>();
		State.TargetObjectName = Name;
		State.LoadTargetOnly = true;
		return State;
	}
};

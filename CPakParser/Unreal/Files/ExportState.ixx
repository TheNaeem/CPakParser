export module CPakParser.Files.ExportState;

import CPakParser.Core;
import <string>;

export struct FExportState
{
	UObjectPtr TargetObject = nullptr;
	std::string TargetObjectName = {};
	bool LoadTargetOnly = false;
};
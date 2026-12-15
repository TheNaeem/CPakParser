module;

#include "Core/Defines.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext:DiskFile;

import CPakParser.Core;
import CPakParser.Files.ExportState;
import :ForwardDeclarations;
import <string>;
import <vector>;
import :Package;

export class IDiskFile
{
public:

	virtual std::string GetDiskPath() = 0;
	virtual std::vector<uint8_t> ReadEntry(FFileEntryInfo& Entry) = 0;
	virtual UPackagePtr CreatePackage(FArchive& Ar, TSharedPtr<GContext> Context, FExportState& ExportState) = 0;
};

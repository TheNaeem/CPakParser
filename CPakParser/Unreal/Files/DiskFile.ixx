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
	// CPakParser adds the file's entries to the library. Later mounts override earlier ones. No Unreal equivalent.
	virtual bool MountDirectoryIndex(FGameFileManager& GameFiles) = 0;
	// CPakParser passes the source entry to the package reader. No Unreal equivalent.
	virtual UPackagePtr CreatePackage(FArchive& Ar, FFileEntryInfo& Entry, TSharedPtr<GContext> Context, FExportState& ExportState) = 0;
};

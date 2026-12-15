module;

#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core.GlobalContext;

import CPakParser.Core;
import CPakParser.Encryption.EncryptionKeyManager;
export import :ForwardDeclarations;
export import :GameFileManager;
export import :Package;
export import :DiskFile;
export import :FileEntry;
export import :IoStoreReader;
export import :IoStoreToc;
export import :GlobalTocData;
import CPakParser.Map;
import CPakParser.Versions.PackageFileVersion;

export class GContext
{
public:

	FEncryptionKeyManager EncryptionKeyManager;
	FGameFileManager FilesManager;
	FGlobalTocData GlobalToc;
	TMap<std::string, UObjectPtr> ObjectArray;
	FPackageFileVersion GPackageFileUEVersion{ VER_UE4_AUTOMATIC_VERSION, EUnrealEngineObjectUE5Version::AUTOMATIC_VERSION };
};

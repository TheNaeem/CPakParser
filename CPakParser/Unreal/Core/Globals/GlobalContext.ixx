module;

#include "parallel_hashmap/phmap.h"

export module CPakParser.Core.GlobalContext;

import CPakParser.Core;
import CPakParser.Encryption.EncryptionKeyManager;
import CPakParser.Files.GameFileManager;
import CPakParser.IOStore.GlobalTocData;
import CPakParser.Map;
import CPakParser.Versions.PackageFileVersion;

export extern "C++"
{
class GContext
{
public:

	FEncryptionKeyManager EncryptionKeyManager;
	FGameFileManager FilesManager;
	FGlobalTocData GlobalToc;
	TMap<std::string, UObjectPtr> ObjectArray;
	FPackageFileVersion GPackageFileUEVersion{ VER_UE4_AUTOMATIC_VERSION, EUnrealEngineObjectUE5Version::AUTOMATIC_VERSION };
};
}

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
export import :ObjectArray;
import CPakParser.Map;
import CPakParser.Versions.PackageFileVersion;
// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: mounted on-demand state.
import CPakParser.IOStore.OnDemand;
import CPakParser.Files.Provider;

export class GContext
{
public:

	// CPakParser reads every archive through one provider. No Unreal equivalent.
	TSharedPtr<IFileProvider> Provider;
	FEncryptionKeyManager EncryptionKeyManager;
	FGameFileManager FilesManager;
	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: on-demand chunk backend.
	TSharedPtr<FOnDemandIoStore> OnDemandStore;
	FGlobalTocData GlobalToc;
	FObjectArray ObjectArray;
	FPackageFileVersion GPackageFileUEVersion{ VER_UE4_AUTOMATIC_VERSION, EUnrealEngineObjectUE5Version::AUTOMATIC_VERSION };
};

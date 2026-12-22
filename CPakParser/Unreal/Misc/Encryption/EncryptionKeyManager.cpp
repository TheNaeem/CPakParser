module;

#include "../Multithreading/Lock.h"
#include "parallel_hashmap/phmap.h"

module CPakParser.Encryption.EncryptionKeyManager;

import CPakParser.Encryption.AES;
import CPakParser.Map;
import CPakParser.Misc.FGuid;

// CPakParser lets a later key replace a wrong one. No Unreal equivalent.
void FEncryptionKeyManager::AddKey(const FGuid& InGuid, const FAESKey InKey)
{
	SCOPE_LOCK(CriticalSection);

	Keys.insert_or_assign(InGuid, InKey);
}

bool FEncryptionKeyManager::GetKey(const FGuid& InGuid, FAESKey& OutKey)
{
	SCOPE_LOCK(CriticalSection);

	if (!Keys.contains(InGuid)) return false;

	OutKey = Keys[InGuid];
	return true;
}

bool const FEncryptionKeyManager::HasKey(const FGuid& InGuid)
{
	SCOPE_LOCK(CriticalSection);
	return Keys.contains(InGuid);
}

const TMap<FGuid, FAESKey>& FEncryptionKeyManager::GetKeys()
{
	return Keys;
}

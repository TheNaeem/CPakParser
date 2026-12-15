module;

#include "parallel_hashmap/phmap.h"

export module CPakParser.Encryption.EncryptionKeyManager;

import CPakParser.Encryption.AES;
import CPakParser.Map;
import CPakParser.Misc.FGuid;
import <mutex>;

export class FEncryptionKeyManager
{
public:

	void AddKey(const FGuid& InGuid, const FAESKey InKey);

	bool GetKey(const FGuid& InGuid, FAESKey& OutKey);

	bool const HasKey(const FGuid& InGuid);

	const TMap<FGuid, FAESKey>& GetKeys();

private:

	TMap<FGuid, FAESKey> Keys;
	std::mutex CriticalSection;
};

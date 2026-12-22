module;

#include "Core/Defines.h"
#include <stdexcept>

export module CPakParser.Paks.PakReader;

import CPakParser.Encryption.AES;
import CPakParser.Encryption.EncryptionKeyManager;
import CPakParser.Misc.FGuid;
import CPakParser.Paks.PakEntry;
import CPakParser.Core;
import CPakParser.Paks.PakFile;
import CPakParser.Paks.PakInfo;

export class FPakNoEncryption
{
public:
	enum
	{
		Alignment = 1,
	};

	static __forceinline int64_t AlignReadRequest(int64_t Size)
	{
		return Size;
	}

	static __forceinline void DecryptBlock(uint8_t*, int64_t, const FPakInfo&, FEncryptionKeyManager&, const FIoEncryptionIV&, int64_t)
	{
	}
};

export class FPakSimpleEncryption
{
public:

	enum
	{
		Alignment = FAESKey::AESBlockSize,
	};

	static __forceinline int64_t AlignReadRequest(int64_t Size)
	{
		return Align(Size, Alignment);
	}

	static __forceinline void DecryptBlock(uint8_t* Data, int64_t Size, const FPakInfo& Info, FEncryptionKeyManager& KeyManager, const FIoEncryptionIV& IV, int64_t Offset)
	{
		FAESKey Key;
		if (Size && (!KeyManager.GetKey(Info.EncryptionKeyGuid, Key) || !Key.DecryptData(Data, Size, Info.EncryptionMethod, &IV, Offset)))
		{
			throw std::runtime_error("Could not decrypt PAK entry");
		}
	}
};

export template <typename Encryption = FPakNoEncryption>
class FPakReader : public FArchive
{
	FEncryptionKeyManager& KeyManager;
	int64_t OffsetToFile;
	int64_t ReadPos;
	TSharedPtr<FPakFile> Pak;
	FPakEntry Entry;
	bool bCompressed;
	bool bValid = true;

public:

	FPakReader(TSharedPtr<FPakFile> PakFile, FPakEntry InEntry, FEncryptionKeyManager& EncryptionKeyManager);

	bool IsValid() override { return bValid; }
	virtual void Seek(int64_t InPos) override;
	virtual int64_t Tell() override;
	virtual int64_t TotalSize() override;
	virtual void Serialize(void* V, int64_t Length) override;

private:

	bool SerializeInternal(void* V, int64_t Length);
	bool SerializeInternalCompressed(void* V, int64_t Length);
};

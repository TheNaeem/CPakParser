export module CPakParser.Encryption.AES;

import <string>;

export enum class EIoEncryptionMethod : uint8_t
{
	None = 0,
	AES = 1,
	AES_CTR = 2
};

export struct FIoEncryptionIV
{
	uint8_t Bytes[12] = {};
};

export struct FAESKey
{
	static constexpr int KeySize = 32;
	static constexpr int AESBlockSize = 16;

	uint8_t Key[KeySize];

	FAESKey();
	FAESKey(std::string KeyString);

	bool operator==(const FAESKey& Other) const;
	bool IsValid() const;
	std::string ToString();
	void DecryptData(uint8_t* Contents, uint32_t NumBytes) const;
	bool DecryptData(uint8_t* Contents, size_t NumBytes, EIoEncryptionMethod Method, const FIoEncryptionIV* IV = nullptr, uint64_t StartOffset = 0) const;
};

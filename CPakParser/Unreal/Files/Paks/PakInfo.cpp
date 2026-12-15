#include <cstdint>
#include <memory>

import CPakParser.Paks.PakInfo;
import CPakParser.Core;
import CPakParser.Hashing.ShaHash;
import CPakParser.Encryption.AES;
import CPakParser.Logging;

int64_t FPakInfo::GetSerializedSize(int32_t InVersion) const
{
	int64_t Size = sizeof(Magic) + sizeof(Version) + sizeof(IndexOffset) + sizeof(IndexSize) + sizeof(FSHAHash) + sizeof(bEncryptedIndex);
	if (InVersion >= PakFile_Version_EncryptionKeyGuid) Size += sizeof(EncryptionKeyGuid);
	if (InVersion >= PakFile_Version_FNameBasedCompressionMethod) Size += CompressionMethodNameLen * MaxNumCompressionMethods;
	if (InVersion >= PakFile_Version_FrozenIndex && InVersion < PakFile_Version_PathHashIndex) Size += sizeof(bool);
	if (InVersion >= PakFile_Version_PakchunkIndex) Size += sizeof(int32_t);
	if (InVersion >= PakFile_Version_EncryptionMethod) Size += sizeof(EncryptionMethod) + 3 * sizeof(FIoEncryptionIV);

	return Size;
}

void FPakInfo::Serialize(FArchive& Ar, int32_t InVersion)
{
	if (Ar.TotalSize() < (Ar.Tell() + GetSerializedSize(InVersion)))
	{
		Magic = 0;
		return;
	}

	if (InVersion >= PakFile_Version_EncryptionKeyGuid)
	{
		Ar << EncryptionKeyGuid;
	}

	Ar << bEncryptedIndex;
	Ar << Magic;

	if (Magic != PakFile_Magic)
		return;

	Ar << Version;
	if (Version != InVersion)
	{
		Magic = 0;
		return;
	}
	Ar << IndexOffset;
	Ar << IndexSize;
	Ar << IndexHash;

	if (Version < PakFile_Version_IndexEncryption)
	{
		bEncryptedIndex = false;
	}

	if (Version < PakFile_Version_EncryptionKeyGuid)
	{
		EncryptionKeyGuid.Invalidate();
	}

	if (Version >= PakFile_Version_FrozenIndex && Version < PakFile_Version_PathHashIndex)
	{
		bool bIndexIsFrozen = false;
		Ar.Serialize(&bIndexIsFrozen, sizeof(bIndexIsFrozen));

		if (bIndexIsFrozen)
			LogError("Pak frozen with unsupported version");
	}

	if (Version < PakFile_Version_FNameBasedCompressionMethod)
	{
		CompressionMethods.push_back("Zlib");
		CompressionMethods.push_back("Gzip");
		CompressionMethods.push_back("Oodle");

		return;
	}

	int BufSize = CompressionMethodNameLen * MaxNumCompressionMethods;
	auto Methods = std::make_unique<char[]>(BufSize);

	Ar.Serialize(Methods.get(), BufSize);

	for (size_t i = 0; i < MaxNumCompressionMethods; i++)
	{
		const char* MethodString = &Methods[i * CompressionMethodNameLen];

		if (MethodString[0] != 0)
		{
			auto End = static_cast<const char*>(memchr(MethodString, 0, CompressionMethodNameLen));
			if (!End)
			{
				Magic = 0;
				return;
			}
			CompressionMethods.emplace_back(MethodString, End);
		}
	}
	if (Version >= PakFile_Version_PakchunkIndex)
		Ar.SeekCur<int32_t>();
	if (Version >= PakFile_Version_EncryptionMethod)
	{
		Ar.Serialize(&EncryptionMethod, sizeof(EncryptionMethod));
		Ar.Serialize(IndexIV.Bytes, sizeof(IndexIV.Bytes));
		Ar.Serialize(PathHashIndexIV.Bytes, sizeof(PathHashIndexIV.Bytes));
		Ar.Serialize(FullDirectoryIndexIV.Bytes, sizeof(FullDirectoryIndexIV.Bytes));
	}
}

module;

#include <span>
#include <string>
#include <vector>

module CPakParser.Core;

import CPakParser.Unicode;

struct FSerializedNameHeader
{
	FSerializedNameHeader() {}

	FSerializedNameHeader(uint32_t Len, bool bIsUtf16)
	{
		Data[0] = uint8_t(bIsUtf16) << 7 | static_cast<uint8_t>(Len >> 8);
		Data[1] = static_cast<uint8_t>(Len);
	}

	uint8_t IsUtf16() const
	{
		return Data[0] & 0x80u;
	}

	uint32_t Len() const
	{
		return ((Data[0] & 0x7Fu) << 8) + Data[1];
	}

	uint32_t NumBytes() const
	{
		return IsUtf16() ? sizeof(wchar_t) * Len() : sizeof(char) * Len();
	}

	uint8_t Data[2];
};

struct FNameBatchLoader
{
	std::span<const FSerializedNameHeader> Headers;
	std::span<const uint8_t> Strings;
	std::vector<uint8_t> Data;

	bool Read(FArchive& Ar)
	{
		const auto End = Ar.TotalSize();
		uint32_t Num = 0;
		if (End >= 0 && End - Ar.Tell() < int64_t(sizeof(Num)))
			return false;
		Ar << Num;

		if (!Num) return true;

		uint32_t NumStringBytes = 0;
		if (End >= 0 && End - Ar.Tell() < int64_t(sizeof(NumStringBytes) + sizeof(uint64_t)))
			return false;
		Ar << NumStringBytes;
		Ar.SeekCur<uint64_t>(); // Skip the hash version.

		const int64_t NumHashBytes = int64_t(Num) * sizeof(uint64_t);
		const int64_t NumHeaderBytes = int64_t(Num) * sizeof(FSerializedNameHeader);
		const int64_t NumBytes = NumHashBytes + NumHeaderBytes + NumStringBytes;
		if (End >= 0 && NumBytes > End - Ar.Tell())
			return false;
		Data.resize(NumBytes);
		Ar.Serialize(Data.data(), Data.size());

		Headers = std::span<FSerializedNameHeader>{ reinterpret_cast<FSerializedNameHeader*>(Data.data() + NumHashBytes), Num };
		Strings = std::span<uint8_t>{ Data.data() + NumHashBytes + NumHeaderBytes, NumStringBytes };

		return true;
	}

	bool Load(std::vector<std::string>& OutNames)
	{
		std::vector<std::string> Ret(Headers.size());

		size_t NameOffset = 0;
		for (auto i = 0; i < Headers.size(); i++)
		{
			auto&& Header = Headers[i];
			const auto NameBytes = Header.NumBytes();
			if (NameBytes > Strings.size() - NameOffset)
				return false;

			union
			{
				const uint8_t* Data;
				const char* AnsiString;
				const wchar_t* WideString;
			};

			Data = Strings.data() + NameOffset;

			std::string NameString;

			if (Header.IsUtf16())
			{
				// Runtime/Core/Private/UObject/UnrealNames.cpp: wide names. CPakParser keeps them as UTF-8.
				NameString = FUnicode::ToUtf8({ WideString, Header.Len() });
			}
			else
			{
				NameString.assign(AnsiString, Header.Len());
			}

			Ret[i] = NameString;
			NameOffset += NameBytes;
		}

		OutNames = std::move(Ret);
		return true;
	}
};

bool LoadNameBatch(FArchive& Ar, std::vector<std::string>& OutNames)
{
	FNameBatchLoader Loader;
	return Loader.Read(Ar) && Loader.Load(OutNames);
}

std::vector<std::string> LoadNameBatch(FArchive& Ar)
{
	std::vector<std::string> Names;
	LoadNameBatch(Ar, Names);
	return Names;
}

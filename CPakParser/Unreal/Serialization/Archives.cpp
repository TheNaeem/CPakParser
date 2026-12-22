module;

#include "Core/Defines.h"
#include <stdexcept>
#include <string>

module CPakParser.Core;

import CPakParser.Misc.FGuid;
import CPakParser.Unicode;
import CPakParser.Versions.PackageFileVersion;

FArchive::~FArchive()
{
	if (CustomVersions)
		delete CustomVersions;
}

FArchive& operator<<(FArchive& Ar, FPackageFileVersion& Version)
{
	Ar.Serialize(&Version.FileVersionUE4, sizeof(__int32) * 2);

	return Ar;
}

// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
void FArchive::CheckCount(int64_t Count, int64_t MinElementSize)
{
	if (Count < 0 || !CanRead(Count * MinElementSize))
		throw std::runtime_error("Invalid serialized count " + std::to_string(Count));
}

bool FArchive::ReadString(std::string& Value)
{
	int32_t Count = 0;
	if (!CanRead(sizeof(Count)))
		return false;
	*this << Count;
	const auto Length = Count < 0 ? -int64_t(Count) : Count;
	if (!CanRead(Length * (Count < 0 ? sizeof(wchar_t) : 1)))
		return false;
	Value.clear();
	if (Count < 0)
	{
		std::wstring Wide(Length, L'\0');
		Serialize(Wide.data(), Length * sizeof(wchar_t));
		if (Wide.back() != L'\0')
			return false;
		Wide.pop_back();
		Value = FUnicode::ToUtf8(Wide);
	}
	else if (Count > 0)
	{
		Value.resize(Length);
		Serialize(Value.data(), Length);
		if (Value.back() != '\0')
			return false;
		Value.pop_back();
	}
	return true;
}

FArchive& operator<<(FArchive& Ar, std::string& InString)
{
	int32_t SaveNum = 0;
	Ar << SaveNum;

	bool bLoadUnicodeChar = SaveNum < 0;
	if (bLoadUnicodeChar) SaveNum = -SaveNum;

	if (!SaveNum) return Ar;

	Ar.CheckCount(SaveNum, bLoadUnicodeChar ? sizeof(wchar_t) : 1);

	if (bLoadUnicodeChar)
	{
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization. Strings are kept as UTF-8.
		std::wstring Wide(SaveNum, L'\0');
		Ar.Serialize(Wide.data(), SaveNum * sizeof(wchar_t));
		Wide.resize(wcsnlen(Wide.data(), Wide.size()));
		InString = FUnicode::ToUtf8(Wide);
	}
	else
	{
		InString.resize(SaveNum);
		Ar.Serialize(&InString[0], SaveNum);
		if (InString.back() == '\0')
			InString.pop_back(); // The terminator is not part of the string
	}

	return Ar;
}

FArchive& operator<<(FArchive& Ar, int32_t& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, uint32_t& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, uint64_t& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, int64_t& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, uint8_t& InByte)
{
	Ar.Serialize(&InByte, sizeof(InByte));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, int8_t& InByte)
{
	Ar.Serialize(&InByte, sizeof(InByte));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, int16_t& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, uint16_t& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}


FArchive& operator<<(FArchive& Ar, float& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, double& InNum)
{
	Ar.Serialize(&InNum, sizeof(InNum));
	return Ar;
}

FArchive& operator<<(FArchive& Ar, bool& InBool)
{
	uint32_t UBool;
	Ar.Serialize(&UBool, sizeof(UBool));

	InBool = UBool;

	return Ar;
}

// Runtime/Core/Public/Serialization/Archive.h: FArchive::GetCustomVersions.
FCustomVersionContainer& FArchive::GetCustomVersions()
{
	if (!CustomVersions)
		CustomVersions = new FCustomVersionContainer;

	return *CustomVersions;
}

int32_t FArchive::CustomVer(const FGuid& Key) 
{
	auto* CustomVersion = GetCustomVersions().TryGetVersion(Key);

	return CustomVersion ? CustomVersion->Version : -1;
}

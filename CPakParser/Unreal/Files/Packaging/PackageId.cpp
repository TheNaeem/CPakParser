#include <algorithm>
#include <cctype>

import CPakParser.Package.Id;
import CPakParser.Hashing.CityHash;
import CPakParser.Core;
import CPakParser.Unicode;

FPackageId::FPackageId(std::string Name)
{
	// Runtime/Core/Private/IO/PackageId.cpp: FPackageId::FromName hashes the lowercase UTF-16 name.
	auto NameW = FUnicode::FromUtf8(Name);

	std::transform(NameW.begin(), NameW.end(), NameW.begin(),
		[](wchar_t c) { return c < 0x80 ? static_cast<wchar_t>(std::tolower(c)) : c; });

	Id = CityHash64(reinterpret_cast<const char*>(NameW.data()), NameW.size() * 2 /* size of bytes */);
}
export module CPakParser.Curves.CurveKeys;

import CPakParser.Core;
import CPakParser.Core.FName;
import <string>;

// Runtime/Engine/Public/Curves/NameCurve.h: FNameCurveKey.
export struct FNameCurveKey
{
	float Time = 0;
	FName Name;

	friend FArchive& operator<<(FArchive& Ar, FNameCurveKey& Value)
	{
		return Ar << Value.Time << Value.Name;
	}
};
// Runtime/Engine/Public/Curves/StringCurve.h: FStringCurveKey.
export struct FStringCurveKey
{
	float Time = 0;
	std::string String;

	friend FArchive& operator<<(FArchive& Ar, FStringCurveKey& Value)
	{
		return Ar << Value.Time << Value.String;
	}
};

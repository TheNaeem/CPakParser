export module CPakParser.Math.PerQualityLevel;

import CPakParser.Core;
import <vector>;
import <utility>;

// Runtime/Engine/Public/PerQualityLevelProperties.h: TPerQualityLevelProperty::Serialize.
export template <typename T>
struct TPerQualityLevelProperty
{
	bool bCooked = false;
	T Default{};
	std::vector<std::pair<int32_t, T>> PerQuality;

	friend FArchive& operator<<(FArchive& Ar, TPerQualityLevelProperty& Property)
	{
		Ar << Property.bCooked << Property.Default;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Property.PerQuality;
		return Ar;
	}
};

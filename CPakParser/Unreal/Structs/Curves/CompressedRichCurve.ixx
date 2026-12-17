export module CPakParser.Curves.CompressedRichCurve;

import CPakParser.Core;
import <vector>;

// Runtime/Engine/Classes/Curves/RichCurve.h: FCompressedRichCurve.
export struct FCompressedRichCurve
{
	uint8_t CompressionFormat = 0;
	uint8_t KeyTimeCompressionFormat = 0;
	uint8_t PreInfinityExtrap = 0;
	uint8_t PostInfinityExtrap = 0;
	int32_t NumKeysOrConstant = 0;
	std::vector<uint8_t> CompressedKeys;

	friend FArchive& operator<<(FArchive& Ar, FCompressedRichCurve& Value)
	{
		Ar << Value.CompressionFormat << Value.KeyTimeCompressionFormat << Value.PreInfinityExtrap
			<< Value.PostInfinityExtrap << Value.NumKeysOrConstant;
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.CompressedKeys);
		return Ar;
	}
};

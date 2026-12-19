#include <cstddef>

import CPakParser.Compression.ZStandard;

// Engine/Source/ThirdParty/zstd/1.5.7/lib/zstd.h: ZSTD_decompress and ZSTD_isError.
extern "C"
{
	std::size_t ZSTD_decompress(void* dst, std::size_t dstCapacity, const void* src, std::size_t srcSize);
	unsigned ZSTD_isError(std::size_t code);
}

// CPakParser wrapper around ZSTD_decompress. No Unreal equivalent.
bool ZStandard::Decompress(const void* compressedData, std::size_t compressedSize, void* outDecompressedData, std::size_t decompressedSize)
{
	const auto Size = ZSTD_decompress(outDecompressedData, decompressedSize, compressedData, compressedSize);
	return Size == decompressedSize && !ZSTD_isError(Size);
}

// CPakParser compression module. No Unreal equivalent.
export module CPakParser.Compression.ZStandard;

import <cstddef>;

export namespace ZStandard
{
	bool Decompress(const void* compressedData, std::size_t compressedSize, void* outDecompressedData, std::size_t decompressedSize);
};

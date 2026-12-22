export module CPakParser.Compression.Zlib;

import <cstdint>;

export namespace Zlib
{
	bool Decompress(const void* CompressedData, size_t CompressedSize, void* OutDecompressedData, size_t DecompressedSize);
}

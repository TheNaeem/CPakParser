module;
#include <libdeflate.h>
#include <memory>

module CPakParser.Compression.Zlib;

// Runtime/Core/Private/Misc/Compression.cpp: appUncompressMemoryZLIB. Succeeds only when the output is filled exactly.
bool Zlib::Decompress(const void* CompressedData, size_t CompressedSize, void* OutDecompressedData, size_t DecompressedSize)
{
	thread_local const std::unique_ptr<libdeflate_decompressor, decltype(&libdeflate_free_decompressor)> Decompressor(
		libdeflate_alloc_decompressor(), libdeflate_free_decompressor);
	return Decompressor && libdeflate_zlib_decompress(Decompressor.get(), CompressedData, CompressedSize,
		OutDecompressedData, DecompressedSize, nullptr) == LIBDEFLATE_SUCCESS;
}

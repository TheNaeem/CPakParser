module;
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <span>

// CPakParser disk cache shared by the BuildPatch and on-demand chunk stores. No Unreal equivalent.
export module CPakParser.Files.ChunkCache;

// CPakParser fills Out from a cache file. Callers verify the bytes. No Unreal equivalent.
export bool LoadChunk(const std::filesystem::path& File, std::span<uint8_t> Out, uint64_t Offset = 0)
{
	std::ifstream Stream(File, std::ios::binary);
	return Stream && Stream.seekg(Offset).read(reinterpret_cast<char*>(Out.data()), Out.size());
}

// CPakParser writes to a temporary file first so readers never see a partial chunk. No Unreal equivalent.
export void SaveChunk(const std::filesystem::path& File, std::span<const uint8_t> Data)
{
	const auto Directory = File.parent_path();
	std::error_code Error;
	std::filesystem::create_directories(Directory, Error);

	wchar_t Temp[MAX_PATH];
	if (!GetTempFileNameW(Directory.c_str(), L"cpi", 0, Temp))
		return;

	std::ofstream Stream(std::filesystem::path(Temp), std::ios::binary);
	Stream.write(reinterpret_cast<const char*>(Data.data()), Data.size());
	Stream.close();

	if (!Stream || !MoveFileExW(Temp, File.c_str(), MOVEFILE_REPLACE_EXISTING))
		DeleteFileW(Temp);
}

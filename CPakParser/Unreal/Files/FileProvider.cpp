module;
#include <filesystem>

module CPakParser.Files.Provider;
import CPakParser.Serialization.FileReader;

// Runtime/Core/Private/Windows/WindowsPlatformFile.cpp: DirectoryExists, IterateDirectory and OpenRead.
bool FLocalFileProvider::IsValid() const
{
	std::error_code Error;
	return std::filesystem::is_directory(Directory, Error);
}

std::vector<std::string> FLocalFileProvider::GetFiles() const
{
	std::vector<std::string> Files;
	for (const auto& File : std::filesystem::directory_iterator(Directory))
		if (File.is_regular_file())
			Files.push_back(File.path().string());
	return Files;
}

std::string FLocalFileProvider::ResolvePath(const std::string& Path) const
{
	return std::filesystem::path(Path).has_parent_path() ? Path : (std::filesystem::path(Directory) / Path).string();
}

FUniqueAr FLocalFileProvider::OpenRead(const std::string& Path) const
{
	auto Reader = std::make_unique<FFileReader>(ResolvePath(Path).c_str());
	return Reader->IsValid() ? std::move(Reader) : nullptr;
}

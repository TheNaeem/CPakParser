#include <string>

import CPakParser.Files.GameFilePath;

static const std::string BaseMountPoint("../../../");

FGameFilePath::FGameFilePath()
{
}

FGameFilePath::FGameFilePath(const char* FilePath) : FGameFilePath(std::string(FilePath))
{
}

FGameFilePath::FGameFilePath(const char* FileDirectory, const char* FileName)
	: FGameFilePath(std::string(FileDirectory), std::string(FileName))
{
}

FGameFilePath::FGameFilePath(std::string InFilePath)
{
	auto FileNameIndex = InFilePath.find_last_of('/');

	if (FileNameIndex == std::string::npos)
		return;

	FileNameIndex++;
	
	auto ExportIndex = InFilePath.find_last_of('.');

	// CPakParser accepts a cooked filename or an object path. No Unreal equivalent.
	if (ExportIndex != std::string::npos && ExportIndex >= FileNameIndex)
	{
		FileName = InFilePath.substr(FileNameIndex, ExportIndex - FileNameIndex);
		ExportName = InFilePath.compare(ExportIndex, std::string::npos, ".uasset") == 0
			? FileName : InFilePath.substr(ExportIndex + 1);
	}
	else
	{
		FileName = InFilePath.substr(FileNameIndex);
		ExportName = FileName;
	}

	// CPakParser reuses the input buffer for the normalized directory. No Unreal equivalent.
	InFilePath.resize(FileNameIndex);
	Directory = std::move(InFilePath);
	if (!Directory.starts_with('/') && !Directory.starts_with(BaseMountPoint))
		Directory.insert(0, BaseMountPoint);
}

// CPakParser takes ownership of the supplied path components. No Unreal equivalent.
FGameFilePath::FGameFilePath(std::string InFileDirectory, std::string InFileName)
	: Directory(std::move(InFileDirectory)), FileName(std::move(InFileName))
{
	// CPakParser leaves an empty directory invalid. No Unreal equivalent.
	if (Directory.empty())
		return;
	if (Directory.back() != '/')
		Directory += '/';

	// CPakParser only prefixes relative cooked paths. No Unreal equivalent.
	if (!Directory.starts_with('/') && !Directory.starts_with(BaseMountPoint))
		Directory.insert(0, BaseMountPoint);
}

bool FGameFilePath::IsValid()
{
	return (!Directory.empty() && !FileName.empty());
}

FGameFilePath FGameFilePath::WithExtension(std::string Extension)
{
	return FGameFilePath(Directory, FileName + Extension);
}


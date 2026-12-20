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
	
	Directory = InFilePath.substr(0, FileNameIndex);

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

	// Runtime/CoreUObject/Private/Misc/PackageName.cpp: preserve rooted long package names.
	if (!Directory.starts_with('/') && !Directory.starts_with(BaseMountPoint))
		Directory = BaseMountPoint + Directory;
}

FGameFilePath::FGameFilePath(std::string InFileDirectory, std::string InFileName)
	: Directory(InFileDirectory), FileName(InFileName)
{
	// CPakParser leaves an empty directory invalid. No Unreal equivalent.
	if (Directory.empty())
		return;
	if (Directory.back() != '/')
		Directory += '/';

	// Runtime/CoreUObject/Private/Misc/PackageName.cpp: preserve rooted long package names.
	if (!Directory.starts_with('/') && !Directory.starts_with(BaseMountPoint))
		Directory = BaseMountPoint + Directory;
}

bool FGameFilePath::IsValid()
{
	return (!Directory.empty() && !FileName.empty());
}

FGameFilePath FGameFilePath::WithExtension(std::string Extension)
{
	return FGameFilePath(Directory, FileName + Extension);
}


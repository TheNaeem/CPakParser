export module CPakParser.Files.Provider;

export import CPakParser.Core;
import <string>;
import <vector>;

// Runtime/Core/Public/GenericPlatform/GenericPlatformFile.h: IPlatformFile. Where the game's archives are read from.
export class IFileProvider
{
public:

	virtual ~IFileProvider() = default;

	virtual bool IsValid() const = 0;
	virtual std::vector<std::string> GetFiles() const = 0;
	virtual std::string ResolvePath(const std::string& Path) const = 0; // Expands a bare filename to the form GetFiles returns
	virtual FUniqueAr OpenRead(const std::string& Path) const = 0; // Null when the file can't be opened
};

// Runtime/Core/Private/Windows/WindowsPlatformFile.cpp: FWindowsPlatformFile.
export class FLocalFileProvider final : public IFileProvider
{
public:

	explicit FLocalFileProvider(std::string InDirectory) : Directory(std::move(InDirectory)) {}

	bool IsValid() const override;
	std::vector<std::string> GetFiles() const override;
	std::string ResolvePath(const std::string& Path) const override;
	FUniqueAr OpenRead(const std::string& Path) const override;

private:

	std::string Directory;
};

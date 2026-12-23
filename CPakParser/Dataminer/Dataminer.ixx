module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <functional>
#include <future>
#include <span>
#include <stdexcept>
#include <xlocinfo>

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Dataminer;

export import CPakParser.Core.GlobalContext;
export import CPakParser.BuildPatch.Provider;
export import CPakParser.Files.GameFilePath;
export import CPakParser.Files.SerializableFile;
export import CPakParser.Misc.FGuid;
export import CPakParser.Encryption.AES;
export import CPakParser.Files.ExportState;
export import CPakParser.Map;
// Runtime/CoreUObject/Private/Serialization/AsyncLoading2.cpp: resolve long package names.
import CPakParser.IOStore.PackageReader;
export import CPakParser.Paths.SoftObjectPath;
export import CPakParser.Texture2D;

export class Dataminer
{
public:

	class Options
	{
	public:

		static void WithLogging(bool bEnableLogging);
		static void WithOodleDecompressor(const char* OodleDllPath);
		// CPakParser controls its local on-demand cache and transport. No Unreal equivalent for the parser API.
		static void WithIoCacheLocation(const char* Directory);
		static void WithIoCaching(bool bEnableCaching);
		static void WithOnDemandHost(const char* BaseUrl);
	};

private:

	TSharedPtr<class GContext> Context;
	std::mutex MountCritSection;
	bool bIsInitialized = false;
	std::vector<TSharedPtr<class IDiskFile>> MountedFiles;
	TMap<std::string, FGuid> PendingMounts;

private:

	TSharedPtr<IDiskFile> OpenPak(const std::string& InPakFilePath);
	TSharedPtr<IDiskFile> OpenToc(const std::string& InTocPath);
	void DeferMount(const std::string& Path, const FGuid& Guid);
	bool IsArchiveMounted(const std::string& Path);
	size_t MountArchives(std::vector<std::string> Paths); // Returns how many were mounted
	bool MountOnDemandToc(const std::string& Path);
	void InitializeOnDemand();

	void SerializeFileInternal(FGameFilePath& FilePath, TSharedPtr<ISerializableFile> OutFile);

	// Calls Load with every index in parallel, and logs the paths it returns false or throws for.
	void LoadInParallel(const std::vector<std::string>& Paths, const std::function<bool(size_t)>& Load);

public:

	const std::string PaksDirectory;

	Dataminer(const char* PaksFolderDir);
	explicit Dataminer(TSharedPtr<IFileProvider> Provider);
	explicit Dataminer(std::span<const uint8_t> Manifest, FBuildPatchOptions Options = {});

	/* INITIALIZATION */

	// Initialize only checks the provider. Mount with MountFile or MountAllPakFiles, or use InitializeAndMount for both steps.
	bool Initialize();
	bool MountFile(const std::string& Path);
	void MountAllPakFiles();
	bool InitializeAndMount();
	bool SubmitKey(const char* AesKeyString, const char* GuidString = nullptr);
	// Receives the full path of every file as its archive mounts, one call at a time. A file in several archives is reported
	// for each. Set it before mounting, and do not call the Dataminer from it. No Unreal equivalent.
	void SetFileCallback(std::function<void(const std::string&)> Callback);
	bool LoadTypeMappings(std::string UsmapFilePath);
	std::future<bool> LoadTypeMappingsAsync(std::string UsmapFilePath);

	/* GETTERS AND SETTERS */

	const IFileProvider& GetFileProvider() const { return *Context->Provider; }
	std::vector<TSharedPtr<IDiskFile>> GetMountedFiles();
	TMap<FGuid, std::string> GetUnmountedPaks();
	FDirectoryIndex Files();
	TMap<std::string, UObjectPtr> GetObjectArray();
	FPakDirectory GetDirectory(std::string InDirectory);
	std::optional<FPakDirectory> TryGetDirectory(std::string InDirectory);
	void SetVersionUE5(int Version);
	void SetVersionUE4(int Version);

	/* LOADING */

	// Loads can run on any number of threads once mounting and the mappings are done.

	template <typename T>
	TSharedPtr<T> SerializeFile(FGameFilePath FilePath)
	{
		static_assert(std::is_base_of<ISerializableFile, T>::value, "File to serialize must inherit from ISerializableFile");

		auto Ret = std::make_shared<T>();

		// CPakParser resolves the supplied path before serialization. No Unreal equivalent.
		SerializeFileInternal(FilePath, Ret);

		return Ret;
	}

	UPackagePtr LoadPackage(FGameFilePath Path);
	UPackagePtr LoadPackage(FFileEntryInfo& Entry);
	UPackagePtr LoadPackage(FGameFilePath Path, FExportState& State);
	UPackagePtr LoadPackage(FFileEntryInfo& Entry, FExportState& State);
	// CPakParser compatibility entry point for soft texture references. No Unreal equivalent.
	TObjectPtr<UTexture2D> LoadTexture(FSoftObjectPath Path)
	{
		return LoadObject<UTexture2D>(Path.GetAssetPathString());
	}

	// CPakParser uses the path's export name when the caller omits it. No Unreal equivalent.
	template <typename T = UObject>
	TObjectPtr<T> LoadObject(FGameFilePath Path, const std::string& ExportName = {})
	{
		if (!Path.IsValid())
			return nullptr;
		const auto& Name = ExportName.empty() ? Path.ExportName : ExportName;

		// Runtime/Core/Private/IO/PackageId.cpp: FPackageId::FromName.
		if (Path.Directory.starts_with('/'))
			return FIoPackageReader(Context, std::move(Path.Directory) + Path.FileName).LoadObject<T>(Name.empty() ? Path.FileName : Name);

		// CPakParser already owns a normalized path. No Unreal equivalent.
		Path.FileName += ".uasset";
		auto Entry = Context->FilesManager.FindFile(Path);
		return LoadObject<T>(Entry, Name);
	}

	// CPakParser reads only the selected export. An empty name selects the primary export. No Unreal equivalent.
	template <typename T = UObject>
	TObjectPtr<T> LoadObject(FFileEntryInfo& Entry, const std::string& ExportName = {})
	{
		static_assert(std::is_base_of<UObject, T>::value, "Type passed into LoadObject must be a UObject type");
		if (!Entry.IsValid())
			return nullptr;

		// CPakParser requests one indexed export. No Unreal equivalent.
		auto State = FExportState::ForObject<T>(ExportName);
		auto Package = LoadPackage(Entry, State);
		return Package ? Package->GetFirstExport().As<T>() : nullptr;
	}

	// CPakParser loads many paths in parallel. The results keep the order of the paths, and a path that fails is logged and
	// left out. No Unreal equivalent.
	std::vector<UPackagePtr> LoadPackages(const std::vector<std::string>& Paths);

	// Each path selects its export, as in LoadObject. No Unreal equivalent.
	template <typename T = UObject>
	std::vector<TObjectPtr<T>> LoadObjects(const std::vector<std::string>& Paths)
	{
		std::vector<TObjectPtr<T>> Objects(Paths.size());
		LoadInParallel(Paths, [&](size_t Index)
		{
			Objects[Index] = LoadObject<T>(Paths[Index]);
			return static_cast<bool>(Objects[Index]);
		});
		std::erase_if(Objects, [](const TObjectPtr<T>& Object) { return !Object; });
		return Objects;
	}

	// CPakParser transfers the owned path and package into the optional load. No Unreal equivalent.
	std::optional<UPackagePtr> TryLoadPackage(FGameFilePath Path)
	{
		if (auto Package = LoadPackage(std::move(Path)))
			return Package;
		return std::nullopt;
	}

	// CPakParser reports missing exports and parser errors through an optional. No Unreal equivalent.
	template <typename T = UObject>
	std::optional<TObjectPtr<T>> TryLoadObject(FGameFilePath Path, const std::string& ExportName = {}) try
	{
		if (auto Object = LoadObject<T>(std::move(Path), ExportName))
			return Object;
		return std::nullopt;
	}
	catch (const std::runtime_error&)
	{
		return std::nullopt;
	}

	// CPakParser reports indexed object load failures through an optional. No Unreal equivalent.
	template <typename T = UObject>
	std::optional<TObjectPtr<T>> TryLoadObject(FFileEntryInfo& Entry, const std::string& ExportName = {}) try
	{
		if (auto Object = LoadObject<T>(Entry, ExportName))
			return Object;
		return std::nullopt;
	}
	catch (const std::runtime_error&)
	{
		return std::nullopt;
	}
};

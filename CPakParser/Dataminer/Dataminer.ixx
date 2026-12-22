module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <future>
// CPakParser converts parser load errors to empty optionals. No Unreal equivalent.
#include <stdexcept>
#include <xlocinfo>

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Dataminer;

export import CPakParser.Core.GlobalContext;
export import CPakParser.Files.GameFilePath;
export import CPakParser.Files.SerializableFile;
export import CPakParser.Misc.FGuid;
export import CPakParser.Encryption.AES;
export import CPakParser.Files.ExportState;
export import CPakParser.Map;
import CPakParser.Paks.PakFile;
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

	TSharedPtr<class FIoStoreReader> MountToc(std::string InTocPath);
	void DeferMount(const std::string& Path, const FGuid& Guid);
	bool MountPak(std::string InPakFilePath, bool bLoadIndex = true);
	void MountAllPakFiles();
	// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandIoStore.cpp: initialize on-demand support.
	void InitializeOnDemand();
	void OnPakMounted(TSharedPtr<FPakFile> Pak);

	void SerializeFileInternal(FGameFilePath& FilePath, TSharedPtr<ISerializableFile> OutFile);

public:

	const std::string PaksDirectory;

	Dataminer(const char* PaksFolderDir);

	/* INITIALIZATION */

	bool Initialize();
	bool SubmitKey(const char* AesKeyString, const char* GuidString = nullptr);
	bool LoadTypeMappings(std::string UsmapFilePath);
	std::future<bool> LoadTypeMappingsAsync(std::string UsmapFilePath);

	/* GETTERS AND SETTERS */

	std::vector<TSharedPtr<IDiskFile>> GetMountedFiles();
	TMap<FGuid, std::string> GetUnmountedPaks();
	FDirectoryIndex Files();
	TMap<std::string, UObjectPtr> GetObjectArray();
	FPakDirectory GetDirectory(std::string InDirectory);
	std::optional<FPakDirectory> TryGetDirectory(std::string InDirectory);
	void SetVersionUE5(int Version);
	void SetVersionUE4(int Version);

	/* LOADING */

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

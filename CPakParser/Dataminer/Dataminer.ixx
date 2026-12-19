module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <future>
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
// CPakParser loads a texture by soft object path. No Unreal equivalent for the parser API.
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
	TObjectPtr<UTexture2D> LoadTexture(std::string PackageName, std::string ExportName);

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

		SerializeFileInternal(Ret);

		return Ret;
	}

	UPackagePtr LoadPackage(FGameFilePath Path);
	UPackagePtr LoadPackage(FFileEntryInfo& Entry);
	UPackagePtr LoadPackage(FGameFilePath Path, FExportState& State);
	UPackagePtr LoadPackage(FFileEntryInfo& Entry, FExportState& State);
	// Runtime/Engine/Private/StreamableManager.cpp: resolve an on-demand soft object path when needed.
	TObjectPtr<UTexture2D> LoadTexture(FSoftObjectPath Path);

	template <typename T = UObject>
	TObjectPtr<T> LoadObject(FGameFilePath Path)
	{
		static_assert(std::is_base_of<UObject, T>::value, "Type passed into LoadObject must be a UObject type");

		// Runtime/Core/Private/IO/PackageId.cpp: resolve Unreal long package names by package ID.
		if constexpr (std::is_same_v<T, UTexture2D>)
		{
			if (Path.Directory.starts_with("../../..//"))
				return LoadTexture(Path.Directory.substr(9) + Path.FileName, Path.ExportName);
		}

		FExportState State;
		State.TargetObject = std::make_shared<T>();
		State.TargetObjectName = Path.ExportName;
		State.LoadTargetOnly = true;

		auto Package = LoadPackage(Path, State);

		if (!Package)
			return nullptr;

		return Package->GetExportByName(Path.ExportName).As<T>();
	}

	std::optional<UPackagePtr> TryLoadPackage(FGameFilePath Path)
	{
		auto Ret = LoadPackage(Path);
		return Ret ? std::optional<UPackagePtr>(Ret) : std::nullopt;
	}

	template <typename T = UObject>
	std::optional<TObjectPtr<T>> TryLoadObject(FGameFilePath Path)
	{
		static_assert(std::is_base_of<UObject, T>::value, "Type passed into TryLoadObject must be a UObject type");

		auto Ret = LoadObject<T>(Path);
		return Ret ? std::optional<TObjectPtr<T>>(Ret) : std::nullopt;
	}
};

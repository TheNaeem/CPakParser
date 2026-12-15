#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"
#include <future>
#include <xlocinfo>

export module CPakParser.Dataminer;

import CPakParser.Core.ForwardDeclarations;
export import CPakParser.Package;
export import CPakParser.Files.FileEntry;
export import CPakParser.Files.GameFileManager;
export import CPakParser.Files.GameFilePath;
export import CPakParser.Files.SerializableFile;
export import CPakParser.Misc.FGuid;
export import CPakParser.Encryption.AES;
export import CPakParser.Files.ExportState;
export import CPakParser.Map;
import CPakParser.Paks.PakFile;

export extern "C++"
{
class Dataminer
{
public:

	class Options
	{
	public:

		static void WithLogging(bool bEnableLogging);
		static void WithOodleDecompressor(const char* OodleDllPath);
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

		SerializeFileInternal(Ret);

		return Ret;
	}

	UPackagePtr LoadPackage(FGameFilePath Path);
	UPackagePtr LoadPackage(FFileEntryInfo& Entry);
	UPackagePtr LoadPackage(FGameFilePath Path, FExportState& State);
	UPackagePtr LoadPackage(FFileEntryInfo& Entry, FExportState& State);

	template <typename T = UObject>
	TObjectPtr<T> LoadObject(FGameFilePath Path)
	{
		static_assert(std::is_base_of<UObject, T>::value, "Type passed into LoadObject must be a UObject type");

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
}

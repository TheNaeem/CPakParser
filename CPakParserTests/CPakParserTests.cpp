#include "parallel_hashmap/phmap.h"

import CPakParser.Dataminer;
import CPakParser.Paths.SoftObjectPath;
import CPakParser.Structs.InstancedStruct;
import CPakParser.Texture2D;

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <Windows.h>

#include "Dataminer/VersionConstants.h"

// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: access the decoded component payload.
static std::optional<FSoftObjectPath> FindLargeIcon(const UObject& Skin)
{
	auto DataList = Skin.TryGetProperty<std::vector<FInstancedStruct>>("DataList");
	if (!DataList)
		return std::nullopt;

	for (const auto& Item : *DataList)
	{
		if (!Item.Value)
			continue;
		auto Component = Item.Value->TryGetValue<UObjectPtr>().value_or(nullptr);
		if (Component)
		{
			auto Icon = Component->TryGetProperty<FSoftObjectPath>("LargeIcon");
			if (Icon && Icon->GetAssetPath().GetPackageName().starts_with('/'))
				return Icon;
		}
	}
	return std::nullopt;
}

// CPakParser's outfit icon benchmark. No Unreal equivalent.
int main()
{
	std::wstring ExecutablePath(32768, L'\0');
	const auto Length = GetModuleFileNameW(nullptr, ExecutablePath.data(), static_cast<DWORD>(ExecutablePath.size()));
	if (!Length || Length >= ExecutablePath.size())
	{
		std::fputs("Could not locate the executable directory.\n", stderr);
		return 1;
	}
	ExecutablePath.resize(Length);
	const auto Output = std::filesystem::path(ExecutablePath).parent_path() / "Output";
	std::error_code Error;
	std::filesystem::create_directories(Output, Error);
	if (Error)
	{
		std::fputs("Could not create the Output directory.\n", stderr);
		return 1;
	}

	Dataminer::Options::WithLogging(false);
	Dataminer::Options::WithOodleDecompressor("oo2core_9_win64.dll");
	auto Core = Dataminer("C:\\Program Files\\Epic Games\\Fortnite\\FortniteGame\\Content\\Paks");
	Core.SetVersionUE5(UE6_0);

	// CPakParser reads the benchmark key from the environment. No Unreal equivalent.
	char EncryptionKey[67];
	const auto KeyLength = GetEnvironmentVariableA("CPAKPARSER_AES_KEY", EncryptionKey, sizeof EncryptionKey);
	if (!KeyLength || KeyLength >= sizeof EncryptionKey || !Core.SubmitKey(EncryptionKey))
	{
		std::fputs("Set CPAKPARSER_AES_KEY before running the benchmark.\n", stderr);
		return 1;
	}
	auto Mappings = Core.LoadTypeMappingsAsync("mappings.usmap");
	if (!Core.Initialize() || !Mappings.get())
	{
		std::fputs("Could not initialize Fortnite archives and mappings.\n", stderr);
		return 1;
	}

	auto Outfits = Core.TryGetDirectory("../../../FortniteGame/Plugins/GameFeatures/BRCosmetics/Content/Athena/Items/Cosmetics/Characters/");
	if (!Outfits)
	{
		std::fputs("Could not find the character directory.\n", stderr);
		return 1;
	}

	using Clock = std::chrono::steady_clock;
	Clock::duration TextureTime{};
	size_t SkinFailures = 0;
	size_t NoIcon = 0;
	size_t TextureLoadFailures = 0;
	size_t DecodeFailures = 0;
	size_t WriteFailures = 0;
	size_t Exported = 0;
	uint64_t PngBytes = 0;
	for (auto& [Key, Entry] : *Outfits)
	{
		// CPakParser uses an empty name to select the primary export. No Unreal equivalent.
		auto LoadedSkin = Core.TryLoadObject(Entry);
		if (!LoadedSkin)
		{
			++SkinFailures;
			continue;
		}

		// CPakParser reads the loaded outfit's name and icon. No Unreal equivalent.
		auto& Skin = *LoadedSkin;
		const auto SkinName = Skin->GetName();
		if (SkinName.empty())
		{
			++SkinFailures;
			continue;
		}
		auto Icon = FindLargeIcon(*Skin);
		if (!Icon)
		{
			++NoIcon;
			continue;
		}

		std::vector<uint8_t> Png;
		bool bTextureLoaded = false;
		const auto TextureStart = Clock::now();
		try
		{
			// Runtime/CoreUObject/Private/UObject/SoftObjectPath.cpp: FSoftObjectPath::GetAssetPathString.
			auto Texture = Core.LoadObject<UTexture2D>(Icon->GetAssetPathString());
			bTextureLoaded = static_cast<bool>(Texture);
			if (Texture)
				Png = Texture->Decode();
		}
		catch (const std::runtime_error&)
		{
			// CPakParser reports the failed texture in the final count. No Unreal equivalent.
		}
		TextureTime += Clock::now() - TextureStart;
		if (Png.empty())
		{
			++(bTextureLoaded ? DecodeFailures : TextureLoadFailures);
			continue;
		}

		std::ofstream File(Output / (SkinName + ".png"), std::ios::binary);
		File.write(reinterpret_cast<const char*>(Png.data()), static_cast<std::streamsize>(Png.size()));
		File.close();
		if (!File)
		{
			++WriteFailures;
			continue;
		}
		++Exported;
		PngBytes += Png.size();
	}

	const auto TextureMs = std::chrono::duration<double, std::milli>(TextureTime).count();
	std::printf("Skins checked: %zu | Without LargeIcon: %zu | Skin load failures: %zu\n"
		"PNGs exported: %zu | Texture load failures: %zu | Decode failures: %zu | Write failures: %zu | PNG bytes: %llu\n"
		"Texture load and decode: %.2f ms across %zu icons\n",
		Outfits->size(), NoIcon, SkinFailures, Exported, TextureLoadFailures, DecodeFailures, WriteFailures,
		static_cast<unsigned long long>(PngBytes), TextureMs, Exported + TextureLoadFailures + DecodeFailures + WriteFailures);
	return WriteFailures ? 1 : 0;
}

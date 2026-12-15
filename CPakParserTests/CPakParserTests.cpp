#include "parallel_hashmap/phmap.h"

import CPakParser.Logging;
import CPakParser.Dataminer;
import CPakParser.Paths.SoftObjectPath;
import CPakParser.Texture2D;

#include <iostream>
#include <fstream>
#include <chrono>

#include <Windows.h>

#include "Dataminer/VersionConstants.h"

int main()
{
	Dataminer::Options::WithLogging(false);
	Dataminer::Options::WithOodleDecompressor("oo2core_9_win64.dll");

	auto Core = Dataminer("C:\\Program Files\\Epic Games\\Fortnite\\FortniteGame\\Content\\Paks");
	Core.SetVersionUE5(UE6_0);

	Core.SubmitKey("0xFE300B454DE7A8B029DC5F340AFE3676E045271072B00E250D06942408311669", "3E64B11EC66D0491D8899AB5CC492E26");

	auto MappingsTask = Core.LoadTypeMappingsAsync("mappings.uncompressed.usmap");
	Core.Initialize();
	MappingsTask.wait();

	printf("Made it!");

	FPakDirectory Outfits = Core.GetDirectory("../../../FortniteGame/Plugins/GameFeatures/BRCosmetics/Content/Athena/Items/Cosmetics/Characters/"); // TODO: resolve mount point in function

	auto Start = std::chrono::steady_clock::now();
	int i = 0;

	for (auto& Outfit : Outfits) 
	{
		auto Pkg = Core.LoadPackage(Outfit.second);

		if (!Pkg)
			continue;

		auto Object = Pkg->GetFirstExport();

		if (!Object)
			continue;

		i++;
	}
	auto End = std::chrono::steady_clock::now();

	printf("\n\n[=] Fully loaded %d AthenaCosmeticItemDefinition packages in %.02f ms\n", i, (End - Start).count() / 1000000.);

	Sleep(-1);
}

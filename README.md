# CPakParser

## This project is still very unfinished. 

No guarantee it will be worked on anytime soon, as I haven't worked on it in a long time. Really just here cause I put a ton of time into it.

Build the x64 solution with Visual Studio and its vcpkg component. The manifest installs CPR for HTTP, OpenSSL for hashing, and libdeflate for BuildPatch compression. Each download worker reuses a CPR session. Configure proxies through libcurl's `HTTPS_PROXY`, `ALL_PROXY`, and `NO_PROXY` environment variables.

*Quick example of usage*:

```cpp
	Dataminer::Options::WithOodleDecompressor("oo2core_9_win64.dll");

	auto Core = Dataminer("C:\\Program Files\\Epic Games\\Fortnite\\FortniteGame\\Content\\Paks");
	Core.SetVersionUE5(1008);

	auto MappingsTask = Core.LoadTypeMappingsAsync("C:\\Program Files\\Epic Games\\Fortnite\\FortniteGame\\Binaries\\Win64\\Mappings.usmap");
	Core.InitializeAndMount();
	MappingsTask.wait();

	FPakDirectory Outfits = Core.GetDirectory("../../../FortniteGame/Content/Athena/Items/Cosmetics/Characters/"); // TODO: resolve mount point in function

	auto Start = std::chrono::steady_clock::now();
	int i = 0;

	for (auto& Outfit : Outfits)
	{
		auto Object = Core.TryLoadObject(Outfit.second); // The export named after the file, which is not always the package's first

		if (!Object)
			continue;

		i++;
	}

	auto End = std::chrono::steady_clock::now();

	printf("[=] Fully loaded %d AthenaCosmeticItemDefinition packages in %.02f ms\n", i, (End - Start).count() / 1000000.);
```

Call `Initialize()` and then `MountAllPakFiles()` separately to control when archives are mounted.

## Encrypted archives

Archives whose key is missing or wrong are skipped when mounting and listed by `GetUnmountedPaks()`. Call `SubmitKey(Key, Guid)` at any time to mount the ones waiting for that key. It returns false if the key or GUID is malformed, or if none of those archives could be opened, in which case you can submit another key. `Files()` and `TryGetDirectory()` return copies, so call them again after submitting a key to see the new files.

## Loading from several threads

Once the archives are mounted and the mappings are loaded, `LoadPackage`, `LoadObject` and their `Try` versions can be called from any number of threads on one `Dataminer`. Finish calls to `MountFile`, `MountAllPakFiles`, `SubmitKey`, `LoadTypeMappings` and the version setters first. Each thread needs its own `FExportState`. This matters most when streaming, where one thread would wait for each download in turn.

## Reading from a BuildPatch manifest

Pass the binary manifest as a `std::vector<uint8_t>` or `std::span<const uint8_t>`. You can list files without downloading any chunks. Mount individual archives by their manifest path or a unique filename.

```cpp
Dataminer Core(ManifestBytes);
if (!Core.Initialize()) return false;
auto Files = Core.GetFileProvider().GetFiles();
if (!Core.MountFile("global.utoc") ||
    !Core.MountFile("pakchunk30-WindowsClient.utoc")) return false;
```

Mounting reads the required metadata, including container headers from the matching `.ucas` files. Later reads fetch whole BuildPatch chunks that overlap the requested bytes. Use `Core.GetFileProvider().OpenRead(Path)` for a seekable reader or `Core.InitializeAndMount()` to mount all available archives. The usual Oodle, mappings, game version and archive key requirements still apply.

Fortnite Windows release manifests use built-in CDN roots. For other builds, pass `FBuildPatchOptions` as the second constructor argument and set `CloudDirectories` to the HTTPS roots containing the chunk folders. `ParallelDownloads` defaults to 8 and `MemoryCacheSize` to 256 MB. Raise it if many threads load scattered packages. Set `CacheDirectory` to an empty string to disable the default `BuildPatchCache` disk cache, which has no size limit. The provider supports plain and zlib-compressed binary BuildPatch data. Encrypted BuildPatch payloads are unsupported.

Plans:
* Make it usable
* Finish templates
* Texture exporting
* Verse asset support

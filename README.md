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

`LoadObjects<T>` and `LoadPackages` do this for you. They take a `std::vector<std::string>` of paths, load them in parallel and return the results in the same order. A path that fails is logged, if logging is on, and left out, so the result can be shorter than the input. All results stay in memory until you release them, so split very large lists into batches.

## Object lifetimes

A package owns its exports. `LoadObject`, `LoadPackage`, `GetFirstExport`, `GetExportByName`, `GetOuter`, `GetClass` and object properties return pointers that keep the whole package alive, and the package is freed with the last one. References inside a package do not own their target. Hold one of those pointers while you use elements of `GetExports()` or object pointers inside native structs such as `FScriptDelegate`.

## Using it from C# and other languages

`CPakParserDLL` exposes the parser through the C API in `CPakParserDLL/include/CPakParser.h`, which documents ownership, strings and threading. `CPakParser.NET` wraps it for C#. Build `CPakParserDLL` in Release x64 first, because the C# projects copy it from `x64/Release`.

```csharp
Dataminer.UseOodle("oo2core_9_win64.dll");
using var core = new Dataminer(@"C:\Program Files\Epic Games\Fortnite\FortniteGame\Content\Paks");
core.SetVersionUE5(1018);
core.SubmitKey(key);
var mappings = core.LoadTypeMappingsAsync("mappings.usmap");
if (!core.InitializeAndMount() || !await mappings) return;

using var skin = core.LoadObject("/BRCosmetics/Athena/Items/Cosmetics/Characters/CID_001.CID_001");
if (skin != null && skin.TryGetProperty("DataList"u8, out var dataList)) // "..."u8 skips the UTF-8 conversion
{
    foreach (var item in dataList.Elements)
    {
        if (item.TryGetInstancedStruct(out var payload, out _) && payload.GetObject()?.TryGet<string>("LargeIcon", out var icon) == true)
            Console.WriteLine(icon);
    }
}
```

- Dispose what a load returns. Objects and values reached through it are only valid until then, and using them afterwards throws.
- `LoadObject` reads one export, so references to the package's other exports are blank. Use `LoadPackage` to follow them.
- `LoadObjects`, `LoadTextures` and `LoadPackages` take a list of paths and load them in parallel. A path that fails is logged, if logging is on, and left out. Dispose every result.
- `Get<T>` reads numbers, bools, enums, strings, `UObject` and arrays of those. `TryGet` returns false for a property the package did not save, and `IsZero` tells a saved zero from a class default.
- To read a native struct, declare it with the same layout and call `Get<MyStruct>`. The size is checked, but the field order and types are up to you. Match the struct in this repository, not Unreal's. Structs that hold strings or containers throw, and `GetNativeStruct` returns the raw pointer to any of them.

## Listing every file

The file index only keeps hashes of the names, so collect names while mounting. `SetFileCallback` receives the full path of every file, including those unlocked by a later `SubmitKey`. A file in several archives is reported for each, and the paths work with `LoadPackage`.

```csharp
var files = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
core.SetFileCallback(path => files.Add(path)); // Before InitializeAndMount
```

Files in `.uondemandtoc` archives and in archives without a key are not reported.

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

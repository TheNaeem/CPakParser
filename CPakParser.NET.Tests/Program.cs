using System.Diagnostics;
using CPakParser;

// The C# version of CPakParserTests. Run it from CPakParserTests, which has the mappings and the Oodle DLL.
// Without arguments it checks the API against the outfit packages. With "icons" it also exports every outfit icon as PNG.

const int UE6_0 = 1018; // Dataminer/VersionConstants.h
const string Characters = "FortniteGame/Plugins/GameFeatures/BRCosmetics/Content/Athena/Items/Cosmetics/Characters/";

Dataminer.EnableLogging(false);
Dataminer.UseOodle("oo2core_9_win64.dll");
const string Paks = @"C:\Program Files\Epic Games\Fortnite\FortniteGame\Content\Paks";
const string Key = "0xE75503474AFD1731E1D7B794C23CDBBE4B90F7030B2863CD246F07ABDD0B8CE3";
var core = new Dataminer(Paks);
var files = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
core.SetFileCallback(path => files.Add(path));
core.SetVersionUE5(UE6_0);
core.SubmitKey(Key);
var mappings = core.LoadTypeMappingsAsync("mappings.usmap");
if (!core.InitializeAndMount() || !await mappings)
{
    Console.Error.WriteLine("Could not initialize Fortnite archives and mappings.");
    return 1;
}

var outfits = core.OpenDirectory(Characters) ?? core.OpenDirectory("../../../" + Characters);
if (outfits == null)
{
    Console.Error.WriteLine("Could not find the character directory.");
    return 1;
}

var checks = new Checks();
var walker = new Walker(checks);
string? iconPath = null;
var paths = new List<string>();
var exportCounts = new List<int>();
var siblings = 0;
foreach (var file in outfits)
{
    using var package = file.LoadPackage();
    checks.That(package != null, "every outfit package loads");
    foreach (var export in package!.GetExports())
    {
        walker.Walk(export);
        checks.That(export.Outer != null, "every export has an outer");
        foreach (var (_, value) in export.Properties)
        {
            if (value.HasValue && value.Type == PropertyType.Object && value.GetObject() is { } reference && reference.Outer?.Outer != null && reference.Class != null)
                siblings++;
        }
    }

    using var skin = file.LoadObject();
    checks.That(skin != null && skin.Name.Length > 0, "every outfit has a primary export");
    checks.That(package.FindExport(skin!.Name) != null, "the package holds the same export");
    iconPath ??= FindLargeIcon(skin);
    paths.Add($"{Characters}{skin.Name}.{skin.Name}");
    exportCounts.Add(package.GetExports().Count);
}
checks.That(siblings > 0, "references inside a package lead to loaded exports");
walker.Report();

// Bulk loads, with paths that fail at the start, middle and end
var mixed = paths.ToList();
mixed.Insert(0, "not a path");
mixed.Insert(mixed.Count / 2, "/Game/Missing/Asset.Asset");
mixed.Add(Characters + "Missing.Missing");
var objects = core.LoadObjects(mixed);
checks.That(objects.Select(obj => obj.Name).SequenceEqual(paths.Select(path => path[(path.LastIndexOf('.') + 1)..])),
    "a bulk load returns every object in order and leaves out failures");
var packages = core.LoadPackages(mixed);
checks.That(packages.Select(package => package.GetExports().Count).SequenceEqual(exportCounts), "a bulk load returns whole packages in order");
var icons = objects.Select(FindLargeIcon).OfType<string>().Take(100).ToArray();
var textures = core.LoadTextures(icons);
checks.That(textures.Length == icons.Length, "a bulk load returns every texture");
using (var bulk = textures[0].Decode())
using (var single = core.LoadTexture(icons[0]))
using (var png = single!.Decode())
    checks.That(bulk!.Span.SequenceEqual(png!.Span), "a texture from a bulk load decodes the same");
checks.That(core.LoadObjects([]).Length == 0 && core.LoadPackages(["not a path"]).Length == 0, "a bulk load can return nothing");
foreach (var loaded in objects.Concat(packages).Concat(textures))
    loaded.Dispose();

// File names, which are only available while mounting
checks.That(paths.All(path => files.Contains($"../../../{path[..path.LastIndexOf('.')]}.uasset")), "mounting reports every outfit file");
checks.That(files.All(path => path.StartsWith("../../../") && !path.Contains('\0') && !path.Contains('\uFFFD')), "reported paths are clean");
using (var late = new Dataminer(Paks))
{
    var lateFiles = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    late.SetFileCallback(path => lateFiles.Add(path));
    GC.Collect(); // The callback has to survive this
    late.InitializeAndMount();
    var unlocked = lateFiles.Count;
    checks.That(late.SubmitKey(Key) && lateFiles.Count > unlocked && lateFiles.SetEquals(files), "a late key reports the files it unlocks");
}
using (var throwing = new Dataminer(Paks))
{
    var calls = 0;
    throwing.SetFileCallback(_ => { calls++; throw new InvalidOperationException(); });
    checks.Throws<InvalidOperationException>(() => throwing.InitializeAndMount(), "an exception in the file callback reaches the caller");
    throwing.SetFileCallback(null);
    checks.That(throwing.SubmitKey(Key) && calls == 1, "a removed file callback is not called");
}

// Failures
checks.That(core.LoadObject("/Game/Missing/Asset.Asset") == null, "a missing object is null");
checks.That(core.LoadPackage("not a path") == null, "an invalid path is null");
checks.That(core.OpenDirectory("Missing/") == null, "a missing directory is null");
checks.That(core.ReadFile("missing.uasset") == null, "a missing file is null");
using (var missing = new Dataminer("Z:/Missing"))
    checks.That(!missing.InitializeAndMount() && missing.OpenDirectory("x") == null, "a bad game directory fails cleanly");

// Lifetimes
var kept = outfits[0].LoadObject()!;
var texture = core.LoadTexture(iconPath!)!;
var name = kept.Name;
var property = kept.Properties.First(pair => pair.Value.HasValue);
if (args.Contains("icons"))
    ExportIcons();
outfits.Dispose();
core.Dispose();
checks.That(kept.Name == name && kept.Class!.Name.Length > 0 && kept.Properties.First(pair => pair.Value.HasValue).Key == property.Key,
    "an object outlives its Dataminer");
using (var png = texture.Decode())
    checks.That(png != null && png.Span[1..4].SequenceEqual("PNG"u8), "a texture decodes after its Dataminer is gone");
kept.Dispose();
kept.Dispose();
checks.Throws<ObjectDisposedException>(() => _ = kept.Name, "a disposed object throws");
checks.Throws<ObjectDisposedException>(() => _ = property.Value.Type, "a value from a disposed object throws");
checks.Throws<ObjectDisposedException>(() => core.LoadObject("/Game/A.A"), "a disposed Dataminer throws");
texture.Dispose();

return checks.Finish();

// Runtime/CoreUObject/Private/StructUtils/InstancedStruct.cpp: the icon is in one of the item's data components.
static string? FindLargeIcon(UObject skin)
{
    if (!skin.TryGetProperty("DataList"u8, out var dataList))
        return null;
    foreach (var item in dataList.Elements)
    {
        if (item.HasValue && item.TryGetInstancedStruct(out var payload, out _) && payload.GetObject() is { } component
            && component.TryGet<string>("LargeIcon"u8, out var path) && path.StartsWith('/'))
            return path;
    }
    return null;
}

void ExportIcons()
{
    var output = Directory.CreateDirectory(Path.Combine(AppContext.BaseDirectory, "Output")).FullName;
    int exported = 0, withoutIcon = 0;
    long bytes = 0, textureTicks = 0;
    foreach (var file in outfits)
    {
        using var skin = file.LoadObject()!;
        if (FindLargeIcon(skin) is not { } path)
        {
            withoutIcon++;
            continue;
        }
        var start = Stopwatch.GetTimestamp();
        using var icon = core.LoadTexture(path);
        using var png = icon?.Decode();
        textureTicks += Stopwatch.GetTimestamp() - start;
        checks.That(png != null, "every icon decodes");
        using var stream = File.Create(Path.Combine(output, skin.Name + ".png"));
        stream.Write(png!.Span);
        exported++;
        bytes += png.Length;
    }
    Console.WriteLine($"PNGs exported: {exported} | Without LargeIcon: {withoutIcon} | PNG bytes: {bytes}\n" +
        $"Texture load and decode: {Stopwatch.GetElapsedTime(0, textureTicks).TotalMilliseconds:F2} ms");
}

internal sealed class Checks
{
    private readonly Dictionary<string, (int Passed, int Failed)> _results = [];

    public void That(bool condition, string description)
    {
        var (passed, failed) = _results.GetValueOrDefault(description);
        _results[description] = condition ? (passed + 1, failed) : (passed, failed + 1);
    }

    public void Throws<T>(Action action, string description) where T : Exception
    {
        try
        {
            action();
            That(false, description);
        }
        catch (T)
        {
            That(true, description);
        }
        catch (Exception error)
        {
            That(false, $"{description} (got {error.GetType().Name}: {error.Message})");
        }
    }

    public int Finish()
    {
        foreach (var (description, (passed, failed)) in _results)
            Console.WriteLine($"{(failed == 0 ? "PASS" : "FAIL")} {description} ({passed}/{passed + failed})");
        return _results.Values.Any(result => result.Failed > 0) ? 1 : 0;
    }
}

/// <summary>Reads every property of an object through each accessor that fits it, and checks that the accessors agree.</summary>
internal sealed class Walker(Checks checks)
{
    private readonly SortedDictionary<string, int> _counts = [];

    private void Count(string kind) => _counts[kind] = _counts.GetValueOrDefault(kind) + 1;

    public void Report() => Console.WriteLine(string.Join(", ", _counts.Select(pair => $"{pair.Key}: {pair.Value}")));

    public void Walk(UObject obj)
    {
        foreach (var (name, value) in obj.Properties)
        {
            checks.That(name.Length > 0 && !name.Contains('\0'), "property names are clean");
            if (value.HasValue)
            {
                Walk(value);
                continue;
            }
            Count("Zero");
            if (!obj.TryGetProperty(name, out _))
                checks.That(obj.IsZero(name), "a property saved as zero is reported");
        }
        checks.That(!obj.TryGetProperty("NotAProperty", out _) && !obj.IsZero("NotAProperty"), "an unsaved property is not found");
    }

    private void Walk(PropertyValue value)
    {
        Count(value.Type.ToString());
        switch (value.Type)
        {
            case PropertyType.Bool:
                checks.That(value.TryGet<bool>(out _) && !value.TryGet<int>(out _), "bools only read as bools");
                break;
            case PropertyType.Int:
                checks.That(value.Get<int>() == value.Get<long>() && value.Get<int>() == value.Get<double>()
                    && value.TryGet<byte>(out _) == value.Get<int>() is >= 0 and <= 255, "integers convert only when they fit");
                break;
            case PropertyType.Float:
                checks.That(value.Get<float>() == (float)value.Get<double>(), "floats read as float and double");
                break;
            case PropertyType.Str or PropertyType.Name or PropertyType.Text or PropertyType.SoftObject:
                var text = value.Get<string>();
                checks.That(!text.Contains('\0') && !text.Contains('\uFFFD'), "strings are clean UTF-8");
                if (text.Any(character => character > 127))
                    Count("Non-ASCII strings");
                break;
            case PropertyType.Object:
                _ = value.GetObject()?.Name;
                break;
            case PropertyType.Struct:
                WalkStruct(value);
                break;
            case PropertyType.Array or PropertyType.Set:
                WalkArray(value);
                break;
            case PropertyType.Map:
                foreach (var (key, entry) in value.GetMapEntries())
                {
                    if (key.HasValue)
                        Walk(key);
                    if (entry.HasValue)
                        Walk(entry);
                }
                break;
            case PropertyType.Optional:
                if (value.GetOptional() is { HasValue: true } element)
                    Walk(element);
                break;
        }
    }

    private unsafe void WalkStruct(PropertyValue value)
    {
        var data = value.GetNativeStruct(out var size, out var isPlainData);
        if (data == null)
        {
            checks.That(value.GetObject() != null, "a struct is either native or has properties");
            Walk(value.GetObject()!);
            return;
        }

        Count(isPlainData ? "Plain native structs" : "Other native structs");
        if (value.TryGetInstancedStruct(out var payload, out var scriptStruct))
        {
            checks.That(scriptStruct!.Name.Length > 0, "an instanced struct names its type");
            Walk(payload);
        }
        else if (value.GetTags() is { } tags)
        {
            Count("Tag containers");
            checks.That(tags.All(tag => tag.Length > 0 && !tag.Contains('\0')), "gameplay tags are clean");
        }
        if (isPlainData && size == sizeof(LinearColor))
            checks.That(value.Get<LinearColor>().Equals(*(LinearColor*)data), "a C# struct reads native memory");
        else
            checks.Throws<InvalidCastException>(() => value.Get<LinearColor>(), "a struct with the wrong layout throws");
    }

    private void WalkArray(PropertyValue value)
    {
        var elements = value.Elements;
        foreach (var element in elements)
        {
            if (element.HasValue)
                Walk(element);
        }
        if (elements.Count == 0 || !elements[0].HasValue)
            return;

        switch (elements[0].Type)
        {
            case PropertyType.Int:
                Compare(value.Get<int[]>(), elements);
                break;
            case PropertyType.Float:
                Compare(value.Get<float[]>(), elements);
                break;
            case PropertyType.Name or PropertyType.Str or PropertyType.SoftObject:
                Compare(value.Get<string[]>(), elements);
                break;
            case PropertyType.Object:
                checks.That(value.Get<UObject[]>().Length == elements.Count, "object arrays read in one call");
                break;
            case PropertyType.Struct:
                unsafe
                {
                    if (elements[0].GetNativeStruct(out var size, out var isPlainData) != null && isPlainData && size == sizeof(LinearColor))
                        Compare(value.Get<LinearColor[]>(), elements);
                }
                break;
        }
    }

    private void Compare<T>(T[] array, PropertyArray elements)
    {
        Count($"{typeof(T).Name} arrays");
        var equal = array.Length == elements.Count;
        for (var i = 0; equal && i < array.Length; i++)
            equal = EqualityComparer<T>.Default.Equals(array[i], elements[i].Get<T>());
        checks.That(equal, "bulk array copies match their elements");
    }
}

/// <summary>Native structs are read by declaring their layout.</summary>
internal record struct LinearColor(float R, float G, float B, float A);

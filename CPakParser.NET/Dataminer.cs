using System.Diagnostics.CodeAnalysis;
using System.Runtime.CompilerServices;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;
using System.Text;

namespace CPakParser;

/// <summary>
/// The entry point. Loads can run on any number of threads once mounting and the mappings are done. Do not dispose it while
/// another thread is loading.
/// </summary>
public sealed unsafe class Dataminer : IDisposable
{
    private readonly NativeHandle _handle;
    private Native.FileCallback? _fileCallback; // Keeps the native function pointer valid
    private Exception? _fileCallbackError;

    public Dataminer(string paksDirectory) : this(Native.dataminer_construct(paksDirectory))
    {
    }

    /// <summary>Streams the game from a BuildPatch manifest.</summary>
    public Dataminer(ReadOnlySpan<byte> manifest) : this(Construct(manifest))
    {
    }

    private Dataminer(nint miner)
    {
        if (miner == 0)
            throw Native.LastError();
        _handle = new NativeHandle(miner, &Release);
    }

    private static nint Construct(ReadOnlySpan<byte> manifest)
    {
        fixed (byte* data = manifest)
            return Native.dataminer_construct_from_manifest(data, (nuint)manifest.Length);
    }

    private static void Release(nint miner) => Native.dataminer_destroy(miner);

    public void Dispose() => _handle.Dispose();

    /* OPTIONS */

    public static void UseOodle(string dllPath) => Native.dataminer_options_with_oodle(dllPath);

    public static void EnableLogging(bool enable) => Native.dataminer_with_logging(enable);

    /* INITIALIZATION */

    public void SetVersionUE4(int version)
    {
        Native.dataminer_set_version_ue4(_handle.Pointer, version);
        GC.KeepAlive(this);
    }

    public void SetVersionUE5(int version)
    {
        Native.dataminer_set_version_ue5(_handle.Pointer, version);
        GC.KeepAlive(this);
    }

    public bool SubmitKey(string aesKey, string? guid = null)
    {
        var accepted = Native.dataminer_submit_key(_handle.Pointer, aesKey, guid);
        GC.KeepAlive(this);
        ThrowFileCallbackError();
        return accepted;
    }

    /// <summary>
    /// Receives the full path of every file as its archive mounts, from InitializeAndMount or SubmitKey. Set it before mounting.
    /// Calls come one at a time, and a file in several archives is reported for each. Do not use this Dataminer inside it. If it
    /// throws, it is not called again during that mount, and the mounting call throws the exception when it ends. Null removes it.
    /// </summary>
    public void SetFileCallback(Action<string>? callback)
    {
        Native.FileCallback? native = callback == null ? null : (_, path, length) =>
        {
            if (_fileCallbackError != null)
                return;
            try
            {
                callback(Native.ToString(path, length));
            }
            catch (Exception error) // It cannot cross into native code
            {
                _fileCallbackError = error;
            }
        };
        var set = Native.dataminer_set_file_callback(_handle.Pointer, native == null ? 0 : Marshal.GetFunctionPointerForDelegate(native), 0);
        GC.KeepAlive(native);
        GC.KeepAlive(this);
        if (!set)
            throw Native.LastError();
        _fileCallback = native;
    }

    private void ThrowFileCallbackError()
    {
        if (Interlocked.Exchange(ref _fileCallbackError, null) is { } error)
            ExceptionDispatchInfo.Throw(error);
    }

    public bool LoadTypeMappings(string usmapPath)
    {
        var loaded = Native.dataminer_load_type_mappings(_handle.Pointer, usmapPath);
        GC.KeepAlive(this);
        return loaded;
    }

    /// <summary>The mappings can load while InitializeAndMount runs.</summary>
    public Task<bool> LoadTypeMappingsAsync(string usmapPath) => Task.Run(() => LoadTypeMappings(usmapPath));

    public bool InitializeAndMount()
    {
        var mounted = Native.dataminer_initialize(_handle.Pointer);
        GC.KeepAlive(this);
        ThrowFileCallbackError();
        return mounted;
    }

    /* LOADING */

    /// <summary>
    /// Reads one export, which is the fastest load. Returns null when it does not exist, and throws when it cannot be parsed.
    /// References to the package's other exports are blank objects, so use LoadPackage to follow them.
    /// </summary>
    [SkipLocalsInit]
    public LoadedObject? LoadObject(string path, string exportName = "")
    {
        var utf8 = new Utf8Argument(path, stackalloc byte[Utf8Argument.StackSize]);
        var export = new Utf8Argument(exportName, stackalloc byte[Utf8Argument.StackSize]);
        nint handle, obj;
        Status status;
        fixed (byte* data = utf8.Bytes, exportData = export.Bytes)
            status = Native.dataminer_load_object(_handle.Pointer, data, (nuint)utf8.Bytes.Length, exportData, (nuint)export.Bytes.Length, &handle, &obj);
        GC.KeepAlive(this);
        utf8.Dispose();
        export.Dispose();
        return Native.Check(status) ? new LoadedObject(handle, obj) : null;
    }

    /// <summary>Loads a texture. The path can be a soft object path.</summary>
    [SkipLocalsInit]
    public UTexture2D? LoadTexture(string path)
    {
        var utf8 = new Utf8Argument(path, stackalloc byte[Utf8Argument.StackSize]);
        nint handle, obj;
        Status status;
        fixed (byte* data = utf8.Bytes)
            status = Native.dataminer_load_texture(_handle.Pointer, data, (nuint)utf8.Bytes.Length, &handle, &obj);
        GC.KeepAlive(this);
        utf8.Dispose();
        return Native.Check(status) ? new UTexture2D(handle, obj) : null;
    }

    /// <summary>Reads every export of a package.</summary>
    [SkipLocalsInit]
    public UPackage? LoadPackage(string path)
    {
        var utf8 = new Utf8Argument(path, stackalloc byte[Utf8Argument.StackSize]);
        nint handle, obj;
        Status status;
        fixed (byte* data = utf8.Bytes)
            status = Native.dataminer_load_package(_handle.Pointer, data, (nuint)utf8.Bytes.Length, &handle, &obj);
        GC.KeepAlive(this);
        utf8.Dispose();
        return Native.Check(status) ? new UPackage(handle, obj) : null;
    }

    /// <summary>
    /// Loads many objects in parallel, each like LoadObject. The results keep the order of the paths. A path that fails is
    /// logged, if logging is on, and left out. Dispose every result.
    /// </summary>
    public LoadedObject[] LoadObjects(IReadOnlyList<string> paths) =>
        LoadMany(paths, &Native.dataminer_load_objects, (handle, obj) => new LoadedObject(handle, obj));

    /// <summary>Loads many textures in parallel. Failures are handled as in LoadObjects.</summary>
    public UTexture2D[] LoadTextures(IReadOnlyList<string> paths) =>
        LoadMany(paths, &Native.dataminer_load_textures, (handle, obj) => new UTexture2D(handle, obj));

    /// <summary>Loads every export of many packages in parallel. Failures are handled as in LoadObjects.</summary>
    public UPackage[] LoadPackages(IReadOnlyList<string> paths) =>
        LoadMany(paths, &Native.dataminer_load_packages, (handle, obj) => new UPackage(handle, obj));

    private T[] LoadMany<T>(IReadOnlyList<string> paths,
        delegate*<nint, Native.Utf8Path*, nuint, Native.Loaded*, nuint*, Status> load, Func<nint, nint, T> wrap)
    {
        var size = 0;
        foreach (var path in paths)
            size = checked(size + Encoding.UTF8.GetByteCount(path));

        // One pinned block holds every path.
        var utf8 = GC.AllocateUninitializedArray<byte>(size, pinned: true);
        var arguments = new Native.Utf8Path[paths.Count];
        var loaded = new Native.Loaded[paths.Count];
        var offset = 0;
        for (var i = 0; i < arguments.Length; i++)
        {
            var length = Encoding.UTF8.GetBytes(paths[i], utf8.AsSpan(offset));
            arguments[i].Data = (byte*)Unsafe.AsPointer(ref MemoryMarshal.GetArrayDataReference(utf8)) + offset;
            arguments[i].Length = (nuint)length;
            offset += length;
        }

        nuint count;
        Status status;
        fixed (Native.Utf8Path* argumentData = arguments)
        fixed (Native.Loaded* loadedData = loaded)
            status = load(_handle.Pointer, argumentData, (nuint)arguments.Length, loadedData, &count);
        GC.KeepAlive(utf8);
        GC.KeepAlive(this);
        Native.Check(status);

        var results = new T[(int)count];
        for (var i = 0; i < results.Length; i++)
            results[i] = wrap(loaded[i].Handle, loaded[i].Object);
        return results;
    }

    /// <summary>Reads the raw bytes of a file. The path includes its extension.</summary>
    [SkipLocalsInit]
    public NativeBuffer? ReadFile(string path)
    {
        var utf8 = new Utf8Argument(path, stackalloc byte[Utf8Argument.StackSize]);
        nint buffer;
        Status status;
        fixed (byte* data = utf8.Bytes)
            status = Native.dataminer_read_file(_handle.Pointer, data, (nuint)utf8.Bytes.Length, &buffer);
        GC.KeepAlive(this);
        utf8.Dispose();
        return Native.Check(status) ? new NativeBuffer(buffer) : null;
    }

    /// <summary>Lists the files in one directory, or returns null when it does not exist.</summary>
    [SkipLocalsInit]
    public GameDirectory? OpenDirectory(string path)
    {
        var utf8 = new Utf8Argument(path, stackalloc byte[Utf8Argument.StackSize]);
        nint directory;
        Status status;
        fixed (byte* data = utf8.Bytes)
            status = Native.dataminer_open_directory(_handle.Pointer, data, (nuint)utf8.Bytes.Length, &directory);
        GC.KeepAlive(this);
        utf8.Dispose();
        return Native.Check(status) ? new GameDirectory(this, directory) : null;
    }

    [SkipLocalsInit]
    internal LoadedObject? LoadObject(nint file, string exportName)
    {
        var export = new Utf8Argument(exportName, stackalloc byte[Utf8Argument.StackSize]);
        nint handle, obj;
        Status status;
        fixed (byte* data = export.Bytes)
            status = Native.dataminer_load_file_object(_handle.Pointer, file, data, (nuint)export.Bytes.Length, &handle, &obj);
        GC.KeepAlive(this);
        export.Dispose();
        return Native.Check(status) ? new LoadedObject(handle, obj) : null;
    }

    internal UPackage? LoadPackage(nint file)
    {
        nint handle, obj;
        var status = Native.dataminer_load_file_package(_handle.Pointer, file, &handle, &obj);
        GC.KeepAlive(this);
        return Native.Check(status) ? new UPackage(handle, obj) : null;
    }
}

/// <summary>The files in one directory. The parser only stores hashes of file names, so load a file to learn its name.</summary>
public sealed unsafe class GameDirectory : IDisposable
{
    private readonly NativeHandle _handle;
    private readonly nint* _files;

    internal GameDirectory(Dataminer miner, nint directory)
    {
        Miner = miner;
        _handle = new NativeHandle(directory, &Release);
        nuint count;
        _files = Native.directory_files(directory, &count);
        Count = (int)count;
    }

    private static void Release(nint directory) => Native.directory_release(directory);

    internal Dataminer Miner { get; }

    public int Count { get; }

    public GameFile this[int index]
    {
        get
        {
            ArgumentOutOfRangeException.ThrowIfGreaterThanOrEqual((uint)index, (uint)Count, nameof(index));
            return new GameFile(this, index);
        }
    }

    internal nint GetFile(int index)
    {
        _handle.ThrowIfClosed();
        return _files[index];
    }

    public IEnumerator<GameFile> GetEnumerator()
    {
        for (var i = 0; i < Count; i++)
            yield return this[i];
    }

    public void Dispose() => _handle.Dispose();
}

/// <summary>A file in a GameDirectory. It stays valid until the directory is disposed.</summary>
public readonly struct GameFile
{
    private readonly GameDirectory _directory;
    private readonly int _index;

    internal GameFile(GameDirectory directory, int index)
    {
        _directory = directory;
        _index = index;
    }

    /// <summary>Reads one export. An empty name selects the primary export.</summary>
    public LoadedObject? LoadObject(string exportName = "")
    {
        var loaded = _directory.Miner.LoadObject(_directory.GetFile(_index), exportName);
        GC.KeepAlive(_directory);
        return loaded;
    }

    /// <summary>Reads every export.</summary>
    public UPackage? LoadPackage()
    {
        var loaded = _directory.Miner.LoadPackage(_directory.GetFile(_index));
        GC.KeepAlive(_directory);
        return loaded;
    }
}

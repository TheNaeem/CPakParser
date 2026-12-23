using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

[assembly: DisableRuntimeMarshalling]

namespace CPakParser;

internal enum Status
{
    Ok,
    NotFound,
    Error
}

/// <summary>
/// The functions in CPakParserDLL/include/CPakParser.h. Every signature is blittable, so a call is a plain jump into the DLL.
/// Getters that only read a few fields skip the GC transition, which makes them about as cheap as a C++ call.
/// </summary>
internal static unsafe partial class Native
{
    private const string Dll = "CPakParserDLL";

    [LibraryImport(Dll)] internal static partial byte* cpak_last_error(nuint* length);

    [LibraryImport(Dll, StringMarshalling = StringMarshalling.Utf8)] internal static partial void dataminer_options_with_oodle(string path);
    [LibraryImport(Dll)] internal static partial void dataminer_with_logging([MarshalAs(UnmanagedType.U1)] bool enable);

    [LibraryImport(Dll, StringMarshalling = StringMarshalling.Utf8)] internal static partial nint dataminer_construct(string paksDirectory);
    [LibraryImport(Dll)] internal static partial nint dataminer_construct_from_manifest(byte* manifest, nuint size);
    [LibraryImport(Dll)] internal static partial void dataminer_destroy(nint miner);
    [LibraryImport(Dll)] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool dataminer_initialize(nint miner);
    [LibraryImport(Dll, StringMarshalling = StringMarshalling.Utf8)] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool dataminer_submit_key(nint miner, string key, string? guid);
    [LibraryImport(Dll)] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool dataminer_set_file_callback(nint miner, nint callback, nint context);
    [LibraryImport(Dll, StringMarshalling = StringMarshalling.Utf8)] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool dataminer_load_type_mappings(nint miner, string path);
    [LibraryImport(Dll)] internal static partial void dataminer_set_version_ue4(nint miner, int version);
    [LibraryImport(Dll)] internal static partial void dataminer_set_version_ue5(nint miner, int version);

    [LibraryImport(Dll)] internal static partial Status dataminer_load_object(nint miner, byte* path, nuint pathLength, byte* export, nuint exportLength, nint* handle, nint* obj);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_file_object(nint miner, nint file, byte* export, nuint exportLength, nint* handle, nint* obj);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_texture(nint miner, byte* path, nuint pathLength, nint* handle, nint* obj);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_package(nint miner, byte* path, nuint pathLength, nint* handle, nint* obj);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_file_package(nint miner, nint file, nint* handle, nint* obj);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_objects(nint miner, Utf8Path* paths, nuint count, Loaded* loaded, nuint* loadedCount);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_textures(nint miner, Utf8Path* paths, nuint count, Loaded* loaded, nuint* loadedCount);
    [LibraryImport(Dll)] internal static partial Status dataminer_load_packages(nint miner, Utf8Path* paths, nuint count, Loaded* loaded, nuint* loadedCount);
    [LibraryImport(Dll)] internal static partial void handle_release(nint handle);

    [LibraryImport(Dll)] internal static partial Status dataminer_read_file(nint miner, byte* path, nuint pathLength, nint* buffer);
    [LibraryImport(Dll)] internal static partial byte* buffer_data(nint buffer, nuint* size);
    [LibraryImport(Dll)] internal static partial void buffer_release(nint buffer);

    [LibraryImport(Dll)] internal static partial Status dataminer_open_directory(nint miner, byte* path, nuint pathLength, nint* directory);
    [LibraryImport(Dll)] internal static partial nint* directory_files(nint directory, nuint* count);
    [LibraryImport(Dll)] internal static partial void directory_release(nint directory);

    [LibraryImport(Dll), SuppressGCTransition] internal static partial byte* object_get_name(nint obj, nuint* length);
    [LibraryImport(Dll)] internal static partial nint object_get_class(nint obj);
    [LibraryImport(Dll)] internal static partial nint object_get_outer(nint obj);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial uint object_get_flags(nint obj);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nint object_find_property(nint obj, byte* name, nuint length);
    [LibraryImport(Dll), SuppressGCTransition] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool object_is_zero_property(nint obj, byte* name, nuint length);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nuint object_property_num(nint obj);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nint object_get_property(nint obj, nuint index, byte** name, nuint* length);
    [LibraryImport(Dll)] internal static partial nuint package_export_num(nint package);
    [LibraryImport(Dll)] internal static partial nint package_get_export(nint package, nuint index);
    [LibraryImport(Dll)] internal static partial Status texture_decode(nint texture, int mip, nint* buffer);

    [LibraryImport(Dll), SuppressGCTransition] internal static partial PropertyType value_get_type(nint value);
    [LibraryImport(Dll), SuppressGCTransition] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_get_bool(nint value, bool* result);
    [LibraryImport(Dll), SuppressGCTransition] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_get_int64(nint value, long* result);
    [LibraryImport(Dll), SuppressGCTransition] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_get_uint64(nint value, ulong* result);
    [LibraryImport(Dll), SuppressGCTransition] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_get_double(nint value, double* result);
    [LibraryImport(Dll)] internal static partial byte* value_get_string(nint value, nuint* length);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nint value_get_object(nint value);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial void* value_get_native_struct(nint value, nuint* size, bool* isPlainData);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nint value_get_instanced_struct(nint value, nint* scriptStruct);
    [LibraryImport(Dll), SuppressGCTransition] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_get_tag_num(nint value, nuint* count);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial byte* value_get_tag(nint value, nuint index, nuint* length);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nint* value_get_elements(nint value, nuint* count);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial MapEntry* value_get_map_entries(nint value, nuint* count);
    [LibraryImport(Dll), SuppressGCTransition] internal static partial nint value_get_optional(nint value);
    [LibraryImport(Dll)] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_copy_numbers(nint value, PropertyType type, void* result, nuint count);
    [LibraryImport(Dll)] [return: MarshalAs(UnmanagedType.U1)] internal static partial bool value_copy_structs(nint value, nuint structSize, void* result, nuint count);

    [StructLayout(LayoutKind.Sequential)]
    internal struct MapEntry
    {
        public nint Key;
        public nint Value;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct Utf8Path
    {
        public byte* Data;
        public nuint Length;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct Loaded
    {
        public nint Handle;
        public nint Object;
    }

    internal delegate void FileCallback(nint context, byte* path, nuint length);

    internal static string ToString(byte* data, nuint length) => new((sbyte*)data, 0, (int)length, System.Text.Encoding.UTF8);

    internal static CPakParserException LastError()
    {
        nuint length;
        var data = cpak_last_error(&length);
        return new CPakParserException(ToString(data, length));
    }

    /// <summary>Returns false when nothing was found, and throws when the call failed.</summary>
    internal static bool Check(Status status) => status switch
    {
        Status.Ok => true,
        Status.NotFound => false,
        _ => throw LastError()
    };
}

/// <summary>An error reported by the native parser.</summary>
public sealed class CPakParserException(string message) : Exception(message);

/// <summary>Frees one native object, even when its wrapper was never disposed.</summary>
internal sealed unsafe class NativeHandle : SafeHandle
{
    private readonly delegate*<nint, void> _release;

    internal NativeHandle(nint handle, delegate*<nint, void> release) : base(0, true)
    {
        _release = release;
        SetHandle(handle);
    }

    public override bool IsInvalid => handle == 0;

    /// <summary>The pointer. Callers must keep this object alive until their native call returns.</summary>
    internal nint Pointer
    {
        [MethodImpl(MethodImplOptions.AggressiveInlining)]
        get
        {
            ThrowIfClosed();
            return handle;
        }
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    internal void ThrowIfClosed()
    {
        if (IsClosed)
            ThrowClosed();
    }

    private static void ThrowClosed() => throw new ObjectDisposedException("CPakParser object", "The object that owns this data was disposed.");

    protected override bool ReleaseHandle()
    {
        _release(handle);
        return true;
    }
}

/// <summary>Encodes a string as UTF-8 on the stack when it is short, which property names and paths almost always are.</summary>
internal ref struct Utf8Argument
{
    private byte[]? _rented;
    internal ReadOnlySpan<byte> Bytes;

    internal const int StackSize = 256;

    internal Utf8Argument(ReadOnlySpan<char> text, Span<byte> stack)
    {
        var size = System.Text.Encoding.UTF8.GetMaxByteCount(text.Length);
        if (size > stack.Length)
            stack = _rented = System.Buffers.ArrayPool<byte>.Shared.Rent(size);
        Bytes = stack[..System.Text.Encoding.UTF8.GetBytes(text, stack)];
    }

    internal void Dispose()
    {
        if (_rented != null)
            System.Buffers.ArrayPool<byte>.Shared.Return(_rented);
        _rented = null;
    }
}

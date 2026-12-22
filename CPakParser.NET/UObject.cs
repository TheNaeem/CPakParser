using System.Diagnostics.CodeAnalysis;
using System.Runtime.CompilerServices;

namespace CPakParser;

/// <summary>An object inside a loaded package. It stays valid until the loaded object or package it came from is disposed.</summary>
public unsafe class UObject
{
    private protected readonly nint Object;
    private protected readonly NativeHandle Owner;

    internal UObject(nint obj, NativeHandle owner)
    {
        Object = obj;
        Owner = owner;
    }

    private protected nint Pointer
    {
        [MethodImpl(MethodImplOptions.AggressiveInlining)]
        get
        {
            Owner.ThrowIfClosed();
            return Object;
        }
    }

    public string Name
    {
        get
        {
            nuint length;
            var data = Native.object_get_name(Pointer, &length);
            var name = Native.ToString(data, length);
            GC.KeepAlive(Owner);
            return name;
        }
    }

    /// <summary>Null for an export that LoadObject skipped. Load the whole package to read it.</summary>
    public UObject? Class => Related(Native.object_get_class(Pointer));

    public UObject? Outer => Related(Native.object_get_outer(Pointer));

    public uint Flags
    {
        get
        {
            var flags = Native.object_get_flags(Pointer);
            GC.KeepAlive(Owner);
            return flags;
        }
    }

    private protected UObject? Related(nint obj)
    {
        GC.KeepAlive(Owner);
        return obj == 0 ? null : new UObject(obj, Owner);
    }

    /// <summary>
    /// Finds a property. Returns false when the package did not save it, which means it has its class default, or saved it as
    /// zero. IsZero tells the two apart.
    /// </summary>
    [SkipLocalsInit]
    public bool TryGetProperty(ReadOnlySpan<char> name, out PropertyValue value)
    {
        var utf8 = new Utf8Argument(name, stackalloc byte[Utf8Argument.StackSize]);
        var found = TryGetProperty(utf8.Bytes, out value);
        utf8.Dispose();
        return found;
    }

    /// <summary>Finds a property by its UTF-8 name, such as "LargeIcon"u8. This is the fastest lookup.</summary>
    public bool TryGetProperty(ReadOnlySpan<byte> name, out PropertyValue value)
    {
        nint found;
        fixed (byte* data = name)
            found = Native.object_find_property(Pointer, data, (nuint)name.Length);
        GC.KeepAlive(Owner);
        value = new PropertyValue(found, Owner);
        return found != 0;
    }

    /// <summary>True when the package explicitly saved the property as zero, false or empty.</summary>
    [SkipLocalsInit]
    public bool IsZero(ReadOnlySpan<char> name)
    {
        var utf8 = new Utf8Argument(name, stackalloc byte[Utf8Argument.StackSize]);
        bool zero;
        fixed (byte* data = utf8.Bytes)
            zero = Native.object_is_zero_property(Pointer, data, (nuint)utf8.Bytes.Length);
        GC.KeepAlive(Owner);
        utf8.Dispose();
        return zero;
    }

    /// <summary>Reads a property. Throws when it was not saved or has another type.</summary>
    public T Get<T>(ReadOnlySpan<char> name) => TryGetProperty(name, out var value) ? value.Get<T>() : throw Missing(name.ToString());

    /// <summary>Reads a property by its UTF-8 name.</summary>
    public T Get<T>(ReadOnlySpan<byte> name) => TryGetProperty(name, out var value) ? value.Get<T>()
        : throw Missing(System.Text.Encoding.UTF8.GetString(name));

    private static KeyNotFoundException Missing(string name) => new($"The object has no saved value for \"{name}\".");

    public bool TryGet<T>(ReadOnlySpan<char> name, [MaybeNullWhen(false)] out T result)
    {
        if (TryGetProperty(name, out var value))
            return value.TryGet(out result);
        result = default;
        return false;
    }

    public bool TryGet<T>(ReadOnlySpan<byte> name, [MaybeNullWhen(false)] out T result)
    {
        if (TryGetProperty(name, out var value))
            return value.TryGet(out result);
        result = default;
        return false;
    }

    /// <summary>Every saved property. HasValue is false for the ones that were saved as zero.</summary>
    public IEnumerable<KeyValuePair<string, PropertyValue>> Properties
    {
        get
        {
            for (nuint i = 0; i < PropertyCount; i++)
                yield return GetProperty(i);
        }
    }

    private nuint PropertyCount
    {
        get
        {
            var count = Native.object_property_num(Pointer);
            GC.KeepAlive(Owner);
            return count;
        }
    }

    private KeyValuePair<string, PropertyValue> GetProperty(nuint index)
    {
        byte* name;
        nuint length;
        var value = Native.object_get_property(Pointer, index, &name, &length);
        var result = new KeyValuePair<string, PropertyValue>(Native.ToString(name, length), new PropertyValue(value, Owner));
        GC.KeepAlive(Owner);
        return result;
    }
}

/// <summary>An object returned by a load. Disposing it frees the object and everything reached through it.</summary>
public class LoadedObject : UObject, IDisposable
{
    internal unsafe LoadedObject(nint handle, nint obj) : base(obj, new NativeHandle(handle, &Release))
    {
    }

    private static void Release(nint handle) => Native.handle_release(handle);

    public void Dispose()
    {
        Owner.Dispose();
        GC.SuppressFinalize(this);
    }
}

/// <summary>A package with every export loaded.</summary>
public sealed class UPackage : LoadedObject
{
    internal UPackage(nint handle, nint obj) : base(handle, obj)
    {
        Exports = new UObject[Native.package_export_num(obj)];
        for (var i = 0; i < Exports.Length; i++)
            Exports[i] = new UObject(Native.package_get_export(obj, (nuint)i), Owner);
    }

    private UObject[] Exports { get; }

    public IReadOnlyList<UObject> GetExports() => Exports;

    public UObject? FindExport(string name) => Array.Find(Exports, export => export.Name == name);
}

public sealed unsafe class UTexture2D : LoadedObject
{
    internal UTexture2D(nint handle, nint obj) : base(handle, obj)
    {
    }

    /// <summary>Encodes a mip as PNG. A negative index selects the largest available one. Returns null when it cannot be decoded.</summary>
    public NativeBuffer? Decode(int mipIndex = -1)
    {
        nint buffer;
        var status = Native.texture_decode(Pointer, mipIndex, &buffer);
        GC.KeepAlive(Owner);
        return Native.Check(status) ? new NativeBuffer(buffer) : null;
    }
}

/// <summary>Bytes in native memory. Span reads them without a copy until the buffer is disposed.</summary>
public sealed unsafe class NativeBuffer : IDisposable
{
    private readonly NativeHandle _handle;
    private readonly byte* _data;

    internal NativeBuffer(nint buffer)
    {
        _handle = new NativeHandle(buffer, &Release);
        nuint size;
        _data = Native.buffer_data(buffer, &size);
        Length = checked((int)size);
    }

    private static void Release(nint buffer) => Native.buffer_release(buffer);

    public int Length { get; }

    /// <summary>Keep the buffer referenced, for example with a using statement, for as long as the span is in use.</summary>
    public ReadOnlySpan<byte> Span
    {
        get
        {
            _handle.ThrowIfClosed();
            return new ReadOnlySpan<byte>(_data, Length);
        }
    }

    public byte[] ToArray()
    {
        var bytes = Span.ToArray();
        GC.KeepAlive(this);
        return bytes;
    }

    public void Dispose() => _handle.Dispose();
}

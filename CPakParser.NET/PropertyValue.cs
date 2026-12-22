using System.Diagnostics.CodeAnalysis;
using System.Reflection;
using System.Runtime.CompilerServices;

namespace CPakParser;

/// <summary>Matches EPropertyType in the native parser.</summary>
public enum PropertyType : byte
{
    Byte = 0,
    Bool = 1,
    Int = 2,
    Float = 3,
    Object = 4,
    Name = 5,
    Delegate = 6,
    Double = 7,
    Array = 8,
    Struct = 9,
    Str = 10,
    Text = 11,
    MulticastDelegate = 13,
    SoftObject = 17,
    UInt64 = 18,
    UInt32 = 19,
    UInt16 = 20,
    Int64 = 21,
    Int16 = 22,
    Int8 = 23,
    Map = 24,
    Set = 25,
    Enum = 26,
    Optional = 28,
    Unknown = 0xFF
}

/// <summary>
/// A property value inside a loaded object. It is two pointers, allocates nothing, and reads from native memory on request.
/// It stays valid until the loaded object or package it came from is disposed.
/// </summary>
public readonly unsafe struct PropertyValue
{
    private readonly nint _value;
    private readonly NativeHandle _owner;

    internal PropertyValue(nint value, NativeHandle owner)
    {
        _value = value;
        _owner = owner;
    }

    /// <summary>False for a property that was saved as zero, and for a default PropertyValue.</summary>
    public bool HasValue => _value != 0;

    public PropertyType Type
    {
        get
        {
            var type = Native.value_get_type(Pointer);
            GC.KeepAlive(_owner);
            return type;
        }
    }

    private nint Pointer
    {
        [MethodImpl(MethodImplOptions.AggressiveInlining)]
        get
        {
            if (_value == 0)
                ThrowEmpty();
            _owner.ThrowIfClosed();
            return _value;
        }
    }

    private static void ThrowEmpty() => throw new InvalidOperationException("The property has no value.");

    /// <summary>
    /// Reads the value as a number, bool, enum, string, UObject, PropertyValue, an array of those, or any struct whose layout
    /// matches the parser's native struct.
    /// </summary>
    public T Get<T>() => TryGet<T>(out var result) ? result
        : throw new InvalidCastException($"A {Type} property cannot be read as {typeof(T)}.");

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    public bool TryGet<T>([MaybeNullWhen(false)] out T result)
    {
        // The JIT compiles this method once for each value type and keeps only the matching branch.
        Unsafe.SkipInit(out result);
        bool success;
        if (typeof(T) == typeof(bool))
        {
            bool value;
            success = Native.value_get_bool(Pointer, &value);
            result = (T)(object)value;
        }
        else if (typeof(T) == typeof(float) || typeof(T) == typeof(double))
        {
            double value;
            success = Native.value_get_double(Pointer, &value);
            result = typeof(T) == typeof(float) ? (T)(object)(float)value : (T)(object)value;
        }
        else if (typeof(T) == typeof(ulong))
        {
            ulong value;
            success = Native.value_get_uint64(Pointer, &value);
            result = (T)(object)value;
        }
        else if (typeof(T) == typeof(int) || typeof(T) == typeof(long) || typeof(T) == typeof(uint) || typeof(T) == typeof(byte)
            || typeof(T) == typeof(sbyte) || typeof(T) == typeof(short) || typeof(T) == typeof(ushort))
        {
            long value;
            success = Native.value_get_int64(Pointer, &value) && TryNarrow(value, out result);
        }
        else if (typeof(T) == typeof(PropertyValue))
        {
            result = (T)(object)this;
            success = _value != 0;
        }
        else if (typeof(T).IsValueType)
        {
            return typeof(T).IsEnum ? TryGetEnum(out result) : TryGetStruct(out result);
        }
        else
        {
            return TryGetReference(out result);
        }
        GC.KeepAlive(_owner);
        return success;
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static bool TryNarrow<T>(long value, out T result)
    {
        Unsafe.SkipInit(out result);
        if (typeof(T) == typeof(int)) { result = (T)(object)(int)value; return value == (int)value; }
        if (typeof(T) == typeof(uint)) { result = (T)(object)(uint)value; return value == (uint)value; }
        if (typeof(T) == typeof(byte)) { result = (T)(object)(byte)value; return value == (byte)value; }
        if (typeof(T) == typeof(sbyte)) { result = (T)(object)(sbyte)value; return value == (sbyte)value; }
        if (typeof(T) == typeof(short)) { result = (T)(object)(short)value; return value == (short)value; }
        if (typeof(T) == typeof(ushort)) { result = (T)(object)(ushort)value; return value == (ushort)value; }
        result = (T)(object)value;
        return true;
    }

    /// <summary>Reads the entry name that matches a C# enum, or the number when the names differ.</summary>
    private bool TryGetEnum<T>(out T result)
    {
        Unsafe.SkipInit(out result);
        long number;
        var success = Native.value_get_int64(Pointer, &number);
        GC.KeepAlive(_owner);
        if (success)
            result = (T)Enum.ToObject(typeof(T), number);
        return success;
    }

    private bool TryGetStruct<T>(out T result)
    {
        Unsafe.SkipInit(out result);
        nuint size;
        bool isPlainData;
        var data = Native.value_get_native_struct(Pointer, &size, &isPlainData);
        var success = data != null;
        if (success)
        {
            CheckStruct<T>(size, isPlainData);
            result = Unsafe.ReadUnaligned<T>(data);
        }
        GC.KeepAlive(_owner);
        return success;
    }

    private static void CheckStruct<T>(nuint size, bool isPlainData)
    {
        if (RuntimeHelpers.IsReferenceOrContainsReferences<T>())
            throw new InvalidCastException($"{typeof(T)} contains references, so it cannot be read from native memory.");
        if (!isPlainData)
            throw new InvalidCastException($"The native struct holds C++ strings or containers, so it cannot be read as {typeof(T)}.");
        if (size != (nuint)Unsafe.SizeOf<T>())
            throw new InvalidCastException($"The native struct is {size} bytes, but {typeof(T)} is {Unsafe.SizeOf<T>()} bytes.");
    }

    private bool TryGetReference<T>([MaybeNullWhen(false)] out T result)
    {
        object? value = null;
        if (typeof(T) == typeof(string))
            value = GetString();
        else if (typeof(T) == typeof(UObject))
            value = GetObject();
        else if (typeof(T).IsArray)
            return ArrayReader<T>.Read(this, out result);
        result = (T?)value;
        return value != null;
    }

    /// <summary>Reads a string, name, text, enum name, soft object path or delegate function name.</summary>
    public string? GetString()
    {
        nuint length;
        var data = Native.value_get_string(Pointer, &length);
        var result = data == null ? null : Native.ToString(data, length);
        GC.KeepAlive(_owner);
        return result;
    }

    /// <summary>Reads an object reference, or the properties of a struct without a native serializer.</summary>
    public UObject? GetObject()
    {
        var value = Native.value_get_object(Pointer);
        return value == 0 ? null : new UObject(value, _owner);
    }

    /// <summary>
    /// The memory of a natively serialized struct, or null. Use this for structs you want to walk yourself. When isPlainData is
    /// false, the memory also holds C++ strings or containers. It stays valid until the owning object or package is disposed.
    /// </summary>
    public void* GetNativeStruct(out int size, out bool isPlainData)
    {
        nuint nativeSize;
        bool plain;
        var data = Native.value_get_native_struct(Pointer, &nativeSize, &plain);
        GC.KeepAlive(_owner);
        size = (int)nativeSize;
        isPlainData = plain;
        return data;
    }

    /// <summary>Reads the payload of an instanced struct. It is usually a struct with properties, so GetObject reads it.</summary>
    public bool TryGetInstancedStruct(out PropertyValue payload, out UObject? scriptStruct)
    {
        nint type;
        var value = Native.value_get_instanced_struct(Pointer, &type);
        GC.KeepAlive(_owner);
        payload = new PropertyValue(value, _owner);
        scriptStruct = type == 0 ? null : new UObject(type, _owner);
        return value != 0;
    }

    /// <summary>Reads a gameplay tag container, or returns null.</summary>
    public string[]? GetTags()
    {
        nuint count;
        if (!Native.value_get_tag_num(Pointer, &count))
            return null;
        var tags = new string[count];
        for (var i = 0; i < tags.Length; i++)
        {
            nuint length;
            var data = Native.value_get_tag(_value, (nuint)i, &length);
            tags[i] = Native.ToString(data, length);
        }
        GC.KeepAlive(_owner);
        return tags;
    }

    /// <summary>The elements of an array or set. Empty for any other type.</summary>
    public PropertyArray Elements
    {
        get
        {
            nuint count;
            var data = Native.value_get_elements(Pointer, &count);
            return new PropertyArray(data, (int)count, _owner);
        }
    }

    /// <summary>The entries of a map. Empty for any other type.</summary>
    public KeyValuePair<PropertyValue, PropertyValue>[] GetMapEntries()
    {
        nuint count;
        var data = Native.value_get_map_entries(Pointer, &count);
        var entries = new KeyValuePair<PropertyValue, PropertyValue>[count];
        for (var i = 0; i < entries.Length; i++)
            entries[i] = new(new PropertyValue(data[i].Key, _owner), new PropertyValue(data[i].Value, _owner));
        GC.KeepAlive(_owner);
        return entries;
    }

    /// <summary>Reads an optional. HasValue is false on the result when it is not set.</summary>
    public PropertyValue GetOptional()
    {
        var value = Native.value_get_optional(Pointer);
        GC.KeepAlive(_owner);
        return new PropertyValue(value, _owner);
    }

    /// <summary>Copies a whole array or set. Numbers, bools and native structs are copied in a single native call.</summary>
    public bool TryGetArray<T>([MaybeNullWhen(false)] out T[] result)
    {
        var type = Type;
        if (type is not (PropertyType.Array or PropertyType.Set))
        {
            result = null;
            return false;
        }

        var elements = Elements;
        if (elements.Count == 0)
        {
            result = [];
            return true;
        }

        var success = true;
        var numberType = NumberType<T>();
        if (numberType != PropertyType.Unknown)
        {
            result = GC.AllocateUninitializedArray<T>(elements.Count);
            fixed (void* data = &Unsafe.As<T, byte>(ref result[0]))
                success = Native.value_copy_numbers(_value, numberType, data, (nuint)result.Length);
        }
        else if (typeof(T).IsValueType && !typeof(T).IsEnum && typeof(T) != typeof(PropertyValue))
        {
            if (!elements[0].TryGet<T>(out _)) // Throws when the C# struct does not match
            {
                result = null;
                return false;
            }
            result = GC.AllocateUninitializedArray<T>(elements.Count);
            fixed (void* data = &Unsafe.As<T, byte>(ref result[0]))
                success = Native.value_copy_structs(_value, (nuint)Unsafe.SizeOf<T>(), data, (nuint)result.Length);
        }
        else
        {
            result = new T[elements.Count];
            for (var i = 0; i < result.Length && success; i++)
            {
                var element = elements[i];
                success = element.HasValue && element.TryGet(out result[i]!);
                // A null reference is a valid object element
                success |= typeof(T) == typeof(UObject) && element.HasValue && element.Type == PropertyType.Object;
            }
        }
        GC.KeepAlive(_owner);
        if (!success)
            result = null;
        return success;
    }

    private static PropertyType NumberType<T>()
    {
        if (typeof(T) == typeof(byte)) return PropertyType.Byte;
        if (typeof(T) == typeof(sbyte)) return PropertyType.Int8;
        if (typeof(T) == typeof(short)) return PropertyType.Int16;
        if (typeof(T) == typeof(ushort)) return PropertyType.UInt16;
        if (typeof(T) == typeof(int)) return PropertyType.Int;
        if (typeof(T) == typeof(uint)) return PropertyType.UInt32;
        if (typeof(T) == typeof(long)) return PropertyType.Int64;
        if (typeof(T) == typeof(ulong)) return PropertyType.UInt64;
        if (typeof(T) == typeof(float)) return PropertyType.Float;
        if (typeof(T) == typeof(double)) return PropertyType.Double;
        if (typeof(T) == typeof(bool)) return PropertyType.Bool;
        return PropertyType.Unknown;
    }

    /// <summary>Lets Get&lt;T[]&gt; reach TryGetArray&lt;T&gt;. The reflection runs once for each array type.</summary>
    private static class ArrayReader<TArray>
    {
        internal delegate bool Reader(PropertyValue value, [MaybeNullWhen(false)] out TArray result);

        internal static readonly Reader Read = typeof(PropertyValue)
            .GetMethod(nameof(ReadArray), BindingFlags.NonPublic | BindingFlags.Static)!
            .MakeGenericMethod(typeof(TArray).GetElementType()!)
            .CreateDelegate<Reader>();
    }

    private static bool ReadArray<T>(PropertyValue value, [MaybeNullWhen(false)] out T[] result) => value.TryGetArray(out result);
}

/// <summary>The elements of an array or set. Indexing reads native memory directly and allocates nothing.</summary>
public readonly unsafe struct PropertyArray
{
    private readonly nint* _elements;
    private readonly NativeHandle _owner;

    internal PropertyArray(nint* elements, int count, NativeHandle owner)
    {
        _elements = elements;
        Count = count;
        _owner = owner;
    }

    public int Count { get; }

    public PropertyValue this[int index]
    {
        get
        {
            ArgumentOutOfRangeException.ThrowIfGreaterThanOrEqual((uint)index, (uint)Count, nameof(index));
            _owner.ThrowIfClosed();
            var element = new PropertyValue(_elements[index], _owner);
            GC.KeepAlive(_owner);
            return element;
        }
    }

    public Enumerator GetEnumerator() => new(this);

    public struct Enumerator
    {
        private readonly PropertyArray _array;
        private int _index = -1;

        internal Enumerator(PropertyArray array) => _array = array;

        public readonly PropertyValue Current => _array[_index];

        public bool MoveNext() => ++_index < _array.Count;
    }
}

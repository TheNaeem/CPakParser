#include "parallel_hashmap/phmap.h"
#include "include/CPakParser.h"
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

import CPakParser.Dataminer;
import CPakParser.Core;
import CPakParser.Reflection.PropertyTypes;
import CPakParser.Structs.GameplayTagContainer;
import CPakParser.Structs.InstancedStruct;

// CPakParser's C API. None of this file has an Unreal equivalent.

static thread_local std::string LastError;

// C++ exceptions cannot cross into another language, so every call that can throw goes through here.
template <typename T, typename Function>
static T Guard(T Failure, Function&& Body) noexcept
{
	try
	{
		return Body();
	}
	catch (const std::exception& Error)
	{
		try { LastError = Error.what(); } catch (...) {}
	}
	catch (...)
	{
		try { LastError = "Unknown error"; } catch (...) {}
	}
	return Failure;
}

struct FDirectorySnapshot
{
	FPakDirectory Files;
	std::vector<FFileEntryInfo*> Entries;
};

struct FRawFile : public ISerializableFile
{
	std::vector<uint8_t> Bytes;

	void Serialize(FArchive& Ar) override
	{
		Bytes.resize(Ar.TotalSize());
		Ar.Serialize(Bytes.data(), Bytes.size());
	}
};

static Dataminer& Get(CPakDataminer* This) { return *reinterpret_cast<Dataminer*>(This); }
static const UObject& Get(const CPakObject* Object) { return *reinterpret_cast<const UObject*>(Object); }
static const IPropValue& Get(const CPakValue* Value) { return *reinterpret_cast<const IPropValue*>(Value); }
static FFileEntryInfo& Get(const CPakFile* File) { return *reinterpret_cast<FFileEntryInfo*>(const_cast<CPakFile*>(File)); }

static const CPakObject* Wrap(const UObject* Object) { return reinterpret_cast<const CPakObject*>(Object); }
static const CPakValue* Wrap(const IPropValue* Value) { return reinterpret_cast<const CPakValue*>(Value); }

static const char* Wrap(const std::string& String, size_t* OutLength)
{
	*OutLength = String.size();
	return String.data();
}

static std::string ToString(const char* Data, size_t Length)
{
	return Length ? std::string(Data, Length) : std::string();
}

template <typename T>
static CPakStatus Return(TObjectPtr<T> Object, CPakHandle** OutHandle, const CPakObject** OutObject)
{
	if (!Object)
		return CPAK_NOT_FOUND;
	*OutObject = Wrap(static_cast<const UObject*>(Object.Get()));
	*OutHandle = reinterpret_cast<CPakHandle*>(new UObjectPtr(std::move(Object)));
	return CPAK_OK;
}

static CPakStatus Return(std::vector<uint8_t> Bytes, CPakBuffer** OutBuffer)
{
	if (Bytes.empty())
		return CPAK_NOT_FOUND;
	*OutBuffer = reinterpret_cast<CPakBuffer*>(new std::vector<uint8_t>(std::move(Bytes)));
	return CPAK_OK;
}

const char* cpak_last_error(size_t* OutLength)
{
	return Wrap(LastError, OutLength);
}

/* DATAMINER */

void dataminer_options_with_oodle(const char* OodleDllPath)
{
	Guard(false, [&] { Dataminer::Options::WithOodleDecompressor(OodleDllPath); return true; });
}

void dataminer_with_logging(bool bEnableLogging)
{
	Dataminer::Options::WithLogging(bEnableLogging);
}

CPakDataminer* dataminer_construct(const char* PaksFolderDir)
{
	return Guard<CPakDataminer*>(nullptr, [&] { return reinterpret_cast<CPakDataminer*>(new Dataminer(PaksFolderDir)); });
}

CPakDataminer* dataminer_construct_from_manifest(const uint8_t* Manifest, size_t Size)
{
	return Guard<CPakDataminer*>(nullptr, [&]
	{
		return reinterpret_cast<CPakDataminer*>(new Dataminer(std::span<const uint8_t>(Manifest, Size)));
	});
}

void dataminer_destroy(CPakDataminer* This)
{
	delete reinterpret_cast<Dataminer*>(This);
}

bool dataminer_initialize(CPakDataminer* This)
{
	return Guard(false, [&] { return Get(This).InitializeAndMount(); });
}

bool dataminer_submit_key(CPakDataminer* This, const char* AesKey, const char* Guid)
{
	return Guard(false, [&] { return Get(This).SubmitKey(AesKey, Guid); });
}

bool dataminer_set_file_callback(CPakDataminer* This, CPakFileCallback Callback, void* Context)
{
	return Guard(false, [&]
	{
		std::function<void(const std::string&)> Function;
		if (Callback)
			Function = [=](const std::string& Path) { Callback(Context, Path.data(), Path.size()); };
		Get(This).SetFileCallback(std::move(Function));
		return true;
	});
}

bool dataminer_load_type_mappings(CPakDataminer* This, const char* UsmapFilePath)
{
	return Guard(false, [&] { return Get(This).LoadTypeMappings(UsmapFilePath); });
}

void dataminer_set_version_ue4(CPakDataminer* This, int Version)
{
	Get(This).SetVersionUE4(Version);
}

void dataminer_set_version_ue5(CPakDataminer* This, int Version)
{
	Get(This).SetVersionUE5(Version);
}

size_t dataminer_files_size(CPakDataminer* This)
{
	return Guard<size_t>(0, [&] { return Get(This).Files().size(); });
}

/* LOADING */

CPakStatus dataminer_load_object(CPakDataminer* This, const char* Path, size_t PathLength,
	const char* ExportName, size_t ExportNameLength, CPakHandle** OutHandle, const CPakObject** OutObject)
{
	return Guard(CPAK_ERROR, [&]
	{
		return Return(Get(This).LoadObject(ToString(Path, PathLength), ToString(ExportName, ExportNameLength)), OutHandle, OutObject);
	});
}

CPakStatus dataminer_load_file_object(CPakDataminer* This, const CPakFile* File,
	const char* ExportName, size_t ExportNameLength, CPakHandle** OutHandle, const CPakObject** OutObject)
{
	return Guard(CPAK_ERROR, [&]
	{
		return Return(Get(This).LoadObject(Get(File), ToString(ExportName, ExportNameLength)), OutHandle, OutObject);
	});
}

CPakStatus dataminer_load_texture(CPakDataminer* This, const char* Path, size_t PathLength,
	CPakHandle** OutHandle, const CPakObject** OutTexture)
{
	return Guard(CPAK_ERROR, [&]
	{
		return Return(Get(This).LoadObject<UTexture2D>(ToString(Path, PathLength)), OutHandle, OutTexture);
	});
}

CPakStatus dataminer_load_package(CPakDataminer* This, const char* Path, size_t PathLength,
	CPakHandle** OutHandle, const CPakObject** OutPackage)
{
	return Guard(CPAK_ERROR, [&]
	{
		return Return(Get(This).LoadPackage(FGameFilePath(ToString(Path, PathLength))), OutHandle, OutPackage);
	});
}

CPakStatus dataminer_load_file_package(CPakDataminer* This, const CPakFile* File,
	CPakHandle** OutHandle, const CPakObject** OutPackage)
{
	return Guard(CPAK_ERROR, [&] { return Return(Get(This).LoadPackage(Get(File)), OutHandle, OutPackage); });
}

// Load takes the paths and returns the objects that loaded.
template <typename Function>
static CPakStatus LoadMany(const CPakString* Paths, size_t Count, CPakLoaded* OutLoaded, size_t* OutCount, Function&& Load)
{
	*OutCount = 0;
	return Guard(CPAK_ERROR, [&]
	{
		std::vector<std::string> PathStrings;
		PathStrings.reserve(Count);
		for (size_t i = 0; i < Count; i++)
			PathStrings.push_back(ToString(Paths[i].Data, Paths[i].Length));
		for (auto& Object : Load(PathStrings))
		{
			auto& Loaded = OutLoaded[*OutCount];
			Return(std::move(Object), &Loaded.Handle, &Loaded.Object);
			++*OutCount;
		}
		return CPAK_OK;
	});
}

CPakStatus dataminer_load_objects(CPakDataminer* This, const CPakString* Paths, size_t Count, CPakLoaded* OutLoaded, size_t* OutCount)
{
	return LoadMany(Paths, Count, OutLoaded, OutCount, [&](auto& PathStrings) { return Get(This).LoadObjects(PathStrings); });
}

CPakStatus dataminer_load_textures(CPakDataminer* This, const CPakString* Paths, size_t Count, CPakLoaded* OutLoaded, size_t* OutCount)
{
	return LoadMany(Paths, Count, OutLoaded, OutCount, [&](auto& PathStrings) { return Get(This).LoadObjects<UTexture2D>(PathStrings); });
}

CPakStatus dataminer_load_packages(CPakDataminer* This, const CPakString* Paths, size_t Count, CPakLoaded* OutLoaded, size_t* OutCount)
{
	return LoadMany(Paths, Count, OutLoaded, OutCount, [&](auto& PathStrings) { return Get(This).LoadPackages(PathStrings); });
}

void handle_release(CPakHandle* Handle)
{
	delete reinterpret_cast<UObjectPtr*>(Handle);
}

CPakStatus dataminer_read_file(CPakDataminer* This, const char* Path, size_t PathLength, CPakBuffer** OutBuffer)
{
	return Guard(CPAK_ERROR, [&]
	{
		const auto FullPath = ToString(Path, PathLength);
		const auto NameIndex = FullPath.find_last_of('/') + 1; // npos + 1 is 0, which leaves the directory invalid
		if (!NameIndex)
			return CPAK_NOT_FOUND;
		auto File = Get(This).SerializeFile<FRawFile>(FGameFilePath(FullPath.substr(0, NameIndex), FullPath.substr(NameIndex)));
		return Return(std::move(File->Bytes), OutBuffer);
	});
}

const uint8_t* buffer_data(const CPakBuffer* Buffer, size_t* OutSize)
{
	auto& Bytes = *reinterpret_cast<const std::vector<uint8_t>*>(Buffer);
	*OutSize = Bytes.size();
	return Bytes.data();
}

void buffer_release(CPakBuffer* Buffer)
{
	delete reinterpret_cast<std::vector<uint8_t>*>(Buffer);
}

CPakStatus dataminer_open_directory(CPakDataminer* This, const char* Path, size_t PathLength, CPakDirectory** OutDirectory)
{
	return Guard(CPAK_ERROR, [&]
	{
		auto Files = Get(This).TryGetDirectory(ToString(Path, PathLength));
		if (!Files)
			return CPAK_NOT_FOUND;
		auto Snapshot = std::make_unique<FDirectorySnapshot>();
		Snapshot->Files = std::move(*Files);
		Snapshot->Entries.reserve(Snapshot->Files.size());
		for (auto& [Name, Entry] : Snapshot->Files)
			Snapshot->Entries.push_back(&Entry);
		*OutDirectory = reinterpret_cast<CPakDirectory*>(Snapshot.release());
		return CPAK_OK;
	});
}

const CPakFile* const* directory_files(const CPakDirectory* Directory, size_t* OutCount)
{
	auto& Entries = reinterpret_cast<const FDirectorySnapshot*>(Directory)->Entries;
	*OutCount = Entries.size();
	return reinterpret_cast<const CPakFile* const*>(Entries.data());
}

void directory_release(CPakDirectory* Directory)
{
	delete reinterpret_cast<FDirectorySnapshot*>(Directory);
}

/* OBJECTS */

const char* object_get_name(const CPakObject* Object, size_t* OutLength)
{
	return Wrap(Get(Object).GetNameString(), OutLength);
}

const CPakObject* object_get_class(const CPakObject* Object)
{
	return Wrap(static_cast<const UObject*>(const_cast<UObject&>(Get(Object)).GetClass().Get()));
}

const CPakObject* object_get_outer(const CPakObject* Object)
{
	return Wrap(const_cast<UObject&>(Get(Object)).GetOuter().Get());
}

uint32_t object_get_flags(const CPakObject* Object)
{
	return const_cast<UObject&>(Get(Object)).GetFlags();
}

const CPakValue* object_find_property(const CPakObject* Object, const char* Name, size_t NameLength)
{
	return Wrap(Get(Object).FindSerializedProperty({ Name, NameLength }));
}

bool object_is_zero_property(const CPakObject* Object, const char* Name, size_t NameLength)
{
	bool bIsZero = false;
	for (auto& [PropertyName, Value] : Get(Object).GetPropertyValues())
	{
		if (PropertyName != std::string_view(Name, NameLength))
			continue;
		if (Value)
			return false; // Another element of a static array has a value
		bIsZero = true;
	}
	return bIsZero;
}

size_t object_property_num(const CPakObject* Object)
{
	return Get(Object).GetPropertyValues().size();
}

const CPakValue* object_get_property(const CPakObject* Object, size_t Index, const char** OutName, size_t* OutNameLength)
{
	auto& Properties = Get(Object).GetPropertyValues();
	if (Index >= Properties.size())
	{
		*OutName = nullptr;
		*OutNameLength = 0;
		return nullptr;
	}
	*OutName = Wrap(Properties[Index].first, OutNameLength);
	return Wrap(Properties[Index].second.get());
}

static UPackage* AsPackage(const CPakObject* Object)
{
	return dynamic_cast<UPackage*>(const_cast<UObject*>(&Get(Object)));
}

size_t package_export_num(const CPakObject* Package)
{
	auto* This = AsPackage(Package);
	return This ? This->GetExports().size() : 0;
}

const CPakObject* package_get_export(const CPakObject* Package, size_t Index)
{
	auto* This = AsPackage(Package);
	return This && Index < This->GetExports().size() ? Wrap(This->GetExports()[Index].Get()) : nullptr;
}

CPakStatus texture_decode(const CPakObject* Texture, int32_t MipIndex, CPakBuffer** OutBuffer)
{
	return Guard(CPAK_ERROR, [&]
	{
		auto* This = dynamic_cast<const UTexture2D*>(&Get(Texture));
		if (!This)
			throw std::runtime_error("The object was not loaded as a texture");
		return Return(MipIndex < 0 ? This->Decode() : This->DecodeMip(MipIndex), OutBuffer);
	});
}

/* VALUES */

// Calls Body with the exact stored number. The type tag makes the cast safe without a dynamic_cast.
template <typename Function>
static bool VisitNumber(const IPropValue& Value, Function&& Body)
{
	switch (Value.GetType())
	{
	case EPropertyType::ByteProperty: return Body(static_cast<const FByteProperty::Value&>(Value));
	case EPropertyType::Int8Property: return Body(static_cast<const FInt8Property::Value&>(Value));
	case EPropertyType::Int16Property: return Body(static_cast<const FInt16Property::Value&>(Value));
	case EPropertyType::IntProperty: return Body(static_cast<const FIntProperty::Value&>(Value));
	case EPropertyType::Int64Property: return Body(static_cast<const FInt64Property::Value&>(Value));
	case EPropertyType::UInt16Property: return Body(static_cast<const FUInt16Property::Value&>(Value));
	case EPropertyType::UInt32Property: return Body(static_cast<const FUInt32Property::Value&>(Value));
	case EPropertyType::UInt64Property: return Body(static_cast<const FUInt64Property::Value&>(Value));
	case EPropertyType::FloatProperty: return Body(static_cast<const FFloatProperty::Value&>(Value));
	case EPropertyType::DoubleProperty: return Body(static_cast<const FDoubleProperty::Value&>(Value));
	case EPropertyType::EnumProperty:
	{
		auto& Number = static_cast<const FEnumProperty::Value&>(Value).Number;
		return Number && VisitNumber(*Number, Body);
	}
	default: return false;
	}
}

template <typename T, typename ValueType>
static bool ReadNumber(const ValueType& Value, T& Out)
{
	using Stored = decltype(Value.Val);
	if constexpr (std::is_same_v<T, Stored>)
	{
		Out = Value.Val;
		return true;
	}
	else if constexpr (std::is_integral_v<T> && std::is_integral_v<Stored>)
	{
		if (!std::in_range<T>(Value.Val))
			return false;
		Out = static_cast<T>(Value.Val);
		return true;
	}
	else
	{
		// FNumericProperty checks the bounds of the remaining conversions.
		auto Number = Value.template TryGetValue<T>();
		if (Number)
			Out = *Number;
		return Number.has_value();
	}
}

template <typename T>
static bool GetNumber(const CPakValue* Value, T* Out)
{
	return VisitNumber(Get(Value), [&](auto& Number) { return ReadNumber(Number, *Out); });
}

uint8_t value_get_type(const CPakValue* Value)
{
	return static_cast<uint8_t>(Get(Value).GetType());
}

bool value_get_bool(const CPakValue* Value, bool* Out)
{
	auto& This = Get(Value);
	if (This.GetType() != EPropertyType::BoolProperty)
		return false;
	*Out = static_cast<const FBoolProperty::Value&>(This).Val;
	return true;
}

bool value_get_int64(const CPakValue* Value, int64_t* Out)
{
	return GetNumber(Value, Out);
}

bool value_get_uint64(const CPakValue* Value, uint64_t* Out)
{
	return GetNumber(Value, Out);
}

bool value_get_double(const CPakValue* Value, double* Out)
{
	return GetNumber(Value, Out);
}

// Returns the native struct when it has the requested C++ type.
template <typename T>
static const T* GetNative(const IPropValue& Value)
{
	const auto View = Value.GetNativeStruct();
	return View.CppType && *View.CppType == typeid(T) ? static_cast<const T*>(View.Data) : nullptr;
}

const char* value_get_string(const CPakValue* Value, size_t* OutLength)
{
	static thread_local std::string Built;
	*OutLength = 0;
	auto& This = Get(Value);
	switch (This.GetType())
	{
	case EPropertyType::StrProperty: return Wrap(static_cast<const FStrProperty::Value&>(This).Str, OutLength);
	case EPropertyType::NameProperty: return Wrap(static_cast<const FNameProperty::Value&>(This).Name.GetString(), OutLength);
	case EPropertyType::TextProperty: return Wrap(static_cast<const FTextProperty::Value&>(This).Text.ToString(), OutLength);
	case EPropertyType::EnumProperty:
	{
		auto& Name = static_cast<const FEnumProperty::Value&>(This).EnumName;
		return Name.empty() ? nullptr : Wrap(Name, OutLength);
	}
	default: break;
	}
	return Guard<const char*>(nullptr, [&]() -> const char*
	{
		switch (This.GetType())
		{
		case EPropertyType::SoftObjectProperty: Built = static_cast<const FSoftObjectProperty::Value&>(This).Path.ToString(); break;
		case EPropertyType::DelegateProperty: Built = static_cast<const FDelegateProperty::Value&>(This).Delegate.GetFunctionName(); break;
		case EPropertyType::StructProperty:
			if (auto* Path = GetNative<FSoftObjectPath>(This))
			{
				Built = Path->ToString();
				break;
			}
			return nullptr;
		default: return nullptr;
		}
		return Wrap(Built, OutLength);
	});
}

const CPakObject* value_get_object(const CPakValue* Value)
{
	auto& This = Get(Value);
	if (This.GetType() == EPropertyType::ObjectProperty)
		return Wrap(static_cast<const FObjectProperty::Value&>(This).Object.Get());
	if (This.GetType() == EPropertyType::StructProperty && !This.GetNativeStruct().Data)
		return Wrap(static_cast<const FStructProperty::Value&>(This).StructObject.Get());
	return nullptr;
}

const void* value_get_native_struct(const CPakValue* Value, size_t* OutSize, bool* bIsPlainData)
{
	const auto View = Get(Value).GetNativeStruct();
	*OutSize = View.Size;
	*bIsPlainData = View.bPlainData;
	return View.Data;
}

const CPakValue* value_get_instanced_struct(const CPakValue* Value, const CPakObject** OutScriptStruct)
{
	auto* Struct = GetNative<FInstancedStruct>(Get(Value));
	if (OutScriptStruct)
		*OutScriptStruct = Struct ? Wrap(static_cast<const UObject*>(Struct->ScriptStruct.Get())) : nullptr;
	return Struct ? Wrap(Struct->Value.get()) : nullptr;
}

bool value_get_tag_num(const CPakValue* Value, size_t* OutCount)
{
	auto* Container = GetNative<FGameplayTagContainer>(Get(Value));
	*OutCount = Container ? Container->GetTags().size() : 0;
	return Container != nullptr;
}

const char* value_get_tag(const CPakValue* Value, size_t Index, size_t* OutLength)
{
	auto* Container = GetNative<FGameplayTagContainer>(Get(Value));
	if (Container && Index < Container->GetTags().size())
		return Wrap(Container->GetTags()[Index].GetName().GetString(), OutLength);
	*OutLength = 0;
	return nullptr;
}

static std::span<const std::unique_ptr<IPropValue>> GetElements(const IPropValue& Value)
{
	switch (Value.GetType())
	{
	case EPropertyType::ArrayProperty: return static_cast<const FArrayProperty::Value&>(Value).Array;
	case EPropertyType::SetProperty: return static_cast<const FSetProperty::Value&>(Value).Set;
	default: return {};
	}
}

const CPakValue* const* value_get_elements(const CPakValue* Value, size_t* OutCount)
{
	// A unique_ptr with the default deleter is only the pointer, so the storage can be shared as it is.
	static_assert(sizeof(std::unique_ptr<IPropValue>) == sizeof(CPakValue*));
	const auto Elements = GetElements(Get(Value));
	*OutCount = Elements.size();
	return reinterpret_cast<const CPakValue* const*>(Elements.data());
}

const CPakMapEntry* value_get_map_entries(const CPakValue* Value, size_t* OutCount)
{
	*OutCount = 0;
	auto& This = Get(Value);
	if (This.GetType() != EPropertyType::MapProperty)
		return nullptr;
	auto& Entries = static_cast<const FMapProperty::Value&>(This).Entries;
	static_assert(sizeof(Entries[0]) == sizeof(CPakMapEntry));
	*OutCount = Entries.size();
	return reinterpret_cast<const CPakMapEntry*>(Entries.data());
}

const CPakValue* value_get_optional(const CPakValue* Value)
{
	auto& This = Get(Value);
	return This.GetType() == EPropertyType::OptionalProperty
		? Wrap(static_cast<const FOptionalProperty::Value&>(This).Element.get()) : nullptr;
}

template <typename T>
static bool CopyNumbers(std::span<const std::unique_ptr<IPropValue>> Elements, void* Out)
{
	auto* Numbers = static_cast<T*>(Out);
	for (auto& Element : Elements)
	{
		if (!Element || !VisitNumber(*Element, [&](auto& Number) { return ReadNumber(Number, *Numbers); }))
			return false;
		++Numbers;
	}
	return true;
}

bool value_copy_numbers(const CPakValue* Value, uint8_t NumberType, void* Out, size_t Count)
{
	const auto Elements = GetElements(Get(Value));
	if (Elements.size() != Count)
		return false;

	switch (static_cast<EPropertyType>(NumberType))
	{
	case EPropertyType::ByteProperty: return CopyNumbers<uint8_t>(Elements, Out);
	case EPropertyType::Int8Property: return CopyNumbers<int8_t>(Elements, Out);
	case EPropertyType::Int16Property: return CopyNumbers<int16_t>(Elements, Out);
	case EPropertyType::IntProperty: return CopyNumbers<int32_t>(Elements, Out);
	case EPropertyType::Int64Property: return CopyNumbers<int64_t>(Elements, Out);
	case EPropertyType::UInt16Property: return CopyNumbers<uint16_t>(Elements, Out);
	case EPropertyType::UInt32Property: return CopyNumbers<uint32_t>(Elements, Out);
	case EPropertyType::UInt64Property: return CopyNumbers<uint64_t>(Elements, Out);
	case EPropertyType::FloatProperty: return CopyNumbers<float>(Elements, Out);
	case EPropertyType::DoubleProperty: return CopyNumbers<double>(Elements, Out);
	case EPropertyType::BoolProperty:
	{
		auto* Bools = static_cast<bool*>(Out);
		for (auto& Element : Elements)
		{
			if (!Element || !value_get_bool(Wrap(Element.get()), Bools++))
				return false;
		}
		return true;
	}
	default: return false;
	}
}

bool value_copy_structs(const CPakValue* Value, size_t StructSize, void* Out, size_t Count)
{
	const auto Elements = GetElements(Get(Value));
	if (Elements.size() != Count)
		return false;

	auto* Bytes = static_cast<uint8_t*>(Out);
	for (auto& Element : Elements)
	{
		const auto View = Element ? Element->GetNativeStruct() : FNativeStructView();
		if (!View.bPlainData || View.Size != StructSize)
			return false;
		std::memcpy(Bytes, View.Data, StructSize);
		Bytes += StructSize;
	}
	return true;
}

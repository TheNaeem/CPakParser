#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef CPAKPARSERDLL_EXPORTS
#define CPAKPARSERDLL_API __declspec(dllexport)
#else
#define CPAKPARSERDLL_API __declspec(dllimport)
#endif

/*
* CPakParser's C API. This header only needs a C compiler.
*
* Ownership: a CPakHandle, CPakDirectory, CPakBuffer or CPakDataminer belongs to the caller, who frees it with its own
* release function. Everything else is borrowed. An object, value or string stays valid until the handle it was reached
* through is released, and freeing the Dataminer first is fine. Directories and files need their Dataminer.
*
* Strings are UTF-8 and come with a length. Always use the length.
*
* Threads: loads can run on any number of threads once mounting and the mappings are done. Loaded objects are read-only.
*/

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CPakDataminer CPakDataminer;
typedef struct CPakDirectory CPakDirectory; // A snapshot of one directory
typedef struct CPakFile CPakFile;           // A file in a CPakDirectory
typedef struct CPakHandle CPakHandle;       // Keeps a loaded object and its whole package alive
typedef struct CPakObject CPakObject;       // UObject
typedef struct CPakValue CPakValue;         // IPropValue
typedef struct CPakBuffer CPakBuffer;

typedef enum CPakStatus
{
	CPAK_OK = 0,
	CPAK_NOT_FOUND = 1,
	CPAK_ERROR = 2 // cpak_last_error has the message
} CPakStatus;

// Matches EPropertyType.
typedef enum CPakPropertyType
{
	CPAK_BYTE = 0,
	CPAK_BOOL = 1,
	CPAK_INT = 2,
	CPAK_FLOAT = 3,
	CPAK_OBJECT = 4,
	CPAK_NAME = 5,
	CPAK_DELEGATE = 6,
	CPAK_DOUBLE = 7,
	CPAK_ARRAY = 8,
	CPAK_STRUCT = 9,
	CPAK_STR = 10,
	CPAK_TEXT = 11,
	CPAK_MULTICAST_DELEGATE = 13,
	CPAK_SOFT_OBJECT = 17,
	CPAK_UINT64 = 18,
	CPAK_UINT32 = 19,
	CPAK_UINT16 = 20,
	CPAK_INT64 = 21,
	CPAK_INT16 = 22,
	CPAK_INT8 = 23,
	CPAK_MAP = 24,
	CPAK_SET = 25,
	CPAK_ENUM = 26,
	CPAK_OPTIONAL = 28,
	CPAK_UNKNOWN = 0xFF
} CPakPropertyType;

typedef struct CPakMapEntry
{
	const CPakValue* Key;
	const CPakValue* Value;
} CPakMapEntry;

typedef struct CPakString
{
	const char* Data;
	size_t Length;
} CPakString;

typedef struct CPakLoaded
{
	CPakHandle* Handle; // Release each one with handle_release
	const CPakObject* Object;
} CPakLoaded;

// Path is only valid during the call.
typedef void (*CPakFileCallback)(void* Context, const char* Path, size_t Length);

/* ERRORS */

// The last error on this thread. Valid until the next failing call on this thread.
CPAKPARSERDLL_API const char* cpak_last_error(size_t* OutLength);

/* DATAMINER */

CPAKPARSERDLL_API void dataminer_options_with_oodle(const char* OodleDllPath);
CPAKPARSERDLL_API void dataminer_with_logging(bool bEnableLogging);

// Null on failure.
CPAKPARSERDLL_API CPakDataminer* dataminer_construct(const char* PaksFolderDir);
CPAKPARSERDLL_API CPakDataminer* dataminer_construct_from_manifest(const uint8_t* Manifest, size_t Size);
CPAKPARSERDLL_API void dataminer_destroy(CPakDataminer* This);

CPAKPARSERDLL_API bool dataminer_initialize(CPakDataminer* This); // Also mounts every archive
CPAKPARSERDLL_API bool dataminer_submit_key(CPakDataminer* This, const char* AesKey, const char* Guid); // Guid can be null
// Receives the full path of every file as its archive mounts, from dataminer_initialize or dataminer_submit_key. Set it before
// mounting. Calls come one at a time, and a file in several archives is reported for each. The callback must not call back
// into this Dataminer or let an exception escape. A null Callback removes it.
CPAKPARSERDLL_API bool dataminer_set_file_callback(CPakDataminer* This, CPakFileCallback Callback, void* Context);
CPAKPARSERDLL_API bool dataminer_load_type_mappings(CPakDataminer* This, const char* UsmapFilePath);
CPAKPARSERDLL_API void dataminer_set_version_ue4(CPakDataminer* This, int Version);
CPAKPARSERDLL_API void dataminer_set_version_ue5(CPakDataminer* This, int Version);
CPAKPARSERDLL_API size_t dataminer_files_size(CPakDataminer* This); // The number of directories

/* LOADING */

// Reads one export, which is the fastest load. References to the package's other exports are blank objects, so load the
// package to follow them. An empty ExportName selects the export named by the path, or the primary export of a file.
CPAKPARSERDLL_API CPakStatus dataminer_load_object(CPakDataminer* This, const char* Path, size_t PathLength,
	const char* ExportName, size_t ExportNameLength, CPakHandle** OutHandle, const CPakObject** OutObject);
CPAKPARSERDLL_API CPakStatus dataminer_load_file_object(CPakDataminer* This, const CPakFile* File,
	const char* ExportName, size_t ExportNameLength, CPakHandle** OutHandle, const CPakObject** OutObject);
CPAKPARSERDLL_API CPakStatus dataminer_load_texture(CPakDataminer* This, const char* Path, size_t PathLength,
	CPakHandle** OutHandle, const CPakObject** OutTexture);

// Reads every export.
CPAKPARSERDLL_API CPakStatus dataminer_load_package(CPakDataminer* This, const char* Path, size_t PathLength,
	CPakHandle** OutHandle, const CPakObject** OutPackage);
CPAKPARSERDLL_API CPakStatus dataminer_load_file_package(CPakDataminer* This, const CPakFile* File,
	CPakHandle** OutHandle, const CPakObject** OutPackage);
CPAKPARSERDLL_API void handle_release(CPakHandle* Handle);

// These load many paths in parallel. OutLoaded needs room for Count entries, and OutCount receives how many loaded.
// The results keep the order of the paths. A path that fails is logged, if logging is on, and left out.
CPAKPARSERDLL_API CPakStatus dataminer_load_objects(CPakDataminer* This, const CPakString* Paths, size_t Count,
	CPakLoaded* OutLoaded, size_t* OutCount);
CPAKPARSERDLL_API CPakStatus dataminer_load_textures(CPakDataminer* This, const CPakString* Paths, size_t Count,
	CPakLoaded* OutLoaded, size_t* OutCount);
CPAKPARSERDLL_API CPakStatus dataminer_load_packages(CPakDataminer* This, const CPakString* Paths, size_t Count,
	CPakLoaded* OutLoaded, size_t* OutCount);

// The raw bytes of a file. The path includes its extension.
CPAKPARSERDLL_API CPakStatus dataminer_read_file(CPakDataminer* This, const char* Path, size_t PathLength, CPakBuffer** OutBuffer);
CPAKPARSERDLL_API const uint8_t* buffer_data(const CPakBuffer* Buffer, size_t* OutSize);
CPAKPARSERDLL_API void buffer_release(CPakBuffer* Buffer);

CPAKPARSERDLL_API CPakStatus dataminer_open_directory(CPakDataminer* This, const char* Path, size_t PathLength, CPakDirectory** OutDirectory);
CPAKPARSERDLL_API const CPakFile* const* directory_files(const CPakDirectory* Directory, size_t* OutCount);
CPAKPARSERDLL_API void directory_release(CPakDirectory* Directory);

/* OBJECTS */

CPAKPARSERDLL_API const char* object_get_name(const CPakObject* Object, size_t* OutLength);
CPAKPARSERDLL_API const CPakObject* object_get_class(const CPakObject* Object); // Null for a blank object
CPAKPARSERDLL_API const CPakObject* object_get_outer(const CPakObject* Object);
CPAKPARSERDLL_API uint32_t object_get_flags(const CPakObject* Object);

// Null when the package did not save the property. It then has its class default, unless object_is_zero_property says otherwise.
CPAKPARSERDLL_API const CPakValue* object_find_property(const CPakObject* Object, const char* Name, size_t NameLength);
// True when the package explicitly saved the property as zero, false or empty.
CPAKPARSERDLL_API bool object_is_zero_property(const CPakObject* Object, const char* Name, size_t NameLength);
CPAKPARSERDLL_API size_t object_property_num(const CPakObject* Object);
// Returns null, but still sets the name, when the property was saved as zero.
CPAKPARSERDLL_API const CPakValue* object_get_property(const CPakObject* Object, size_t Index, const char** OutName, size_t* OutNameLength);

// These need an object from dataminer_load_package or dataminer_load_file_package.
CPAKPARSERDLL_API size_t package_export_num(const CPakObject* Package);
CPAKPARSERDLL_API const CPakObject* package_get_export(const CPakObject* Package, size_t Index);

// Returns encoded PNG bytes. A negative MipIndex selects the largest available mip. Needs an object from dataminer_load_texture.
CPAKPARSERDLL_API CPakStatus texture_decode(const CPakObject* Texture, int32_t MipIndex, CPakBuffer** OutBuffer);

/* VALUES */

CPAKPARSERDLL_API uint8_t value_get_type(const CPakValue* Value); // CPakPropertyType

// These return false when the value has another type or does not fit.
CPAKPARSERDLL_API bool value_get_bool(const CPakValue* Value, bool* Out);
CPAKPARSERDLL_API bool value_get_int64(const CPakValue* Value, int64_t* Out);
CPAKPARSERDLL_API bool value_get_uint64(const CPakValue* Value, uint64_t* Out);
CPAKPARSERDLL_API bool value_get_double(const CPakValue* Value, double* Out);

// Reads a string, name, text, enum name, soft object path or delegate function name, or returns null.
// Paths are built on request, so copy one before the next value_get_string call on this thread.
CPAKPARSERDLL_API const char* value_get_string(const CPakValue* Value, size_t* OutLength);

// An object reference, or the properties of a struct without a native serializer.
CPAKPARSERDLL_API const CPakObject* value_get_object(const CPakValue* Value);

// The memory of a natively serialized struct, or null. The layout is CPakParser's own C++ struct. Check the size, and only
// read the struct from another language when bIsPlainData is set, because it otherwise holds C++ strings or containers.
CPAKPARSERDLL_API const void* value_get_native_struct(const CPakValue* Value, size_t* OutSize, bool* bIsPlainData);

// The payload of an instanced struct, or null. OutScriptStruct can be null.
CPAKPARSERDLL_API const CPakValue* value_get_instanced_struct(const CPakValue* Value, const CPakObject** OutScriptStruct);
CPAKPARSERDLL_API bool value_get_tag_num(const CPakValue* Value, size_t* OutCount); // Gameplay tag containers
CPAKPARSERDLL_API const char* value_get_tag(const CPakValue* Value, size_t Index, size_t* OutLength);

// Arrays and sets expose their elements as one block of pointers. Null when the value is neither or it is empty.
CPAKPARSERDLL_API const CPakValue* const* value_get_elements(const CPakValue* Value, size_t* OutCount);
CPAKPARSERDLL_API const CPakMapEntry* value_get_map_entries(const CPakValue* Value, size_t* OutCount);
CPAKPARSERDLL_API const CPakValue* value_get_optional(const CPakValue* Value); // Null when it is not set

// Copies a whole array or set in one call. Count must match value_get_elements. NumberType is a numeric type or CPAK_BOOL.
CPAKPARSERDLL_API bool value_copy_numbers(const CPakValue* Value, uint8_t NumberType, void* Out, size_t Count);
CPAKPARSERDLL_API bool value_copy_structs(const CPakValue* Value, size_t StructSize, void* Out, size_t Count); // Plain data only

#ifdef __cplusplus
}  // extern "C"
#endif

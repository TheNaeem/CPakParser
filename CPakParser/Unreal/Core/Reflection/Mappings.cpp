module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
module CPakParser.Core;

import CPakParser.Map;
import CPakParser.Reflection.PropertyTypes;
import CPakParser.Compression.Oodle;
// Usmap compression is external to Unreal Engine.
import CPakParser.Compression.ZStandard;
import CPakParser.Serialization.MemoryReader;
import CPakParser.Serialization.FileReader;
import CPakParser.Logging;

#define USMAP_FILE_MAGIC 0x30C4

static std::string InvalidName{};

// reading process based off of https://github.com/FabianFG/CUE4Parse/blob/master/CUE4Parse/MappingsProvider/Usmap/UsmapParser.cs
// if you want to dump your own mappings: https://github.com/OutTheShade/UnrealMappingsDumper

static __forceinline std::string& ReadName(FArchive& Ar, std::vector<std::string>& Names)
{
	int32_t NameIdx;
	Ar << NameIdx;

	if (NameIdx == -1)
		return InvalidName;

	return Names[NameIdx];
}

static uint16_t ReadUsmapCount(FArchive& Ar, bool bWideCount)
{
	if (bWideCount)
	{
		uint16_t Count = 0;
		Ar << Count;
		return Count;
	}

	uint8_t Count = 0;
	Ar << Count;
	return Count;
}

template <typename T>
static TObjectPtr<T> GetOrCreateObject(std::string& ClassName, TMap<std::string, UObjectPtr>& ObjectArray)
{
	if (ObjectArray.contains(ClassName))
	{
		return ObjectArray[ClassName].As<T>();
	}

	TObjectPtr<T> Ret = std::make_shared<T>();
	Ret->SetName(ClassName);

	ObjectArray.insert_or_assign(ClassName, Ret);
	return Ret;
}

enum class EUsmapVersion : uint8_t
{
	/* Initial format. */
	Initial,

	/* Adds package versioning to aid with compatibility */
	PackageVersioning,

	/* Adds support for 16-bit wide name-lengths (ushort/uint16) */
	LongFName,

	/* Adds support for enums with more than 255 values */
	LargeEnums,

	/* Adds support for explicit enum values */
	ExplicitEnumValues,

	/* Adds support for engine versioning information */
	EngineVersioning,

	LatestPlusOne,
	Latest = LatestPlusOne - 1
};

enum class EUsmapCompressionMethod : uint8_t
{
	None,
	Oodle,
	Brotli,
	ZStandard,

	Unknown = 0xFF
};

class FPropertyFactory
{
	TMap<std::string, UObjectPtr>& ObjectArray;
	TMap<std::string, TSharedPtr<FReflectedEnum>> Enums;
	std::vector<std::string>& Names;

	FProperty* SerializePropertyInternal(FArchive& Ar)
	{
		EPropertyType Type;
		Ar.Serialize(&Type, sizeof(Type));

		FProperty* Ret = nullptr;

		switch (Type)
		{
		case EPropertyType::EnumProperty:
		{
			auto Prop = new FEnumProperty;
			Prop->UnderlyingProp = SerializePropertyInternal(Ar);
			Prop->Enum = Enums[ReadName(Ar, Names)];
			Ret = Prop;
			break;
		}
		case EPropertyType::StructProperty:
		{
			auto Prop = new FStructProperty;
			// The object array owns every mapped type. A struct can contain itself, so owning it here would leak it. No Unreal equivalent.
			Prop->Struct = UStructPtr::Unowned(GetOrCreateObject<UClass>(ReadName(Ar, Names), ObjectArray).Get());
			Ret = Prop;
			break;
		}
		case EPropertyType::ArrayProperty:
		{
			auto Prop = new FArrayProperty;
			Prop->ElementType = SerializePropertyInternal(Ar);
			Ret = Prop;
			break;
		}
		case EPropertyType::OptionalProperty:
		{
			Ret = new FOptionalProperty(SerializePropertyInternal(Ar));
			break;
		}
		case EPropertyType::SetProperty:
		{
			auto Prop = new FSetProperty;
			Prop->ElementType = SerializePropertyInternal(Ar);
			Ret = Prop;
			break;
		}
		case EPropertyType::MapProperty:
		{
			auto Prop = new FMapProperty;
			Prop->KeyType = SerializePropertyInternal(Ar);
			Prop->ValueType = SerializePropertyInternal(Ar);
			Ret = Prop;
			break;
		}
		case EPropertyType::ByteProperty: Ret = new FByteProperty; break;
		case EPropertyType::Int8Property: Ret = new FInt8Property; break;
		case EPropertyType::Int16Property: Ret = new FInt16Property; break;
		case EPropertyType::IntProperty: Ret = new FIntProperty; break;
		case EPropertyType::Int64Property: Ret = new FInt64Property; break;
		case EPropertyType::UInt16Property: Ret = new FUInt16Property; break;
		case EPropertyType::UInt32Property: Ret = new FUInt32Property; break;
		case EPropertyType::UInt64Property: Ret = new FUInt64Property; break;
		case EPropertyType::DoubleProperty: Ret = new FDoubleProperty; break;
		case EPropertyType::FloatProperty: Ret = new FFloatProperty; break;
		case EPropertyType::NameProperty: Ret = new FNameProperty; break;
		case EPropertyType::WeakObjectProperty:
		case EPropertyType::LazyObjectProperty:
		case EPropertyType::ObjectProperty: Ret = new FObjectProperty; break;
		case EPropertyType::TextProperty: Ret = new FTextProperty; break;
		case EPropertyType::BoolProperty: Ret = new FBoolProperty; break;
		case EPropertyType::SoftObjectProperty: Ret = new FSoftObjectProperty; break;
		case EPropertyType::StrProperty: Ret = new FStrProperty; break;
		case EPropertyType::DelegateProperty: Ret = new FDelegateProperty; break;
		case EPropertyType::MulticastDelegateProperty: Ret = new FMulticastDelegateProperty; break;
		default: Ret = new FProperty; break;
		};

		Ret->Type = Type;

		return Ret;
	}

public:

	FPropertyFactory(std::vector<std::string>& InNames, TMap<std::string, UObjectPtr>& InObjectArray)
		: Names(InNames), ObjectArray(InObjectArray)
	{
	}

	void SerializeEnums(FArchive& Ar, EUsmapVersion Ver)
	{
		uint32_t EnumsCount;
		Ar << EnumsCount;

		Enums.reserve(EnumsCount);
		const bool bLargeEnums = Ver >= EUsmapVersion::LargeEnums;
		const bool bExplicitEnumValues = Ver >= EUsmapVersion::ExplicitEnumValues;

		for (size_t i = 0; i < EnumsCount; i++)
		{
			auto& EnumName = ReadName(Ar, Names);

			const uint16_t EnumNamesCount = ReadUsmapCount(Ar, bLargeEnums);

			auto Enum = std::make_shared<FReflectedEnum>();
			Enum->EnumName = EnumName;

			auto& EnumNames = Enum->Enum;
			EnumNames.resize(EnumNamesCount);

			if (bExplicitEnumValues)
			{
				Enum->ExplicitValueIndices.reserve(EnumNamesCount);
				for (uint16_t j = 0; j < EnumNamesCount; j++)
				{
					int64_t Value = 0;
					Ar << Value;
					EnumNames[j] = ReadName(Ar, Names);
					Enum->ExplicitValueIndices.insert_or_assign(Value, j);
				}
			}
			else
			{
				for (auto& Name : EnumNames)
					Name = ReadName(Ar, Names);
			}

			Enums.insert_or_assign(EnumName, Enum);
		}
	}

	FProperty* SerializeProperty(FArchive& Ar)
	{
		uint16_t Index;
		uint8_t ArrayDim;
		Ar << Index << ArrayDim;

		std::string& Name = ReadName(Ar, Names);

		auto Ret = SerializePropertyInternal(Ar);

		Ret->Name = Name;
		Ret->Index = Index;
		Ret->ArrayDim = ArrayDim;

		return Ret;
	}
};

bool Mappings::RegisterTypesFromUsmap(std::string Path, TMap<std::string, UObjectPtr>& ObjectArray) // TODO: try to save memory
{
	FFileReader FileAr(Path.c_str());

	if (!FileAr.IsValid())
	{
		LogError("Could not open handle to usmap file or it does not exist. Returning.");
		return false;
	}

	uint16_t Magic;
	FileAr << Magic;

	if (Magic != USMAP_FILE_MAGIC)
	{
		LogError("Invalid usmap file magic. Returning.");
		return false;
	}

	EUsmapVersion Ver;
	FileAr.Serialize(&Ver, sizeof(Ver));

	if (Ver < EUsmapVersion::Initial || Ver > EUsmapVersion::Latest)
	{
		LogError("Invalid usmap file version. Returning.");
		return false;
	}

	if (Ver >= EUsmapVersion::PackageVersioning)
	{
		uint32_t HasVersioning = 0;
		FileAr << HasVersioning;
		if (HasVersioning)
		{
			// TODO: Retain and use the versioning metadata.
			if (Ver >= EUsmapVersion::EngineVersioning)
			{
				// Major, minor, patch, and changelist precede the branch FString.
				FileAr.SeekCur(3 * sizeof(uint16_t) + sizeof(uint32_t));
				int32_t BranchLength = 0;
				FileAr << BranchLength;
				const int64_t BranchSize = BranchLength < 0 ? -static_cast<int64_t>(BranchLength) * 2 : BranchLength;
				FileAr.SeekCur(BranchSize);
			}

			FileAr.SeekCur(2 * sizeof(int32_t)); // UE4 and UE5 package versions
			int32_t CustomVersionCount = 0;
			FileAr << CustomVersionCount;
			if (CustomVersionCount < 0)
			{
				LogError("Invalid usmap custom version count. Returning.");
				return false;
			}

			constexpr int64_t CustomVersionSize = 16 + sizeof(int32_t); // GUID and version
			FileAr.SeekCur(CustomVersionCount * CustomVersionSize + sizeof(uint32_t)); // Custom versions and NetCL
		}
	}

	EUsmapCompressionMethod CompressionMethod;
	FileAr.Serialize(&CompressionMethod, sizeof(EUsmapCompressionMethod));

	uint32_t CompressedSize, DecompressedSize;
	FileAr << CompressedSize << DecompressedSize;
	if (!FileAr.IsValid())
	{
		LogError("Could not read the usmap header. Returning.");
		return false;
	}

	auto UsmapBuf = std::make_unique<uint8_t[]>(DecompressedSize);

	switch (CompressionMethod)
	{
	case EUsmapCompressionMethod::None:
	{
		if (CompressedSize != DecompressedSize)
		{
			LogError("Usmap compression method is uncompressed but the compressed and decompressed size are different. Returning.");
			return false;
		}

		FileAr.Serialize(UsmapBuf.get(), DecompressedSize);
		break;
	}
	// No Unreal equivalent. See CUE4Parse/MappingsProvider/Usmap/UsmapParser.cs.
	case EUsmapCompressionMethod::Oodle:
	case EUsmapCompressionMethod::ZStandard:
	{
		auto CompressedBuf = std::make_unique<uint8_t[]>(CompressedSize);
		FileAr.Serialize(CompressedBuf.get(), CompressedSize);
		if (!FileAr.IsValid())
		{
			LogError("Could not read the compressed usmap data. Returning.");
			return false;
		}

		const bool bDecompressed = CompressionMethod == EUsmapCompressionMethod::Oodle
			? Oodle::Decompress(CompressedBuf.get(), CompressedSize, UsmapBuf.get(), DecompressedSize)
			: ZStandard::Decompress(CompressedBuf.get(), CompressedSize, UsmapBuf.get(), DecompressedSize);
		if (!bDecompressed)
		{
			LogError("Could not decompress the usmap data. Returning.");
			return false;
		}
		break;
	}
	// TODO: Brotli
	default:
	{
		LogError("Invalid usmap compression method.");
		return false;
	}
	}

	auto Ar = FMemoryReader(UsmapBuf.get(), DecompressedSize);

	uint32_t NamesCount;
	Ar << NamesCount;

	std::vector<std::string> Names(NamesCount);
	const bool bLongFName = Ver >= EUsmapVersion::LongFName;

	for (size_t i = 0; i < NamesCount; i++)
	{
		auto& Str = Names[i];

		const uint16_t Len = ReadUsmapCount(Ar, bLongFName);

		Str.resize(Len);
		Ar.Serialize(&Str[0], Len);
	}

	FPropertyFactory Factory(Names, ObjectArray);

	Factory.SerializeEnums(Ar, Ver);

	uint32_t StructCount;
	Ar << StructCount;

	for (size_t i = 0; i < StructCount; i++)
	{
		auto& ClassName = ReadName(Ar, Names);

		auto Struct = GetOrCreateObject<UClass>(ClassName, ObjectArray);

		auto& SuperName = ReadName(Ar, Names);

		if (!SuperName.empty())
		{
			if (ObjectArray.contains(SuperName))
			{
				Struct->SetSuper(ObjectArray[SuperName].As<UStruct>());
			}
			else
			{
				UClassPtr Super = std::make_shared<UClass>();
				ObjectArray.insert_or_assign(SuperName, Super);

				Struct->SetSuper(Super);
			}
		}

		uint16_t PropCount, SerializablePropCount;
		Ar << PropCount << SerializablePropCount;

		if (SerializablePropCount)
		{
			auto& Link = Struct->PropertyLink;
			FProperty* Previous = nullptr;

			Link = Previous = Factory.SerializeProperty(Ar);

			for (size_t i = 1; i < SerializablePropCount; i++)
			{
				auto Prop = Factory.SerializeProperty(Ar);

				Previous->Next = Prop;
				Previous = Prop;
			}
		}
	}

	return true;
}

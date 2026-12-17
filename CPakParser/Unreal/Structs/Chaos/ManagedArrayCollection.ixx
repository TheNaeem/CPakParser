export module CPakParser.Chaos.ManagedArrayCollection;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Versioning.Custom.UE5MainStreamObjectVersion;
import CPakParser.Math.Transform;
// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArrayType.h: quaternion arrays.
import CPakParser.Math.Quat;
import CPakParser.Math.FBox;
import CPakParser.Math.VectorComponents;
import CPakParser.Math.Color;
import CPakParser.Paths.SoftObjectPath;
import CPakParser.Package.Index;
import <any>;
import <vector>;

// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArray.h: TManagedArray::Serialize.
template <typename T>
struct TManagedArray
{
	std::vector<T> Data;

	friend FArchive& operator<<(FArchive& Ar, TManagedArray& Value)
	{
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.Data;
		return Ar;
	}
};

struct FManagedString
{
	std::string Value;

	friend FArchive& operator<<(FArchive& Ar, FManagedString& String)
	{
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(String.Value))
			throw std::runtime_error("Invalid serialized string");
		return Ar;
	}
};

struct FManagedChaosPointer
{
	friend FArchive& operator<<(FArchive& Ar, FManagedChaosPointer&)
	{
		bool bExists = false;
		Ar << bExists;
		if (bExists)
			throw std::runtime_error("Managed array contains a serialized Chaos object");
		return Ar;
	}
};

struct FManagedMatrix33
{
	double M[9]{};

	friend FArchive& operator<<(FArchive& Ar, FManagedMatrix33& Value)
	{
		for (auto& Component : Value.M)
			Ar << Component;
		return Ar;
	}
};

// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArrayCollection.h: EArrayType wire values.
enum class EManagedArrayType : int32_t
{
	None = 0,
	Vector = 1,
	IntVector = 2,
	Vector2D = 3,
	LinearColor = 4,
	Int32 = 5,
	Bool = 6,
	Transform = 7,
	String = 8,
	Float = 9,
	Quat = 10,
	BoneNode = 11,
	MeshSection = 12,
	Box = 13,
	IntArray = 14,
	Guid = 15,
	UInt8 = 16,
	VectorArrayPointer = 17,
	VectorArrayUniquePointer = 18,
	ImplicitObjectPointer = 19,
	ImplicitObjectUniquePointer = 20,
	ImplicitObjectSerializablePtr = 21,
	BVHParticlesPointer = 22,
	BVHParticlesUniquePointer = 23,
	PBDRigidParticleHandlePtr = 24,
	PBDGeometryCollectionParticleHandlePtr = 25,
	GeometryParticleUniquePtr = 26,
	ImplicitObjectThreadSafeSharedPointer = 27,
	ImplicitObjectSharedPointer = 28,
	PBDRigidClusteredParticleHandlePtr = 29,
	ConvexUniquePtr = 30,
	Vector2DArray = 31,
	Double = 32,
	IntVector4 = 33,
	Vector3d = 34,
	IntVector2 = 35,
	IntVector2Array = 36,
	Int32Array = 37,
	FloatArray = 38,
	Vector4f = 39,
	VectorArray = 40,
	PBDRigidParticleUniquePtr = 41,
	ImplicitObjectRefCountedPtr = 42,
	ConvexRefCountedPtr = 43,
	Transform3f = 44,
	IntVector3Array = 45,
	Vector4fArray = 46,
	Matrix33d = 47,
	Matrix33dArray = 48,
	Vector3fNestedArray = 49,
	UintVector2 = 50,
	UObjectArray = 51,
	LinearCurve = 52,
	Name = 53,
	SoftObjectPath = 54,
};

// Runtime/Experimental/GeometryCollectionEngine/Public/GeometryCollection/GeometryCollectionObject.h: legacy geometry collection nodes.
struct FManagedBoneNode
{
	int32_t Level = 0;
	int32_t Parent = 0;
	std::vector<int32_t> Children;
	uint32_t StatusFlags = 0;

	friend FArchive& operator<<(FArchive& Ar, FManagedBoneNode& Value)
	{
		Ar << Value.Level << Value.Parent;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.Children;
		return Ar << Value.StatusFlags;
	}
};

// Runtime/Experimental/Chaos/Public/GeometryCollection/GeometryCollection.h: FGeometryCollectionSection.
struct FManagedMeshSection
{
	int32_t MaterialId = 0;
	int32_t FirstIndex = 0;
	int32_t NumTriangles = 0;
	int32_t MinVertexIndex = 0;
	int32_t MaxVertexIndex = 0;

	friend FArchive& operator<<(FArchive& Ar, FManagedMeshSection& Value)
	{
		return Ar << Value.MaterialId << Value.FirstIndex << Value.NumTriangles << Value.MinVertexIndex << Value.MaxVertexIndex;
	}
};

// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArrayCollection.h: FGroupInfo and FValueType.
export struct FManagedArrayGroup
{
	int32_t Size = 0;

	friend FArchive& operator<<(FArchive& Ar, FManagedArrayGroup& Value)
	{
		int32_t Version = 0;
		Ar << Version;
		if (Version < 0 || Version > 4)
			throw std::runtime_error("Unsupported managed array group version");
		return Ar << Value.Size;
	}
};

export struct FManagedArrayAttribute
{
	int32_t Type = 0;
	FName GroupIndexDependency;
	bool bPersistent = false;
	std::any Data;

	template <typename T>
	void ReadArray(FArchive& Ar, bool bBulk = false)
	{
		std::vector<T> Values;
		if (bBulk && FNativeStructVersion::DestructionObjectVersion(Ar) >= FNativeStructVersion::BulkSerializeArrays)
		{
			// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArray.h: bulk element size and count.
			int32_t ElementSize = 0, Count = 0;
			Ar << ElementSize << Count;
			if (!Ar.CanRead(int64_t(Count) * int64_t(sizeof(T))) || (Count && ElementSize != sizeof(T)))
				throw std::runtime_error("Invalid managed array element size");
			// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
			Ar.BulkSerializeArray(Values, Count);
		}
		else
		{
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Values;
		}
		Data = std::move(Values);
	}

	friend FArchive& operator<<(FArchive& Ar, FManagedArrayAttribute& Value)
	{
		int32_t Version = 0;
		Ar << Version << Value.Type;
		if (Version < 0 || Version > 4)
			throw std::runtime_error("Unsupported managed array attribute version");
		if (Version < 4)
			// Runtime/Core/Public/Serialization/Archive.h: FArchive::Seek.
			Ar.SeekCur(sizeof(int32_t));
		if (Version >= 2)
			Ar << Value.GroupIndexDependency << Value.bPersistent;

		const auto MainVersion = Ar.CustomVer(FUE5MainStreamObjectVersion::GUID);
		const bool bAlwaysSerialize = MainVersion >= 0
			? MainVersion >= FUE5MainStreamObjectVersion::ManagedArrayCollectionAlwaysSerializeValue
			: Ar.UEVer().ToValue() >= 1006; // UE5.1.
		if (!Value.bPersistent && !bAlwaysSerialize)
			return Ar;

		int32_t ArrayVersion = 0;
		Ar << ArrayVersion;
		if (ArrayVersion < 0 || ArrayVersion > 1)
			throw std::runtime_error("Unsupported managed array data version");

		// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArrayCollection.h: EArrayType.
		switch (static_cast<EManagedArrayType>(Value.Type))
		{
		// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArray.h: empty element type only reads the count.
		case EManagedArrayType::None:
			Ar.SeekCur(sizeof(int32_t));
			break;
		case EManagedArrayType::Vector: Value.ReadArray<TVector3<float>>(Ar, true); break;
		case EManagedArrayType::IntVector: Value.ReadArray<TVector3<int32_t>>(Ar, true); break;
		case EManagedArrayType::Vector2D: Value.ReadArray<TVector2<float>>(Ar, true); break;
		case EManagedArrayType::LinearColor: Value.ReadArray<FLinearColor>(Ar); break;
		case EManagedArrayType::Int32: Value.ReadArray<int32_t>(Ar, true); break;
		case EManagedArrayType::Bool: Value.ReadArray<uint8_t>(Ar, true); break;
		case EManagedArrayType::Transform: Value.ReadArray<FTransform>(Ar); break;
		case EManagedArrayType::String: Value.ReadArray<FManagedString>(Ar); break;
		case EManagedArrayType::Float: Value.ReadArray<float>(Ar, true); break;
		case EManagedArrayType::Quat: Value.ReadArray<FQuat>(Ar); break;
		case EManagedArrayType::BoneNode: Value.ReadArray<FManagedBoneNode>(Ar); break;
		case EManagedArrayType::MeshSection: Value.ReadArray<FManagedMeshSection>(Ar); break;
		case EManagedArrayType::Box: Value.ReadArray<FBox>(Ar); break;
		case EManagedArrayType::IntArray:
		case EManagedArrayType::Int32Array: Value.ReadArray<TManagedArray<int32_t>>(Ar); break;
		case EManagedArrayType::Guid: Value.ReadArray<FGuid>(Ar, true); break;
		case EManagedArrayType::UInt8: Value.ReadArray<uint8_t>(Ar, true); break;
		case EManagedArrayType::ImplicitObjectPointer:
		case EManagedArrayType::ImplicitObjectUniquePointer:
		case EManagedArrayType::ImplicitObjectSerializablePtr:
		case EManagedArrayType::BVHParticlesPointer:
		case EManagedArrayType::BVHParticlesUniquePointer:
		case EManagedArrayType::ImplicitObjectThreadSafeSharedPointer:
		case EManagedArrayType::ImplicitObjectSharedPointer:
		case EManagedArrayType::ConvexUniquePtr:
		case EManagedArrayType::ImplicitObjectRefCountedPtr:
		case EManagedArrayType::ConvexRefCountedPtr:
			Value.ReadArray<FManagedChaosPointer>(Ar); break;
		case EManagedArrayType::Vector2DArray: Value.ReadArray<TManagedArray<TVector2<float>>>(Ar); break;
		case EManagedArrayType::Double: Value.ReadArray<double>(Ar, true); break;
		case EManagedArrayType::IntVector4: Value.ReadArray<TVector4<int32_t>>(Ar, true); break;
		case EManagedArrayType::Vector3d: Value.ReadArray<TVector3<double>>(Ar); break;
		case EManagedArrayType::IntVector2: Value.ReadArray<TVector2<int32_t>>(Ar, true); break;
		case EManagedArrayType::IntVector2Array: Value.ReadArray<TManagedArray<TVector2<int32_t>>>(Ar); break;
		case EManagedArrayType::FloatArray: Value.ReadArray<TManagedArray<float>>(Ar); break;
		case EManagedArrayType::Vector4f: Value.ReadArray<TVector4<float>>(Ar); break;
		case EManagedArrayType::VectorArray: Value.ReadArray<TManagedArray<TVector3<float>>>(Ar); break;
		case EManagedArrayType::Transform3f: Value.ReadArray<FTransform3f>(Ar); break;
		case EManagedArrayType::IntVector3Array: Value.ReadArray<TVector3<int32_t>>(Ar); break;
		case EManagedArrayType::Vector4fArray: Value.ReadArray<TManagedArray<TVector4<float>>>(Ar); break;
		case EManagedArrayType::Matrix33d: Value.ReadArray<FManagedMatrix33>(Ar); break;
		case EManagedArrayType::Matrix33dArray: Value.ReadArray<TManagedArray<FManagedMatrix33>>(Ar); break;
		case EManagedArrayType::Vector3fNestedArray: Value.ReadArray<TManagedArray<TManagedArray<TVector3<float>>>>(Ar); break;
		case EManagedArrayType::UintVector2: Value.ReadArray<TVector2<uint32_t>>(Ar, true); break;
		case EManagedArrayType::UObjectArray: Value.ReadArray<FPackageIndex>(Ar); break;
		case EManagedArrayType::Name: Value.ReadArray<FName>(Ar); break;
		case EManagedArrayType::SoftObjectPath: Value.ReadArray<FSoftObjectPath>(Ar); break;
		default: throw std::runtime_error("Unsupported managed array attribute type: " + std::to_string(Value.Type));
		}
		return Ar;
	}
};

// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArrayCollection.h: FManagedArrayCollection::Serialize.
export struct FManagedArrayCollection
{
	struct FAttribute
	{
		FName Name;
		FName Group;
		FManagedArrayAttribute Value;

		friend FArchive& operator<<(FArchive& Ar, FAttribute& Attribute)
		{
			return Ar << Attribute.Name << Attribute.Group << Attribute.Value;
		}
	};

	int32_t Version = 0;
	std::vector<std::pair<FName, FManagedArrayGroup>> Groups;
	std::vector<FAttribute> Attributes;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::FortniteMainBranchObjectVersion(Ar)
			>= FNativeStructVersion::AddManagedArrayCollectionPropertySerialization;
	}

	friend FArchive& operator<<(FArchive& Ar, FManagedArrayCollection& Value)
	{
		Ar << Value.Version;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.Groups;
		Ar << Value.Attributes;
		return Ar;
	}
};
// Plugins/Runtime/HairStrands/Source/HairStrandsCore/Public/GroomAsset.h: FGroomDataflowSettings.
export struct FGroomDataflowSettings
{
	UObjectPtr Properties;
	FManagedArrayCollection RestCollection;

	friend FArchive& operator<<(FArchive& Ar, FGroomDataflowSettings& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "GroomDataflowSettings");
		return Ar << Value.RestCollection;
	}
};

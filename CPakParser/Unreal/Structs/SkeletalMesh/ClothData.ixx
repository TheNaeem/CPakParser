export module CPakParser.SkeletalMesh.Cloth;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Math.VectorComponents;
import <array>;
import <vector>;
import <utility>;

// Runtime/Engine/Public/Rendering/SkeletalMeshLODModel.h: FMeshToMeshVertData.
export struct FMeshToMeshVertData
{
	TVector4<float> Position;
	TVector4<float> Normal;
	TVector4<float> Tangent;
	std::array<int16_t, 4> SourceMeshVertIndices{};
	float Weight = 0;
	uint32_t Padding = 0;

	friend FArchive& operator<<(FArchive& Ar, FMeshToMeshVertData& Value)
	{
		Ar << Value.Position << Value.Normal << Value.Tangent;
		for (auto& Index : Value.SourceMeshVertIndices)
			Ar << Index;
		if (FNativeStructVersion::ReleaseObjectVersion(Ar) >= FNativeStructVersion::WeightFMeshToMeshVertData)
			Ar << Value.Weight;
		else
			// Runtime/Core/Public/Serialization/Archive.h: FArchive::Seek.
			Ar.SeekCur(sizeof(uint32_t));
		return Ar << Value.Padding;
	}
};

// Runtime/ClothingSystemRuntimeCommon/Public/ClothLODData.h: FClothLODDataCommon and FClothLODData.
export template <bool bCommon>
struct TClothLODData
{
	UObjectPtr Properties;
	std::vector<FMeshToMeshVertData> TransitionUpSkinData;
	std::vector<FMeshToMeshVertData> TransitionDownSkinData;

	friend FArchive& operator<<(FArchive& Ar, TClothLODData& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, bCommon ? "ClothLODDataCommon" : "ClothLODData");
		Ar << Value.TransitionUpSkinData;
		Ar << Value.TransitionDownSkinData;
		return Ar;
	}
};
// Runtime/ClothingSystemRuntimeCommon/Public/ClothTetherData.h: FClothTetherData.
export struct FClothTetherData
{
	UObjectPtr Properties;
	struct FTether { int32_t Start; int32_t End; float Length; };
	std::vector<std::vector<FTether>> Tethers;

	friend FArchive& operator<<(FArchive& Ar, FClothTetherData& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "ClothTetherData");
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(sizeof(int32_t))))
			throw std::runtime_error("Invalid native array count");
		Value.Tethers.resize(Count);
		for (auto& Batch : Value.Tethers)
			// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
			Ar.BulkSerializeArray(Batch);
		return Ar;
	}
};
// Plugins/ChaosClothAsset/Source/ChaosClothAssetEngine/Public/ChaosClothAsset/ClothSimulationModel.h: FChaosClothSimulationLodModel.
export struct FChaosClothSimulationLodModel
{
	UObjectPtr Properties;
	bool bCooked = false;
	std::vector<std::pair<FName, std::vector<float>>> WeightMaps;
	std::vector<FMeshToMeshVertData> LODTransitionUpData;
	std::vector<FMeshToMeshVertData> LODTransitionDownData;
	std::vector<std::pair<FName, std::vector<int32_t>>> VertexSets;
	std::vector<std::pair<FName, std::vector<int32_t>>> FaceIntMaps;
	std::vector<std::pair<FName, std::vector<int32_t>>> FaceSets;

	friend FArchive& operator<<(FArchive& Ar, FChaosClothSimulationLodModel& Value)
	{
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "ChaosClothSimulationLodModel");
		Ar << Value.bCooked;
		// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
		Ar << Value.WeightMaps;
		Ar << Value.LODTransitionUpData;
		Ar << Value.LODTransitionDownData;
		Ar << Value.VertexSets;
		Ar << Value.FaceIntMaps;
		Ar << Value.FaceSets;
		return Ar;
	}
};

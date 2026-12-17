export module CPakParser.SkeletalMesh.Sampling;

import CPakParser.Core;
import CPakParser.Versions.NativeStructs;
import <vector>;

// Runtime/Engine/Public/Rendering/WeightedRandomSampler.h: FWeightedRandomSampler.
export struct FWeightedRandomSampler
{
	std::vector<float> Prob;
	std::vector<int32_t> Alias;
	float TotalWeight = 0;

	friend FArchive& operator<<(FArchive& Ar, FWeightedRandomSampler& Value)
	{
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Prob);
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Alias);
		return Ar << Value.TotalWeight;
	}
};
// Runtime/Engine/Classes/Engine/SkeletalMeshSampling.h: FSkeletalMeshSamplingLODBuiltData.
export struct FSkeletalMeshSamplingLODBuiltData
{
	FWeightedRandomSampler AreaWeightedTriangleSampler;

	friend FArchive& operator<<(FArchive& Ar, FSkeletalMeshSamplingLODBuiltData& Value)
	{
		return Ar << Value.AreaWeightedTriangleSampler;
	}
};
// Runtime/Engine/Classes/Engine/SkeletalMeshSampling.h: FSkeletalMeshSamplingRegionBuiltData.
export struct FSkeletalMeshSamplingRegionBuiltData
{
	std::vector<int32_t> TriangleIndices;
	std::vector<int32_t> BoneIndices;
	FWeightedRandomSampler AreaWeightedSampler;
	std::vector<int32_t> Vertices;

	friend FArchive& operator<<(FArchive& Ar, FSkeletalMeshSamplingRegionBuiltData& Value)
	{
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.TriangleIndices);
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.BoneIndices);
		Ar << Value.AreaWeightedSampler;
		if (FNativeStructVersion::NiagaraObjectVersion(Ar) >= FNativeStructVersion::SkeletalMeshVertexSampling)
			// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
			Ar.BulkSerializeArray(Value.Vertices);
		return Ar;
	}
};

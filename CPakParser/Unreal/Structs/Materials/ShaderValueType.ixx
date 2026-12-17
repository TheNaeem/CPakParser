export module CPakParser.Materials.ShaderValueType;

import CPakParser.Core;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import <vector>;

// Runtime/RenderCore/Public/Shader/ShaderTypes.h: FShaderValueTypeHandle::Serialize.
export struct FShaderValueTypeHandle
{
	struct FMember;
	uint8_t Type = 0;
	bool bIsDynamicArray = false;
	FName Name;
	std::vector<FMember> Members;
	uint8_t DimensionType = 0;
	uint8_t VectorElemCount = 0;
	uint8_t MatrixRowCount = 0;
	uint8_t MatrixColumnCount = 0;

	FArchive& Serialize(FArchive& Ar, unsigned Depth);
	friend FArchive& operator<<(FArchive& Ar, FShaderValueTypeHandle& Value)
	{
		return Value.Serialize(Ar, 0);
	}
};

struct FShaderValueTypeHandle::FMember
{
	FName Name;
	FShaderValueTypeHandle Type;
};

inline FArchive& FShaderValueTypeHandle::Serialize(FArchive& Ar, unsigned Depth)
{
	if (Depth >= 64)
		throw std::runtime_error("Shader value type nesting is too deep");
	Ar << Type;
	if (Ar.UEVer().ToValue() >= 1006) // UE5.1
		Ar << bIsDynamicArray;

	if (Type == 4)
	{
		Ar << Name;
		// Runtime/Core/Public/Containers/Array.h: serialized TArray count.
		int32_t Count = 0;
		Ar << Count;
		if (!Ar.CanRead(int64_t(Count) * int64_t(9)))
			throw std::runtime_error("Invalid native array count");
		Members.resize(Count);
		for (auto& Member : Members)
		{
			Ar << Member.Name;
			Member.Type.Serialize(Ar, Depth + 1);
		}
	}
	else
	{
		Ar << DimensionType;
		if (DimensionType == 1)
			Ar << VectorElemCount;
		else if (DimensionType == 2)
			Ar << MatrixRowCount << MatrixColumnCount;
	}
	return Ar;
}

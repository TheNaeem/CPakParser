module;

#include "Dataminer/VersionConstants.h"

export module CPakParser.Materials.Inputs;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Math.Color;
import CPakParser.Math.FVector;
import CPakParser.Paths.SoftObjectPath;
import CPakParser.Package.Index;
// CPakParser reports an invalid legacy material input name. No Unreal equivalent.
import <stdexcept>;
import <vector>;

// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FExpressionInput::Serialize.
export struct FExpressionInput
{
	FPackageIndex Expression;
	int32_t OutputIndex = 0;
	FName InputName;
	int32_t Mask = 0;
	int32_t MaskR = 0;
	int32_t MaskG = 0;
	int32_t MaskB = 0;
	int32_t MaskA = 0;
	FName ExpressionName;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::CoreObjectVersion(Ar) >= FNativeStructVersion::MaterialInputNativeSerialize;
	}

	friend FArchive& operator<<(FArchive& Ar, FExpressionInput& Input)
	{
		if (!Ar.IsFilterEditorOnly() || Ar.UEVer().ToValue() >= UE5_1)
			Ar << Input.Expression;
		Ar << Input.OutputIndex;
		if (FNativeStructVersion::FrameworkObjectVersion(Ar) >= FNativeStructVersion::PinsStoreFName)
			Ar << Input.InputName;
		else
		{
			// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
			std::string Name;
			if (!Ar.ReadString(Name))
				throw std::runtime_error("Invalid legacy material input name");
			Input.InputName = Name;
		}
		Ar << Input.Mask << Input.MaskR << Input.MaskG << Input.MaskB << Input.MaskA;
		if (Ar.IsFilterEditorOnly() && Ar.UEVer().ToValue() < UE5_2)
			Ar << Input.ExpressionName;
		return Ar;
	}
};

// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FMaterialInput::Serialize.
export template <typename T>
struct FMaterialInput : FExpressionInput
{
	bool bUseConstant = false;
	T Constant{};

	friend FArchive& operator<<(FArchive& Ar, FMaterialInput& Input)
	{
		return Ar << static_cast<FExpressionInput&>(Input) << Input.bUseConstant << Input.Constant;
	}
};

// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FColorMaterialInput legacy FColor.
export struct FColorMaterialInput : FMaterialInput<FLinearColor>
{
	friend FArchive& operator<<(FArchive& Ar, FColorMaterialInput& Input)
	{
		if (FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::MaterialInputUsesLinearColor)
			return Ar << static_cast<FMaterialInput<FLinearColor>&>(Input);

		FColor LegacyColor{};
		Ar << static_cast<FExpressionInput&>(Input) << Input.bUseConstant << LegacyColor;
		Input.Constant = FLinearColor(LegacyColor);
		return Ar;
	}
};

// Runtime/Engine/Public/Materials/MaterialInterface.h: FMaterialOverrideNanite::Serialize.
export struct FMaterialOverrideNanite
{
	FSoftObjectPath OverrideMaterialRef;
	bool bEnableOverride = false;
	FPackageIndex OverrideMaterial;
	UObjectPtr Properties;

	friend FArchive& operator<<(FArchive& Ar, FMaterialOverrideNanite& Value)
	{
		if (FNativeStructVersion::FortniteReleaseBranchCustomObjectVersion(Ar) < FNativeStructVersion::NaniteMaterialOverrideUsesEditorOnly)
			return Ar << Value.OverrideMaterialRef << Value.bEnableOverride << Value.OverrideMaterial;

		bool bSerializeAsCookedData = false;
		Ar << bSerializeAsCookedData;
		if (bSerializeAsCookedData)
			Ar << Value.OverrideMaterial;
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.Properties = ReadStructProperties(Ar, "MaterialOverrideNanite");
		return Ar;
	}
};

// Runtime/Engine/Public/Materials/MaterialLayersFunctions.h: FMaterialLayersFunctionsTree.
export struct FMaterialLayersFunctionsTree
{
	struct FNode
	{
		int32_t Parent = -1;
		int32_t NextSibling = -1;
		int32_t ChildrenHead = -1;
		int32_t Spare = -1;
	};
	struct FPayload
	{
		int32_t Layer = -1;
		int32_t Blend = -1;
	};

	std::vector<FNode> Nodes;
	std::vector<FPayload> Payloads;
	int32_t Root = -1;

	friend FArchive& operator<<(FArchive& Ar, FMaterialLayersFunctionsTree& Value)
	{
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Nodes);
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.Payloads);
		return Ar << Value.Root;
	}
};

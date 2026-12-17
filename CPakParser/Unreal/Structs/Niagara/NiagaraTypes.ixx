export module CPakParser.Niagara.Types;

import CPakParser.Core;
// CPakParser uses the package's mappings to read nested properties. No Unreal equivalent.
import CPakParser.Core.GlobalContext;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Core.FName;
import CPakParser.Versions.NativeStructs;
import CPakParser.Package.Index;
import <vector>;
import <utility>;

// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraTypes.h: FNiagaraVariableBase::Serialize.
export struct FNiagaraVariableBase
{
	FName Name;
	UObjectPtr TypeDef;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::NiagaraCustomVersion(Ar) >= FNativeStructVersion::VariablesUseTypeDefRegistry;
	}

	friend FArchive& operator<<(FArchive& Ar, FNiagaraVariableBase& Value)
	{
		Ar << Value.Name;
		// Runtime/CoreUObject/Private/UObject/Class.cpp: UStruct::SerializeBin.
		Value.TypeDef = ReadStructProperties(Ar, "NiagaraTypeDefinition");
		return Ar;
	}
};

// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraTypes.h: FNiagaraVariable and FNiagaraVariableWithOffset.
export struct FNiagaraVariable : FNiagaraVariableBase
{
	std::vector<uint8_t> VarData;

	friend FArchive& operator<<(FArchive& Ar, FNiagaraVariable& Value)
	{
		Ar << static_cast<FNiagaraVariableBase&>(Value);
		// Runtime/Core/Public/Containers/Array.h: contiguous TArray serialization.
		Ar.BulkSerializeArray(Value.VarData);
		return Ar;
	}
};

export struct FNiagaraVariableWithOffset : FNiagaraVariableBase
{
	int32_t Offset = 0;

	friend FArchive& operator<<(FArchive& Ar, FNiagaraVariableWithOffset& Value)
	{
		return Ar << static_cast<FNiagaraVariableBase&>(Value) << Value.Offset;
	}
};
// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraShaderParametersBuilder.h: FNiagaraVariableCommonReference.
export struct FNiagaraVariableCommonReference
{
	FName Name;
	FPackageIndex UnderlyingType;

	friend FArchive& operator<<(FArchive& Ar, FNiagaraVariableCommonReference& Value)
	{
		return Ar << Value.Name << Value.UnderlyingType;
	}
};
// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraShaderParametersBuilder.h: FNiagaraDataInterfaceGeneratedFunction.
export struct FNiagaraDataInterfaceGeneratedFunction
{
	FName DefinitionName;
	std::string InstanceName;
	std::vector<std::pair<FName, FName>> Specifiers;
	std::vector<FNiagaraVariableCommonReference> VariadicInputs;
	std::vector<FNiagaraVariableCommonReference> VariadicOutputs;
	uint16_t MiscUsageBitMask = 0;

	friend FArchive& operator<<(FArchive& Ar, FNiagaraDataInterfaceGeneratedFunction& Value)
	{
		Ar << Value.DefinitionName;
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(Value.InstanceName))
			throw std::runtime_error("Invalid serialized string");
		Ar << Value.Specifiers;
		const auto Version = FNativeStructVersion::NiagaraCustomVersion(Ar);
		if (Version >= FNativeStructVersion::AddVariadicParametersToGPUFunctionInfo)
		{
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Value.VariadicInputs;
			Ar << Value.VariadicOutputs;
		}
		if (Version >= FNativeStructVersion::SerializeUsageBitMaskToGPUFunctionInfo)
			Ar << Value.MiscUsageBitMask;
		return Ar;
	}
};
// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraShaderParametersBuilder.h: FNiagaraDataInterfaceGPUParamInfo.
export struct FNiagaraDataInterfaceGPUParamInfo
{
	std::string DataInterfaceHLSLSymbol;
	std::string DIClassName;
	std::vector<FNiagaraDataInterfaceGeneratedFunction> GeneratedFunctions;

	friend FArchive& operator<<(FArchive& Ar, FNiagaraDataInterfaceGPUParamInfo& Value)
	{
		// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
		if (!Ar.ReadString(Value.DataInterfaceHLSLSymbol))
			throw std::runtime_error("Invalid serialized string");
		if (!Ar.ReadString(Value.DIClassName))
			throw std::runtime_error("Invalid serialized string");
		if (FNativeStructVersion::NiagaraCustomVersion(Ar) >= FNativeStructVersion::AddGeneratedFunctionsToGPUParamInfo)
			// Runtime/Core/Public/Containers/Array.h: TArray archive serialization.
			Ar << Value.GeneratedFunctions;
		return Ar;
	}
};

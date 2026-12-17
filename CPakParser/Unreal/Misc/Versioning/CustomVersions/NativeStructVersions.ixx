module;

#include "Dataminer/VersionConstants.h"

export module CPakParser.Versions.NativeStructs;

import CPakParser.Core;
import CPakParser.Misc.FGuid;

// Runtime/Core/Public/Serialization/Archive.h: use serialized custom versions when present.
// Unversioned packages use the configured engine file version to select the layout.
export namespace FNativeStructVersion
{
	// Runtime/Core/Public/UObject/CoreObjectVersion.h: FCoreObjectVersion.
	inline int32_t CoreObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x375EC13C), int32_t(0x06E448FB), int32_t(0xB50084F0), int32_t(0x262A717E)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_12)
			return 0;
		return 1;
	}

	inline constexpr int32_t MaterialInputNativeSerialize = 1;

	// Runtime/Core/Public/UObject/FrameworkObjectVersion.h: FFrameworkObjectVersion.
	inline int32_t FrameworkObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xCFFC743F), int32_t(0x43B04480), int32_t(0x939114DF), int32_t(0x171D2073)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_17)
			return 0;
		if (Ar.UEVer().ToValue() < UE4_19)
			return 26;
		return 31;
	}

	inline constexpr int32_t PinsStoreFName = 31;
	inline constexpr int32_t EdGraphPinContainerType = 26;

	// Runtime/Core/Public/UObject/EditorObjectVersion.h: FEditorObjectVersion.
	inline int32_t EditorObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xE4B068ED), int32_t(0xF49442E9), int32_t(0xA231DA0B), int32_t(0x2E46BB41)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_15)
			return 0;
		if (Ar.UEVer().ToValue() < UE4_17)
			return 9;
		return 19;
	}

	inline constexpr int32_t AddedFontFaceAssets = 9;
	inline constexpr int32_t MovieSceneMetaDataSerialization = 19;

	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraCommon.h: FNiagaraObjectVersion.
	inline int32_t NiagaraObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xF2AED0AC), int32_t(0x9AFE416F), int32_t(0x8664AA7F), int32_t(0xFA26D6FC)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_21)
			return 0;
		return 1;
	}

	inline constexpr int32_t SkeletalMeshVertexSampling = 1;

	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraCommon.h: FNiagaraCustomVersion.
	inline int32_t NiagaraCustomVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xFCF57AFA), int32_t(0x50764283), int32_t(0xB9A9E658), int32_t(0xFFA02D32)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_25)
			return 0;
		if (Ar.UEVer().ToValue() < UE4_26)
			return 55;
		if (Ar.UEVer().ToValue() < UE5_2)
			return 64;
		if (Ar.UEVer().ToValue() < UE5_6)
			return 77;
		return 91;
	}

	inline constexpr int32_t VariablesUseTypeDefRegistry = 64;
	inline constexpr int32_t AddGeneratedFunctionsToGPUParamInfo = 55;
	inline constexpr int32_t AddVariadicParametersToGPUFunctionInfo = 77;
	inline constexpr int32_t SerializeUsageBitMaskToGPUFunctionInfo = 91;

	// Runtime/Core/Public/UObject/SequencerObjectVersion.h: FSequencerObjectVersion.
	inline int32_t SequencerObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x7B5AE74C), int32_t(0xD2704C10), int32_t(0xA9585798), int32_t(0x0B212A5A)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_19)
			return 0;
		if (Ar.UEVer().ToValue() < UE4_20)
			return 5;
		if (Ar.UEVer().ToValue() < UE4_25)
			return 7;
		return 12;
	}

	inline constexpr int32_t SerializeFloatChannelCompletely = 12;
	inline constexpr int32_t FloatToIntConversion = 7;
	inline constexpr int32_t EvaluationTree = 5;

	// Runtime/Core/Public/UObject/FortniteMainBranchObjectVersion.h: FFortniteMainBranchObjectVersion.
	inline int32_t FortniteMainBranchObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x601D1886), int32_t(0xAC644F84), int32_t(0xAA16D3DE), int32_t(0x0DEAC7D6)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_26)
			return 0;
		if (Ar.UEVer().ToValue() < UE5_0)
			return 33;
		if (Ar.UEVer().ToValue() < UE5_6)
			return 55;
		if (Ar.UEVer().ToValue() < UE5_8)
			return 192;
		return 247;
	}

	inline constexpr int32_t SerializeFloatChannelShowCurve = 53;
	inline constexpr int32_t MaterialInputUsesLinearColor = 171;
	inline constexpr int32_t AddManagedArrayCollectionPropertySerialization = 175;
	inline constexpr int32_t SoftObjectPathUtf8SubPaths = 192;
	inline constexpr int32_t SplineComponentReparameterizeOnLoad = 247;
	inline constexpr int32_t FortniteAddedSubSequenceEntryWarpCounter = 55;
	inline constexpr int32_t FortniteFFieldPathOwnerSerialization = 33;

	// Runtime/Core/Public/UObject/FortniteReleaseBranchCustomObjectVersion.h: FFortniteReleaseBranchCustomObjectVersion.
	inline int32_t FortniteReleaseBranchCustomObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xE7086368), int32_t(0x6B234C58), int32_t(0x84391B70), int32_t(0x16265E91)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_3)
			return 0;
		if (Ar.UEVer().ToValue() < UE5_4)
			return 11;
		return 13;
	}

	inline constexpr int32_t NaniteMaterialOverrideUsesEditorOnly = 11;
	inline constexpr int32_t PCGPointStructuredSerializer = 13;

	// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FPropertyBagCustomVersion.
	inline int32_t PropertyBagCustomVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x134A157E), int32_t(0xD5E249A3), int32_t(0x8D4E843C), int32_t(0x98FE9E31)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_1)
			return 0;
		if (Ar.UEVer().ToValue() < UE5_4)
			return 1;
		if (Ar.UEVer().ToValue() < UE5_8)
			return 3;
		return 5;
	}

	inline constexpr int32_t ContainerTypes = 1;
	inline constexpr int32_t MetaClass = 3;
	inline constexpr int32_t PropertyFlags = 4;
	inline constexpr int32_t KeyTypes = 5;

	// Runtime/CoreUObject/Private/StructUtils/OverridablePropertyBag.cpp: FOverridablePropertyBagCustomVersion.
	inline int32_t OverridablePropertyBagCustomVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x5426C227), int32_t(0x4B3145B2), int32_t(0x9B9BED1F), int32_t(0x327FB126)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_7)
			return 0;
		return 1;
	}

	inline constexpr int32_t FixSerializer = 1;

	// Plugins/Runtime/WorldConditions/Source/WorldConditions/Private/WorldConditionTypes.cpp: FWorldConditionCustomVersion.
	inline int32_t WorldConditionCustomVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x2C28AC22), int32_t(0x15CF46FE), int32_t(0xBD19F011), int32_t(0x652A3C05)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_1)
			return 0;
		return 1;
	}

	inline constexpr int32_t StructSharedDefinition = 1;

	// Plugins/Runtime/StateTree/Source/StateTreeModule/Private/StateTreeInstanceData.cpp: FStateTreeInstanceStorageCustomVersion.
	inline int32_t StateTreeInstanceStorageCustomVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x60C4F0DE), int32_t(0x8B264C34), int32_t(0xAA937201), int32_t(0x5DFF09CC)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_4)
			return 0;
		return 1;
	}

	inline constexpr int32_t AddedCustomSerialization = 1;

	// Plugins/Animation/ControlRig/Source/ControlRig/Public/ControlRigObjectVersion.h: FControlRigObjectVersion.
	inline int32_t ControlRigObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xA7820CFB), int32_t(0x20A74359), int32_t(0x8C542C14), int32_t(0x9623CF50)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_7)
			return 0;
		if (Ar.UEVer().ToValue() < UE5_8)
			return 40;
		if (Ar.UEVer().ToValue() < UE6_0)
			return 43;
		return 46;
	}

	inline constexpr int32_t OverridesStoreTOCDataForProperties = 40;
	inline constexpr int32_t OverridesStorePathAndLeafPropertyOnly = 42;
	inline constexpr int32_t OverridesStoreLeafPropertyHashOnly = 43;
	inline constexpr int32_t OverridesStoreTransientOwnerStructByName = 46;

	// Runtime/Core/Public/UObject/BlueprintsObjectVersion.h: FBlueprintsObjectVersion.
	inline int32_t BlueprintsObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xB0D832E4), int32_t(0x1F894F0D), int32_t(0xACCF7EB7), int32_t(0x36FD4AA2)));
		if (Version >= 0)
			return Version;
		return 6;
	}

	inline constexpr int32_t AdvancedContainerSupport = 6;

	// Runtime/Core/Public/UObject/ReleaseObjectVersion.h: FReleaseObjectVersion.
	inline int32_t ReleaseObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x9C54D522), int32_t(0xA8264FBE), int32_t(0x94210746), int32_t(0x61B482D0)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_16)
			return 0;
		if (Ar.UEVer().ToValue() < UE4_25)
			return 8;
		if (Ar.UEVer().ToValue() < UE4_26)
			return 30;
		if (Ar.UEVer().ToValue() < UE4_27)
			return 33;
		return 42;
	}

	inline constexpr int32_t PinTypeIncludesUObjectWrapperFlag = 32;
	inline constexpr int32_t EventSectionParameterStringAssetRef = 8;
	inline constexpr int32_t WeightFMeshToMeshVertData = 33;
	inline constexpr int32_t ReleaseAddedSubSequenceEntryWarpCounter = 42;
	inline constexpr int32_t FFieldPathOwnerSerialization = 30;

	// Plugins/Animation/LiveLink/Source/LiveLinkInterface/Public/LiveLinkTypes.h: FLiveLinkCustomVersion.
	inline bool UsesLiveLinkRoles(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xAB965196), 0x45D808FC, int32_t(0xB7D7228D), 0x78AD569E));
		return Version >= 0 ? Version >= 1 : Ar.UEVer().ToValue() >= UE4_23;
	}

	// Runtime/Core/Public/UObject/UE5ReleaseStreamObjectVersion.h: FUE5ReleaseStreamObjectVersion.
	inline int32_t UE5ReleaseStreamObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0xD89B5E42), int32_t(0x24BD4D46), int32_t(0x8412ACA8), int32_t(0xDF641779)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE5_0)
			return 0;
		return 36;
	}

	inline constexpr int32_t SerializeFloatPinDefaultValuesAsSinglePrecision = 36;

	// Runtime/Core/Public/UObject/DestructionObjectVersion.h: FDestructionObjectVersion.
	inline int32_t DestructionObjectVersion(FArchive& Ar)
	{
		const auto Version = Ar.CustomVer(FGuid(int32_t(0x174F1F0B), int32_t(0xB4C645A5), int32_t(0xB13F2EE8), int32_t(0xD0FB917D)));
		if (Version >= 0)
			return Version;
		if (Ar.UEVer().ToValue() < UE4_23)
			return 0;
		return 9;
	}

	inline constexpr int32_t BulkSerializeArrays = 8;
	inline constexpr int32_t GroupAndAttributeNameRemapping = 9;

}

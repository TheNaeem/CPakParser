module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

module CPakParser.Core;

import CPakParser.Logging;
import CPakParser.Map;
import CPakParser.Reflection.PropertyValue;
import CPakParser.Reflection.StructProperty;
import CPakParser.Misc.FGuid;
import CPakParser.Paths.SoftObjectPath;
import CPakParser.Math.FBox;
import CPakParser.Structs.DateTime;
import CPakParser.Math.Color;
import CPakParser.Structs.GameplayTagContainer;
import CPakParser.Materials.Expression;
import CPakParser.Math.FrameNumber;
import CPakParser.AI.Navigation;
import CPakParser.Names.SmartName;
import CPakParser.Curves.RichCurve;
import CPakParser.Curves.SimpleCurve;
import CPakParser.Math.IntPoint;
import CPakParser.Math.PerPlatform;
import CPakParser.Math.Rotator;
import CPakParser.Math.Quat;
// Native CppStructOps are implemented in their owning Unreal subsystems.
import CPakParser.AI.WorldCondition;
import CPakParser.Animation.Types;
import CPakParser.Audio.Harmonix;
import CPakParser.Chaos.CacheEventTrack;
import CPakParser.Chaos.ManagedArrayCollection;
import CPakParser.ControlRig.Override;
import CPakParser.Curves.CompressedRichCurve;
import CPakParser.Curves.CurveKeys;
import CPakParser.Curves.KeyHandleMap;
import CPakParser.Curves.Spline;
import CPakParser.EdGraph.PinType;
import CPakParser.Fonts.Types;
import CPakParser.Fortnite.Structs;
import CPakParser.Materials.Inputs;
import CPakParser.Materials.ShaderValueType;
import CPakParser.Math.FrameRate;
import CPakParser.Math.Matrix;
import CPakParser.Math.NetQuantizedVector;
import CPakParser.Math.PerQualityLevel;
import CPakParser.Math.Shapes;
import CPakParser.Math.Transform;
import CPakParser.Math.VectorComponents;
import CPakParser.MovieScene.Channel;
import CPakParser.MovieScene.Evaluation;
import CPakParser.MovieScene.Payload;
import CPakParser.Niagara.Types;
import CPakParser.PCG.Data;
import CPakParser.PCG.Point;
import CPakParser.SkeletalMesh.Cloth;
import CPakParser.SkeletalMesh.Sampling;
import CPakParser.Structs.DataCache;
import CPakParser.Structs.InstancedStruct;
import CPakParser.Structs.NetId;
import CPakParser.Structs.ObjectLocator;
import CPakParser.Structs.PropertyBag;
import CPakParser.Structs.StateTree;

// Runtime/CoreUObject/Private/UObject/Class.cpp: UScriptStruct::SerializeItem dispatches native serializers.
template <typename StructType>
static TUniquePtr<IPropValue> SerializeNativeStruct(FArchive& Ar)
{
	if constexpr (requires { StructType::UsesNativeSerialization(Ar); })
	{
		if (!StructType::UsesNativeSerialization(Ar))
			return nullptr;
	}

	auto Ret = std::make_unique<FStructProperty::NativeValue<StructType>>();
	Ar << Ret->Value;
	return Ret;
}

// Runtime/CoreUObject/Private/UObject/Class.cpp: UScriptStruct::SerializeItem.
static const TMap<std::string, TUniquePtr<IPropValue>(*)(FArchive&)> NativeStructs =
{
	{ "Box", SerializeNativeStruct<FBox> },
	{ "Box2D", SerializeNativeStruct<FBox2D> },
	{ "Color", SerializeNativeStruct<FColor> },
	{ "ColorMaterialInput", SerializeNativeStruct<FColorMaterialInput> },
	{ "DateTime", SerializeNativeStruct<FDateTime> },
	{ "ExpressionInput", SerializeNativeStruct<FExpressionInput> },
	{ "FrameNumber", SerializeNativeStruct<FFrameNumber> },
	{ "GameplayTagContainer", SerializeNativeStruct<FGameplayTagContainer> },
	{ "Guid", SerializeNativeStruct<FGuid> },
	{ "InstancedStruct", SerializeNativeStruct<FInstancedStruct> },
	{ "IntPoint", SerializeNativeStruct<FIntPoint> },
	{ "LinearColor", SerializeNativeStruct<FLinearColor> },
	{ "NavAgentSelector", SerializeNativeStruct<FNavAgentSelector> },
	{ "RichCurveKey", SerializeNativeStruct<FRichCurveKey> },
	{ "PerPlatformFloat", SerializeNativeStruct<FPerPlatformFloat> },
	{ "SimpleCurveKey", SerializeNativeStruct<FSimpleCurveKey> },
	{ "SmartName", SerializeNativeStruct<FSmartName> },
	{ "SoftObjectPath", SerializeNativeStruct<FSoftObjectPath> },
	{ "Vector", SerializeNativeStruct<FVector> },
	{ "Vector2D", SerializeNativeStruct<FVector2D> },
	{ "Vector4", SerializeNativeStruct<FVector4> },
	{ "Rotator", SerializeNativeStruct<FRotator> },
	{ "Quat", SerializeNativeStruct<FQuat> },

	// Runtime/Core/Public/Math/Vector.h: TVector.
	{ "Vector2f", SerializeNativeStruct<TVector2<float>> },
	// Runtime/Core/Public/Math/Vector.h: TVector.
	{ "DeprecateSlateVector2D", SerializeNativeStruct<TVector2<float>> },
	// Runtime/Core/Public/Math/Vector.h: TVector.
	{ "Vector3f", SerializeNativeStruct<TVector3<float>> },
	// Runtime/Core/Public/Math/Vector.h: TVector.
	{ "Vector3d", SerializeNativeStruct<TVector3<double>> },
	// Runtime/Core/Public/Math/Vector.h: TVector.
	{ "Vector4f", SerializeNativeStruct<TVector4<float>> },
	// Runtime/Core/Public/Math/Vector.h: TVector.
	{ "Vector4d", SerializeNativeStruct<TVector4<double>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "IntVector2", SerializeNativeStruct<TVector2<int32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Int32Vector2", SerializeNativeStruct<TVector2<int32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UintVector2", SerializeNativeStruct<TVector2<uint32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Uint32Point", SerializeNativeStruct<TVector2<uint32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "IntVector", SerializeNativeStruct<TVector3<int32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UintVector", SerializeNativeStruct<TVector3<uint32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "IntVector4", SerializeNativeStruct<TVector4<int32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UintVector4", SerializeNativeStruct<TVector4<uint32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Uint32Vector4", SerializeNativeStruct<TVector4<uint32_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Int64Vector2", SerializeNativeStruct<TVector2<int64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Int64Point", SerializeNativeStruct<TVector2<int64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UInt64Vector2", SerializeNativeStruct<TVector2<uint64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UInt64Point", SerializeNativeStruct<TVector2<uint64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Int64Vector", SerializeNativeStruct<TVector3<int64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UInt64Vector", SerializeNativeStruct<TVector3<uint64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Int64Vector4", SerializeNativeStruct<TVector4<int64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "UInt64Vector4", SerializeNativeStruct<TVector4<uint64_t>> },
	// Runtime/Core/Public/Math/IntVector.h: TIntVector.
	{ "Int32Point", SerializeNativeStruct<FIntPoint> },
	// Runtime/Core/Public/Math/Box2D.h: TBox2.
	{ "Box2f", SerializeNativeStruct<TNativeBox<TVector2<float>>> },
	// Runtime/Core/Public/Math/Box.h: TBox.
	{ "Box3f", SerializeNativeStruct<TNativeBox<TVector3<float>>> },
	// Runtime/Core/Public/Math/Plane.h: TPlane.
	{ "Plane", SerializeNativeStruct<TPlane<FVector,double>> },
	// Runtime/Core/Public/Math/Plane.h: TPlane.
	{ "Plane4f", SerializeNativeStruct<TPlane<TVector3<float>,float>> },
	// Runtime/Core/Public/Math/Plane.h: TPlane.
	{ "Plane4d", SerializeNativeStruct<TPlane<TVector3<double>,double>> },
	// Runtime/Core/Public/Math/Sphere.h: TSphere.
	{ "Sphere", SerializeNativeStruct<TSphere<FVector,double>> },
	// Runtime/Core/Public/Math/Sphere.h: TSphere.
	{ "Sphere3f", SerializeNativeStruct<TSphere<TVector3<float>,float>> },
	// Runtime/Core/Public/Math/Sphere.h: TSphere.
	{ "Sphere3d", SerializeNativeStruct<TSphere<TVector3<double>,double>> },
	// Runtime/Core/Public/Math/Matrix.h: TMatrix.
	{ "Matrix", SerializeNativeStruct<TNativeMatrix<double, true>> },
	// Runtime/Core/Public/Math/Matrix.h: TMatrix.
	{ "Matrix44f", SerializeNativeStruct<TNativeMatrix<float>> },
	// Runtime/Core/Public/Math/Quat.h: TQuat.
	{ "Quat4f", SerializeNativeStruct<FQuat4f> },
	// Runtime/Core/Public/Math/Quat.h: TQuat.
	{ "Quat4d", SerializeNativeStruct<FQuat4d> },
	// Runtime/Core/Public/Math/Rotator.h: TRotator.
	{ "Rotator3f", SerializeNativeStruct<FRotator3f> },
	// Runtime/Core/Public/Math/Rotator.h: TRotator.
	{ "Rotator3d", SerializeNativeStruct<FRotator3d> },
	// Runtime/Core/Public/Math/TransformNonVectorized.h: TTransform.
	{ "Transform3f", SerializeNativeStruct<FTransform3f> },
	// Runtime/Core/Public/Math/TransformNonVectorized.h: TTransform.
	{ "Transform3d", SerializeNativeStruct<FTransform3d> },
	// Runtime/Core/Public/Math/CapsuleShape.h: FCapsuleShape.
	{ "CapsuleShape", SerializeNativeStruct<FCapsuleShape> },
	// Runtime/Core/Public/Math/TwoVectors.h: FTwoVectors.
	{ "TwoVectors", SerializeNativeStruct<FTwoVectors> },
	// Runtime/Core/Public/Misc/Guid.h: FGuid.
	{ "GUID", SerializeNativeStruct<FGuid> },
	// Runtime/CoreUObject/Public/UObject/SoftObjectPath.h: FSoftObjectPath.
	{ "SoftClassPath", SerializeNativeStruct<FSoftObjectPath> },
	// Runtime/CoreUObject/Public/UObject/SoftObjectPath.h: FSoftObjectPath.
	{ "StringClassReference", SerializeNativeStruct<FSoftObjectPath> },
	// Runtime/CoreUObject/Public/UObject/SoftObjectPath.h: FSoftObjectPath.
	{ "StringAssetReference", SerializeNativeStruct<FSoftObjectPath> },
	// Runtime/Core/Public/Misc/Timespan.h: FTimespan.
	{ "Timespan", SerializeNativeStruct<FDateTime> },
	// Runtime/Engine/Public/Curves/NameCurve.h: FNameCurveKey.
	{ "NameCurveKey", SerializeNativeStruct<FNameCurveKey> },
	// Runtime/Engine/Public/Curves/StringCurve.h: FStringCurveKey.
	{ "StringCurveKey", SerializeNativeStruct<FStringCurveKey> },
	// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
	{ "PerPlatformBool", SerializeNativeStruct<FPerPlatformBool> },
	// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
	{ "PerPlatformInt", SerializeNativeStruct<FPerPlatformInt> },
	// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
	{ "PerPlatformFrameRate", SerializeNativeStruct<FPerPlatformFrameRate> },
	// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
	{ "PerPlatformFString", SerializeNativeStruct<FPerPlatformFString> },
	// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
	{ "PerPlatformERigLogicFloatingPointType", SerializeNativeStruct<FPerPlatformERigLogicFloatingPointType> },
	// Runtime/Engine/Public/PerPlatformProperties.h: TPerPlatformProperty.
	{ "PerPlatformERigLogicCalculationType", SerializeNativeStruct<FPerPlatformERigLogicCalculationType> },
	// Runtime/Engine/Public/PerQualityLevelProperties.h: TPerQualityLevelProperty.
	{ "PerQualityLevelInt", SerializeNativeStruct<TPerQualityLevelProperty<int32_t>> },
	// Runtime/Engine/Public/PerQualityLevelProperties.h: TPerQualityLevelProperty.
	{ "PerQualityLevelFloat", SerializeNativeStruct<TPerQualityLevelProperty<float>> },
	// Runtime/Engine/Classes/Engine/SkeletalMeshSampling.h: FSkeletalMeshSamplingLODBuiltData.
	{ "SkeletalMeshSamplingLODBuiltData", SerializeNativeStruct<FSkeletalMeshSamplingLODBuiltData> },
	// Runtime/Engine/Classes/Engine/SkeletalMeshSampling.h: FSkeletalMeshSamplingRegionBuiltData.
	{ "SkeletalMeshSamplingRegionBuiltData", SerializeNativeStruct<FSkeletalMeshSamplingRegionBuiltData> },
	// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects.
	{ "ConnectivityCube", SerializeNativeStruct<FConnectivityCube> },
	// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects.
	{ "FortActorRecord", SerializeNativeStruct<FFortActorRecord> },
	// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects.
	{ "GameplayEventFunction", SerializeNativeStruct<FGameplayEventFunction> },
	// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects.
	{ "GameplayEventDescriptor", SerializeNativeStruct<FGameplayEventDescriptor> },
	// No public Unreal equivalent; Fortnite layout from CUE4Parse GameTypes/FN/Objects.
	{ "RemoteServerId", SerializeNativeStruct<FRemoteServerId> },
	// Runtime/SlateCore/Public/Fonts/FontTypes.h: FFontData.
	{ "FontData", SerializeNativeStruct<FFontData> },
	// Runtime/Engine/Classes/Engine/Font.h: FFontCharacter.
	{ "FontCharacter", SerializeNativeStruct<FFontCharacter> },
	// Runtime/Engine/Classes/Animation/AnimSequence.h: FRawAnimSequenceTrack.
	{ "RawAnimSequenceTrack", SerializeNativeStruct<FRawAnimSequenceTrack> },
	// Runtime/Engine/Public/Animation/AttributeIdentifier.h: FAnimationAttributeIdentifier.
	{ "AnimationAttributeIdentifier", SerializeNativeStruct<FAnimationAttributeIdentifier> },
	// Runtime/Engine/Public/Animation/AttributeCurve.h: FAttributeCurve.
	{ "AttributeCurve", SerializeNativeStruct<FAttributeCurve> },
	// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FScalarMaterialInput.
	{ "ScalarMaterialInput", SerializeNativeStruct<FMaterialInput<float>> },
	// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FVectorMaterialInput.
	{ "VectorMaterialInput", SerializeNativeStruct<FMaterialInput<TVector3<float>>> },
	// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FVector2MaterialInput.
	{ "Vector2MaterialInput", SerializeNativeStruct<FMaterialInput<TVector2<float>>> },
	// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: FMaterialAttributesInput.
	{ "MaterialAttributesInput", SerializeNativeStruct<FExpressionInput> },
	// Runtime/Engine/Public/Materials/MaterialInterface.h: FMaterialOverrideNanite.
	{ "MaterialOverrideNanite", SerializeNativeStruct<FMaterialOverrideNanite> },
	// Runtime/Engine/Public/Materials/MaterialLayersFunctions.h: FMaterialLayersFunctionsTree.
	{ "MaterialLayersFunctionsTree", SerializeNativeStruct<FMaterialLayersFunctionsTree> },
	// Plugins/Runtime/Harmonix/Source/HarmonixDsp/Public/HarmonixDsp/Panner.h: FPannerDetails.
	{ "PannerDetails", SerializeNativeStruct<FPannerDetails> },
	// Plugins/Runtime/Harmonix/Source: FMidiEvent.
	{ "MidiEvent", SerializeNativeStruct<FMidiEvent> },
	// Plugins/Runtime/Harmonix/Source: FTypedParameter.
	{ "TypedParameter", SerializeNativeStruct<FTypedParameter> },
	// Runtime/Engine/Private/OnlineReplStructs.cpp: FUniqueNetIdRepl::Serialize.
	{ "UniqueNetIdRepl", SerializeNativeStruct<FUniqueNetIdRepl> },
	// Runtime/UniversalObjectLocator/Private/UniversalObjectLocatorFragment.cpp: FUniversalObjectLocatorFragment::Serialize.
	{ "UniversalObjectLocatorFragment", SerializeNativeStruct<FUniversalObjectLocatorFragment> },
	// Plugins/Experimental/GameplayDataCache/Source/GameplayDataCache: FDataCacheDuplicatedObjectData.
	{ "DataCacheDuplicatedObjectData", SerializeNativeStruct<FDataCacheDuplicatedObjectData> },
	// Plugins/Runtime/StateTree/Source/StateTreeModule/Private/StateTreeInstanceData.cpp: FStateTreeInstanceData::Serialize.
	{ "StateTreeInstanceData", SerializeNativeStruct<FStateTreeInstanceData> },
	// Plugins/Runtime/WorldConditions/Source/WorldConditions/Private/WorldConditionTypes.cpp: FWorldConditionQueryDefinition.
	{ "WorldConditionQueryDefinition", SerializeNativeStruct<FWorldConditionQueryDefinition> },
	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraTypes.h.
	{ "NiagaraVariable", SerializeNativeStruct<FNiagaraVariable> },
	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraTypes.h.
	{ "NiagaraVariableBase", SerializeNativeStruct<FNiagaraVariableBase> },
	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraTypes.h.
	{ "NiagaraVariableWithOffset", SerializeNativeStruct<FNiagaraVariableWithOffset> },
	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraTypes.h.
	{ "NiagaraDataChannelVariable", SerializeNativeStruct<FNiagaraVariableBase> },
	// Plugins/FX/Niagara/Source/Niagara/Public/NiagaraShaderParametersBuilder.h.
	{ "NiagaraDataInterfaceGPUParamInfo", SerializeNativeStruct<FNiagaraDataInterfaceGPUParamInfo> },
	// Plugins/PCG/Source/PCG/Public/PCGPoint.h: FPCGPoint.
	{ "PCGPoint", SerializeNativeStruct<FPCGPoint> },
	// Plugins/PCG/Source/PCG/Public/Data/PCGPointArray.h: FPCGPointArray.
	{ "PCGPointArray", SerializeNativeStruct<FPCGPointArray> },
	// Plugins/PCG/Source/PCG/Public/PCGData.h: FPCGDataPtrWrapper.
	{ "PCGDataPtrWrapper", SerializeNativeStruct<FPCGDataPtrWrapper> },
	// Plugins/PCG/Source/PCG/Public/Data/PCGSourceData.h: FPCGSourceDataContainer.
	{ "PCGSourceDataContainer", SerializeNativeStruct<FPCGSourceDataContainer> },
	// Runtime/CoreUObject/Private/StructUtils/InstancedStructContainer.cpp: FInstancedStructContainer::Serialize.
	{ "InstancedStructContainer", SerializeNativeStruct<FInstancedStructContainer> },
	// Runtime/CoreUObject/Private/StructUtils/InstancedStructArray.cpp: FInstancedStructArray::Serialize.
	{ "InstancedStructArray", SerializeNativeStruct<FInstancedStructArray> },
	// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FInstancedPropertyBag::Serialize.
	{ "InstancedPropertyBag", SerializeNativeStruct<FInstancedPropertyBag> },
	// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FInstancedPropertyBag::Serialize.
	{ "RigVMPropertyBag", SerializeNativeStruct<FInstancedPropertyBag> },
	// Runtime/CoreUObject/Private/StructUtils/PropertyBag.cpp: FInstancedPropertyBag::Serialize.
	{ "InstancedOverridablePropertyBag", SerializeNativeStruct<FInstancedOverridablePropertyBag> },
	// Runtime/MovieScene/Public/Channels/MovieSceneFloatChannel.h: channel serialization.
	{ "MovieSceneFloatChannel", SerializeNativeStruct<TMovieSceneChannel<float>> },
	// Runtime/MovieScene/Public/Channels/MovieSceneFloatChannel.h: channel keys.
	{ "MovieSceneFloatValue", SerializeNativeStruct<TMovieSceneValue<float>> },
	// Runtime/MovieScene/Public/Channels/MovieSceneDoubleChannel.h: channel serialization.
	{ "MovieSceneDoubleChannel", SerializeNativeStruct<TMovieSceneChannel<double>> },
	// Runtime/MovieScene/Public/Channels/MovieSceneDoubleChannel.h: channel keys.
	{ "MovieSceneDoubleValue", SerializeNativeStruct<TMovieSceneValue<double>> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationKey.h: FMovieSceneEvaluationKey.
	{ "MovieSceneEvaluationKey", SerializeNativeStruct<FMovieSceneEvaluationKey> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneSegment.h: FMovieSceneSegmentIdentifier.
	{ "MovieSceneSegmentIdentifier", SerializeNativeStruct<FMovieSceneSegmentIdentifier> },
	// Runtime/MovieScene/Public/MovieSceneSequenceID.h: FMovieSceneSequenceID.
	{ "MovieSceneSequenceID", SerializeNativeStruct<FMovieSceneSequenceID> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTrack.h: FMovieSceneTrackIdentifier.
	{ "MovieSceneTrackIdentifier", SerializeNativeStruct<FMovieSceneTrackIdentifier> },
	// Runtime/MovieScene/Public/MovieSceneFrameRange.h: FMovieSceneFrameRange.
	{ "MovieSceneFrameRange", SerializeNativeStruct<FMovieSceneFrameRange> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneSegment.h: FMovieSceneSegment.
	{ "MovieSceneSegment", SerializeNativeStruct<FMovieSceneSegment> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: TMovieSceneEvaluationTree.
	{ "MovieSceneEvaluationFieldEntityTree", SerializeNativeStruct<TMovieSceneEvaluationTree<FMovieSceneEntityAndMetaDataIndex>> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: TMovieSceneEvaluationTree.
	{ "MovieSceneTrackFieldData", SerializeNativeStruct<TMovieSceneEvaluationTree<uint32_t>> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: TMovieSceneEvaluationTree.
	{ "MovieSceneSubSectionFieldData", SerializeNativeStruct<TMovieSceneEvaluationTree<FMovieSceneSubSectionData>> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: TMovieSceneEvaluationTree.
	{ "MovieSceneSubSequenceTree", SerializeNativeStruct<TMovieSceneEvaluationTree<FMovieSceneSubSequenceTreeEntry>> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvaluationTree.h: TMovieSceneEvaluationTree.
	{ "SectionEvaluationDataTree", SerializeNativeStruct<TMovieSceneEvaluationTree<FSectionEvaluationData>> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: FMovieSceneEventParameters.
	{ "MovieSceneEventParameters", SerializeNativeStruct<FMovieSceneEventParameters> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: FMovieSceneEvalTemplatePtr.
	{ "MovieSceneEvalTemplatePtr", SerializeNativeStruct<FMovieSceneTemplatePayload> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: FMovieSceneSequenceInstanceDataPtr.
	{ "MovieSceneSequenceInstanceDataPtr", SerializeNativeStruct<FMovieSceneTemplatePayload> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: FMovieSceneTrackImplementationPtr.
	{ "MovieSceneTrackImplementationPtr", SerializeNativeStruct<FMovieSceneTemplatePayload> },
	// Runtime/MovieScene/Public/Evaluation/MovieSceneEvalTemplate.h: FMovieSceneTimeWarpVariant.
	{ "MovieSceneTimeWarpVariant", SerializeNativeStruct<FMovieSceneTimeWarpVariant> },
	// Runtime/LevelSequence/Public/LevelSequenceObjectReference.h: FLevelSequenceObjectReferenceMap.
	{ "LevelSequenceObjectReferenceMap", SerializeNativeStruct<FLevelSequenceObjectReferenceMap> },
	// Runtime/Engine/Classes/Curves/RichCurve.h: FCompressedRichCurve.
	{ "CompressedRichCurve", SerializeNativeStruct<FCompressedRichCurve> },
	// Runtime/Engine/Classes/Curves/Spline.h: FSpline::Serialize.
	{ "Spline", SerializeNativeStruct<FSpline> },
	// Runtime/RenderCore/Public/Shader/ShaderTypes.h: FShaderValueTypeHandle::Serialize.
	{ "ShaderValueTypeHandle", SerializeNativeStruct<FShaderValueTypeHandle> },
	// Runtime/ClothingSystemRuntimeCommon/Public/ClothLODData.h: FClothLODDataCommon.
	{ "ClothLODDataCommon", SerializeNativeStruct<TClothLODData<true>> },
	// Runtime/ClothingSystemRuntimeCommon/Public/ClothLODData.h: FClothLODData.
	{ "ClothLODData", SerializeNativeStruct<TClothLODData<false>> },
	// Runtime/ClothingSystemRuntimeCommon/Public/ClothTetherData.h: FClothTetherData.
	{ "ClothTetherData", SerializeNativeStruct<FClothTetherData> },
	// Plugins/ChaosClothAsset/Source/ChaosClothAssetEngine/Public/ChaosClothAsset/ClothSimulationModel.h: FChaosClothSimulationLodModel.
	{ "ChaosClothSimulationLodModel", SerializeNativeStruct<FChaosClothSimulationLodModel> },
	// Plugins/Experimental/ChaosCaching/Source/ChaosCaching/Public/Chaos/CacheEvents.h: FCacheEventTrack.
	{ "CacheEventTrack", SerializeNativeStruct<FCacheEventTrack> },
	// Runtime/Engine/Classes/Engine/NetSerialization.h: FVector_NetQuantize.
	{ "Vector_NetQuantize", SerializeNativeStruct<FVectorNetQuantize> },
	// Runtime/Engine/Classes/Engine/NetSerialization.h: FVector_NetQuantize.
	{ "Vector_NetQuantize10", SerializeNativeStruct<FVectorNetQuantize> },
	// Runtime/Engine/Classes/Engine/NetSerialization.h: FVector_NetQuantize.
	{ "Vector_NetQuantize100", SerializeNativeStruct<FVectorNetQuantize> },
	// Runtime/Engine/Classes/Engine/NetSerialization.h: FVector_NetQuantize.
	{ "Vector_NetQuantizeNormal", SerializeNativeStruct<FVectorNetQuantize> },
	// Runtime/Engine/Public/Curves/KeyHandle.h: FKeyHandleMap.
	{ "KeyHandleMap", SerializeNativeStruct<FKeyHandleMap> },
	// Runtime/Engine/Classes/EdGraph/EdGraphPin.h: FEdGraphPinType.
	{ "EdGraphPinType", SerializeNativeStruct<FEdGraphPinType> },
	// Plugins/Animation/ControlRig/Source/ControlRig/Private/ControlRigOverride.cpp: FControlRigOverrideContainer.
	{ "ControlRigOverrideContainer", SerializeNativeStruct<FControlRigOverrideContainer> },
	// Runtime/Experimental/Chaos/Public/GeometryCollection/ManagedArrayCollection.h: FManagedArrayCollection::Serialize.
	{ "ManagedArrayCollection", SerializeNativeStruct<FManagedArrayCollection> },
	// Plugins/Runtime/HairStrands/Source/HairStrandsCore/Public/GroomAsset.h: FGroomDataflowSettings.
	{ "GroomDataflowSettings", SerializeNativeStruct<FGroomDataflowSettings> },
};

TUniquePtr<IPropValue> UStruct::SerializeItem(FArchive& Ar)
{
	auto StructName = GetName();

#if EXTENSIVE_LOGGING
	Log("Serializing struct property of type %s", StructName.c_str());
#endif

	// Runtime/CoreUObject/Private/UObject/Class.cpp: version-dependent native serializers can decline.
	if (const auto Native = NativeStructs.find(StructName); Native != NativeStructs.end())
	{
		if (auto Result = Native->second(Ar))
			return Result;
	}

	auto Ret = std::make_unique<FStructProperty::Value>();
	auto ThisClass = This<UClass>();

	Ret->StructObject = std::make_shared<UObject>();
	Ret->StructObject->SetClass(ThisClass);

	SerializeScriptProperties(Ar, Ret->StructObject);

	return std::move(Ret);
}

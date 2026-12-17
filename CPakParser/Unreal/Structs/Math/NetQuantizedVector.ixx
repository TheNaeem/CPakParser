export module CPakParser.Math.NetQuantizedVector;

import CPakParser.Core;
import CPakParser.Math.FVector;

// Runtime/Engine/Classes/Engine/NetSerialization.h: packed net vectors use ordinary vector serialization for assets.
export struct FVectorNetQuantize : FVector
{
	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return Ar.UEVer() < EUnrealEngineObjectUE5Version::INITIAL_VERSION;
	}
};

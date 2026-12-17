export module CPakParser.Fonts.Types;

import CPakParser.Core;
// CPakParser reports invalid serialized data. No Unreal equivalent.
import <stdexcept>;
import CPakParser.Versions.NativeStructs;
import CPakParser.Package.Index;
// Runtime/SlateCore/Public/Fonts/FontTypes.h: FFontData stores the font filename.
import <string>;

// Runtime/SlateCore/Public/Fonts/FontTypes.h: FFontData.
export struct FFontData
{
	bool bCooked = false;
	FPackageIndex LocalFontFaceAsset;
	std::string FontFilename;
	uint8_t Hinting = 0;
	uint8_t LoadingPolicy = 0;
	int32_t SubFaceIndex = 0;

	static bool UsesNativeSerialization(FArchive& Ar)
	{
		return FNativeStructVersion::EditorObjectVersion(Ar) >= FNativeStructVersion::AddedFontFaceAssets;
	}

	friend FArchive& operator<<(FArchive& Ar, FFontData& Value)
	{
		Ar << Value.bCooked;
		if (!Value.bCooked)
			return Ar;

		Ar << Value.LocalFontFaceAsset;
		if (Value.LocalFontFaceAsset.IsNull())
		{
			// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
			if (!Ar.ReadString(Value.FontFilename))
				throw std::runtime_error("Invalid serialized string");
			Ar << Value.Hinting << Value.LoadingPolicy;
		}
		if (Ar.UEVer().ToValue() >= 516) // UE4.20
			Ar << Value.SubFaceIndex;
		return Ar;
	}
};
// Runtime/Engine/Classes/Engine/Font.h: FFontCharacter.
export struct FFontCharacter
{
	int32_t StartU = 0;
	int32_t StartV = 0;
	int32_t USize = 0;
	int32_t VSize = 0;
	uint8_t TextureIndex = 0;
	int32_t VerticalOffset = 0;

	friend FArchive& operator<<(FArchive& Ar, FFontCharacter& Value)
	{
		return Ar << Value.StartU << Value.StartV << Value.USize << Value.VSize << Value.TextureIndex << Value.VerticalOffset;
	}
};

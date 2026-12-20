module;

// Runtime/RenderAssets/Private/Texture2D.cpp: cooked mip-data flag version.
#include "Dataminer/VersionConstants.h"

export module CPakParser.Texture2D;

export import CPakParser.Texture;
// Runtime/Engine/Private/StreamableManager.cpp: defer remote package resolution.
import CPakParser.IOStore.PackageReader;
import <string>;
// CPakParser returns encoded image bytes. No Unreal equivalent.
import <vector>;
import <cstdint>;
import CPakParser.Versions.PackageFileVersion;

export class UTexture2D : public UTexture
{
public:

	void Serialize(FArchive& Ar) override
	{
		UTexture::Serialize(Ar);

		// Runtime/RenderAssets/Private/Texture2D.cpp: UTexture2D::Serialize.
		if (!Ar.CanRead(sizeof(FStripDataFlags) + sizeof(uint32_t)))
			return;
		Ar.SeekCur<FStripDataFlags>();

		bool bCooked;
		Ar << bCooked;

		if (bCooked && !HasAnyFlags(RF_ClassDefaultObject))
		{
			bool bSerializeMipData = true;
			if (Ar.UEVer().ToValue() >= UE5_3)
			{
				if (!Ar.CanRead(sizeof(uint32_t)))
					return;
				Ar << bSerializeMipData;
			}
			SerializeCookedPlatformData(Ar, bSerializeMipData);
		}
	}

	// CPakParser defers an on-demand texture until a mip is requested. No Unreal equivalent.
	static TObjectPtr<UTexture2D> CreateDeferred(FIoPackageReader Reader, const std::string& Name);

	// CPakParser encodes the highest available mip or an explicitly selected cooked mip. No Unreal equivalent.
	// An unavailable mip or an unsupported format returns an empty vector.
	virtual std::vector<uint8_t> Decode() const;
	virtual std::vector<uint8_t> DecodeMip(size_t MipIndex) const;
};

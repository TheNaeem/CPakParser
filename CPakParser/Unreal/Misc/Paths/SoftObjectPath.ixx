export module CPakParser.Paths.SoftObjectPath;

import CPakParser.Paths.TopLevelAssetPath;
import CPakParser.Core;
// Runtime/CoreUObject/Private/UObject/SoftObjectPath.cpp: FSoftObjectPath::SerializePath.
import CPakParser.Versions.NativeStructs;
// CPakParser reports invalid path data. No Unreal equivalent.
import <stdexcept>;

export class FSoftObjectPath // TODO: context weak ptr
{
public:

	FSoftObjectPath()
	{
		Reset();
	}

	friend class FArchive& operator<<(class FArchive& Ar, FSoftObjectPath& Value)
	{
		// Runtime/CoreUObject/Private/UObject/SoftObjectPath.cpp: legacy asset references store a single path string.
		if (Ar.UEVer() < VER_UE4_ADDED_SOFT_OBJECT_PATH)
		{
			// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
			std::string Path;
			if (!Ar.ReadString(Path))
				throw std::runtime_error("Invalid legacy soft object path");
			const auto Separator = Path.find(':');
			FName AssetPath;
			AssetPath = Path.substr(0, Separator);
			Value.AssetPath = AssetPath;
			Value.SubPathString = Separator == std::string::npos ? std::string{} : Path.substr(Separator + 1);
			return Ar;
		}

		if (Ar.UEVer() < EUnrealEngineObjectUE5Version::FSOFTOBJECTPATH_REMOVE_ASSET_PATH_FNAMES)
		{
			FName AssetPathName;
			Ar << AssetPathName;

			Value.AssetPath = AssetPathName;
		}
		else
		{
			Ar << Value.AssetPath;
		}

		// Runtime/CoreUObject/Private/UObject/SoftObjectPath.cpp: the latest layout stores UTF-8 bytes for the subpath.
		if (FNativeStructVersion::FortniteMainBranchObjectVersion(Ar) >= FNativeStructVersion::SoftObjectPathUtf8SubPaths)
		{
			// Runtime/Core/Public/Containers/Array.h: serialized TArray count.
			int32_t ByteCount = 0;
			Ar << ByteCount;
			if (!Ar.CanRead(ByteCount))
				throw std::runtime_error("Invalid soft object subpath size");
			Value.SubPathString.resize(ByteCount);
			Ar.Serialize(Value.SubPathString.data(), ByteCount);
		}
		else
		{
			// Runtime/Core/Private/Containers/String.cpp: FString archive serialization.
			if (!Ar.ReadString(Value.SubPathString))
				throw std::runtime_error("Invalid soft object subpath");
		}
		return Ar;
	}

	__forceinline std::string GetAssetPathString() { return AssetPath.ToString(); }
	__forceinline FTopLevelAssetPath GetAssetPath() { return AssetPath; }
	__forceinline std::string GetSubPath() { return SubPathString; }

	// Runtime/CoreUObject/Private/UObject/SoftObjectPath.cpp: FSoftObjectPath::ToString.
	std::string ToString() const
	{
		auto Path = AssetPath.ToString();
		if (!SubPathString.empty())
			Path += ':' + SubPathString;

		return Path;
	}

	void Reset()
	{
		SubPathString = {};
	}

private:

	FTopLevelAssetPath AssetPath;
	std::string SubPathString;
};

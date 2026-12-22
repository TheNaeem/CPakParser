module;

#include "Core/Defines.h"

export module CPakParser.Core:FArchive;

import :ArchiveDeclarations;
import :UObject;
import <string>;
import <vector>;
// Runtime/Core/Public/Serialization/Archive.h: FArchive::SerializeBulkData.
import <functional>;

import CPakParser.Core.FName;
import CPakParser.Misc.FGuid;
import CPakParser.Versions.PackageFileVersion;

export class FArchive
{
private:
	bool ArIsFilterEditorOnly = false;
	bool bUseUnversionedProperties = false;
	FPackageFileVersion Version;
	FCustomVersionContainer *CustomVersions = nullptr;

public:
	virtual ~FArchive();
	// Runtime/Core/Public/Serialization/Archive.h: IsError.
	virtual bool IsValid() { return true; }

	virtual void Serialize(void *V, int64_t Length) {}

	// Runtime/Core/Public/Serialization/Archive.h: FArchive::SerializeBulkData.
	virtual bool SerializeBulkData(uint64_t& Size, std::function<bool(uint8_t*)>& ReadPayload, int32_t ElementSize)
	{
		return false;
	}

	virtual FArchive &operator<<(UObjectPtr &Value)
	{
		return *this;
	}

	inline FArchive &operator<<(UClassPtr &Value)
	{
		return SerializeObjectAs(Value);
	}

	inline FArchive &operator<<(UStructPtr &Value)
	{
		return SerializeObjectAs(Value);
	}

	// Runtime/CoreUObject/Public/UObject/ObjectPtr.h: an object of another type, such as an unloaded blueprint struct, reads as null.
	template <typename T>
	FArchive &SerializeObjectAs(TObjectPtr<T> &Value)
	{
		UObjectPtr Object;
		*this << Object;
		Value = Object.As<T>();
		return *this;
	}

	virtual FArchive &operator<<(FName &Value)
	{
		return *this;
	}

	template <class T1, class T2>
	friend FArchive &operator<<(FArchive &Ar, std::pair<T1, T2> &InPair)
	{
		Ar << InPair.first;
		Ar << InPair.second;

		return Ar;
	}

	template <typename T>
	friend FArchive &operator<<(FArchive &Ar, std::vector<T> &InArray)
	{
		if constexpr (sizeof(T) == 1 || TCanBulkSerialize<T>::Value)
		{
			return Ar.BulkSerializeArray(InArray);
		}

		int32_t ArrayNum;
		Ar << ArrayNum;

		if (ArrayNum == 0)
		{
			InArray.clear();
			return Ar;
		}

		Ar.CheckCount(ArrayNum);
		InArray.resize(ArrayNum);

		for (auto i = 0; i < InArray.size(); i++)
			Ar << InArray[i];

		return Ar;
	}

	template <typename T>
	__forceinline FArchive &BulkSerializeArray(std::vector<T> &InArray)
	{
		int32_t ArrayNum;
		*this << ArrayNum;

		if (ArrayNum == 0)
		{
			InArray.clear();
			return *this;
		}

		return BulkSerializeArray(InArray, ArrayNum);
	}

	template <typename T>
	FArchive &BulkSerializeArray(std::vector<T> &InArray, int32_t Count)
	{
		CheckCount(Count, sizeof(T));
		InArray.resize(Count);

		this->Serialize(InArray.data(), Count * sizeof(T));

		return *this;
	}

	template <typename T>
	__forceinline void BulkSerialize(void *V) // the idea here is to save time by reducing the amount of serialization operations done, but a few conditions have to be met before using this. i would just avoid this for now
	{
		Serialize(V, sizeof(T));
	}

	friend FArchive &operator<<(FArchive &Ar, std::string &InString);
	friend FArchive &operator<<(FArchive &Ar, int32_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, uint32_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, uint64_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, int64_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, uint8_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, int8_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, uint16_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, float &InNum);
	friend FArchive &operator<<(FArchive &Ar, double &InNum);
	friend FArchive &operator<<(FArchive &Ar, int16_t &InNum);
	friend FArchive &operator<<(FArchive &Ar, bool &InBool);

	virtual void Seek(int64_t InPos) {}

	virtual void *Data() { return nullptr; }

	__forceinline void SeekCur(int64_t InAdvanceCount)
	{
		Seek(Tell() + InAdvanceCount);
	}

	template <typename T>
	__forceinline void SeekCur()
	{
		SeekCur(sizeof(T));
	}

	virtual int64_t Tell()
	{
		return INDEX_NONE;
	}

	virtual int64_t TotalSize()
	{
		return INDEX_NONE;
	}

	bool CanRead(int64_t Bytes)
	{
		auto Offset = Tell();
		return Offset >= 0 && Bytes >= 0 && Bytes <= TotalSize() - Offset;
	}

	// CPakParser throws on a serialized count that the rest of the archive cannot hold, before allocating for it. No Unreal equivalent.
	void CheckCount(int64_t Count, int64_t MinElementSize = 1);

	bool ReadString(std::string& Value);

	template<typename T>
	bool ReadBulkArray(std::vector<T>& Values)
	{
		int32_t Count = 0;
		if (!CanRead(sizeof(Count)))
			return false;
		*this << Count;
		if (Count < 0 || !CanRead(int64_t(Count) * int64_t(sizeof(T))))
			return false;
		BulkSerializeArray(Values, Count);
		return true;
	}

	__forceinline bool UseUnversionedPropertySerialization()
	{
		return bUseUnversionedProperties;
	}

	__forceinline void SetUnversionedProperties(bool IsUsingUnversionedProperties)
	{
		bUseUnversionedProperties = IsUsingUnversionedProperties;
	}

	__forceinline bool IsFilterEditorOnly() const
	{
		return ArIsFilterEditorOnly;
	}

	__forceinline void SetFilterEditorOnly(bool InFilterEditorOnly)
	{
		ArIsFilterEditorOnly = InFilterEditorOnly;
	}

	__forceinline FPackageFileVersion UEVer() const
	{
		return Version;
	}

	__forceinline void SetUEVer(FPackageFileVersion InVersion)
	{
		Version = InVersion;
	}

	// Runtime/Core/Public/Serialization/Archive.h: export readers use the package's custom versions.
	FCustomVersionContainer &GetCustomVersions();

	int32_t CustomVer(const FGuid &Key);
};

export typedef TUniquePtr<FArchive> FUniqueAr;
export typedef TSharedPtr<FArchive> FSharedAr;

export inline FArchive& operator<<(FArchive& Ar, FGuid& Value)
{
	Ar.Serialize(&Value.A, sizeof(FGuid));
	return Ar;
}

export FArchive& operator<<(FArchive& Ar, FPackageFileVersion& Version);
export bool LoadNameBatch(FArchive& Ar, std::vector<std::string>& OutNames);
export std::vector<std::string> LoadNameBatch(FArchive& Ar);

export module CPakParser.Misc.BulkData;

import <cstdint>;
import CPakParser.Core;
// Runtime/CoreUObject/Private/Serialization/BulkData.cpp: FBulkData::GetCopy.
import <functional>;

export class FBulkData
{
public:

	FBulkData() = default;

	// Runtime/CoreUObject/Private/Serialization/BulkData.cpp: FBulkData::Serialize.
	bool Serialize(FArchive& Ar, int32_t ElemSize)
	{
		return Ar.SerializeBulkData(Size, ReadPayload, ElemSize);
	}

	// Runtime/CoreUObject/Private/Serialization/BulkData.cpp: FBulkData::GetCopy.
	uint64_t GetSize() const { return ReadPayload ? Size : 0; }
	bool Read(uint8_t* Data) const { return ReadPayload && ReadPayload(Data); }

private:
	uint64_t Size = 0;
	std::function<bool(uint8_t*)> ReadPayload;
};

export template<typename ElementType>
class TBulkData : public FBulkData
{
public:

	int32_t GetElementSize() const
	{
		return sizeof(ElementType);
	}

	// Runtime/CoreUObject/Public/Serialization/BulkData.h: TBulkData::Serialize.
	bool Serialize(FArchive& Ar)
	{
		return FBulkData::Serialize(Ar, GetElementSize());
	}
};

export using FByteBulkData = TBulkData<uint8_t>;

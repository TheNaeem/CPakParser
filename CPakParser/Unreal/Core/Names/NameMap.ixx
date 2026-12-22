export module CPakParser.Names.NameMap;

export import CPakParser.Names.MappedName;
import CPakParser.Core.FName;
import CPakParser.Core;

export import <string>;
import <vector>;

export class FNameMap
{
public:

	__forceinline int32_t Num() const
	{
		return NameEntries.size();
	}

	const std::string& GetName(const FMappedName& MappedName) const
	{
		static const std::string None;
		auto Idx = MappedName.GetIndex();

		if (Idx >= NameEntries.size())
			return None;

		return NameEntries[Idx];
	}

	void Serialize(FArchive& Ar, FMappedName::EType NameMapType)
	{
		NameEntries = LoadNameBatch(Ar);
		this->NameMapType = NameMapType;
	}

private:

	std::vector<std::string> NameEntries;
	FMappedName::EType NameMapType = FMappedName::EType::Global;
};

module;

#include "Core/Defines.h"
#include "parallel_hashmap/phmap.h"

export module CPakParser.Localization;

import CPakParser.Localization.Text;
import CPakParser.Map;
import CPakParser.Files.SerializableFile;
import <vector>;

export struct FLocalization : public ISerializableFile
{
	TMap<FTextId, std::string> Entries;

	void Serialize(FArchive& Ar) override;
};

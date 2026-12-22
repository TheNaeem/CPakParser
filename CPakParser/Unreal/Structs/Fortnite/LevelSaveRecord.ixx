export module CPakParser.Structs.LevelSaveRecord;

import CPakParser.Core;
import CPakParser.Core.FName;
// CPakParser reports invalid serialized data with exceptions. No Unreal equivalent.
import <stdexcept>;
import <string>;

// FortniteGame ELevelSaveRecordVersion, from the mappings. Only the versions that change the header are listed.
export enum class ELevelSaveRecordVersion : int16_t
{
	AddedIslandTemplateId = 14,
	SwitchingToCoreSerialization = 21,
	AddedNavmeshRequired = 22,
	AddedLevelInstance = 25,
	AddedCreationVkSemanticVersion = 41,
	AddedRealEstatePlotTemplateId = 42,
};

// FortniteGame ULevelSaveRecord writes this before its properties. No public Unreal source, so this follows CUE4Parse's
// ULevelSaveRecord.DeserializeHeader and was checked against Fortnite 44.10 exports.
export struct FLevelSaveRecordHeader
{
	FName PackageName;
	ELevelSaveRecordVersion SaveVersion = {};
	bool bCompressed = false;
	std::string CreationVkSemanticVersion;
	std::string RealEstatePlotTemplateId; // Empty in every export checked, so its type and position come from the version name
	std::string IslandTemplateId;
	uint8_t NavmeshRequired = 0;

	friend FArchive& operator<<(FArchive& Ar, FLevelSaveRecordHeader& Header)
	{
		int16_t Version = 0;
		Ar << Header.PackageName << Version << Header.bCompressed;
		Header.SaveVersion = static_cast<ELevelSaveRecordVersion>(Version);

		// Older records store a fully custom body instead of properties.
		if (Header.SaveVersion < ELevelSaveRecordVersion::SwitchingToCoreSerialization)
			throw std::runtime_error("Unsupported level save record version " + std::to_string(Version));

		if (Header.SaveVersion >= ELevelSaveRecordVersion::AddedCreationVkSemanticVersion)
			Ar << Header.CreationVkSemanticVersion;
		if (Header.SaveVersion >= ELevelSaveRecordVersion::AddedRealEstatePlotTemplateId)
			Ar << Header.RealEstatePlotTemplateId;
		if (Header.SaveVersion >= ELevelSaveRecordVersion::AddedIslandTemplateId)
			Ar << Header.IslandTemplateId;
		if (Header.SaveVersion >= ELevelSaveRecordVersion::AddedNavmeshRequired)
			Ar << Header.NavmeshRequired;
		if (Header.SaveVersion >= ELevelSaveRecordVersion::AddedLevelInstance)
			Ar.SeekCur(1); // Unknown, always 2 in the exports checked
		return Ar;
	}
};

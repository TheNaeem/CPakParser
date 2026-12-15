export module CPakParser.IOStore.DirectoryIndex;

import <string>;
import <vector>;
import CPakParser.Core;

export struct FIoDirectoryIndexEntry
{
	uint32_t Name = ~uint32_t(0);
	uint32_t FirstChildEntry = ~uint32_t(0);
	uint32_t NextSiblingEntry = ~uint32_t(0);
	uint32_t FirstFileEntry = ~uint32_t(0);
};

export struct FIoFileIndexEntry
{
	uint32_t Name = ~uint32_t(0);
	uint32_t NextFileEntry = ~uint32_t(0);
	uint32_t UserData = 0;
};

export struct FIoDirectoryIndexResource
{
	std::string MountPoint;
	std::vector<FIoDirectoryIndexEntry> DirectoryEntries;
	std::vector<FIoFileIndexEntry> FileEntries;
	std::vector<std::string> StringTable;

	bool Read(FArchive& Ar)
	{
		if (!Ar.ReadString(MountPoint) || !Ar.ReadBulkArray(DirectoryEntries) || !Ar.ReadBulkArray(FileEntries))
			return false;

		int32_t Count = 0;
		if (!Ar.CanRead(sizeof(Count)))
			return false;
		Ar << Count;
		if (Count < 0 || !Ar.CanRead(int64_t(Count) * sizeof(int32_t)))
			return false;
		StringTable.resize(Count);
		for (auto& String : StringTable)
			if (!Ar.ReadString(String))
				return false;
		return true;
	}

	friend FArchive& operator<<(FArchive& Ar, FIoDirectoryIndexResource& DirectoryIndex)
	{
		DirectoryIndex.Read(Ar);
		return Ar;
	}
};

export module CPakParser.Files.SerializableFile;

export import CPakParser.Core;

export struct ISerializableFile
{
	virtual void Serialize(FArchive& Ar) = 0;
};
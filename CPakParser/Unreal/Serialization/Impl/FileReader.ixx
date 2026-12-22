export module CPakParser.Serialization.FileReader;

export import CPakParser.Core;
import <fstream>;

export class FFileReader : public FArchive
{
public:

	FFileReader(const char* InFilename) : FileStream(InFilename, std::ios::binary)
	{
	}

	~FFileReader()
	{
		FileStream.close();
	}

	void Seek(int64_t InPos)
	{
		FileStream.seekg(InPos, std::ios::beg);
	}

	int64_t Tell()
	{
		return FileStream.tellg();
	}

	int64_t TotalSize()
	{
		auto Pos = FileStream.tellg();
		FileStream.seekg(0, std::ios::end);

		auto Ret = FileStream.tellg();
		FileStream.seekg(Pos);

		return Ret;
	}

	bool Close()
	{
		FileStream.close();

		return !FileStream.is_open();
	}

	void Serialize(void* V, int64_t Length)
	{
		FileStream.read(static_cast<char*>(V), Length);
	}

	// Runtime/Core/Public/Serialization/Archive.h: FArchive::IsError.
	bool IsValid() override
	{
		return !!FileStream;
	}

protected:

	std::ifstream FileStream;
};

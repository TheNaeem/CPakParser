export module CPakParser.Serialization.BorrowedArchive;

import <vector>;
import "Misc/Multithreading/Lock.h";
export import CPakParser.Core;
import CPakParser.Files.Provider;
import <memory>;

export class FBorrowedArchive final
{
	friend class FPakReaderCollection;

	FArchive* Archive = nullptr;
	class FPakReaderCollection* Owner = nullptr;

	FBorrowedArchive(FArchive* InArchive, class FPakReaderCollection* InOwner);

public:

	~FBorrowedArchive();

	FBorrowedArchive(const FBorrowedArchive& Other) = delete;
	FBorrowedArchive& operator=(const FBorrowedArchive& Other) = delete;

	explicit operator bool() const;
	bool operator==(nullptr_t);
	bool operator!=(nullptr_t);
	FArchive* operator->();
	FArchive& GetArchive();
};

// Runtime/PakFile/Public/IPlatformFilePak.h: FPakFile::Readers. Shared by pak files and IoStore partitions.
export class FPakReaderCollection
{
public:

	FPakReaderCollection(std::string InPakFilePath, std::shared_ptr<IFileProvider> InProvider);
	~FPakReaderCollection();

private:

	std::shared_ptr<IFileProvider> Provider;
	std::vector<FArchive*> Readers;
	std::mutex CriticalSection;
	std::string PakFilePath;

public:

	FBorrowedArchive BorrowReader();
	void ReturnReader(FArchive* SharedReader);
};
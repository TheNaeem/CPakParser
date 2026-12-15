export module CPakParser.Packaging.LazyPackage;

import CPakParser.Core;
import CPakParser.Package.Id;

export class ULazyPackageObject : public UObject
{
	FPackageId PackageId;

public:

	ULazyPackageObject(FPackageId InPackageId) : PackageId(InPackageId)
	{
		SetFlags(RF_NeedLoad);
	}

	void Load() override
	{
		// TODO: this

		ClearFlags(RF_NeedLoad);
	}
};
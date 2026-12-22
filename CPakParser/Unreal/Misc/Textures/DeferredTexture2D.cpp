#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "parallel_hashmap/phmap.h"

import CPakParser.Texture2D;
import CPakParser.IOStore.PackageReader;
import CPakParser.Files.ExportState;

// CPakParser resolves remote texture exports on the first decode. No Unreal equivalent.
class FDeferredTexture2D final : public UTexture2D
{
public:
	FDeferredTexture2D(FIoPackageReader InReader, const std::string& InName)
		: Reader(std::move(InReader))
	{
		Name = InName;
		SetFlagsTo(RF_NeedLoad);
	}

	std::vector<uint8_t> Decode() const override
	{
		auto Texture = Resolve();
		return Texture ? Texture->Decode() : std::vector<uint8_t>{};
	}

	std::vector<uint8_t> DecodeMip(size_t MipIndex) const override
	{
		auto Texture = Resolve();
		return Texture ? Texture->DecodeMip(MipIndex) : std::vector<uint8_t>{};
	}

private:
	// CPakParser retains the resolved texture for the lifetime of this proxy. No Unreal equivalent.
	UTexture2D* Resolve() const
	{
		std::lock_guard Lock(ResolveLock);
		if (!Resolved)
		{
			// CPakParser deserializes the concrete texture on first use. No Unreal equivalent.
			auto State = FExportState::ForObject<UTexture2D>(Name);
			if (auto Package = Reader.Read(State))
				Resolved = Package->GetFirstExport().As<UTexture2D>();
		}
		return Resolved.Get();
	}

	FIoPackageReader Reader;
	mutable std::mutex ResolveLock;
	mutable TObjectPtr<UTexture2D> Resolved;
};

// CPakParser creates the deferred object only for remote packages. No Unreal equivalent.
TObjectPtr<UTexture2D> UTexture2D::CreateDeferred(FIoPackageReader Reader, const std::string& Name)
{
	return TObjectPtr<UTexture2D>(std::make_shared<FDeferredTexture2D>(std::move(Reader), Name));
}

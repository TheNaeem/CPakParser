// CPakParser uses WIC for PNG and bcdec for CPU decoding. No Unreal equivalent.
#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstring>
#include <limits>
// CPakParser allocates decode buffers for immediate overwrite. No Unreal equivalent.
#include <memory>
#include <string>
#include <vector>
#include "Dataminer/VersionConstants.h"

#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include "bcdec.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

import CPakParser.Texture2D;
import CPakParser.Core.FName;
import CPakParser.Misc.BulkData;
import CPakParser.Versions.PackageFileVersion;

// Runtime/Core/Private/Misc/PixelFormat.cpp: GPixelFormats.
static EPixelFormat FindPixelFormat(const std::string& Name)
{
	if (Name == "PF_B8G8R8A8") return PF_B8G8R8A8;
	if (Name == "PF_R8G8B8A8") return PF_R8G8B8A8;
	if (Name == "PF_G8") return PF_G8;
	if (Name == "PF_A8") return PF_A8;
	if (Name == "PF_DXT1") return PF_DXT1;
	if (Name == "PF_DXT3") return PF_DXT3;
	if (Name == "PF_DXT5") return PF_DXT5;
	if (Name == "PF_BC4") return PF_BC4;
	if (Name == "PF_BC5") return PF_BC5;
	if (Name == "PF_BC7") return PF_BC7;
	return PF_Unknown;
}

// Runtime/RenderAssets/Private/TexturePlatformData.cpp: SerializePlatformData, cooked bulk-data path.
bool FTexturePlatformData::Serialize(FArchive& Ar, int64_t End)
{
	if (Ar.UEVer().ToValue() >= UE5_0)
	{
		uint8_t bUsingDerivedData = 0;
		if (End - Ar.Tell() < 16)
			return false;
		Ar << bUsingDerivedData;
		if (bUsingDerivedData)
			return false;
		Ar.SeekCur(15);
	}

	if (End - Ar.Tell() < 3 * sizeof(int32_t))
		return false;
	Ar << SizeX << SizeY << PackedData;
	std::string FormatName;
	if (!Ar.ReadString(FormatName) || Ar.Tell() > End)
		return false;
	PixelFormat = FindPixelFormat(FormatName);

	// Runtime/RenderAssets/Private/TexturePlatformData.cpp: SerializePlatformData, cooked mip options.
	if (GetHasOptData())
	{
		if (End - Ar.Tell() < 2 * sizeof(uint32_t))
			return false;
		OptData.Serialize(Ar);
	}
	if (PackedData & BitMask_HasCpuCopy)
		return false;

	if (End - Ar.Tell() < 2 * sizeof(int32_t))
		return false;
	Ar.SeekCur<int32_t>(); // First mip in the uncooked sequence.
	int32_t NumMips = 0;
	Ar << NumMips;
	if (NumMips < 0 || NumMips > (End - Ar.Tell()) / (3 * int64_t(sizeof(int32_t))))
		return false;
	Mips.resize(NumMips);
	for (auto& Mip : Mips)
	{
		// Runtime/RenderAssets/Private/Texture2DMipMap.cpp: FTexture2DMipMap::Serialize.
		if (!Mip.Serialize(Ar) || Ar.Tell() > End)
			return false;
	}

	bool bIsVirtual = false;
	if (End - Ar.Tell() < sizeof(uint32_t))
		return false;
	Ar << bIsVirtual;
	return !bIsVirtual && !IsCubemap() && GetNumSlices() == 1
		&& PixelFormat != PF_Unknown && Ar.Tell() == End && !Mips.empty();
}

// Runtime/RenderAssets/Private/Texture.cpp: UTexture::SerializeCookedPlatformData.
void UTexture::SerializeCookedPlatformData(FArchive& Ar, bool bSerializeMipData)
{
	PlatformData = {};
	while (Ar.CanRead(2 * sizeof(uint32_t)))
	{
		FName FormatName;
		Ar << FormatName;
		if (FormatName.GetString().empty() || FormatName.GetString() == "None")
			return;

		const auto OffsetPos = Ar.Tell();
		int64_t Offset = 0;
		if (!Ar.CanRead(sizeof(Offset)))
			return;
		Ar << Offset;
		// Runtime/RenderAssets/Private/Texture.cpp: bound the relative cooked format skip.
		if (Offset < int64_t(sizeof(Offset)) || Offset > Ar.TotalSize() - OffsetPos)
			return;
		const auto End = OffsetPos + Offset;

		if (bSerializeMipData && PlatformData.Mips.empty() && FindPixelFormat(FormatName.GetString()) != PF_Unknown)
		{
			FTexturePlatformData Candidate;
			// Runtime/RenderAssets/Private/Texture.cpp: mip data is enabled by the enclosing gate.
			if (Candidate.Serialize(Ar, End))
				PlatformData = std::move(Candidate);
		}
		Ar.Seek(End);
	}
}

// Runtime/RenderAssets/Private/TexturePlatformData.cpp: FTexturePlatformData::TryLoadMipsWithSizes.
std::vector<uint8_t> UTexture2D::Decode() const
{
	for (size_t Index = 0; Index < PlatformData.Mips.size(); ++Index)
	{
		if (PlatformData.Mips[Index].BulkData.GetSize())
			return DecodeMip(Index);
	}
	return {};
}

// CPakParser encodes a single in-memory image using WIC. No Unreal equivalent.
static std::vector<uint8_t> EncodePng(uint32_t Width, uint32_t Height, GUID Format, uint32_t Stride,
	uint8_t* Pixels, UINT PixelBytes)
{
	const HRESULT Init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (FAILED(Init) && Init != RPC_E_CHANGED_MODE)
		return {};
	struct FComScope
	{
		bool bInitialized;
		~FComScope() { if (bInitialized) CoUninitialize(); }
	} ComScope{ SUCCEEDED(Init) };

	using Microsoft::WRL::ComPtr;
	ComPtr<IWICImagingFactory> Factory;
	ComPtr<IStream> Stream;
	ComPtr<IWICBitmapEncoder> Encoder;
	ComPtr<IWICBitmapFrameEncode> Frame;
	auto PixelFormat = Format;
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(Factory.GetAddressOf())))
		|| FAILED(CreateStreamOnHGlobal(nullptr, TRUE, Stream.GetAddressOf()))
		|| FAILED(Factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, Encoder.GetAddressOf()))
		|| FAILED(Encoder->Initialize(Stream.Get(), WICBitmapEncoderNoCache))
		|| FAILED(Encoder->CreateNewFrame(Frame.GetAddressOf(), nullptr))
		|| FAILED(Frame->Initialize(nullptr))
		|| FAILED(Frame->SetSize(Width, Height))
		|| FAILED(Frame->SetPixelFormat(&PixelFormat))
		|| PixelFormat != Format
		// CPakParser passes WIC the filled byte range. No Unreal equivalent.
		|| FAILED(Frame->WritePixels(Height, Stride, PixelBytes, Pixels))
		|| FAILED(Frame->Commit())
		|| FAILED(Encoder->Commit()))
		return {};

	STATSTG Stat{};
	LARGE_INTEGER Start{};
	if (FAILED(Stream->Stat(&Stat, STATFLAG_NONAME)) || Stat.cbSize.HighPart
		|| FAILED(Stream->Seek(Start, STREAM_SEEK_SET, nullptr)))
		return {};
	std::vector<uint8_t> Png(Stat.cbSize.LowPart);
	ULONG BytesRead = 0;
	if (FAILED(Stream->Read(Png.data(), Stat.cbSize.LowPart, &BytesRead)) || BytesRead != Png.size())
		return {};
	return Png;
}

// Runtime/Core/Private/Misc/PixelFormat.cpp: GPixelFormats. Decode one cooked mip to CPU pixels.
std::vector<uint8_t> UTexture2D::DecodeMip(size_t MipIndex) const
{
	if (MipIndex >= PlatformData.Mips.size())
		return {};
	const auto& Mip = PlatformData.Mips[MipIndex];
	if (!Mip.BulkData.GetSize() || Mip.SizeZ != 1)
		return {};

	const auto Width = static_cast<uint32_t>(Mip.SizeX);
	const auto Height = static_cast<uint32_t>(Mip.SizeY);
	const auto Format = PlatformData.PixelFormat;
	using FBlockDecoder = void(*)(const void*, void*, int);
	FBlockDecoder DecodeBlock = nullptr;
	uint32_t BlockBytes = 16;
	uint32_t Channels = 4;
	auto OutputFormat = GUID_WICPixelFormat32bppBGRA;
	switch (Format)
	{
	// Runtime/Core/Private/Misc/PixelFormat.cpp: both color formats use the default 32-bit output.
	case PF_B8G8R8A8:
	case PF_R8G8B8A8: break;
	case PF_G8: OutputFormat = GUID_WICPixelFormat8bppGray; Channels = 1; break;
	case PF_A8: Channels = 1; break;
	case PF_DXT1: DecodeBlock = bcdec_bc1; BlockBytes = 8; break;
	case PF_DXT3: DecodeBlock = bcdec_bc2; break;
	case PF_DXT5: DecodeBlock = bcdec_bc3; break;
	case PF_BC4: DecodeBlock = bcdec_bc4; BlockBytes = 8; Channels = 1; OutputFormat = GUID_WICPixelFormat8bppGray; break;
	case PF_BC5: DecodeBlock = bcdec_bc5; Channels = 2; break;
	case PF_BC7: DecodeBlock = bcdec_bc7; break;
	default: return {};
	}

	const auto BlocksX = (Width + 3) / 4;
	const auto BlocksY = (Height + 3) / 4;
	const auto InputBytes = DecodeBlock ? uint64_t(BlocksX) * BlocksY * BlockBytes : uint64_t(Width) * Height * Channels;
	const auto OutputChannels = (Format == PF_BC5 || Format == PF_A8) ? 4 : Channels;
	if (InputBytes != Mip.BulkData.GetSize()
		|| uint64_t(Width) * Height > std::numeric_limits<UINT>::max() / OutputChannels)
		return {};
	// CPakParser writes every byte of these buffers before handing them to WIC. No Unreal equivalent.
	const auto Stride = Width * OutputChannels;
	const auto PixelBytes = Stride * Height;
	auto Input = std::make_unique_for_overwrite<uint8_t[]>(InputBytes);
	if (!Mip.BulkData.Read(Input.get()))
		return {};

	// CPakParser provides BGRA pixels to the WIC PNG encoder. No Unreal equivalent.
	if (Format == PF_R8G8B8A8)
	{
		for (size_t Index = 0; Index < InputBytes; Index += 4)
			std::swap(Input[Index], Input[Index + 2]);
	}
	if (!DecodeBlock && Format != PF_A8)
		return EncodePng(Width, Height, OutputFormat, Stride, Input.get(), PixelBytes);

	// CPakParser expands the alpha-only format to BGRA with zero RGB. No Unreal equivalent.
	auto Pixels = std::make_unique_for_overwrite<uint8_t[]>(PixelBytes);
	if (Format == PF_A8)
	{
		for (size_t Index = 0; Index < InputBytes; ++Index)
		{
			auto* Pixel = Pixels.get() + Index * 4;
			Pixel[0] = Pixel[1] = Pixel[2] = 0;
			Pixel[3] = Input[Index];
		}
		return EncodePng(Width, Height, OutputFormat, Stride, Pixels.get(), PixelBytes);
	}

	// Runtime/Core/Private/Misc/PixelFormat.cpp: BC block sizes. Clip edge blocks to the mip dimensions.
	const uint8_t* Block = Input.get();
	alignas(uint64_t) uint8_t Decoded[4 * 4 * 4];
	for (uint32_t Y = 0; Y < Height; Y += 4)
	{
		for (uint32_t X = 0; X < Width; X += 4, Block += BlockBytes)
		{
			DecodeBlock(Block, Decoded, 4 * Channels);
			for (uint32_t Row = 0; Row < std::min(4u, Height - Y); ++Row)
			{
				const auto Count = std::min(4u, Width - X);
				const auto* Source = Decoded + Row * 4 * Channels;
				auto* Dest = Pixels.get() + uint64_t(Y + Row) * Stride + X * OutputChannels;
				if (Format == PF_BC5)
				{
					for (uint32_t Col = 0; Col < Count; ++Col)
					{
						// CPakParser expands BC5 to BGRA with zero blue. No Unreal equivalent.
						Dest[Col * 4] = 0;
						Dest[Col * 4 + 2] = Source[Col * 2];
						Dest[Col * 4 + 1] = Source[Col * 2 + 1];
						Dest[Col * 4 + 3] = 255;
					}
				}
				else if (Channels == 1)
					std::memcpy(Dest, Source, Count * Channels);
				else
				{
					for (uint32_t Col = 0; Col < Count; ++Col)
					{
						Dest[Col * 4] = Source[Col * 4 + 2];
						Dest[Col * 4 + 1] = Source[Col * 4 + 1];
						Dest[Col * 4 + 2] = Source[Col * 4];
						Dest[Col * 4 + 3] = Source[Col * 4 + 3];
					}
				}
			}
		}
	}
	// CPakParser passes WIC the filled byte range. No Unreal equivalent.
	return EncodePng(Width, Height, OutputFormat, Stride, Pixels.get(), PixelBytes);
}

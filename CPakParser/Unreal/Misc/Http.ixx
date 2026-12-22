module;
#include <cstdint>
#include <span>
#include <string>

export module CPakParser.Http;

// CPakParser HTTP downloads into caller-owned memory. No Unreal equivalent.
export class FHttp
{
public:

	static bool IsValidBaseUrl(const std::string& Url);

	// Fails unless the response fills Out exactly.
	static bool Get(const std::string& Url, std::span<uint8_t> Out);

	// Reads Out.size() bytes at Offset from a resource that is TotalSize bytes long.
	static bool GetRange(const std::string& Url, std::span<uint8_t> Out, uint64_t Offset, uint64_t TotalSize);
};

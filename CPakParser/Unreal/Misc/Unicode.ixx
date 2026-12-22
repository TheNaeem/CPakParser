module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <string>
#include <string_view>

// CPakParser keeps every string as UTF-8. No Unreal equivalent.
export module CPakParser.Unicode;

export struct FUnicode
{
	static std::string ToUtf8(std::wstring_view Wide)
	{
		const auto Length = static_cast<int>(Wide.size());
		std::string Utf8(WideCharToMultiByte(CP_UTF8, 0, Wide.data(), Length, nullptr, 0, nullptr, nullptr), '\0');
		WideCharToMultiByte(CP_UTF8, 0, Wide.data(), Length, Utf8.data(), static_cast<int>(Utf8.size()), nullptr, nullptr);
		return Utf8;
	}

	static std::wstring FromUtf8(std::string_view Utf8)
	{
		std::wstring Wide(Utf8.size(), L'\0'); // UTF-16 never needs more units than UTF-8 has bytes
		Wide.resize(MultiByteToWideChar(CP_UTF8, 0, Utf8.data(), static_cast<int>(Utf8.size()), Wide.data(), static_cast<int>(Wide.size())));
		return Wide;
	}
};

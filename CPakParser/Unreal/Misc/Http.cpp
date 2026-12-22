module;
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <cpr/session.h>
#include <chrono>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

// Windows dependencies of static libcurl.
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "secur32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "normaliz.lib")

module CPakParser.Http;
import CPakParser.Logging;

// CPakParser accepts HTTPS roots, and plain HTTP only from this machine for testing. No Unreal equivalent.
bool FHttp::IsValidBaseUrl(const std::string& Url)
{
	if (Url.find_first_of("?#") != std::string::npos)
		return false;

	std::unique_ptr<CURLU, decltype(&curl_url_cleanup)> Parsed(curl_url(), curl_url_cleanup);
	if (!Parsed || curl_url_set(Parsed.get(), CURLUPART_URL, Url.c_str(), CURLU_DISALLOW_USER) != CURLUE_OK)
		return false;
	if (Url.starts_with("https://"))
		return true;

	char* Host = nullptr;
	if (!Url.starts_with("http://") || curl_url_get(Parsed.get(), CURLUPART_HOST, &Host, 0) != CURLUE_OK)
		return false;
	const bool bLocal = std::string_view(Host) == "localhost" || std::string_view(Host) == "127.0.0.1";
	curl_free(Host);
	return bLocal;
}

// CPakParser keeps one session per thread so its connection is reused. No Unreal equivalent.
struct FHttpSession final : cpr::Session
{
	FHttpSession()
	{
		SetRedirect(cpr::Redirect{ false });
		SetConnectTimeout(cpr::ConnectTimeout{ std::chrono::seconds(5) });
		SetLowSpeed(cpr::LowSpeed{ 1, std::chrono::seconds(10) });
		SetAcceptEncoding(cpr::AcceptEncoding{ cpr::AcceptEncodingMethods::disabled });
		GetHeader()["Accept-Encoding"] = "identity"; // Hashes cover the stored bytes
		curl_easy_setopt(GetCurlHolder()->handle, CURLOPT_BUFFERSIZE, 256L << 10); // Fewer receive calls than the 16 KB default
	}
};
static thread_local FHttpSession Session;

// CPakParser streams the body straight into Out. No Unreal equivalent.
static bool Download(const std::string& Url, std::span<uint8_t> Out, long ExpectedStatus)
{
	Session.SetUrl(cpr::Url{ Url });
	const auto Response = Session.Download(cpr::WriteCallback{ [&Out](std::string_view Bytes, intptr_t)
	{
		if (Bytes.size() > Out.size())
			return false;
		std::memcpy(Out.data(), Bytes.data(), Bytes.size());
		Out = Out.subspan(Bytes.size());
		return true;
	} });

	if (!Response.error && Response.status_code == ExpectedStatus && Out.empty())
		return true;
	LogWarn("Download failed with status %ld: %s %s", Response.status_code, Url.c_str(), Response.error.message.c_str());
	return false;
}

bool FHttp::Get(const std::string& Url, std::span<uint8_t> Out)
{
	Session.GetHeader().erase("Range");
	return Download(Url, Out, 200);
}

// Runtime/Experimental/IoStore/OnDemand/Private/OnDemandContentInstaller.cpp: partition byte ranges.
bool FHttp::GetRange(const std::string& Url, std::span<uint8_t> Out, uint64_t Offset, uint64_t TotalSize)
{
	if (Out.empty() || Offset > TotalSize || Out.size() > TotalSize - Offset)
		return false;

	const auto Range = std::to_string(Offset) + "-" + std::to_string(Offset + Out.size() - 1);
	Session.GetHeader()["Range"] = "bytes=" + Range;
	if (!Download(Url, Out, 206))
		return false;

	// A 206 only counts if the server returned the range that was asked for.
	curl_header* Header = nullptr;
	return curl_easy_header(Session.GetCurlHolder()->handle, "Content-Range", 0, CURLH_HEADER, -1, &Header) == CURLHE_OK
		&& Header->value == "bytes " + Range + "/" + std::to_string(TotalSize);
}

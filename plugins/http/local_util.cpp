#include "local_util.hpp"


const wchar_t* GetMsg(int MsgId)
{
	return PsInfo.GetMsg(&MainGuid, MsgId);
}

intptr_t BasicErrorMessage(std::initializer_list<const wchar_t*> items, int buttonsCount)
{
	return PsInfo.Message(&MainGuid, NULL, FMSG_WARNING, L"Error", items.begin(), items.size(), buttonsCount);
}

std::string WideCharToMultiByte(const wchar_t* unicode, uint32_t codePage)
{
	int requiredSize = WideCharToMultiByte(codePage, 0, unicode, -1, {}, 0, {}, {});
	std::string str;
	str.resize(requiredSize - 1); // don't include the null character
	WideCharToMultiByte(codePage, 0, unicode, -1, str.data(), requiredSize, {}, {});
	return str;
}

std::string WideCharToMultiByte(const string& unicode, uint32_t codePage)
{
	return WideCharToMultiByte(unicode.c_str(), codePage);
}

string MultiByteToWideChar(const char* ansi, uint32_t codePage)
{
	int requiredSize = MultiByteToWideChar(codePage, 0, ansi, -1, NULL, 0); // get the required size
	string wideStr;
	wideStr.resize(requiredSize - 1);  // don't include the null character
	MultiByteToWideChar(codePage, 0, ansi, requiredSize, wideStr.data(), requiredSize);
	return wideStr;
}

string MultiByteToWideChar(const std::string& ansi, uint32_t codePage)
{
	return MultiByteToWideChar(ansi.c_str(), codePage);
}

void LocalFreeDeleter::operator()(wchar_t* p) const
{
	if (p) LocalFree(p);
}

WinErrorPtr LastWinAPIError()
{
	DWORD errorCode = GetLastError();
	LPWSTR errorMessage = NULL;
	FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER, NULL, errorCode, 0, (LPWSTR)&errorMessage, 0, NULL);
	if (errorMessage != NULL)
		errorMessage[lstrlenW(errorMessage) - 2] = L'\0';  // get rid of \r\n
	return WinErrorPtr(errorMessage);
}

const wchar_t* NullToEmpty(const wchar_t* Str)
{
	return Str? Str : L"";
}

bool GetTempPathWithExtension(wchar_t* buffer, size_t bufferChars, const wchar_t* extension, const wchar_t* prefixString)
{
	wchar_t dirPath[MAX_PATH + 1]{};
	{
		PluginSettings settings(MainGuid, PsInfo.SettingsControl);
		const wchar_t* dldPath = settings.Get(0, L"DownloadsPath", nullptr);
		std::filesystem::create_directories(dldPath);
		wcsncpy_s(dirPath, dldPath, MAX_PATH);
	}
	size_t dirLen = wcsnlen_s(dirPath, MAX_PATH);
	if (dirLen == 0)
	{
		if (GetTempPath2W(MAX_PATH, dirPath) == 0)
			return false;
	}

	if (GetTempFileNameW(dirPath, prefixString, 0, buffer) == 0)
		return false;
	DeleteFileW(buffer);
	size_t occupiedSize = wcsnlen_s(buffer, MAX_PATH);
	wcscpy_s(buffer + occupiedSize, bufferChars - occupiedSize, extension);
	return true;
}

bool check_control(unsigned const ControlState, unsigned const Mask)
{
	constexpr auto ValidMask = any_ctrl_pressed | any_alt_pressed | any_shift_pressed;

	const auto FilteredControlState = ControlState & ValidMask;
	const auto OtherKeys = ValidMask & ~Mask;

	return ((FilteredControlState & Mask) || !Mask) && !(FilteredControlState & OtherKeys);
};

bool isValidJSON(const std::string& i)
{
	try
	{
		auto j = nlohmann::json::parse(i);
		return true;
	}
	catch (const nlohmann::json::parse_error& e)
	{
		// parsing failed, invalid JSON
		return false;
	}
}

std::vector<std::pair<std::string, std::string>> GetAllHeaders(CURL* curl)
{
	curl_header* prev = nullptr;
	curl_header* h;
	std::vector<std::pair<std::string, std::string>> headers;
	while ((h = curl_easy_nextheader(curl, CURLH_HEADER, -1, prev)))
	{
		headers.push_back({ h->name, h->value });
		prev = h;
	}
	return headers;
}

std::string GetInfoBuffer(CURL* curl)
{
	std::string buffer;
	long httpCode = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
	buffer += std::format("Status code: {}\n", httpCode);

	buffer += "\n--------------\n\n";

	char* destinationIp;
	curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &destinationIp);
	buffer += std::format("Destination IP: {}\n", destinationIp);

	long port;
	curl_easy_getinfo(curl, CURLINFO_PRIMARY_PORT, &port);
	buffer += std::format("Destination port: {}\n", port);

	char* effectiveUrl;
	curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effectiveUrl);
	buffer += std::format("Effective URL: {}\n", effectiveUrl);

	buffer += "\n--------------\n\n";

	for (const auto& [name, value] : GetAllHeaders(curl))
	{
		buffer += name + ": " + value + "\n";
	}
	return buffer;
}

bool HasHTTPPrefix(const wchar_t* str, size_t strSize)
{
	static string prefixes[] = { L"http://", L"https://" };
	for (const string& prefix : prefixes)
	{
		if (strSize == -1)
			strSize = wcsnlen_s(str, 2048);

		size_t sizeToCheck = std::min(strSize, prefix.size());
		if (wcsncmp(str, prefix.c_str(), sizeToCheck) == 0)
			return true;
	}
	return false;
}

bool IsHexadecimal(wchar_t c)
{
	bool digit = c >= L'0' && c <= L'9';
	bool lower = c >= L'a' && c <= L'f';
	bool upper = c >= L'A' && c <= L'F';
	return digit || upper || lower;
};

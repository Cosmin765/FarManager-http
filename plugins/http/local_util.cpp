#include "local_util.hpp"


const wchar_t* GetMsg(int MsgId)
{
	return PsInfo.GetMsg(&MainGuid, MsgId);
}


intptr_t BasicErrorMessage(std::initializer_list<const wchar_t*> items, int buttonsCount)
{
	return PsInfo.Message(&MainGuid, NULL, FMSG_WARNING, L"Error", items.begin(), items.size(), buttonsCount);
}


size_t WideCharToMultiByteSize(const wchar_t* wideStr, int32_t wideStrLen, uint32_t codePage)
{
	return WideCharToMultiByte(codePage, 0, wideStr, wideStrLen, {}, 0, {}, {});
}


size_t MultiByteToWideCharSize(const char* multiByte, int32_t multiByteLen, uint32_t codePage)
{
	return MultiByteToWideChar(codePage, 0, multiByte, multiByteLen, NULL, 0);
}


std::string WideCharToMultiByte(const wchar_t* wideStr, int32_t wideStrLen, uint32_t codePage)
{
	int requiredSize = WideCharToMultiByteSize(wideStr, wideStrLen, codePage);
	std::string multiByte;
	multiByte.resize(requiredSize);
	WideCharToMultiByte(codePage, 0, wideStr, wideStrLen, multiByte.data(), requiredSize, {}, {});
	return multiByte;
}


std::string WideCharToMultiByte(const string& wideStr, uint32_t codePage)
{
	return WideCharToMultiByte(wideStr.c_str(), wideStr.size(), codePage);
}


string MultiByteToWideChar(const char* multiByte, int32_t multiByteLen, uint32_t codePage)
{
	int requiredSize = MultiByteToWideCharSize(multiByte, multiByteLen, codePage); // get the required size
	string wideStr;
	wideStr.resize(requiredSize);
	MultiByteToWideChar(codePage, 0, multiByte, multiByteLen, wideStr.data(), requiredSize);
	return wideStr;
}


string MultiByteToWideChar(const std::string& multiByte, uint32_t codePage)
{
	return MultiByteToWideChar(multiByte.c_str(), multiByte.size(), codePage);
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


bool IsValidJSON(const std::string& i)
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


bool IsHexadecimal(wchar_t c)
{
	bool digit = c >= L'0' && c <= L'9';
	bool lower = c >= L'a' && c <= L'f';
	bool upper = c >= L'A' && c <= L'F';
	return digit || upper || lower;
};

#pragma once

#include "headers.hpp"

extern PluginStartupInfo PsInfo;
extern FarStandardFunctions FSF;

const wchar_t* GetMsg(int MsgId);

intptr_t BasicErrorMessage(std::initializer_list<const wchar_t*> items, int buttonsCount = 1);

std::string WideCharToMultiByte(const wchar_t* unicode, uint32_t codePage = CP_UTF8);

std::string WideCharToMultiByte(const string& unicode, uint32_t codePage = CP_UTF8);

string MultiByteToWideChar(const char* ansi, uint32_t codePage = CP_UTF8);

string MultiByteToWideChar(const std::string& ansi, uint32_t codePage = CP_UTF8);

struct LocalFreeDeleter
{
	void operator()(wchar_t* p) const;
};
using WinErrorPtr = std::unique_ptr<wchar_t, LocalFreeDeleter>;

// get the string representation of the last WinAPI error
WinErrorPtr LastWinAPIError();

const wchar_t* NullToEmpty(const wchar_t* Str);

bool GetTempPathWithExtension(wchar_t* buffer, size_t bufferChars, const wchar_t* extension, const wchar_t* prefixString = L"HTTPFAR");

static constexpr auto
	none_pressed = 0,
	any_ctrl_pressed = LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED,
	any_alt_pressed = LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED,
	any_shift_pressed = SHIFT_PRESSED;

bool check_control(unsigned const ControlState, unsigned const Mask);

bool isValidJSON(const std::string& i);

std::vector<std::pair<std::string, std::string>> GetAllHeaders(CURL* curl);

std::string GetInfoBuffer(CURL* curl);

bool HasHTTPPrefix(const wchar_t* str, size_t strSize = -1);

bool IsHexadecimal(wchar_t c);

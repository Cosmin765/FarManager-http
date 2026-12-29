#pragma once

#include "headers.hpp"

const wchar_t* GetMsg(int MsgId);

intptr_t BasicErrorMessage(std::initializer_list<const wchar_t*> items, int buttonsCount = 1);

size_t WideCharToMultiByteSize(const wchar_t* wideStr, int32_t wideStrLen = -1, uint32_t codePage = CP_UTF8);

size_t MultiByteToWideCharSize(const char* multiByte, int32_t multiByteLen, uint32_t codePage);

std::string WideCharToMultiByte(const wchar_t* wideStr, int32_t wideStrLen = -1, uint32_t codePage = CP_UTF8);

std::string WideCharToMultiByte(const string& wideStr, uint32_t codePage = CP_UTF8);

string MultiByteToWideChar(const char* multiByte, int32_t multiByteLen = -1, uint32_t codePage = CP_UTF8);

string MultiByteToWideChar(const std::string& multiByte, uint32_t codePage = CP_UTF8);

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

bool IsValidJSON(const std::string& i);

bool IsHexadecimal(wchar_t c);

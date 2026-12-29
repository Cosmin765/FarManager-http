#pragma once

#include "headers.hpp"

class FileBuffer
{
public:
	virtual	std::optional<string_view> GetLineString(intptr_t lineNo, bool includeEOL = false) = 0;
	virtual intptr_t GetCurrentLineNo() = 0;
	virtual intptr_t GetCurrentLinePosition() = 0;
	virtual intptr_t GetLinesCount() = 0;
	virtual void SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height = 1) = 0;
	virtual void SetPosition(intptr_t lineNo, intptr_t pos) = 0;
	virtual std::optional<std::pair<intptr_t, intptr_t>> GetSelection(intptr_t lineNo) = 0;
	virtual ~FileBuffer() {}
};

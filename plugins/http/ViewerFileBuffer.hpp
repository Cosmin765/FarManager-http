#pragma once

#include "FileBuffer.hpp"
#include "local_util.hpp"


struct LineInfo
{
	size_t LineNo;
	size_t StartBytePos;  // file on disk, in bytes
	size_t LengthBytes;  // file on disk, in bytes - includes the EOL
	size_t StartCharPos;  // decoded, in characters
	size_t LengthChars;  // decoded, in characters - includes the EOL
	const wchar_t* EOL;
};


struct Selection
{
	intptr_t lineNo;
	intptr_t start = -1;
	intptr_t end;
};


class ViewerFileBuffer : public FileBuffer
{
public:
	ViewerFileBuffer();
	void SetViewerId(intptr_t viewerId);

	virtual	std::optional<string> GetLineString(intptr_t lineNo, bool includeEOL = false) override final;
	virtual intptr_t GetCurrentLineNo() override final;
	virtual intptr_t GetCurrentLinePosition() override final;
	virtual void SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height = 1) override final;
	virtual void SetPosition(intptr_t lineNo, intptr_t pos) override final;
	virtual std::optional<std::pair<intptr_t, intptr_t>> GetSelection(intptr_t lineNo) override final;
	virtual ~ViewerFileBuffer() override final;

private:
	const std::byte* MappedFile();
	const string& Filename();
	void MapFile();
	void MapFree();
	string DecodeBuffer(size_t start, size_t end = string::npos);  // decodes the buffer using the codepage of the viewer
	const ViewerInfo& GetViewerInfo();
	// TODO: take into account streaming, for better performance
	const std::vector<LineInfo>& GetLineInfos();
	void ResetState();

private:
	intptr_t viewerId;
	string _filename;

	// memory-map handles
	HANDLE _hFile = INVALID_HANDLE_VALUE;
	HANDLE _hMap = NULL;
	const std::byte* _ptr = nullptr;

	ViewerInfo _viewerInfo;
	ViewerSelect viewerSelect;
	ViewerSetPosition vsp;

	intptr_t currentLineNo = 0;
	intptr_t currentLinePos = 0;

	std::vector<LineInfo> _lineInfos;
	Selection lastSelection;
};

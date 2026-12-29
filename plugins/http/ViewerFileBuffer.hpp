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
	intptr_t lineNo = -1;
	intptr_t start = -1;
	intptr_t end = -1;
};


struct ViewerData
{
	intptr_t currentLineNo = 0;
	intptr_t currentLinePos = 0;
	Selection lastSelection;
	std::vector<LineInfo> _lineInfos;
	string _filename;

	// memory-map handles
	HANDLE _hFile = INVALID_HANDLE_VALUE;
	HANDLE _hMap = NULL;
	const std::byte* _ptr = nullptr;
};


class ViewerFileBuffer : public FileBuffer
{
public:
	ViewerFileBuffer();
	void SetViewerId(intptr_t viewerId);

	virtual	std::optional<string_view> GetLineString(intptr_t lineNo, bool includeEOL = false) override final;
	virtual intptr_t GetCurrentLineNo() override final;
	virtual intptr_t GetCurrentLinePosition() override final;
	virtual intptr_t GetLinesCount() override final;
	virtual void SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height = 1) override final;
	virtual void SetPosition(intptr_t lineNo, intptr_t pos) override final;
	virtual std::optional<std::pair<intptr_t, intptr_t>> GetSelection(intptr_t lineNo) override final;
	virtual ~ViewerFileBuffer() override final;

	void RemoveViewerData(intptr_t viewerId);

private:
	const std::byte* MappedFile();
	const string& Filename();
	void MapFile(ViewerData& viewerData);
	void MapFree(ViewerData& viewerData);
	string DecodeBuffer(size_t start, size_t end = string::npos);  // decodes the buffer using the codepage of the viewer
	size_t DecodedBufferSize(size_t start, size_t end = string::npos);  // only gets the required size in chars needed for the decoded buffer
	const ViewerInfo& GetViewerInfo();
	const std::vector<LineInfo>& GetLineInfos();
	void IndexCurrentFile();
	ViewerData* GetViewerData(intptr_t viewerId = -1);

private:
	intptr_t currentViewerId;

	ViewerInfo _viewerInfo;
	ViewerSelect viewerSelect;
	ViewerSetPosition vsp;

	string lineBuffer;

	std::unordered_map<intptr_t, ViewerData> viewerDataItems;
};

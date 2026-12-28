#include "ViewerFileBuffer.hpp"

ViewerFileBuffer::ViewerFileBuffer()
{
	_viewerInfo = { sizeof(ViewerInfo) };
	viewerSelect = { sizeof(ViewerSelect) };
	vsp = { sizeof(ViewerSetPosition) };
	viewerId = -1;
}

void ViewerFileBuffer::SetViewerId(intptr_t viewerId)
{
	if (viewerId == this->viewerId)
		return;

	// cleanup stale data
	ResetState();

	// set id
	this->viewerId = viewerId;
}


void ViewerFileBuffer::ResetState()
{
	viewerId = -1;
	_filename = {};
	MapFree();
	_lineInfos = {};
	currentLineNo = 0;
	currentLinePos = 0;
	_lineInfos = {};
	lastSelection = {};
}


std::optional<string> ViewerFileBuffer::GetLineString(intptr_t lineNo, bool includeEOL)
{
	const auto& lineInfos = GetLineInfos();
	if (lineNo < 0 || lineNo >= lineInfos.size())
		return std::nullopt;

	const auto& lineInfo = lineInfos[lineNo];

	string line = DecodeBuffer(lineInfo.StartBytePos, lineInfo.StartBytePos + lineInfo.LengthBytes);

	if (!includeEOL && lineInfo.EOL != nullptr)
	{
		line = line.substr(0, line.size() - wcslen(lineInfo.EOL));
	}

	return line;
}


intptr_t ViewerFileBuffer::GetCurrentLineNo()
{
	return currentLineNo;
}


intptr_t ViewerFileBuffer::GetCurrentLinePosition()
{
	return currentLinePos;
}


void ViewerFileBuffer::SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height)
{
	const auto& lineInfos = GetLineInfos();

	if (lineNo < 0 || lineNo > lineInfos.size())
		return;

	const auto& lineInfo = lineInfos[lineNo];

	viewerSelect.BlockStartPos = lineInfo.StartCharPos + pos;
	viewerSelect.BlockLen = width;
	PsInfo.ViewerControl(viewerId, VCTL_SELECT, {}, &viewerSelect);

	lastSelection = Selection{ .lineNo = lineNo, .start = pos, .end = pos + width };

	currentLineNo = lineNo;
	currentLinePos = width;
}


void ViewerFileBuffer::SetPosition(intptr_t lineNo, intptr_t pos)
{
	//return;
	const auto& lineInfos = GetLineInfos();

	if (lineNo < 0 || lineNo > lineInfos.size())
		return;

	const auto& lineInfo = lineInfos[lineNo];

	vsp.StartPos = lineInfo.StartCharPos;
	//PsInfo.ViewerControl(viewerId, VCTL_SETPOSITION, {}, &vsp);

	currentLineNo = lineNo;
	currentLinePos = pos;
}


std::optional<std::pair<intptr_t, intptr_t>> ViewerFileBuffer::GetSelection(intptr_t lineNo)
{
	if (lastSelection.start == -1 || lastSelection.lineNo != lineNo)
		return std::nullopt;

	return std::pair{ lastSelection.start, lastSelection.end };
}


const std::byte* ViewerFileBuffer::MappedFile()
{
	if (_ptr == nullptr)
		MapFile();

	return _ptr;
}


const string& ViewerFileBuffer::Filename()
{
	if (_filename.size() == 0)
	{
		intptr_t requiredSize = PsInfo.ViewerControl(viewerId, VCTL_GETFILENAME, {}, {});
		_filename.resize(requiredSize - 1);
		PsInfo.ViewerControl(viewerId, VCTL_GETFILENAME, requiredSize, _filename.data());
	}
	
	return _filename;
}

void ViewerFileBuffer::MapFile()
{
	_hFile = CreateFile(Filename().c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (_hFile == INVALID_HANDLE_VALUE) return;

	_hMap = CreateFileMapping(_hFile, NULL, PAGE_READONLY, 0, 0, NULL);
	if (_hMap == NULL) return;

	_ptr = (std::byte*)MapViewOfFile(_hMap, FILE_MAP_READ, 0, 0, 0);
	if (_ptr == nullptr) return;
}

void ViewerFileBuffer::MapFree()
{
	if (_ptr != nullptr)
	{
		UnmapViewOfFile(_ptr);
		_ptr = nullptr;
	}

	if (_hMap != NULL)
	{
		CloseHandle(_hMap);
		_hMap = NULL;
	}

	if (_hFile != INVALID_HANDLE_VALUE)
	{
		CloseHandle(_hFile);
		_hFile = INVALID_HANDLE_VALUE;
	}
}

string ViewerFileBuffer::DecodeBuffer(size_t start, size_t end)
{
	const auto& viewerInfo = GetViewerInfo();

	if (end > viewerInfo.FileSize)
		end = viewerInfo.FileSize;

	uint32_t codePage = viewerInfo.CurMode.CodePage;

	if (codePage == CP_UTF16LE)  // special case, because windows
	{
		return string((wchar_t*)(MappedFile() + start), (end - start) / sizeof(wchar_t));
	}
	else
	{
		return MultiByteToWideChar((char*)(MappedFile() + start), end - start, codePage);
	}
}

const ViewerInfo& ViewerFileBuffer::GetViewerInfo()
{
	PsInfo.ViewerControl(this->viewerId, VCTL_GETINFO, {}, &_viewerInfo);
	return _viewerInfo;
}

const std::vector<LineInfo>& ViewerFileBuffer::GetLineInfos()
{
	if (_lineInfos.size() == 0)
	{
		// scan the mapped file, to build the LineInfo structures

		LineInfo lineInfo;

		const ViewerInfo& viewerInfo = GetViewerInfo();

		const std::byte* base = MappedFile();
		const std::byte* start = base;
		const std::byte* end;
		int32_t diff;

		auto currentStartCharPos = [&]() -> size_t
			{
				if (_lineInfos.size() == 0)
				{
					return 0;
				}
				const auto& it = _lineInfos.back();
				return it.StartCharPos + it.LengthChars;
			};

		while (diff = start - base, diff < viewerInfo.FileSize)
		{
			end = static_cast<const std::byte*>(memchr(start, '\n', viewerInfo.FileSize - diff));

			if (end == nullptr)
			{
				// last one

				const string& line = DecodeBuffer(start - base);

				_lineInfos.emplace_back(LineInfo{
					.LineNo = _lineInfos.size(),
					.StartBytePos = static_cast<size_t>(start - base),
					.LengthBytes = static_cast<size_t>((base + viewerInfo.FileSize) - start),
					.StartCharPos = currentStartCharPos(),
					.LengthChars = line.size(),
					.EOL = nullptr,
					});
				break;
			}

			// TODO: add a function that just returns the bytes needed, without decoding
			const string& line = DecodeBuffer(start - base, end - base + 1);

			_lineInfos.emplace_back(LineInfo{
				.LineNo = _lineInfos.size(),
				.StartBytePos = static_cast<size_t>(start - base),
				.LengthBytes = static_cast<size_t>(end - start) + 1,
				.StartCharPos = currentStartCharPos(),
				.LengthChars = line.size(),
				.EOL = L"\n",
				});

			start = end + 1;
		}
	}

	return _lineInfos;
}

ViewerFileBuffer::~ViewerFileBuffer()
{
	MapFree();
}

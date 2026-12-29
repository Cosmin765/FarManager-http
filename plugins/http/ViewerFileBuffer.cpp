#include "ViewerFileBuffer.hpp"

ViewerFileBuffer::ViewerFileBuffer()
{
	_viewerInfo = { sizeof(ViewerInfo) };
	viewerSelect = { sizeof(ViewerSelect) };
	vsp = { sizeof(ViewerSetPosition) };
	currentViewerId = -1;
}

void ViewerFileBuffer::SetViewerId(intptr_t viewerId)
{
	currentViewerId = viewerId;

	if (!viewerDataItems.contains(currentViewerId))
		viewerDataItems[currentViewerId] = {};
}


void ViewerFileBuffer::RemoveViewerData(intptr_t viewerId)
{
	if (auto it = viewerDataItems.find(viewerId); it != viewerDataItems.end())
	{
		MapFree(it->second);
		viewerDataItems.erase(it);
	}
	currentViewerId = -1;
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
	return GetViewerData()->currentLineNo;
}


intptr_t ViewerFileBuffer::GetCurrentLinePosition()
{
	return GetViewerData()->currentLinePos;
}


ViewerData* ViewerFileBuffer::GetViewerData(intptr_t viewerId)
{
	if (viewerId == -1)
		viewerId = currentViewerId;

	if (auto it = viewerDataItems.find(viewerId); it != viewerDataItems.end())
	{
		return &it->second;
	}

	return nullptr;
}


void ViewerFileBuffer::SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height)
{
	const auto& lineInfos = GetLineInfos();

	if (lineNo < 0 || lineNo > lineInfos.size())
		return;

	const auto& lineInfo = lineInfos[lineNo];

	viewerSelect.BlockStartPos = lineInfo.StartCharPos + pos;
	viewerSelect.BlockLen = width;
	PsInfo.ViewerControl(currentViewerId, VCTL_SELECT, {}, &viewerSelect);

	auto& viewerData = *GetViewerData();

	viewerData.lastSelection = Selection{ .lineNo = lineNo, .start = pos, .end = pos + width };

	viewerData.currentLineNo = lineNo;
	viewerData.currentLinePos = pos + width;
}


void ViewerFileBuffer::SetPosition(intptr_t lineNo, intptr_t pos)
{
	return;  // TODO: check if we need this

	const auto& lineInfos = GetLineInfos();

	if (lineNo < 0 || lineNo > lineInfos.size())
		return;

	const auto& lineInfo = lineInfos[lineNo];

	vsp.StartPos = lineInfo.StartCharPos;
	//PsInfo.ViewerControl(viewerId, VCTL_SETPOSITION, {}, &vsp);

	auto& viewerData = *GetViewerData();

	viewerData.currentLineNo = lineNo;
	viewerData.currentLinePos = pos;
}


std::optional<std::pair<intptr_t, intptr_t>> ViewerFileBuffer::GetSelection(intptr_t lineNo)
{
	auto& viewerData = *GetViewerData();

	if (viewerData.lastSelection.start == -1 || viewerData.lastSelection.lineNo != lineNo)
		return std::nullopt;

	return std::pair{ viewerData.lastSelection.start, viewerData.lastSelection.end };
}


const std::byte* ViewerFileBuffer::MappedFile()
{
	auto& viewerData = *GetViewerData();

	if (viewerData._ptr == nullptr)
		MapFile(viewerData);

	return viewerData._ptr;
}


const string& ViewerFileBuffer::Filename()
{
	auto& viewerData = *GetViewerData();

	if (viewerData._filename.size() == 0)
	{
		intptr_t requiredSize = PsInfo.ViewerControl(currentViewerId, VCTL_GETFILENAME, {}, {});
		viewerData._filename.resize(requiredSize - 1);
		PsInfo.ViewerControl(currentViewerId, VCTL_GETFILENAME, requiredSize, viewerData._filename.data());
	}
	
	return viewerData._filename;
}


void ViewerFileBuffer::MapFile(ViewerData& viewerData)
{
	viewerData._hFile = CreateFile(Filename().c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (viewerData._hFile == INVALID_HANDLE_VALUE) return;

	viewerData._hMap = CreateFileMapping(viewerData._hFile, NULL, PAGE_READONLY, 0, 0, NULL);
	if (viewerData._hMap == NULL) return;

	viewerData._ptr = (std::byte*)MapViewOfFile(viewerData._hMap, FILE_MAP_READ, 0, 0, 0);
	if (viewerData._ptr == nullptr) return;
}


void ViewerFileBuffer::MapFree(ViewerData& viewerData)
{
	if (viewerData._ptr != nullptr)
	{
		UnmapViewOfFile(viewerData._ptr);
		viewerData._ptr = nullptr;
	}

	if (viewerData._hMap != NULL)
	{
		CloseHandle(viewerData._hMap);
		viewerData._hMap = NULL;
	}

	if (viewerData._hFile != INVALID_HANDLE_VALUE)
	{
		CloseHandle(viewerData._hFile);
		viewerData._hFile = INVALID_HANDLE_VALUE;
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


size_t ViewerFileBuffer::DecodedBufferSize(size_t start, size_t end)
{
	const auto& viewerInfo = GetViewerInfo();

	if (end > viewerInfo.FileSize)
		end = viewerInfo.FileSize;

	uint32_t codePage = viewerInfo.CurMode.CodePage;

	if (codePage == CP_UTF16LE)  // special case, because windows
	{
		return (end - start) / sizeof(wchar_t);
	}
	else
	{
		return MultiByteToWideCharSize((char*)(MappedFile() + start), end - start, codePage);
	}
}


const ViewerInfo& ViewerFileBuffer::GetViewerInfo()
{
	PsInfo.ViewerControl(currentViewerId, VCTL_GETINFO, {}, &_viewerInfo);
	return _viewerInfo;
}


const std::vector<LineInfo>& ViewerFileBuffer::GetLineInfos()
{
	auto& viewerData = *GetViewerData();

	if (viewerData._lineInfos.size() == 0)
	{
		// scan the mapped file, to build the LineInfo structures

		const ViewerInfo& viewerInfo = GetViewerInfo();

		const std::byte* base = MappedFile();
		const std::byte* start = base;
		const std::byte* end;
		int32_t diff;

		auto currentStartCharPos = [&]() -> size_t
			{
				if (viewerData._lineInfos.size() == 0)
				{
					return 0;
				}
				const auto& it = viewerData._lineInfos.back();
				return it.StartCharPos + it.LengthChars;
			};

		while (diff = start - base, diff < viewerInfo.FileSize)
		{
			end = static_cast<const std::byte*>(memchr(start, '\n', viewerInfo.FileSize - diff));

			if (end == nullptr)
			{
				// last one
				viewerData._lineInfos.emplace_back(LineInfo{
					.LineNo = viewerData._lineInfos.size(),
					.StartBytePos = static_cast<size_t>(start - base),
					.LengthBytes = static_cast<size_t>((base + viewerInfo.FileSize) - start),
					.StartCharPos = currentStartCharPos(),
					.LengthChars = DecodedBufferSize(start - base),
					.EOL = nullptr,
					});
				break;
			}

			viewerData._lineInfos.emplace_back(LineInfo{
				.LineNo = viewerData._lineInfos.size(),
				.StartBytePos = static_cast<size_t>(start - base),
				.LengthBytes = static_cast<size_t>(end - start) + 1,
				.StartCharPos = currentStartCharPos(),
				.LengthChars = DecodedBufferSize(start - base, end - base + 1),
				.EOL = L"\n",
				});

			start = end + 1;
		}
	}

	return viewerData._lineInfos;
}


ViewerFileBuffer::~ViewerFileBuffer()
{
	for (auto& [_, viewerData] : viewerDataItems)
		MapFree(viewerData);
}

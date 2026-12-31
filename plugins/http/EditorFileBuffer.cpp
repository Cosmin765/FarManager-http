#include "EditorFileBuffer.hpp"


EditorFileBuffer::EditorFileBuffer()
{
	egs = { .StructSize = sizeof(EditorGetString), .StringNumber = -1 };
	editorInfo = { .StructSize = sizeof(EditorInfo) };
	editorSelect = { .StructSize = sizeof(EditorSelect), .BlockType = BTYPE_STREAM };
	esp = {
		.StructSize = sizeof(EditorSetPosition),
		.CurTabPos = -1,
		.TopScreenLine = -1,
		.LeftPos = -1,
		.Overtype = -1
	};
	editorId = -1;
}


void EditorFileBuffer::SetEditorId(intptr_t editorId)
{
	this->editorId = editorId;
}


std::optional<string_view> EditorFileBuffer::GetLineString(intptr_t lineNo, bool includeEOL)
{
	egs.StringNumber = lineNo;

	if (!PsInfo.EditorControl(editorId, ECTL_GETSTRING, NULL, &egs))
	{
		return std::nullopt;
	}

	if (!egs.StringText)
	{
		return std::nullopt;
	}

	if (includeEOL)
	{
		lineBuffer = {};
		lineBuffer.reserve(egs.StringLength + wcslen(egs.StringEOL));
		lineBuffer = concat(lineBuffer, egs.StringText);
		lineBuffer = concat(lineBuffer, egs.StringEOL);
		return lineBuffer;
	}
	else
	{
		return string_view(egs.StringText, egs.StringLength);
	}
}


intptr_t EditorFileBuffer::GetCurrentLineNo()
{
	PsInfo.EditorControl(editorId, ECTL_GETINFO, {}, &editorInfo);
	return editorInfo.CurLine;
}


intptr_t EditorFileBuffer::GetCurrentLinePosition()
{
	PsInfo.EditorControl(editorId, ECTL_GETINFO, {}, &editorInfo);
	return editorInfo.CurPos;
}


intptr_t EditorFileBuffer::GetLinesCount()
{
	PsInfo.EditorControl(editorId, ECTL_GETINFO, {}, &editorInfo);
	return editorInfo.TotalLines;
}


void EditorFileBuffer::SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height)
{
	editorSelect.BlockStartLine = lineNo;
	editorSelect.BlockStartPos = pos;
	editorSelect.BlockWidth = width;
	editorSelect.BlockHeight = height;

	PsInfo.EditorControl(editorId, ECTL_SELECT, {}, &editorSelect);
	PsInfo.EditorControl(editorId, ECTL_REDRAW, {}, {});
}


void EditorFileBuffer::SetPosition(intptr_t lineNo, intptr_t pos)
{
	esp.CurLine = lineNo;
	esp.CurPos = pos;

	PsInfo.EditorControl(editorId, ECTL_SETPOSITION, {}, &esp);
	PsInfo.EditorControl(editorId, ECTL_REDRAW, {}, {});
}


std::optional<std::pair<intptr_t, intptr_t>> EditorFileBuffer::GetSelection(intptr_t lineNo)
{
	// SelStart = -1 means that there is no selection
	// SelEnd = -1 means that the selection exceeds current line

	egs.StringNumber = lineNo;

	if (!PsInfo.EditorControl(editorId, ECTL_GETSTRING, NULL, &egs))
	{
		return std::nullopt;
	}

	if (egs.SelStart == -1)
	{
		return std::nullopt;
	}

	return std::pair { egs.SelStart, egs.SelEnd };
}

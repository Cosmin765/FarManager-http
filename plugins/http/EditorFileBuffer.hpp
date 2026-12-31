#pragma once

#include "FileBuffer.hpp"


class EditorFileBuffer : public FileBuffer
{
public:
	EditorFileBuffer();
	void SetEditorId(intptr_t editorId);

	virtual	std::optional<string_view> GetLineString(intptr_t lineNo, bool includeEOL = false) override final;
	virtual intptr_t GetCurrentLineNo() override final;
	virtual intptr_t GetCurrentLinePosition() override final;
	virtual intptr_t GetLinesCount() override final;
	virtual void SetSelection(intptr_t lineNo, intptr_t pos, intptr_t width, intptr_t height = 1) override final;
	virtual void SetPosition(intptr_t lineNo, intptr_t pos) override final;
	virtual std::optional<std::pair<intptr_t, intptr_t>> GetSelection(intptr_t lineNo) override final;

private:
	intptr_t editorId;

	string lineBuffer;

	EditorGetString egs;
	EditorInfo editorInfo;
	EditorSelect editorSelect;
	EditorSetPosition esp;
};

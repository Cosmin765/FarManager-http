#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "dialogs.hpp"
#include "local_util.hpp"
#include "HTTPController.hpp"
#include "EditorFileBuffer.hpp"
#include "file_buffer_util.hpp"

class HTTPclass;

class HTTPEditorController
{
public:
	HTTPEditorController(HTTPclass& panel);

	int ProcessKey(const INPUT_RECORD* Rec);
	intptr_t ProcessEventW(const ProcessEditorEventInfo* Info);
	void OpenEditor(const OpenData& data);
	string GetFilename(intptr_t editorId) const;
	bool IsAnyEditorOpen() const;
	const OpenData& GetF6PassData() const;
	string GetSelectedText() const;
	
private:
	intptr_t currentlyOpenId = -1;
	std::unordered_set<intptr_t> ids;
	std::unordered_map<intptr_t, OpenData> dataItems;
	OpenData f6PassData;

	HTTPDialogs::OpenSelectionDialogData osdd;

	EditorFileBuffer fileBuffer;

	HTTPclass& panel;
};

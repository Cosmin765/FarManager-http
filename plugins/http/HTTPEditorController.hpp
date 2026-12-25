#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "dialogs.hpp"
#include "local_util.hpp"
#include "HTTPController.hpp"

class HTTPclass;

class HTTPEditorController
{
public:
	HTTPEditorController(HTTPclass& panel);

	int ProcessKey(const INPUT_RECORD* Rec);
	intptr_t ProcessEventW(const ProcessEditorEventInfo* Info);
	void OpenEditor(const OpenData& data);
	string GetEditorFilename(intptr_t editorId) const;

	// TODO: make these private
	std::unordered_map<intptr_t, OpenData> editorData;
	std::unordered_map<string, intptr_t> editorIdByFilename;
	std::unordered_map<intptr_t, string> filenameByEditorId;
	intptr_t previouslyOpenedEditorId = -1;

private:
	intptr_t currentlyOpenEditorId = -1;
	std::unordered_set<intptr_t> editorIds;

	HTTPDialogs::OpenSelectionDialogData osdd;

	HTTPclass& panel;
};

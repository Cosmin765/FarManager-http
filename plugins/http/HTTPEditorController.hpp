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
	bool IsAnyEditorOpen() const;
	const OpenData& GetF6PassData() const;
	
private:
	intptr_t currentlyOpenEditorId = -1;
	std::unordered_set<intptr_t> editorIds;
	std::unordered_map<intptr_t, OpenData> editorData;
	OpenData f6PassData;

	HTTPDialogs::OpenSelectionDialogData osdd;

	HTTPclass& panel;
};

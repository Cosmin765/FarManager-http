#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "dialogs.hpp"
#include "local_util.hpp"
#include "HTTPController.hpp"

class HTTPclass;

struct OpenEditorData
{
	string tempFile;
	string panelTitle;
	CURL* curl;
	string filename;
};

class HTTPEditorController
{
public:
	HTTPEditorController(HTTPclass& panel, HTTPController& httpController);

	int ProcessKey(const INPUT_RECORD* Rec);
	intptr_t ProcessEventW(const ProcessEditorEventInfo* Info);
	void OpenEditor(const OpenEditorData& data);

private:
	intptr_t currentlyOpenEditorId = -1;
	std::unordered_set<intptr_t> editorIds;
	std::unordered_map<intptr_t, std::string> editorInfoBuffers;
	std::unordered_map<intptr_t, PanelDldData> editorData;

	HTTPclass& panel;
	HTTPController& httpController;
};

#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "HTTPController.hpp"

class HTTPclass;

struct OpenViewerData
{
	string tempFile;
	string panelTitle;
	CURL* curl;
	string filename;
};

class HTTPViewerController
{
public:
	HTTPViewerController(HTTPclass& panel, HTTPController& httpController);
	intptr_t ProcessEventW(const ProcessViewerEventInfo* Info);
	void OpenViewer(const OpenViewerData& data);

private:
	std::unordered_set<intptr_t> viewerIds;
	intptr_t currentlyOpenViewerId = -1;
	std::unordered_map<intptr_t, std::string> viewerInfoBuffers;
	std::unordered_map<intptr_t, PanelDldData> viewerData;

	HTTPclass& panel;
	HTTPController& httpController;
};

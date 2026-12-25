#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "HTTPController.hpp"

class HTTPclass;

class HTTPViewerController
{
public:
	HTTPViewerController(HTTPclass& panel);

	int ProcessKey(const INPUT_RECORD* Rec);
	intptr_t ProcessEventW(const ProcessViewerEventInfo* Info);
	void OpenViewer(const OpenData& data);
	bool IsAnyViewerOpen() const;
	string GetViewerFilename(intptr_t viewerId) const;

	// TODO: make these private
	std::unordered_map<intptr_t, OpenData> viewerData;
	std::unordered_map<string, intptr_t> viewerIdByFilename;
	std::unordered_map<intptr_t, string> filenameByViewerId;
	intptr_t previouslyOpenedViewerId = -1;

private:
	std::unordered_set<intptr_t> viewerIds;
	intptr_t currentlyOpenViewerId = -1;

	HTTPclass& panel;
};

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
	const OpenData& GetF6PassData() const;

private:
	intptr_t currentlyOpenViewerId = -1;
	std::unordered_set<intptr_t> viewerIds;
	std::unordered_map<intptr_t, OpenData> viewerData;
	OpenData f6PassData;

	HTTPclass& panel;
};

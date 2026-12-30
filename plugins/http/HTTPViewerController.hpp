#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "dialogs.hpp"
#include "local_util.hpp"
#include "HTTPController.hpp"
#include "ViewerFileBuffer.hpp"
#include "file_buffer_util.hpp"

class HTTPclass;

class HTTPViewerController
{
public:
	HTTPViewerController(HTTPclass& panel);

	int ProcessKey(const INPUT_RECORD* Rec);
	intptr_t ProcessEventW(const ProcessViewerEventInfo* Info);
	void OpenViewer(const OpenData& data);
	bool IsAnyViewerOpen() const;
	string GetFilename(intptr_t viewerId) const;
	const OpenData& GetF6PassData() const;

private:
	intptr_t currentlyOpenId = -1;
	std::unordered_set<intptr_t> ids;
	std::unordered_map<intptr_t, OpenData> dataItems;
	OpenData f6PassData;

	HTTPDialogs::OpenSelectionDialogData osdd;

	string lastHTTPFilename;
	string lastHTTPTitle;
	ViewerFileBuffer fileBuffer;

	HTTPclass& panel;
};

#include "HTTPViewerController.hpp"
#include "HTTP.hpp"

HTTPViewerController::HTTPViewerController(HTTPclass& panel): panel(panel) {}


int HTTPViewerController::ProcessKey(const INPUT_RECORD* Rec)
{
	// TODO: implement this fully
	// the file has to be read, in order to perform the same hash-matching functions
	// that the editor does
	// don't forget to decode using the codepage of the viewer
	// hashes can still be selected

	const auto Key = Rec->Event.KeyEvent.wVirtualKeyCode;
	const auto ControlState = Rec->Event.KeyEvent.dwControlKeyState;

	const bool
		NonePressed = check_control(ControlState, none_pressed),
		OnlyAnyShiftPressed = check_control(ControlState, any_shift_pressed),
		OnlyAnyAltPressed = check_control(ControlState, any_alt_pressed),
		OnlyAnyCtrlPressed = check_control(ControlState, any_ctrl_pressed),
		AnyShiftAndAnyCtrlPressed = (ControlState & any_ctrl_pressed) && (ControlState & any_shift_pressed);


	return 0;
}


intptr_t HTTPViewerController::ProcessEventW(const ProcessViewerEventInfo* Info)
{
	switch (Info->Event)
	{
	case VE_GOTFOCUS:
		{
			if (previouslyOpenedViewerId != Info->ViewerID &&
				viewerData.contains(previouslyOpenedViewerId))
			{
				viewerData.erase(previouslyOpenedViewerId);
				if (auto it = filenameByViewerId.find(previouslyOpenedViewerId); it != filenameByViewerId.end())
				{
					const auto& filename = it->second;
					if (viewerIdByFilename.contains(filename))
					{
						viewerIdByFilename.erase(filename);
					}
					filenameByViewerId.erase(it);
				}
			}
			previouslyOpenedViewerId = currentlyOpenViewerId;
			currentlyOpenViewerId = Info->ViewerID;

			const auto& filename = GetViewerFilename(currentlyOpenViewerId);
			const auto& editorController = panel.editorController;
			if (auto it = editorController.editorIdByFilename.find(filename);
				it != editorController.editorIdByFilename.end())
			{
				intptr_t editorId = it->second;
				if (auto it = editorController.editorData.find(editorId); it != editorController.editorData.end())
				{
					viewerData[currentlyOpenViewerId] = it->second;
					// TODO: erase items from viewerIdByFilename
					viewerIdByFilename[filename] = currentlyOpenViewerId;
					filenameByViewerId[currentlyOpenViewerId] = filename;
				}
			}
		} break;
	case VE_CLOSE:
		{
			if (!viewerIds.contains(Info->ViewerID))
				break;
			viewerIds.erase(Info->ViewerID);

			if (viewerData.contains(Info->ViewerID))
			{
				CURL* curl = viewerData[Info->ViewerID].curl;

				if (std::shared_ptr<DldData> dldData = panel.httpController.GetCompletedDownload(curl))
					panel.httpController.CleanupDownload(curl, dldData, false);
			}
		} break;
	case VE_KILLFOCUS:
		{
			previouslyOpenedViewerId = currentlyOpenViewerId;
			currentlyOpenViewerId = -1;
		} break;
	}

	return FALSE;
}


void HTTPViewerController::OpenViewer(const OpenData& data)
{
	PsInfo.Viewer(data.filename.c_str(), data.panelTitle.c_str(), 0, 0, -1, -1, VF_NONMODAL | VF_ENABLE_F6 | VF_DELETEONLYFILEONCLOSE | VF_IMMEDIATERETURN, CP_DEFAULT);
	ViewerInfo viewerInfo = { sizeof(ViewerInfo) };
	PsInfo.ViewerControl(-1, VCTL_GETINFO, {}, &viewerInfo);
	viewerIds.insert(viewerInfo.ViewerID);
	viewerData[viewerInfo.ViewerID] = data;
	viewerData[viewerInfo.ViewerID].infoBuffer = GetInfoBuffer(data.curl);
	viewerIdByFilename[data.filename] = viewerInfo.ViewerID;
	filenameByViewerId[viewerInfo.ViewerID] = data.filename;
}


bool HTTPViewerController::IsAnyViewerOpen() const
{
	return currentlyOpenViewerId != -1;
}


string HTTPViewerController::GetViewerFilename(intptr_t viewerId) const
{
	intptr_t requiredSize = PsInfo.ViewerControl(viewerId, VCTL_GETFILENAME, {}, {});
	string filename(requiredSize - 1, L'\0');
	PsInfo.ViewerControl(viewerId, VCTL_GETFILENAME, requiredSize, filename.data());
	return filename;
}

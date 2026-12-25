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

	if (NonePressed && Key == VK_F6)
	{
		if (auto it = viewerData.find(currentlyOpenViewerId); it != viewerData.end())
			f6PassData = it->second;
		return FALSE;
	}

	return FALSE;
}


intptr_t HTTPViewerController::ProcessEventW(const ProcessViewerEventInfo* Info)
{
	switch (Info->Event)
	{
	case VE_GOTFOCUS:
		{
			currentlyOpenViewerId = Info->ViewerID;

			const auto& editorController = panel.editorController;
			bool sameFile = false;
			try
			{
				const string& viewerFilename = GetViewerFilename(currentlyOpenViewerId);
				const string& editorFilename = editorController.GetF6PassData().filename;
				sameFile = std::filesystem::equivalent(viewerFilename, editorFilename);
			}
			catch (...) {}

			if (!viewerData.contains(currentlyOpenViewerId) && sameFile)
				viewerData[currentlyOpenViewerId] = editorController.GetF6PassData();

			// TODO: add viewerId to set
			/*ConvertNameToFull()*/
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

				viewerData.erase(Info->ViewerID);
			}
		} break;
	case VE_KILLFOCUS:
		{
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


const OpenData& HTTPViewerController::GetF6PassData() const
{
	return f6PassData;
}

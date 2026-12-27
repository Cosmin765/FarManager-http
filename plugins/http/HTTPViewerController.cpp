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

	if (Key == VK_ESCAPE)
	{
		if (panel.httpController.AreDownloadsInProgress())
		{
			if (!panel.httpController.ShouldDownloadsCancel())
				panel.FireCancelDialog();

			return TRUE;
		}
	}

	if (panel.httpController.AreDownloadsInProgress())
		return TRUE;  // don't handle any other event

	if (NonePressed && Key == VK_F6)
	{
		if (auto it = dataItems.find(currentlyOpenId); it != dataItems.end())
			f6PassData = it->second;
		return FALSE;
	}

	if (NonePressed && Key == VK_F5)
	{
		if (!ids.contains(currentlyOpenId))
			return FALSE;

		if (!dataItems.contains(currentlyOpenId))
			return FALSE;

		// show response headers
		panel.DisplayInfo(dataItems[currentlyOpenId].infoBuffer);
		return TRUE;
	}

	if (OnlyAnyShiftPressed && (Key == VK_F3 || Key == VK_RETURN))
	{
		// TODO: implement viewer selection expansion
		// 
		//if (Rec->Event.KeyEvent.bKeyDown)
		//	ExpandEditorSelection(currentlyOpenId, false);

		return TRUE;
	}

	if ((OnlyAnyCtrlPressed || AnyShiftAndAnyCtrlPressed) && Key == VK_RETURN)
	{
		// TODO: implement next/previous hash selection
		// 
		//if (Rec->Event.KeyEvent.bKeyDown)
		//{
		//	bool forward = OnlyAnyCtrlPressed;
		//	SelectNextHash(currentlyOpenId, forward);
		//}
		return TRUE;
	}

	return FALSE;
}


intptr_t HTTPViewerController::ProcessEventW(const ProcessViewerEventInfo* Info)
{
	switch (Info->Event)
	{
	case VE_GOTFOCUS:
		{
			currentlyOpenId = Info->ViewerID;

			const auto& editorController = panel.editorController;
			bool sameFile = false;
			try
			{
				const string& viewerFilename = GetFilename(currentlyOpenId);
				const string& editorFilename = editorController.GetF6PassData().filename;
				sameFile = std::filesystem::equivalent(viewerFilename, editorFilename);
			}
			catch (...) {}

			if (!dataItems.contains(currentlyOpenId) && sameFile)
				dataItems[currentlyOpenId] = editorController.GetF6PassData();

			KeyBarLabel kbl[3];
			kbl[0] = {
				.Key = { .VirtualKeyCode = VK_F5, .ControlKeyState = 0 },
				.Text = GetMsg(MInfo),
				.LongText = GetMsg(MInfo),
			};
			kbl[1] = {
				.Key = { .VirtualKeyCode = VK_F4, .ControlKeyState = SHIFT_PRESSED },
				.Text = GetMsg(MRequest),
				.LongText = GetMsg(MRequest),
			};
			kbl[2] = {
				.Key = { .VirtualKeyCode = VK_F3, .ControlKeyState = SHIFT_PRESSED },
				.Text = GetMsg(MSelect),
				.LongText = GetMsg(MSelect),
			};
			KeyBarTitles kbt;

			string title;
			if (auto it = dataItems.find(currentlyOpenId); it != dataItems.end())
				title = it->second.panelTitle;

			if (panel.httpController.IsHTTPTitle(title))
			{
				kbt = { ARRAYSIZE(kbl), kbl };
				ids.insert(currentlyOpenId);
			}
			else
			{
				// don't set F5 if not http viewer
				kbt = KeyBarTitles{ ARRAYSIZE(kbl) - 1, kbl + 1 };
			}
			FarSetKeyBarTitles barTitles = { sizeof(FarSetKeyBarTitles), &kbt };
			PsInfo.ViewerControl(currentlyOpenId, VCTL_SETKEYBAR, {}, &barTitles);

		} break;
	case VE_CLOSE:
		{
			if (!ids.contains(Info->ViewerID))
				break;
			ids.erase(Info->ViewerID);

			if (dataItems.contains(Info->ViewerID))
			{
				CURL* curl = dataItems[Info->ViewerID].curl;

				if (std::shared_ptr<DldData> dldData = panel.httpController.GetCompletedDownload(curl))
					panel.httpController.CleanupDownload(curl, dldData, false);

				dataItems.erase(Info->ViewerID);
			}
		} break;
	case VE_KILLFOCUS:
		{
			currentlyOpenId = -1;
		} break;
	}

	return FALSE;
}


void HTTPViewerController::OpenViewer(const OpenData& data)
{
	PsInfo.Viewer(data.filename.c_str(), data.panelTitle.c_str(), 0, 0, -1, -1, VF_NONMODAL | VF_ENABLE_F6 | VF_DELETEONLYFILEONCLOSE | VF_IMMEDIATERETURN, CP_DEFAULT);
	ViewerInfo viewerInfo = { sizeof(ViewerInfo) };
	PsInfo.ViewerControl(-1, VCTL_GETINFO, {}, &viewerInfo);
	ids.insert(viewerInfo.ViewerID);
	dataItems[viewerInfo.ViewerID] = data;
	dataItems[viewerInfo.ViewerID].infoBuffer = panel.httpController.GetInfoBuffer(data.curl);
}


bool HTTPViewerController::IsAnyViewerOpen() const
{
	return currentlyOpenId != -1;
}


string HTTPViewerController::GetFilename(intptr_t viewerId) const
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

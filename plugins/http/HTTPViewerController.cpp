#include "HTTPViewerController.hpp"
#include "HTTP.hpp"


HTTPViewerController::HTTPViewerController(HTTPclass& panel): panel(panel) {}


int HTTPViewerController::ProcessKey(const INPUT_RECORD* Rec)
{
	const auto Key = Rec->Event.KeyEvent.wVirtualKeyCode;
	const auto ControlState = Rec->Event.KeyEvent.dwControlKeyState;

	const bool
		NonePressed = check_control(ControlState, none_pressed),
		OnlyAnyShiftPressed = check_control(ControlState, any_shift_pressed),
		//OnlyAnyAltPressed = check_control(ControlState, any_alt_pressed),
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
		if (!Rec->Event.KeyEvent.bKeyDown)
			return FALSE;

		if (auto it = dataItems.find(currentlyOpenId); it != dataItems.end())
			f6PassData = it->second;
		return FALSE;
	}

	if (NonePressed && Key == VK_F5)
	{
		if (!Rec->Event.KeyEvent.bKeyDown)
			return FALSE;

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
		if (Rec->Event.KeyEvent.bKeyDown)
		{
			fileBuffer.SetViewerId(currentlyOpenId);
			ExpandSelection(&fileBuffer, false);
		}

		return TRUE;
	}

	if ((OnlyAnyCtrlPressed || AnyShiftAndAnyCtrlPressed) && Key == VK_RETURN)
	{
		if (Rec->Event.KeyEvent.bKeyDown)
		{
			bool forward = OnlyAnyCtrlPressed;
			fileBuffer.SetViewerId(currentlyOpenId);
			SelectNextHash(&fileBuffer, forward);
		}
		return TRUE;
	}

	if (OnlyAnyShiftPressed && Key == VK_F4)
	{
		if (panel.httpController.AreDownloadsInProgress())
			return TRUE;

		fileBuffer.SetViewerId(currentlyOpenId);
		ExpandSelection(&fileBuffer);

		// retrieve the selected text in order to forward it as the clipboard argument

		fileBuffer.SetViewerId(currentlyOpenId);
		osdd.selectedText = GetSelectedText(&fileBuffer);

		std::deque<HTTPTemplate> httpTemplates;

		std::unordered_set<string> alreadySelected;
		for (const auto& [filename, selected] : std::views::zip(osdd.httpTemplateFilenames, osdd.selectedIndices))
		{
			if (selected)
				alreadySelected.insert(filename);
		}

		osdd.httpTemplateFilenames.clear();
		osdd.selectedIndices.clear();

		size_t priorityItemsCount = 0;

		for (const auto& item : panel.GetItems())
		{
			HTTPTemplate httpTemplate;
			if (!panel.DeserializeTemplateFromFile(item.FileName, httpTemplate))
				continue;

			// check if it accepts a Clipboard argument

			bool hasClipboardArg = false;
			for (auto& arg : httpTemplate.arguments)
			{
				if (arg.retention == HTTPArgumentRetention::Clipboard)
				{
					hasClipboardArg = true;
					break;
				}
			}

			if (!hasClipboardArg)
				continue;

			auto it = dataItems.find(currentlyOpenId);
			bool foundInEditorData = it != dataItems.end() && it->second.httpTemplate.filename == httpTemplate.filename;
			if (foundInEditorData && alreadySelected.size() == 0 || alreadySelected.contains(item.FileName))
			{
				osdd.selectedIndices.push_front(true);
				httpTemplates.push_front(httpTemplate);
				osdd.httpTemplateFilenames.push_front(item.FileName);
				++priorityItemsCount;
			}
			else
			{
				osdd.selectedIndices.push_back(false);
				httpTemplates.push_back(httpTemplate);
				osdd.httpTemplateFilenames.push_back(item.FileName);
			}
		}

		if (priorityItemsCount >= 2)
		{
			// keep original order
			std::reverse(httpTemplates.begin(), httpTemplates.begin() + priorityItemsCount);
			std::reverse(osdd.httpTemplateFilenames.begin(), osdd.httpTemplateFilenames.begin() + priorityItemsCount);
		}

		if (HTTPDialogs::OpenSelection().ShowDialogEx(osdd) == HTTPDialogs::OK_ID)
		{
			bool clipboardError = true;
			for (const auto& [selected, httpTemplate] : std::views::zip(osdd.selectedIndices, httpTemplates))
			{
				if (!selected)
					continue;

				for (auto& arg : httpTemplate.arguments)
				{
					if (arg.retention == HTTPArgumentRetention::Clipboard)
					{
						arg.value = osdd.selectedText;
						break;
					}
				}

				if (!panel.PrepareTemplateArguments(httpTemplate, clipboardError, true))
					continue;

				panel.httpController.ScheduleDownload(httpTemplate, false);
			}
			panel.httpController.WaitDownloads();
		}

		return TRUE;
	}

	if (OnlyAnyCtrlPressed && Key == 'R')
	{
		// reload content

		auto it = dataItems.find(currentlyOpenId);
		if (it == dataItems.end())  // not found
			return TRUE;

		if (it->second.requireUpRefreshFirst)
		{
			if (!Rec->Event.KeyEvent.bKeyDown)
				it->second.requireUpRefreshFirst = false;  // reset, next turn will take action
			return TRUE;
		}

		if (!Rec->Event.KeyEvent.bKeyDown)  // need key down, after reset
			return TRUE;

		const HTTPTemplate& httpTemplate = it->second.httpTemplate;
		panel.httpController.ScheduleDownload(httpTemplate, false, true);
		panel.httpController.WaitDownloads();

		PsInfo.ViewerControl(currentlyOpenId, VCTL_QUIT, {}, {});

		return TRUE;
	}

	if (OnlyAnyShiftPressed && Key == VK_F5)
	{
		auto it = dataItems.find(currentlyOpenId);
		if (it == dataItems.end())  // not found
			return TRUE;

		const HTTPTemplate& httpTemplate = it->second.httpTemplate;
		CURL* curl = it->second.curl;
		const std::string& curlCommand = panel.httpController.ConstructCurlCommand(httpTemplate, curl);

		wchar_t commandFilepath[MAX_PATH + 1];
		commandFilepath[MAX_PATH] = TEXT('\0');
		if (!GetTempPathWithExtension(commandFilepath, MAX_PATH, TEXT(".cmd")))
		{
			BasicErrorMessage({ L"Error", L"Could not reserve name for command file", LastWinAPIError().get(), L"\x01", L"&Ok" });
			return TRUE;
		}

		{
			HANDLE hFile = CreateFile(commandFilepath, GENERIC_WRITE, FILE_SHARE_READ, {}, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, {});
			if (hFile == INVALID_HANDLE_VALUE)
			{
				BasicErrorMessage({ L"Error", L"Could not create command file", LastWinAPIError().get(), L"\x01", L"&Ok" });
				return TRUE;
			}
			SCOPE_EXIT{ CloseHandle(hFile); };
			DWORD written;
			if (!WriteFile(hFile, curlCommand.c_str(), static_cast<DWORD>(curlCommand.size()), &written, {}))
			{
				BasicErrorMessage({ L"Error", L"Could not write to command file", LastWinAPIError().get(), L"\x01", L"&Ok" });
				return TRUE;
			}
		}

		PsInfo.Editor(commandFilepath, commandFilepath, 0, 0, -1, -1, EF_NONMODAL | EF_ENABLE_F6 | EF_DELETEONLYFILEONCLOSE | EF_IMMEDIATERETURN | EF_LOCKED, 1, 1, CP_DEFAULT);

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

			// check if it is the case that the editor was switched to a viewer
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

			KeyBarLabel kbl[4];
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
			kbl[3] = {
				.Key = { .VirtualKeyCode = VK_F5, .ControlKeyState = SHIFT_PRESSED },
				.Text = GetMsg(MExport),
				.LongText = GetMsg(MCurlExport),
			};
			KeyBarTitles kbt;

			string title;
			if (auto it = dataItems.find(currentlyOpenId); it != dataItems.end())
				title = it->second.panelTitle;
			else
			{
				try
				{
					const string& viewerFilename = GetFilename(currentlyOpenId);
					if (std::filesystem::equivalent(viewerFilename, lastHTTPFilename))
						title = lastHTTPTitle;
				}
				catch (...) {}
			}

			if (panel.httpController.IsHTTPTitle(title))
			{
				kbt = { ARRAYSIZE(kbl), kbl };
				ids.insert(currentlyOpenId);
			}
			else
			{
				// don't set F5 & Shift + F5 if not http viewer
				kbt = KeyBarTitles{ ARRAYSIZE(kbl) - 2, kbl + 2 };
			}
			FarSetKeyBarTitles barTitles = { sizeof(FarSetKeyBarTitles), &kbt };
			PsInfo.ViewerControl(currentlyOpenId, VCTL_SETKEYBAR, {}, &barTitles);

		} break;
	case VE_CLOSE:
		{
			fileBuffer.RemoveViewerData(Info->ViewerID);

			if (!ids.contains(Info->ViewerID))
				break;
			ids.erase(Info->ViewerID);

			if (dataItems.contains(Info->ViewerID))
			{
				CURL* curl = dataItems[Info->ViewerID].curl;

				// TODO: only clean up when closing it, not when switching from viewer to editor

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
	lastHTTPFilename = data.filename;
	lastHTTPTitle = data.panelTitle;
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
	string filename;
	filename.resize(requiredSize - 1);
	PsInfo.ViewerControl(viewerId, VCTL_GETFILENAME, requiredSize, filename.data());
	return filename;
}


const OpenData& HTTPViewerController::GetF6PassData() const
{
	return f6PassData;
}

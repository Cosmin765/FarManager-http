#include "HTTPEditorController.hpp"
#include "HTTP.hpp"

HTTPEditorController::HTTPEditorController(HTTPclass& panel) : panel(panel) {}


static bool ExpandEditorSelection(intptr_t editorId, bool skipIfSelected = true)
{
	EditorGetString egs = { .StructSize = sizeof(EditorGetString), .StringNumber = -1 };
	PsInfo.EditorControl(editorId, ECTL_GETSTRING, NULL, &egs);

	if (!egs.StringText)
		return false;

	bool alreadySelected = egs.SelStart != -1;
	if (alreadySelected && skipIfSelected)
		return false;

	EditorInfo editorInfo = { sizeof(EditorInfo) };
	PsInfo.EditorControl(editorId, ECTL_GETINFO, {}, &editorInfo);

	intptr_t start = editorInfo.CurPos;

	auto skip_whitespace = [&](intptr_t _start)
		{
			while (_start < egs.StringLength && iswspace(egs.StringText[_start]))
				++_start;
			return _start;
		};

	start = skip_whitespace(start);

	intptr_t CurLine = editorInfo.CurLine;

	if (editorInfo.CurPos >= egs.StringLength)
	{
		start = 0;
		++CurLine;

		egs.StringNumber = CurLine;
		PsInfo.EditorControl(editorId, ECTL_GETSTRING, NULL, &egs);
		start = skip_whitespace(start);
	}

	intptr_t end = start;

	auto valid_char = [](wchar_t c) { return iswalnum(c) || c == L'_'; };

	if (valid_char(egs.StringText[start]))
	{
		while (start > 0 && valid_char(egs.StringText[start - 1]))
			--start;

		while (end < egs.StringLength - 1 && valid_char(egs.StringText[end + 1]))
			++end;
	}

	EditorSetPosition esp = {
		.StructSize = sizeof(EditorSetPosition),
		.CurLine = CurLine,
		.CurPos = end + 1,
		.CurTabPos = -1,
		.TopScreenLine = -1,
		.LeftPos = -1,
		.Overtype = -1,
	};

	EditorSelect editorSelect = {
		.StructSize = sizeof(EditorSelect),
		.BlockType = BTYPE_STREAM,
		.BlockStartLine = CurLine,
		.BlockStartPos = start,
		.BlockWidth = end - start + 1,
		.BlockHeight = 1,
	};
	PsInfo.EditorControl(editorId, ECTL_SELECT, {}, &editorSelect);
	PsInfo.EditorControl(editorId, ECTL_SETPOSITION, {}, &esp);
	PsInfo.EditorControl(editorId, ECTL_REDRAW, {}, {});

	return true;
}

int HTTPEditorController::ProcessKey(const INPUT_RECORD* Rec)
{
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
		if (panel.httpController.AreDownloadsInProgress())  // prevent editor from closing if arguments were forwarded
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
		if (Rec->Event.KeyEvent.bKeyDown)
			ExpandEditorSelection(currentlyOpenId, false);

		return TRUE;
	}

	if ((OnlyAnyCtrlPressed || AnyShiftAndAnyCtrlPressed) && Key == VK_RETURN)
	{
		if (Rec->Event.KeyEvent.bKeyDown)
		{
			bool forward = OnlyAnyCtrlPressed;
			fileBuffer.SetEditorId(currentlyOpenId);
			SelectNextHash(&fileBuffer, forward);
		}
		return TRUE;
	}

	if (OnlyAnyShiftPressed && Key == VK_F4)
	{
		if (panel.httpController.AreDownloadsInProgress())
			return TRUE;

		ExpandEditorSelection(currentlyOpenId);

		// retrieve the selected text in order to forward it as the clipboard argument

		osdd.selectedText = GetSelectedText();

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
			bool foundInEditorData = it != dataItems.end() && it->second.templateFilename == httpTemplate.Filename;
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

				panel.httpController.ScheduleDownload(httpTemplate, true);
			}
			panel.httpController.WaitDownloads();
		}

		return TRUE;
	}

	return FALSE;
}


intptr_t HTTPEditorController::ProcessEventW(const ProcessEditorEventInfo* Info)
{
	switch (Info->Event)
	{
	case EE_GOTFOCUS:
		{
			currentlyOpenId = Info->EditorID;

			// check if it is the case that the viewer was switched to an editor
			const auto& viewerController = panel.viewerController;
			bool sameFile = false;
			try
			{
				const string& editorFilename = GetFilename(currentlyOpenId);
				const string& viewerFilename = viewerController.GetF6PassData().filename;
				sameFile = std::filesystem::equivalent(editorFilename, viewerFilename);
			}
			catch (...) {}

			if (!dataItems.contains(currentlyOpenId) && sameFile)
				dataItems[currentlyOpenId] = viewerController.GetF6PassData();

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
				// don't set F5 if not http editor
				kbt = KeyBarTitles{ ARRAYSIZE(kbl) - 1, kbl + 1 };
			}
			FarSetKeyBarTitles barTitles = { sizeof(FarSetKeyBarTitles), &kbt };
			PsInfo.EditorControl(currentlyOpenId, ECTL_SETKEYBAR, {}, &barTitles);

		} break;
	case EE_CLOSE:
		{
			if (!ids.contains(Info->EditorID))
				break;
			ids.erase(Info->EditorID);

			if (dataItems.contains(Info->EditorID))
			{
				CURL* curl = dataItems[Info->EditorID].curl;

				if (std::shared_ptr<DldData> dldData = panel.httpController.GetCompletedDownload(curl))
					panel.httpController.CleanupDownload(curl, dldData, false);
				dataItems.erase(Info->EditorID);
			}
		} break;
	case EE_KILLFOCUS:
		{
			currentlyOpenId = -1;
		} break;
	}

	return FALSE;
}

void HTTPEditorController::OpenEditor(const OpenData& data)
{
	PsInfo.Editor(data.filename.c_str(), data.panelTitle.c_str(), 0, 0, -1, -1, EF_NONMODAL | EF_ENABLE_F6 | EF_DELETEONLYFILEONCLOSE | EF_IMMEDIATERETURN | EF_LOCKED, 1, 1, CP_DEFAULT);
	EditorInfo editorInfo = { sizeof(EditorInfo) };
	PsInfo.EditorControl(CURRENT_EDITOR, ECTL_GETINFO, {}, &editorInfo);
	ids.insert(editorInfo.EditorID);
	dataItems[editorInfo.EditorID] = data;
	dataItems[editorInfo.EditorID].infoBuffer = panel.httpController.GetInfoBuffer(data.curl);
}


string HTTPEditorController::GetFilename(intptr_t editorId) const
{
	intptr_t requiredSize = PsInfo.EditorControl(editorId, ECTL_GETFILENAME, {}, {});
	string filename(requiredSize - 1, L'\0');
	PsInfo.EditorControl(editorId, ECTL_GETFILENAME, requiredSize, filename.data());
	return filename;
}


bool HTTPEditorController::IsAnyEditorOpen() const
{
	return currentlyOpenId != -1;
}


const OpenData& HTTPEditorController::GetF6PassData() const
{
	return f6PassData;
}


string HTTPEditorController::GetSelectedText() const
{
	EditorInfo editorInfo = { sizeof(EditorInfo) };
	PsInfo.EditorControl(currentlyOpenId, ECTL_GETINFO, NULL, &editorInfo);

	auto CurLine = editorInfo.CurLine;
	auto TotalLines = editorInfo.TotalLines;

	std::unordered_map<std::intptr_t, int> lineNumbers = { { CurLine, 0 } };

	EditorGetString egs = { sizeof(EditorGetString) };

	string selectedText;

	while (lineNumbers.size() > 0)
	{
		// SelStart = -1 means that there is no selection
		// SelEnd = -1 means that the selection exceeds current line

		auto [StringNumber, direction] = *lineNumbers.begin();
		egs.StringNumber = StringNumber;
		lineNumbers.erase(lineNumbers.begin());

		PsInfo.EditorControl(currentlyOpenId, ECTL_GETSTRING, NULL, &egs);

		if (egs.SelStart == -1 || !egs.StringText)
			continue;

		// extract line selection
		std::span<const wchar_t> StringBuffer(egs.StringText, egs.StringLength);
		string LineSelection;
		if (egs.SelEnd != -1)
		{
			const auto& selectedStringBuffer = StringBuffer.subspan(egs.SelStart, egs.SelEnd - egs.SelStart);
			LineSelection = string(selectedStringBuffer.data(), selectedStringBuffer.size());
		}
		else
		{
			const auto& selectedStringBuffer = StringBuffer.subspan(egs.SelStart);
			LineSelection = string(selectedStringBuffer.data(), selectedStringBuffer.size()) + egs.StringEOL;
		}

		// figure out where to add the line content
		if (direction == -1)
			selectedText = LineSelection + selectedText;
		else if (direction == 1 || direction == 0)
			selectedText = selectedText + LineSelection;

		// traverse adjacent lines if needed
		if ((direction == -1 || direction == 0) && StringNumber > 0)
			lineNumbers.insert({ StringNumber - 1, -1 });
		if ((direction == 1 || direction == 0) && StringNumber < TotalLines - 1)
			lineNumbers.insert({ StringNumber + 1, 1 });
	}

	return selectedText;
}

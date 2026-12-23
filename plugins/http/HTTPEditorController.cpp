#include "HTTPEditorController.hpp"
#include "HTTP.hpp"

// TODO: reduce dependency through synchro actions
HTTPEditorController::HTTPEditorController(HTTPclass& panel, HTTPController& httpController) : panel(panel), httpController(httpController) {}

static bool SelectNextHash(intptr_t editorId, bool forward = true)
{
	EditorGetString egs = { .StructSize = sizeof(EditorGetString), .StringNumber = -1 };
	EditorInfo editorInfo = { sizeof(EditorInfo) };

	PsInfo.EditorControl(editorId, ECTL_GETINFO, {}, &editorInfo);

	intptr_t validStart = editorInfo.CurPos, validEnd = editorInfo.CurPos;
	intptr_t CurLine = editorInfo.CurLine;

	auto found_hash = [&]() { return validEnd - validStart >= 32; };

	do
	{
		PsInfo.EditorControl(editorId, ECTL_GETSTRING, NULL, &egs);

		if (!egs.StringText)
			return false;

		const bool selectionExists = egs.SelStart != -1;

		if (forward)
		{
			if (selectionExists)
				validStart = egs.SelEnd;

			// if cursor is on the hash, move it at the beginning
			while (validStart > 0 && IsHexadecimal(egs.StringText[validStart]))
				--validStart;
			validEnd = validStart;

			while (validEnd < egs.StringLength)
			{
				if (IsHexadecimal(egs.StringText[validEnd]))
				{
					++validEnd;
				}
				else
				{
					if (found_hash())
						break;
					++validEnd;
					validStart = validEnd;
				}
			}

			if (found_hash())
				break;

			egs.StringNumber = ++CurLine;
			validStart = validEnd = 0;
		}
		else
		{
			if (validEnd == -1)
				validEnd = egs.StringLength - 1;
			else if (selectionExists)
				validEnd = egs.SelStart;

			if (validEnd > 0 && IsHexadecimal(egs.StringText[validEnd - 1]))
			{
				// if cursor is on the hash, move it at the end
				while (validEnd < egs.StringLength && IsHexadecimal(egs.StringText[validEnd]))
					++validEnd;
			}
			validStart = validEnd;

			while (validStart > 0)
			{
				if (IsHexadecimal(egs.StringText[validStart - 1]))
				{
					--validStart;
				}
				else
				{
					if (found_hash())
						break;
					--validStart;
					validEnd = validStart;
				}
			}

			if (found_hash())
				break;

			egs.StringNumber = --CurLine;
			validEnd = -1;  // set it to the end of the previous line
		}
	}
	while (CurLine >= 0 && CurLine < editorInfo.TotalLines);

	if (!found_hash())
		return false;

	EditorSetPosition esp = {
		.StructSize = sizeof(EditorSetPosition),
		.CurLine = CurLine,
		.CurPos = forward ? validEnd : validStart,
		.CurTabPos = -1,
		.TopScreenLine = -1,
		.LeftPos = -1,
		.Overtype = -1,
	};

	EditorSelect editorSelect = {
		.StructSize = sizeof(EditorSelect),
		.BlockType = BTYPE_STREAM,
		.BlockStartLine = CurLine,
		.BlockStartPos = validStart,
		.BlockWidth = validEnd - validStart,
		.BlockHeight = 1,
	};

	PsInfo.EditorControl(editorId, ECTL_SELECT, {}, &editorSelect);
	PsInfo.EditorControl(editorId, ECTL_SETPOSITION, {}, &esp);
	PsInfo.EditorControl(editorId, ECTL_REDRAW, {}, {});

	return true;
}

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

static bool IsHTTPEditorController(intptr_t editorId)
{
	intptr_t requiredSize = PsInfo.EditorControl(editorId, ECTL_GETTITLE, 0, NULL);
	string title;
	title.resize(requiredSize);
	PsInfo.EditorControl(editorId, ECTL_GETTITLE, requiredSize, title.data());

	string_view titleView{ title.c_str() };

	constexpr string_view insecurePrefix = L"[INSECURE] ";
	if (titleView.starts_with(insecurePrefix))
		titleView.remove_prefix(insecurePrefix.size());

	return HasHTTPPrefix(titleView.data(), titleView.size());
}

int HTTPEditorController::ProcessKey(const INPUT_RECORD* Rec)
{
	if (Rec->EventType != KEY_EVENT)
		return FALSE;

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
		if (httpController.dldInProgress)  // prevent editor from closing if arguments were forwarded
		{
			if (!httpController.dldShouldCancel)
				panel.FireCancelDialog();

			return TRUE;
		}
	}

	if (NonePressed && Key == VK_F5)
	{
		if (!editorIds.contains(currentlyOpenEditorId))
			return FALSE;

		if (!editorInfoBuffers.contains(currentlyOpenEditorId))
			return FALSE;

		// show response headers
		panel.DisplayInfo(editorInfoBuffers[currentlyOpenEditorId]);
		return TRUE;
	}

	if (OnlyAnyShiftPressed && (Key == VK_F3 || Key == VK_RETURN))
	{
		if (Rec->Event.KeyEvent.bKeyDown)
			ExpandEditorSelection(currentlyOpenEditorId, false);

		return TRUE;
	}

	if ((OnlyAnyCtrlPressed || AnyShiftAndAnyCtrlPressed) && Key == VK_RETURN)
	{
		if (Rec->Event.KeyEvent.bKeyDown)
		{
			bool forward = OnlyAnyCtrlPressed;
			SelectNextHash(currentlyOpenEditorId, forward);
		}
		return TRUE;
	}

	if (OnlyAnyShiftPressed && Key == VK_F4)
	{
		if (httpController.dldInProgress)
			return TRUE;

		ExpandEditorSelection(currentlyOpenEditorId);

		// retrieve the selected text in order to forward it as the clipboard argument
		EditorInfo editorInfo = { sizeof(EditorInfo) };
		PsInfo.EditorControl(currentlyOpenEditorId, ECTL_GETINFO, NULL, &editorInfo);
		auto CurLine = editorInfo.CurLine;
		auto TotalLines = editorInfo.TotalLines;

		std::unordered_map<std::intptr_t, int> lineNumbers = { { CurLine, 0 } };

		EditorGetString egs = { sizeof(EditorGetString) };

		panel.osdd.selectedText.clear();

		while (lineNumbers.size() > 0)
		{
			// SelStart = -1 means that there is no selection
			// SelEnd = -1 means that the selection exceeds current line

			auto [StringNumber, direction] = *lineNumbers.begin();
			egs.StringNumber = StringNumber;
			lineNumbers.erase(lineNumbers.begin());

			PsInfo.EditorControl(currentlyOpenEditorId, ECTL_GETSTRING, NULL, &egs);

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
				panel.osdd.selectedText = LineSelection + panel.osdd.selectedText;
			else if (direction == 1 || direction == 0)
				panel.osdd.selectedText = panel.osdd.selectedText + LineSelection;

			// traverse adjacent lines if needed
			if ((direction == -1 || direction == 0) && StringNumber > 0)
				lineNumbers.insert({ StringNumber - 1, -1 });
			if ((direction == 1 || direction == 0) && StringNumber < TotalLines - 1)
				lineNumbers.insert({ StringNumber + 1, 1 });
		}

		std::deque<HTTPTemplate> httpTemplates;

		std::unordered_set<string> alreadySelected;
		for (const auto& [filename, selected] : std::views::zip(panel.osdd.httpTemplateFilenames, panel.osdd.selectedIndices))
		{
			if (selected)
				alreadySelected.insert(filename);
		}

		panel.osdd.httpTemplateFilenames.clear();
		panel.osdd.selectedIndices.clear();

		size_t priorityItemsCount = 0;

		for (const auto& item : panel.pp.Items)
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

			auto it = editorData.find(currentlyOpenEditorId);
			bool foundInEditorData = it != editorData.end() && it->second.filename == httpTemplate.Filename;
			if (foundInEditorData && alreadySelected.size() == 0 || alreadySelected.contains(item.FileName))
			{
				panel.osdd.selectedIndices.push_front(true);
				httpTemplates.push_front(httpTemplate);
				panel.osdd.httpTemplateFilenames.push_front(item.FileName);
				++priorityItemsCount;
			}
			else
			{
				panel.osdd.selectedIndices.push_back(false);
				httpTemplates.push_back(httpTemplate);
				panel.osdd.httpTemplateFilenames.push_back(item.FileName);
			}
		}

		if (priorityItemsCount >= 2)
		{
			// keep original order
			std::reverse(httpTemplates.begin(), httpTemplates.begin() + priorityItemsCount);
			std::reverse(panel.osdd.httpTemplateFilenames.begin(), panel.osdd.httpTemplateFilenames.begin() + priorityItemsCount);
		}

		if (HTTPDialogs::OpenSelection().ShowDialogEx(panel.osdd) == HTTPDialogs::OK_ID)
		{
			bool clipboardError = true;
			httpController.curlProgressArguments.clear();
			for (const auto& [selected, httpTemplate] : std::views::zip(panel.osdd.selectedIndices, httpTemplates))
			{
				if (!selected)
					continue;

				for (auto& arg : httpTemplate.arguments)
				{
					if (arg.retention == HTTPArgumentRetention::Clipboard)
					{
						arg.value = panel.osdd.selectedText;
						break;
					}
				}

				if (!panel.PrepareTemplateArguments(httpTemplate, clipboardError, true))
					continue;

				// TODO: send synchroactions for these, in order to have decoupling
				httpController.ScheduleDownload(httpTemplate, true);
			}
			httpController.WaitDownloadsWrapper();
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
			currentlyOpenEditorId = Info->EditorID;

			KeyBarLabel kbl[3];
			kbl[0] = {
				.Key = {
					.VirtualKeyCode = VK_F5,
					.ControlKeyState = 0,
			},
			.Text = GetMsg(MInfo),
			.LongText = GetMsg(MInfo),
			};
			kbl[1] = {
				.Key = {
					.VirtualKeyCode = VK_F4,
					.ControlKeyState = SHIFT_PRESSED,
			},
			.Text = GetMsg(MRequest),
			.LongText = GetMsg(MRequest),
			};
			kbl[2] = {
				.Key = {
					.VirtualKeyCode = VK_F3,
					.ControlKeyState = SHIFT_PRESSED,
			},
			.Text = GetMsg(MSelect),
			.LongText = GetMsg(MSelect),
			};
			KeyBarTitles kbt;
			if (IsHTTPEditorController(currentlyOpenEditorId))
			{
				kbt = { ARRAYSIZE(kbl), kbl };
				editorIds.insert(currentlyOpenEditorId);
			}
			else
			{
				// don't set F5 if not http editor
				kbt = KeyBarTitles{ ARRAYSIZE(kbl) - 1, kbl + 1 };
			}
			FarSetKeyBarTitles barTitles = { sizeof(FarSetKeyBarTitles), &kbt };
			PsInfo.EditorControl(currentlyOpenEditorId, ECTL_SETKEYBAR, {}, &barTitles);
		} break;
	case EE_CLOSE:
		{
			if (!editorIds.contains(Info->EditorID))
				break;
			editorIds.erase(Info->EditorID);
			editorInfoBuffers.erase(Info->EditorID);

			if (editorData.contains(Info->EditorID))
			{
				CURL* curl = editorData[Info->EditorID].curl;

				std::shared_ptr<DldData> dldData;  // this needs to be done in order to not cause a deadlock
				{
					std::shared_lock lock(httpController.completedDownloadsMutex);
					if (auto it = httpController.completedDownloads.find(curl); it != httpController.completedDownloads.end())
						dldData = it->second;
				}

				if (dldData)
					httpController.CleanupDownload(curl, dldData, false);
				editorData.erase(Info->EditorID);
			}
		} break;
	case EE_KILLFOCUS:
		{
			currentlyOpenEditorId = -1;
		} break;
	}

	return FALSE;
}

void HTTPEditorController::OpenEditor(const OpenEditorData& data)
{
	PsInfo.Editor(data.tempFile.c_str(), data.panelTitle.c_str(), 0, 0, -1, -1, EF_NONMODAL | EF_ENABLE_F6 | EF_DELETEONLYFILEONCLOSE | EF_IMMEDIATERETURN | EF_LOCKED, 1, 1, CP_DEFAULT);
	EditorInfo editorInfo = { sizeof(EditorInfo) };
	PsInfo.EditorControl(CURRENT_EDITOR, ECTL_GETINFO, {}, &editorInfo);
	editorIds.insert(editorInfo.EditorID);
	editorInfoBuffers[editorInfo.EditorID] = GetInfoBuffer(data.curl);
	editorData[editorInfo.EditorID] = { .filename = data.filename, .curl = data.curl };
}

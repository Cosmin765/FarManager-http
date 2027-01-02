#include "HTTP.hpp"
#include "HTTPEditorController.hpp"

PluginStartupInfo PsInfo;
FarStandardFunctions FSF;


HTTPclass::HTTPclass()
	: httpController(*this), editorController(*this), viewerController(*this)
{
	assert(test_StringSerializer());
	assert(test_HTTPTemplateSerializer());
}


void HTTPclass::GetOpenPanelInfo(OpenPanelInfo* Info)
{
	Info->StructSize = sizeof(*Info);
	Info->Flags = OPIF_SHOWNAMESONLY | OPIF_USEATTRHIGHLIGHTING;
	Info->CurDir = L"";

	static std::wstring Title = std::format(L" {} ", GetMsg(MTitle));
	Info->PanelTitle = Title.c_str();

	static WORD FKeys[] =
	{
		VK_F3, 0, MOpenView,
		VK_F4, 0, MOpenEdit,
		VK_F5, 0, MInfo,
		VK_F2, SHIFT_PRESSED, MGET,

		VK_F1, 0, NULL,
		VK_F1, SHIFT_PRESSED, NULL,
		VK_F3, SHIFT_PRESSED, NULL,
		VK_F5, SHIFT_PRESSED, NULL,
		VK_F6, SHIFT_PRESSED, NULL,
		VK_F8, SHIFT_PRESSED, NULL,
		VK_F5, LEFT_ALT_PRESSED, NULL,
		VK_F6, LEFT_ALT_PRESSED, NULL,
		VK_F6, 0, NULL,
		VK_F7, 0, NULL,
		VK_F8, 0, NULL,
	};

	static KeyBarLabel kbl[std::size(FKeys) / 3];
	static KeyBarTitles kbt = { std::size(kbl), kbl };

	for (size_t j = 0, i = 0; i < std::size(FKeys); i += 3, ++j)
	{
		kbl[j].Key.VirtualKeyCode = FKeys[i];
		kbl[j].Key.ControlKeyState = FKeys[i + 1];

		if (FKeys[i + 2])
		{
			kbl[j].Text = kbl[j].LongText = GetMsg(FKeys[i + 2]);
		}
		else
		{
			kbl[j].Text = kbl[j].LongText = L"";
		}
	}

	Info->KeyBar = &kbt;
}


bool HTTPclass::EnsureTemplatesPath()
{
	static bool checked = false;
	if (checked)
		return true;
	PluginSettings settings(MainGuid, PsInfo.SettingsControl);
	string templatesPath = settings.Get(0, L"TemplatesPath", L"");

	if (templatesPath.size() == 0)
	{
		// initialise the path
		wchar_t templatesPathArr[MAX_PATH] = L"C:\\FarManager-HTTP";
		const wchar_t* boxTitle = L"Templates Path";
		const wchar_t* boxSubTitle = L"Where will HTTP templates be stored?";

		for (;;)
		{
			PsInfo.InputBox(&MainGuid, &InputBoxGuid, boxTitle, boxSubTitle, boxTitle, templatesPathArr, templatesPathArr, MAX_PATH, {}, FIB_BUTTONS);

			std::error_code ec;
			if (std::filesystem::exists(templatesPathArr, ec) && !ec)
				break;

			if (std::filesystem::create_directories(templatesPathArr, ec) && !ec)
				break;

			intptr_t btn = BasicErrorMessage({ L"Error", L"Could not create templates directory", templatesPathArr, L"\x01", L"&Retry", L"&Ok"}, 2);
			if (btn == 0)  // retry
				continue;
			else
			{
				PsInfo.PanelControl(this, FCTL_CLOSEPANEL, 0, nullptr);
				return false;
			}
		}

		settings.Set(0, L"TemplatesPath", templatesPathArr);
		templatesPath = templatesPathArr;
	}

	string downloadsPath = settings.Get(0, L"DownloadsPath", L"");

	if (downloadsPath.size() == 0)
	{
		downloadsPath = concat(templatesPath, TEXT("\\Downloads"));
		for (;;)
		{
			std::error_code ec;
			if (std::filesystem::exists(downloadsPath, ec) && !ec)
				break;

			if (std::filesystem::create_directories(downloadsPath, ec) && !ec)
				break;

			intptr_t btn = BasicErrorMessage({ L"Error", L"Could not create downloads directory", downloadsPath.c_str(), L"\x01", L"&Retry", L"&Ok" }, 2);
			if (btn == 0)  // retry
				continue;
			else
			{
				PsInfo.PanelControl(this, FCTL_CLOSEPANEL, 0, nullptr);
				return false;
			}
		}

		settings.Set(0, L"DownloadsPath", downloadsPath.c_str());
	}

	checked = true;
	return true;
}


bool HTTPclass::IsValidTemplateExtension(const wchar_t* templateName)
{
	size_t nameLen = wcsnlen_s(templateName, MAX_PATH);
	if (nameLen < EXTENSION_LENGTH)
		return false;
	if (_wcsicmp(templateName + nameLen - EXTENSION_LENGTH, EXTENSION) != 0)
		return false;
	return true;
}


bool HTTPclass::IsValidTemplate(const PluginPanelItem& item, bool vebose = false)
{
	const wchar_t* fileName = item.FileName;
	
	// check extension
	if (!IsValidTemplateExtension(fileName))
	{
		if (vebose)
			BasicErrorMessage({ L"Error", L"Template extension not valid", L"\x01", L"&Ok" });
		return false;
	}

	HTTPTemplate tmpl;
	if (!DeserializeTemplateFromFile(fileName, tmpl, vebose))
		return false;

	if (tmpl.needsConverting)
		SerializeTemplateToFile(fileName, tmpl, false);

	return true;
}


bool HTTPclass::LoadTemplateItems()
{
	PluginSettings settings(MainGuid, PsInfo.SettingsControl);
	const wchar_t* templatesPath = settings.Get(0, L"TemplatesPath", L"");
	PluginPanelItem* ppi;
	size_t count;
	PsInfo.GetDirList(templatesPath, &ppi, &count);

	for (const auto& i : std::span(ppi, count))
	{
		//bool isDirectory = i.FileAttributes & FILE_ATTRIBUTE_DIRECTORY;
		//if (!isDirectory && !IsValidTemplate(i))  // TODO: implement directories
		if (!IsValidTemplate(i))
			continue;
		PutOneFile(templatesPath, i);
	}

	PsInfo.FreeDirList(ppi, count);

	return true;
}


void HTTPclass::CheckLoadedTemplates()
{
	for (size_t i = 0; i < pp.Items.size();)
	{
		const auto& item = pp.Items[i];
		string Filename = item.FileName;
		if (!IsValidTemplateExtension(Filename.c_str()))
			Filename = concat(Filename, EXTENSION);

		DWORD dwAttrib = GetFileAttributes(Filename.c_str());
		bool isFile = (dwAttrib != INVALID_FILE_ATTRIBUTES && !(dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
		if (!isFile)
		{
			pp.AddedItems.erase(item.FileName);
			pp.OwnerData.erase(std::next(pp.OwnerData.begin(), i));
			pp.StringData.erase(std::next(pp.StringData.begin(), i));
			pp.Items.erase(pp.Items.begin() + i);
		}
		else
		{
			++i;
		}
	}
}


int HTTPclass::GetFindData(PluginPanelItem*& pPanelItem, size_t& pItemsNumber, const OPERATION_MODES OpMode)
{
	if (!EnsureTemplatesPath())
		return false;
	CheckLoadedTemplates(); // remove items if they do not exist anymore
	if (!LoadTemplateItems())
		return false;

	pPanelItem = pp.Items.data();
	pItemsNumber = pp.Items.size();
	return true;
}


bool HTTPclass::PutOneFile(const string& SrcPath, const PluginPanelItem& PanelItem)
{
	string FileName = PanelItem.FileName;
	if (!SrcPath.empty() && !contains(PanelItem.FileName, L'\\'))
		FileName = concat(SrcPath, SrcPath.back() == L'\\' ? L"" : L"\\", FileName);

	bool isDirectory = PanelItem.FileAttributes & FILE_ATTRIBUTE_DIRECTORY;
	if (!isDirectory)
		FileName = FileName.substr(0, FileName.size() - EXTENSION_LENGTH);

	if (pp.AddedItems.find(FileName) != pp.AddedItems.end())
		return false;  // already added
	pp.AddedItems.insert(FileName);

	auto& NewItem = pp.Items.emplace_back(PanelItem);
	string& NewName = pp.StringData.emplace_back(FileName);

	NewItem.FileName = NewName.c_str();
	NewItem.AlternateFileName = {};  // access violation thrown if this is not set
	NewItem.Owner = pp.OwnerData.emplace_back(NullToEmpty(NewItem.Owner)).c_str();

	return true;
}


bool HTTPclass::PutFiles(const std::span<const PluginPanelItem> Files, const wchar_t* const SrcPath, const OPERATION_MODES)
{
	for (const auto& file : Files)
	{
		if (file.FileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;  // skip directories for now

		if (!IsValidTemplate(file, true))
			continue;

		PutOneFile(SrcPath, file);
	}
	return true;
}


bool HTTPclass::DeserializeTemplateFromFile(const wchar_t* filename, HTTPTemplate& httpTemplate, bool verbose)
{
	string Filename = filename;
	if (!IsValidTemplateExtension(Filename.c_str()))
		Filename = concat(Filename, EXTENSION);

	HANDLE templateFile = CreateFile(Filename.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (templateFile == INVALID_HANDLE_VALUE)
	{
		BasicErrorMessage({ L"Error", L"Error opening template file", Filename.c_str(), LastWinAPIError().get(), L"\x01", L"&Ok"});
		return false;
	}
	SCOPE_EXIT{ CloseHandle(templateFile); };
	DWORD bufferSize = GetFileSize(templateFile, NULL);
	std::vector<uint8_t> templateBuffer(bufferSize);
	DWORD bytesRead;
	if (!ReadFile(templateFile, templateBuffer.data(), bufferSize, &bytesRead, NULL))
	{
		if (verbose)
			BasicErrorMessage({ L"Error", L"Error reading from template file", Filename.c_str(), LastWinAPIError().get(), L"\x01", L"&Ok"});
		return false;
	}

	try
	{
		std::span<uint8_t> remaining = httpTemplate.Deserialize(templateBuffer);
		if (remaining.size_bytes() > 0)
			throw std::runtime_error("Residual buffer remained");
	}
	catch (std::runtime_error e)
	{
		if (verbose)
		{
			string errWide = MultiByteToWideChar(e.what());
			BasicErrorMessage({ L"Error", L"Error deserializing from template file", Filename.c_str(), errWide.c_str(), L"\x01", L"&Ok"});
		}
		return false;
	}
	httpTemplate.filename = Filename;
	return true;
}


bool HTTPclass::SerializeTemplateToFile(const wchar_t* filename, const HTTPTemplate& httpTemplate, bool verbose)
{
	string Filename = filename;
	if (!IsValidTemplateExtension(Filename.c_str()))
		Filename = concat(Filename, EXTENSION);

	std::vector<uint8_t> templateBuffer;
	httpTemplate.Serialize(templateBuffer);

	HANDLE templateFile = CreateFile(Filename.c_str(), GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (templateFile == INVALID_HANDLE_VALUE)
	{
		if (verbose)
			BasicErrorMessage({ L"Error", L"Error creating template file", Filename.c_str(), LastWinAPIError().get(), L"\x01", L"&Ok" });
		return false;
	}
	else
	{
		if (!WriteFile(templateFile, templateBuffer.data(), (DWORD)templateBuffer.size(), NULL, NULL))
		{
			if (verbose)
				BasicErrorMessage({ L"Error", L"Error writing to template file", Filename.c_str(), LastWinAPIError().get(), L"\x01", L"&Ok" });
			return false;
		}
		CloseHandle(templateFile);
		return true;
	}
}


void HTTPclass::DisplayInfo(const std::string& buffer)
{
	if (WaitForSingleObject(showingHeaders, 0) == WAIT_OBJECT_0)
	{
		// already showing
		return;
	}
	SetEvent(showingHeaders);
	SCOPE_EXIT{ ResetEvent(showingHeaders); };

	wchar_t headersFilepath[MAX_PATH + 1];
	headersFilepath[MAX_PATH] = TEXT('\0');
	if (!GetTempPathWithExtension(headersFilepath, MAX_PATH, TEXT(".headers")))
	{
		BasicErrorMessage({ L"Error", L"Could not reserve name for headers file", LastWinAPIError().get(), L"\x01", L"&Ok" });
		return;
	}

	{
		HANDLE hFile = CreateFile(headersFilepath, GENERIC_WRITE, FILE_SHARE_READ, {}, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, {});
		if (hFile == INVALID_HANDLE_VALUE)
		{
			BasicErrorMessage({ L"Error", L"Could not create headers file", LastWinAPIError().get(), L"\x01", L"&Ok" });
			return;
		}
		SCOPE_EXIT{ CloseHandle(hFile); };
		DWORD written;
		if (!WriteFile(hFile, buffer.c_str(), static_cast<DWORD>(buffer.size()), &written, {}))
		{
			BasicErrorMessage({ L"Error", L"Could not write to headers file", LastWinAPIError().get(), L"\x01", L"&Ok" });
			return;
		}
	}

	PsInfo.Editor(headersFilepath, headersFilepath, 0, 0, -1, -1, EF_NONMODAL | EF_ENABLE_F6 | EF_DELETEONLYFILEONCLOSE | EF_IMMEDIATERETURN | EF_LOCKED, 1, 1, CP_DEFAULT);
}


void HTTPclass::FireCancelDialog()
{
	httpController.PauseDownloads();
	PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSSTATE, TBPS_PAUSED, {});
	PluginDialogBuilder Builder(PsInfo, MainGuid, ConfigDialogGuid, MCancelDownload, TEXT("Download_Cancel"), {}, {}, FDLG_WARNING);

	int buttonIds[] = { MYes, MNo, MShowPartial };
	constexpr intptr_t D_YES = 0;
	constexpr intptr_t D_NO = 1;
	constexpr intptr_t D_SHOW_PARTIAL = 2;

	Builder.AddButtons(std::size(buttonIds), buttonIds, D_NO);

	intptr_t result = Builder.ShowDialogEx();

	if (result == D_YES || result == D_SHOW_PARTIAL)
	{
		PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSSTATE, TBPS_NOPROGRESS, {});
		httpController.CancelDownloads(result == D_SHOW_PARTIAL);
	}
	PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSSTATE, TBPS_NORMAL, {});
	httpController.ResumeDownloads();  // allow the download thread to continue
}


const std::vector<PluginPanelItem>& HTTPclass::GetItems()
{
	return pp.Items;
}


int HTTPclass::ProcessKey(const INPUT_RECORD* Rec)
{
	const auto Key = Rec->Event.KeyEvent.wVirtualKeyCode;
	const auto ControlState = Rec->Event.KeyEvent.dwControlKeyState;

	const bool
		NonePressed = check_control(ControlState, none_pressed),
		OnlyAnyShiftPressed = check_control(ControlState, any_shift_pressed),
		OnlyAnyAltPressed = check_control(ControlState, any_alt_pressed);

	if (Key == VK_ESCAPE)
	{
		if (!httpController.AreDownloadsInProgress())
			return FALSE;

		if (httpController.ShouldDownloadsCancel())
			return FALSE;

		if (processingResponse)
			return FALSE;

		FireCancelDialog();

		return TRUE;
	}

	if (httpController.AreDownloadsInProgress())
		return TRUE;  // don't handle any other event

	if (OnlyAnyShiftPressed && Key == VK_F2)
	{
		HTTPTemplate httpTemplate;
		httpTemplate.verb = HTTPVerb::GET;
		PluginDialogBuilder Builder(PsInfo, MainGuid, ConfigDialogGuid, MEphemeralGET, TEXT("Ephemeral_GET"));
		Builder.AddText(TEXT("&URL"));
		Builder.AddEditField(httpTemplate.url, 100, TEXT("Ephemeral_GET"), false);
		Builder.AddSeparator();
		Builder.AddText(TEXT("Mode"));
		int edit = 1;
		int messageIds[] = { MView, MEdit };
		Builder.AddRadioButtons(&edit, std::size(messageIds), messageIds);
		Builder.AddOKCancel(MOk, MCancel);
		if (Builder.ShowDialog() && httpTemplate.url.size() > 0)
			httpController.ScheduleDownload(httpTemplate, static_cast<bool>(edit));

		httpController.WaitDownloads();
		return TRUE;
	}

	if (NonePressed && (Key == VK_F3 || Key == VK_F4 || Key == VK_F5))
	{
		bool edit = Key == VK_F4;
		bool headOnly = Key == VK_F5;

		bool skipClipboard = false;

		PanelInfo panelInfo = { sizeof(PanelInfo) };
		PsInfo.PanelControl(this, FCTL_GETPANELINFO, 0, &panelInfo);

		for (size_t itemNumber = 0; itemNumber < panelInfo.SelectedItemsNumber; ++itemNumber)
		{
			if (const size_t Size = PsInfo.PanelControl(this, FCTL_GETSELECTEDPANELITEM, itemNumber, {}))
			{
				PluginPanelItem* ppi = reinterpret_cast<PluginPanelItem*>(malloc(Size));
				SCOPE_EXIT{ free(ppi); };

				FarGetPluginPanelItem gpi{ sizeof(gpi), Size, ppi };
				PsInfo.PanelControl(this, FCTL_GETSELECTEDPANELITEM, itemNumber, &gpi);

				if (wcsncmp(ppi->FileName, TEXT(".."), MAX_PATH) == 0)
					continue;

				HTTPTemplate httpTemplate;
				if (!DeserializeTemplateFromFile(ppi->FileName, httpTemplate))
					continue;

				if (!PrepareTemplateArguments(httpTemplate, skipClipboard, false))
					continue;

				if (headOnly)
					httpTemplate.verb = HTTPVerb::HEAD;

				httpController.ScheduleDownload(httpTemplate, edit);
			}
		}

		httpController.WaitDownloads();
		return TRUE;
	}

	if (Key == VK_F4 && (OnlyAnyShiftPressed || OnlyAnyAltPressed))
	{
		bool inPlaceEdit = OnlyAnyAltPressed;

		// create the template file

		intptr_t result = -1;

		HTTPDialogs::TemplateDialogData templateDlgData{};
		HTTPTemplate& httpTemplate = templateDlgData.httpTemplate;
		std::vector<HTTPArgument>& arguments = httpTemplate.arguments;
		std::vector<Header>& requestHeaders = httpTemplate.requestHeaders;

		int& addArgId = templateDlgData.addArgId;
		int& editSelectedArgId = templateDlgData.editSelectedArgId;
		int& removeSelectedArgId = templateDlgData.removeSelectedArgId;
		int& removeAllArgsId = templateDlgData.removeAllArgsId;
		int& listSelectedArg = templateDlgData.listSelectedArg;

		int& addHeaderId = templateDlgData.addHeaderId;
		int& editSelectedHeaderId = templateDlgData.editSelectedHeaderId;
		int& removeSelectedHeaderId = templateDlgData.removeSelectedHeaderId;
		int& removeAllHeadersId = templateDlgData.removeAllHeadersId;
		int& listSelectedHeader = templateDlgData.listSelectedHeader;

		if (inPlaceEdit)
		{
			// load the current file into httpTemplate
			if (const size_t Size = PsInfo.PanelControl(this, FCTL_GETCURRENTPANELITEM, 0, {}))
			{
				PluginPanelItem* ppi = (PluginPanelItem*)malloc(Size);
				FarGetPluginPanelItem gpi{ sizeof(gpi), Size, ppi };
				PsInfo.PanelControl(this, FCTL_GETCURRENTPANELITEM, 0, &gpi);
				SCOPE_EXIT{ free(ppi); };

				if (wcsncmp(ppi->FileName, TEXT(".."), MAX_PATH) == 0)
					return FALSE; // not handled

				if (!DeserializeTemplateFromFile(ppi->FileName, httpTemplate))
					return TRUE;  // event was handled

				templateDlgData.filename = std::filesystem::path(ppi->FileName).filename();
			}
		}

		auto ValidArgument = [&](const HTTPArgument& argument, int argIndex = -1) -> bool
			{
				if (argument.retention != HTTPArgumentRetention::Clipboard) return true;

				for (size_t i = 0; i < arguments.size(); ++i)
				{
					if (i == argIndex) continue;  // same argument
					const auto& arg = arguments[i];
					if (arg.retention == HTTPArgumentRetention::Clipboard)
					{
						BasicErrorMessage({ L"Error", L"Cannot have multiple arguments with Clipboard retention", L"\x01", L"&Ok" });
						return false;
					}
				}
				return true;
			};

		do
		{
			result = HTTPDialogs::Template().ShowDialogEx(templateDlgData);
			if (result == addArgId)
			{
				// configure argument
				HTTPArgument argument{};
				if (HTTPDialogs::Argument().ShowDialogEx(argument) == HTTPDialogs::OK_ID)
					if (ValidArgument(argument))
						arguments.push_back(argument);
			}
			else if (result == editSelectedArgId)
			{
				if (listSelectedArg == -1)
					BasicErrorMessage({ L"Error", L"No argument was selected", L"\x01", L"&Ok" });
				else if (listSelectedArg >= 0 && static_cast<size_t>(listSelectedArg) < arguments.size())
				{
					HTTPArgument argument = arguments[listSelectedArg];
					if (HTTPDialogs::Argument().ShowDialogEx(argument) == HTTPDialogs::OK_ID)
						if (ValidArgument(argument, static_cast<size_t>(listSelectedArg)))
							arguments[listSelectedArg] = argument;
				}
			}
			else if (result == removeSelectedArgId)
			{
				if (listSelectedArg >= 0 && listSelectedArg < (int)arguments.size())
					arguments.erase(arguments.begin() + listSelectedArg);
			}
			else if (result == removeAllArgsId)
			{
				arguments.clear();
			}
			else if (result == addHeaderId)
			{
				Header requestHeader;
				if (HTTPDialogs::RequestHeader().ShowDialogEx(requestHeader) == HTTPDialogs::OK_ID)
					requestHeaders.push_back(requestHeader);
			}
			else if (result == editSelectedHeaderId)
			{
				if (listSelectedHeader == -1)
					BasicErrorMessage({ L"Error", L"No header was selected", L"\x01", L"&Ok" });
				else if (listSelectedHeader >= 0 && listSelectedHeader < (int)requestHeaders.size())
				{
					Header requestHeader = requestHeaders[listSelectedHeader];
					if (HTTPDialogs::RequestHeader().ShowDialogEx(requestHeader) == HTTPDialogs::OK_ID)
						requestHeaders[listSelectedHeader] = requestHeader;
				}
			}
			else if (result == removeSelectedHeaderId)
			{
				if (listSelectedHeader >= 0 && listSelectedHeader < (int)requestHeaders.size())
					requestHeaders.erase(requestHeaders.begin() + listSelectedHeader);
			}
			else if (result == removeAllHeadersId)
			{
				requestHeaders.clear();
			}
		}
		while (result > HTTPDialogs::CANCEL_ID);

		if (result == HTTPDialogs::OK_ID)
		{
			// save the template
			PluginSettings settings(MainGuid, PsInfo.SettingsControl);
			string templatesPath = settings.Get(0, L"TemplatesPath", L"");
			string filename = concat(templatesPath, templatesPath.back() == L'\\'? L"" : L"\\", templateDlgData.filename);

			if (SerializeTemplateToFile(filename.c_str(), httpTemplate))
				SynchroService::SendSynchroAction(std::make_unique<SynchroAction>(SynchroActionType::UPDATE_PANEL));
		}

		return TRUE;
	}

	return FALSE;
}


bool HTTPclass::PrepareTemplateArguments(HTTPTemplate& httpTemplate, bool& clipboardError, bool skipClipboard)
{
	for (auto& arg : httpTemplate.arguments)
	{
		if (arg.retention == HTTPArgumentRetention::AskEverytime)
		{
			PluginDialogBuilder Builder(PsInfo, MainGuid, ConfigDialogGuid, MHTTPArgumentValue, TEXT("Argument_Retention"));

			string fname = httpTemplate.filename;
			if (fname.rfind(L'\\') != string::npos)
				fname = fname.substr(fname.rfind(L'\\') + 1);
			string tName = std::format(TEXT("Template Name: {}"), fname.substr(0, fname.size() - EXTENSION_LENGTH));

			Builder.AddSeparator(tName.c_str());

			Builder.AddText(TEXT("&Name"));
			Builder.AddReadonlyEditField(arg.name.c_str(), 100);

			Builder.AddSeparator();

			Builder.AddText(TEXT("&Value"));
			string historyId = concat(TEXT("Argument_"), arg.name);
			string newValue = arg.value;
			Builder.AddEditField(newValue, 100, historyId.c_str(), false);

			Builder.AddOKCancel(MOk, MCancel);

			if (Builder.ShowDialog())
			{
				arg.value = trim(string(newValue));
			}
			else
			{
				return false;
			}
		}
		else if (arg.retention == HTTPArgumentRetention::Clipboard)
		{
			if (skipClipboard)
				continue;

			if (clipboardError)
				return false;

			if (!OpenClipboard(NULL))
			{
				BasicErrorMessage({ L"Error", L"Error opening clipboard", LastWinAPIError().get(), L"\x01", L"&Ok" });
				clipboardError = true;
				return false;
			}

			SCOPE_EXIT{ CloseClipboard(); };

			HANDLE hData = GetClipboardData(CF_UNICODETEXT);
			if (hData == NULL)
			{
				BasicErrorMessage({ L"Error", L"No text in clipboard", LastWinAPIError().get(), L"\x01", L"&Ok" });
				clipboardError = true;
				return false;
			}

			wchar_t* clipboardTextPtr = reinterpret_cast<wchar_t*>(GlobalLock(hData));
			if (clipboardTextPtr == NULL)
			{
				BasicErrorMessage({ L"Error", L"Could not lock clipboard", LastWinAPIError().get(), L"\x01", L"&Ok" });
				clipboardError = true;
				return false;
			}

			SCOPE_EXIT{ GlobalUnlock(hData); };

			arg.value = trim(string(clipboardTextPtr));
		}
	}

	if (httpTemplate.verb == HTTPVerb::POST)
	{
		// set body

		string widePostdata;

		PluginDialogBuilder Builder(PsInfo, MainGuid, ConfigDialogGuid, MHTTPPostdata, TEXT("HTTP_Postdata"));
		Builder.AddEditField(widePostdata, 100, {}, false);
		Builder.AddOKCancel(MOk, MCancel);

		if (!Builder.ShowDialog())  // cancelled
			return false;

		httpTemplate.postdata = WideCharToMultiByte(widePostdata);

		if (IsValidJSON(httpTemplate.postdata))
		{
			auto& headers = httpTemplate.requestHeaders;
			Header header = { TEXT("content-type"), TEXT("application/json") };
			if (std::find(headers.begin(), headers.end(), header) == headers.end())
				httpTemplate.requestHeaders.push_back(header);
		}
	}

	return true;
}


intptr_t HTTPclass::ProcessPanelEventW(const ProcessPanelEventInfo* Info)
{
	switch (Info->Event)
	{
	case FE_COMMAND:
		{
			string url = static_cast<const wchar_t*>(Info->Param);
			wchar_t* url_p = url.data();

			url_p = FSF.LTrim(url_p);
			url_p = FSF.RTrim(url_p);
			
			if (!httpController.HasHTTPPrefix(url_p))
				return FALSE;

			if (httpController.AreDownloadsInProgress())
				return TRUE;

			HTTPTemplate httpTemplate { .url = url_p, .verb = HTTPVerb::GET };

			httpController.ScheduleDownload(httpTemplate, true);
			httpController.WaitDownloads();
			PsInfo.PanelControl(this, FCTL_SETCMDLINE, {}, (void*)L"");
			return TRUE;
		}
		break;
	}
	return FALSE;
}


intptr_t HTTPclass::ProcessSynchroEventW(SynchroAction* action)
{
	SCOPE_EXIT{
		SetEvent(action->executedEvent);
		if (action->heap)
		{
			delete action;
		}
	};

	switch (action->type)
	{
	case SynchroActionType::UPDATE_PANEL:
		{
			PsInfo.PanelControl(this, FCTL_UPDATEPANEL, 1, {});
			PsInfo.PanelControl(this, FCTL_REDRAWPANEL, NULL, {});
		} break;
	case SynchroActionType::SAVE_SCREEN:
		{
			SynchroDataAction<HANDLE>* _action = dynamic_cast<SynchroDataAction<HANDLE>*>(action);
			HANDLE& screen = _action->arg;
			screen = PsInfo.SaveScreen(0, 0, -1, -1);
		} break;
	case SynchroActionType::RESTORE_SCREEN:
		{
			SynchroDataAction<HANDLE>* _action = dynamic_cast<SynchroDataAction<HANDLE>*>(action);
			HANDLE& screen = _action->arg;
			PsInfo.RestoreScreen(screen);
		} break;
	case SynchroActionType::SHOW_PROGRESS:
		{
			if (httpController.AreDownloadsPaused())
				break;  // discard the event

			uint64_t dlSpeed = httpController.GetDownloadsSpeed();

			string dlSpeedMsg;
			if (dlSpeed < (1 << 10))
				dlSpeedMsg = std::format(L"Speed {} b/s", dlSpeed);
			else if (dlSpeed < (1 << 20))
				dlSpeedMsg = std::format(L"Speed {:.2f} Kb/s", (float)dlSpeed / (1 << 10));
			else if (dlSpeed < (1 << 30))
				dlSpeedMsg = std::format(L"Speed {:.2f} Mb/s", (float)dlSpeed / (1 << 20));
			else
				dlSpeedMsg = std::format(L"Speed {:.2f} Gb/s", (float)dlSpeed / (1 << 30));

			if (httpController.GetDownloadsInProgressCount() == 1)
			{
				auto currentDld = httpController.GetOneDownload();
				const auto& dlnow = currentDld->dlnow;
				const auto& dltotal = currentDld->dltotal;
				if (dltotal == 0)
				{
					const wchar_t* MsgItems[]{ TEXT("Reading from URL"), currentDld->wideUrl.c_str(), dlSpeedMsg.c_str() };
					PsInfo.Message(&MainGuid, &DldInfoMsg, 0, TEXT("DldInfo"), MsgItems, std::size(MsgItems), 0);
				}
				else
				{
					curl_off_t dlnowLoaded = dlnow.load();
					curl_off_t dltotalLoaded = dltotal.load();

					float percent = 100 * (float)dlnowLoaded / (float)dltotalLoaded;
					string sizeFormatted;
					if (dltotalLoaded < (1 << 10))
						sizeFormatted = std::format(TEXT("Downloaded {} / {} bytes [{:.2f}%]"), dlnowLoaded, dltotalLoaded, percent);
					else if (dltotalLoaded < (1 << 20))
						sizeFormatted = std::format(TEXT("Downloaded {:.2f} / {:.2f} Kb [{:.2f}%]"), (float)dlnowLoaded / (1 << 10), (float)dltotalLoaded / (1 << 10), percent);
					else if (dltotalLoaded < (1 << 30))
						sizeFormatted = std::format(TEXT("Downloaded {:.2f} / {:.2f} Mb [{:.2f}%]"), (float)dlnowLoaded / (1 << 20), (float)dltotalLoaded / (1 << 20), percent);
					else
						sizeFormatted = std::format(TEXT("Downloaded {:.2f} / {:.2f} Gb [{:.2f}%]"), (float)dlnowLoaded / (1 << 30), (float)dltotalLoaded / (1 << 30), percent);

					const wchar_t* MsgItems[]{ TEXT("Reading from URL"), currentDld->wideUrl.c_str(), sizeFormatted.c_str(), dlSpeedMsg.c_str() };
					PsInfo.Message(&MainGuid, &ProgressMsg, 0, TEXT("DldProgress"), MsgItems, std::size(MsgItems), 0);

					ProgressValue pv = { sizeof(ProgressValue) };
					pv.Completed = dlnowLoaded;
					pv.Total = dltotalLoaded;
					PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSVALUE, 0, &pv);
				}
			}
			else
			{
				// display downloads count
				string msg = std::format(L"Executing in parallel {} requests", httpController.GetDownloadsInProgressCount());

				const wchar_t* MsgItems[]{ TEXT(""), msg.c_str(), dlSpeedMsg.c_str() };
				PsInfo.Message(&MainGuid, &DldInfoMsg, 0, TEXT("DldProgress"), MsgItems, std::size(MsgItems), 0);
			}
		} break;
	case SynchroActionType::FUNCTION:
		{
			SynchroFunctionAction* _action = dynamic_cast<SynchroFunctionAction*>(action);
			_action->func(_action->arg);
		} break;
	default:
		std::unreachable();
	}
	return 1;
}


bool HTTPclass::ProcessResponse(CURL* curl, std::shared_ptr<DldData> dldData)
{
	processingResponse = true;
	SCOPE_EXIT{ processingResponse = false; };
	const auto& curlCode = dldData->result;
	bool partialStateOk = curlCode == CURLE_ABORTED_BY_CALLBACK && httpController.ShouldShowPartialResponse();
	if (curlCode != CURLE_OK && !partialStateOk)
	{
		if (curlCode != CURLE_ABORTED_BY_CALLBACK && !httpController.ShouldDownloadsCancel())
		{
			SynchroService::SendSynchroAction(SynchroFunctionAction([=](void*)
				{
					string errorMessage = MultiByteToWideChar(curl_easy_strerror(curlCode));
					BasicErrorMessage({ L"HTTP error", dldData->wideUrl.c_str(), errorMessage.c_str(), L"\x01", L"&Ok" });
				})).Wait(); // execute sync
		}
		httpController.CleanupDownload(curl, dldData);
		return false;
	}

	if (dldData->httpTemplate.verb == HTTPVerb::HEAD)
	{
		SynchroService::SendSynchroAction(SynchroFunctionAction([&](void*)
			{
				DisplayInfo(httpController.GetInfoBuffer(curl));
				httpController.CleanupDownload(curl, dldData);
			})).Wait(); // execute sync

		return true;
	}

	string fileExtension;
	switch (httpController.GetHTTPContentType(curl))
	{
	case ContentType::JSON:
		fileExtension = L".json";
		{
			// prettify
			SetFilePointer(dldData->tempFileHandle, 0, 0, FILE_BEGIN);
			std::string responseBody;
			responseBody.resize(GetFileSize(dldData->tempFileHandle, NULL));
			DWORD read;
			if (ReadFile(dldData->tempFileHandle, responseBody.data(), static_cast<DWORD>(responseBody.size()), &read, NULL) && read == static_cast<DWORD>(responseBody.size()))
			{
				try
				{
					responseBody = nlohmann::ordered_json::parse(responseBody).dump(4);
				}
				catch (const nlohmann::ordered_json::parse_error&) {}
				SetFilePointer(dldData->tempFileHandle, 0, 0, FILE_BEGIN);
				DWORD written;
				if (WriteFile(dldData->tempFileHandle, responseBody.c_str(), static_cast<DWORD>(responseBody.size()), &written, NULL) && written == static_cast<DWORD>(responseBody.size()))
					SetEndOfFile(dldData->tempFileHandle);
			}
		}
		break;
	case ContentType::HTML:
		fileExtension = L".html";
		break;
	case ContentType::Other:
	default:
		fileExtension = L"";
	}

	CloseHandle(dldData->tempFileHandle);
	dldData->tempFileHandle = INVALID_HANDLE_VALUE;

	if (fileExtension.size() > 0)
	{
		string oldName = dldData->tempFile;
		size_t len = wcslen(dldData->tempFile);
		wcscpy_s(dldData->tempFile + len, MAX_PATH - len, fileExtension.c_str());
		if (!MoveFile(oldName.c_str(), dldData->tempFile))
		{
			BasicErrorMessage({ L"HTTP error", L"Could not add extension", LastWinAPIError().get(), L"\x01", L"&Ok"});
			httpController.CleanupDownload(curl, dldData);
			return false;
		}
	}

	SynchroService::SendSynchroAction(SynchroFunctionAction([&](void*)
		{
			string panelTitle = dldData->wideUrl.c_str();
			if (dldData->httpTemplate.skipVerifySSL)
				panelTitle = TEXT("[INSECURE] ") + panelTitle;

			OpenData openData{
				.filename = dldData->tempFile,
				.panelTitle = panelTitle,
				.curl = curl,
				.httpTemplate = dldData->httpTemplate,
				.requireUpRefreshFirst = dldData->fromRefresh,
			};

			// open response buffer in viewer/editor
			if (dldData->edit)
			{
				editorController.OpenEditor(openData);
			}
			else
			{
				viewerController.OpenViewer(openData);
			}
		})).Wait();

	return true;
}

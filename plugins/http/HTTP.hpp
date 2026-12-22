#pragma once

#include "headers.hpp"
#include "HTTPEditorController.hpp"
#include "HTTPViewerController.hpp"
#include "structs.hpp"
#include "dialogs.hpp"

extern HANDLE PanelHandle;

struct PluginPanel
{
	void clear()
	{
		Items.clear();
		StringData.clear();
		OwnerData.clear();
	}

	std::vector<PluginPanelItem> Items;
	// Lists for stable item addresses
	std::list<string> StringData;
	std::list<string> OwnerData;
	std::unordered_set<string> AddedItems;
};

class HTTPclass;

struct CurlProgressArgument
{
	HTTPclass* panel = nullptr;
	CURL* curl = nullptr;
};

class HTTPclass
{
public:
	HTTPclass();
	~HTTPclass();

	// Exports

	void GetOpenPanelInfo(OpenPanelInfo* info);
	int GetFindData(PluginPanelItem*& pPanelItem, size_t& pItemsNumber, const OPERATION_MODES OpMode);
	bool PutFiles(std::span<const PluginPanelItem> Files, const wchar_t* SrcPath, OPERATION_MODES OpMode);
	int ProcessKey(const INPUT_RECORD* Rec);
	void DisplayInfo(const std::string& buffer);
	intptr_t ProcessPanelEventW(const ProcessPanelEventInfo* Info);
	intptr_t ProcessSynchroEventW(SynchroAction* event);

	// send blocking event to synchro
	void SendSynchroAction(const SynchroAction& event);
	// send async event to synchro
	void SendSynchroAction(std::unique_ptr<SynchroAction> event);

	// TODO: make these private again, if possible
	bool DeserializeTemplateFromFile(const wchar_t* filename, HTTPTemplate& httpTemplate, bool verbose = true);
	bool ScheduleDownload(HTTPTemplate& httpTemplate, bool edit = false);
	void WaitDownloadsWrapper();
	bool PrepareTemplateArguments(HTTPTemplate& httpTemplate, bool& clipboardError, bool skipClipboard = false);
	void CleanupDownload(CURL* curl, std::shared_ptr<DldData> dldData, bool removeFile = true);
	void FireCancelDialog();

private:
	// Internals

	void CheckLoadedTemplates();
	bool EnsureTemplatesPath();
	bool IsValidTemplate(const PluginPanelItem& item, bool verbose);
	bool IsValidTemplateExtension(const wchar_t* templateName);
	bool SerializeTemplateToFile(const wchar_t* filename, const HTTPTemplate& httpTemplate, bool verbose = true);
	bool LoadTemplateItems();
	bool PutOneFile(const string& srcPath, const PluginPanelItem& panelItem);

	// obtains the value for the content-type header
	// a call to ObtainHttpHeaders needs to be made before calling this function
	ContentType GetHTTPContentType(CURL* curl);

	void CurlPerformDaemon();
	void WaitDownloads();
	bool ProcessResponse(CURL* curl, std::shared_ptr<DldData> dldData);

public:
	std::shared_mutex downloadsInProgressMutex;
	std::shared_mutex completedDownloadsMutex;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> downloadsInProgress;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> completedDownloads;
	std::atomic<bool> dldShouldCancel = false;
	std::atomic<bool> dldInProgress = false;
	std::atomic<bool> processingResponse = false;
	std::atomic<HANDLE> dldShouldRun = CreateEvent({}, TRUE, FALSE, {});
	std::vector<std::unique_ptr<CurlProgressArgument>> curlProgressArguments;

	HTTPEditorController editorController;
	HTTPViewerController viewerController;

	// TODO: make these private again if possible
	PluginPanel pp;
	HTTPDialogs::OpenSelectionDialogData osdd;

private:
	CURLM* curlm = nullptr;
	HANDLE hCurlThread = NULL;
	HANDLE hWaitThread = NULL;
	HANDLE synchroActionExecuted = CreateEvent({}, TRUE, TRUE, {});
	HANDLE synchroMutex = CreateMutex({}, FALSE, {});
	HANDLE showingHeaders = CreateEvent({}, TRUE, FALSE, {});

	// progress state
	std::deque<std::pair<unsigned __int64, unsigned __int64>> dlEvents;

	static constexpr wchar_t EXTENSION[] = L".htmpl";
	static constexpr size_t EXTENSION_LENGTH = std::size(EXTENSION) - 1;
};

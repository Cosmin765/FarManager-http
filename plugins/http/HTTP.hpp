#include "headers.hpp"
#include "guid.hpp"
#include "version.hpp"
#include "HTTPLng.hpp"
#include "structs.hpp"
#include "SynchroActions.hpp"
#include "local_util.hpp"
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

struct DldData
{
	HTTPTemplate httpTemplate;
	bool edit = false;
	const std::string url;
	const string wideUrl;
	curl_slist* headers = nullptr;
	std::string postdata;
	CURLcode result = CURLE_ABORTED_BY_CALLBACK;
	HANDLE completed = CreateEvent({}, TRUE, FALSE, {});
	wchar_t tempFile[MAX_PATH + 1]{};
	HANDLE tempFileHandle = INVALID_HANDLE_VALUE;
	std::atomic<curl_off_t> dlnow = 0;
	std::atomic<curl_off_t> dltotal = 0;

	DldData(HTTPTemplate _httpTemplate, bool _edit, std::string _url, string _wideUrl)
		: httpTemplate(std::move(_httpTemplate)), edit(_edit), url(std::move(_url)), wideUrl(std::move(_wideUrl)) {}
};

struct PanelDldData
{
	string filename;
	CURL* curl;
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
	std::string GetInfoBuffer(CURL* curl);
	void DisplayInfo(const std::string& buffer);
	int ProcessEditorKey(const INPUT_RECORD* Rec);
	intptr_t ProcessPanelEventW(const ProcessPanelEventInfo* Info);
	intptr_t ProcessSynchroEventW(SynchroAction* event);
	intptr_t ProcessEditorEventW(const ProcessEditorEventInfo* Info);
	intptr_t ProcessViewerEventW(const ProcessViewerEventInfo* Info);

	// send blocking event to synchro
	void SendSynchroAction(const SynchroAction& event);
	// send async event to synchro
	void SendSynchroAction(std::unique_ptr<SynchroAction> event);

private:
	// Internals

	void CheckLoadedTemplates();
	bool EnsureTemplatesPath();
	bool IsValidTemplate(const PluginPanelItem& item, bool verbose);
	bool IsValidTemplateExtension(const wchar_t* templateName);
	bool DeserializeTemplateFromFile(const wchar_t* filename, HTTPTemplate& httpTemplate, bool verbose = true);
	bool SerializeTemplateToFile(const wchar_t* filename, const HTTPTemplate& httpTemplate, bool verbose = true);
	bool LoadTemplateItems();
	bool PutOneFile(const string& srcPath, const PluginPanelItem& panelItem);

	// obtains the value for the content-type header
	// a call to ObtainHttpHeaders needs to be made before calling this function
	ContentType GetHTTPContentType(CURL* curl);

	void CurlPerformDaemon();
	bool ScheduleDownload(HTTPTemplate& httpTemplate, bool edit = false);
	void WaitDownloadsWrapper();
	void WaitDownloads();
	bool ProcessResponse(CURL* curl, std::shared_ptr<DldData> dldData);
	bool PrepareTemplateArguments(HTTPTemplate& httpTemplate, bool& clipboardError, bool skipClipboard = false);
	void CleanupDownload(CURL* curl, std::shared_ptr<DldData> dldData, bool removeFile = true);
	void FireCancelDialog();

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

private:
	PluginPanel pp;
	CURLM* curlm = nullptr;
	HANDLE hCurlThread = NULL;
	HANDLE hWaitThread = NULL;
	HANDLE synchroActionExecuted = CreateEvent({}, TRUE, TRUE, {});
	HANDLE synchroMutex = CreateMutex({}, FALSE, {});
	HANDLE showingHeaders = CreateEvent({}, TRUE, FALSE, {});
	HTTPDialogs::OpenSelectionDialogData osdd;

	// editor state
	std::unordered_set<intptr_t> editorIds;
	intptr_t currentlyOpenEditorId = -1;
	std::unordered_map<intptr_t, std::string> editorInfoBuffers;
	std::unordered_map<intptr_t, PanelDldData> editorData;

	// viewer state
	std::unordered_set<intptr_t> viewerIds;
	intptr_t currentlyOpenViewerId = -1;
	std::unordered_map<intptr_t, std::string> viewerInfoBuffers;
	std::unordered_map<intptr_t, PanelDldData> viewerData;

	// progress state
	std::deque<std::pair<unsigned __int64, unsigned __int64>> dlEvents;

	static constexpr wchar_t EXTENSION[] = L".htmpl";
	static constexpr size_t EXTENSION_LENGTH = std::size(EXTENSION) - 1;
};

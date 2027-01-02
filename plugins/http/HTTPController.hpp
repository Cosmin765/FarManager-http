#pragma once

#include "headers.hpp"
#include "structs.hpp"
#include "local_util.hpp"
#include "dialogs.hpp"
#include "SynchroService.hpp"

class HTTPController;
class HTTPclass;

struct CurlProgressArgument
{
	HTTPController* httpController = nullptr;
	CURL* curl = nullptr;
};

class HTTPController
{
public:
	HTTPController(HTTPclass& panel);
	~HTTPController();

	bool ScheduleDownload(const HTTPTemplate& httpTemplate, bool edit = false, bool fromRefresh = false);
	void WaitDownloads();
	void CleanupDownload(CURL* curl, std::shared_ptr<DldData> dldData, bool removeFile = true);
	void ResumeDownloads();
	void PauseDownloads();
	bool AreDownloadsPaused() const;
	void CancelDownloads(bool showPartial = false);
	uint64_t GetCumulatedDownloadsBytes() const;
	size_t GetDownloadsInProgressCount() const;
	std::shared_ptr<DldData> GetOneDownload() const;
	std::shared_ptr<DldData> GetCompletedDownload(CURL* curl) const;
	uint64_t GetDownloadsSpeed() const; // returns b/s
	bool ShouldDownloadsCancel() const;
	bool ShouldShowPartialResponse() const;
	bool AreDownloadsInProgress() const;
	std::string ConstructCurlCommand(const HTTPTemplate& httpTemplate, CURL* curl) const;

	static ContentType GetHTTPContentType(CURL* curl);
	static std::vector<std::pair<std::string, std::string>> GetAllResponseHeaders(CURL* curl);
	static std::vector<std::string> GetAllCookies(CURL* curl);
	static std::string GetInfoBuffer(CURL* curl);
	static bool HasHTTPPrefix(const wchar_t* str, intptr_t strSize = -1);
	static bool IsHTTPTitle(const string& title);

	friend int CurlProgressCallback(void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow);

private:
	void CurlPerformDaemon();
	void WaitDownloadsThread();
	void TrimDownloadEvents();

private:
	mutable std::shared_mutex downloadsInProgressMutex;
	mutable std::shared_mutex completedDownloadsMutex;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> downloadsInProgress;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> completedDownloads;
	std::unordered_map<CURL*, std::unique_ptr<CurlProgressArgument>> curlProgressArguments;

	std::atomic<bool> dldShouldCancel = false;
	std::atomic<bool> showPartialResponse = false;
	std::atomic<bool> dldInProgress = false;
	std::atomic<HANDLE> dldShouldRun = CreateEvent({}, TRUE, FALSE, {});

	HANDLE hCurlThread = NULL;
	HANDLE hWaitThread = NULL;

	CURLM* curlm = nullptr;

	// progress state
	std::deque<std::pair<uint64_t, uint64_t>> dlEvents;

	HTTPclass& panel;
};

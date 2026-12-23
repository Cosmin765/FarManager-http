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

	bool ScheduleDownload(HTTPTemplate& httpTemplate, bool edit = false);
	void WaitDownloadsWrapper();
	void CleanupDownload(CURL* curl, std::shared_ptr<DldData> dldData, bool removeFile = true);
	void CancelDownload();
	uint64_t GetCumulatedDownloadBytes() const;
	size_t GetDownloadsCount() const;
	std::shared_ptr<DldData> GetOneDownload() const;
	std::shared_ptr<DldData> GetCompletedDownload(CURL* curl) const;

	// obtains the value for the content-type header
	// a call to ObtainHttpHeaders needs to be made before calling this function
	ContentType GetHTTPContentType(CURL* curl);

private:
	void CurlPerformDaemon();
	void WaitDownloads();

public:
	// TODO: make these private?

	std::atomic<bool> dldShouldCancel = false;
	std::atomic<bool> dldInProgress = false;
	std::atomic<HANDLE> dldShouldRun = CreateEvent({}, TRUE, FALSE, {});
	std::vector<std::unique_ptr<CurlProgressArgument>> curlProgressArguments;

	// progress state
	std::deque<std::pair<uint64_t, uint64_t>> dlEvents;

	friend int CurlProgressCallback(void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow);

private:
	mutable std::shared_mutex downloadsInProgressMutex;
	mutable std::shared_mutex completedDownloadsMutex;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> downloadsInProgress;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> completedDownloads;

	HANDLE hCurlThread = NULL;
	HANDLE hWaitThread = NULL;

	CURLM* curlm = nullptr;

	HTTPclass& panel;
};

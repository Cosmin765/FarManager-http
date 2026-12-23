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

	// obtains the value for the content-type header
	// a call to ObtainHttpHeaders needs to be made before calling this function
	ContentType GetHTTPContentType(CURL* curl);

private:

	void CurlPerformDaemon();
	void WaitDownloads();

public:
	// TODO: make these private?

	std::shared_mutex downloadsInProgressMutex;
	std::shared_mutex completedDownloadsMutex;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> downloadsInProgress;
	std::unordered_map<CURL*, std::shared_ptr<DldData>> completedDownloads;
	std::atomic<bool> dldShouldCancel = false;
	std::atomic<bool> dldInProgress = false;
	std::atomic<bool> processingResponse = false;
	std::atomic<HANDLE> dldShouldRun = CreateEvent({}, TRUE, FALSE, {});
	std::vector<std::unique_ptr<CurlProgressArgument>> curlProgressArguments;
	CURLM* curlm = nullptr;

	// progress state
	std::deque<std::pair<unsigned __int64, unsigned __int64>> dlEvents;

private:
	HANDLE hCurlThread = NULL;
	HANDLE hWaitThread = NULL;

	HTTPclass& panel;
};

#include "HTTPController.hpp"
#include "HTTP.hpp"


HTTPController::HTTPController(HTTPclass& panel) : panel(panel)
{
	if (!curlm)  // not initialised
	{
		CURLcode result = curl_global_init(CURL_GLOBAL_DEFAULT);
		if (result != CURLE_OK)
		{
			BasicErrorMessage({ L"Error", L"CURL global init failed", L"\x01", L"&Ok" });
			return;
		}

		curlm = curl_multi_init();
		if (!curlm)
		{
			curl_global_cleanup();
			BasicErrorMessage({ L"Error", L"CURL multi init failed", L"\x01", L"&Ok" });
			return;
		}
	}

	hCurlThread = CreateThread({}, {}, [](void* data) -> DWORD
		{
			HTTPController* httpController = reinterpret_cast<HTTPController*>(data);
			httpController->CurlPerformDaemon();
			return 0;
		}, this, {}, {});

	if (hCurlThread == NULL)
		BasicErrorMessage({ L"Error", L"Error creating curl daemon thread", LastWinAPIError().get(), L"\x01", L"&Ok" });
}


HTTPController::~HTTPController()
{
	// curl cleanup

	if (curlm)
	{
		curl_multi_cleanup(curlm);
		curl_global_cleanup();
		curlm = nullptr;
	}
}


static size_t CurlWriteCallback(void* contents, size_t size, size_t nmemb, void* userp)
{
	HANDLE fileHandle = static_cast<HANDLE>(userp);

	if (fileHandle == INVALID_HANDLE_VALUE)
		return 0;

	DWORD written;
	auto success = WriteFile(fileHandle, contents, (DWORD)nmemb, &written, NULL);
	if (!success)
		BasicErrorMessage({ L"Error", L"Error writing to temp file", L"\x01", L"&Ok" });
	return written;
}


static int CurlProgressCallback(void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
	if (dlnow == 0 || dltotal == 0)
		return 0;  // little quirk of libcurl, clientp is invalid

	CurlProgressArgument* progressArg = reinterpret_cast<CurlProgressArgument*>(clientp);
	HTTPController* httpController = progressArg->httpController;
	CURL* curl = progressArg->curl;

	std::shared_lock lock(httpController->downloadsInProgressMutex);
	auto it = httpController->downloadsInProgress.find(curl);
	if (it != httpController->downloadsInProgress.end())
	{
		auto currentDld = it->second;
		currentDld->dlnow = dlnow;
		currentDld->dltotal = dltotal;
	}
	lock.unlock();

	if (httpController->ShouldDownloadsCancel())
		return 1; // non-zero aborts transfer
	return 0; // continue
}


bool HTTPController::ScheduleDownload(const HTTPTemplate& httpTemplate, bool edit, bool fromRefresh)
{
	if (!curlm)  // not initialised
	{
		BasicErrorMessage({ L"Error", L"CURL multi was not properly initialized", L"\x01", L"&Ok" });
		return false;
	}

	CURL* curl = curl_easy_init();
	if (!curl)  // failure
	{
		BasicErrorMessage({ L"Error", L"CURL easy init failed", L"\x01", L"&Ok" });
		return false;
	}

	std::string url = httpTemplate.GetFullUrl(curl);
	string wideUrl = MultiByteToWideChar(url);

	auto dldData = std::make_shared<DldData>(httpTemplate, edit, fromRefresh, url, wideUrl);

	if (dldData->httpTemplate.verb != HTTPVerb::HEAD)
	{
		string_view fname = dldData->httpTemplate.filename;
		if (fname.rfind(L'\\') != string::npos)
			fname = fname.substr(fname.rfind(L'\\') + 1);

		if (!GetTempPathWithExtension(dldData->tempFile, MAX_PATH, L"", fname.data()))
		{
			BasicErrorMessage({ L"Error", L"Could not reserve name for temp file", LastWinAPIError().get(), L"\x01", L"&Ok" });
			CleanupDownload(curl, dldData);
			return false;
		}

		dldData->tempFileHandle = CreateFile(dldData->tempFile, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (dldData->tempFileHandle == INVALID_HANDLE_VALUE)
		{
			BasicErrorMessage({ L"Error", L"Could not create temp file", dldData->tempFile, LastWinAPIError().get(), L"\x01", L"&Ok" });
			CleanupDownload(curl, dldData);
			return false;
		}
	}

	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_COOKIEFILE, "");
	curl_easy_setopt(curl, CURLOPT_CERTINFO, 1L);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, dldData->httpTemplate.disableRedirects ? 0L : 1L);
	curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteCallback);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, dldData->tempFileHandle);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CurlProgressCallback);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, dldData->httpTemplate.skipVerifySSL ? 0L : 1L);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);

	auto& progressArg = curlProgressArguments.insert_or_assign(
		curl,
		std::make_unique<CurlProgressArgument>(CurlProgressArgument{ .httpController = this, .curl = curl })
		).first->second;
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, progressArg.get());

	switch (dldData->httpTemplate.verb)
	{
	case HTTPVerb::HEAD:

		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NULL);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, NULL);
		curl_easy_setopt(curl, CURLOPT_NOBODY, 1);

		break;
	case HTTPVerb::POST:
		curl_easy_setopt(curl, CURLOPT_NOBODY, 0L);
		curl_easy_setopt(curl, CURLOPT_POST, 1L);
		curl_easy_setopt(curl, CURLOPT_POSTFIELDS, dldData->httpTemplate.postdata.c_str());

		break;
	case HTTPVerb::GET:
		curl_easy_setopt(curl, CURLOPT_NOBODY, 0L);
		curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);

		break;
	default:
		std::unreachable();
	}

	dldData->headers = dldData->httpTemplate.GetHeadersList();
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, dldData->headers);

	{
		std::unique_lock lock(downloadsInProgressMutex);
		downloadsInProgress[curl] = dldData;
	}

	CURLMcode mcode = curl_multi_add_handle(curlm, curl);
	if (mcode != CURLM_OK)
	{
		{
			std::unique_lock lock(downloadsInProgressMutex);
			downloadsInProgress.erase(curl);
		}
		string errorMessage = MultiByteToWideChar(curl_multi_strerror(mcode));
		BasicErrorMessage({ L"CURL multi error", errorMessage.c_str(), L"\x01", L"&Ok" });
		CleanupDownload(curl, dldData);
		return false;
	}

	return true;
}

void HTTPController::WaitDownloadsThread()
{
	dldShouldCancel = false;
	showPartialResponse = false;
	ResumeDownloads();

	std::deque<std::pair<CURL*, std::shared_ptr<DldData>>> currentlyCompletedDownloads;

	for (;;)
	{
		std::deque<CURL*> completedHandles;
		{
			std::shared_lock sLock(downloadsInProgressMutex);
			if (downloadsInProgress.empty())
				break;
			for (auto& [curl, dldData] : downloadsInProgress)
			{
				if (WaitForSingleObject(dldData->completed, 10) == WAIT_OBJECT_0)
				{
					completedHandles.push_back(curl);
					{
						std::unique_lock lock(completedDownloadsMutex);
						completedDownloads[curl] = dldData;
					}
					currentlyCompletedDownloads.push_back({ curl, dldData });

					CloseHandle(dldData->completed);
					dldData->completed = INVALID_HANDLE_VALUE;
				}
			}
		}

		if (!completedHandles.empty())
		{
			std::unique_lock uLock(downloadsInProgressMutex);
			for (const auto& curl : completedHandles)
				downloadsInProgress.erase(curl);
			uLock.unlock();
		}
	}

	PsInfo.AdvControl(&MainGuid, ACTL_PROGRESSNOTIFY, {}, {});
	PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSSTATE, TBPS_NOPROGRESS, {});

	for (auto& [curl, dldData] : currentlyCompletedDownloads)
		panel.ProcessResponse(curl, dldData);

	dldInProgress = false;
}

void HTTPController::TrimDownloadEvents()
{
	auto microseconds = PsInfo.FSF->FarClock();
	while (dlEvents.size() > 0 && microseconds - dlEvents.front().first > 1000000)
		dlEvents.erase(dlEvents.begin());
}

void HTTPController::WaitDownloads()
{
	if (GetDownloadsInProgressCount() == 0)
		return;

	if (hWaitThread != NULL)
	{
		WaitForSingleObject(hWaitThread, INFINITE);
		CloseHandle(hWaitThread);
	}

	dldInProgress = true;
	dlEvents.clear();
	hWaitThread = CreateThread({}, {}, [](void* data) -> DWORD
		{
			HTTPController* httpController = reinterpret_cast<HTTPController*>(data);
			httpController->WaitDownloadsThread();
			return 0;
		}, this, {}, {});

	if (hWaitThread == NULL)
	{
		dldInProgress = false;
		BasicErrorMessage({ L"Error", L"Error creating wait thread", LastWinAPIError().get(), L"\x01", L"&Ok" });
	}
}

void HTTPController::CleanupDownload(CURL* curl, std::shared_ptr<DldData> dldData, bool removeFile)
{
	if (dldData->tempFileHandle != INVALID_HANDLE_VALUE)
		CloseHandle(dldData->tempFileHandle);  // release it in case it wasn't

	DWORD dwAttrib = GetFileAttributes(dldData->tempFile);
	bool isFile = (dwAttrib != INVALID_FILE_ATTRIBUTES && !(dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
	if (isFile && removeFile)
		DeleteFile(dldData->tempFile);

	if (dldData->completed != INVALID_HANDLE_VALUE)
		CloseHandle(dldData->completed);  // release it in case it wasn't

	if (dldData->headers != nullptr)
		curl_slist_free_all(dldData->headers);

	{
		std::unique_lock lock(completedDownloadsMutex);
		completedDownloads.erase(curl);
	}
	curlProgressArguments.erase(curl);
	curl_easy_cleanup(curl);
}


void HTTPController::ResumeDownloads()
{
	SetEvent(dldShouldRun);
}


void HTTPController::PauseDownloads()
{
	ResetEvent(dldShouldRun);
}


bool HTTPController::AreDownloadsPaused() const
{
	return WaitForSingleObject(dldShouldRun, 0) != WAIT_OBJECT_0;
}


static void ReplaceStringInPlace(std::string& s, const std::string& from, const std::string& to)
{
	size_t pos = 0;
	while ((pos = s.find(from, pos)) != std::string::npos)
	{
		s.replace(pos, from.length(), to);
		pos += to.length(); // skip past the replacement
	}
}


std::string HTTPController::ConstructCurlCommand(const HTTPTemplate& httpTemplate, CURL* curl) const
{
	std::string command = httpTemplate.disableRedirects ? "curl \\\n" : "curl -L \\\n";

	// method
	command += std::format("  -X {} \\\n", httpTemplate.VerbStr());

	if (httpTemplate.verb == HTTPVerb::HEAD)
	{
		command += "  --head \\\n";
	}
	else if (httpTemplate.verb == HTTPVerb::POST)
	{
		std::string postdata = httpTemplate.postdata;
		ReplaceStringInPlace(postdata, "\'", "\\\'");
		command += std::format("  --data '{}' \\\n", postdata);
	}

	// headers
	curl_slist* headers = httpTemplate.GetHeadersList();
	curl_slist* each = headers;
	while (each)
	{
		std::string header = each->data;
		ReplaceStringInPlace(header, "\'", "\\\'");
		command += std::format("  -H \'{}\' \\\n", header);
		each = each->next;
	}
	curl_slist_free_all(headers);

	// insecure, daca e
	if (httpTemplate.skipVerifySSL)
	{
		command += "  --insecure \\\n";
	}

	// url
	command += std::format("  '{}'\n", httpTemplate.GetFullUrl(curl));

	return command;
}


void HTTPController::CancelDownloads(bool showPartial)
{
	dldShouldCancel = true;
	showPartialResponse = showPartial;
	std::shared_lock lock(downloadsInProgressMutex);
	for (const auto& [curl, dldData] : downloadsInProgress)
	{
		curl_multi_remove_handle(curlm, curl);
		SetEvent(dldData->completed);
	}
	lock.unlock();
	curl_multi_wakeup(curlm);
}

uint64_t HTTPController::GetCumulatedDownloadsBytes() const
{
	uint64_t dlNowCum = 0;

	std::shared_lock lock(downloadsInProgressMutex);
	for (const auto& [curl, dldData] : downloadsInProgress)
	{
		dlNowCum += dldData->dlnow;
	}
	lock.unlock();
	return dlNowCum;
}


size_t HTTPController::GetDownloadsInProgressCount() const
{
	std::shared_lock lock(downloadsInProgressMutex);
	return downloadsInProgress.size();
}


std::shared_ptr<DldData> HTTPController::GetOneDownload() const
{
	std::shared_lock lock(downloadsInProgressMutex);
	return downloadsInProgress.begin()->second;
}


std::shared_ptr<DldData> HTTPController::GetCompletedDownload(CURL* curl) const
{
	std::shared_lock lock(completedDownloadsMutex);
	if (auto it = completedDownloads.find(curl); it != completedDownloads.end())
		return it->second;
	return nullptr;
}


bool HTTPController::ShouldDownloadsCancel() const
{
	return dldShouldCancel;
}


bool HTTPController::ShouldShowPartialResponse() const
{
	return showPartialResponse;
}


bool HTTPController::AreDownloadsInProgress() const
{
	return dldInProgress;
}


uint64_t HTTPController::GetDownloadsSpeed() const
{
	uint64_t dlSpeed = dlEvents.back().second;
	if (dlEvents.size() >= 2)
		dlSpeed = dlEvents.back().second - dlEvents.front().second;
	return dlSpeed;
}


ContentType HTTPController::GetHTTPContentType(CURL* curl)
{
	curl_header* header = nullptr;
	CURLHcode hCode = curl_easy_header(curl, "content-type", 0, CURLH_HEADER, -1, &header);
	if (hCode != CURLHE_OK || !header)
		return ContentType::Other;

	if (strstr(header->value, "application/json"))
		return ContentType::JSON;
	else if (strstr(header->value, "text/html"))
		return ContentType::HTML;
	else
		return ContentType::Other;
}


std::vector<std::pair<std::string, std::string>> HTTPController::GetAllResponseHeaders(CURL* curl)
{
	curl_header* prev = nullptr;
	curl_header* h;
	std::vector<std::pair<std::string, std::string>> headers;
	while ((h = curl_easy_nextheader(curl, CURLH_HEADER, -1, prev)))
	{
		headers.push_back({ h->name, h->value });
		prev = h;
	}
	return headers;
}


std::vector<std::string> HTTPController::GetAllCookies(CURL* curl)
{
	std::vector<std::string> cookiesVec;
	curl_slist* cookies = NULL;
	CURLcode result = curl_easy_getinfo(curl, CURLINFO_COOKIELIST, &cookies);
	if (result == CURLE_OK && cookies)
	{
		curl_slist* each = cookies;
		while (each)
		{
			cookiesVec.push_back(each->data);
			each = each->next;
		}
		curl_slist_free_all(cookies);
	}
	return cookiesVec;
}


std::string HTTPController::GetInfoBuffer(CURL* curl)
{
	std::string buffer;
	long httpCode = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);

	buffer += "[Basic Info]\n\n";

	buffer += std::format("Status code: {}\n\n", httpCode);

	char* destinationIp;
	curl_easy_getinfo(curl, CURLINFO_PRIMARY_IP, &destinationIp);
	buffer += std::format("Destination IP: {}\n", destinationIp);

	long port;
	curl_easy_getinfo(curl, CURLINFO_PRIMARY_PORT, &port);
	buffer += std::format("Destination port: {}\n", port);

	char* effectiveUrl;
	curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effectiveUrl);
	buffer += std::format("Effective URL: {}\n", effectiveUrl);

	buffer += "\n[Headers]\n\n";

	for (const auto& [name, value] : GetAllResponseHeaders(curl))
	{
		buffer += name + ": " + value + "\n";
	}

	const auto& cookies = GetAllCookies(curl);

	if (cookies.size() > 0)
	{
		buffer += "\n[Cookies]\n\n";

		buffer += "domain\tinclude_subdomains\tpath\tsecure\texpiration\tname\tvalue\n";

		buffer += "--------------\n";

		for (const auto& cookie : cookies)
			buffer += cookie + "\n";
	}

	curl_certinfo* ci;

	if (curl_easy_getinfo(curl, CURLINFO_CERTINFO, &ci) == CURLE_OK)
	{
		buffer += "\n[Certificate Authority]\n\n";

		for (int i = 0; i < ci->num_of_certs; i++)
		{
			curl_slist* slist;

			for (slist = ci->certinfo[i]; slist; slist = slist->next)
				buffer += std::format("{}\n", slist->data);
		}
	}

	return buffer;
}


bool HTTPController::HasHTTPPrefix(const wchar_t* str, intptr_t strSize)
{
	static string prefixes[] = { L"http://", L"https://" };
	for (const string& prefix : prefixes)
	{
		if (strSize == -1)
			strSize = wcsnlen_s(str, 2048);

		if (strSize < prefix.size())
			continue;

		if (wcsncmp(str, prefix.c_str(), prefix.size()) == 0)
			return true;
	}
	return false;
}


bool HTTPController::IsHTTPTitle(const string& title)
{
	string_view titleView{ title.c_str() };

	constexpr string_view insecurePrefix = L"[INSECURE] ";
	if (titleView.starts_with(insecurePrefix))
		titleView.remove_prefix(insecurePrefix.size());

	return HasHTTPPrefix(titleView.data(), titleView.size());
}


void HTTPController::CurlPerformDaemon()
{
	int lastRunningHandles = -1;
	int runningHandles;
	CURLMcode mresult;
	CURLMsg* msg;
	int msgq = 0;

	for (;;)
	{
		WaitForSingleObject(dldShouldRun, INFINITE);

		mresult = curl_multi_perform(curlm, &runningHandles);
		if (mresult != CURLM_OK)  // error
		{
			string errorMessage = MultiByteToWideChar(curl_multi_strerror(mresult));
			BasicErrorMessage({ L"CURL multi perform error", errorMessage.c_str(), L"\x01", L"&Ok" });
			return;
		}

		// poll
		if (runningHandles > 0)
		{
			mresult = curl_multi_poll(curlm, NULL, 0, 1000, NULL);
			if (mresult != CURLM_OK)  // error
			{
				string errorMessage = MultiByteToWideChar(curl_multi_strerror(mresult));
				BasicErrorMessage({ L"CURL multi poll error", errorMessage.c_str(), L"\x01", L"&Ok" });
				return;
			}
		}
		else
		{
			PauseDownloads();  // no more downloads running
		}

		// show progress
		if (!ShouldDownloadsCancel())
		{
			// send event at most once every 100ms
			uint64_t now = PsInfo.FSF->FarClock();
			if (dlEvents.size() == 0 || (now - dlEvents.back().first) > 100000)
			{
				TrimDownloadEvents();
				dlEvents.push_back({ now, GetCumulatedDownloadsBytes() });
				SynchroService::SendSynchroAction(SynchroActionType::SHOW_PROGRESS).Wait();
			}
		}

		if (runningHandles != lastRunningHandles)
		{
			do
			{
				msg = curl_multi_info_read(curlm, &msgq);
				if (msg && (msg->msg == CURLMSG_DONE))
				{
					std::shared_lock lock(downloadsInProgressMutex);
					auto it = downloadsInProgress.find(msg->easy_handle);
					assert(it != downloadsInProgress.end() && L"missing dld data");
					auto dldData = it->second;
					dldData->result = msg->data.result;
					SetEvent(dldData->completed);
					curl_multi_remove_handle(curlm, msg->easy_handle);
				}
			}
			while (msg);
		}

		lastRunningHandles = runningHandles;
	}
}

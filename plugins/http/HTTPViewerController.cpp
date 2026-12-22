#include "HTTPViewerController.hpp"
#include "HTTP.hpp"

HTTPViewerController::HTTPViewerController(HTTPclass& panel): panel(panel) {}


intptr_t HTTPViewerController::ProcessEventW(const ProcessViewerEventInfo* Info)
{
	switch (Info->Event)
	{
	case VE_GOTFOCUS:
		{
			currentlyOpenViewerId = Info->ViewerID;
		} break;
	case VE_CLOSE:
		{
			if (viewerIds.find(Info->ViewerID) == viewerIds.end())
				break;
			viewerIds.erase(Info->ViewerID);
			viewerInfoBuffers.erase(Info->ViewerID);

			if (viewerData.find(Info->ViewerID) != viewerData.end())
			{
				CURL* curl = viewerData[Info->ViewerID].curl;

				std::shared_ptr<DldData> dldData;
				{
					std::shared_lock lock(panel.completedDownloadsMutex);
					if (auto it = panel.completedDownloads.find(curl); it != panel.completedDownloads.end())
						dldData = it->second;
				}

				if (dldData)
					panel.CleanupDownload(curl, dldData, false);
				viewerData.erase(Info->ViewerID);
			}
		} break;
	case VE_KILLFOCUS:
		{
			currentlyOpenViewerId = -1;
		} break;
	}

	return FALSE;
}

void HTTPViewerController::OpenViewer(const OpenViewerData& data)
{
	PsInfo.Viewer(data.tempFile.c_str(), data.panelTitle.c_str(), 0, 0, -1, -1, VF_NONMODAL | VF_ENABLE_F6 | VF_DELETEONLYFILEONCLOSE | VF_IMMEDIATERETURN, CP_DEFAULT);
	ViewerInfo viewerInfo = { sizeof(ViewerInfo) };
	PsInfo.ViewerControl(-1, VCTL_GETINFO, {}, &viewerInfo);
	viewerIds.insert(viewerInfo.ViewerID);
	viewerInfoBuffers[viewerInfo.ViewerID] = GetInfoBuffer(data.curl);
	viewerData[viewerInfo.ViewerID] = { .filename = data.filename, .curl = data.curl };
}

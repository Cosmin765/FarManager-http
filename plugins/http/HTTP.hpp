#pragma once

#include "headers.hpp"
#include "HTTPEditorController.hpp"
#include "HTTPViewerController.hpp"
#include "SynchroService.hpp"
#include "HTTPController.hpp"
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

class HTTPclass
{
public:
	HTTPclass();

	// Exports

	void GetOpenPanelInfo(OpenPanelInfo* info);
	int GetFindData(PluginPanelItem*& pPanelItem, size_t& pItemsNumber, const OPERATION_MODES OpMode);
	bool PutFiles(std::span<const PluginPanelItem> Files, const wchar_t* SrcPath, OPERATION_MODES OpMode);
	int ProcessKey(const INPUT_RECORD* Rec);
	void DisplayInfo(const std::string& buffer);
	intptr_t ProcessPanelEventW(const ProcessPanelEventInfo* Info);
	intptr_t ProcessSynchroEventW(SynchroAction* event);
	bool ProcessResponse(CURL* curl, std::shared_ptr<DldData> dldData);

	// TODO: make these private again, if possible
	bool DeserializeTemplateFromFile(const wchar_t* filename, HTTPTemplate& httpTemplate, bool verbose = true);
	bool PrepareTemplateArguments(HTTPTemplate& httpTemplate, bool& clipboardError, bool skipClipboard = false);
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

public:

	HTTPController httpController;
	HTTPEditorController editorController;
	HTTPViewerController viewerController;

	// TODO: make these private again if possible
	PluginPanel pp;
	HTTPDialogs::OpenSelectionDialogData osdd;

private:
	HANDLE showingHeaders = CreateEvent({}, TRUE, FALSE, {});

	static constexpr wchar_t EXTENSION[] = L".htmpl";
	static constexpr size_t EXTENSION_LENGTH = std::size(EXTENSION) - 1;
};

#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <span>
#include <vector>
#include <deque>
#include <utility>
#include <format>
#include <filesystem>
#include <assert.h>
#include <unordered_set>
#include <atomic>
#include <shared_mutex>

#include <plugin.hpp>
#include <initguid.h>
#include <string_utils.hpp>
#include <DlgBuilder.hpp>
#include <PluginSettings.hpp>
#include <scope_exit.hpp>

#include "curl/curl.h"

#include "guid.hpp"
#include "version.hpp"
#include "HTTPLng.hpp"

#include "nlohmann_json.hpp"

#define MAX_CLIPBOARD_SIZE 64 * (1 << 10)

using string = std::wstring;
using string_view = std::wstring_view;

extern PluginStartupInfo PsInfo;
extern FarStandardFunctions FSF;

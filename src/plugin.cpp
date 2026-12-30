#include "plugin.h"
#include "overlay_win.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <mutex>
#include <unordered_map>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#endif

namespace {

constexpr const char* kPluginName = "TS3 Game Bar Overlay";
constexpr const char* kPluginVersion = "1.0.0";
constexpr const char* kPluginAuthor = "bwuits";
constexpr const char* kPluginDescription =
    "Lightweight Windows Game Bar (Win+G) compatible overlay displaying active TeamSpeak 3 "
    "speakers and color-coded whisper notifications.";
constexpr int kPluginApiVersion = 26;

const void* g_ts3Functions = nullptr;
ts3overlay::OverlayWindow g_overlay;
ts3overlay::OverlayConfig g_config;

std::mutex g_stateMutex;
std::unordered_map<uint64_t, ts3overlay::SpeakerEntry> g_speakers;

uint64_t MakeSpeakerKey(uint64_t serverID, uint16_t clientID) {
    return (serverID << 16) | static_cast<uint64_t>(clientID);
}

uint64_t NowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void PublishSpeakersLocked() {
    std::vector<ts3overlay::SpeakerEntry> list;
    list.reserve(g_speakers.size());

    for (const auto& [key, entry] : g_speakers) {
        if (entry.state != ts3overlay::SpeakState::Idle) {
            list.push_back(entry);
        }
    }

    // Whispering speakers stay pinned above normal speakers for quick visibility.
    std::sort(list.begin(), list.end(),
              [](const ts3overlay::SpeakerEntry& a, const ts3overlay::SpeakerEntry& b) {
                  if (a.state != b.state) {
                      if (a.state == ts3overlay::SpeakState::Whispering) return true;
                      if (b.state == ts3overlay::SpeakState::Whispering) return false;
                  }
                  return a.lastUpdatedMs > b.lastUpdatedMs;
              });

    if (static_cast<int>(list.size()) > g_config.maxVisibleSpeakers) {
        list.resize(static_cast<size_t>(g_config.maxVisibleSpeakers));
    }

    g_overlay.SetSpeakers(std::move(list));
}

#ifdef _WIN32
std::wstring GetDefaultIniPath() {
    wchar_t modulePath[MAX_PATH] = {};
    HMODULE self = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&GetDefaultIniPath),
        &self);
    GetModuleFileNameW(self, modulePath, MAX_PATH);

    std::wstring path(modulePath);
    const size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        path = path.substr(0, slash + 1);
    }
    return path + L"ts3_gamebar_overlay.ini";
}
#endif

} // namespace

namespace ts3overlay {

std::wstring Utf8ToWide(const char* utf8) {
    if (!utf8 || utf8[0] == '\0') {
        return {};
    }
#ifdef _WIN32
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (needed <= 1) {
        return {};
    }
    std::wstring out(static_cast<size_t>(needed - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out.data(), needed);
    return out;
#else
    std::wstring out;
    for (const char* p = utf8; *p != '\0'; ++p) {
        out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*p)));
    }
    return out;
#endif
}

OverlayConfig LoadConfigFromIni(const std::wstring& iniPath) {
    OverlayConfig cfg;
#ifdef _WIN32
    const wchar_t* file = iniPath.c_str();
    cfg.posX = GetPrivateProfileIntW(L"Window", L"PosX", cfg.posX, file);
    cfg.posY = GetPrivateProfileIntW(L"Window", L"PosY", cfg.posY, file);
    cfg.width = GetPrivateProfileIntW(L"Window", L"Width", cfg.width, file);
    cfg.rowHeight = GetPrivateProfileIntW(L"Window", L"RowHeight", cfg.rowHeight, file);
    cfg.maxVisibleSpeakers =
        GetPrivateProfileIntW(L"Window", L"MaxVisibleSpeakers", cfg.maxVisibleSpeakers, file);

    int opacity = GetPrivateProfileIntW(L"Appearance", L"Opacity", cfg.windowOpacity, file);
    cfg.windowOpacity = static_cast<uint8_t>(std::clamp(opacity, 32, 255));

    cfg.showWhisperBadge =
        GetPrivateProfileIntW(L"Behavior", L"ShowWhisperBadge", cfg.showWhisperBadge ? 1 : 0, file) != 0;
    cfg.clickThrough =
        GetPrivateProfileIntW(L"Behavior", L"ClickThrough", cfg.clickThrough ? 1 : 0, file) != 0;
    cfg.showWhenEmpty =
        GetPrivateProfileIntW(L"Behavior", L"ShowWhenEmpty", cfg.showWhenEmpty ? 1 : 0, file) != 0;
    cfg.autoHideInactive =
        GetPrivateProfileIntW(L"Behavior", L"AutoHideInactive", cfg.autoHideInactive ? 1 : 0, file) != 0;
    cfg.inactiveTimeoutMs = static_cast<uint32_t>(
        GetPrivateProfileIntW(L"Behavior", L"InactiveTimeoutMs", static_cast<int>(cfg.inactiveTimeoutMs), file));
#else
    (void)iniPath;
#endif
    return cfg;
}

} // namespace ts3overlay

extern "C" {

PLUGINS_EXPORTDLL const char* ts3plugin_name() {
    return kPluginName;
}

PLUGINS_EXPORTDLL const char* ts3plugin_version() {
    return kPluginVersion;
}

PLUGINS_EXPORTDLL int ts3plugin_apiVersion() {
    return kPluginApiVersion;
}

PLUGINS_EXPORTDLL const char* ts3plugin_author() {
    return kPluginAuthor;
}

PLUGINS_EXPORTDLL const char* ts3plugin_description() {
    return kPluginDescription;
}

PLUGINS_EXPORTDLL void ts3plugin_setFunctionPointers(const void* funcs) {
    g_ts3Functions = funcs;
}

PLUGINS_EXPORTDLL int ts3plugin_init() {
#ifdef _WIN32
    g_config = ts3overlay::LoadConfigFromIni(GetDefaultIniPath());
#endif
    if (!g_overlay.Start(g_config)) {
        return 1; // Non-zero tells TeamSpeak 3 plugin initialization failed.
    }
    return 0;
}

PLUGINS_EXPORTDLL void ts3plugin_shutdown() {
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        g_speakers.clear();
    }
    g_overlay.Stop();
    g_ts3Functions = nullptr;
}

PLUGINS_EXPORTDLL void ts3plugin_onTalkStatusChangeEvent(
    uint64_t serverConnectionHandlerID,
    int status,
    int isReceivedWhisper,
    uint16_t clientID) {
    std::lock_guard<std::mutex> lock(g_stateMutex);
    const uint64_t key = MakeSpeakerKey(serverConnectionHandlerID, clientID);

    auto& entry = g_speakers[key];
    entry.serverConnectionHandlerID = serverConnectionHandlerID;
    entry.clientID = clientID;
    entry.lastUpdatedMs = NowMs();

    if (entry.displayName.empty()) {
        entry.displayName = L"Client #" + std::to_wstring(clientID);
    }

    if (status == STATUS_TALKING) {
        entry.state = isReceivedWhisper ? ts3overlay::SpeakState::Whispering
                                        : ts3overlay::SpeakState::Talking;
    } else if (status == STATUS_TALKING_WHILE_DISABLED) {
        entry.state = ts3overlay::SpeakState::Muted;
    } else {
        entry.state = ts3overlay::SpeakState::Idle;
    }

    PublishSpeakersLocked();
}

PLUGINS_EXPORTDLL void ts3plugin_onClientDisplayNameChanged(
    uint64_t serverConnectionHandlerID,
    uint16_t clientID,
    const char* displayName,
    const char* /*uniqueClientIdentifier*/) {
    std::lock_guard<std::mutex> lock(g_stateMutex);
    const uint64_t key = MakeSpeakerKey(serverConnectionHandlerID, clientID);

    auto it = g_speakers.find(key);
    if (it != g_speakers.end()) {
        it->second.displayName = ts3overlay::Utf8ToWide(displayName);
        PublishSpeakersLocked();
    }
}

PLUGINS_EXPORTDLL void ts3plugin_onConnectStatusChangeEvent(
    uint64_t serverConnectionHandlerID,
    int newStatus,
    unsigned int /*errorNumber*/) {
    // Status 0 == STATUS_DISCONNECTED in the TeamSpeak 3 SDK.
    if (newStatus != 0) {
        return;
    }

    std::lock_guard<std::mutex> lock(g_stateMutex);
    for (auto it = g_speakers.begin(); it != g_speakers.end();) {
        if (it->second.serverConnectionHandlerID == serverConnectionHandlerID) {
            it = g_speakers.erase(it);
        } else {
            ++it;
        }
    }
    PublishSpeakersLocked();
}

PLUGINS_EXPORTDLL void ts3plugin_infoData(
    uint64_t /*serverConnectionHandlerID*/,
    uint64_t /*id*/,
    int /*type*/,
    char** data) {
    if (data) {
        *data = nullptr;
    }
}

} // extern "C"

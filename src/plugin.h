#pragma once

#include "config.h"

#ifdef _WIN32
#define PLUGINS_EXPORTDLL __declspec(dllexport)
#else
#define PLUGINS_EXPORTDLL
#endif

// TeamSpeak 3 Plugin SDK compatible status / talk-status constants
#ifndef STATUS_NOT_TALKING
#define STATUS_NOT_TALKING 0
#define STATUS_TALKING 1
#define STATUS_TALKING_WHILE_DISABLED 2
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Required TeamSpeak 3 Plugin API exports
PLUGINS_EXPORTDLL const char* ts3plugin_name();
PLUGINS_EXPORTDLL const char* ts3plugin_version();
PLUGINS_EXPORTDLL int ts3plugin_apiVersion();
PLUGINS_EXPORTDLL const char* ts3plugin_author();
PLUGINS_EXPORTDLL const char* ts3plugin_description();
PLUGINS_EXPORTDLL void ts3plugin_setFunctionPointers(const void* funcs);
PLUGINS_EXPORTDLL int ts3plugin_init();
PLUGINS_EXPORTDLL void ts3plugin_shutdown();

// Optional TeamSpeak 3 callbacks used by the overlay
PLUGINS_EXPORTDLL void ts3plugin_onTalkStatusChangeEvent(
    uint64_t serverConnectionHandlerID,
    int status,
    int isReceivedWhisper,
    uint16_t clientID);

PLUGINS_EXPORTDLL void ts3plugin_onClientDisplayNameChanged(
    uint64_t serverConnectionHandlerID,
    uint16_t clientID,
    const char* displayName,
    const char* uniqueClientIdentifier);

PLUGINS_EXPORTDLL void ts3plugin_onConnectStatusChangeEvent(
    uint64_t serverConnectionHandlerID,
    int newStatus,
    unsigned int errorNumber);

PLUGINS_EXPORTDLL void ts3plugin_infoData(
    uint64_t serverConnectionHandlerID,
    uint64_t id,
    int type,
    char** data);

#ifdef __cplusplus
}
#endif

namespace ts3overlay {

// Loads overlay configuration from an INI file located next to the plugin DLL.
OverlayConfig LoadConfigFromIni(const std::wstring& iniPath);

// Converts UTF-8 strings from TeamSpeak 3 SDK to UTF-16 for Win32 rendering.
std::wstring Utf8ToWide(const char* utf8);

} // namespace ts3overlay

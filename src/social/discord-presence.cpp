// R-DISCORD-PRESENCE-01 (docs/specs/discord/rich-presence.md).
// Owns the desktop SDK lifetime for one game generation.
#include "social/discord-presence.h"

#include "debug/structured-log.h"
#define DISCORD_API
#include "social/discord-sdk-c.h"
#include <windows.h>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
using Clock = std::chrono::steady_clock;
constexpr uint64_t kApplicationId = 1587117401999278202ULL;

struct Presence {
    HMODULE library = nullptr;
    Discord_Client client{};
    bool initialized = false;
    bool enabled = false;
    bool inFlight = false;
    std::string submitted;
    std::string lastUnavailable;
    Clock::time_point nextConfig{};
    Clock::time_point nextAttempt{};
    Clock::time_point nextLoad{};

#define SDK_FUNCTION(name) decltype(&name) name##_fn = nullptr
    SDK_FUNCTION(Discord_RunCallbacks);
    SDK_FUNCTION(Discord_Client_Init);
    SDK_FUNCTION(Discord_Client_Drop);
    SDK_FUNCTION(Discord_Client_SetApplicationId);
    SDK_FUNCTION(Discord_Client_ClearRichPresence);
    SDK_FUNCTION(Discord_Client_UpdateRichPresence);
    SDK_FUNCTION(Discord_ClientResult_Successful);
    SDK_FUNCTION(Discord_ClientResult_Drop);
    SDK_FUNCTION(Discord_Activity_Init);
    SDK_FUNCTION(Discord_Activity_Drop);
    SDK_FUNCTION(Discord_Activity_SetType);
    SDK_FUNCTION(Discord_Activity_SetDetails);
    SDK_FUNCTION(Discord_Activity_SetState);
#undef SDK_FUNCTION
};

Presence& presence() {
    static Presence state;
    return state;
}

void event(const char* name, const char* reason, const nlohmann::json& fields) {
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        name, "", reason, 0, fields, __FILE__, __LINE__, __func__);
}

void unavailable(Presence& p, const char* reason) {
    if (p.lastUnavailable == reason) return;
    p.lastUnavailable = reason;
    event("discord.presence.unavailable", reason, {{"reason", reason}});
}

bool loadSdk(Presence& p) {
    wchar_t executable[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768) return false;
    const auto dll = std::filesystem::path(executable).parent_path() /
                     L"discord_partner_sdk.dll";
    p.library = LoadLibraryExW(dll.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    // The dev loop uses immutable EXE artifacts. It can explicitly provide
    // the absolute path to the checkout's provisioned SDK runtime.
    if (!p.library) {
        const wchar_t* overridePath = _wgetenv(L"MIMITA_DISCORD_SDK_PATH");
        if (overridePath && *overridePath) {
            const std::filesystem::path path(overridePath);
            if (path.is_absolute())
                p.library = LoadLibraryExW(path.c_str(), nullptr,
                    LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        }
    }
    if (!p.library) return false;
#define LOAD_SDK(name) \
    p.name##_fn = reinterpret_cast<decltype(p.name##_fn)>(GetProcAddress(p.library, #name)); \
    if (!p.name##_fn) { FreeLibrary(p.library); p.library = nullptr; return false; }
    LOAD_SDK(Discord_RunCallbacks)
    LOAD_SDK(Discord_Client_Init)
    LOAD_SDK(Discord_Client_Drop)
    LOAD_SDK(Discord_Client_SetApplicationId)
    LOAD_SDK(Discord_Client_ClearRichPresence)
    LOAD_SDK(Discord_Client_UpdateRichPresence)
    LOAD_SDK(Discord_ClientResult_Successful)
    LOAD_SDK(Discord_ClientResult_Drop)
    LOAD_SDK(Discord_Activity_Init)
    LOAD_SDK(Discord_Activity_Drop)
    LOAD_SDK(Discord_Activity_SetType)
    LOAD_SDK(Discord_Activity_SetDetails)
    LOAD_SDK(Discord_Activity_SetState)
#undef LOAD_SDK
    p.Discord_Client_Init_fn(&p.client);
    p.Discord_Client_SetApplicationId_fn(&p.client, kApplicationId);
    p.initialized = true;
    event("discord.presence.sdk_loaded", "desktop SDK initialized", {{"result", "success"}});
    return true;
}

void updated(Discord_ClientResult* result, void*) {
    auto& p = presence();
    if (!result || !p.initialized) return;
    const bool success = p.Discord_ClientResult_Successful_fn(result);
    p.Discord_ClientResult_Drop_fn(result);
    p.inFlight = false;
    if (success) {
        p.lastUnavailable.clear();
        event("discord.presence.updated", "SDK confirmed activity",
              {{"activity_kind", p.submitted}, {"result", "success"}});
    } else {
        p.submitted.clear();
        p.nextAttempt = Clock::now() + std::chrono::seconds(15);
        unavailable(p, "discord_unavailable");
    }
}

void stopSdk(Presence& p, const char* reason) {
    if (p.initialized) {
        p.Discord_Client_ClearRichPresence_fn(&p.client);
        event("discord.presence.cleared", reason, {{"reason", reason}, {"result", "requested"}});
        p.Discord_Client_Drop_fn(&p.client);
        p.initialized = false;
    }
    if (p.library) FreeLibrary(p.library);
    p.library = nullptr;
    p.inFlight = false;
    p.submitted.clear();
}

Discord_String sdkString(const char* text, size_t size) {
    return {reinterpret_cast<uint8_t*>(const_cast<char*>(text)), size};
}
}  // namespace

void tickDiscordPresence(bool playing, bool multiplayer) {
    auto& p = presence();
    const auto now = Clock::now();
    if (now >= p.nextConfig) {
        p.nextConfig = now + std::chrono::seconds(2);
        bool enabled = false;
        try {
            std::ifstream file("config/discord-presence.json");
            nlohmann::json config;
            if (file >> config) enabled = config.value("enabled", false);
        } catch (...) {
            // Invalid or missing configuration leaves sharing off.
        }
        if (!enabled && p.initialized) stopSdk(p, "disabled");
        p.enabled = enabled;
    }
    if (!p.enabled) return;
    if (!p.initialized) {
        if (now < p.nextLoad) return;
        p.nextLoad = now + std::chrono::seconds(15);
        if (!loadSdk(p)) {
            unavailable(p, "sdk_runtime_missing_or_incompatible");
            return;
        }
    }
    p.Discord_RunCallbacks_fn();
    const char* kind = !playing ? "menu" : multiplayer ? "multiplayer" : "singleplayer";
    if (p.inFlight || p.submitted == kind || now < p.nextAttempt) return;
    const char* details = !playing ? "Main menu" : "In a game";
    const char* state = !playing ? "Browsing MiMITA" :
                        multiplayer ? "Multiplayer" : "Single player";
    auto detailsString = sdkString(details, std::char_traits<char>::length(details));
    auto stateString = sdkString(state, std::char_traits<char>::length(state));
    Discord_Activity activity{};
    p.Discord_Activity_Init_fn(&activity);
    p.Discord_Activity_SetType_fn(&activity, Discord_ActivityTypes_Playing);
    p.Discord_Activity_SetDetails_fn(&activity, &detailsString);
    p.Discord_Activity_SetState_fn(&activity, &stateString);
    p.submitted = kind;
    p.inFlight = true;
    p.Discord_Client_UpdateRichPresence_fn(&p.client, &activity, updated, nullptr, nullptr);
    p.Discord_Activity_Drop_fn(&activity);
}

void shutdownDiscordPresence() {
    stopSdk(presence(), "game_shutdown");
}

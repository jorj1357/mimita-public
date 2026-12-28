// R-DISCORD-PRESENCE-01 (docs/specs/discord/rich-presence.md).
// Owns the desktop SDK lifetime, unconnected rich presence, connected
// authorization/relationships/join callbacks and activity publication for one
// game generation. Never owns joins or account secrets: accepted join secrets
// are handed to social-client, tokens come from the website social backend.
#include "social/discord-presence.h"
#include "social/social-client.h"

#include "debug/structured-log.h"
#define DISCORD_API
#include "social/discord-sdk-c.h"
#include <windows.h>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
constexpr uint64_t kApplicationId = 1587117401999278202ULL;

std::string fromSdkString(const Discord_String& value)
{
    if (!value.ptr || value.size == 0) return {};
    return std::string(reinterpret_cast<const char*>(value.ptr), value.size);
}

Discord_String sdkString(const std::string& text)
{
    return {reinterpret_cast<uint8_t*>(const_cast<char*>(text.data())), text.size()};
}

struct Presence {
    HMODULE library = nullptr;
    Discord_Client client{};
    bool initialized = false;
    bool enabled = false;
    bool inFlight = false;
    bool connected = false;
    bool connecting = false;
    bool callbacksRegistered = false;
    bool launchRegistered = false;
    bool tokenRequested = false;
    bool connectedEver = false;
    std::string lastTokenTried;
    std::string submitted;
    std::string lastUnavailable;
    std::string lastConnectionStatus;
    std::string appliedKind;
    bool appliedConnected = false;
    Clock::time_point nextConfig{};
    Clock::time_point nextAttempt{};
    Clock::time_point nextLoad{};
    Clock::time_point nextTokenCheck{};
    Clock::time_point nextFriends{};
    bool friendsDirty = true;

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
    // Connected social capability (optional when older runtime is beside EXE).
    SDK_FUNCTION(Discord_Client_Connect);
    SDK_FUNCTION(Discord_Client_Disconnect);
    SDK_FUNCTION(Discord_Client_UpdateToken);
    SDK_FUNCTION(Discord_Client_SetStatusChangedCallback);
    SDK_FUNCTION(Discord_Client_SetActivityJoinCallback);
    SDK_FUNCTION(Discord_Client_RegisterLaunchCommand);
    SDK_FUNCTION(Discord_Activity_SetParty);
    SDK_FUNCTION(Discord_ActivityParty_Init);
    SDK_FUNCTION(Discord_ActivityParty_Drop);
    SDK_FUNCTION(Discord_ActivityParty_SetId);
    SDK_FUNCTION(Discord_ActivityParty_SetCurrentSize);
    SDK_FUNCTION(Discord_ActivityParty_SetMaxSize);
    SDK_FUNCTION(Discord_ActivityParty_SetPrivacy);
    SDK_FUNCTION(Discord_Activity_SetSecrets);
    SDK_FUNCTION(Discord_ActivitySecrets_Init);
    SDK_FUNCTION(Discord_ActivitySecrets_Drop);
    SDK_FUNCTION(Discord_ActivitySecrets_SetJoin);
    SDK_FUNCTION(Discord_Activity_SetSupportedPlatforms);
    SDK_FUNCTION(Discord_Client_GetRelationshipsByGroup);
    SDK_FUNCTION(Discord_Client_SetRelationshipGroupsUpdatedCallback);
    SDK_FUNCTION(Discord_Client_SetUserUpdatedCallback);
    SDK_FUNCTION(Discord_RelationshipHandle_Drop);
    SDK_FUNCTION(Discord_RelationshipHandle_DiscordRelationshipType);
    SDK_FUNCTION(Discord_RelationshipHandle_User);
    SDK_FUNCTION(Discord_UserHandle_Drop);
    SDK_FUNCTION(Discord_UserHandle_Id);
    SDK_FUNCTION(Discord_UserHandle_DisplayName);
    SDK_FUNCTION(Discord_UserHandle_Status);
    SDK_FUNCTION(Discord_UserHandle_GameActivity);
    SDK_FUNCTION(Discord_Client_CreateAuthorizationCodeVerifier);
    SDK_FUNCTION(Discord_AuthorizationCodeVerifier_Drop);
    SDK_FUNCTION(Discord_AuthorizationCodeVerifier_Verifier);
    SDK_FUNCTION(Discord_AuthorizationCodeVerifier_Challenge);
    SDK_FUNCTION(Discord_AuthorizationArgs_Init);
    SDK_FUNCTION(Discord_AuthorizationArgs_Drop);
    SDK_FUNCTION(Discord_AuthorizationArgs_SetClientId);
    SDK_FUNCTION(Discord_AuthorizationArgs_SetScopes);
    SDK_FUNCTION(Discord_AuthorizationArgs_SetCodeChallenge);
    SDK_FUNCTION(Discord_Client_Authorize);
    SDK_FUNCTION(Discord_Client_SendActivityJoinRequest);
    SDK_FUNCTION(Discord_Client_SendActivityJoinRequestReply);
    SDK_FUNCTION(Discord_Client_SetActivityInviteCreatedCallback);
    SDK_FUNCTION(Discord_Client_AcceptActivityInvite);
    SDK_FUNCTION(Discord_ActivityInvite_IsValid);
    SDK_FUNCTION(Discord_ActivityInvite_Type);
#undef SDK_FUNCTION
    bool connectedCapable() const
    {
        return Discord_Client_Connect_fn && Discord_Client_UpdateToken_fn &&
            Discord_Client_SetStatusChangedCallback_fn &&
            Discord_Client_SetActivityJoinCallback_fn &&
            Discord_Client_RegisterLaunchCommand_fn && Discord_Activity_SetParty_fn &&
            Discord_Activity_SetSecrets_fn && Discord_Client_GetRelationshipsByGroup_fn &&
            Discord_Client_CreateAuthorizationCodeVerifier_fn &&
            Discord_Client_Authorize_fn && Discord_AuthorizationArgs_Init_fn;
    }
};

Presence& presence()
{
    static Presence state;
    return state;
}

Discord_AuthorizationCodeVerifier gAuthVerifier{};
bool gHasAuthVerifier = false;

void event(const char* name, const char* reason, const nlohmann::json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        name, "", reason, 0, fields, __FILE__, __LINE__, __func__);
}

void unavailable(Presence& p, const char* reason)
{
    if (p.lastUnavailable == reason) return;
    p.lastUnavailable = reason;
    event("discord.presence.unavailable", reason, {{"reason", reason}});
}

void connectionEvent(Presence& p, const char* status, const char* reason, bool authorized)
{
    if (p.lastConnectionStatus == status) return;
    p.lastConnectionStatus = status;
    event("social.discord.connection", reason,
        {{"status", status}, {"reason_code", reason}, {"authorized", authorized}});
}

void updated(Discord_ClientResult* result, void*)
{
    auto& p = presence();
    if (!result || !p.initialized) return;
    const bool success = p.Discord_ClientResult_Successful_fn(result);
    p.Discord_ClientResult_Drop_fn(result);
    p.inFlight = false;
    const bool connectedNow = p.connected;
    if (success) {
        p.lastUnavailable.clear();
        event("discord.presence.updated", "SDK confirmed activity",
              {{"activity_kind", p.appliedKind}, {"result", "success"}});
        auto view = socialActivityView();
        event("social.discord.activity.applied", "SDK confirmed social activity",
              {{"activity_kind", p.appliedKind}, {"connected", connectedNow},
               {"details_shared", view.shareDetails},
               {"party_size", view.shareDetails ? view.players : 0},
               {"party_max", view.shareDetails ? view.maxPlayers : 0},
               {"has_join_ref", connectedNow && !view.joinRef.empty() && view.shareJoin},
               {"result", "success"}});
    } else {
        p.submitted.clear();
        p.nextAttempt = Clock::now() + std::chrono::seconds(15);
        unavailable(p, "discord_unavailable");
        event("social.discord.activity.applied", "SDK rejected social activity",
              {{"activity_kind", p.appliedKind}, {"connected", connectedNow},
               {"result", "failed"}, {"reason_code", "sdk_update_failed"}});
    }
}

void updateTokenDone(Discord_ClientResult* result, void*)
{
    auto& p = presence();
    if (!result) return;
    const bool success = p.Discord_ClientResult_Successful_fn(result);
    p.Discord_ClientResult_Drop_fn(result);
    p.connecting = false;
    if (success && p.initialized && p.Discord_Client_Connect_fn) {
        p.Discord_Client_Connect_fn(&p.client);
        connectionEvent(p, "connecting", "token_accepted", true);
    } else {
        connectionEvent(p, "failed", "token_rejected", false);
        p.tokenRequested = false;
    }
}

void statusChanged(Discord_Client_Status status, Discord_Client_Error error, int32_t, void*)
{
    auto& p = presence();
    if (!p.initialized) return;
    if (status == Discord_Client_Status_Ready) {
        p.connected = true;
        p.connecting = false;
        p.friendsDirty = true;
        p.nextFriends = Clock::now();
        socialDiscordSetReady(true);
        connectionEvent(p, "authorized", "sdk_ready", true);
    } else if (status == Discord_Client_Status_Disconnected ||
               status == Discord_Client_Status_Disconnecting) {
        p.connected = false;
        p.connecting = false;
        socialDiscordSetReady(false);
        connectionEvent(p, "disconnected", error == Discord_Client_Error_None ? "sdk_disconnected" : "sdk_error", false);
    } else if (status == Discord_Client_Status_Connecting ||
               status == Discord_Client_Status_Reconnecting) {
        socialDiscordSetReady(false);
        connectionEvent(p, "connecting", "sdk_connecting", false);
    }
}

void activityJoin(Discord_String joinSecret, void*)
{
    const std::string secret = fromSdkString(joinSecret);
    if (!secret.empty()) socialDiscordNotifyJoinSecret(secret);
}

void inviteActionDone(Discord_ClientResult* result, void*)
{
    auto& p = presence();
    if (result) p.Discord_ClientResult_Drop_fn(result);
}

void acceptInviteDone(Discord_ClientResult* result, Discord_String joinSecret, void*)
{
    auto& p = presence();
    const bool ok = result && p.Discord_ClientResult_Successful_fn(result);
    if (result) p.Discord_ClientResult_Drop_fn(result);
    if (ok) {
        const std::string secret = fromSdkString(joinSecret);
        if (!secret.empty()) socialDiscordNotifyJoinSecret(secret);
    }
}

void activityInviteCreated(Discord_ActivityInvite* invite, void*)
{
    auto& p = presence();
    if (!invite || !p.Discord_ActivityInvite_Type_fn || !p.Discord_ActivityInvite_IsValid_fn) return;
    if (!p.Discord_ActivityInvite_IsValid_fn(invite)) return;
    const auto type = p.Discord_ActivityInvite_Type_fn(invite);
    if (type == Discord_ActivityActionTypes_JoinRequest) {
        auto view = socialActivityView();
        if (view.shareJoin && view.joinRef.size()) {
            if (p.Discord_Client_SendActivityJoinRequestReply_fn)
                p.Discord_Client_SendActivityJoinRequestReply_fn(&p.client, invite, inviteActionDone, nullptr, nullptr);
        }
    } else if (type == Discord_ActivityActionTypes_Join) {
        if (p.Discord_Client_AcceptActivityInvite_fn)
            p.Discord_Client_AcceptActivityInvite_fn(&p.client, invite, acceptInviteDone, nullptr, nullptr);
    }
}

void relationshipsChanged(uint64_t, void*)
{
    auto& p = presence();
    p.friendsDirty = true;
}

void authDone(Discord_ClientResult* result, Discord_String code, Discord_String redirectUri, void*)
{
    auto& p = presence();
    bool success = result && p.Discord_ClientResult_Successful_fn(result);
    if (result) p.Discord_ClientResult_Drop_fn(result);
    std::string codeText = fromSdkString(code);
    std::string redirectText = fromSdkString(redirectUri);
    std::string verifierText;
    if (gHasAuthVerifier && p.Discord_AuthorizationCodeVerifier_Verifier_fn) {
        Discord_String verifierOut{};
        p.Discord_AuthorizationCodeVerifier_Verifier_fn(&gAuthVerifier, &verifierOut);
        verifierText = fromSdkString(verifierOut);
    }
    if (gHasAuthVerifier && p.Discord_AuthorizationCodeVerifier_Drop_fn) {
        p.Discord_AuthorizationCodeVerifier_Drop_fn(&gAuthVerifier);
        gHasAuthVerifier = false;
    }
    if (success && !codeText.empty() && !verifierText.empty()) {
        socialDiscordLinkComplete(codeText, verifierText,
            redirectText.empty() ? "http://127.0.0.1/callback" : redirectText);
    } else {
        socialDiscordLinkFailed("oauth_cancelled_or_failed");
    }
}

void startDiscordLink(Presence& p)
{
    if (!p.connectedCapable() || !p.initialized) {
        socialDiscordLinkFailed("sdk_missing");
        return;
    }
    if (!socialIsAccountAuth()) {
        socialDiscordLinkFailed("not_signed_in");
        return;
    }
    if (gHasAuthVerifier) return;
    p.Discord_Client_CreateAuthorizationCodeVerifier_fn(&p.client, &gAuthVerifier);
    gHasAuthVerifier = true;
    Discord_AuthorizationCodeChallenge challenge{};
    p.Discord_AuthorizationCodeVerifier_Challenge_fn(&gAuthVerifier, &challenge);
    Discord_AuthorizationArgs args{};
    p.Discord_AuthorizationArgs_Init_fn(&args);
    p.Discord_AuthorizationArgs_SetClientId_fn(&args, kApplicationId);
    std::string scopes = "openid sdk.social_layer_presence";
    p.Discord_AuthorizationArgs_SetScopes_fn(&args, sdkString(scopes));
    p.Discord_AuthorizationArgs_SetCodeChallenge_fn(&args, &challenge);
    p.Discord_Client_Authorize_fn(&p.client, &args, authDone, nullptr, nullptr);
    p.Discord_AuthorizationArgs_Drop_fn(&args);
    event("social.discord.link.started", "Discord OAuth authorization started",
          {{"result", "requested"}});
}

bool loadSdk(Presence& p)
{
    wchar_t executable[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768) return false;
    const auto dll = std::filesystem::path(executable).parent_path() /
                     L"discord_partner_sdk.dll";
    p.library = LoadLibraryExW(dll.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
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
#define LOAD_SDK_REQ(name) \
    p.name##_fn = reinterpret_cast<decltype(p.name##_fn)>(GetProcAddress(p.library, #name)); \
    if (!p.name##_fn) { FreeLibrary(p.library); p.library = nullptr; return false; }
#define LOAD_SDK_OPT(name) \
    p.name##_fn = reinterpret_cast<decltype(p.name##_fn)>(GetProcAddress(p.library, #name));
    LOAD_SDK_REQ(Discord_RunCallbacks)
    LOAD_SDK_REQ(Discord_Client_Init)
    LOAD_SDK_REQ(Discord_Client_Drop)
    LOAD_SDK_REQ(Discord_Client_SetApplicationId)
    LOAD_SDK_REQ(Discord_Client_ClearRichPresence)
    LOAD_SDK_REQ(Discord_Client_UpdateRichPresence)
    LOAD_SDK_REQ(Discord_ClientResult_Successful)
    LOAD_SDK_REQ(Discord_ClientResult_Drop)
    LOAD_SDK_REQ(Discord_Activity_Init)
    LOAD_SDK_REQ(Discord_Activity_Drop)
    LOAD_SDK_REQ(Discord_Activity_SetType)
    LOAD_SDK_REQ(Discord_Activity_SetDetails)
    LOAD_SDK_REQ(Discord_Activity_SetState)
    LOAD_SDK_OPT(Discord_Client_Connect)
    LOAD_SDK_OPT(Discord_Client_Disconnect)
    LOAD_SDK_OPT(Discord_Client_UpdateToken)
    LOAD_SDK_OPT(Discord_Client_SetStatusChangedCallback)
    LOAD_SDK_OPT(Discord_Client_SetActivityJoinCallback)
    LOAD_SDK_OPT(Discord_Client_RegisterLaunchCommand)
    LOAD_SDK_OPT(Discord_Activity_SetParty)
    LOAD_SDK_OPT(Discord_ActivityParty_Init)
    LOAD_SDK_OPT(Discord_ActivityParty_Drop)
    LOAD_SDK_OPT(Discord_ActivityParty_SetId)
    LOAD_SDK_OPT(Discord_ActivityParty_SetCurrentSize)
    LOAD_SDK_OPT(Discord_ActivityParty_SetMaxSize)
    LOAD_SDK_OPT(Discord_ActivityParty_SetPrivacy)
    LOAD_SDK_OPT(Discord_Activity_SetSecrets)
    LOAD_SDK_OPT(Discord_ActivitySecrets_Init)
    LOAD_SDK_OPT(Discord_ActivitySecrets_Drop)
    LOAD_SDK_OPT(Discord_ActivitySecrets_SetJoin)
    LOAD_SDK_OPT(Discord_Activity_SetSupportedPlatforms)
    LOAD_SDK_OPT(Discord_Client_GetRelationshipsByGroup)
    LOAD_SDK_OPT(Discord_Client_SetRelationshipGroupsUpdatedCallback)
    LOAD_SDK_OPT(Discord_Client_SetUserUpdatedCallback)
    LOAD_SDK_OPT(Discord_RelationshipHandle_Drop)
    LOAD_SDK_OPT(Discord_RelationshipHandle_DiscordRelationshipType)
    LOAD_SDK_OPT(Discord_RelationshipHandle_User)
    LOAD_SDK_OPT(Discord_UserHandle_Drop)
    LOAD_SDK_OPT(Discord_UserHandle_Id)
    LOAD_SDK_OPT(Discord_UserHandle_DisplayName)
    LOAD_SDK_OPT(Discord_UserHandle_Status)
    LOAD_SDK_OPT(Discord_UserHandle_GameActivity)
    LOAD_SDK_OPT(Discord_Client_CreateAuthorizationCodeVerifier)
    LOAD_SDK_OPT(Discord_AuthorizationCodeVerifier_Drop)
    LOAD_SDK_OPT(Discord_AuthorizationCodeVerifier_Verifier)
    LOAD_SDK_OPT(Discord_AuthorizationCodeVerifier_Challenge)
    LOAD_SDK_OPT(Discord_AuthorizationArgs_Init)
    LOAD_SDK_OPT(Discord_AuthorizationArgs_Drop)
    LOAD_SDK_OPT(Discord_AuthorizationArgs_SetClientId)
    LOAD_SDK_OPT(Discord_AuthorizationArgs_SetScopes)
    LOAD_SDK_OPT(Discord_AuthorizationArgs_SetCodeChallenge)
    LOAD_SDK_OPT(Discord_Client_Authorize)
    LOAD_SDK_OPT(Discord_Client_SendActivityJoinRequest)
    LOAD_SDK_OPT(Discord_Client_SendActivityJoinRequestReply)
    LOAD_SDK_OPT(Discord_Client_SetActivityInviteCreatedCallback)
    LOAD_SDK_OPT(Discord_Client_AcceptActivityInvite)
    LOAD_SDK_OPT(Discord_ActivityInvite_IsValid)
    LOAD_SDK_OPT(Discord_ActivityInvite_Type)
#undef LOAD_SDK_REQ
#undef LOAD_SDK_OPT
    p.Discord_Client_Init_fn(&p.client);
    p.Discord_Client_SetApplicationId_fn(&p.client, kApplicationId);
    p.initialized = true;
    // Callbacks MUST be registered before Connect so a cold-launched pending
    // join is never dropped.
    if (p.connectedCapable()) {
        p.Discord_Client_SetStatusChangedCallback_fn(&p.client, statusChanged, nullptr, nullptr);
        p.Discord_Client_SetActivityJoinCallback_fn(&p.client, activityJoin, nullptr, nullptr);
        if (p.Discord_Client_SetRelationshipGroupsUpdatedCallback_fn)
            p.Discord_Client_SetRelationshipGroupsUpdatedCallback_fn(&p.client, relationshipsChanged, nullptr, nullptr);
        if (p.Discord_Client_SetUserUpdatedCallback_fn)
            p.Discord_Client_SetUserUpdatedCallback_fn(&p.client, relationshipsChanged, nullptr, nullptr);
        if (p.Discord_Client_SetActivityInviteCreatedCallback_fn)
            p.Discord_Client_SetActivityInviteCreatedCallback_fn(&p.client, activityInviteCreated, nullptr, nullptr);
        if (p.Discord_Client_RegisterLaunchCommand_fn) {
            std::string launch = "mimita://";
            p.launchRegistered = p.Discord_Client_RegisterLaunchCommand_fn(
                &p.client, kApplicationId, sdkString(launch));
        }
        p.callbacksRegistered = true;
    }
    event("discord.presence.sdk_loaded", "desktop SDK initialized",
          {{"result", "success"}, {"connected_capable", p.connectedCapable()}});
    return true;
}

void stopSdk(Presence& p, const char* reason)
{
    if (p.initialized) {
        if (p.connected && p.connectedCapable() && p.Discord_Client_Disconnect_fn)
            p.Discord_Client_Disconnect_fn(&p.client);
        p.Discord_Client_ClearRichPresence_fn(&p.client);
        event("discord.presence.cleared", reason, {{"reason", reason}, {"result", "requested"}});
        p.Discord_Client_Drop_fn(&p.client);
        p.initialized = false;
    }
    if (p.library) FreeLibrary(p.library);
    p.library = nullptr;
    p.inFlight = false;
    p.connected = false;
    p.connecting = false;
    p.callbacksRegistered = false;
    p.tokenRequested = false;
    p.submitted.clear();
    p.lastTokenTried.clear();
    socialDiscordSetReady(false);
}

void refreshFriends(Presence& p)
{
    if (!p.connected || !p.connectedCapable() || !p.Discord_Client_GetRelationshipsByGroup_fn)
        return;
    std::vector<DiscordFriendInfo> friends;
    static const Discord_RelationshipGroupType groups[] = {
        Discord_RelationshipGroupType_OnlinePlayingGame,
        Discord_RelationshipGroupType_OnlineElsewhere,
        Discord_RelationshipGroupType_Offline
    };
    for (auto group : groups) {
        Discord_RelationshipHandleSpan span{};
        p.Discord_Client_GetRelationshipsByGroup_fn(&p.client, group, &span);
        if (!span.ptr) continue;
        for (size_t i = 0; i < span.size; ++i) {
            auto* rel = &span.ptr[i];
            if (rel->opaque && p.Discord_RelationshipHandle_DiscordRelationshipType_fn(rel) ==
                    Discord_RelationshipType_Friend) {
                Discord_UserHandle user{};
                if (p.Discord_RelationshipHandle_User_fn(rel, &user) && user.opaque) {
                    DiscordFriendInfo f;
                    f.id = std::to_string((unsigned long long)p.Discord_UserHandle_Id_fn(&user));
                    if (p.Discord_UserHandle_DisplayName_fn) {
                        Discord_String name{};
                        p.Discord_UserHandle_DisplayName_fn(&user, &name);
                        f.name = fromSdkString(name);
                    }
                    auto status = p.Discord_UserHandle_Status_fn(&user);
                    f.online = status != Discord_StatusType_Offline &&
                        status != Discord_StatusType_Invisible && status != Discord_StatusType_Unknown &&
                        status != Discord_StatusType_Blocked;
                    if (p.Discord_UserHandle_GameActivity_fn) {
                        Discord_Activity activity{};
                        if (p.Discord_UserHandle_GameActivity_fn(&user, &activity)) {
                            f.playingThisGame = true;
                            p.Discord_Activity_Drop_fn(&activity);
                        }
                    }
                    if (f.online || f.playingThisGame) friends.push_back(std::move(f));
                    if (p.Discord_UserHandle_Drop_fn) p.Discord_UserHandle_Drop_fn(&user);
                }
            }
            if (p.Discord_RelationshipHandle_Drop_fn) p.Discord_RelationshipHandle_Drop_fn(rel);
        }
    }
    socialDiscordSetFriends(friends);
    int online = 0, playing = 0;
    for (const auto& f : friends) { if (f.online) ++online; if (f.playingThisGame) ++playing; }
    event("social.discord.friends.updated", "Discord relationship snapshot applied", {
        {"authorized", true}, {"discord_online_count", online}, {"discord_playing_count", playing},
        {"mimita_online_count", socialClientSnapshot().mimitaFriendsOnline},
        {"playing_total_count", playing}, {"snapshot_reason", "relationship"}
    });
}

void tickConnected(Presence& p, const SocialActivityView& view, Clock::time_point now)
{
    if (!p.connectedCapable()) return;
    // Link request handled only after callbacks are registered.
    if (socialDiscordTakeLinkBegin()) startDiscordLink(p);

    const std::string token = socialDiscordAccessToken();
    if (token.empty()) {
        if (p.connected && p.Discord_Client_Disconnect_fn) {
            p.Discord_Client_Disconnect_fn(&p.client);
            p.connected = false;
            p.connecting = false;
            p.tokenRequested = false;
            p.lastTokenTried.clear();
            socialDiscordSetReady(false);
            socialDiscordSetFriends({});
            connectionEvent(p, "disconnected", "unlinked", false);
            event("social.discord.friends.updated", "Discord friend view cleared after unlink",
                {{"authorized", false}, {"discord_online_count", 0}, {"discord_playing_count", 0},
                 {"mimita_online_count", socialClientSnapshot().mimitaFriendsOnline},
                 {"playing_total_count", 0}, {"snapshot_reason", "revoked"}});
        }
        return;
    }
    if (!p.connected && !p.connecting && (token != p.lastTokenTried || !p.tokenRequested) &&
        now >= p.nextTokenCheck) {
        p.lastTokenTried = token;
        p.tokenRequested = true;
        p.connecting = true;
        p.nextTokenCheck = now + std::chrono::seconds(10);
        p.Discord_Client_UpdateToken_fn(&p.client, Discord_AuthorizationTokenType_Bearer,
            sdkString(token), updateTokenDone, nullptr, nullptr);
    }
    if (p.connected && (p.friendsDirty || now >= p.nextFriends)) {
        p.friendsDirty = false;
        p.nextFriends = now + std::chrono::seconds(5);
        refreshFriends(p);
    }
}

void publishActivity(Presence& p, const SocialActivityView& view, Clock::time_point now)
{
    if (p.inFlight || now < p.nextAttempt) return;
    auto& cfg = p;
    (void)cfg;
    const bool connected = p.connected && !socialDiscordAccessToken().empty();
    std::string kind;
    std::string details, state;
    if (!view.playing) {
        kind = "menu";
        details = "Main menu";
        state = "Browsing MiMITA";
    } else if (!view.multiplayer) {
        kind = "singleplayer";
        details = "Single player";
        state = view.shareDetails && !view.gamemode.empty() ? view.gamemode : "In a game";
    } else {
        const bool privateView = !view.shareDetails;
        kind = privateView ? "private" : "multiplayer";
        details = privateView ? "In a session" : (view.map.empty() ? "MiMITA session" : view.map);
        state = privateView ? "Group session" : (view.gamemode.empty() ? "Multiplayer" : view.gamemode);
    }
    const bool includeJoin = connected && view.playing && view.multiplayer && view.shareJoin &&
        !view.joinRef.empty() && view.shareDetails;
    std::string signature = kind + "|" + details + "|" + state + "|" +
        std::to_string(view.players) + "/" + std::to_string(view.maxPlayers) + "|" +
        (includeJoin ? view.joinRef : "") + "|" + (connected ? "1" : "0") + "|" +
        (view.shareDetails ? "1" : "0");
    if (p.submitted == signature) return;

    Discord_Activity activity{};
    p.Discord_Activity_Init_fn(&activity);
    p.Discord_Activity_SetType_fn(&activity, Discord_ActivityTypes_Playing);
    Discord_String detailsString = sdkString(details);
    Discord_String stateString = sdkString(state);
    p.Discord_Activity_SetDetails_fn(&activity, &detailsString);
    p.Discord_Activity_SetState_fn(&activity, &stateString);
    Discord_ActivityParty party{};
    bool hasParty = false;
    Discord_ActivitySecrets secrets{};
    bool hasSecrets = false;
    if (p.Discord_Activity_SetParty_fn && p.Discord_ActivityParty_Init_fn &&
        socialConfigGet().share_activity) {
        p.Discord_ActivityParty_Init_fn(&party);
        hasParty = true;
        std::string partyId = view.partyId.empty() ? socialSessionId() : view.partyId;
        p.Discord_ActivityParty_SetId_fn(&party, sdkString(partyId));
        int currentSize = std::max(1, view.players);
        int maxSize = std::max(currentSize, view.maxPlayers > 0 ? view.maxPlayers : 8);
        p.Discord_ActivityParty_SetCurrentSize_fn(&party, currentSize);
        p.Discord_ActivityParty_SetMaxSize_fn(&party, maxSize);
        if (p.Discord_ActivityParty_SetPrivacy_fn) {
            p.Discord_ActivityParty_SetPrivacy_fn(&party,
                (view.shareDetails && includeJoin) ? Discord_ActivityPartyPrivacy_Public
                                                   : Discord_ActivityPartyPrivacy_Private);
        }
        p.Discord_Activity_SetParty_fn(&activity, &party);
    }
    if (includeJoin && p.Discord_Activity_SetSecrets_fn && p.Discord_ActivitySecrets_Init_fn &&
        p.Discord_ActivitySecrets_SetJoin_fn) {
        p.Discord_ActivitySecrets_Init_fn(&secrets);
        hasSecrets = true;
        p.Discord_ActivitySecrets_SetJoin_fn(&secrets, sdkString(view.joinRef));
        p.Discord_Activity_SetSecrets_fn(&activity, &secrets);
    }
    if (p.Discord_Activity_SetSupportedPlatforms_fn)
        p.Discord_Activity_SetSupportedPlatforms_fn(&activity, Discord_ActivityGamePlatforms_Desktop);

    p.submitted = signature;
    p.appliedKind = kind;
    p.inFlight = true;
    p.Discord_Client_UpdateRichPresence_fn(&p.client, &activity, updated, nullptr, nullptr);
    if (hasSecrets && p.Discord_ActivitySecrets_Drop_fn) p.Discord_ActivitySecrets_Drop_fn(&secrets);
    if (hasParty && p.Discord_ActivityParty_Drop_fn) p.Discord_ActivityParty_Drop_fn(&party);
    p.Discord_Activity_Drop_fn(&activity);
}
} // namespace

void tickDiscordPresence(bool playing, bool multiplayer)
{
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
    auto view = socialActivityView();
    if (p.connectedCapable()) tickConnected(p, view, now);
    if (p.connected && p.Discord_RunCallbacks_fn) p.Discord_RunCallbacks_fn();
    // Legacy call path kept for unconnected desktop presence: when config is
    // disabled above this returns early, and games without OAuth still show
    // playing state.
    if (!view.playing) {
        view.multiplayer = multiplayer;
        view.playing = playing;
    }
    publishActivity(p, view, now);
}

bool discordSendJoinRequest(const std::string& discordUserId)
{
    auto& p = presence();
    if (!p.initialized || !p.connected || !p.connectedCapable() ||
        !p.Discord_Client_SendActivityJoinRequest_fn) return false;
    uint64_t id = 0;
    try { id = std::stoull(discordUserId); } catch (...) { return false; }
    if (!id) return false;
    p.Discord_Client_SendActivityJoinRequest_fn(&p.client, id, inviteActionDone, nullptr, nullptr);
    event("social.discord.join.requested", "Discord activity join request sent",
        {{"source", "discord_join_request"}, {"has_ref", false}, {"cold_launch", false}});
    return true;
}

void shutdownDiscordPresence()
{
    stopSdk(presence(), "game_shutdown");
}

// R-DISCORD-PRESENCE-01 / docs/specs/social/discord-integration.md
// Client-side social presence, friend presence cache, Discord account link
// bridge and join-reference resolver. Network work runs off the game thread;
// gameplay joins are dispatched on the game thread through queueServerJoin.
#pragma once

#include <string>
#include <vector>
#include <cstdint>

struct SocialConfig
{
    bool enabled = true;
    bool share_activity = true;
    bool share_details = true;
    bool allow_friends_join = true;
    bool allow_discord_join = true;
    bool invisible = false;
};

struct SocialFriendInfo
{
    int id = 0;
    std::string username;
    std::string displayName;
    std::string discordUserId;
    std::string state = "offline";
    std::string map;
    std::string gamemode;
    std::string serverName;
    int players = 0;
    int maxPlayers = 0;
    bool online = false;
    bool playing = false;
    bool joinAvailable = false;
    bool discordLinked = false;
};

struct DiscordFriendInfo
{
    std::string id;
    std::string name;
    bool online = false;
    bool playingThisGame = false;
};

struct SocialSnapshot
{
    bool authenticated = false;
    bool backendAvailable = false;
    bool discordLinked = false;
    std::string discordUsername;
    int onlinePlayers = 0;
    int mimitaFriendsOnline = 0;
    int friendsPlayingMimita = 0;
    int discordFriendsOnline = 0;
    int discordFriendsPlaying = 0;
    std::string asOfUtc;
    int freshnessTtlMs = 45000;
    std::string lastError;
    std::vector<SocialFriendInfo> friends;
    std::vector<DiscordFriendInfo> discordFriends;
    bool discordSdkReady = false;
};

struct SocialActivityView
{
    bool playing = false;
    bool multiplayer = false;
    bool shareDetails = true;
    bool shareJoin = false;
    std::string map;
    std::string gamemode;
    std::string serverName;
    int players = 0;
    int maxPlayers = 0;
    std::string joinRef;
    std::string partyId;
};

void tickSocialClient(bool playing, bool multiplayer);
void shutdownSocialClient();
SocialConfig socialConfigGet();
void socialConfigSet(const SocialConfig& config);
SocialSnapshot socialClientSnapshot();
SocialActivityView socialActivityView();
const std::string& socialSessionId();
std::string socialAuthToken();
bool socialIsAccountAuth();

// Discord connected-SDK bridge.
std::string socialDiscordAccessToken();
bool socialDiscordTokenAvailable();
void socialDiscordLinkBegin();            // starts SDK Authorize on next tick
void socialDiscordLinkComplete(const std::string& code, const std::string& verifier,
                               const std::string& redirectUri);
void socialDiscordLinkFailed(const std::string& reason);
void socialDiscordUnlink();
void socialDiscordSetReady(bool ready);
void socialDiscordSetFriends(const std::vector<DiscordFriendInfo>& friends);
bool socialDiscordTakeLinkBegin();
void socialDiscordNotifyJoinSecret(const std::string& joinSecret);
std::vector<std::string> socialDiscordTakePendingJoinSecrets();
void socialRequestJoinResolve(const std::string& joinRef, const std::string& source, bool coldLaunch);
void socialRequestFriendJoin(int targetUserId);
void socialRequestDiscordFriendJoin(const std::string& discordUserId);
void socialRefreshNow();
void socialSetDiscordAccessTokenForTest(const std::string& token);

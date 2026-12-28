#include "friends-menu.h"
#include "../ui-system.h"
#include "../gui-coord.h"
#include "social/social-client.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <unordered_set>
#include <vector>

namespace {
std::string trimName(const std::string& value, size_t maxLen = 28)
{
    if (value.size() <= maxLen) return value;
    return value.substr(0, maxLen - 3) + "...";
}

void sectionTitle(const char* text, float y)
{
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    uiDrawText(text, cs.designToScreenX(70.0f), cs.designToScreenY(y),
               0.34f, {0.65f, 0.85f, 1.0f, 1.0f});
}
}

FriendsMenuResult drawFriendsMenu(GLFWwindow* win)
{
    FriendsMenuResult result{};
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    SocialSnapshot snap = socialClientSnapshot();
    SocialConfig cfg = socialConfigGet();

    // Background and header.
    UIRect bg = {0, 0, (float)uiScreenW(), (float)uiScreenH()};
    uiDrawRect(bg, {0.035f, 0.04f, 0.052f, 1.0f}, "friends-bg");
    uiDrawText("FRIENDS", cs.designToScreenX(70.0f), cs.designToScreenY(45.0f),
               0.55f, {0.88f, 0.93f, 0.98f, 1.0f});

    char header[192];
    snprintf(header, sizeof(header), "%d players online  |  %d MiMITA friends  |  %d Discord online  |  %d playing",
             snap.onlinePlayers, snap.mimitaFriendsOnline, snap.discordFriendsOnline,
             snap.friendsPlayingMimita);
    uiDrawText(header, cs.designToScreenX(70.0f), cs.designToScreenY(100.0f),
               0.27f, {0.55f, 0.85f, 0.65f, 1.0f});

    if (!snap.backendAvailable && snap.lastError.empty())
        uiDrawText("Social service unavailable - game remains playable",
                   cs.designToScreenX(70.0f), cs.designToScreenY(130.0f), 0.22f,
                   {0.85f, 0.6f, 0.3f, 1.0f});
    else if (!snap.lastError.empty() && snap.lastError != "not_linked")
        uiDrawText(("Status: " + snap.lastError).c_str(),
                   cs.designToScreenX(70.0f), cs.designToScreenY(130.0f), 0.22f,
                   {0.85f, 0.6f, 0.3f, 1.0f});

    // Discord link / unlink controls.
    if (UIButtonState back = uiButton(win, "BACK", {70.0f, 990.0f, 180.0f, 46.0f},
                                      {0.3f, 0.35f, 0.45f, 1.0f}, "friends_back");
        back.clicked) {
        result.goBack = true;
    }
    if (snap.discordLinked) {
        std::string linked = "Discord linked: " + (snap.discordUsername.empty() ? "connected" : snap.discordUsername);
        uiDrawText(linked.c_str(), cs.designToScreenX(1340.0f), cs.designToScreenY(58.0f),
                   0.27f, {0.55f, 0.85f, 1.0f, 1.0f});
        if (uiButton(win, "UNLINK DISCORD", {1600.0f, 45.0f, 220.0f, 42.0f},
                     {0.45f, 0.2f, 0.2f, 1.0f}, "friends_unlink_discord").clicked) {
            socialDiscordUnlink();
        }
    } else {
        if (uiButton(win, "LINK DISCORD", {1500.0f, 45.0f, 320.0f, 42.0f},
                     {0.25f, 0.42f, 0.8f, 1.0f}, "friends_link_discord").clicked) {
            socialDiscordLinkBegin();
        }
    }

    // Privacy toggles.
    auto toggleButton = [&](const char* label, bool value, float x, float y, const char* id) {
        char text[96];
        snprintf(text, sizeof(text), "%s: %s", label, value ? "ON" : "OFF");
        UIButtonState s = uiButton(win, text, {x, y, 330.0f, 38.0f},
            value ? glm::vec4{0.18f, 0.5f, 0.3f, 1.0f} : glm::vec4{0.3f, 0.3f, 0.35f, 1.0f}, id);
        return s.clicked;
    };
    bool changed = false;
    if (toggleButton("Share activity", cfg.share_activity, 70.0f, 165.0f, "friends_toggle_activity")) {
        cfg.share_activity = !cfg.share_activity; changed = true;
    }
    if (toggleButton("Share mode/map", cfg.share_details, 420.0f, 165.0f, "friends_toggle_details")) {
        cfg.share_details = !cfg.share_details; changed = true;
    }
    if (toggleButton("Friends can join", cfg.allow_friends_join, 770.0f, 165.0f, "friends_toggle_friends_join")) {
        cfg.allow_friends_join = !cfg.allow_friends_join; changed = true;
    }
    if (toggleButton("Discord can join", cfg.allow_discord_join, 1120.0f, 165.0f, "friends_toggle_discord_join")) {
        cfg.allow_discord_join = !cfg.allow_discord_join; changed = true;
    }
    if (toggleButton("Invisible", cfg.invisible, 1470.0f, 165.0f, "friends_toggle_invisible")) {
        cfg.invisible = !cfg.invisible; changed = true;
    }
    if (changed) socialConfigSet(cfg);

    // Friend sections.
    std::vector<SocialFriendInfo> playing, online, offline;
    std::unordered_set<std::string> linkedDiscordIds;
    for (const auto& f : snap.friends) {
        if (!f.discordUserId.empty()) linkedDiscordIds.insert(f.discordUserId);
        if (!f.online) offline.push_back(f);
        else if (f.playing) playing.push_back(f);
        else online.push_back(f);
    }
    float y = 220.0f;
    auto drawFriendRow = [&](const SocialFriendInfo& f) {
        std::string name = trimName(f.displayName.empty() ? f.username : f.displayName);
        std::string badges = f.discordLinked ? " [MiMITA+Discord]" : " [MiMITA]";
        std::string detail;
        if (f.playing) {
            detail = f.map.empty() ? "Playing MiMITA" : ("Playing " + f.map);
            if (!f.gamemode.empty()) detail += " / " + f.gamemode;
            if (f.maxPlayers > 0) detail += " (" + std::to_string(f.players) + "/" + std::to_string(f.maxPlayers) + ")";
        } else if (f.online) {
            detail = "Online in MiMITA";
        } else {
            detail = "Offline";
        }
        uiDrawText((name + badges).c_str(), cs.designToScreenX(90.0f), cs.designToScreenY(y),
                   0.28f, {0.9f, 0.93f, 0.97f, 1.0f});
        uiDrawText(detail.c_str(), cs.designToScreenX(560.0f), cs.designToScreenY(y),
                   0.24f, f.playing ? glm::vec4{0.55f, 0.9f, 0.65f, 1.0f} : glm::vec4{0.6f, 0.65f, 0.75f, 1.0f});
        if (f.joinAvailable) {
            std::string buttonId = "friends_join_" + std::to_string(f.id);
            if (uiButton(win, "JOIN", {1640.0f, y - 6.0f, 140.0f, 36.0f},
                         {0.16f, 0.56f, 0.27f, 1.0f}, buttonId.c_str()).clicked) {
                socialRequestFriendJoin(f.id);
            }
        } else if (f.playing) {
            uiDrawText("Not joinable", cs.designToScreenX(1640.0f), cs.designToScreenY(y),
                       0.22f, {0.55f, 0.55f, 0.6f, 1.0f});
        }
        y += 42.0f;
    };

    sectionTitle(("PLAYING MIMITA (" + std::to_string(playing.size()) + ")").c_str(), y);
    y += 32.0f;
    if (playing.empty()) {
        uiDrawText("No friends currently playing", cs.designToScreenX(90.0f), cs.designToScreenY(y),
                   0.23f, {0.5f, 0.55f, 0.62f, 1.0f});
        y += 36.0f;
    }
    for (const auto& f : playing) { if (y < 930.0f) drawFriendRow(f); }

    y = std::max(y + 9.0f, 300.0f);
    sectionTitle(("ONLINE - MIMITA (" + std::to_string(online.size()) + ")").c_str(), y);
    y += 32.0f;
    for (const auto& f : online) { if (y < 930.0f) drawFriendRow(f); }

    // Discord-only friends (not merged to a linked MiMITA friend).
    std::vector<DiscordFriendInfo> discordOnly;
    for (const auto& d : snap.discordFriends) {
        if (linkedDiscordIds.find(d.id) == linkedDiscordIds.end()) discordOnly.push_back(d);
    }
    if (!discordOnly.empty() || (!snap.discordSdkReady && !snap.discordLinked)) {
        sectionTitle(("ONLINE - DISCORD (" + std::to_string(discordOnly.size()) + ")").c_str(), y);
        y += 32.0f;
        if (!snap.discordSdkReady && !snap.discordLinked) {
            uiDrawText("Link Discord or start Discord to see Discord friends",
                       cs.designToScreenX(90.0f), cs.designToScreenY(y), 0.23f,
                       {0.55f, 0.55f, 0.62f, 1.0f});
            y += 36.0f;
        }
        for (const auto& d : discordOnly) {
            if (y >= 930.0f) break;
            std::string label = trimName(d.name) + (d.playingThisGame ? "  - Playing MiMITA" : "  - Online");
            uiDrawText(label.c_str(), cs.designToScreenX(90.0f), cs.designToScreenY(y), 0.26f,
                       d.playingThisGame ? glm::vec4{0.7f, 0.85f, 1.0f, 1.0f} : glm::vec4{0.72f, 0.75f, 0.82f, 1.0f});
            if (d.playingThisGame) {
                std::string askId = "friends_discord_join_" + d.id;
                if (uiButton(win, "ASK TO JOIN", {1630.0f, y - 7.0f, 150.0f, 34.0f},
                             {0.2f, 0.42f, 0.68f, 1.0f}, askId.c_str()).clicked) {
                    socialRequestDiscordFriendJoin(d.id);
                }
            }
            y += 38.0f;
        }
    }

    // Offline summary (compact; full list scroll would be a later polish).
    char offlineLine[64];
    snprintf(offlineLine, sizeof(offlineLine), "MiMITA friends offline: %d", (int)offline.size());
    uiDrawText(offlineLine, cs.designToScreenX(70.0f), cs.designToScreenY(950.0f),
               0.23f, {0.5f, 0.55f, 0.62f, 1.0f});
    if (!snap.asOfUtc.empty()) {
        std::string fresh = "Updated " + snap.asOfUtc;
        uiDrawText(fresh.c_str(), cs.designToScreenX(1350.0f), cs.designToScreenY(990.0f),
                   0.2f, {0.5f, 0.55f, 0.62f, 1.0f});
    }
    return result;
}

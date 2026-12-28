// R-DISCORD-PRESENCE-01 (docs/specs/discord/rich-presence.md).
#pragma once

// Called on the interactive game thread. Multiplayer details remain private
// until the room-sharing policy is available here.
void tickDiscordPresence(bool playing, bool multiplayer);
void shutdownDiscordPresence();
bool discordSendJoinRequest(const std::string& discordUserId);

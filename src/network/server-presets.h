#pragma once
// Rule: R-COMMUNITY-PRESET-01 (data-defined community server preset contract).

#include <cstdint>
#include <string>
#include <vector>

namespace MimitaNet {

struct ServerPreset
{
    std::string id;
    std::string displayName;
    std::string category;
    std::string serverName = "MiMITA Server";
    std::string mapName = "funworldv3";
    std::string gameMode = "sandbox";
    std::string weaponSetPolicy = "auto";
    uint32_t maxPlayers = 999;
    bool startupNpcsEnabled = true;
    uint32_t startupNpcCount = 3;
    bool autoMapRotation = true;
    uint32_t mapRotationMinutes = 15;
    bool discordNotification = true;
    bool joinHost = true;
};

bool loadServerPreset(const std::string& id, ServerPreset& out, std::string& error);
bool loadServerPresets(std::vector<ServerPreset>& out, std::string& error);

} // namespace MimitaNet

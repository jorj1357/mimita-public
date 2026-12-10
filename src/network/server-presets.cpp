#include "network/server-presets.h"
// Rule: R-COMMUNITY-PRESET-01 (preset catalog validation and resolution).

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <unordered_set>
#include <nlohmann/json.hpp>

#include "utils/path_utils.h"

namespace MimitaNet {
namespace {

constexpr const char* SERVER_PRESETS_PATH = "config/server-presets.json";

bool readBool(const nlohmann::json& object, const char* key, bool fallback)
{
    if (!object.contains(key))
        return fallback;
    if (!object[key].is_boolean())
        throw std::runtime_error(std::string("'") + key + "' must be boolean");
    return object[key].get<bool>();
}

uint32_t readUInt(const nlohmann::json& object, const char* key, uint32_t fallback,
                 uint32_t minimum, uint32_t maximum)
{
    if (!object.contains(key))
        return fallback;
    if (!object[key].is_number_unsigned() && !object[key].is_number_integer())
        throw std::runtime_error(std::string("'") + key + "' must be an integer");
    const int64_t value = object[key].get<int64_t>();
    if (value < static_cast<int64_t>(minimum) || value > static_cast<int64_t>(maximum))
        throw std::runtime_error(std::string("'") + key + "' is out of range");
    return static_cast<uint32_t>(value);
}

std::string readString(const nlohmann::json& object, const char* key,
                       const std::string& fallback)
{
    if (!object.contains(key))
        return fallback;
    if (!object[key].is_string())
        throw std::runtime_error(std::string("'") + key + "' must be a string");
    const std::string value = object[key].get<std::string>();
    if (value.empty())
        throw std::runtime_error(std::string("'") + key + "' cannot be empty");
    return value;
}

void parsePreset(const std::string& id, const nlohmann::json& object,
                 ServerPreset& out)
{
    if (!object.is_object())
        throw std::runtime_error("preset '" + id + "' must be an object");

    ServerPreset next;
    next.id = id;
    next.displayName = readString(object, "display_name", id);
    next.category = readString(object, "category", "Casual");
    if (next.category != "Casual" && next.category != "Competitive" &&
        next.category != "Competitive++")
        throw std::runtime_error("preset '" + id + "' has an unknown category");
    next.serverName = readString(object, "server_name", next.serverName);
    next.mapName = readString(object, "map", next.mapName);
    next.gameMode = readString(object, "mode", next.gameMode);
    next.weaponSetPolicy = readString(object, "weapon_set_policy", "auto");
    if (next.weaponSetPolicy != "auto")
        throw std::runtime_error("preset '" + id + "' has an unsupported weapon_set_policy");
    next.maxPlayers = readUInt(object, "max_players", next.maxPlayers, 1, 999);
    next.startupNpcsEnabled = readBool(object, "startup_npcs", next.startupNpcsEnabled);
    next.startupNpcCount = readUInt(object, "npc_count", next.startupNpcCount, 0, 999);
    next.autoMapRotation = readBool(object, "map_rotation", next.autoMapRotation);
    next.mapRotationMinutes = readUInt(object, "map_rotation_minutes",
                                        next.mapRotationMinutes, 1, 9999);
    next.discordNotification = readBool(object, "discord_notification",
                                        next.discordNotification);
    next.joinHost = readBool(object, "join_host", next.joinHost);
    out = std::move(next);
}

nlohmann::json loadPresetRoot()
{
    std::ifstream file(resolveAssetPath(SERVER_PRESETS_PATH));
    if (!file.is_open())
        throw std::runtime_error("file not found: " + std::string(SERVER_PRESETS_PATH));
    const nlohmann::json root = nlohmann::json::parse(file, nullptr, true, true);
    if (!root.is_object() || !root.contains("presets") || !root["presets"].is_object())
        throw std::runtime_error("expected an object named 'presets'");
    return root;
}

} // namespace

bool loadServerPreset(const std::string& id, ServerPreset& out, std::string& error)
{
    error.clear();
    try
    {
        const nlohmann::json root = loadPresetRoot();
        if (!root["presets"].contains(id))
            throw std::runtime_error("unknown preset '" + id + "'");

        parsePreset(id, root["presets"][id], out);
        return true;
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return false;
    }
}

bool loadServerPresets(std::vector<ServerPreset>& out, std::string& error)
{
    error.clear();
    try
    {
        const nlohmann::json root = loadPresetRoot();
        std::vector<ServerPreset> loaded;
        std::unordered_set<std::string> displayNames;
        loaded.reserve(root["presets"].size());
        for (auto it = root["presets"].begin(); it != root["presets"].end(); ++it)
        {
            ServerPreset preset;
            parsePreset(it.key(), it.value(), preset);
            if (!displayNames.insert(preset.displayName).second)
                throw std::runtime_error("duplicate preset display_name '" +
                                         preset.displayName + "'");
            loaded.push_back(std::move(preset));
        }
        out = std::move(loaded);
        return true;
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return false;
    }
}

} // namespace MimitaNet

#include "replay/replay.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-chat.h"
#include "combat/weapon-system.h"
#include "world/world.h"
#include "world/world-collision.h"
#include <cstdio>
#include "game/resident-state-module.h"
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>
#include "devtools/terminal.h"
#include "terminal/terminal-state.h"
#include "actor/player-ai.h"
#include "debug/structured-log.h"
#include "input/input-commands.h"
#include "network/net_mode.h"
#include "combat/death-system.h"
#include "debug/debug-log.h"
#include "input/input-poll.h"
#include "config/player-settings.h"
#include "config/size-scaling-config.h"
#include "network/multiplayer-context.h"
#include "physics/movement/movement-step.h"
#include "physics/movement/player-movement-state.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/actor-final-pose.h"
#include "physics/ray-utils.h"
#include "game/spawn-utils.h"
#include "gui/hud/chat-bubble.h"
#include "gui/hud/chat-history.h"
#include "gui/hud/chat-window.h"
#include "replay/replay-scene.h"
#include "avatar/avatar.h"

#include <chrono>
#include <ctime>

namespace
{
std::string chatUtcNow()
{
    const std::time_t now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    std::tm utc{};
    gmtime_s(&utc, &now);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buf;
}

uint64_t chatNowMs()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
}

// TODO(main-cleanup): move to devtools/dev-teleport.cpp
// Shared function: both the console "chat" command and GUI text input call this.
void requestSendChatMessage(const std::string& message)
{
    Player& player = THE_PLAYER;
    if (message.empty())
        return;

    // Trim whitespace
    std::string trimmed = message;
    trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
    trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);

    if (trimmed.empty())
    {
        Terminal::instance().addLog("[server]: u cant send nothing, silly!");
        return;
    }

    // Limit to 256 Unicode code points (byte-safe: truncate at 256 bytes for now,
    // full Unicode-codepoint validation is a future enhancement)
    if (trimmed.size() > 256)
        trimmed.resize(256);

    MimitaNet::MultiplayerContext& mpContext = MP_CONTEXT;
    if (mpContext.active && mpContext.localPlayerId != 0)
    {
        noteChatActivity();
        Debug::log(Debug::Category::Chat,
                   "[CHAT DEBUG SEND] utc=%s text=\"%s\" sender=%s localPlayerId=%u server=%s room=%s session=%s\n",
                   chatUtcNow().c_str(), trimmed.c_str(), player.username.c_str(),
                   mpContext.localPlayerId, mpContext.serverAddress.c_str(),
                   mpContext.roomCode.c_str(), mpContext.sessionId.c_str());
        // Use new v2 chat request packet
        MimitaNet::ChatRequestPacket req{};
        req.header.type = MimitaNet::PACKET_CHAT_REQUEST;
        req.header.tick = mpContext.tick;
        req.header.playerId = mpContext.localPlayerId;
        req.requestId = mpContext.nextActionRequestId++;
        req.clientSimulationTick = mpContext.tick;
        std::strncpy(req.utf8Message, trimmed.c_str(), sizeof(req.utf8Message) - 1);
        MimitaNet::mpSendPacket(mpContext, &req, sizeof(req));
        const uint64_t sentMs = chatNowMs();
        mpContext.pendingChatRequests[req.requestId] = {
            req.requestId, sentMs, sentMs, 1, trimmed};
        Debug::log(Debug::Category::Chat,
                   "[CHAT PACKET SENT] player=%s requestId=%u len=%zu\n",
                   player.username.c_str(), req.requestId, trimmed.size());
        // The server broadcasts the accepted event back to every client,
        // including the sender. That authoritative event is the local echo.
        return;
    }

    // Offline/local chat has no server echo, so append it directly.
    addChatMessage(player.chatState.get(), trimmed, player.username);
    playChatSound((int)trimmed.size());
    noteChatActivity();
    Debug::log(Debug::Category::Chat, "[CHAT LOCAL] player=%s len=%zu\n",
               player.username.c_str(), trimmed.size());
    if (mimita::game::chatHistoryPtr())
    {
        ChatHistoryEntry entry;
        entry.senderType = ChatSenderType::Player;
        entry.senderName = player.username;
        entry.senderVipAppearance = player.vipAppearance();
        entry.senderVipStyleDetail = player.vipStyleDetail();
        entry.text = trimmed;
        gChatHistory.append(entry);
    }

    ReplayEffectEvent chatEvent;
    chatEvent.type = "chat";
    chatEvent.sourceActorId = player.username;
    chatEvent.assetId = trimmed;
    chatEvent.lifetime = computeChatDuration((int)trimmed.size());
    captureReplayEffect(chatEvent);
}

// Preferences for chat features
namespace {
    bool gChatWindowEnabled = true;
}

static bool parseTeleportPosition(
    const std::vector<std::string>& args,
    glm::vec3& position)
{
    if (args.size() == 1)
        return std::sscanf(
            args[0].c_str(), "%f,%f,%f",
            &position.x, &position.y, &position.z) == 3;
    if (args.size() == 3)
    {
        try
        {
            position = {
                std::stof(args[0]), std::stof(args[1]), std::stof(args[2])};
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
    return false;
}

void registerPlayerCommands()
{
    Terminal::instance().registerCommand({
        "fly", "Enable server-authoritative free flight", "fly <speed multiplier>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 1)
            {
                Terminal::instance().addLog("[FLY] usage: fly <speed multiplier> (example: fly 1)");
                return;
            }
            try
            {
                const float multiplier = std::stof(args[0]);
                if (!std::isfinite(multiplier) || multiplier <= 0.0f)
                    throw std::invalid_argument("non-positive");
                auto& mp = MP_CONTEXT;
                if (!mp.active)
                {
                    Terminal::instance().addLog("[FLY] not connected to a server");
                    return;
                }
                mp.flyEnabled = true;
                mp.flySpeedMultiplier = std::clamp(
                    multiplier, 0.01f, movementMaxDeveloperFlightMultiplier());
                MimitaNet::mpSendServerCommand(
                    mp, "fly " + std::to_string(mp.flySpeedMultiplier));
                Terminal::instance().addLog(
                    "[FLY] ON speed=" + std::to_string(mp.flySpeedMultiplier) +
                    " (WASD, E up, Q down, Shift faster)");
            }
            catch (...)
            {
                Terminal::instance().addLog("[FLY] speed must be a positive number");
            }
        }
    });

    Terminal::instance().registerCommand({
        "unfly", "Stop server-authoritative free flight", "unfly",
        [](const std::vector<std::string>&) {
            auto& mp = MP_CONTEXT;
            mp.flyEnabled = false;
            mp.flySpeedMultiplier = 1.0f;
            if (mp.active)
                MimitaNet::mpSendServerCommand(mp, "unfly");
            Terminal::instance().addLog("[FLY] OFF");
        }
    });

    auto registerActionCommand = [](const char* name, const char* description) {
        Terminal::instance().registerCommand({
            name, description, name,
            [name](const std::vector<std::string>&) {
                InputCommandSystem::instance().pulseAction(name);
                Terminal::instance().addLog(std::string("[GAMEPLAY] ") + name);
            }
        });
    };
    registerActionCommand("walkforward", "Move forward for one simulation tick");
    Terminal::instance().registerCommand({
        "walkforward_ticks",
        "Move forward once per fixed simulation tick for a bounded scenario",
        "walkforward_ticks [ticks]",
        [](const std::vector<std::string>& args) {
            uint32_t ticks = 60;
            if (args.size() > 1) {
                Terminal::instance().addLog(
                    "[ERROR] Usage: walkforward_ticks [ticks]");
                return;
            }
            if (!args.empty()) {
                try {
                    size_t consumed = 0;
                    unsigned long parsed = std::stoul(args[0], &consumed);
                    if (consumed != args[0].size()) throw std::invalid_argument("suffix");
                    ticks = static_cast<uint32_t>(std::clamp(parsed, 1UL, 600UL));
                } catch (...) {
                    Terminal::instance().addLog(
                        "[ERROR] walkforward_ticks requires 1-600 ticks");
                    return;
                }
            }
            InputCommandSystem::instance().scheduleActionTicks("walkforward", ticks);
            Terminal::instance().addLog(
                "[SCENARIO] walkforward scheduled ticks=" + std::to_string(ticks));
        }
    });
    registerActionCommand("walkback", "Move backward for one simulation tick");
    registerActionCommand("walkleft", "Move left for one simulation tick");
    registerActionCommand("walkright", "Move right for one simulation tick");
    registerActionCommand("jump", "Execute a jump action");
    registerActionCommand("dash", "Execute a dash action");

    Terminal::instance().registerCommand({
        "teleport", "Teleport the local player", "teleport x,y,z",
        [](const std::vector<std::string>& args) {
            Player& player = THE_PLAYER;
            glm::vec3 destination(0.0f);
            if (!parseTeleportPosition(args, destination) ||
                !std::isfinite(destination.x) ||
                !std::isfinite(destination.y) ||
                !std::isfinite(destination.z))
            {
                Terminal::instance().addLog("[ERROR] Usage: teleport x,y,z");
                return;
            }

            player.pos = destination;
            player.vel = glm::vec3(0.0f);
            player.externalImpulse = glm::vec3(0.0f);
            player.inputWishMove = glm::vec2(0.0f);
            player.ground.onGround = false;
            player.movementState().ladder.attached = false;
            player.movementState().ladder.detachReason = 0;
            player.movementState().ladder.climbVelocityZ = 0.0f;
            player.jump.jumpHeldPrev = false;
            player.dash.moveHeldPrev = false;
            player.dash.dashHeldPrev = false;
            player.freeze.freezeHeldPrev = false;
            player.syncLegacyStateToLayers();
            player.updateModelWorldTransforms();

            MimitaNet::MultiplayerContext& mpContext = MP_CONTEXT;
            if (mpContext.active)
                MimitaNet::mpRequestTeleport(mpContext, destination);

            char line[128];
            snprintf(line, sizeof(line),
                     "[GAMEPLAY] teleported to %.2f,%.2f,%.2f",
                     destination.x, destination.y, destination.z);
            Terminal::instance().addLog(line);
        }
    });

    Terminal::instance().registerCommand({
        "explode", "Instantly kill the local player", "explode",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            if (player.dead)
            {
                Terminal::instance().addLog("[GAMEPLAY] already dead");
                return;
            }

            DeathSystem::instance().kill(
                player,
                player.username,
                "player",
                "explode",
                glm::vec3(0.0f, 0.0f, 1.0f),
                24.0f);
            MimitaNet::MultiplayerContext& mpContext = MP_CONTEXT;
            if (mpContext.active)
                MimitaNet::mpRequestExplode(mpContext);
            Terminal::instance().addLog("[GAMEPLAY] explode");
        }
    });

    Terminal::instance().registerCommand({
        "collision_probe", "Probe static collision at a world point",
        "collision_probe x,y,z",
        [](const std::vector<std::string>& args) {
            glm::vec3 point(0.0f);
            if (!parseTeleportPosition(args, point) ||
                !std::isfinite(point.x) || !std::isfinite(point.y) ||
                !std::isfinite(point.z)) {
                Terminal::instance().addLog(
                    "[ERROR] Usage: collision_probe x,y,z");
                return;
            }
            const World& world = THE_WORLD;
            const bool inside = worldPointInsideSolid(world, point);
            float downDistance = 5.0f;
            const bool hasGround = rayTraverseGridCells(
                world, point, glm::vec3(0.0f, 0.0f, -1.0f), 5.0f,
                downDistance, nullptr);
            const float ground = hasGround ? point.z - downDistance : -1e6f;
            const glm::vec3 dirs[6] = {
                {1, 0, 0}, {-1, 0, 0}, {0, 1, 0},
                {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            nlohmann::json hits = nlohmann::json::array();
            for (const glm::vec3& dir : dirs) {
                float hitDistance = 5.0f;
                const bool hit = rayTraverseGridCells(
                    world, point, dir, 5.0f, hitDistance, nullptr);
                hits.push_back({{"dir", {dir.x, dir.y, dir.z}},
                                {"hit", hit}, {"distance", hitDistance}});
            }
            const int groundTriangle = selectWorldTriangle(
                world, point, glm::vec3(0.0f, 0.0f, -1.0f));
            const uint32_t groundSolidId =
                groundTriangle >= 0 &&
                (size_t)groundTriangle < world.collision().collisionMesh.solidIds.size()
                    ? world.collision().collisionMesh.solidIds[(size_t)groundTriangle] : 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.probe", "manual",
                "static collision probe at a world point",
                (uint32_t)THE_PLAYER.movementSimulationTick,
                {{"point", {point.x, point.y, point.z}},
                 {"inside_solid", inside},
                 {"inside_closed_solid", actorRootInsideClosedSolid(world, point)},
                 {"ground_triangle", groundTriangle},
                 {"ground_solid_id", groundSolidId},
                 {"ground_z", ground},
                 {"triangle_count", world.collision().collisionMesh.triangles.size()},
                 {"rays", hits}},
                __FILE__, __LINE__, __FUNCTION__);
            char line[256];
            snprintf(line, sizeof(line),
                     "[COLLISION] inside=%d ground_z=%.2f triangles=%zu",
                     inside ? 1 : 0, ground,
                     world.collision().collisionMesh.triangles.size());
            Terminal::instance().addLog(line);
        },
        "2026-11-01",
        CommandCategory::Debug
    });

    Terminal::instance().registerCommand({
        "freeze", "Toggle freeze", "freeze",
        [](const std::vector<std::string>&) {
            gTerminalInputOverride.freezeHeld = !gTerminalInputOverride.freezeHeld;
            Terminal::instance().addLog(
                gTerminalInputOverride.freezeHeld ? "[GAMEPLAY] freeze ON" : "[GAMEPLAY] freeze OFF");
        }
    });

    Terminal::instance().registerCommand({
        "player_control", "Let AI drive or return control to the human player",
        "player_control ai|human|ai melee <weapon>",
        [](const std::vector<std::string>& args) {
            bool ai = false;
            std::string meleeWeapon;
            if (args.size() == 1 && args[0] == "human") {
                ai = false;
            } else if (args.size() == 1 && args[0] == "ai") {
                ai = true;
            } else if (args.size() == 3 && args[0] == "ai" &&
                       args[1] == "melee") {
                ai = true;
                meleeWeapon = args[2];
                if (meleeWeapon != "mace" && meleeWeapon != "chainsaw" &&
                    meleeWeapon != "swordsword") {
                    Terminal::instance().addLog(
                        "[ERROR] melee weapon must be mace, chainsaw, or swordsword");
                    return;
                }
            } else {
                Terminal::instance().addLog(
                    "[ERROR] Usage: player_control ai|human|ai melee <weapon>");
                return;
            }
            PlayerAiController::setMeleeWeapon(meleeWeapon);
            PlayerAiController::setActive(ai);
            if (!ai) {
                clearHeldGameplayInputs();
                Player& player = THE_PLAYER;
                player.inputWishMove = glm::vec2(0.0f);
                player.jump.jumpHeldPrev = false;
                player.dash.moveHeldPrev = false;
                player.dash.dashHeldPrev = false;
                player.freeze.freezeHeldPrev = false;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "player.control.mode", ai ? "ai" : "human",
                ai ? "AI now drives the existing local player through normal input"
                   : "human input restored and held intent cleared",
                (uint32_t)THE_PLAYER.movementSimulationTick,
                {{"mode", ai ? "ai" : "human"},
                 {"melee_weapon", meleeWeapon},
                 {"player_id", MP_CONTEXT.localPlayerId},
                 {"position", {THE_PLAYER.pos.x, THE_PLAYER.pos.y,
                                THE_PLAYER.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
            Terminal::instance().addLog(ai
                ? (meleeWeapon.empty() ? "[PLAYER] AI control ON"
                                       : "[PLAYER] AI melee control ON weapon=" + meleeWeapon)
                : "[PLAYER] human control ON");
        },
        "2026-11-01",
        CommandCategory::Player
    });

    Terminal::instance().registerCommand({
        "ground_return", "Execute a ground return", "ground_return",
        [](const std::vector<std::string>&) {
            gTerminalInputOverride.groundReturnPressed = true;
            Terminal::instance().addLog("[GAMEPLAY] ground_return");
        }
    });

    Terminal::instance().registerCommand({
        "chat", "Send a chat message visible above your character", "chat <message>",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                Terminal::instance().addLog("[CHAT] usage: chat <message>");
                return;
            }
            std::string message;
            for (size_t i = 0; i < args.size(); ++i)
            {
                if (i > 0) message += " ";
                message += args[i];
            }
            requestSendChatMessage(message);
        }
    });

    Terminal::instance().registerCommand({
        "chatwindow", "Show or hide the chat window (0=hide, 1=show)", "chatwindow <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(gChatWindowEnabled ? "[CHAT] chatwindow 1" : "[CHAT] chatwindow 0");
                return;
            }
            gChatWindowEnabled = args[0] != "0";
            Terminal::instance().addLog(gChatWindowEnabled ? "[CHAT] chat window enabled" : "[CHAT] chat window disabled");
        }
    });

    Terminal::instance().registerCommand({
        "listusers", "List all connected users with temporary numeric indices", "listusers",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            int idx = 1;
            Terminal::instance().addLog("[CHAT] Connected users:");
            Terminal::instance().addLog(std::to_string(idx++) + ". " + player.username + " (you)");
            MimitaNet::MultiplayerContext& mpContext = MP_CONTEXT;
            for (auto& kv : mpContext.remotePlayers)
            {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "%d. %s", idx++, kv.second.username.c_str());
                Terminal::instance().addLog(buf);
            }
        }
    });

    Terminal::instance().registerCommand({
        "chatmute", "Mute or unmute a player by username or list index", "chatmute <username|index>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[CHAT] usage: chatmute <username or listusers index>");
                return;
            }
            // TODO: Implement local mute map and rendering
            Terminal::instance().addLog("[CHAT] chatmute not yet fully implemented");
        }
    });

    Terminal::instance().registerCommand({
        "reportuser", "Report a player to the moderation team (interactive)",
        "reportuser",
        [](const std::vector<std::string>&) {
            // TODO: Implement interactive report flow
            Terminal::instance().addLog("[CHAT] reportuser not yet fully implemented");
        }
    });

    Terminal::instance().registerCommand({
        "servermessage", "Send a server-wide message (host/operator only)", "servermessage <message>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[CHAT] usage: servermessage <message>");
                return;
            }
            // TODO: Implement permission check and server message broadcast
            Terminal::instance().addLog("[CHAT] servermessage not yet fully implemented");
        }
    });

    Terminal::instance().registerCommand({
        "setoutfit", "Set and save the player outfit PNG", "setoutfit <path>",
        [](const std::vector<std::string>& args) {
            Player& player = THE_PLAYER;
            if (args.empty()) {
                Terminal::instance().addLog("[ERROR] Usage: setoutfit <path>");
                return;
            }
            if (AvatarSystem::applySingleTexture(player, args[0])) {
                GetPlayerSettings().outfitPath = args[0];
                SavePlayerSettings();
            }
        }
    });
    Terminal::instance().registerCommand({
        "reloadoutfit", "Reload the current outfit PNG from disk", "reloadoutfit",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            AvatarSystem::applySingleTexture(player, GetPlayerSettings().outfitPath, true);
        }
    });
    Terminal::instance().registerCommand({
        "outfitdebug", "Print outfit atlas region mapping", "outfitdebug",
        [](const std::vector<std::string>&) {  }
    });
    Terminal::instance().registerCommand({
        "killfeed", "Show recent kills", "killfeed",
        [](const std::vector<std::string>&) {
            WeaponSystem& weapons = THE_WEAPONS;
            if (weapons.killfeed().empty()) {
                Terminal::instance().addLog("[KILLFEED] no kills");
                return;
            }
            for (const std::string& line : weapons.killfeed())
                Terminal::instance().addLog("[KILLFEED] " + line);
        }
    });

    Terminal::instance().registerCommand({
        "sizeme", "Set player size scale", "sizeme <value>",
        [](const std::vector<std::string>& args) {
            if (!mimita::game::playerPtr()) { Terminal::instance().addLog("[ERROR] No player"); return; }
            if (args.empty()) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "[SIZE] current=%.4f", mimita::game::playerPtr()->sizeScale);
                Terminal::instance().addLog(buf);
                return;
            }
            float val = std::stof(args[0]);
            if (val < 0.001f) val = 0.001f;
            mimita::game::playerPtr()->sizeScale = val;
            const auto& sc = SizeScalingConfig::instance().data();
            int effectiveHp = (int)(100.0f * sc.scale(1.0f, sc.healthExponent, val));
            mimita::game::playerPtr()->maxHp = effectiveHp;
            mimita::game::playerPtr()->currentHp = effectiveHp;
            char buf[256];
            std::snprintf(buf, sizeof(buf), "[SIZE] set to %.4f (maxHp=%d)", val, effectiveHp);
            Terminal::instance().addLog(buf);
        }
    });
    Terminal::instance().registerCommand({
        "size_reset", "Reset player size to 1.0", "size_reset",
        [](const std::vector<std::string>&) {
            if (!mimita::game::playerPtr()) { Terminal::instance().addLog("[ERROR] No player"); return; }
            mimita::game::playerPtr()->sizeScale = 1.0f;
            mimita::game::playerPtr()->maxHp = 100;
            mimita::game::playerPtr()->currentHp = 100;
            Terminal::instance().addLog("[SIZE] Reset to 1.0 (maxHp=100)");
        }
    });
    Terminal::instance().registerCommand({
        "size_debug", "Show effective scaling values", "size_debug [1|0]",
        [](const std::vector<std::string>& args) {
            if (!mimita::game::playerPtr()) { Terminal::instance().addLog("[ERROR] No player"); return; }
            float s = std::max(mimita::game::playerPtr()->sizeScale, 0.001f);
            const auto& sc = SizeScalingConfig::instance().data();
            char buf[512];
            std::snprintf(buf, sizeof(buf),
                "[SIZE] scale=%.4f\n"
                "  effectiveHealth=%d\n"
                "  effectiveSpeed=%.2f (exp=%.2f)\n"
                "  effectiveJump=%.2f (exp=%.2f)\n"
                "  effectiveDash=%.2f (exp=%.2f)\n"
                "  effectiveDamage=%.2f (exp=%.2f)\n"
                "  effectiveSoundVol=%.2f (exp=%.2f)\n"
                "  effectiveSoundPitch=%.2f (exp=%.2f)",
                s,
                (int)(100.0f * sc.scale(1.0f, sc.healthExponent, s)),
                sc.scale(1.0f, sc.movementSpeedExponent, s), sc.movementSpeedExponent,
                sc.scale(1.0f, sc.jumpHeightExponent, s), sc.jumpHeightExponent,
                sc.scale(1.0f, sc.dashImpulseExponent, s), sc.dashImpulseExponent,
                sc.scale(1.0f, sc.damageExponent, s), sc.damageExponent,
                sc.scale(1.0f, sc.soundVolumeExponent, s), sc.soundVolumeExponent,
                sc.scale(1.0f, sc.soundPitchExponent, s), sc.soundPitchExponent);
            Terminal::instance().addLog(buf);
        }
    });
    Terminal::instance().registerCommand({
        "pos", "Print local player position", "pos",
        [](const std::vector<std::string>&) {
            if (!mimita::game::playerPtr()) {
                Terminal::instance().addLog("No local player.");
                return;
            }
            Player& player = *mimita::game::playerPtr();

            char buf[256];
            snprintf(buf, sizeof(buf), "Player Position: (%.3f, %.3f, %.3f)",
                     player.pos.x, player.pos.y, player.pos.z);
            Terminal::instance().addLog(buf);

            snprintf(buf, sizeof(buf), "Velocity: (%.3f, %.3f, %.3f)",
                     player.vel.x, player.vel.y, player.vel.z);
            Terminal::instance().addLog(buf);

            Terminal::instance().addLog(
                player.ground.onGround ? "Grounded: true" : "Grounded: false");

            if (!ACTIVE_MAP_PATH.empty())
                Terminal::instance().addLog("Current Map: " + ACTIVE_MAP_PATH);

            snprintf(buf, sizeof(buf), "Facing: (%.3f, %.3f, %.3f)",
                     player.aimDirection.x, player.aimDirection.y, player.aimDirection.z);
            Terminal::instance().addLog(buf);
        }
    });
}



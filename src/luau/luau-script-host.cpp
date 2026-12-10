// 2026-12-10
/* purpose
 * Implement the Luau world-script runtime: per-project sandbox VMs, a reviewed
 * capability dispatcher, fixed-tick server execution, client presentation
 * execution, project loading, and bounded live reload.
 * Does NOT own physics, damage, NPC, interaction, audio, or networking; every
 * capability calls the existing owner. Does NOT expose OS, filesystem, network,
 * process, or C++ reflection to a script.
 */

#include "luau/luau-script-host.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "Luau/Compiler.h"
#include "lua.h"
#include "lualib.h"

#include "audio/audio.h"
#include "config/material-config.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "game/resident-state-module.h"
#include "impact/impact-system.h"
#include "mapeditor/map-editor-projects.h"
#include "network/multiplayer-context.h"
#include "network/server.h"
#include "notifications/notifications.h"
#include "npc/npc.h"
#include "physics/constraints/constraint-system.h"
#include "physics/physical-entity.h"
#include "physics/ray-utils.h"
#include "world/world.h"
#include "worldproject/world-project-sha256.h"
#include "worldproject/world-project-store.h"

namespace fs = std::filesystem;
using json = nlohmann::json;
using MimitaWorldProject::WorldProjectStore;

namespace {

constexpr double kSecondsToTicks = 60.0;
constexpr std::size_t kScriptMemoryCap = 16u * 1024u * 1024u;
constexpr std::uint64_t kScriptSafepointCap = 250000u;
constexpr double kScriptPhaseBudgetMs = 4.0;
constexpr std::uint64_t kPollIntervalMs = 100u;

std::uint64_t steadyNowMs()
{
    using namespace std::chrono;
    return static_cast<std::uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

std::string extractLine(const std::string& message)
{
    for (std::size_t i = 0; i + 1 < message.size(); ++i)
    {
        if (message[i] != ':' || message[i + 1] < '0' || message[i + 1] > '9')
            continue;
        std::size_t j = i + 1;
        while (j < message.size() && message[j] >= '0' && message[j] <= '9')
            ++j;
        if (j < message.size() && message[j] == ':')
            return message.substr(i + 1, j - i - 1);
    }
    return {};
}

std::string bindDirective(const std::string& source)
{
    const std::string marker = "-- @bind ";
    const std::size_t start = source.find(marker);
    if (start == std::string::npos)
        return "world";
    const std::size_t end = source.find('\n', start);
    std::string value = source.substr(start + marker.size(),
        end == std::string::npos ? std::string::npos
                                 : end - start - marker.size());
    while (!value.empty() && (value.back() == '\r' || value.back() == ' '))
        value.pop_back();
    return value.empty() ? "world" : value;
}

struct Script;

struct HeldPart
{
    std::uint32_t partId = 0;
    std::uint32_t constraintId = 0;
    float distance = 2.0f;
    float strength = 0.0f;
    float damping = 0.0f;
    float maxForce = 0.0f;
    std::uint64_t lastHoldEventTick = 0;
};

struct ScriptRuntime
{
    std::string role = "server";
    std::string projectId;
    std::string signature;
    std::vector<std::unique_ptr<Script>> scripts;
    bool hasLoaded = false;
    bool resetRequested = false;
    bool forceReload = false;
    std::uint64_t nextPollMs = 0;
    std::uint64_t pollIntervalMs = kPollIntervalMs;
    std::uint64_t changeDetectedMs = 0;
    std::string lastRejectedHash;
    std::uint64_t lastBudgetEventTick = 0;
    std::uint64_t clock = 0;
    double clientSeconds = 0.0;
    const LuauScriptHost::ServerTickContext* tick = nullptr;
    LuauScriptHost::ServerTickContext lastTick;
    std::string projectOverride;
    std::unordered_map<std::uint32_t, bool> lastInteract;
    std::unordered_map<std::uint32_t, HeldPart> heldParts;
    std::unordered_map<std::uint32_t, float> scrollDelta;
};

struct Script
{
    std::string id;
    std::string path;
    std::string kind;
    std::string context;
    std::string apiVersion;
    std::string hash;
    std::string source;
    std::string bind = "world";
    std::vector<std::string> capabilities;

    lua_State* state = nullptr;
    lua_State* thread = nullptr;
    int threadRef = LUA_NOREF;
    std::vector<int> tickFns;
    std::vector<int> interactFns;
    std::vector<int> attackFns;
    std::uint32_t eventSerial = 0;

    bool started = false;
    bool finished = false;
    bool failed = false;
    int pendingWaitTicks = 1;
    std::uint64_t wakeTick = 0;
    std::uint64_t activatedMs = 0;
    bool pendingFirstEffect = false;

    std::size_t memoryUsed = 0;
    std::size_t memoryMax = kScriptMemoryCap;
    std::uint64_t safepoints = 0;
    std::uint64_t safepointMax = kScriptSafepointCap;
};

thread_local ScriptRuntime* t_runtime = nullptr;
thread_local Script* t_script = nullptr;

ScriptRuntime gServerRuntime;
ScriptRuntime gClientRuntime;

void* boundedAllocator(void* userdata, void* pointer, std::size_t oldSize,
                       std::size_t newSize)
{
    auto* script = static_cast<Script*>(userdata);
    if (!script)
    {
        if (newSize == 0) { std::free(pointer); return nullptr; }
        return std::realloc(pointer, newSize);
    }
    if (newSize == 0)
    {
        std::free(pointer);
        script->memoryUsed -= std::min(script->memoryUsed, oldSize);
        return nullptr;
    }
    const std::size_t retained = script->memoryUsed
        - std::min(script->memoryUsed, pointer ? oldSize : 0);
    if (newSize > script->memoryMax - std::min(script->memoryMax, retained))
        return nullptr;
    void* replacement = std::realloc(pointer, newSize);
    if (replacement)
        script->memoryUsed = retained + newSize;
    return replacement;
}

void interruptThunk(lua_State* state, int)
{
    auto* script = static_cast<Script*>(lua_callbacks(state)->userdata);
    if (!script)
        return;
    if (++script->safepoints > script->safepointMax)
        luaL_error(state, "script exceeded its execution budget");
}

std::string stackMessage(lua_State* state)
{
    std::size_t length = 0;
    const char* text = lua_tolstring(state, -1, &length);
    return text ? std::string(text, length) : std::string("Luau runtime error");
}

void emitEvent(const char* name, const char* reason, const std::string& message,
               const json& extra = json::object(),
               StructuredLevel level = StructuredLevel::Important)
{
    json fields = extra.is_object() ? extra : json::object();
    if (!message.empty())
        fields["message"] = message;
    const std::string world = t_runtime ? t_runtime->projectId : std::string();
    const std::uint64_t tick = t_runtime ? t_runtime->clock : 0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, level, name, world, reason,
        static_cast<std::uint32_t>(tick), fields, __FILE__, __LINE__, __func__);
}

json scriptFields(const Script& script)
{
    return json{{"world_id", t_runtime ? t_runtime->projectId : std::string()},
                {"script_id", script.id},
                {"context", script.context},
                {"kind", script.kind},
                {"path", script.path},
                {"bind", script.bind},
                {"source_hash", script.hash},
                {"api_version", script.apiVersion}};
}

void emitScript(const Script& script, const char* name, const char* reason,
                const std::string& message = {},
                StructuredLevel level = StructuredLevel::Important)
{
    emitEvent(name, reason, message, scriptFields(script), level);
}

void emitEffect(Script& script, const char* name, json fields)
{
    fields["world_id"] = t_runtime ? t_runtime->projectId : std::string();
    fields["script_id"] = script.id;
    fields["source_hash"] = script.hash;
    fields["path"] = script.path;
    if (script.pendingFirstEffect)
    {
        fields["since_reload_ms"] = steadyNowMs() - script.activatedMs;
        script.pendingFirstEffect = false;
    }
    emitEvent(name, "effect", {}, fields);
}

bool requireCapability(Script& script, const char* capability)
{
    if (script.capabilities.empty())
        return true;
    for (const std::string& declared : script.capabilities)
        if (declared == "*" || declared == capability)
            return true;
    emitScript(script, "luau.api.denied", "capability-not-declared", capability);
    return false;
}

bool requireServer(Script& script, const char* capability)
{
    if (t_runtime && t_runtime->role == "server" && t_runtime->tick)
        return true;
    emitScript(script, "luau.authority.attempt", "server-only-api", capability);
    return false;
}

bool requireClient(Script& script, const char* capability)
{
    if (t_runtime && t_runtime->role == "client")
        return true;
    emitScript(script, "luau.authority.attempt", "client-only-api", capability);
    return false;
}

// ── table helpers ──────────────────────────────────────────────────────

double fieldNumber(lua_State* L, int index, const char* name, double fallback)
{
    if (!lua_istable(L, index))
        return fallback;
    lua_getfield(L, index, name);
    const double value = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : fallback;
    lua_pop(L, 1);
    return value;
}

bool fieldBool(lua_State* L, int index, const char* name, bool fallback)
{
    if (!lua_istable(L, index))
        return fallback;
    lua_getfield(L, index, name);
    const bool value = lua_isboolean(L, -1) ? lua_toboolean(L, -1) != 0 : fallback;
    lua_pop(L, 1);
    return value;
}

std::string fieldString(lua_State* L, int index, const char* name,
                        const std::string& fallback)
{
    if (!lua_istable(L, index))
        return fallback;
    lua_getfield(L, index, name);
    std::string value = lua_isstring(L, -1) ? lua_tostring(L, -1) : fallback;
    lua_pop(L, 1);
    return value;
}

glm::vec3 fieldVec3(lua_State* L, int index, const char* x, const char* y,
                    const char* z, glm::vec3 fallback)
{
    return glm::vec3(
        static_cast<float>(fieldNumber(L, index, x, fallback.x)),
        static_cast<float>(fieldNumber(L, index, y, fallback.y)),
        static_cast<float>(fieldNumber(L, index, z, fallback.z)));
}

using Players = std::unordered_map<std::uint32_t, MimitaNet::ServerPlayer>;
using Npcs = std::unordered_map<std::uint32_t, MimitaNet::ServerNpc>;

Players* activePlayers()
{
    return (t_runtime && t_runtime->tick && t_runtime->tick->players)
        ? static_cast<Players*>(t_runtime->tick->players) : nullptr;
}

Npcs* activeNpcs()
{
    return (t_runtime && t_runtime->tick && t_runtime->tick->npcs)
        ? static_cast<Npcs*>(t_runtime->tick->npcs) : nullptr;
}

SOCKET activeSocket()
{
    return (t_runtime && t_runtime->tick)
        ? static_cast<SOCKET>(t_runtime->tick->socket) : INVALID_SOCKET;
}

std::uint64_t& activePacketsOut()
{
    static std::uint64_t sink = 0;
    return (t_runtime && t_runtime->tick && t_runtime->tick->packetsOut)
        ? *t_runtime->tick->packetsOut : sink;
}

std::uint32_t activeTick()
{
    return (t_runtime && t_runtime->tick) ? t_runtime->tick->tick : 0;
}

glm::vec3 playerForward(const MimitaNet::ServerPlayer& player)
{
    glm::vec3 forward = player.input.camForward;
    if (glm::dot(forward, forward) < 1e-6f)
        forward = glm::vec3(std::cos(player.yaw), std::sin(player.yaw), 0.0f);
    if (glm::dot(forward, forward) < 1e-6f)
        forward = glm::vec3(1.0f, 0.0f, 0.0f);
    return glm::normalize(forward);
}

glm::vec3 playerEye(const MimitaNet::ServerPlayer& player)
{
    return player.pos + glm::vec3(0.0f, 0.0f, 1.5f);
}

// ── API implementations ────────────────────────────────────────────────

int api_log_info(lua_State* L)
{
    Script* script = t_script;
    if (!script)
        return 0;
    const char* text = luaL_checkstring(L, 1);
    emitScript(*script, "luau.script.print", "print", text,
               StructuredLevel::Verbose);
    return 0;
}

int api_wait(lua_State* L)
{
    Script* script = t_script;
    if (!script)
    {
        luaL_error(L, "wait() outside a script");
        return 0;
    }
    const double seconds = luaL_optnumber(L, 1, 0.0);
    const int ticks = static_cast<int>(
        std::ceil(std::max(0.0, seconds) * kSecondsToTicks));
    script->pendingWaitTicks = std::max(1, ticks);
    return lua_yield(L, 0);
}

int api_world_get_time(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "world.get_time"))
        return 0;
    const double seconds = t_runtime
        ? static_cast<double>(t_runtime->clock) / kSecondsToTicks : 0.0;
    lua_pushnumber(L, seconds);
    return 1;
}

int api_world_find_actors(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "world.find_actors") ||
        !requireCapability(*script, "world.find_actors"))
        return 0;
    const std::string kind = fieldString(L, 1, "kind", "actor");
    const std::string name = fieldString(L, 1, "name", "");
    lua_newtable(L);
    int index = 1;
    auto matches = [&name](const std::string& value) {
        return name.empty() || value.find(name) != std::string::npos;
    };
    if (Npcs* npcs = activeNpcs(); npcs && (kind == "npc" || kind == "actor"))
    {
        for (const auto& entry : *npcs)
        {
            if (!matches(entry.second.name) && !matches(entry.second.avatarName))
                continue;
            lua_pushinteger(L, static_cast<lua_Integer>(entry.first));
            lua_rawseti(L, -2, index++);
        }
    }
    if (Players* players = activePlayers(); players && (kind == "player" || kind == "actor"))
    {
        for (const auto& entry : *players)
        {
            if (!matches(entry.second.name))
                continue;
            lua_pushinteger(L, static_cast<lua_Integer>(entry.first));
            lua_rawseti(L, -2, index++);
        }
    }
    return 1;
}

int api_world_get_aim_point(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "world.get_aim_point") ||
        !requireCapability(*script, "world.get_aim_point"))
        return 0;
    Players* players = activePlayers();
    if (!players)
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const auto player = players->find(id);
    if (player == players->end())
        return 0;
    World* world = (t_runtime && t_runtime->tick && t_runtime->tick->npcWorld)
        ? static_cast<World*>(t_runtime->tick->npcWorld) : nullptr;
    if (!world)
        return 0;
    const glm::vec3 origin = player->second.pos + glm::vec3(0.0f, 0.0f, 1.5f);
    const glm::vec3 forward = playerForward(player->second);
    float distance = 150.0f;
    if (!rayTraverseGridCells(*world, origin, forward, 150.0f, distance, nullptr))
        return 0;
    const glm::vec3 point = origin + forward * distance;
    lua_newtable(L);
    lua_pushnumber(L, point.x); lua_setfield(L, -2, "x");
    lua_pushnumber(L, point.y); lua_setfield(L, -2, "y");
    lua_pushnumber(L, point.z); lua_setfield(L, -2, "z");
    return 1;
}

int api_world_raycast(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "world.raycast") ||
        !requireCapability(*script, "world.raycast"))
        return 0;
    Players* players = activePlayers();
    if (!players)
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const auto player = players->find(id);
    if (player == players->end())
        return 0;
    float maxDistance = static_cast<float>(luaL_optnumber(L, 2, 10.0));
    maxDistance = std::clamp(maxDistance, 0.01f, 999999.0f);

    const glm::vec3 origin = playerEye(player->second);
    const glm::vec3 direction = playerForward(player->second);

    bool hit = false;
    float bestDistance = maxDistance;
    glm::vec3 bestPoint(0.0f);
    glm::vec3 bestNormal(0.0f, 0.0f, 1.0f);
    std::string bestKind = "world";
    std::uint32_t bestId = 0;

    World* world = (t_runtime && t_runtime->tick && t_runtime->tick->npcWorld)
        ? static_cast<World*>(t_runtime->tick->npcWorld) : nullptr;
    if (world)
    {
        float distance = maxDistance;
        glm::vec3 normal(0.0f);
        if (rayTraverseGridCells(*world, origin, direction, maxDistance,
                                 distance, &normal) &&
            distance <= bestDistance)
        {
            hit = true;
            bestDistance = distance;
            bestPoint = origin + direction * distance;
            bestNormal = glm::dot(normal, normal) > 1e-6f
                ? glm::normalize(normal) : glm::vec3(0.0f, 0.0f, 1.0f);
            bestKind = "world";
            bestId = 0;
        }
    }

    auto consider = [&](const std::string& kind, std::uint32_t targetId,
                        const glm::vec3& point, const glm::vec3& normal,
                        float distance) {
        if (distance < 0.0f || distance > bestDistance)
            return;
        hit = true;
        bestDistance = distance;
        bestPoint = point;
        bestNormal = glm::dot(normal, normal) > 1e-6f
            ? glm::normalize(normal) : glm::vec3(0.0f, 0.0f, 1.0f);
        bestKind = kind;
        bestId = targetId;
    };

    // Dynamic parts: ray against the transformed box half extents.
    for (PhysicalEntity& entity : PhysicalEntitySystem::instance().entities())
    {
        if (entity.serverDriven || entity.motion == PhysicalEntityMotion::Static)
            continue;
        if (entity.halfExtents.x <= 0.0f || entity.halfExtents.y <= 0.0f ||
            entity.halfExtents.z <= 0.0f)
            continue;
        const glm::mat4 inverse = glm::inverse(entity.transform);
        const glm::vec3 localOrigin = glm::vec3(inverse * glm::vec4(origin, 1.0f));
        const glm::vec3 localDirection = glm::vec3(inverse * glm::vec4(direction, 0.0f));
        float near = 0.0f;
        float far = bestDistance;
        bool miss = false;
        for (int axis = 0; axis < 3 && !miss; ++axis)
        {
            const float half = (&entity.halfExtents.x)[axis];
            if (std::fabs(localDirection[axis]) < 1e-6f)
            {
                if (localOrigin[axis] < -half || localOrigin[axis] > half)
                    miss = true;
                continue;
            }
            float t1 = (-half - localOrigin[axis]) / localDirection[axis];
            float t2 = (half - localOrigin[axis]) / localDirection[axis];
            if (t1 > t2) std::swap(t1, t2);
            near = std::max(near, t1);
            far = std::min(far, t2);
            if (near > far) miss = true;
        }
        if (miss || near < 0.0f || near > bestDistance)
            continue;
        const glm::vec3 localPoint = localOrigin + localDirection * near;
        int surfaceAxis = 0;
        float surfaceScore = -1.0f;
        for (int axis = 0; axis < 3; ++axis)
        {
            const float half = (&entity.halfExtents.x)[axis];
            if (half <= 0.0f) continue;
            const float score = std::fabs(localPoint[axis]) / half;
            if (score > surfaceScore)
            {
                surfaceScore = score;
                surfaceAxis = axis;
            }
        }
        glm::vec3 localNormal(0.0f);
        localNormal[surfaceAxis] = localPoint[surfaceAxis] >= 0.0f ? 1.0f : -1.0f;
        const glm::vec3 worldNormal = glm::normalize(
            glm::mat3(entity.transform) * localNormal);
        consider("part", entity.id, origin + direction * near, worldNormal, near);
    }

    // Actors: approximate the standing capsule with a sphere at chest height.
    for (auto& entry : *players)
    {
        if (entry.first == id)
            continue;
        const glm::vec3 center = entry.second.pos + glm::vec3(0.0f, 0.0f, 0.9f);
        const float radius = 0.55f;
        const glm::vec3 offset = origin - center;
        const float b = glm::dot(offset, direction);
        const float c = glm::dot(offset, offset) - radius * radius;
        const float discriminant = b * b - c;
        if (discriminant < 0.0f)
            continue;
        float distance = -b - std::sqrt(discriminant);
        if (distance < 0.0f)
            distance = -b + std::sqrt(discriminant);
        if (distance < 0.0f || distance > bestDistance)
            continue;
        consider("player", entry.first, origin + direction * distance,
                 (origin + direction * distance) - center, distance);
    }
    if (Npcs* npcs = activeNpcs())
    {
        for (auto& entry : *npcs)
        {
            const glm::vec3 center = entry.second.body.pos + glm::vec3(0.0f, 0.0f, 0.9f);
            const float radius = 0.55f;
            const glm::vec3 offset = origin - center;
            const float b = glm::dot(offset, direction);
            const float c = glm::dot(offset, offset) - radius * radius;
            const float discriminant = b * b - c;
            if (discriminant < 0.0f)
                continue;
            float distance = -b - std::sqrt(discriminant);
            if (distance < 0.0f)
                distance = -b + std::sqrt(discriminant);
            if (distance < 0.0f || distance > bestDistance)
                continue;
            consider("npc", entry.first, origin + direction * distance,
                     (origin + direction * distance) - center, distance);
        }
    }

    if (!hit)
        return 0;
    lua_newtable(L);
    lua_pushstring(L, bestKind.c_str()); lua_setfield(L, -2, "kind");
    lua_pushinteger(L, static_cast<lua_Integer>(bestId)); lua_setfield(L, -2, "id");
    lua_pushnumber(L, bestDistance); lua_setfield(L, -2, "distance");
    lua_pushnumber(L, bestDistance); lua_setfield(L, -2, "distance_m");
    lua_newtable(L);
    lua_pushnumber(L, bestPoint.x); lua_setfield(L, -2, "x");
    lua_pushnumber(L, bestPoint.y); lua_setfield(L, -2, "y");
    lua_pushnumber(L, bestPoint.z); lua_setfield(L, -2, "z");
    lua_setfield(L, -2, "point");
    lua_newtable(L);
    lua_pushnumber(L, bestNormal.x); lua_setfield(L, -2, "x");
    lua_pushnumber(L, bestNormal.y); lua_setfield(L, -2, "y");
    lua_pushnumber(L, bestNormal.z); lua_setfield(L, -2, "z");
    lua_setfield(L, -2, "normal");
    emitEffect(*script, "luau.world.raycast",
               json{{"player_id", id}, {"kind", bestKind}, {"target_id", bestId},
                    {"distance_m", bestDistance}});
    return 1;
}

int api_player_input(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "player.input") ||
        !requireCapability(*script, "player.input"))
        return 0;
    Players* players = activePlayers();
    if (!players)
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const auto player = players->find(id);
    if (player == players->end())
        return 0;
    const float scroll = (t_runtime && t_runtime->scrollDelta.count(id))
        ? t_runtime->scrollDelta[id] : 0.0f;
    lua_newtable(L);
    lua_pushboolean(L, player->second.input.attackPressed); lua_setfield(L, -2, "attack_held");
    lua_pushboolean(L, player->second.input.grabHeld); lua_setfield(L, -2, "grab_held");
    lua_pushboolean(L, player->second.input.interactHeld); lua_setfield(L, -2, "interact_held");
    lua_pushboolean(L, player->second.attackPktsThisTick > 0); lua_setfield(L, -2, "attack_pressed");
    lua_pushnumber(L, scroll); lua_setfield(L, -2, "scroll");
    return 1;
}

int api_log_warn(lua_State* L)
{
    Script* script = t_script;
    if (!script)
        return 0;
    const char* text = luaL_checkstring(L, 1);
    emitScript(*script, "luau.script.log", "warn", text,
               StructuredLevel::Important);
    return 0;
}

int api_log_error(lua_State* L)
{
    Script* script = t_script;
    if (!script)
        return 0;
    const char* text = luaL_checkstring(L, 1);
    emitScript(*script, "luau.script.log", "error", text,
               StructuredLevel::Important);
    return 0;
}

int api_npc_request_goal(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "npc.request_goal") ||
        !requireCapability(*script, "npc.request_goal"))
        return 0;
    NpcSystem* system = (t_runtime && t_runtime->tick && t_runtime->tick->npcSystem)
        ? static_cast<NpcSystem*>(t_runtime->tick->npcSystem) : nullptr;
    if (!system)
        return 0;

    NpcGoal goal;
    const std::string kind = fieldString(L, 2, "kind", "reach");
    if (kind == "follow") goal.kind = NpcGoalKind::FollowActor;
    else if (kind == "maintain") goal.kind = NpcGoalKind::MaintainDistance;
    else if (kind == "flee") goal.kind = NpcGoalKind::FleeActor;
    else if (kind == "los") goal.kind = NpcGoalKind::ReachLineOfSight;
    else if (kind == "explore") goal.kind = NpcGoalKind::Explore;
    else goal.kind = NpcGoalKind::ReachPosition;
    goal.targetPos = fieldVec3(L, 2, "x", "y", "z", glm::vec3(0.0f));
    goal.targetActorId = static_cast<std::uint32_t>(
        fieldNumber(L, 2, "actor_id", 0.0));
    goal.tolerance = static_cast<float>(fieldNumber(L, 2, "tolerance", 1.0));
    goal.desiredDistance = static_cast<float>(
        fieldNumber(L, 2, "desired_distance", 0.0));
    const int ticks = std::max(1, static_cast<int>(std::lround(
        fieldNumber(L, 2, "duration_seconds", 5.0) * kSecondsToTicks)));

    int applied = 0;
    auto request = [&](std::uint32_t id) {
        if (system->requestGoal(id, goal, ticks))
            ++applied;
    };
    if (lua_istable(L, 1))
    {
        const int count = static_cast<int>(lua_objlen(L, 1));
        for (int i = 1; i <= count && i <= 256; ++i)
        {
            lua_rawgeti(L, 1, i);
            if (lua_isnumber(L, -1))
                request(static_cast<std::uint32_t>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
        }
    }
    else if (lua_isnumber(L, 1))
    {
        request(static_cast<std::uint32_t>(lua_tointeger(L, 1)));
    }
    emitEffect(*script, "luau.world.npc_goal",
               json{{"count", applied}, {"kind", kind}, {"ticks", ticks}});
    lua_pushinteger(L, applied);
    return 1;
}

int api_npc_clear_goal(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "npc.clear_goal") ||
        !requireCapability(*script, "npc.clear_goal"))
        return 0;
    NpcSystem* system = (t_runtime && t_runtime->tick && t_runtime->tick->npcSystem)
        ? static_cast<NpcSystem*>(t_runtime->tick->npcSystem) : nullptr;
    if (!system)
        return 0;
    int cleared = 0;
    auto clear = [&](std::uint32_t id) { system->clearGoal(id); ++cleared; };
    if (lua_istable(L, 1))
    {
        const int count = static_cast<int>(lua_objlen(L, 1));
        for (int i = 1; i <= count && i <= 256; ++i)
        {
            lua_rawgeti(L, 1, i);
            if (lua_isnumber(L, -1))
                clear(static_cast<std::uint32_t>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
        }
    }
    else if (lua_isnumber(L, 1))
    {
        clear(static_cast<std::uint32_t>(lua_tointeger(L, 1)));
    }
    emitEffect(*script, "luau.world.npc_goal_cleared", json{{"count", cleared}});
    lua_pushinteger(L, cleared);
    return 1;
}

int api_entity_spawn_part(lua_State* L){
    Script* script = t_script;
    if (!script || !requireServer(*script, "entity.spawn_part") ||
        !requireCapability(*script, "entity.spawn_part"))
        return 0;
    Players* players = activePlayers();
    glm::vec3 position = fieldVec3(L, 1, "x", "y", "z", glm::vec3(0.0f, 0.0f, 3.0f));
    const double focus = fieldNumber(L, 1, "player", 0.0);
    if (focus > 0.0 && players)
    {
        const auto it = players->find(static_cast<std::uint32_t>(focus));
        if (it != players->end())
        {
            const double distance = fieldNumber(L, 1, "distance", 2.5);
            const double height = fieldNumber(L, 1, "height", 0.6);
            position = it->second.pos + playerForward(it->second)
                * static_cast<float>(distance) + glm::vec3(0.0f, 0.0f,
                    static_cast<float>(height));
        }
    }

    const std::string shapeName = fieldString(L, 1, "shape", "box");
    PhysicalEntityShape shape = PhysicalEntityShape::Box;
    if (shapeName == "sphere") shape = PhysicalEntityShape::Sphere;
    else if (shapeName == "cylinder") shape = PhysicalEntityShape::Cylinder;
    else if (shapeName == "cone") shape = PhysicalEntityShape::Cone;
    else if (shapeName == "capsule") shape = PhysicalEntityShape::Capsule;

    const glm::vec3 half(
        static_cast<float>(fieldNumber(L, 1, "hx", 0.5)),
        static_cast<float>(fieldNumber(L, 1, "hy", 0.5)),
        static_cast<float>(fieldNumber(L, 1, "hz", 0.5)));

    MimitaImpact::MaterialConfig& materials = MimitaImpact::MaterialConfig::instance();
    if (materials.revision() == 0)
        materials.load();
    const std::string materialName = fieldString(L, 1, "material", "wood");
    const std::uint32_t materialId = MimitaImpact::materialIdForName(materialName);
    const MimitaImpact::MaterialDefinition& material = materials.find(materialId);

    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    PartSpawnSpec spec;
    spec.shape = shape;
    spec.motion = fieldBool(L, 1, "anchored", false)
        ? PhysicalEntityMotion::Static : PhysicalEntityMotion::Dynamic;
    spec.transform = glm::translate(glm::mat4(1.0f), position);
    spec.halfExtents = half;
    spec.density = static_cast<float>(fieldNumber(L, 1, "density", 1.0));
    spec.friction = static_cast<float>(fieldNumber(L, 1, "friction", 0.7));
    spec.restitution = static_cast<float>(fieldNumber(L, 1, "restitution", 0.0));
    spec.linearDamping = static_cast<float>(fieldNumber(L, 1, "damping", 0.15));
    spec.angularDamping = static_cast<float>(fieldNumber(L, 1, "angular_damping", 2.0));
    spec.gravityScale = static_cast<float>(fieldNumber(L, 1, "gravity", 1.0));
    spec.materialId = materialId;
    spec.serverSimulated = spec.motion == PhysicalEntityMotion::Dynamic;
    spec.replicate = fieldBool(L, 1, "replicate", true);
    spec.modelPath = fieldString(L, 1, "model", "generated:crate-box");
    spec.persistenceId = "luau-part-" + script->id;
    const std::uint32_t id = system.spawnPart(spec);
    if (PhysicalEntity* entity = system.find(id))
    {
        entity->strength = material.strength;
        entity->velocity = fieldVec3(L, 1, "vx", "vy", "vz", glm::vec3(0.0f));
        emitEffect(*script, "luau.world.part_spawned",
                   json{{"part_id", id}, {"network_id", entity->networkId},
                        {"material", material.id},
                        {"position", {entity->transform[3][0], entity->transform[3][1],
                                      entity->transform[3][2]}},
                        {"mass", entity->mass},
                        {"shape", shapeName}});
    }
    lua_pushinteger(L, static_cast<lua_Integer>(id));
    return 1;
}

int api_entity_remove_part(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "entity.remove_part") ||
        !requireCapability(*script, "entity.remove_part"))
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const bool removed = PhysicalEntitySystem::instance().remove(id);
    if (t_runtime)
    {
        for (auto it = t_runtime->heldParts.begin();
             it != t_runtime->heldParts.end();)
        {
            if (it->second.partId == id)
                it = t_runtime->heldParts.erase(it);
            else
                ++it;
        }
    }
    emitEffect(*script, "luau.world.part_removed", json{{"part_id", id},
                                                        {"removed", removed}});
    lua_pushboolean(L, removed);
    return 1;
}

int api_part_set_physics(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.set_physics") ||
        !requireCapability(*script, "part.set_physics"))
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(id);
    if (!entity)
        return 0;
    entity->density = static_cast<float>(fieldNumber(L, 2, "density", entity->density));
    entity->friction = static_cast<float>(fieldNumber(L, 2, "friction", entity->friction));
    entity->restitution = static_cast<float>(fieldNumber(L, 2, "restitution",
                                                         entity->restitution));
    entity->gravityScale = static_cast<float>(fieldNumber(L, 2, "gravity",
                                                          entity->gravityScale));
    entity->linearDamping = static_cast<float>(fieldNumber(L, 2, "damping",
                                                           entity->linearDamping));
    entity->angularDamping = static_cast<float>(fieldNumber(L, 2, "angular_damping",
                                                            entity->angularDamping));
    refreshEntityMassProperties(*entity);
    entity->sleeping = false;
    entity->sleepTicks = 0;
    emitEffect(*script, "luau.world.part_physics", json{{"part_id", id},
                                                        {"mass", entity->mass}});
    lua_pushboolean(L, true);
    return 1;
}

int api_part_impulse(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.impulse") ||
        !requireCapability(*script, "part.impulse"))
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(id);
    if (!entity)
        return 0;
    const glm::vec3 impulse(
        static_cast<float>(luaL_optnumber(L, 2, 0.0)),
        static_cast<float>(luaL_optnumber(L, 3, 0.0)),
        static_cast<float>(luaL_optnumber(L, 4, 0.0)));
    applyPhysicalEntityImpulse(*entity, impulse, physicalEntityCenterOfMassWorld(*entity));
    emitEffect(*script, "luau.world.part_impulse",
               json{{"part_id", id},
                    {"impulse", {impulse.x, impulse.y, impulse.z}}});
    lua_pushboolean(L, true);
    return 1;
}

int api_part_find_nearest(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.find_nearest") ||
        !requireCapability(*script, "part.find_nearest"))
        return 0;
    Players* players = activePlayers();
    const std::uint32_t playerId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const double radius = luaL_optnumber(L, 2, 5.0);
    if (!players)
        return 0;
    const auto playerIt = players->find(playerId);
    if (playerIt == players->end())
        return 0;
    std::uint32_t best = 0;
    double bestDistance = radius;
    for (PhysicalEntity& entity : PhysicalEntitySystem::instance().entities())
    {
        if (entity.serverDriven || entity.motion != PhysicalEntityMotion::Dynamic)
            continue;
        const glm::vec3 position(entity.transform[3]);
        const double distance = glm::length(position - playerIt->second.pos);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = entity.id;
        }
    }
    lua_pushinteger(L, static_cast<lua_Integer>(best));
    return 1;
}

int api_part_grab(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.grab") ||
        !requireCapability(*script, "part.grab"))
        return 0;
    const std::uint32_t playerId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const std::uint32_t partId = static_cast<std::uint32_t>(luaL_checkinteger(L, 2));
    Players* players = activePlayers();
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(partId);
    if (!players || !entity || entity->serverDriven ||
        entity->motion != PhysicalEntityMotion::Dynamic)
        return 0;
    const auto playerIt = players->find(playerId);
    if (playerIt == players->end())
        return 0;

    float distance = 2.0f;
    float strength = 0.0f;
    float damping = 0.0f;
    float maxForce = 0.0f;
    if (lua_istable(L, 3))
    {
        distance = static_cast<float>(fieldNumber(L, 3, "distance", 2.0));
        strength = static_cast<float>(fieldNumber(L, 3, "strength", 0.0));
        damping = static_cast<float>(fieldNumber(L, 3, "damping", 0.0));
        maxForce = static_cast<float>(fieldNumber(L, 3, "max_force", 0.0));
    }
    distance = std::clamp(distance, 0.01f, 999999.0f);
    const float mass = std::max(0.1f, entity->mass);
    if (strength <= 0.0f)
        strength = std::clamp(mass * 40.0f, 60.0f, 20000.0f);
    if (damping <= 0.0f)
        damping = 2.0f * std::sqrt(strength * mass) * 0.6f;
    if (maxForce <= 0.0f)
        maxForce = std::max(mass * 80.0f, strength * 2.0f);

    releaseHold(*t_runtime, playerId);

    // The spring pulls a dynamic body; it does not teleport and collision stays.
    entity->motion = PhysicalEntityMotion::Dynamic;
    entity->serverSimulated = true;
    entity->ruleDriven = false;
    entity->sleeping = false;
    entity->sleepTicks = 0;

    Constraint constraint;
    constraint.type = ConstraintType::Spring;
    constraint.entityA = partId;
    constraint.entityB = 0;
    constraint.localAnchorA = glm::vec3(0.0f);
    constraint.localAnchorB = playerEye(playerIt->second) + playerForward(playerIt->second) * distance;
    constraint.springStiffness = strength;
    constraint.springDamping = damping;
    constraint.maxForce = maxForce;
    constraint.breakForce = maxForce * 4.0f;
    constraint.restLength = 0.0f;
    const std::uint32_t constraintId = ConstraintSystem::instance().add(constraint);

    HeldPart held;
    held.partId = partId;
    held.constraintId = constraintId;
    held.distance = distance;
    held.strength = strength;
    held.damping = damping;
    held.maxForce = maxForce;
    t_runtime->heldParts[playerId] = held;

    if (t_runtime)
        t_runtime->scrollDelta.erase(playerId);
    emitEffect(*script, "luau.world.part_grabbed",
               json{{"player_id", playerId}, {"part_id", partId},
                    {"mass_kg", mass}, {"distance_m", distance},
                    {"strength", strength}, {"constraint_id", constraintId}});
    lua_pushboolean(L, true);
    return 1;
}

int api_part_set_grab_distance(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.set_grab_distance") ||
        !requireCapability(*script, "part.set_grab_distance"))
        return 0;
    const std::uint32_t playerId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    if (!t_runtime)
        return 0;
    const auto held = t_runtime->heldParts.find(playerId);
    if (held == t_runtime->heldParts.end())
        return 0;
    float distance = static_cast<float>(luaL_optnumber(L, 2, held->second.distance));
    distance = std::clamp(distance, 0.01f, 999999.0f);
    held->second.distance = distance;
    emitEffect(*script, "luau.world.part_grab_distance",
               json{{"player_id", playerId}, {"part_id", held->second.partId},
                    {"distance_m", distance}});
    lua_pushnumber(L, distance);
    return 1;
}

int api_part_release(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.release") ||
        !requireCapability(*script, "part.release"))
        return 0;
    const std::uint32_t playerId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    if (!t_runtime)
        return 0;
    const auto held = t_runtime->heldParts.find(playerId);
    const std::uint32_t partId = held != t_runtime->heldParts.end()
        ? held->second.partId : 0;
    const double throwSpeed = lua_istable(L, 2)
        ? fieldNumber(L, 2, "throw_speed", 0.0) : 0.0;
    releaseHold(*t_runtime, playerId);

    if (partId != 0 && throwSpeed > 0.0)
    {
        Players* players = activePlayers();
        PhysicalEntity* entity = PhysicalEntitySystem::instance().find(partId);
        if (entity && players)
        {
            const auto playerIt = players->find(playerId);
            if (playerIt != players->end())
            {
                entity->motion = PhysicalEntityMotion::Dynamic;
                entity->serverSimulated = true;
                entity->ruleDriven = false;
                entity->velocity = playerForward(playerIt->second)
                    * static_cast<float>(throwSpeed) + glm::vec3(0.0f, 0.0f, 2.0f);
            }
        }
    }
    emitEffect(*script, "luau.world.part_released",
               json{{"player_id", playerId}, {"part_id", partId},
                    {"throw_speed_mps", throwSpeed}});
    lua_pushboolean(L, true);
    return 1;
}

int api_part_throw(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.throw") ||
        !requireCapability(*script, "part.throw"))
        return 0;
    const std::uint32_t playerId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const std::uint32_t partId = static_cast<std::uint32_t>(luaL_checkinteger(L, 2));
    const double speed = luaL_optnumber(L, 3, 18.0);
    Players* players = activePlayers();
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(partId);
    if (!players || !entity)
        return 0;
    const auto playerIt = players->find(playerId);
    if (playerIt == players->end())
        return 0;
    glm::vec3 forward = playerForward(playerIt->second);
    if (t_runtime)
        releaseHold(*t_runtime, playerId);
    entity->motion = PhysicalEntityMotion::Dynamic;
    entity->ruleDriven = false;
    entity->serverSimulated = true;
    entity->sleeping = false;
    entity->sleepTicks = 0;
    entity->velocity = forward * static_cast<float>(speed)
        + glm::vec3(0.0f, 0.0f, 2.0f);
    entity->lastInteractionTick = PhysicalEntitySystem::instance().simulationTick();
    emitEffect(*script, "luau.world.part_thrown",
               json{{"player_id", playerId}, {"part_id", partId},
                    {"speed", speed},
                    {"velocity", {entity->velocity.x, entity->velocity.y,
                                  entity->velocity.z}}});
    lua_pushboolean(L, true);
    return 1;
}

int api_actor_apply_damage(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.apply_damage") ||
        !requireCapability(*script, "actor.apply_damage"))
        return 0;
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    if (!players || !npcs)
        return 0;
    const std::uint32_t actorId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const int amount = static_cast<int>(luaL_checknumber(L, 2));
    const glm::vec3 knockback(
        static_cast<float>(luaL_optnumber(L, 3, 0.0)),
        static_cast<float>(luaL_optnumber(L, 4, 0.0)),
        static_cast<float>(luaL_optnumber(L, 5, 0.0)));
    MimitaNet::ServerActorKind kind;
    if (players->find(actorId) != players->end())
        kind = MimitaNet::ServerActorKind::Player;
    else if (npcs->find(actorId) != npcs->end())
        kind = MimitaNet::ServerActorKind::Npc;
    else
        return 0;

    MimitaNet::ServerActorDamageRequest request;
    request.victim.id = actorId;
    request.victim.kind = kind;
    request.victim.player = nullptr;
    request.victim.npc = nullptr;
    request.attacker = request.victim;
    request.damage = std::max(1, amount);
    request.knockback = knockback;
    request.source = MimitaNet::ServerDamageSource::Environment;
    request.serverTick = activeTick();
    request.eventId = ++script->eventSerial;
    const MimitaNet::ServerDamageResult result =
        MimitaNet::applyActorDamage(*players, *npcs, request);

    if (result.applied)
    {
        const SOCKET sock = activeSocket();
        std::uint64_t& packetsOut = activePacketsOut();
        const std::uint32_t tick = activeTick();
        if (kind == MimitaNet::ServerActorKind::Player)
        {
            const auto target = players->find(actorId);
            if (target != players->end())
            {
                MimitaNet::queueServerDamageConfirmedEvent(
                    sock, *players, tick, packetsOut, 0, target->second,
                    request.damage, result, target->second.pos,
                    glm::vec3(0.0f, 0.0f, 1.0f), knockback,
                    MimitaNet::ServerDamageSource::Environment,
                    0, 0, 0, 0, "luau", -1.0f);
            }
        }
        else
        {
            const auto target = npcs->find(actorId);
            if (target != npcs->end())
            {
                MimitaNet::broadcastNpcDamageEvent(
                    sock, *players, tick, packetsOut, 0, target->second,
                    request.damage, result.killed, target->second.pos,
                    target->second.pos, glm::vec3(0.0f, 0.0f, -1.0f),
                    glm::vec3(0.0f, 0.0f, 1.0f), 0,
                    static_cast<std::uint8_t>(MimitaNet::ENTITY_PLAYER), -1.0f, 0, false);
            }
        }
        emitEffect(*script, "luau.world.actor_damaged",
                   json{{"actor_id", actorId},
                        {"actor_kind", kind == MimitaNet::ServerActorKind::Npc
                            ? "npc" : "player"},
                        {"amount", request.damage},
                        {"health_after", result.healthAfter},
                        {"killed", result.killed},
                        {"knockback", {knockback.x, knockback.y, knockback.z}}});
    }
    lua_pushboolean(L, result.applied);
    lua_pushinteger(L, result.healthAfter);
    return 2;
}

int api_ui_notify(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireClient(*script, "ui.notify") ||
        !requireCapability(*script, "ui.notify"))
        return 0;
    const char* text = luaL_checkstring(L, 1);
    NotificationSystem::instance().push(
        "Luau", text, 180, NotificationSystem::Action{});
    emitEffect(*script, "luau.client.presentation",
               json{{"kind", "ui.notify"}, {"text", text}});
    return 0;
}

int api_sound_play(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireClient(*script, "sound.play") ||
        !requireCapability(*script, "sound.play"))
        return 0;
    const char* name = luaL_checkstring(L, 1);
    const double volume = luaL_optnumber(L, 2, 1.0);
    playSound(name, static_cast<float>(volume));
    emitEffect(*script, "luau.client.presentation",
               json{{"kind", "sound.play"}, {"sound", name},
                    {"volume", volume}});
    return 0;
}

int api_on_tick(lua_State* L)
{
    Script* script = t_script;
    if (!script)
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->tickFns.push_back(ref);
    return 0;
}

int api_on_interact(lua_State* L)
{
    Script* script = t_script;
    if (!script)
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->interactFns.push_back(ref);
    return 0;
}

int api_on_attack(lua_State* L)
{
    Script* script = t_script;
    if (!script)
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->attackFns.push_back(ref);
    return 0;
}

void installFunction(lua_State* L, const char* name, lua_CFunction fn)
{
    lua_pushcfunction(L, fn, name);
    lua_setfield(L, -2, name);
}

void installApi(lua_State* L)
{
    lua_newtable(L);

    lua_newtable(L);
    installFunction(L, "get_time", api_world_get_time);
    installFunction(L, "find_actors", api_world_find_actors);
    installFunction(L, "get_aim_point", api_world_get_aim_point);
    installFunction(L, "raycast", api_world_raycast);
    lua_setfield(L, -2, "world");

    lua_newtable(L);
    installFunction(L, "input", api_player_input);
    lua_setfield(L, -2, "player");

    lua_newtable(L);
    installFunction(L, "request_goal", api_npc_request_goal);
    installFunction(L, "clear_goal", api_npc_clear_goal);
    lua_setfield(L, -2, "npc");

    lua_newtable(L);
    installFunction(L, "spawn_part", api_entity_spawn_part);
    installFunction(L, "remove_part", api_entity_remove_part);
    lua_setfield(L, -2, "entity");

    lua_newtable(L);
    installFunction(L, "set_physics", api_part_set_physics);
    installFunction(L, "impulse", api_part_impulse);
    installFunction(L, "find_nearest", api_part_find_nearest);
    installFunction(L, "grab", api_part_grab);
    installFunction(L, "set_grab_distance", api_part_set_grab_distance);
    installFunction(L, "release", api_part_release);
    installFunction(L, "throw", api_part_throw);
    lua_setfield(L, -2, "part");

    lua_newtable(L);
    installFunction(L, "apply_damage", api_actor_apply_damage);
    lua_setfield(L, -2, "actor");

    lua_newtable(L);
    installFunction(L, "notify", api_ui_notify);
    lua_setfield(L, -2, "ui");

    lua_newtable(L);
    installFunction(L, "play", api_sound_play);
    lua_setfield(L, -2, "sound");

    lua_newtable(L);
    installFunction(L, "info", api_log_info);
    installFunction(L, "warn", api_log_warn);
    installFunction(L, "error", api_log_error);
    lua_setfield(L, -2, "log");

    installFunction(L, "on_tick", api_on_tick);
    installFunction(L, "on_interact", api_on_interact);
    installFunction(L, "on_attack", api_on_attack);

    lua_setglobal(L, "mimita");

    lua_pushcfunction(L, api_wait, "wait");
    lua_setglobal(L, "wait");
}

void stripUnsafeLibraries(lua_State* L)
{
    const char* names[] = {"io", "os", "package", "debug", "require",
                           "dofile", "loadfile"};
    for (const char* name : names)
    {
        lua_pushnil(L);
        lua_setglobal(L, name);
    }
}

bool compileScript(Script& script, std::string& error)
{
    error.clear();
    script.memoryUsed = 0;
    script.memoryMax = kScriptMemoryCap;
    script.safepoints = 0;
    script.safepointMax = kScriptSafepointCap;

    lua_State* state = lua_newstate(boundedAllocator, &script);
    if (!state)
    {
        error = "script memory cap prevented VM creation";
        return false;
    }
    script.state = state;
    lua_callbacks(state)->userdata = &script;
    lua_callbacks(state)->interrupt = interruptThunk;
    luaL_openlibs(state);
    stripUnsafeLibraries(state);
    installApi(state);
    luaL_sandbox(state);

    std::string bytecode;
    try
    {
        bytecode = Luau::compile(script.source);
    }
    catch (const std::exception& failure)
    {
        error = failure.what();
        lua_close(state);
        script.state = nullptr;
        return false;
    }
    if (bytecode.empty())
    {
        error = "Luau compiler produced no bytecode";
        lua_close(state);
        script.state = nullptr;
        return false;
    }

    lua_State* thread = lua_newthread(state);
    if (!thread)
    {
        error = "script sandbox thread creation failed";
        lua_close(state);
        script.state = nullptr;
        return false;
    }
    luaL_sandboxthread(thread);
    script.thread = thread;
    script.threadRef = lua_ref(state, -1);
    lua_pop(state, 1);

    const std::string chunkName = "@" + script.path;
    const int loadStatus = luau_load(thread, chunkName.c_str(),
                                     bytecode.data(), bytecode.size(), 0);
    if (loadStatus != 0)
    {
        error = stackMessage(thread);
        lua_close(state);
        script.state = nullptr;
        script.thread = nullptr;
        return false;
    }
    return true;
}

void closeScript(Script& script)
{
    if (script.state)
    {
        lua_close(script.state);
        script.state = nullptr;
        script.thread = nullptr;
        script.threadRef = LUA_NOREF;
    }
    script.tickFns.clear();
    script.interactFns.clear();
    script.attackFns.clear();
}

void failScript(Script& script, const char* phase, const std::string& error)
{
    script.failed = true;
    json fields = scriptFields(script);
    fields["phase"] = phase;
    fields["error"] = error;
    const std::string line = extractLine(error);
    if (!line.empty())
        fields["line"] = line;
    emitEvent("luau.script.failed", phase, error, fields);
}

void releaseHold(ScriptRuntime& runtime, std::uint32_t playerId)
{
    const auto it = runtime.heldParts.find(playerId);
    if (it == runtime.heldParts.end())
        return;
    if (it->second.constraintId != 0)
        ConstraintSystem::instance().remove(it->second.constraintId);
    runtime.heldParts.erase(it);
}

void releaseAllHolds(ScriptRuntime& runtime)
{
    for (const auto& entry : runtime.heldParts)
        if (entry.second.constraintId != 0)
            ConstraintSystem::instance().remove(entry.second.constraintId);
    runtime.heldParts.clear();
}

void closeRuntime(ScriptRuntime& runtime, const char* reason)
{
    for (auto& script : runtime.scripts)
    {
        if (script)
        {
            emitScript(*script, "luau.script.stopped", reason);
            closeScript(*script);
        }
    }
    runtime.scripts.clear();
    runtime.signature.clear();
    runtime.hasLoaded = false;
    releaseAllHolds(runtime);
    runtime.lastInteract.clear();
}

void resumeScript(ScriptRuntime& runtime, Script& script)
{
    t_script = &script;
    script.safepoints = 0;
    script.pendingWaitTicks = 1;
    const int status = lua_resume(script.thread, nullptr, 0);
    t_script = nullptr;
    if (status == LUA_YIELD)
    {
        script.wakeTick = runtime.clock
            + static_cast<std::uint64_t>(std::max(1, script.pendingWaitTicks));
        return;
    }
    if (status == LUA_OK)
    {
        script.finished = true;
        lua_settop(script.thread, 0);
        return;
    }
    failScript(script, "runtime", stackMessage(script.thread));
}

bool callRef(ScriptRuntime& runtime, Script& script, int ref, int argument)
{
    lua_State* state = script.state;
    if (!state)
        return false;
    const int base = lua_gettop(state);
    lua_rawgeti(state, LUA_REGISTRYINDEX, ref);
    if (!lua_isfunction(state, -1))
    {
        lua_settop(state, base);
        return false;
    }
    if (argument >= 0)
        lua_pushinteger(state, static_cast<lua_Integer>(argument));
    script.safepoints = 0;
    t_script = &script;
    const int status = lua_pcall(state, argument >= 0 ? 1 : 0, 0, 0);
    t_script = nullptr;
    if (status != 0)
    {
        failScript(script, "runtime", stackMessage(state));
        lua_settop(state, base);
        return false;
    }
    lua_settop(state, base);
    return true;
}

void callList(ScriptRuntime& runtime, Script& script, std::vector<int>& refs,
              int argument)
{
    for (const int ref : refs)
    {
        if (script.failed)
            return;
        callRef(runtime, script, ref, argument);
    }
}

bool sourceDiffers(const MimitaWorldProject::WorldProjectScriptDocument& doc,
                   const std::string& source)
{
    return MimitaWorldProject::sha256Hex(source) != doc.sourceSha256;
}

bool checkExternalFiles(
    ScriptRuntime& runtime, const std::string& projectId,
    std::vector<MimitaWorldProject::WorldProjectScriptDocument>& docs)
{
    if (runtime.role != "server")
        return false;
    WorldProjectStore& store = WorldProjectStore::instance();
    const fs::path scriptsDir = fs::path(store.root()) / projectId /
        "working" / "scripts";
    std::error_code ec;
    if (!fs::is_directory(scriptsDir, ec))
        return false;

    bool changed = false;
    for (const fs::directory_entry& entry : fs::directory_iterator(scriptsDir, ec))
    {
        if (ec || !entry.is_regular_file())
            continue;
        if (entry.path().extension() != ".luau")
            continue;
        std::ifstream input(entry.path(), std::ios::binary);
        if (!input)
            continue;
        std::string text((std::istreambuf_iterator<char>(input)),
                         std::istreambuf_iterator<char>());
        const std::string base = entry.path().filename().string();
        for (auto& doc : docs)
        {
            if (fs::path(doc.path).filename().string() != base)
                continue;
            if (!sourceDiffers(doc, text))
                break;
            try
            {
                const std::string bytecode = Luau::compile(text);
                if (bytecode.empty())
                    throw std::runtime_error("Luau compiler produced no bytecode");
            }
            catch (const std::exception& failure)
            {
                const std::string rejectedHash = MimitaWorldProject::sha256Hex(text);
                if (rejectedHash == runtime.lastRejectedHash)
                    return false;
                runtime.lastRejectedHash = rejectedHash;
                const std::string message = failure.what();
                json fields{{"world_id", projectId},
                            {"script_id", doc.scriptId},
                            {"relative_path", doc.path},
                            {"old_hash", doc.sourceSha256},
                            {"new_hash", rejectedHash},
                            {"phase", "compile"},
                            {"reason", "external_compile_error"},
                            {"error", message}};
                const std::string line = extractLine(message);
                if (!line.empty())
                    fields["line"] = line;
                fields["active_hash"] = doc.sourceSha256;
                emitEvent("code_editor.live_reload.rejected",
                          "external_compile_error", message, fields);
                emitEvent("code_editor.external_change.rejected",
                          "external_compile_error", message, fields);
                return false;
            }
            json fields{{"world_id", projectId},
                        {"relative_path", doc.path},
                        {"old_hash", doc.sourceSha256},
                        {"new_hash", MimitaWorldProject::sha256Hex(text)},
                        {"change_source", "external"}};
            emitEvent("code_editor.external_change.detected", "external",
                      {}, fields, StructuredLevel::Verbose);
            doc.source = text;
            doc.byteLength = text.size();
            doc.sourceSha256 = MimitaWorldProject::sha256Hex(text);
            runtime.changeDetectedMs = steadyNowMs();
            changed = true;
            break;
        }
    }
    return changed;
}

std::string docsSignature(
    const std::vector<MimitaWorldProject::WorldProjectScriptDocument>& docs,
    const std::string& role)
{
    std::string signature;
    const bool wantClient = role == "client";
    for (const auto& doc : docs)
    {
        if ((doc.context == "client") != wantClient)
            continue;
        signature += doc.scriptId;
        signature += ':';
        signature += doc.sourceSha256;
        signature += ':';
        signature += doc.kind;
        signature += ':';
        signature += doc.context;
        for (const auto& capability : doc.capabilities)
        {
            signature += ',';
            signature += capability;
        }
        signature += ';';
    }
    return signature;
}

bool reloadRuntime(
    ScriptRuntime& runtime,
    const std::vector<MimitaWorldProject::WorldProjectScriptDocument>& docs,
    const std::string& signature,
    bool persist,
    const std::string& projectId)
{
    std::unordered_map<std::string, std::string> oldHashes;
    for (const auto& script : runtime.scripts)
        if (script)
            oldHashes[script->id] = script->hash;

    // Key live scripts by id so a reload only rebuilds scripts whose source
    // or manifest changed. Unchanged scripts keep their VM, coroutine,
    // callbacks and state; removed or changed scripts are stopped at the swap.
    std::unordered_map<std::string, Script*> reusable;
    for (const auto& script : runtime.scripts)
        if (script)
            reusable[script->id] = script.get();

    struct PendingScript
    {
        Script* keep = nullptr;
        std::unique_ptr<Script> fresh;
    };
    std::vector<PendingScript> pending;
    std::string error;
    bool rejected = false;
    for (const auto& doc : docs)
    {
        const bool wantClient = runtime.role == "client";
        if ((doc.context == "client") != wantClient)
            continue;
        const auto existing = reusable.find(doc.scriptId);
        if (existing != reusable.end() && existing->second &&
            existing->second->hash == doc.sourceSha256 &&
            existing->second->path == doc.path)
        {
            pending.push_back(PendingScript{existing->second, nullptr});
            reusable.erase(existing);
            continue;
        }
        auto script = std::make_unique<Script>();
        script->id = doc.scriptId;
        script->path = doc.path;
        script->kind = doc.kind;
        script->context = doc.context;
        script->apiVersion = doc.apiVersion;
        script->hash = doc.sourceSha256;
        script->source = doc.source;
        script->bind = bindDirective(doc.source);
        script->capabilities = doc.capabilities;
        if (!compileScript(*script, error))
        {
            json fields{{"world_id", runtime.projectId},
                        {"script_id", doc.scriptId},
                        {"path", doc.path},
                        {"source_hash", doc.sourceSha256},
                        {"context", doc.context},
                        {"phase", "compile"},
                        {"error", error}};
            const std::string line = extractLine(error);
            if (!line.empty())
                fields["line"] = line;
            emitEvent("luau.script.failed", "compile_error", error, fields);
            if (!runtime.scripts.empty())
            {
                rejected = true;
                break;
            }
            continue;
        }
        pending.push_back(PendingScript{nullptr, std::move(script)});
    }

    if (rejected)
    {
        for (auto& item : pending)
            if (item.fresh)
                closeScript(*item.fresh);
        // Remember the failed revision so the same broken content is not
        // recompiled and re-reported every polling interval. A changed file
        // produces a new signature and is retried.
        runtime.signature = signature;
        json fields{{"world_id", runtime.projectId},
                    {"reason", "compile_error"},
                    {"active_scripts", runtime.scripts.size()}};
        emitEvent("code_editor.live_reload.rejected", "compile_error", {}, fields);
        return false;
    }

    if (persist)
    {
        std::string persistError;
        if (!WorldProjectStore::instance().writeWorkingScripts(
                projectId, docs, &persistError))
        {
            for (auto& item : pending)
                if (item.fresh)
                    closeScript(*item.fresh);
            emitEvent("code_editor.external_change.rejected", "persist_failed",
                      persistError, json{{"world_id", projectId}});
            return false;
        }
    }

    std::unordered_set<const Script*> kept;
    for (const auto& item : pending)
        if (item.keep)
            kept.insert(item.keep);
    for (auto& script : runtime.scripts)
        if (script && kept.count(script.get()) == 0)
        {
            emitScript(*script, "luau.script.stopped", "reload");
            closeScript(*script);
        }

    std::vector<std::unique_ptr<Script>> next;
    next.reserve(pending.size());
    for (auto& item : pending)
    {
        if (item.fresh)
        {
            next.push_back(std::move(item.fresh));
            continue;
        }
        for (auto& script : runtime.scripts)
            if (script.get() == item.keep)
            {
                next.push_back(std::move(script));
                break;
            }
    }
    runtime.scripts = std::move(next);
    runtime.signature = signature;
    runtime.hasLoaded = true;
    runtime.lastRejectedHash.clear();

    if (runtime.scripts.empty())
    {
        emitEvent("luau.world.disabled", "no_scripts",
                  {}, json{{"world_id", runtime.projectId}, {"script_count", 0}});
        return true;
    }

    const std::uint64_t now = steadyNowMs();
    double reloadMs = 0.0;
    if (runtime.changeDetectedMs != 0 && now >= runtime.changeDetectedMs)
        reloadMs = static_cast<double>(now - runtime.changeDetectedMs);

    for (auto& script : runtime.scripts)
    {
        const auto old = oldHashes.find(script->id);
        if (old != oldHashes.end() && old->second == script->hash)
            continue;  // unchanged script kept its VM and state
        script->activatedMs = now;
        script->pendingFirstEffect = true;
        emitScript(*script, "luau.script.loaded", "loaded");
        if (old != oldHashes.end())
        {
            json fields = scriptFields(*script);
            fields["from_hash"] = old->second;
            fields["to_hash"] = script->hash;
            fields["tick"] = runtime.clock;
            fields["reload_latency_ms"] = reloadMs;
            emitEvent("luau.script.reloaded", "live_reload", {}, fields);
        }
    }

    if (runtime.changeDetectedMs != 0)
    {
        emitEvent("code_editor.live_reload.applied", "live_reload", {},
                  json{{"world_id", runtime.projectId},
                       {"script_count", runtime.scripts.size()},
                       {"tick", runtime.clock},
                       {"reload_latency_ms", reloadMs}});
        emitEvent("code_editor.external_change.applied", "external", {},
                  json{{"world_id", runtime.projectId},
                       {"script_count", runtime.scripts.size()},
                       {"apply_latency_ms", reloadMs}},
                  StructuredLevel::Verbose);
        runtime.changeDetectedMs = 0;
    }
    return true;
}

void pollRuntime(ScriptRuntime& runtime)
{
    if (runtime.resetRequested)
    {
        runtime.resetRequested = false;
        closeRuntime(runtime, "reset");
        runtime.projectId.clear();
    }

    const std::string projectId = runtime.projectOverride.empty()
        ? currentWorldProjectId() : runtime.projectOverride;
    if (projectId.empty())
    {
        if (!runtime.projectId.empty())
        {
            closeRuntime(runtime, "project_closed");
            runtime.projectId.clear();
        }
        return;
    }
    if (runtime.projectId != projectId)
    {
        closeRuntime(runtime, "project_changed");
        runtime.projectId = projectId;
        runtime.nextPollMs = 0;
    }

    const std::uint64_t now = steadyNowMs();
    if (!runtime.forceReload && now < runtime.nextPollMs)
        return;
    runtime.nextPollMs = now + runtime.pollIntervalMs;

    WorldProjectStore& store = WorldProjectStore::instance();
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    std::string error;
    if (!store.readWorkingScripts(projectId, docs, &error))
    {
        emitEvent("luau.script.failed", "read_project", error,
                  json{{"world_id", projectId}, {"phase", "read"}});
        return;
    }

    const bool externalChanged = checkExternalFiles(runtime, projectId, docs);
    if (runtime.changeDetectedMs == 0)
        runtime.changeDetectedMs = now;

    const std::string signature = docsSignature(docs, runtime.role);
    if (!runtime.forceReload && signature == runtime.signature)
        return;
    runtime.forceReload = false;
    reloadRuntime(runtime, docs, signature, externalChanged, projectId);
}

void updateHeldParts(ScriptRuntime& runtime)
{
    if (!runtime.tick || runtime.heldParts.empty())
        return;
    Players* players = activePlayers();
    if (!players)
        return;
    auto& constraints = ConstraintSystem::instance().constraints();
    for (auto it = runtime.heldParts.begin(); it != runtime.heldParts.end();)
    {
        const auto player = players->find(it->first);
        PhysicalEntity* entity = PhysicalEntitySystem::instance().find(it->second.partId);
        auto constraint = std::find_if(
            constraints.begin(), constraints.end(),
            [&](const Constraint& candidate) {
                return candidate.id == it->second.constraintId;
            });
        if (player == players->end() || !entity || constraint == constraints.end())
        {
            if (constraint != constraints.end())
                ConstraintSystem::instance().remove(it->second.constraintId);
            emitEvent("luau.world.part_hold_lost", "hold_lost", {},
                      json{{"player_id", it->first},
                           {"part_id", it->second.partId},
                           {"reason", player == players->end() ? "player_missing"
                                      : (!entity ? "part_missing"
                                                 : "constraint_missing")}});
            it = runtime.heldParts.erase(it);
            continue;
        }
        if (!constraint->enabled)
        {
            ConstraintSystem::instance().remove(it->second.constraintId);
            emitEvent("luau.world.part_hold_lost", "hold_lost", {},
                      json{{"player_id", it->first},
                           {"part_id", it->second.partId},
                           {"reason", "break_force"}});
            it = runtime.heldParts.erase(it);
            continue;
        }

        constraint->localAnchorB = playerEye(player->second)
            + playerForward(player->second) * it->second.distance;
        constraint->springStiffness = it->second.strength;
        constraint->springDamping = it->second.damping;
        constraint->maxForce = it->second.maxForce;
        entity->ruleDriven = false;
        entity->motion = PhysicalEntityMotion::Dynamic;
        entity->serverSimulated = true;
        entity->sleeping = false;

        if (runtime.clock >= it->second.lastHoldEventTick + 60)
        {
            it->second.lastHoldEventTick = runtime.clock;
            emitEvent("luau.world.part_hold", "hold", {},
                      json{{"player_id", it->first},
                           {"part_id", it->second.partId},
                           {"distance_m", it->second.distance},
                           {"speed_mps", glm::length(entity->velocity)},
                           {"mass_kg", entity->mass}});
        }
        ++it;
    }
}

void runRuntime(ScriptRuntime& runtime)
{
    const std::uint64_t start = steadyNowMs();
    for (auto& owned : runtime.scripts)
    {
        Script& script = *owned;
        if (script.failed)
            continue;
        if (runtime.role == "client" && script.context != "client")
            continue;
        if (runtime.role == "server" && script.context == "client")
            continue;

        if (!script.started)
        {
            script.started = true;
            script.wakeTick = runtime.clock;
            emitScript(script, "luau.script.started", "started");
        }
        if (!script.finished && script.thread && runtime.clock >= script.wakeTick)
            resumeScript(runtime, script);
        if (script.failed)
            continue;
        if (!script.tickFns.empty())
            callList(runtime, script, script.tickFns, -1);

        if (steadyNowMs() - start > kScriptPhaseBudgetMs)
        {
            if (runtime.clock >= runtime.lastBudgetEventTick &&
                runtime.clock - runtime.lastBudgetEventTick >= 60)
            {
                runtime.lastBudgetEventTick = runtime.clock;
                emitEvent("luau.tick.budget_exceeded", "phase_budget", {},
                          json{{"world_id", runtime.projectId},
                               {"ms", static_cast<double>(steadyNowMs() - start)},
                               {"budget_ms", kScriptPhaseBudgetMs},
                               {"tick", runtime.clock}});
            }
            // Report and continue; the per-call safepoint interrupt contains a
            // script that is actually hung. Skipping later scripts here would
            // let one heavy script starve the others.
        }
    }
}

void fireServerEvents(ScriptRuntime& runtime)
{
    Players* players = activePlayers();
    if (!players)
        return;
    for (auto& entry : *players)
    {
        MimitaNet::ServerPlayer& player = entry.second;
        const bool held = player.input.interactHeld;
        const bool previous = runtime.lastInteract[entry.first];
        runtime.lastInteract[entry.first] = held;
        if (held && !previous)
        {
            emitEvent("luau.trigger.fired", "interact", {},
                      json{{"world_id", runtime.projectId},
                           {"event", "interact"},
                           {"actor_id", entry.first},
                           {"tick", runtime.clock}});
            for (auto& owned : runtime.scripts)
            {
                if (!owned || owned->failed || owned->context == "client")
                    continue;
                callList(runtime, *owned, owned->interactFns,
                         static_cast<int>(entry.first));
            }
        }
        if (player.attackPktsThisTick > 0)
        {
            for (auto& owned : runtime.scripts)
            {
                if (!owned || owned->failed || owned->context == "client")
                    continue;
                callList(runtime, *owned, owned->attackFns,
                         static_cast<int>(entry.first));
            }
        }
    }
}

} // namespace

namespace LuauScriptHost {

void serverTick(const ServerTickContext& context)
{
    t_runtime = &gServerRuntime;
    gServerRuntime.role = "server";
    gServerRuntime.clock = context.tick;
    gServerRuntime.lastTick = context;
    gServerRuntime.tick = &gServerRuntime.lastTick;
    pollRuntime(gServerRuntime);
    if (!gServerRuntime.scripts.empty())
    {
        updateHeldParts(gServerRuntime);
        runRuntime(gServerRuntime);
        fireServerEvents(gServerRuntime);
        gServerRuntime.scrollDelta.clear();
    }
    t_runtime = nullptr;
}

void clientTick(float dt)
{
    if (gClientRuntime.projectId.empty() && gClientRuntime.scripts.empty() &&
        currentWorldProjectId().empty())
        return;
    t_runtime = &gClientRuntime;
    gClientRuntime.role = "client";
    gClientRuntime.pollIntervalMs = 500;
    gClientRuntime.clientSeconds += static_cast<double>(std::max(0.0f, dt));
    gClientRuntime.clock = static_cast<std::uint64_t>(
        gClientRuntime.clientSeconds * kSecondsToTicks);
    gClientRuntime.tick = nullptr;
    pollRuntime(gClientRuntime);
    if (!gClientRuntime.scripts.empty())
        runRuntime(gClientRuntime);
    t_runtime = nullptr;
}

void reset(const char* reason)
{
    (void)reason;
    gServerRuntime.resetRequested = true;
    gClientRuntime.resetRequested = true;
}

void shutdown()
{
    closeRuntime(gServerRuntime, "shutdown");
    closeRuntime(gClientRuntime, "shutdown");
}

bool loaded()
{
    return !gServerRuntime.scripts.empty() || !gClientRuntime.scripts.empty();
}

std::string status()
{
    std::string text = "luau project=";
    text += gServerRuntime.projectId.empty() ? "(none)" : gServerRuntime.projectId;
    text += " server_scripts=" + std::to_string(gServerRuntime.scripts.size());
    text += " client_scripts=" + std::to_string(gClientRuntime.scripts.size());
    text += " loaded=";
    text += gServerRuntime.hasLoaded ? "true" : "false";
    return text;
}

void setProject(const std::string& projectId)
{
    gServerRuntime.projectOverride = projectId;
    gServerRuntime.forceReload = true;
    gServerRuntime.nextPollMs = 0;
}

void pushScroll(std::uint32_t playerId, float delta)
{
    if (delta != 0.0f)
        gServerRuntime.scrollDelta[playerId] += delta;
}

bool fireForPlayer(const std::string& event, std::uint32_t playerId)
{
    if (gServerRuntime.scripts.empty())
        return false;
    t_runtime = &gServerRuntime;
    gServerRuntime.role = "server";
    gServerRuntime.tick = &gServerRuntime.lastTick;
    if (playerId == 0 && gServerRuntime.lastTick.players)
    {
        const auto* players = static_cast<Players*>(gServerRuntime.lastTick.players);
        if (!players->empty())
            playerId = players->begin()->first;
    }
    bool hasCallback = false;
    for (auto& owned : gServerRuntime.scripts)
    {
        if (!owned || owned->failed || owned->context == "client")
            continue;
        hasCallback = hasCallback || (event == "attack"
            ? !owned->attackFns.empty() : !owned->interactFns.empty());
    }
    if (!hasCallback)
    {
        t_runtime = nullptr;
        return false;
    }
    emitEvent("luau.trigger.fired", event.c_str(), {},
              json{{"world_id", t_runtime->projectId},
                   {"event", event},
                   {"actor_id", playerId},
                   {"tick", t_runtime->clock}});
    for (auto& owned : gServerRuntime.scripts)
    {
        if (!owned || owned->failed || owned->context == "client")
            continue;
        callList(gServerRuntime, *owned,
                 event == "attack" ? owned->attackFns : owned->interactFns,
                 static_cast<int>(playerId));
    }
    t_runtime = nullptr;
    return true;
}

} // namespace LuauScriptHost

// ── terminal commands ──────────────────────────────────────────────────

namespace {

const char* kGravityScript = R"LUAU(
-- @bind world
-- Luau gravity-gun world script (server authority).
local held = nil

mimita.on_interact(function(playerId)
    local id = mimita.entity.spawn_part({
        player = playerId, distance = 2.5,
        hx = 0.5, hy = 0.5, hz = 0.5,
        density = 1.0, friction = 0.7, restitution = 0.05,
        damping = 0.15, angular_damping = 2.0, gravity = 1.0,
        material = "wood"
    })
    if id > 0 then
        mimita.log.info("spawned crate " .. tostring(id))
    end
end)

mimita.on_attack(function(playerId)
    if held == nil then
        local id = mimita.part.find_nearest(playerId, 5.0)
        if id > 0 then
            mimita.part.grab(playerId, id)
            held = id
            mimita.log.info("grabbed crate " .. tostring(id))
        end
    else
        mimita.part.throw(playerId, held, 20.0)
        mimita.log.info("threw crate " .. tostring(held))
        held = nil
    end
end)

-- Scripted contact proof: a crate falls on the player (actor contact damage)
-- and two crates collide (part/part impact and destruction).
local nextDrop = 0
mimita.on_tick(function()
    local now = mimita.world.get_time()
    if now < nextDrop then return end
    nextDrop = now + 10.0
    local players = mimita.world.find_actors({ kind = "player" })
    local pid = players[1]
    if not pid then return end
    mimita.entity.spawn_part({
        player = pid, distance = 0.0, height = 6.0,
        hx = 0.5, hy = 0.5, hz = 0.5, density = 2.0,
        material = "wood", vz = -14.0
    })
    mimita.entity.spawn_part({
        player = pid, distance = 3.0, height = 0.6,
        hx = 0.5, hy = 0.5, hz = 0.5, density = 2.0, material = "wood"
    })
    mimita.entity.spawn_part({
        player = pid, distance = 3.0, height = 6.0,
        hx = 0.5, hy = 0.5, hz = 0.5, density = 2.0,
        material = "wood", vz = -14.0
    })
    mimita.log.info("contact demo dropped crates")
end)
)LUAU";

const char* kNpcScript = R"LUAU(
-- @bind npc
-- One shared script drives every NPC through the shared damage owner.
while true do
    wait(2.0)
    local actors = mimita.world.find_actors({ kind = "npc" })
    for i = 1, #actors do
        mimita.actor.apply_damage(actors[i], 2, 0.0, 0.0, 1.5)
    end
    if #actors > 0 then
        mimita.log.info("zapped " .. tostring(#actors) .. " npcs")
    end
end
)LUAU";

const char* kClientScript = R"LUAU(
-- @bind client
-- Client presentation only: local notification, never shared state.
while true do
    wait(5.0)
    mimita.ui.notify("Luau client script active")
end
)LUAU";

const char* kDeniedScript = R"LUAU(
-- @bind world
-- Declares only log.info; the spawn call must be denied.
mimita.on_interact(function(playerId)
    mimita.log.info("denied probe for player " .. tostring(playerId))
    mimita.entity.spawn_part({ player = playerId })
end)
)LUAU";

MimitaWorldProject::WorldProjectScriptDocument makeDoc(
    const char* id, const char* path, const char* kind, const char* context,
    std::vector<std::string> capabilities, const char* source)
{
    MimitaWorldProject::WorldProjectScriptDocument doc;
    doc.scriptId = id;
    doc.path = path;
    doc.kind = kind;
    doc.context = context;
    doc.apiVersion = "1";
    doc.capabilities = std::move(capabilities);
    doc.source = source;
    return doc;
}

void createDemoProject()
{
    const std::string projectId = "luau-gravity-demo";
    CreatorProjectResult created;
    bool createOk = creatorProjectCreate(projectId, "Luau Gravity Demo", created);
    if (!createOk)
    {
        MimitaWorldProject::WorldProjectManifest manifest;
        std::string error;
        if (!WorldProjectStore::instance().readManifest(projectId, manifest, &error))
        {
            Terminal::instance().addLog(
                "[LUAU] demo project create failed: " + error);
            return;
        }
        const std::string workingMap = (fs::path(WorldProjectStore::instance().root())
            / projectId / "working" / "map.json").string();
        activateWorldProject(projectId, workingMap, "");
    }

    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    docs.push_back(makeDoc("gravity-gun", "scripts/gravity-gun.luau",
                           "world", "server",
                           {"entity.spawn_part", "part.find_nearest",
                            "part.grab", "part.throw", "world.find_actors",
                            "world.get_time", "log.info"}, kGravityScript));
    docs.push_back(makeDoc("npc-zap", "scripts/npc-zap.luau",
                           "world", "server",
                           {"world.find_actors", "actor.apply_damage",
                            "log.info"}, kNpcScript));
    docs.push_back(makeDoc("client-hud", "scripts/client-hud.luau",
                           "world", "client", {"ui.notify"}, kClientScript));
    docs.push_back(makeDoc("denied-probe", "scripts/denied-probe.luau",
                           "world", "server", {"log.info"}, kDeniedScript));

    std::string error;
    if (!WorldProjectStore::instance().writeWorkingScripts(projectId, docs, &error))
    {
        Terminal::instance().addLog(
            "[LUAU] demo script save failed: " + error);
        return;
    }
    LuauScriptHost::reset("demo_created");
    Terminal::instance().addLog(
        "[LUAU] demo project ready: " + projectId +
        " (scripts/gravity-gun.luau, npc-zap.luau, client-hud.luau, denied-probe.luau)");
}

} // namespace

void registerLuauScriptCommands()
{
    Terminal::instance().registerCommand({
        "luau_scripts", "Show the active Luau world-script runtime",
        "luau_scripts",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog("[LUAU] " + LuauScriptHost::status());
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_reload", "Force the Luau runtime to reload the active project scripts",
        "luau_reload",
        [](const std::vector<std::string>&) {
            LuauScriptHost::reset("manual_reload");
            Terminal::instance().addLog("[LUAU] reload requested");
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_demo", "Create and activate the Luau gravity-gun demo project",
        "luau_demo",
        [](const std::vector<std::string>&) {
            createDemoProject();
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_project", "Pin the Luau runtime to a world-project id",
        "luau_project <project-id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[LUAU] usage: luau_project <project-id>");
                return;
            }
            const std::string id = args.front();
            auto* context = ::mimita::game::mpContextPtr();
            if (context && context->active) {
                MimitaNet::mpSendServerCommand(*context, "luau_project " + id);
                Terminal::instance().addLog("[LUAU] luau_project sent to server");
                return;
            }
            LuauScriptHost::setProject(id);
            Terminal::instance().addLog("[LUAU] project pinned to " + id);
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_fire", "Invoke the active server script interact/attack callbacks",
        "luau_fire <interact|attack>",
        [](const std::vector<std::string>& args) {
            const std::string event = args.empty() ? "interact" : args.front();
            if (event != "interact" && event != "attack") {
                Terminal::instance().addLog("[LUAU] usage: luau_fire <interact|attack>");
                return;
            }
            auto* context = ::mimita::game::mpContextPtr();
            if (context && context->active) {
                MimitaNet::mpSendServerCommand(*context, "luau_fire " + event);
                Terminal::instance().addLog("[LUAU] luau_fire sent to server");
                return;
            }
            const bool fired = LuauScriptHost::fireForPlayer(event, 0);
            Terminal::instance().addLog(fired
                ? "[LUAU] fired " + event
                : "[LUAU] no script callback for " + event);
        }}, CommandCategory::Editor);
}

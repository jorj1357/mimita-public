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
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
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
#include "camera.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-runtime.h"
#include "combat/weapon-types.h"
#include "config/material-config.h"
#include "effects/effect-part.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "gamemode/disaster-script-registry.h"
#include "gamemode/map-config.h"
#include "gamemode/match-roles.h"
#include "game/resident-state-module.h"
#include "impact/impact-system.h"
#include "mapeditor/map-editor-projects.h"
#include "network/multiplayer-context.h"
#include "network/packets.h"
#include "network/schema/packet-physical.h"
#include "network/script-sound-codes.h"
#include "network/server-gamemode.h"
#include "network/server.h"
#include "network/server-npc-admission.h"
#include "notifications/notifications.h"
#include "npc/npc.h"
#include "npc/npc-behavior.h"
#include "npc/npc-internal.h"
#include "network/actor-lifecycle.h"
#include "physics/constraints/constraint-system.h"
#include "physics/physical-entity.h"
#include "physics/ray-utils.h"
#include "rpg/rpg-profile-store.h"
#include "rpg/rpg-shop.h"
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

std::string trimCopy(std::string value)
{
    std::size_t begin = 0;
    while (begin < value.size() &&
           std::isspace(static_cast<unsigned char>(value[begin])))
        ++begin;
    std::size_t end = value.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1])))
        --end;
    return value.substr(begin, end - begin);
}

bool validDirectiveId(const std::string& value)
{
    if (value.empty() || value.size() > 64)
        return false;
    for (const unsigned char c : value)
        if (c >= 0x80 || !(std::isalnum(c) || c == '.' || c == '_' || c == '-'))
            return false;
    return true;
}

std::string scriptIdFromFileName(const std::string& fileName)
{
    const std::string stem = fs::path(fileName).stem().string();
    std::string id;
    id.reserve(stem.size());
    for (const unsigned char c : stem)
        id.push_back(std::isalnum(c) || c == '.' || c == '_' || c == '-' ? c : '_');
    if (id.size() > 64)
        id.resize(64);
    if (id.empty())
        id = "script";
    return id;
}

// One external-file authoring surface shared by humans and AI agents. The
// readable working/scripts/*.luau mirror is the surface; scripts.json stays the
// canonical manifest. A new file must declare its capabilities; a file that
// also declares @disaster becomes a selectable disaster definition.
struct ScriptFileHeader
{
    std::string bind = "world";
    bool hasContext = false;
    std::string context = "server";
    bool hasCapabilities = false;
    std::vector<std::string> capabilities;

    bool hasDisaster = false;
    std::string disasterId;
    std::string disasterName;
    std::string disasterDescription;
    std::string disasterCatalog;
    float disasterDurationSeconds = 45.0f;
    int disasterWeight = 10;

    std::string error;
};

bool parseHeaderTokens(const std::string& value,
                       std::unordered_map<std::string, std::string>& out,
                       std::string& error)
{
    std::size_t i = 0;
    while (i < value.size())
    {
        while (i < value.size() &&
               std::isspace(static_cast<unsigned char>(value[i])))
            ++i;
        if (i >= value.size())
            break;
        const std::size_t keyStart = i;
        while (i < value.size() && value[i] != '=' &&
               !std::isspace(static_cast<unsigned char>(value[i])))
            ++i;
        if (i >= value.size() || value[i] != '=')
        {
            error = "expected key=value";
            return false;
        }
        const std::string key = value.substr(keyStart, i - keyStart);
        ++i;
        std::string token;
        if (i < value.size() && value[i] == '"')
        {
            ++i;
            while (i < value.size() && value[i] != '"')
            {
                if (value[i] == '\\' && i + 1 < value.size())
                    ++i;
                token.push_back(value[i++]);
            }
            if (i >= value.size())
            {
                error = "unterminated quoted value";
                return false;
            }
            ++i;
        }
        else
        {
            const std::size_t tokenStart = i;
            while (i < value.size() &&
                   !std::isspace(static_cast<unsigned char>(value[i])))
                ++i;
            token = value.substr(tokenStart, i - tokenStart);
        }
        if (key.empty())
        {
            error = "empty directive key";
            return false;
        }
        out[key] = token;
    }
    return true;
}

ScriptFileHeader parseScriptFileHeader(const std::string& source)
{
    ScriptFileHeader header;
    std::size_t position = 0;
    while (position <= source.size())
    {
        const std::size_t lineEnd = source.find('\n', position);
        std::string line = source.substr(
            position, lineEnd == std::string::npos ? std::string::npos
                                                   : lineEnd - position);
        position = lineEnd == std::string::npos ? source.size() + 1 : lineEnd + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind("--", 0) != 0)
            continue;
        std::string body = trimCopy(line.substr(2));
        if (body.empty() || body.front() != '@')
            continue;
        body = trimCopy(body.substr(1));
        std::size_t split = 0;
        while (split < body.size() &&
               !std::isspace(static_cast<unsigned char>(body[split])))
            ++split;
        const std::string name = body.substr(0, split);
        const std::string value = trimCopy(body.substr(split));
        if (name == "bind")
        {
            header.bind = value.empty() ? "world" : value;
        }
        else if (name == "context")
        {
            header.hasContext = true;
            header.context = value;
        }
        else if (name == "capabilities" || name == "capability")
        {
            header.hasCapabilities = true;
            std::string list = value;
            for (char& c : list)
                if (c == ',')
                    c = ' ';
            std::size_t start = 0;
            while (start < list.size())
            {
                while (start < list.size() &&
                       std::isspace(static_cast<unsigned char>(list[start])))
                    ++start;
                const std::size_t end = list.find(' ', start);
                const std::string capability = list.substr(
                    start, end == std::string::npos ? std::string::npos
                                                    : end - start);
                if (!capability.empty())
                    header.capabilities.push_back(capability);
                start = end == std::string::npos ? list.size() : end + 1;
            }
        }
        else if (name == "disaster")
        {
            header.hasDisaster = true;
            std::unordered_map<std::string, std::string> tokens;
            std::string error;
            if (!parseHeaderTokens(value, tokens, error))
            {
                header.error = "@disaster: " + error;
                continue;
            }
            for (const auto& token : tokens)
            {
                const std::string& key = token.first;
                const std::string& text = token.second;
                if (key == "id")
                    header.disasterId = text;
                else if (key == "name")
                    header.disasterName = text;
                else if (key == "description")
                    header.disasterDescription = text;
                else if (key == "catalog")
                    header.disasterCatalog = text;
                else if (key == "duration_seconds")
                {
                    try
                    {
                        header.disasterDurationSeconds = std::stof(text);
                    }
                    catch (const std::exception&)
                    {
                        header.error = "@disaster: duration_seconds is not a number";
                    }
                }
                else if (key == "weight")
                {
                    try
                    {
                        header.disasterWeight = std::stoi(text);
                    }
                    catch (const std::exception&)
                    {
                        header.error = "@disaster: weight is not an integer";
                    }
                }
                else
                {
                    header.error = "@disaster: unknown field \"" + key + "\"";
                }
            }
        }
    }

    if (header.error.empty() && header.hasContext &&
        header.context != "server" && header.context != "client")
        header.error = "@context must be server or client";
    if (header.error.empty() && header.hasDisaster)
    {
        if (!validDirectiveId(header.disasterId))
            header.error = "@disaster: id is missing or not a valid id";
        else if (!header.disasterCatalog.empty() &&
                 !validDirectiveId(header.disasterCatalog))
            header.error = "@disaster: catalog is not a valid id";
        else if (header.disasterDurationSeconds < 5.0f ||
                 header.disasterDurationSeconds > 300.0f)
            header.error = "@disaster: duration_seconds must be 5..300";
        else if (header.disasterWeight < 1 || header.disasterWeight > 1000)
            header.error = "@disaster: weight must be 1..1000";
    }
    if (header.error.empty() && header.hasCapabilities)
    {
        std::sort(header.capabilities.begin(), header.capabilities.end());
        header.capabilities.erase(
            std::unique(header.capabilities.begin(), header.capabilities.end()),
            header.capabilities.end());
        if (header.capabilities.empty())
            header.error = "@capabilities: list is empty";
        else if (header.capabilities.size() > 64)
            header.error = "@capabilities: more than 64 entries";
    }
    return header;
}

std::string bindDirective(const std::string& source)
{
    return parseScriptFileHeader(source).bind;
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

// R-LUAU-GRAB-01: server-side actor hold. Actors are not physical entities,
// so the script phase pins them toward the holder anchor each tick; the
// generation check releases the hold on respawn.
struct HeldActor
{
    std::uint32_t actorId = 0;
    bool isNpc = false;
    std::uint32_t generation = 0;
    float distance = 2.0f;
    float strength = 0.0f; // pull-speed cap, m/s; 0 = owner default
    std::uint64_t lastHoldEventTick = 0;
};

struct InputOverride
{
    int attack = -1;
    int grab = -1;
    int interact = -1;
};

struct ScriptVolume
{
    std::uint32_t id = 0;
    glm::vec3 position{0.0f};
    glm::vec3 halfSize{1.0f};
    float radius = 0.0f;
    std::string tag;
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
    // External-file authoring state. The readable working/scripts directory is
    // flat, so a filename is the reconciliation key. `externalPollSeeded`
    // prevents a manifest-only script whose readable file was never observed
    // from being treated as a delete on the first poll.
    std::unordered_set<std::string> observedExternalFiles;
    bool externalPollSeeded = false;
    std::unordered_set<std::string> headerScripts;
    std::unordered_map<std::string, std::string> disasterByScript;
    std::unordered_map<std::string, std::string> rejectedExternalHashes;
    std::uint64_t lastBudgetEventTick = 0;
    std::uint64_t clock = 0;
    double clientSeconds = 0.0;
    const LuauScriptHost::ServerTickContext* tick = nullptr;
    LuauScriptHost::ServerTickContext lastTick;
    std::string projectOverride;
    std::unordered_map<std::uint32_t, bool> lastInteract;
    std::unordered_map<std::uint32_t, HeldPart> heldParts;
    std::unordered_map<std::uint32_t, HeldActor> heldActors;
    // Slice 4/5 snapshot caches (server role): rebuilt when the source data
    // changes; the network layer drains the dirty flags to broadcast.
    std::string clientProjectJson;
    std::string clientProjectRevision;
    bool clientProjectDirty = false;
    std::string interactionsJson;
    std::uint64_t interactionsRevision = 0;
    bool interactionsDirty = false;
    // Client role: remote (server-distributed) client project, applied via
    // applyRemoteClientProject instead of the local store poll.
    bool remoteActive = false;
    std::string remoteProjectId;
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> remoteDocs;
    std::unordered_map<std::uint32_t, float> scrollDelta;
    std::unordered_map<std::uint32_t, InputOverride> inputOverride;
    // Script-owned server interaction targets and trigger volumes. These are
    // host-owned because no replicated interaction/trigger owner exists yet;
    // prompts and environment presentation stay with their native owners.
    std::vector<ScriptVolume> interactions;
    std::vector<ScriptVolume> triggers;
    std::unordered_set<std::uint64_t> triggerContacts;
    std::uint32_t nextVolumeId = 1;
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
    std::vector<int> roundPhaseFns;
    std::vector<int> rewardKillFns;
    std::vector<int> combatHitFns;
    std::vector<int> interactionFns;
    std::vector<int> triggerTouchFns;
    std::vector<int> triggerLeaveFns;
    std::uint32_t eventSerial = 0;

    bool started = false;
    bool finished = false;
    bool failed = false;
    int pendingWaitTicks = 1;
    std::uint64_t wakeTick = 0;
    std::uint64_t activatedMs = 0;
    std::uint64_t lastForceLogTick = 0;
    bool pendingFirstEffect = false;

    std::size_t memoryUsed = 0;
    std::size_t memoryMax = kScriptMemoryCap;
    std::uint64_t safepoints = 0;
    std::uint64_t safepointMax = kScriptSafepointCap;

    // Parts this script created. The host removes leftovers when the script
    // stops, unregisters, or is deleted, so a broken or deleted script cannot
    // orphan replicated bodies.
    std::vector<std::uint32_t> ownedParts;
};

thread_local ScriptRuntime* t_runtime = nullptr;
thread_local Script* t_script = nullptr;

void releaseHold(ScriptRuntime& runtime, std::uint32_t playerId);
void releaseAllHolds(ScriptRuntime& runtime);
void releaseActorHold(ScriptRuntime& runtime, std::uint32_t playerId);
void rebuildClientProjectSnapshot(ScriptRuntime& runtime);
void rebuildInteractionsSnapshot(ScriptRuntime& runtime);
void markInteractionsDirty(ScriptRuntime& runtime);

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

// Defined after gLastRoundPhase. Every server-script effect carries the current
// round identity so a spawn/damage/cleanup joins to the round and disaster
// without a second logger.
json roundCorrelationFields();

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
    const json correlation = roundCorrelationFields();
    for (auto it = correlation.begin(); it != correlation.end(); ++it)
        if (!fields.contains(it.key()))
            fields[it.key()] = it.value();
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

// Read a nested `{x=,y=,z=}` field, falling back to flat x/y/z keys.
glm::vec3 fieldVec3Table(lua_State* L, int index, const char* name,
                         glm::vec3 fallback)
{
    if (!lua_istable(L, index))
        return fallback;
    lua_getfield(L, index, name);
    glm::vec3 value = fallback;
    if (lua_istable(L, -1))
    {
        value.x = static_cast<float>(fieldNumber(L, -1, "x", fallback.x));
        value.y = static_cast<float>(fieldNumber(L, -1, "y", fallback.y));
        value.z = static_cast<float>(fieldNumber(L, -1, "z", fallback.z));
    }
    lua_pop(L, 1);
    return value;
}

// Accept either `{position={x,y,z}}` or flat `{x,y,z}` on the spec table.
glm::vec3 specPosition(lua_State* L, int index, glm::vec3 fallback)
{
    return fieldVec3Table(L, index, "position", fieldVec3(L, index, "x", "y",
                                                         "z", fallback));
}

// Accept a spec table at `index` or three positional numbers starting there.
glm::vec3 positionArg(lua_State* L, int index, glm::vec3 fallback)
{
    if (lua_istable(L, index))
        return specPosition(L, index, fallback);
    return glm::vec3(
        static_cast<float>(luaL_optnumber(L, index, fallback.x)),
        static_cast<float>(luaL_optnumber(L, index + 1, fallback.y)),
        static_cast<float>(luaL_optnumber(L, index + 2, fallback.z)));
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

LuauScriptHost::RoundPhaseContext gLastRoundPhase;
std::vector<LuauScriptHost::RoundPhaseContext> gPendingRoundPhases;
std::uint32_t gScriptSoundSerial = 0;

json roundCorrelationFields()
{
    if (gLastRoundPhase.phase.empty())
        return json::object();
    return json{{"round", gLastRoundPhase.round},
                {"seed", gLastRoundPhase.seed},
                {"disaster_id", gLastRoundPhase.disasterId}};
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

// ── RPG profile capability ─────────────────────────────────────────────
// Read the server-accepted session profile. The profile store owns
// persistence and atomic revisions; a script cannot set arbitrary balances.

int api_profile_get(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "profile.get") ||
        !requireCapability(*script, "profile.get"))
        return 0;
    const lua_Integer requested = luaL_checkinteger(L, 1);
    if (requested <= 0)
    {
        lua_pushnil(L);
        return 1;
    }
    const std::string world = MimitaNet::getServerMapId();
    const auto profiles = RpgProfileStore::instance().sessionProfiles(world);
    for (const auto& entry : profiles)
    {
        if (static_cast<lua_Integer>(entry.first) != requested)
            continue;
        const RpgProfileState& profile = entry.second;
        lua_newtable(L);
        lua_pushinteger(L, static_cast<lua_Integer>(profile.gold));
        lua_setfield(L, -2, "gold");
        lua_pushinteger(L, static_cast<lua_Integer>(profile.xp));
        lua_setfield(L, -2, "xp");
        lua_pushinteger(L, static_cast<lua_Integer>(profile.playtimeTicks));
        lua_setfield(L, -2, "playtime_ticks");
        lua_pushinteger(L, static_cast<lua_Integer>(profile.revision));
        lua_setfield(L, -2, "revision");
        lua_newtable(L);
        for (const auto& item : profile.items)
        {
            lua_pushinteger(L, static_cast<lua_Integer>(item.second));
            lua_setfield(L, -2, item.first.c_str());
        }
        lua_setfield(L, -2, "items");
        emitEffect(*script, "luau.profile.read",
                   {{"player_id", static_cast<int>(requested)},
                    {"revision", static_cast<std::uint64_t>(profile.revision)},
                    {"gold", static_cast<std::int64_t>(profile.gold)},
                    {"xp", static_cast<std::int64_t>(profile.xp)}});
        return 1;
    }
    lua_pushnil(L);
    return 1;
}

// Audited grant used by server-confirmed rewards. `reason` and
// `source_event_id` tie the change to the reward chain the audit checks.
int api_profile_grant(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "profile.grant") ||
        !requireCapability(*script, "profile.grant"))
        return 0;
    const lua_Integer requested = luaL_checkinteger(L, 1);
    const lua_Integer gold = luaL_checkinteger(L, 2);
    const lua_Integer xp = luaL_checkinteger(L, 3);
    const char* reasonText = luaL_checkstring(L, 4);
    const lua_Integer sourceEvent = luaL_optinteger(L, 5, 0);
    const std::string reason =
        reasonText ? std::string(reasonText).substr(0, 200) : std::string();
    if (requested <= 0 || gold < 0 || xp < 0 || reason.empty() || sourceEvent <= 0)
    {
        emitEffect(*script, "luau.profile.grant.rejected",
                   {{"player_id", static_cast<int>(requested)},
                    {"reason", "invalid-arguments"}});
        lua_pushboolean(L, 0);
        return 1;
    }
    const std::string world = MimitaNet::getServerMapId();
    auto& store = RpgProfileStore::instance();
    const auto profiles = store.sessionProfiles(world);
    RpgProfileState next;
    bool found = false;
    for (const auto& entry : profiles)
    {
        if (static_cast<lua_Integer>(entry.first) != requested)
            continue;
        next = entry.second;
        found = true;
        break;
    }
    if (!found)
    {
        emitEffect(*script, "luau.profile.grant.rejected",
                   {{"player_id", static_cast<int>(requested)},
                    {"reason", "profile-not-loaded"}});
        lua_pushboolean(L, 0);
        return 1;
    }
    next.gold += static_cast<std::int64_t>(gold);
    next.xp += static_cast<std::int64_t>(xp);
    ++next.revision;
    if (!store.storeSessionProfile(world, static_cast<std::uint32_t>(requested),
                                   next))
    {
        emitEffect(*script, "luau.profile.grant.rejected",
                   {{"player_id", static_cast<int>(requested)},
                    {"reason", "store-rejected"}});
        lua_pushboolean(L, 0);
        return 1;
    }
    emitEffect(*script, "luau.profile.grant",
               {{"player_id", static_cast<int>(requested)},
                {"gold", static_cast<std::int64_t>(gold)},
                {"xp", static_cast<std::int64_t>(xp)},
                {"reason", reason},
                {"source_event_id", static_cast<std::int64_t>(sourceEvent)},
                {"profile_revision", static_cast<std::uint64_t>(next.revision)}});
    lua_pushboolean(L, 1);
    return 1;
}

// Resolve the persistent accepted-profile identity for a session player
// from the authoritative server player record. The store re-validates the
// key; a temporary session id is never used as a filename.
bool profileAccountKey(lua_Integer requested, std::string& accountKey)
{
    Players* players = activePlayers();
    if (!players) return false;
    const auto player = players->find(static_cast<std::uint32_t>(requested));
    if (player == players->end()) return false;
    accountKey = RpgProfileStore::acceptedAccountKey(player->second.accountId,
                                                     player->second.name);
    return !accountKey.empty();
}

bool sessionProfileFor(const std::string& world, lua_Integer requested,
                       RpgProfileState& profile)
{
    for (const auto& entry : RpgProfileStore::instance().sessionProfiles(world))
    {
        if (static_cast<lua_Integer>(entry.first) != requested) continue;
        profile = entry.second;
        return true;
    }
    return false;
}

// Queue a durable save of the server-accepted session profile
// (profiles-server namespace) on the store worker. Returns the operation
// id (0 when rejected); completion arrives as luau.profile.save.complete.
int api_profile_save(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "profile.save") ||
        !requireCapability(*script, "profile.save"))
        return 0;
    const lua_Integer requested = luaL_checkinteger(L, 1);
    const std::string world = MimitaNet::getServerMapId();
    auto reject = [&](const char* reason) {
        emitEffect(*script, "luau.profile.save.rejected",
                   {{"player_id", static_cast<int>(requested)},
                    {"reason", reason}});
        lua_pushinteger(L, 0);
        return 1;
    };
    if (requested <= 0) return reject("invalid-player");
    RpgProfileState profile;
    if (!sessionProfileFor(world, requested, profile))
        return reject("profile-not-loaded");
    std::string accountKey;
    if (!profileAccountKey(requested, accountKey))
        return reject("identity-not-bound");
    auto& store = RpgProfileStore::instance();
    const std::uint64_t operation =
        store.enqueueSessionSave(world, static_cast<std::uint32_t>(requested),
                                 accountKey);
    if (operation == 0)
    {
        RpgProfileState current;
        return reject(sessionProfileFor(world, requested, current)
                          ? "queue-full" : "profile-not-loaded");
    }
    emitEffect(*script, "luau.profile.save.queued",
               {{"player_id", static_cast<int>(requested)},
                {"operation_id", static_cast<std::uint64_t>(operation)},
                {"revision", static_cast<std::uint64_t>(profile.revision)},
                {"queue_depth", static_cast<std::uint64_t>(store.pendingCount())},
                {"path", store.acceptedProfilePath(world, accountKey)}});
    lua_pushinteger(L, static_cast<lua_Integer>(operation));
    return 1;
}

// Queue a load of the server-accepted profile into the bound session.
// Completion arrives as luau.profile.load.complete with applied=true and
// a monotonic revision; a superseded load fails loudly.
int api_profile_load(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "profile.load") ||
        !requireCapability(*script, "profile.load"))
        return 0;
    const lua_Integer requested = luaL_checkinteger(L, 1);
    const std::string world = MimitaNet::getServerMapId();
    auto reject = [&](const char* reason) {
        emitEffect(*script, "luau.profile.load.rejected",
                   {{"player_id", static_cast<int>(requested)},
                    {"reason", reason}});
        lua_pushinteger(L, 0);
        return 1;
    };
    if (requested <= 0) return reject("invalid-player");
    std::string accountKey;
    if (!profileAccountKey(requested, accountKey))
        return reject("identity-not-bound");
    auto& store = RpgProfileStore::instance();
    RpgProfileState profile;
    const bool loaded = sessionProfileFor(world, requested, profile);
    const std::uint64_t operation =
        store.enqueueSessionLoad(world, static_cast<std::uint32_t>(requested),
                                 accountKey);
    if (operation == 0) return reject("queue-full");
    emitEffect(*script, "luau.profile.load.queued",
               {{"player_id", static_cast<int>(requested)},
                {"operation_id", static_cast<std::uint64_t>(operation)},
                {"revision", loaded ? static_cast<std::uint64_t>(profile.revision)
                                    : std::uint64_t{0}},
                {"queue_depth", static_cast<std::uint64_t>(store.pendingCount())},
                {"path", store.acceptedProfilePath(world, accountKey)}});
    lua_pushinteger(L, static_cast<lua_Integer>(operation));
    return 1;
}

// ── RPG reward capability ──────────────────────────────────────────────
// Read the same per-victim damage ledger that pays R-REWARD-SHARE-01. The
// ledger stays owned by server-gamemode.cpp; this is a read-only projection.

int api_reward_get_share(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "reward.get_share") ||
        !requireCapability(*script, "reward.get_share"))
        return 0;
    const lua_Integer victim = luaL_checkinteger(L, 1);
    const lua_Integer player = luaL_checkinteger(L, 2);
    if (victim <= 0 || player <= 0)
    {
        lua_pushnil(L);
        return 1;
    }
    const MimitaNet::ServerNpcRewardShareView view = MimitaNet::serverNpcRewardShare(
        static_cast<std::uint32_t>(victim),
        static_cast<std::uint32_t>(player));
    const double fraction = view.totalDamage > 0
        ? static_cast<double>(view.damage) / static_cast<double>(view.totalDamage)
        : 0.0;
    lua_newtable(L);
    lua_pushboolean(L, view.found);
    lua_setfield(L, -2, "found");
    lua_pushboolean(L, view.paid);
    lua_setfield(L, -2, "paid");
    lua_pushinteger(L, static_cast<lua_Integer>(view.damage));
    lua_setfield(L, -2, "damage");
    lua_pushinteger(L, static_cast<lua_Integer>(view.totalDamage));
    lua_setfield(L, -2, "total_damage");
    lua_pushnumber(L, fraction);
    lua_setfield(L, -2, "fraction");
    emitEffect(*script, "luau.reward.share",
               json{{"victim", static_cast<int>(victim)},
                    {"player_id", static_cast<int>(player)},
                    {"found", view.found},
                    {"paid", view.paid},
                    {"damage", view.damage},
                    {"total_damage", view.totalDamage},
                    {"fraction", fraction}});
    return 1;
}

// ── RPG shop capabilities ──────────────────────────────────────────────
// The catalog and the transaction stay owned by RpgShop/RpgProfileStore; a
// script only selects an authored offer. Purchase reuses the one server shop
// handler so the result packet, broadcast, and idempotency are unchanged.

int api_shop_offers(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "shop.offers") ||
        !requireCapability(*script, "shop.offers"))
        return 0;
    RpgShop& shop = RpgShop::instance();
    if (shop.offers().empty())
        shop.load();
    lua_newtable(L);
    int index = 1;
    for (const RpgShopOffer& offer : shop.offers())
    {
        lua_newtable(L);
        lua_pushstring(L, offer.id.c_str());
        lua_setfield(L, -2, "id");
        lua_pushstring(L, offer.name.c_str());
        lua_setfield(L, -2, "name");
        lua_pushstring(L, offer.description.c_str());
        lua_setfield(L, -2, "description");
        lua_pushstring(L, offer.item.c_str());
        lua_setfield(L, -2, "item");
        lua_pushstring(L, offer.kind.c_str());
        lua_setfield(L, -2, "kind");
        lua_pushinteger(L, static_cast<lua_Integer>(offer.cost));
        lua_setfield(L, -2, "cost");
        lua_pushboolean(L, offer.starter);
        lua_setfield(L, -2, "starter");
        lua_rawseti(L, -2, index++);
    }
    emitEffect(*script, "luau.shop.offers",
               json{{"count", static_cast<int>(shop.offers().size())}});
    return 1;
}

int api_shop_purchase(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "shop.purchase") ||
        !requireCapability(*script, "shop.purchase"))
        return 0;
    const lua_Integer playerId = luaL_checkinteger(L, 1);
    const char* offerId = luaL_checkstring(L, 2);
    Players* players = activePlayers();
    if (!players || playerId <= 0 || !offerId)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    const auto player = players->find(static_cast<std::uint32_t>(playerId));
    if (player == players->end())
    {
        emitEffect(*script, "luau.shop.purchase.rejected",
                   json{{"player_id", static_cast<int>(playerId)},
                        {"offer", offerId},
                        {"reason", "player-not-found"}});
        lua_pushboolean(L, 0);
        return 1;
    }
    // Server-initiated ids live in the high half so a client request id can
    // never replay a script purchase decision (and vice versa).
    static std::uint32_t requestSerial = 0x80000000u;
    MimitaNet::RpgShopRequestPacket request{};
    request.header.type = MimitaNet::PACKET_SHOP_REQUEST;
    request.header.playerId = static_cast<std::uint32_t>(playerId);
    request.header.tick = activeTick();
    request.requestId = ++requestSerial;
    std::strncpy(request.offerId, offerId, sizeof(request.offerId) - 1);
    MimitaNet::handleShopRequest(activeSocket(),
        reinterpret_cast<const char*>(&request), static_cast<int>(sizeof(request)),
        *players, activeTick(), activePacketsOut());
    emitEffect(*script, "luau.shop.purchase",
               json{{"player_id", static_cast<int>(playerId)},
                    {"offer", offerId},
                    {"request_id", request.requestId}});
    lua_pushboolean(L, 1);
    return 1;
}

// ── Client presentation capabilities ───────────────────────────────────
// These change local presentation only; they never touch damage or profile
// authority. Every effect uses the one EffectPartSystem owner.

int api_effect_spawn(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireClient(*script, "effect.spawn") ||
        !requireCapability(*script, "effect.spawn"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    EffectPart effect;
    effect.position = specPosition(L, 1, glm::vec3(0.0f));
    effect.color = fieldVec3Table(L, 1, "color", glm::vec3(1.0f));
    effect.endColor = fieldVec3Table(L, 1, "end_color", effect.color);
    effect.useEndColor = fieldBool(L, 1, "use_end_color", false);
    effect.velocity = fieldVec3Table(L, 1, "velocity", glm::vec3(0.0f));
    effect.normal = fieldVec3Table(L, 1, "normal", glm::vec3(0.0f, 0.0f, 1.0f));
    effect.halfSize = fieldVec3Table(L, 1, "half_size", glm::vec3(0.1f));
    effect.lifetime = static_cast<float>(fieldNumber(L, 1, "lifetime", 1.0));
    effect.maxLifetime = static_cast<float>(
        fieldNumber(L, 1, "max_lifetime", effect.lifetime));
    if (effect.maxLifetime <= 0.0f)
        effect.maxLifetime = 0.05f;
    effect.scale = static_cast<float>(fieldNumber(L, 1, "scale", 1.0));
    effect.endScale = static_cast<float>(
        fieldNumber(L, 1, "end_scale", effect.scale));
    effect.alpha = static_cast<float>(fieldNumber(L, 1, "alpha", 1.0));
    effect.endAlpha = static_cast<float>(
        fieldNumber(L, 1, "end_alpha", effect.alpha));
    effect.useEndAlpha = fieldBool(L, 1, "use_end_alpha", false);
    effect.thickness = static_cast<float>(fieldNumber(L, 1, "thickness", 0.0));
    effect.endThickness = static_cast<float>(
        fieldNumber(L, 1, "end_thickness", effect.thickness));
    effect.gravity = static_cast<float>(fieldNumber(L, 1, "gravity", 0.0));
    effect.drag = static_cast<float>(fieldNumber(L, 1, "drag", 0.0));
    effect.beam = fieldBool(L, 1, "beam", false);
    effect.box = fieldBool(L, 1, "box", false);
    effect.modelNormalize = fieldBool(L, 1, "model_normalize", false);
    effect.label = fieldString(L, 1, "label", "luau_effect").substr(0, 64);
    effect.replayType = fieldString(L, 1, "replay_type", "effect").substr(0, 64);
    effect.texturePath = fieldString(L, 1, "texture", "").substr(0, 260);
    effect.modelPath = fieldString(L, 1, "model", "").substr(0, 260);
    effect.materialName = fieldString(L, 1, "material", "").substr(0, 64);
    effect.sourceActorId = fieldString(L, 1, "source_actor", "").substr(0, 64);
    effect.targetActorId = fieldString(L, 1, "target_actor", "").substr(0, 64);
    EffectPartSystem::instance().spawn(effect);
    emitEffect(*script, "luau.effect.spawn",
               json{{"label", effect.label},
                    {"replay_type", effect.replayType},
                    {"x", effect.position.x},
                    {"y", effect.position.y},
                    {"z", effect.position.z},
                    {"lifetime", effect.maxLifetime}});
    return 0;
}

int api_ui_damage_number(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireClient(*script, "ui.damage_number") ||
        !requireCapability(*script, "ui.damage_number"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    const glm::vec3 position = specPosition(L, 1, glm::vec3(0.0f));
    const std::string victim =
        fieldString(L, 1, "victim", "").substr(0, 64);
    const int damage = static_cast<int>(fieldNumber(L, 1, "damage", 0.0));
    const bool percent = fieldBool(L, 1, "percent", false);
    EffectPartSystem::instance().spawnDamage(position, victim, damage, percent);
    emitEffect(*script, "luau.client.presentation",
               json{{"kind", "ui.damage_number"},
                    {"victim", victim},
                    {"damage", damage},
                    {"percent", percent},
                    {"x", position.x}, {"y", position.y}, {"z", position.z}});
    return 0;
}

int api_camera_shake(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireClient(*script, "camera.shake") ||
        !requireCapability(*script, "camera.shake"))
        return 0;
    const double pitch = luaL_optnumber(L, 1, 0.0);
    const double yaw = luaL_optnumber(L, 2, 0.0);
    if (Camera* camera = ::mimita::game::cameraPtr())
        camera->addPunch(static_cast<float>(pitch), static_cast<float>(yaw));
    emitEffect(*script, "luau.client.presentation",
               json{{"kind", "camera.shake"}, {"pitch", pitch}, {"yaw", yaw}});
    return 0;
}

// ── Server world-authoring capabilities ────────────────────────────────
// NPC, interaction, trigger, environment, and spawn operations dispatch to the
// existing owners. Interaction/trigger registration is host-owned because no
// replicated interaction/trigger owner exists yet; the authored map stays the
// owner of prompts and volumes that already exist there.

NpcSystem* activeNpcSystem()
{
    return (t_runtime && t_runtime->tick && t_runtime->tick->npcSystem)
        ? static_cast<NpcSystem*>(t_runtime->tick->npcSystem) : nullptr;
}

Npc* findNpcById(std::uint32_t id)
{
    NpcSystem* system = activeNpcSystem();
    if (!system)
        return nullptr;
    for (Npc& npc : system->all())
        if (npc.id == id)
            return &npc;
    return nullptr;
}

bool volumeContains(const ScriptVolume& volume, const glm::vec3& point)
{
    if (volume.radius > 0.0f)
    {
        const glm::vec3 delta = point - volume.position;
        return glm::dot(delta, delta) <= volume.radius * volume.radius;
    }
    const glm::vec3 delta = glm::abs(point - volume.position);
    return delta.x <= volume.halfSize.x && delta.y <= volume.halfSize.y &&
           delta.z <= volume.halfSize.z;
}

ScriptVolume volumeFromSpec(lua_State* L, int index)
{
    ScriptVolume volume;
    volume.position = specPosition(L, index, glm::vec3(0.0f));
    // Player-relative placement (same shape as entity.spawn_part): a
    // script that does not know the spawn point can anchor at the player.
    const double focus = fieldNumber(L, index, "player", 0.0);
    if (focus > 0.0)
    {
        if (Players* players = activePlayers())
        {
            const auto it = players->find(static_cast<std::uint32_t>(focus));
            if (it != players->end())
            {
                const double distance = fieldNumber(L, index, "distance", 2.5);
                const double height = fieldNumber(L, index, "height", 0.0);
                volume.position = it->second.pos +
                    playerForward(it->second) * static_cast<float>(distance) +
                    glm::vec3(0.0f, 0.0f, static_cast<float>(height));
            }
        }
    }
    volume.radius = static_cast<float>(fieldNumber(L, index, "radius", 0.0));
    volume.halfSize = fieldVec3Table(L, index, "half_size", glm::vec3(1.0f));
    if (volume.halfSize.x <= 0.0f) volume.halfSize.x = 1.0f;
    if (volume.halfSize.y <= 0.0f) volume.halfSize.y = 1.0f;
    if (volume.halfSize.z <= 0.0f) volume.halfSize.z = 1.0f;
    volume.tag = fieldString(L, index, "tag", "").substr(0, 64);
    return volume;
}

std::vector<std::string> fieldStringArray(lua_State* L, int index,
                                          const char* name, std::size_t cap)
{
    std::vector<std::string> values;
    if (!lua_istable(L, index))
        return values;
    lua_getfield(L, index, name);
    if (lua_istable(L, -1))
    {
        const int count = static_cast<int>(lua_objlen(L, -1));
        for (int i = 1; i <= count && values.size() < cap; ++i)
        {
            lua_rawgeti(L, -1, i);
            if (lua_isstring(L, -1))
                values.emplace_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    return values;
}

int api_actor_get_state(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.get_state") ||
        !requireCapability(*script, "actor.get_state"))
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(
        luaL_checkinteger(L, 1));
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    if (!players || !npcs)
        return 0;
    lua_newtable(L);
    lua_pushinteger(L, static_cast<lua_Integer>(id));
    lua_setfield(L, -2, "id");
    const auto player = players->find(id);
    if (player != players->end())
    {
        const MimitaNet::ServerPlayer& p = player->second;
        lua_pushstring(L, "player");
        lua_setfield(L, -2, "kind");
        lua_pushnumber(L, p.pos.x); lua_setfield(L, -2, "x");
        lua_pushnumber(L, p.pos.y); lua_setfield(L, -2, "y");
        lua_pushnumber(L, p.pos.z); lua_setfield(L, -2, "z");
        lua_pushboolean(L, !p.dead);
        lua_setfield(L, -2, "alive");
        lua_pushinteger(L, p.health); lua_setfield(L, -2, "health");
        lua_pushinteger(L, p.maxHealth); lua_setfield(L, -2, "max_health");
        lua_pushinteger(L, p.matchTeam); lua_setfield(L, -2, "team");
        return 1;
    }
    const auto npc = npcs->find(id);
    if (npc != npcs->end())
    {
        const MimitaNet::ServerNpc& n = npc->second;
        lua_pushstring(L, "npc");
        lua_setfield(L, -2, "kind");
        lua_pushnumber(L, n.pos.x); lua_setfield(L, -2, "x");
        lua_pushnumber(L, n.pos.y); lua_setfield(L, -2, "y");
        lua_pushnumber(L, n.pos.z); lua_setfield(L, -2, "z");
        lua_pushboolean(L, n.health > 0);
        lua_setfield(L, -2, "alive");
        lua_pushinteger(L, n.health); lua_setfield(L, -2, "health");
        lua_pushinteger(L, n.health); lua_setfield(L, -2, "max_health");
        lua_pushinteger(L, n.matchTeam); lua_setfield(L, -2, "team");
        lua_pushstring(L, n.name.c_str()); lua_setfield(L, -2, "name");
        return 1;
    }
    return 0;
}

int api_actor_spawn(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.spawn") ||
        !requireCapability(*script, "actor.spawn"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    NpcSystem* system = activeNpcSystem();
    if (!system)
    {
        lua_pushinteger(L, 0);
        return 1;
    }
    // A role is resolved through the same registry native disasters use. The
    // role owns the derived health/team/avatar/movement/starting loadout; the
    // caller can still override hp/loadout/weapon explicitly.
    const std::string roleId =
        fieldString(L, 1, "role",
                    fieldString(L, 1, "preset", "")).substr(0, 64);
    const MatchRoleDefinition* role = roleId.empty()
        ? nullptr : MatchRoleRegistry::instance().get(roleId);
    if (!roleId.empty() && !role)
    {
        emitEffect(*script, "luau.actor.spawn.rejected",
                   json{{"name", fieldString(L, 1, "name", "luau_npc")},
                        {"role", roleId},
                        {"reason", "unknown_role"}});
        lua_pushinteger(L, 0);
        return 1;
    }
    const std::uint32_t id = system->nextNpcId();
    const glm::vec3 position = specPosition(L, 1, glm::vec3(0.0f));
    const std::string name =
        fieldString(L, 1, "name", "luau_npc").substr(0, 64);
    const float difficulty = static_cast<float>(
        fieldNumber(L, 1, "difficulty", 1.0));
    system->spawnNpc(id, difficulty, position, name);
    Npc* npc = findNpcById(id);
    if (!npc)
    {
        lua_pushinteger(L, 0);
        return 1;
    }
    if (role)
    {
        if (!role->actorPresetId.empty())
            npc->actorPresetId = role->actorPresetId;
        if (!role->movementPreset.empty())
            npc->movementProfileId = role->movementPreset;
        if (!role->avatarName.empty())
        {
            npc->avatarName = role->avatarName;
            npc->avatarIsPlaceholder = false;
        }
        if (role->team >= 0)
            npc->body.matchTeam = role->team;
        if (role->health > 0)
        {
            npc->body.maxHp = role->health;
            npc->body.currentHp = role->health;
        }
    }
    const double explicitTeam = fieldNumber(L, 1, "team", -1.0);
    if (explicitTeam >= 0.0)
        npc->body.matchTeam = static_cast<int>(explicitTeam);
    const std::string behavior = fieldString(
        L, 1, "behavior", role ? role->behaviorProfile : "").substr(0, 64);
    if (!behavior.empty())
    {
        npc->behaviorProfileId = behavior;
        npc->behavior = resolveNpcBehavior(behavior);
        npcApplyBehaviorDifficulty(*npc);
    }
    const int hp = static_cast<int>(fieldNumber(L, 1, "hp", 0.0));
    if (hp > 0)
    {
        npc->body.maxHp = hp;
        npc->body.currentHp = hp;
    }
    const std::vector<std::string> loadout =
        fieldStringArray(L, 1, "loadout", 16);
    std::string starting =
        fieldString(L, 1, "weapon", "").substr(0, 64);
    if (starting.empty() && loadout.empty() && role &&
        !role->startingWeapon.empty())
        starting = role->startingWeapon;
    if (!loadout.empty() || !starting.empty())
        npcApplyLoadout(*npc, loadout, starting);
    MimitaNet::finalizeServerNpcSpawn(*npc,
                                      MimitaNet::ActorSpawnReason::NpcCreate);
    // finalize resolves the mode spawn profile and can overwrite a runtime
    // role. Re-apply the role's identity after the shared boundary so a Luau
    // disaster actor keeps its authored team/health/avatar/loadout.
    if (role)
    {
        if (role->team >= 0)
            npc->body.matchTeam = role->team;
        if (role->health > 0)
        {
            npc->body.maxHp = role->health;
            npc->body.currentHp = role->health;
        }
        if (!role->avatarName.empty())
        {
            npc->avatarName = role->avatarName;
            npc->avatarIsPlaceholder = false;
        }
        if (starting.empty() && loadout.empty() &&
            !role->startingWeapon.empty())
            npcApplyLoadout(*npc, {role->startingWeapon},
                            role->startingWeapon);
    }
    if (Npcs* npcs = activeNpcs())
        MimitaNet::admitServerNpc(*npcs, *npc, "luau.actor.spawn");
    emitEffect(*script, "luau.actor.spawn",
               json{{"actor", id},
                    {"name", name},
                    {"role", roleId},
                    {"behavior", behavior},
                    {"team", npc->body.matchTeam},
                    {"hp", npc->body.currentHp},
                    {"max_hp", npc->body.maxHp},
                    {"avatar", npc->avatarName},
                    {"x", position.x}, {"y", position.y}, {"z", position.z}});
    lua_pushinteger(L, static_cast<lua_Integer>(id));
    return 1;
}

int api_actor_remove(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.remove") ||
        !requireCapability(*script, "actor.remove"))
        return 0;
    const lua_Integer id = luaL_checkinteger(L, 1);
    if (id <= 0)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    NpcSystem* system = activeNpcSystem();
    Npcs* npcs = activeNpcs();
    bool removed = false;
    if (npcs && npcs->erase(static_cast<std::uint32_t>(id)) > 0)
        removed = true;
    if (system)
    {
        system->destroySelected({static_cast<std::uint32_t>(id)});
        removed = true;
    }
    emitEffect(*script, "luau.actor.remove",
               json{{"actor", static_cast<int>(id)}, {"removed", removed}});
    lua_pushboolean(L, removed);
    return 1;
}

int api_actor_heal(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.heal") ||
        !requireCapability(*script, "actor.heal"))
        return 0;
    const lua_Integer id = luaL_checkinteger(L, 1);
    const int amount = static_cast<int>(std::max(0.0, luaL_optnumber(L, 2, 0.0)));
    if (id <= 0 || amount <= 0)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    int healthAfter = -1;
    const char* kind = "none";
    if (Players* players = activePlayers())
    {
        const auto player = players->find(static_cast<std::uint32_t>(id));
        if (player != players->end() && !player->second.dead)
        {
            const int maxHp = std::max(1, player->second.maxHealth);
            player->second.health =
                std::min(maxHp, player->second.health + amount);
            healthAfter = player->second.health;
            kind = "player";
        }
    }
    if (healthAfter < 0)
    {
        Npc* npc = findNpcById(static_cast<std::uint32_t>(id));
        if (npc && npc->body.currentHp > 0)
        {
            const int maxHp = std::max(1, npc->body.maxHp);
            npc->body.currentHp = std::min(maxHp, npc->body.currentHp + amount);
            healthAfter = npc->body.currentHp;
            // Keep the replicated server record in step with the NPC body.
            if (Npcs* npcs = activeNpcs())
            {
                const auto synced = npcs->find(static_cast<std::uint32_t>(id));
                if (synced != npcs->end())
                    synced->second.health = healthAfter;
            }
            kind = "npc";
        }
    }
    emitEffect(*script, "luau.actor.heal",
               json{{"actor", static_cast<int>(id)},
                    {"kind", kind},
                    {"amount", amount},
                    {"health_after", healthAfter}});
    lua_pushboolean(L, healthAfter >= 0);
    if (healthAfter >= 0)
        lua_pushinteger(L, healthAfter);
    return healthAfter >= 0 ? 2 : 1;
}

int api_npc_set_behavior(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "npc.set_behavior") ||
        !requireCapability(*script, "npc.set_behavior"))
        return 0;
    const lua_Integer id = luaL_checkinteger(L, 1);
    const char* preset = luaL_checkstring(L, 2);
    Npc* npc = findNpcById(static_cast<std::uint32_t>(id));
    if (!npc || !preset)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    npc->behaviorProfileId = preset;
    npc->behavior = resolveNpcBehavior(preset);
    npcApplyBehaviorDifficulty(*npc);
    emitEffect(*script, "luau.npc.behavior",
               json{{"npc", static_cast<int>(id)}, {"preset", preset}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_npc_set_loadout(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "npc.set_loadout") ||
        !requireCapability(*script, "npc.set_loadout"))
        return 0;
    const lua_Integer id = luaL_checkinteger(L, 1);
    Npc* npc = findNpcById(static_cast<std::uint32_t>(id));
    if (!npc)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    std::vector<std::string> weapons;
    if (lua_istable(L, 2))
    {
        const int count = static_cast<int>(lua_objlen(L, 2));
        for (int i = 1; i <= count && weapons.size() < 16; ++i)
        {
            lua_rawgeti(L, 2, i);
            if (lua_isstring(L, -1))
                weapons.emplace_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    const std::string starting =
        lua_isstring(L, 3) ? lua_tostring(L, 3) : std::string();
    npcApplyLoadout(*npc, weapons, starting);
    emitEffect(*script, "luau.npc.loadout",
               json{{"npc", static_cast<int>(id)},
                    {"count", static_cast<int>(weapons.size())},
                    {"starting", starting}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_interaction_add(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "interaction.add") ||
        !requireCapability(*script, "interaction.add"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    ScriptVolume volume = volumeFromSpec(L, 1);
    volume.id = t_runtime->nextVolumeId++;
    t_runtime->interactions.push_back(volume);
    markInteractionsDirty(*t_runtime);
    emitEffect(*script, "luau.interaction.add",
               json{{"target", volume.id},
                    {"label", fieldString(L, 1, "label", "").substr(0, 64)},
                    {"x", volume.position.x}, {"y", volume.position.y},
                    {"z", volume.position.z},
                    {"radius", volume.radius}});
    lua_pushinteger(L, static_cast<lua_Integer>(volume.id));
    return 1;
}

int api_interaction_on_activate(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "interaction.on_activate") ||
        !requireCapability(*script, "interaction.on_activate"))
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->interactionFns.push_back(ref);
    return 0;
}

int api_trigger_add(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "trigger.add") ||
        !requireCapability(*script, "trigger.add"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    ScriptVolume volume = volumeFromSpec(L, 1);
    volume.id = t_runtime->nextVolumeId++;
    t_runtime->triggers.push_back(volume);
    emitEffect(*script, "luau.trigger.add",
               json{{"trigger", volume.id},
                    {"tag", volume.tag},
                    {"x", volume.position.x}, {"y", volume.position.y},
                    {"z", volume.position.z},
                    {"radius", volume.radius}});
    lua_pushinteger(L, static_cast<lua_Integer>(volume.id));
    return 1;
}

int api_trigger_on_touch(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "trigger.on_touch") ||
        !requireCapability(*script, "trigger.on_touch"))
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->triggerTouchFns.push_back(ref);
    return 0;
}

int api_trigger_on_leave(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "trigger.on_leave") ||
        !requireCapability(*script, "trigger.on_leave"))
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->triggerLeaveFns.push_back(ref);
    return 0;
}

int api_environment_set(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "environment.set") ||
        !requireCapability(*script, "environment.set"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    MapEnvironmentConfig& env =
        MapConfigRegistry::instance().environmentMutable();
    auto fieldBoolIfPresent = [&](const char* name, bool& out) {
        lua_getfield(L, 1, name);
        if (lua_isboolean(L, -1))
            out = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
    };
    auto fieldNumberIfPresent = [&](const char* name, float& out) {
        lua_getfield(L, 1, name);
        if (lua_isnumber(L, -1))
            out = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
    };
    fieldBoolIfPresent("present", env.present);
    fieldBoolIfPresent("fog", env.fogEnabled);
    fieldBoolIfPresent("rain", env.rainEnabled);
    fieldBoolIfPresent("day_night", env.dayNightEnabled);
    const glm::vec3 fogColor = fieldVec3Table(L, 1, "fog_color", env.fogColor);
    env.fogColor = fogColor;
    fieldNumberIfPresent("fog_start", env.fogStartM);
    fieldNumberIfPresent("fog_end", env.fogEndM);
    fieldNumberIfPresent("fog_density", env.fogDensity);
    env.ambientColor = fieldVec3Table(L, 1, "ambient_color", env.ambientColor);
    fieldNumberIfPresent("ambient_intensity", env.ambientIntensity);
    fieldNumberIfPresent("start_hour", env.startHour);
    fieldNumberIfPresent("cycle_seconds", env.cycleSeconds);
    MapConfigRegistry::instance().markChanged();
    Players* players = activePlayers();
    if (players && activeSocket() != INVALID_SOCKET)
        MimitaNet::serverBroadcastMapConfigSnapshot(activeSocket(), *players,
                                         activePacketsOut());
    emitEffect(*script, "luau.environment.set",
               json{{"fog", env.fogEnabled},
                    {"rain", env.rainEnabled},
                    {"day_night", env.dayNightEnabled},
                    {"ambient_intensity", env.ambientIntensity}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_world_set_spawn(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "world.set_spawn") ||
        !requireCapability(*script, "world.set_spawn"))
        return 0;
    const glm::vec3 position = positionArg(L, 1, glm::vec3(0.0f));
    MimitaNet::ServerGameOverrides& overrides = MimitaNet::serverGameOverrides();
    overrides.spawnOverrideEnabled = true;
    overrides.spawnOverridePosition = position;
    emitEffect(*script, "luau.world.spawn",
               json{{"x", position.x}, {"y", position.y}, {"z", position.z}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_world_return_to_spawn(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "world.return_to_spawn") ||
        !requireCapability(*script, "world.return_to_spawn"))
        return 0;
    const lua_Integer id = luaL_checkinteger(L, 1);
    Players* players = activePlayers();
    if (!players || id <= 0)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    const auto player = players->find(static_cast<std::uint32_t>(id));
    if (player == players->end())
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    const auto* world = (t_runtime && t_runtime->tick && t_runtime->tick->world)
        ? static_cast<const MimitaNet::HeadlessWorld*>(t_runtime->tick->world)
        : nullptr;
    glm::vec3 position = player->second.pos;
    float yaw = player->second.yaw;
    bool picked = world &&
        MimitaNet::serverPickSafeSpawn(world, player->second.id, position, yaw);
    if (!picked && MimitaNet::serverGameOverrides().spawnOverrideEnabled)
    {
        position = MimitaNet::serverGameOverrides().spawnOverridePosition;
        picked = true;
    }
    if (picked)
        MimitaNet::beginAuthoritativeTeleport(player->second, position, yaw,
                                              "luau.return_to_spawn", 60);
    emitEffect(*script, "luau.world.return_to_spawn",
               json{{"player_id", static_cast<int>(id)},
                    {"applied", picked},
                    {"x", position.x}, {"y", position.y}, {"z", position.z}});
    lua_pushboolean(L, picked);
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
        float rayNear = 0.0f;
        float rayFar = bestDistance;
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
            rayNear = std::max(rayNear, t1);
            rayFar = std::min(rayFar, t2);
            if (rayNear > rayFar) miss = true;
        }
        if (miss || rayNear < 0.0f || rayNear > bestDistance)
            continue;
        const glm::vec3 localPoint = localOrigin + localDirection * rayNear;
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
        consider("part", entity.id, origin + direction * rayNear, worldNormal, rayNear);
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
    bool attackHeld = player->second.input.attackPressed;
    bool grabHeld = player->second.input.grabHeld;
    bool interactHeld = player->second.input.interactHeld;
    bool attackPressed = player->second.attackPktsThisTick > 0;
    if (t_runtime)
    {
        const auto over = t_runtime->inputOverride.find(id);
        if (over != t_runtime->inputOverride.end())
        {
            if (over->second.attack >= 0)
            {
                attackHeld = over->second.attack != 0;
                attackPressed = attackHeld;
            }
            if (over->second.grab >= 0)
                grabHeld = over->second.grab != 0;
            if (over->second.interact >= 0)
                interactHeld = over->second.interact != 0;
        }
    }
    lua_newtable(L);
    lua_pushboolean(L, attackHeld); lua_setfield(L, -2, "attack_held");
    lua_pushboolean(L, grabHeld); lua_setfield(L, -2, "grab_held");
    lua_pushboolean(L, interactHeld); lua_setfield(L, -2, "interact_held");
    lua_pushboolean(L, attackPressed); lua_setfield(L, -2, "attack_pressed");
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
        script->ownedParts.push_back(id);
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
    script->ownedParts.erase(
        std::remove(script->ownedParts.begin(), script->ownedParts.end(), id),
        script->ownedParts.end());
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

int api_part_apply_force(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.apply_force") ||
        !requireCapability(*script, "part.apply_force"))
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(
        luaL_checkinteger(L, 1));
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(id);
    if (!entity)
        return 0;
    const glm::vec3 force(
        static_cast<float>(luaL_optnumber(L, 2, 0.0)),
        static_cast<float>(luaL_optnumber(L, 3, 0.0)),
        static_cast<float>(luaL_optnumber(L, 4, 0.0)));
    applyPhysicalEntityImpulse(*entity, force * (1.0f / 60.0f),
                               physicalEntityCenterOfMassWorld(*entity));
    // Steering calls this every tick. Keep evidence bounded: one sampled
    // event per script per second instead of one per body per tick.
    const std::uint32_t tick = activeTick();
    if (tick >= script->lastForceLogTick + 60)
    {
        script->lastForceLogTick = tick;
        emitEffect(*script, "luau.world.part_force",
                   json{{"part_id", id},
                        {"force", {force.x, force.y, force.z}},
                        {"tick", tick}});
    }
    lua_pushboolean(L, true);
    return 1;
}

int api_part_get_state(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.get_state") ||
        !requireCapability(*script, "part.get_state"))
        return 0;
    const std::uint32_t id = static_cast<std::uint32_t>(
        luaL_checkinteger(L, 1));
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(id);
    if (!entity)
        return 0;
    const glm::vec3 position(entity->transform[3]);
    lua_newtable(L);
    lua_pushinteger(L, static_cast<lua_Integer>(id));
    lua_setfield(L, -2, "id");
    lua_pushnumber(L, position.x); lua_setfield(L, -2, "x");
    lua_pushnumber(L, position.y); lua_setfield(L, -2, "y");
    lua_pushnumber(L, position.z); lua_setfield(L, -2, "z");
    lua_pushnumber(L, entity->velocity.x); lua_setfield(L, -2, "vx");
    lua_pushnumber(L, entity->velocity.y); lua_setfield(L, -2, "vy");
    lua_pushnumber(L, entity->velocity.z); lua_setfield(L, -2, "vz");
    lua_pushnumber(L, entity->mass); lua_setfield(L, -2, "mass");
    lua_pushboolean(L, entity->motion != PhysicalEntityMotion::Static);
    lua_setfield(L, -2, "alive");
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
    releaseActorHold(*t_runtime, playerId);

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

bool finishActorRelease(Script* script, std::uint32_t playerId,
                        const char* eventName, double throwSpeed);

int api_part_release(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "part.release") ||
        !requireCapability(*script, "part.release"))
        return 0;
    const std::uint32_t playerId = static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    if (!t_runtime)
        return 0;
    // Generic grab: releasing with an actor hold releases the actor (the
    // gravity-gun script pattern does not care which kind was held).
    if (t_runtime->heldActors.find(playerId) !=
            t_runtime->heldActors.end() &&
        t_runtime->heldParts.find(playerId) == t_runtime->heldParts.end())
    {
        const double actorThrow = lua_istable(L, 2)
            ? fieldNumber(L, 2, "throw_speed", 0.0) : 0.0;
        lua_pushboolean(
            L, finishActorRelease(script, playerId, "luau.actor.released",
                                  actorThrow));
        return 1;
    }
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

// ── World items (R-LUAU-ITEM-01) ──────────────────────────────────────
// One copy moves between the session profile and one world entity in the
// native drops owner. These bindings add no second inventory.

bool profileForPlayer(std::uint32_t playerId, RpgProfileState& out)
{
    const std::string world = MimitaNet::getServerMapId();
    for (const auto& entry :
         RpgProfileStore::instance().sessionProfiles(world))
    {
        if (entry.first == playerId)
        {
            out = entry.second;
            return true;
        }
    }
    return false;
}

int api_entity_spawn_item(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "entity.spawn_item") ||
        !requireCapability(*script, "entity.spawn_item"))
        return 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    const std::string itemId = fieldString(L, 1, "item_id", "").substr(0, 48);
    Players* players = activePlayers();
    glm::vec3 position = specPosition(L, 1, glm::vec3(0.0f, 0.0f, 3.0f));
    const double focus = fieldNumber(L, 1, "player", 0.0);
    if (focus > 0.0 && players)
    {
        const auto it = players->find(static_cast<std::uint32_t>(focus));
        if (it != players->end())
        {
            const double distance = fieldNumber(L, 1, "distance", 2.5);
            const double height = fieldNumber(L, 1, "height", 0.6);
            position = it->second.pos + playerForward(it->second)
                * static_cast<float>(distance)
                + glm::vec3(0.0f, 0.0f, static_cast<float>(height));
        }
    }
    const glm::vec3 velocity = fieldVec3Table(
        L, 1, "velocity", fieldVec3(L, 1, "vx", "vy", "vz", glm::vec3(0.0f)));
    const double lifetimeSeconds = fieldNumber(L, 1, "lifetime_seconds", 0.0);
    const std::uint64_t lifetimeMs = lifetimeSeconds > 0.0
        ? static_cast<std::uint64_t>(lifetimeSeconds * 1000.0) : 0;
    const std::uint32_t instanceId = MimitaNet::serverRpgSpawnWorldItem(
        itemId, position, velocity, lifetimeMs, activeTick());
    emitEffect(*script, instanceId != 0 ? "luau.item.spawned"
                                       : "luau.item.spawn.rejected",
               json{{"instance_id", instanceId},
                    {"item_id", itemId},
                    {"position", {position.x, position.y, position.z}},
                    {"reason", instanceId != 0 ? "" : "spawn-rejected"}});
    lua_pushinteger(L, static_cast<lua_Integer>(instanceId));
    return 1;
}

int api_entity_remove_item(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "entity.remove_item") ||
        !requireCapability(*script, "entity.remove_item"))
        return 0;
    const std::uint32_t instanceId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const bool removed = MimitaNet::serverRpgRemoveWorldItem(instanceId,
                                                              activeTick());
    emitEffect(*script, "luau.item.removed",
               json{{"instance_id", instanceId}, {"removed", removed}});
    lua_pushboolean(L, removed);
    return 1;
}

int api_item_pickup(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "item.pickup") ||
        !requireCapability(*script, "item.pickup"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const std::uint32_t instanceId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 2));
    Players* players = activePlayers();
    if (!players)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    std::string reason;
    std::string itemId;
    const bool applied = MimitaNet::serverRpgPickupWorldItem(
        playerId, instanceId, activeTick(), *players, reason, itemId);
    if (applied)
    {
        RpgProfileState profile;
        const bool loaded = profileForPlayer(playerId, profile);
        emitEffect(*script, "luau.item.pickup",
                   json{{"player_id", playerId},
                        {"instance_id", instanceId},
                        {"item_id", itemId},
                        {"profile_revision",
                         loaded ? static_cast<std::uint64_t>(profile.revision)
                                  : 0}});
        // A weapon-kind item picked up with equip intent is granted through
        // the weapon owner below (plain pickup never equips by itself).
        if (lua_istable(L, 3) && fieldBool(L, 3, "equip_weapon", false))
        {
            const WeaponDefinition* def =
                WeaponRegistry::instance().get(itemId);
            const auto pit = players->find(playerId);
            if (def && pit != players->end() &&
                MimitaNet::serverCommunityWeaponAllowed(pit->second,
                                                        def->id))
            {
                MimitaNet::ServerPlayer& player = pit->second;
                if (player.weaponRuntimes.find(def->id) ==
                    player.weaponRuntimes.end())
                {
                    MimitaNet::ServerPlayer::ServerWeaponRuntime fresh;
                    fresh.magazineAmmo = def->magazineSize;
                    fresh.reserveAmmo = initialReserveAmmoForDefinition(*def);
                    fresh.initialized = true;
                    player.weaponRuntimes[def->id] = fresh;
                }
                if (std::find(player.ownedWeaponIds.begin(),
                              player.ownedWeaponIds.end(), def->id) ==
                    player.ownedWeaponIds.end())
                    player.ownedWeaponIds.push_back(def->id);
                player.equippedWeaponId = def->id;
                player.equippedSlot = def->slot;
                emitEffect(*script, "luau.player.weapon_grant",
                           json{{"player_id", playerId},
                                {"weapon_id", def->id},
                                {"source", "pickup"}});
                emitEffect(*script, "luau.player.weapon_equip",
                           json{{"player_id", playerId},
                                {"weapon_id", def->id},
                                {"slot", def->slot},
                                {"source", "pickup"}});
            }
        }
    }
    else
    {
        emitEffect(*script, "luau.item.pickup.rejected",
                   json{{"player_id", playerId},
                        {"instance_id", instanceId},
                        {"reason", reason}});
    }
    lua_pushboolean(L, applied);
    return 1;
}

int api_item_drop(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "item.drop") ||
        !requireCapability(*script, "item.drop"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const std::string itemId =
        luaL_checkstring(L, 1 + 1) ? lua_tostring(L, 2) : std::string();
    Players* players = activePlayers();
    if (!players)
        return 0;
    const auto pit = players->find(playerId);
    if (pit == players->end())
    {
        emitEffect(*script, "luau.item.dropped",
                   json{{"player_id", playerId},
                        {"item_id", itemId},
                        {"instance_id", 0},
                        {"reason", "invalid-player"}});
        lua_pushinteger(L, 0);
        return 1;
    }
    glm::vec3 position = pit->second.pos + glm::vec3(0.0f, 0.0f, 0.6f);
    if (lua_istable(L, 3))
        position = specPosition(L, 3, position);
    std::uint32_t instanceId = 0;
    const bool applied = MimitaNet::serverRpgDropItemEx(
        playerId, itemId, position, activeTick(), activeSocket(), *players,
        activePacketsOut(), instanceId);
    RpgProfileState profile;
    const bool loaded = profileForPlayer(playerId, profile);
    emitEffect(*script, "luau.item.dropped",
               json{{"player_id", playerId},
                    {"item_id", itemId},
                    {"instance_id", instanceId},
                    {"position", {position.x, position.y, position.z}},
                    {"profile_revision",
                     loaded ? static_cast<std::uint64_t>(profile.revision) : 0},
                    {"reason", applied ? "" : "drop-rejected"}});
    lua_pushinteger(L, static_cast<lua_Integer>(instanceId));
    return 1;
}

int api_profile_has_item(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "profile.has_item") ||
        !requireCapability(*script, "profile.has_item"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const char* itemText = luaL_checkstring(L, 2);
    RpgProfileState profile;
    std::int64_t count = 0;
    if (profileForPlayer(playerId, profile) && itemText)
    {
        const auto it = profile.items.find(itemText);
        if (it != profile.items.end())
            count = it->second;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(count));
    return 1;
}

int api_profile_items(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "profile.items") ||
        !requireCapability(*script, "profile.items"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    RpgProfileState profile;
    if (!profileForPlayer(playerId, profile))
    {
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    for (const auto& item : profile.items)
    {
        lua_pushinteger(L, static_cast<lua_Integer>(item.second));
        lua_setfield(L, -2, item.first.c_str());
    }
    return 1;
}

// ── Player weapons (R-LUAU-WEAPON-01) ─────────────────────────────────
// Grant/equip write the same ServerPlayer fields spawn init and native
// input equip write. Attack stays with server-attack.cpp.

MimitaNet::ServerPlayer* weaponPlayer(std::uint32_t playerId)
{
    Players* players = activePlayers();
    if (!players)
        return nullptr;
    const auto it = players->find(playerId);
    return it != players->end() ? &it->second : nullptr;
}

void emitWeaponRejected(Script& script, std::uint32_t playerId,
                        const std::string& weaponId, const char* reason)
{
    emitEffect(script, "luau.player.weapon_rejected",
               json{{"player_id", playerId},
                    {"weapon_id", weaponId},
                    {"reason", reason}});
}

int api_player_grant_weapon(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "player.grant_weapon") ||
        !requireCapability(*script, "player.grant_weapon"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const char* weaponText = luaL_checkstring(L, 2);
    const std::string weaponId = weaponText ? weaponText : std::string();
    MimitaNet::ServerPlayer* player = weaponPlayer(playerId);
    const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
    if (!player || !def)
    {
        emitWeaponRejected(*script, playerId, weaponId,
                           !player ? "invalid-player" : "unknown-weapon");
        lua_pushboolean(L, 0);
        return 1;
    }
    if (!MimitaNet::serverCommunityWeaponAllowed(*player, def->id))
    {
        emitWeaponRejected(*script, playerId, weaponId, "weapon-set");
        lua_pushboolean(L, 0);
        return 1;
    }
    const auto existing = player->weaponRuntimes.find(def->id);
    if (existing == player->weaponRuntimes.end() ||
        !existing->second.initialized)
    {
        MimitaNet::ServerPlayer::ServerWeaponRuntime fresh;
        fresh.magazineAmmo = def->magazineSize;
        fresh.reserveAmmo = initialReserveAmmoForDefinition(*def);
        if (lua_istable(L, 3))
        {
            const double ammo = fieldNumber(L, 3, "ammo", -1.0);
            const double reserve = fieldNumber(L, 3, "reserve_ammo", -1.0);
            if (ammo >= 0.0)
                fresh.magazineAmmo = static_cast<int>(ammo);
            if (reserve >= 0.0)
                fresh.reserveAmmo = static_cast<int>(reserve);
        }
        fresh.nextAllowedFireTick = 0;
        fresh.reloading = false;
        fresh.reloadCompleteTick = 0;
        fresh.stateRevision = 0;
        fresh.initialized = true;
        player->weaponRuntimes[def->id] = fresh;
    }
    if (std::find(player->ownedWeaponIds.begin(),
                  player->ownedWeaponIds.end(), def->id) ==
        player->ownedWeaponIds.end())
        player->ownedWeaponIds.push_back(def->id);
    emitEffect(*script, "luau.player.weapon_grant",
               json{{"player_id", playerId},
                    {"weapon_id", def->id},
                    {"slot", def->slot},
                    {"magazine", def->magazineSize}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_player_equip_weapon(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "player.equip_weapon") ||
        !requireCapability(*script, "player.equip_weapon"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const char* weaponText = luaL_checkstring(L, 2);
    const std::string weaponId = weaponText ? weaponText : std::string();
    MimitaNet::ServerPlayer* player = weaponPlayer(playerId);
    const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
    if (!player || !def)
    {
        emitWeaponRejected(*script, playerId, weaponId,
                           !player ? "invalid-player" : "unknown-weapon");
        lua_pushboolean(L, 0);
        return 1;
    }
    const auto runtime = player->weaponRuntimes.find(def->id);
    if (runtime == player->weaponRuntimes.end() ||
        !runtime->second.initialized)
    {
        emitWeaponRejected(*script, playerId, weaponId, "not-granted");
        lua_pushboolean(L, 0);
        return 1;
    }
    if (!MimitaNet::serverCommunityWeaponAllowed(*player, def->id))
    {
        emitWeaponRejected(*script, playerId, weaponId, "weapon-set");
        lua_pushboolean(L, 0);
        return 1;
    }
    player->equippedWeaponId = def->id;
    player->equippedSlot = def->slot;
    emitEffect(*script, "luau.player.weapon_equip",
               json{{"player_id", playerId},
                    {"weapon_id", def->id},
                    {"slot", def->slot}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_player_unequip_weapon(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "player.unequip_weapon") ||
        !requireCapability(*script, "player.unequip_weapon"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    MimitaNet::ServerPlayer* player = weaponPlayer(playerId);
    if (!player)
    {
        emitWeaponRejected(*script, playerId, "", "invalid-player");
        lua_pushboolean(L, 0);
        return 1;
    }
    const std::string previous = player->equippedWeaponId;
    player->equippedWeaponId.clear();
    player->equippedSlot = 0;
    emitEffect(*script, "luau.player.weapon_unequip",
               json{{"player_id", playerId}, {"weapon_id", previous}});
    lua_pushboolean(L, 1);
    return 1;
}

int api_player_weapon_state(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "player.weapon_state") ||
        !requireCapability(*script, "player.weapon_state"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    MimitaNet::ServerPlayer* player = weaponPlayer(playerId);
    if (!player)
    {
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    lua_pushstring(L, player->equippedWeaponId.c_str());
    lua_setfield(L, -2, "equipped");
    lua_pushinteger(L, player->equippedSlot);
    lua_setfield(L, -2, "slot");
    lua_newtable(L);
    for (std::size_t i = 0; i < player->ownedWeaponIds.size(); ++i)
    {
        lua_pushstring(L, player->ownedWeaponIds[i].c_str());
        lua_rawseti(L, -2, static_cast<int>(i + 1));
    }
    lua_setfield(L, -2, "owned");
    lua_newtable(L);
    for (const auto& entry : player->weaponRuntimes)
    {
        lua_newtable(L);
        lua_pushinteger(L, entry.second.magazineAmmo);
        lua_setfield(L, -2, "magazine");
        lua_pushinteger(L, entry.second.reserveAmmo);
        lua_setfield(L, -2, "reserve");
        lua_pushboolean(L, entry.second.initialized);
        lua_setfield(L, -2, "initialized");
        lua_setfield(L, -2, entry.first.c_str());
    }
    lua_setfield(L, -2, "runtimes");
    return 1;
}

// ── Actor grab (R-LUAU-GRAB-01) ───────────────────────────────────────

int api_actor_grab(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.grab") ||
        !requireCapability(*script, "actor.grab") || !t_runtime)
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const std::uint32_t actorId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 2));
    // Validation failures return boolean false (one value), unlike the
    // capability-denied path above which returns no values: a script doing
    // tostring(grab(...)) must not crash on a dead holder or dead target.
    if (playerId == 0 || actorId == 0 || playerId == actorId)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    if (!players || !npcs)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    const auto holder = players->find(playerId);
    if (holder == players->end() || holder->second.dead)
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    HeldActor held;
    held.actorId = actorId;
    held.distance = 2.0f;
    held.strength = 0.0f;
    if (lua_istable(L, 3))
    {
        held.distance = static_cast<float>(
            fieldNumber(L, 3, "distance", 2.0));
        held.strength = static_cast<float>(
            fieldNumber(L, 3, "strength", 0.0));
    }
    held.distance = std::clamp(held.distance, 0.01f, 999999.0f);
    const auto npcIt = npcs->find(actorId);
    if (npcIt != npcs->end())
    {
        if (npcIt->second.health <= 0)
        {
            lua_pushboolean(L, 0);
            return 1;
        }
        held.isNpc = true;
        held.generation = npcIt->second.transformEpoch;
    }
    else
    {
        const auto target = players->find(actorId);
        if (target == players->end() || target->second.dead)
        {
            lua_pushboolean(L, 0);
            return 1;
        }
        held.isNpc = false;
        held.generation = target->second.spawnGeneration;
    }
    releaseHold(*t_runtime, playerId);
    releaseActorHold(*t_runtime, playerId);
    t_runtime->heldActors[playerId] = held;
    emitEffect(*script, "luau.actor.grabbed",
               json{{"player_id", playerId},
                    {"actor_id", actorId},
                    {"actor_kind", held.isNpc ? "npc" : "player"},
                    {"distance_m", held.distance},
                    {"strength", held.strength}});
    lua_pushboolean(L, 1);
    return 1;
}

bool finishActorRelease(Script* script, std::uint32_t playerId,
                        const char* eventName, double throwSpeed)
{
    // Shared tail for actor.release/actor.throw and part.release with an
    // actor hold. Returns false when the player holds no actor.
    if (!script || !t_runtime)
        return false;
    const auto heldIt = t_runtime->heldActors.find(playerId);
    if (heldIt == t_runtime->heldActors.end())
        return false;
    const HeldActor held = heldIt->second;
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    glm::vec3 velocity(0.0f);
    if (throwSpeed > 0.0 && players)
    {
        const auto holder = players->find(playerId);
        if (holder != players->end())
            velocity = playerForward(holder->second) *
                           static_cast<float>(throwSpeed) +
                       glm::vec3(0.0f, 0.0f, 2.0f);
    }
    if (throwSpeed > 0.0)
    {
        if (held.isNpc && npcs)
        {
            const auto it = npcs->find(held.actorId);
            if (it != npcs->end())
            {
                it->second.vel = velocity;
                if (Npc* npc = findNpcById(held.actorId))
                {
                    npc->body.vel = velocity;
                    npc->body.pos = it->second.pos;
                }
            }
        }
        else if (players)
        {
            const auto it = players->find(held.actorId);
            if (it != players->end())
                it->second.vel = velocity;
        }
    }
    releaseActorHold(*t_runtime, playerId);
    emitEffect(*script, eventName,
               json{{"player_id", playerId},
                    {"actor_id", held.actorId},
                    {"actor_kind", held.isNpc ? "npc" : "player"},
                    {"throw_speed_mps", throwSpeed},
                    {"velocity", {velocity.x, velocity.y, velocity.z}}});
    return true;
}

int api_actor_release(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.release") ||
        !requireCapability(*script, "actor.release"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const double throwSpeed = lua_istable(L, 2)
        ? fieldNumber(L, 2, "throw_speed", 0.0) : 0.0;
    const bool applied = finishActorRelease(script, playerId,
                                            "luau.actor.released", throwSpeed);
    lua_pushboolean(L, applied);
    return 1;
}

int api_actor_throw(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "actor.throw") ||
        !requireCapability(*script, "actor.throw"))
        return 0;
    const std::uint32_t playerId =
        static_cast<std::uint32_t>(luaL_checkinteger(L, 1));
    const double speed = luaL_optnumber(L, 2, 18.0);
    const bool applied = finishActorRelease(script, playerId,
                                            "luau.actor.thrown", speed);
    lua_pushboolean(L, applied);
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

int api_sound_broadcast(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "sound.broadcast") ||
        !requireCapability(*script, "sound.broadcast"))
        return 0;
    const char* name = luaL_checkstring(L, 1);
    const std::uint32_t materialId =
        MimitaNet::scriptSoundMaterialId(name ? name : "");
    if (materialId == 0)
    {
        emitEffect(*script, "luau.sound.rejected",
                   json{{"sound", name ? name : ""},
                        {"reason", "unknown_script_sound"}});
        lua_pushinteger(L, 0);
        return 1;
    }
    const glm::vec3 position = specPosition(L, 2, glm::vec3(0.0f));
    const double volume = luaL_optnumber(L, 3, 1.0);
    Players* players = activePlayers();
    if (!players)
        return 0;
    MimitaNet::ImpactSoundPacket packet{};
    packet.header.type = MimitaNet::PACKET_IMPACT_SOUND;
    packet.header.tick = activeTick();
    packet.eventId = ++gScriptSoundSerial;
    packet.materialId = materialId;
    packet.position[0] = position.x;
    packet.position[1] = position.y;
    packet.position[2] = position.z;
    packet.volume = static_cast<float>(volume);
    const SOCKET sock = activeSocket();
    std::uint64_t& packetsOut = activePacketsOut();
    int sent = 0;
    for (auto& entry : *players)
    {
        if (!entry.second.spawned)
            continue;
        if (MimitaNet::serverSendToPlayer(sock, entry.second, &packet,
                                          sizeof(packet)))
        {
            ++packetsOut;
            ++sent;
        }
    }
    emitEffect(*script, "luau.sound.broadcast",
               json{{"sound", name},
                    {"position", {position.x, position.y, position.z}},
                    {"volume", volume},
                    {"clients", sent}});
    lua_pushinteger(L, sent);
    return 1;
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

// ── Round lifecycle context ────────────────────────────────────────────
// The native gamemode remains the owner of when a round phase starts. These
// APIs expose that authoritative state to a server script so Luau can compose
// disaster content without duplicating the timer or selection owner.

int api_game_round(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "game.round") ||
        !requireCapability(*script, "game.round"))
        return 0;
    lua_newtable(L);
    lua_pushstring(L, gLastRoundPhase.phase.c_str());
    lua_setfield(L, -2, "phase");
    lua_pushinteger(L, static_cast<lua_Integer>(gLastRoundPhase.round));
    lua_setfield(L, -2, "round");
    lua_pushstring(L, gLastRoundPhase.disasterId.c_str());
    lua_setfield(L, -2, "disaster_id");
    lua_pushinteger(L, static_cast<lua_Integer>(gLastRoundPhase.tick));
    lua_setfield(L, -2, "tick");
    lua_pushinteger(L, static_cast<lua_Integer>(gLastRoundPhase.durationTicks));
    lua_setfield(L, -2, "duration_ticks");
    lua_pushinteger(L, static_cast<lua_Integer>(gLastRoundPhase.seed));
    lua_setfield(L, -2, "seed");
    return 1;
}

int api_game_on_round_phase(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "game.on_round_phase") ||
        !requireCapability(*script, "game.on_round_phase"))
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->roundPhaseFns.push_back(ref);
    return 0;
}

int api_reward_on_kill(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "reward.on_kill") ||
        !requireCapability(*script, "reward.on_kill"))
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->rewardKillFns.push_back(ref);
    return 0;
}

int api_combat_on_hit(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "combat.on_hit") ||
        !requireCapability(*script, "combat.on_hit"))
        return 0;
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->combatHitFns.push_back(ref);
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
    installFunction(L, "set_spawn", api_world_set_spawn);
    installFunction(L, "return_to_spawn", api_world_return_to_spawn);
    lua_setfield(L, -2, "world");

    lua_newtable(L);
    installFunction(L, "input", api_player_input);
    installFunction(L, "grant_weapon", api_player_grant_weapon);
    installFunction(L, "equip_weapon", api_player_equip_weapon);
    installFunction(L, "unequip_weapon", api_player_unequip_weapon);
    installFunction(L, "weapon_state", api_player_weapon_state);
    lua_setfield(L, -2, "player");

    lua_newtable(L);
    installFunction(L, "get", api_profile_get);
    installFunction(L, "grant", api_profile_grant);
    installFunction(L, "save", api_profile_save);
    installFunction(L, "load", api_profile_load);
    installFunction(L, "has_item", api_profile_has_item);
    installFunction(L, "items", api_profile_items);
    lua_setfield(L, -2, "profile");

    lua_newtable(L);
    installFunction(L, "pickup", api_item_pickup);
    installFunction(L, "drop", api_item_drop);
    lua_setfield(L, -2, "item");

    lua_newtable(L);
    installFunction(L, "on_kill", api_reward_on_kill);
    installFunction(L, "get_share", api_reward_get_share);
    lua_setfield(L, -2, "reward");

    lua_newtable(L);
    installFunction(L, "offers", api_shop_offers);
    installFunction(L, "purchase", api_shop_purchase);
    lua_setfield(L, -2, "shop");

    lua_newtable(L);
    installFunction(L, "on_hit", api_combat_on_hit);
    lua_setfield(L, -2, "combat");

    lua_newtable(L);
    installFunction(L, "spawn", api_effect_spawn);
    lua_setfield(L, -2, "effect");

    lua_newtable(L);
    installFunction(L, "shake", api_camera_shake);
    lua_setfield(L, -2, "camera");

    lua_newtable(L);
    installFunction(L, "request_goal", api_npc_request_goal);
    installFunction(L, "clear_goal", api_npc_clear_goal);
    installFunction(L, "set_behavior", api_npc_set_behavior);
    installFunction(L, "set_loadout", api_npc_set_loadout);
    lua_setfield(L, -2, "npc");

    lua_newtable(L);
    installFunction(L, "add", api_interaction_add);
    installFunction(L, "on_activate", api_interaction_on_activate);
    lua_setfield(L, -2, "interaction");

    lua_newtable(L);
    installFunction(L, "add", api_trigger_add);
    installFunction(L, "on_touch", api_trigger_on_touch);
    installFunction(L, "on_leave", api_trigger_on_leave);
    lua_setfield(L, -2, "trigger");

    lua_newtable(L);
    installFunction(L, "set", api_environment_set);
    lua_setfield(L, -2, "environment");

    lua_newtable(L);
    installFunction(L, "spawn_part", api_entity_spawn_part);
    installFunction(L, "remove_part", api_entity_remove_part);
    installFunction(L, "spawn_item", api_entity_spawn_item);
    installFunction(L, "remove_item", api_entity_remove_item);
    lua_setfield(L, -2, "entity");

    lua_newtable(L);
    installFunction(L, "set_physics", api_part_set_physics);
    installFunction(L, "get_state", api_part_get_state);
    installFunction(L, "apply_force", api_part_apply_force);
    installFunction(L, "impulse", api_part_impulse);
    installFunction(L, "find_nearest", api_part_find_nearest);
    installFunction(L, "grab", api_part_grab);
    installFunction(L, "set_grab_distance", api_part_set_grab_distance);
    installFunction(L, "release", api_part_release);
    installFunction(L, "throw", api_part_throw);
    lua_setfield(L, -2, "part");

    lua_newtable(L);
    installFunction(L, "apply_damage", api_actor_apply_damage);
    installFunction(L, "get_state", api_actor_get_state);
    installFunction(L, "spawn", api_actor_spawn);
    installFunction(L, "remove", api_actor_remove);
    installFunction(L, "heal", api_actor_heal);
    installFunction(L, "grab", api_actor_grab);
    installFunction(L, "release", api_actor_release);
    installFunction(L, "throw", api_actor_throw);
    lua_setfield(L, -2, "actor");

    lua_newtable(L);
    installFunction(L, "notify", api_ui_notify);
    installFunction(L, "damage_number", api_ui_damage_number);
    lua_setfield(L, -2, "ui");

    lua_newtable(L);
    installFunction(L, "play", api_sound_play);
    installFunction(L, "broadcast", api_sound_broadcast);
    lua_setfield(L, -2, "sound");

    lua_newtable(L);
    installFunction(L, "info", api_log_info);
    installFunction(L, "warn", api_log_warn);
    installFunction(L, "error", api_log_error);
    lua_setfield(L, -2, "log");

    lua_newtable(L);
    installFunction(L, "round", api_game_round);
    installFunction(L, "on_round_phase", api_game_on_round_phase);
    lua_setfield(L, -2, "game");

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

void releaseOwnedParts(Script& script)
{
    if (script.ownedParts.empty())
        return;
    const std::size_t owned = script.ownedParts.size();
    std::size_t removed = 0;
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    for (const std::uint32_t id : script.ownedParts)
        if (system.remove(id))
            ++removed;
    script.ownedParts.clear();
    json fields = scriptFields(script);
    fields["owned_parts"] = owned;
    fields["removed_parts"] = removed;
    emitEvent("luau.script.cleanup", "script_closed", {}, fields);
}

void closeScript(Script& script)
{
    releaseOwnedParts(script);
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
    script.rewardKillFns.clear();
    script.combatHitFns.clear();
    script.interactionFns.clear();
    script.triggerTouchFns.clear();
    script.triggerLeaveFns.clear();
    script.roundPhaseFns.clear();
}

void unregisterScriptDisaster(ScriptRuntime& runtime, const std::string& scriptId,
                              const std::string& projectId, const char* reason)
{
    const auto entry = runtime.disasterByScript.find(scriptId);
    if (entry == runtime.disasterByScript.end())
        return;
    const std::string disasterId = entry->second;
    MimitaGamemode::DisasterScriptRegistry::instance().remove(disasterId);
    emitEvent("luau.disaster.unregistered", reason, {},
              json{{"world_id", projectId},
                   {"disaster_id", disasterId},
                   {"script_id", scriptId},
                   {"reason", reason}});
    runtime.disasterByScript.erase(entry);
}

void unregisterAllScriptDisasters(ScriptRuntime& runtime, const char* reason)
{
    if (runtime.role != "server")
        return;
    while (!runtime.disasterByScript.empty())
        unregisterScriptDisaster(runtime, runtime.disasterByScript.begin()->first,
                                 runtime.projectId, reason);
}

void registerScriptDisaster(
    ScriptRuntime& runtime,
    const MimitaWorldProject::WorldProjectScriptDocument& doc,
    const ScriptFileHeader& header, const std::string& projectId)
{
    if (!header.hasDisaster)
    {
        unregisterScriptDisaster(runtime, doc.scriptId, projectId,
                                 "header_removed");
        return;
    }
    const auto existing = runtime.disasterByScript.find(doc.scriptId);
    if (existing != runtime.disasterByScript.end() &&
        existing->second != header.disasterId)
        unregisterScriptDisaster(runtime, doc.scriptId, projectId, "id_changed");

    MimitaGamemode::DisasterScriptDefinition definition;
    definition.id = header.disasterId;
    definition.name = header.disasterName.empty() ? header.disasterId
                                                  : header.disasterName;
    definition.description = header.disasterDescription;
    definition.durationSeconds = header.disasterDurationSeconds;
    definition.weight = header.disasterWeight;
    definition.catalog = header.disasterCatalog;
    definition.scriptId = doc.scriptId;
    definition.sourceHash = doc.sourceSha256;
    definition.path = doc.path;
    MimitaGamemode::DisasterScriptDefinition current;
    const bool had = MimitaGamemode::DisasterScriptRegistry::instance().find(
        definition.id, &current);
    const bool changed =
        !had || current.sourceHash != definition.sourceHash ||
        current.scriptId != definition.scriptId ||
        current.path != definition.path ||
        current.name != definition.name ||
        current.durationSeconds != definition.durationSeconds ||
        current.weight != definition.weight ||
        current.catalog != definition.catalog;
    MimitaGamemode::DisasterScriptRegistry::instance().upsert(definition);
    runtime.disasterByScript[doc.scriptId] = definition.id;
    if (!changed)
        return;
    emitEvent("luau.disaster.registered", had ? "updated" : "added", {},
              json{{"world_id", projectId},
                   {"disaster_id", definition.id},
                   {"script_id", definition.scriptId},
                   {"source_hash", definition.sourceHash},
                   {"relative_path", definition.path},
                   {"duration_seconds", definition.durationSeconds},
                   {"weight", definition.weight},
                   {"catalog", definition.catalog},
                   {"from_script", true}});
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
    runtime.heldActors.clear();
}

void releaseActorHold(ScriptRuntime& runtime, std::uint32_t playerId)
{
    runtime.heldActors.erase(playerId);
}

void closeRuntime(ScriptRuntime& runtime, const char* reason)
{
    unregisterAllScriptDisasters(runtime, "runtime_closed");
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
    runtime.interactions.clear();
    markInteractionsDirty(runtime);
    runtime.triggers.clear();
    runtime.triggerContacts.clear();
    runtime.nextVolumeId = 1;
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

// Push one record table built by `fill` and call the Lua function. Used by the
// reward/combat feeds, which pass a record instead of a single actor id.
template <typename Fill>
bool callRefWithTable(ScriptRuntime& runtime, Script& script, int ref,
                      Fill&& fill)
{
    (void)runtime;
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
    lua_newtable(state);
    fill(state);
    script.safepoints = 0;
    t_script = &script;
    const int status = lua_pcall(state, 1, 0, 0);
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

    struct ExternalFile
    {
        std::string name;
        std::string text;
        std::string hash;
    };
    std::vector<ExternalFile> files;
    for (const fs::directory_entry& entry : fs::directory_iterator(scriptsDir, ec))
    {
        if (ec || !entry.is_regular_file())
            continue;
        if (entry.path().extension() != ".luau")
            continue;
        std::ifstream input(entry.path(), std::ios::binary);
        if (!input)
            continue;
        ExternalFile file;
        file.name = entry.path().filename().string();
        file.text.assign(std::istreambuf_iterator<char>(input),
                         std::istreambuf_iterator<char>());
        file.hash = MimitaWorldProject::sha256Hex(file.text);
        files.push_back(std::move(file));
    }
    std::sort(files.begin(), files.end(),
              [](const ExternalFile& a, const ExternalFile& b) {
                  return a.name < b.name;
              });

    std::unordered_set<std::string> present;
    present.reserve(files.size());
    for (const ExternalFile& file : files)
        present.insert(file.name);

    bool changed = false;

    // A deletion is inferred only for a file this runtime observed on a previous
    // poll. A manifest-only script whose readable mirror was never seen is not
    // removed just because it is absent from the directory.
    if (runtime.externalPollSeeded)
    {
        for (auto it = runtime.observedExternalFiles.begin();
             it != runtime.observedExternalFiles.end();)
        {
            const std::string name = *it;
            if (present.count(name))
            {
                ++it;
                continue;
            }
            it = runtime.observedExternalFiles.erase(it);
            const auto doc = std::find_if(
                docs.begin(), docs.end(),
                [&](const MimitaWorldProject::WorldProjectScriptDocument& d) {
                    return fs::path(d.path).filename().string() == name;
                });
            if (doc == docs.end())
                continue;
            const std::string scriptId = doc->scriptId;
            const std::string path = doc->path;
            const std::string hash = doc->sourceSha256;
            unregisterScriptDisaster(runtime, scriptId, projectId,
                                     "file_removed");
            runtime.headerScripts.erase(scriptId);
            runtime.rejectedExternalHashes.erase(name);
            emitEvent("code_editor.external_file.deleted", "external", {},
                      json{{"world_id", projectId},
                           {"script_id", scriptId},
                           {"relative_path", path},
                           {"source_hash", hash},
                           {"change_source", "external"}});
            docs.erase(doc);
            changed = true;
        }
    }

    for (const ExternalFile& file : files)
    {
        auto doc = std::find_if(
            docs.begin(), docs.end(),
            [&](const MimitaWorldProject::WorldProjectScriptDocument& d) {
                return fs::path(d.path).filename().string() == file.name;
            });
        const bool isNew = doc == docs.end();
        if (!isNew && doc->sourceSha256 == file.hash)
        {
            runtime.observedExternalFiles.insert(file.name);
            continue;
        }

        const ScriptFileHeader header = parseScriptFileHeader(file.text);
        const std::string activeHash = isNew ? std::string() : doc->sourceSha256;
        const std::string relativePath =
            isNew ? "scripts/" + file.name : doc->path;

        auto reject = [&](const char* reason, const std::string& message) {
            const auto previous = runtime.rejectedExternalHashes.find(file.name);
            if (previous != runtime.rejectedExternalHashes.end() &&
                previous->second == file.hash)
                return;
            runtime.rejectedExternalHashes[file.name] = file.hash;
            json fields{{"world_id", projectId},
                        {"relative_path", relativePath},
                        {"new_hash", file.hash},
                        {"active_hash", activeHash},
                        {"change_source", "external"},
                        {"phase", "validate"},
                        {"reason", reason}};
            if (!isNew)
                fields["script_id"] = doc->scriptId;
            if (!message.empty())
                fields["error"] = message;
            const std::string line = extractLine(message);
            if (!line.empty())
                fields["line"] = line;
            emitEvent("code_editor.external_file.rejected", reason, message,
                      fields);
            emitEvent("code_editor.external_change.rejected", reason, message,
                      fields);
            if (!isNew)
                emitEvent("code_editor.live_reload.rejected", reason, message,
                          fields);
        };

        if (!header.error.empty())
        {
            reject("invalid_header", header.error);
            continue;
        }
        if (isNew && !header.hasCapabilities)
        {
            reject("missing_capabilities",
                   "a new external script must declare -- @capabilities");
            continue;
        }
        if (!isNew && runtime.headerScripts.count(doc->scriptId) &&
            !header.hasCapabilities)
        {
            reject("missing_capabilities",
                   "the -- @capabilities header must remain present");
            continue;
        }

        try
        {
            const std::string bytecode = Luau::compile(file.text);
            if (bytecode.empty())
                throw std::runtime_error("Luau compiler produced no bytecode");
        }
        catch (const std::exception& failure)
        {
            reject("external_compile_error", failure.what());
            continue;
        }

        MimitaWorldProject::WorldProjectScriptDocument next;
        if (isNew)
        {
            next.scriptId = scriptIdFromFileName(file.name);
            next.path = relativePath;
            next.kind = "world";
            next.context = header.hasContext ? header.context : "server";
            next.apiVersion = "1";
            const bool duplicateId = std::any_of(
                docs.begin(), docs.end(),
                [&](const MimitaWorldProject::WorldProjectScriptDocument& d) {
                    return d.scriptId == next.scriptId;
                });
            if (!validDirectiveId(next.scriptId) || duplicateId)
            {
                reject(duplicateId ? "duplicate_script_id" : "invalid_script_id",
                       "cannot derive a unique script id from \"" + file.name +
                           "\"");
                continue;
            }
        }
        else
        {
            next = *doc;
            if (header.hasContext && header.context != doc->context)
            {
                reject("context_change_not_allowed",
                       "an external file cannot change its manifest context");
                continue;
            }
        }

        if (header.hasCapabilities)
            next.capabilities = header.capabilities;
        next.source = file.text;
        next.byteLength = file.text.size();
        next.sourceSha256 = file.hash;

        if (header.hasDisaster && next.context != "server")
        {
            reject("disaster_requires_server",
                   "@disaster is server-authoritative and requires @context server");
            continue;
        }
        if (header.hasDisaster)
        {
            std::string owner;
            for (const auto& entry : runtime.disasterByScript)
                if (entry.first != next.scriptId &&
                    entry.second == header.disasterId)
                {
                    owner = entry.first;
                    break;
                }
            if (!owner.empty())
            {
                reject("duplicate_disaster_id",
                       "disaster id \"" + header.disasterId +
                           "\" is already registered by script \"" + owner + "\"");
                continue;
            }
        }

        if (isNew)
        {
            docs.push_back(std::move(next));
            runtime.headerScripts.insert(docs.back().scriptId);
            emitEvent("code_editor.external_file.detected", "external", {},
                      json{{"world_id", projectId},
                           {"script_id", docs.back().scriptId},
                           {"relative_path", docs.back().path},
                           {"source_hash", docs.back().sourceSha256},
                           {"bytes", docs.back().byteLength},
                           {"capabilities", docs.back().capabilities},
                           {"change_source", "external"}});
            registerScriptDisaster(runtime, docs.back(), header, projectId);
        }
        else
        {
            emitEvent("code_editor.external_change.detected", "external", {},
                      json{{"world_id", projectId},
                           {"script_id", next.scriptId},
                           {"relative_path", next.path},
                           {"old_hash", doc->sourceSha256},
                           {"new_hash", next.sourceSha256},
                           {"change_source", "external"}},
                      StructuredLevel::Verbose);
            *doc = next;
            if (header.hasCapabilities)
                runtime.headerScripts.insert(doc->scriptId);
            registerScriptDisaster(runtime, *doc, header, projectId);
        }
        runtime.rejectedExternalHashes.erase(file.name);
        runtime.changeDetectedMs = steadyNowMs();
        runtime.observedExternalFiles.insert(file.name);
        changed = true;
    }

    runtime.observedExternalFiles = present;
    runtime.externalPollSeeded = true;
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

    // Rebuild script-owned disaster definitions from the active documents on
    // every server reload. A file already in scripts.json is unchanged on the
    // next start, so the external-change path alone would never register it.
    if (runtime.role == "server")
    {
        for (const auto& script : runtime.scripts)
        {
            if (!script || script->failed || script->context != "server")
                continue;
            const ScriptFileHeader header = parseScriptFileHeader(script->source);
            if (!header.hasDisaster || !header.error.empty())
                continue;
            MimitaWorldProject::WorldProjectScriptDocument doc;
            doc.scriptId = script->id;
            doc.path = script->path;
            doc.sourceSha256 = script->hash;
            registerScriptDisaster(runtime, doc, header, projectId);
        }
    }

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

    // R-LUAU-REMOTE-01: a server-distributed client project replaces the
    // local store poll for the client runtime only.
    if (runtime.role == "client" && runtime.remoteActive)
    {
        if (runtime.projectId != runtime.remoteProjectId)
        {
            closeRuntime(runtime, "remote_project_changed");
            runtime.projectId = runtime.remoteProjectId;
        }
        const std::string signature =
            docsSignature(runtime.remoteDocs, runtime.role);
        if (!runtime.forceReload && signature == runtime.signature)
            return;
        runtime.forceReload = false;
        reloadRuntime(runtime, runtime.remoteDocs, signature, false,
                      runtime.remoteProjectId);
        return;
    }

    if (runtime.role == "server" && runtime.projectOverride.empty())
    {
        if (const char* envProject = std::getenv("MIMITA_LUAU_PROJECT");
            envProject && *envProject)
            runtime.projectOverride = envProject;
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
    if (runtime.role == "server")
        rebuildClientProjectSnapshot(runtime);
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

// R-LUAU-GRAB-01 actor hold pin. Runs in the script phase after the
// movement owners and before replication: pull the held actor toward the
// anchor with a speed-capped spring and write both authoritative records
// (ServerPlayer/ServerNpc and the NPC body). Release conditions are checked
// every tick so death/disconnect/respawn can never leave a stale hold.
void updateHeldActors(ScriptRuntime& runtime)
{
    if (!runtime.tick || runtime.heldActors.empty())
        return;
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    if (!players || !npcs)
        return;
    constexpr float kDefaultPullSpeedMps = 12.0f;
    constexpr float kDt = 1.0f / 60.0f;
    for (auto it = runtime.heldActors.begin();
         it != runtime.heldActors.end();)
    {
        const std::uint32_t playerId = it->first;
        HeldActor& held = it->second;
        const auto holder = players->find(playerId);
        std::string lostReason;
        glm::vec3* targetPos = nullptr;
        glm::vec3* targetVel = nullptr;
        Npc* npcBody = nullptr;
        if (holder == players->end())
            lostReason = "holder_missing";
        else if (holder->second.dead)
            lostReason = "holder_dead";
        else if (held.isNpc)
        {
            const auto target = npcs->find(held.actorId);
            if (target == npcs->end())
                lostReason = "actor_missing";
            else if (target->second.health <= 0)
                lostReason = "actor_dead";
            else if (target->second.transformEpoch != held.generation)
                lostReason = "actor_respawned";
            else
            {
                targetPos = &target->second.pos;
                targetVel = &target->second.vel;
                npcBody = findNpcById(held.actorId);
            }
        }
        else
        {
            const auto target = players->find(held.actorId);
            if (target == players->end())
                lostReason = "actor_missing";
            else if (target->second.dead)
                lostReason = "actor_dead";
            else if (target->second.spawnGeneration != held.generation)
                lostReason = "actor_respawned";
            else
            {
                targetPos = &target->second.pos;
                targetVel = &target->second.vel;
            }
        }
        if (!lostReason.empty() || !targetPos || !targetVel)
        {
            emitEvent("luau.actor.hold_lost", "hold_lost", {},
                      json{{"player_id", playerId},
                           {"actor_id", held.actorId},
                           {"actor_kind", held.isNpc ? "npc" : "player"},
                           {"reason", lostReason.empty() ? "actor_missing"
                                                          : lostReason}});
            it = runtime.heldActors.erase(it);
            continue;
        }
        const glm::vec3 anchor = playerEye(holder->second) +
            playerForward(holder->second) * held.distance;
        const glm::vec3 delta = anchor - *targetPos;
        const float pullSpeed = held.strength > 0.0f
            ? held.strength : kDefaultPullSpeedMps;
        glm::vec3 step = delta * std::min(
            1.0f, (pullSpeed * 2.0f) * kDt / std::max(0.001f, glm::length(delta)));
        if (glm::length(delta) < 0.01f)
            step = glm::vec3(0.0f);
        *targetPos += step;
        *targetVel = step / kDt;
        if (npcBody)
        {
            npcBody->body.pos = *targetPos;
            npcBody->body.vel = *targetVel;
        }
        if (runtime.clock >= held.lastHoldEventTick + 60)
        {
            held.lastHoldEventTick = runtime.clock;
            emitEvent("luau.actor.hold", "hold", {},
                      json{{"player_id", playerId},
                           {"actor_id", held.actorId},
                           {"actor_kind", held.isNpc ? "npc" : "player"},
                           {"distance_m", held.distance},
                           {"speed_mps", glm::length(*targetVel)},
                           {"actor_position",
                            {targetPos->x, targetPos->y, targetPos->z}},
                           {"anchor_position",
                            {anchor.x, anchor.y, anchor.z}}});
        }
        ++it;
    }
}

// Slice 4 interactions snapshot: canonical JSON of the server script-owned
// targets. Rebuilt on change; the network layer broadcasts on dirty.
void rebuildInteractionsSnapshot(ScriptRuntime& runtime)
{
    if (runtime.role != "server")
        return;
    json targets = json::array();
    for (const ScriptVolume& volume : runtime.interactions)
    {
        targets.push_back(json{
            {"id", volume.id},
            {"x", volume.position.x},
            {"y", volume.position.y},
            {"z", volume.position.z},
            {"radius", volume.radius > 0.0f ? volume.radius
                                            : glm::length(volume.halfSize)},
            {"label", volume.tag},
            {"tag", volume.tag},
            {"enabled", true}});
    }
    const json payload{{"kind", "interactions"},
                       {"revision", runtime.interactionsRevision},
                       {"targets", targets}};
    runtime.interactionsJson = payload.dump();
}

void markInteractionsDirty(ScriptRuntime& runtime)
{
    if (runtime.role != "server")
        return;
    ++runtime.interactionsRevision;
    rebuildInteractionsSnapshot(runtime);
    runtime.interactionsDirty = true;
}

// Slice 5 client project snapshot: client-context working scripts of the
// server project, canonical JSON with per-doc hashes. Rebuilt by the
// server poll when the client signature changes.
void rebuildClientProjectSnapshot(ScriptRuntime& runtime)
{
    if (runtime.role != "server")
        return;
    const std::string projectId = runtime.projectOverride.empty()
        ? currentWorldProjectId() : runtime.projectOverride;
    runtime.clientProjectJson.clear();
    runtime.clientProjectRevision.clear();
    if (projectId.empty())
        return;
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    std::string error;
    if (!WorldProjectStore::instance().readWorkingScripts(projectId, docs,
                                                          &error))
        return;
    json scripts = json::array();
    std::string signature = projectId;
    for (const auto& doc : docs)
    {
        if (doc.context != "client")
            continue;
        const std::string actualHash =
            MimitaWorldProject::sha256Hex(doc.source);
        signature += doc.scriptId + ":" + actualHash + ";";
        json caps = json::array();
        for (const std::string& capability : doc.capabilities)
            caps.push_back(capability);
        scripts.push_back(json{{"script_id", doc.scriptId},
                               {"path", doc.path},
                               {"kind", doc.kind},
                               {"context", doc.context},
                               {"api_version", doc.apiVersion},
                               {"capabilities", caps},
                               {"byte_length", doc.source.size()},
                               {"source_sha256", actualHash},
                               {"source", doc.source}});
    }
    if (scripts.empty())
        return;
    const std::string revision =
        MimitaWorldProject::sha256Hex(signature).substr(0, 16);
    const json payload{{"kind", "client_project"},
                       {"project_id", projectId},
                       {"revision", revision},
                       {"scripts", scripts}};
    runtime.clientProjectJson = payload.dump();
    if (runtime.clientProjectRevision != revision)
    {
        runtime.clientProjectRevision = revision;
        runtime.clientProjectDirty = true;
    }
}

// Evaluate script-owned trigger volumes against live actors on the fixed tick.
// Edge-triggered: one touch and one leave per actor/trigger pair. The authored
// map stays the owner of map-defined volumes; these are runtime authoring.
void updateTriggerVolumes(ScriptRuntime& runtime)
{
    if (runtime.triggers.empty())
        return;
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    auto contactKey = [](bool isNpc, std::uint32_t triggerId,
                         std::uint32_t actorId) {
        return (static_cast<std::uint64_t>(isNpc ? 1u : 0u) << 63) |
               (static_cast<std::uint64_t>(triggerId) << 32) | actorId;
    };
    auto deliver = [&](const ScriptVolume& trigger, bool isNpc,
                       std::uint32_t actorId, const glm::vec3& position) {
        const std::uint64_t key = contactKey(isNpc, trigger.id, actorId);
        const bool inside = volumeContains(trigger, position);
        const bool was = runtime.triggerContacts.count(key) != 0;
        if (inside == was)
            return;
        if (inside)
            runtime.triggerContacts.insert(key);
        else
            runtime.triggerContacts.erase(key);
        const char* event = inside ? "luau.trigger.touch" : "luau.trigger.leave";
        emitEvent(event, inside ? "touch" : "leave", {},
                  json{{"trigger", trigger.id},
                       {"tag", trigger.tag},
                       {"actor", actorId},
                       {"actor_type", isNpc ? "npc" : "player"},
                       {"tick", runtime.clock}});
        for (auto& owned : runtime.scripts)
        {
            if (!owned || owned->failed || owned->context == "client")
                continue;
            std::vector<int>& fns =
                inside ? owned->triggerTouchFns : owned->triggerLeaveFns;
            for (const int ref : fns)
            {
                if (owned->failed)
                    break;
                callRefWithTable(runtime, *owned, ref, [&](lua_State* L) {
                    lua_pushinteger(L, static_cast<lua_Integer>(trigger.id));
                    lua_setfield(L, -2, "trigger");
                    lua_pushstring(L, trigger.tag.c_str());
                    lua_setfield(L, -2, "tag");
                    lua_pushinteger(L, static_cast<lua_Integer>(actorId));
                    lua_setfield(L, -2, "actor");
                    lua_pushstring(L, isNpc ? "npc" : "player");
                    lua_setfield(L, -2, "actor_type");
                });
            }
        }
    };
    for (const ScriptVolume& trigger : runtime.triggers)
    {
        if (players)
            for (const auto& entry : *players)
            {
                if (entry.second.dead)
                    continue;
                deliver(trigger, false, entry.first, entry.second.pos);
            }
        if (npcs)
            for (const auto& entry : *npcs)
            {
                if (entry.second.health <= 0)
                    continue;
                deliver(trigger, true, entry.first, entry.second.pos);
            }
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

// Drain the reward/combat feeds and deliver one record table per event to each
// server script callback. The feeds are read-only projections of the reward
// and damage owners; this function never changes gameplay state.
void fireGameplayEventCallbacks(ScriptRuntime& runtime)
{
    const std::vector<MimitaNet::ServerGamemodeState::KillRewardRecord> kills =
        MimitaNet::serverTakeKillRewardRecords();
    const std::vector<MimitaNet::ServerGamemodeState::ConfirmedHitRecord> hits =
        MimitaNet::serverTakeConfirmedHits();
    if (kills.empty() && hits.empty())
        return;
    for (const auto& kill : kills)
    {
        emitEvent("luau.reward.kill", "kill", {},
                  json{{"victim", kill.victimId},
                       {"victim_type", kill.victimType},
                       {"killer", kill.killerId},
                       {"killer_type", kill.killerType},
                       {"kill_event_id", kill.killEventId},
                       {"reward_gold", kill.rewardGold},
                       {"reward_xp", kill.rewardXp},
                       {"total_damage", kill.totalDamage},
                       {"share_count", kill.shareCount},
                       {"duplicate", kill.duplicate},
                       {"awarded", kill.awarded},
                       {"tick", kill.tick}});
    }
    for (const auto& hit : hits)
    {
        emitEvent("luau.combat.hit", "hit", {},
                  json{{"attacker", hit.attackerId},
                       {"attacker_type", hit.attackerType},
                       {"victim", hit.victimId},
                       {"victim_type", hit.victimType},
                       {"damage", hit.damage},
                       {"health_before", hit.healthBefore},
                       {"health_after", hit.healthAfter},
                       {"killed", hit.killed},
                       {"body_part", hit.bodyPart},
                       {"x", hit.hitX}, {"y", hit.hitY}, {"z", hit.hitZ},
                       {"tick", hit.tick}});
    }
    for (auto& owned : runtime.scripts)
    {
        if (!owned || owned->failed || owned->context == "client")
            continue;
        for (const auto& kill : kills)
        {
            for (const int ref : owned->rewardKillFns)
            {
                if (owned->failed)
                    break;
                callRefWithTable(runtime, *owned, ref, [&](lua_State* L) {
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.victimId));
                    lua_setfield(L, -2, "victim");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.victimType));
                    lua_setfield(L, -2, "victim_type");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.killerId));
                    lua_setfield(L, -2, "killer");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.killerType));
                    lua_setfield(L, -2, "killer_type");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.killEventId));
                    lua_setfield(L, -2, "kill_event_id");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.rewardGold));
                    lua_setfield(L, -2, "reward_gold");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.rewardXp));
                    lua_setfield(L, -2, "reward_xp");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.totalDamage));
                    lua_setfield(L, -2, "total_damage");
                    lua_pushinteger(L, static_cast<lua_Integer>(kill.shareCount));
                    lua_setfield(L, -2, "share_count");
                    lua_pushboolean(L, kill.duplicate);
                    lua_setfield(L, -2, "duplicate");
                    lua_pushboolean(L, kill.awarded);
                    lua_setfield(L, -2, "awarded");
                });
            }
        }
        for (const auto& hit : hits)
        {
            for (const int ref : owned->combatHitFns)
            {
                if (owned->failed)
                    break;
                callRefWithTable(runtime, *owned, ref, [&](lua_State* L) {
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.attackerId));
                    lua_setfield(L, -2, "attacker");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.attackerType));
                    lua_setfield(L, -2, "attacker_type");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.victimId));
                    lua_setfield(L, -2, "victim");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.victimType));
                    lua_setfield(L, -2, "victim_type");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.damage));
                    lua_setfield(L, -2, "damage");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.healthBefore));
                    lua_setfield(L, -2, "health_before");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.healthAfter));
                    lua_setfield(L, -2, "health_after");
                    lua_pushboolean(L, hit.killed);
                    lua_setfield(L, -2, "killed");
                    lua_pushinteger(L, static_cast<lua_Integer>(hit.bodyPart));
                    lua_setfield(L, -2, "body_part");
                    lua_pushnumber(L, static_cast<double>(hit.hitX));
                    lua_setfield(L, -2, "x");
                    lua_pushnumber(L, static_cast<double>(hit.hitY));
                    lua_setfield(L, -2, "y");
                    lua_pushnumber(L, static_cast<double>(hit.hitZ));
                    lua_setfield(L, -2, "z");
                });
            }
        }
    }
}

void dispatchRoundPhases(ScriptRuntime& runtime)
{
    if (gPendingRoundPhases.empty())
        return;
    const std::vector<LuauScriptHost::RoundPhaseContext> pending =
        std::move(gPendingRoundPhases);
    gPendingRoundPhases.clear();
    for (const auto& phase : pending)
    {
        size_t callbacks = 0;
        for (auto& owned : runtime.scripts)
        {
            if (!owned || owned->failed || owned->context == "client" ||
                owned->roundPhaseFns.empty())
                continue;
            for (const int ref : owned->roundPhaseFns)
            {
                if (owned->failed)
                    break;
                if (callRefWithTable(runtime, *owned, ref,
                                     [&](lua_State* L) {
                        lua_pushstring(L, phase.phase.c_str());
                        lua_setfield(L, -2, "phase");
                        lua_pushinteger(L,
                            static_cast<lua_Integer>(phase.round));
                        lua_setfield(L, -2, "round");
                        lua_pushstring(L, phase.disasterId.c_str());
                        lua_setfield(L, -2, "disaster_id");
                        lua_pushinteger(L,
                            static_cast<lua_Integer>(phase.tick));
                        lua_setfield(L, -2, "tick");
                        lua_pushinteger(L,
                            static_cast<lua_Integer>(phase.durationTicks));
                        lua_setfield(L, -2, "duration_ticks");
                        lua_pushinteger(L,
                            static_cast<lua_Integer>(phase.seed));
                        lua_setfield(L, -2, "seed");
                    }))
                    ++callbacks;
            }
        }
        emitEvent("luau.round.phase.dispatch", phase.phase.c_str(), {},
                  json{{"world_id", runtime.projectId},
                       {"phase", phase.phase},
                       {"round", phase.round},
                       {"disaster_id", phase.disasterId},
                       {"tick", phase.tick},
                       {"duration_ticks", phase.durationTicks},
                       {"callbacks", callbacks}});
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
            // Script-registered interaction targets fire on the same interact
            // edge. Range is the authored target radius/box, evaluated here.
            for (const ScriptVolume& target : runtime.interactions)
            {
                if (!volumeContains(target, player.pos))
                    continue;
                emitEvent("luau.interaction.activate", "activate", {},
                          json{{"target", target.id},
                               {"tag", target.tag},
                               {"player", entry.first},
                               {"tick", runtime.clock}});
                for (auto& owned : runtime.scripts)
                {
                    if (!owned || owned->failed || owned->context == "client")
                        continue;
                    for (const int ref : owned->interactionFns)
                    {
                        if (owned->failed)
                            break;
                        callRefWithTable(runtime, *owned, ref,
                                         [&](lua_State* L) {
                            lua_pushinteger(L, static_cast<lua_Integer>(
                                entry.first));
                            lua_setfield(L, -2, "player");
                            lua_pushinteger(L, static_cast<lua_Integer>(
                                target.id));
                            lua_setfield(L, -2, "target");
                            lua_pushstring(L, target.tag.c_str());
                            lua_setfield(L, -2, "tag");
                        });
                    }
                }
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

void notifyRoundPhase(const RoundPhaseContext& phase)
{
    if (phase.phase.empty())
        return;
    // One delivery per phase per round. Native code has more than one results
    // edge (timeout, zero survivors, last alive); the host dedupes them.
    if (gLastRoundPhase.phase == phase.phase &&
        gLastRoundPhase.round == phase.round)
        return;
    gLastRoundPhase = phase;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "luau.round.phase", phase.phase,
        "native round phase available to Luau",
        static_cast<uint32_t>(phase.tick),
        json{{"phase", phase.phase},
             {"round", phase.round},
             {"disaster_id", phase.disasterId},
             {"tick", phase.tick},
             {"duration_ticks", phase.durationTicks},
             {"seed", phase.seed},
             {"scripts", gServerRuntime.scripts.size()}},
        __FILE__, __LINE__, __FUNCTION__);
    if (gServerRuntime.scripts.empty())
        return;
    if (gPendingRoundPhases.size() >= 8)
        gPendingRoundPhases.erase(gPendingRoundPhases.begin());
    gPendingRoundPhases.push_back(phase);
}

void serverTick(const ServerTickContext& context)
{
    t_runtime = &gServerRuntime;
    gServerRuntime.role = "server";
    gServerRuntime.clock = context.tick;
    gServerRuntime.lastTick = context;
    gServerRuntime.tick = &gServerRuntime.lastTick;
    pollRuntime(gServerRuntime);
    // Drain accepted-profile save/load completions queued by profile.save /
    // profile.load so the journal shows durable outcomes, not just requests.
    for (const auto& result : RpgProfileStore::instance().takeSessionResults())
    {
        emitEvent(result.success
                      ? (result.action == "save" ? "luau.profile.save.complete"
                                                 : "luau.profile.load.complete")
                      : (result.action == "save" ? "luau.profile.save.failed"
                                                 : "luau.profile.load.failed"),
                  result.success ? "complete" : "failed", result.message,
                  {{"player_id", static_cast<int>(result.playerId)},
                   {"operation_id", static_cast<std::uint64_t>(result.operationId)},
                   {"revision", static_cast<std::uint64_t>(result.revision)},
                   {"applied", result.applied},
                   {"profile_world", result.worldId},
                   {"path", result.path}},
                  result.success ? StructuredLevel::Important
                                 : StructuredLevel::Errors);
    }
    if (!gServerRuntime.scripts.empty())
    {
        dispatchRoundPhases(gServerRuntime);
        updateHeldParts(gServerRuntime);
        updateHeldActors(gServerRuntime);
        updateTriggerVolumes(gServerRuntime);
        runRuntime(gServerRuntime);
        fireGameplayEventCallbacks(gServerRuntime);
        fireServerEvents(gServerRuntime);
        gServerRuntime.scrollDelta.clear();
    }
    else
    {
        // No consumer: drop the bounded feeds so a later project load does not
        // replay kills/hits from before the project existed.
        (void)MimitaNet::serverTakeKillRewardRecords();
        (void)MimitaNet::serverTakeConfirmedHits();
    }
    t_runtime = nullptr;
}

void clientTick(float dt)
{
    if (gClientRuntime.projectId.empty() && gClientRuntime.scripts.empty() &&
        currentWorldProjectId().empty() &&
        !gClientRuntime.remoteActive)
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

void pushInput(std::uint32_t playerId, const std::string& action, int value)
{
    InputOverride& over = gServerRuntime.inputOverride[playerId];
    if (action == "attack") over.attack = value;
    else if (action == "grab") over.grab = value;
    else if (action == "interact") over.interact = value;
}

std::vector<HoldSnapshot> activeHolds()
{
    std::vector<HoldSnapshot> out;
    out.reserve(gServerRuntime.heldParts.size() +
                gServerRuntime.heldActors.size());
    for (const auto& entry : gServerRuntime.heldParts)
    {
        HoldSnapshot snapshot;
        snapshot.holderId = entry.first;
        snapshot.targetKind = 1; // physical part
        snapshot.targetId = entry.second.partId;
        snapshot.targetGeneration = 0;
        snapshot.distanceM = entry.second.distance;
        snapshot.state = 1;
        out.push_back(snapshot);
    }
    for (const auto& entry : gServerRuntime.heldActors)
    {
        HoldSnapshot snapshot;
        snapshot.holderId = entry.first;
        snapshot.targetKind = 2; // actor (R-LUAU-GRAB-01)
        snapshot.targetId = entry.second.actorId;
        snapshot.targetGeneration = entry.second.generation;
        snapshot.distanceM = entry.second.distance;
        snapshot.state = 1;
        out.push_back(snapshot);
    }
    return out;
}

bool clientProjectSnapshot(std::string& jsonOut, std::string& revisionOut)
{
    if (gServerRuntime.clientProjectJson.empty())
        return false;
    jsonOut = gServerRuntime.clientProjectJson;
    revisionOut = gServerRuntime.clientProjectRevision;
    return true;
}

bool takeClientProjectChanged(std::string& jsonOut, std::string& revisionOut)
{
    if (!gServerRuntime.clientProjectDirty ||
        gServerRuntime.clientProjectJson.empty())
        return false;
    gServerRuntime.clientProjectDirty = false;
    jsonOut = gServerRuntime.clientProjectJson;
    revisionOut = gServerRuntime.clientProjectRevision;
    return true;
}

bool interactionsSnapshot(std::string& jsonOut, std::uint64_t& revisionOut)
{
    if (gServerRuntime.interactionsJson.empty())
        return false;
    jsonOut = gServerRuntime.interactionsJson;
    revisionOut = gServerRuntime.interactionsRevision;
    return true;
}

bool takeInteractionsChanged(std::string& jsonOut, std::uint64_t& revisionOut)
{
    if (!gServerRuntime.interactionsDirty ||
        gServerRuntime.interactionsJson.empty())
        return false;
    gServerRuntime.interactionsDirty = false;
    jsonOut = gServerRuntime.interactionsJson;
    revisionOut = gServerRuntime.interactionsRevision;
    return true;
}

// R-LUAU-REMOTE-01: validate a server-distributed client project payload
// whole, then install it as the client runtime's document set. Any failed
// check rejects the revision and leaves the active client runtime intact.
bool applyRemoteClientProject(const std::string& projectId,
                              const std::string& jsonText,
                              const std::string& revision)
{
    auto reject = [&](const std::string& reason) {
        emitEvent("luau.remote_project.rejected", "rejected", {},
                  json{{"project_id", projectId},
                       {"revision", revision},
                       {"reason", reason}});
        return false;
    };
    if (projectId.empty() || jsonText.empty() || revision.empty())
        return reject("invalid-arguments");
    // The host client owns its local project (same exclusion as the
    // map-config snapshot sender): never replace it with the remote copy.
    if (currentWorldProjectId() == projectId)
    {
        emitEvent("luau.remote_project.received", "host_local", {},
                  json{{"project_id", projectId},
                       {"revision", revision},
                       {"applied", false},
                       {"reason", "host-local-project"}});
        return true;
    }
    json payload;
    try
    {
        payload = json::parse(jsonText);
    }
    catch (const std::exception&)
    {
        return reject("invalid-json");
    }
    if (!payload.is_object() ||
        payload.value("kind", std::string()) != "client_project" ||
        payload.value("project_id", std::string()) != projectId ||
        payload.value("revision", std::string()) != revision ||
        !payload.contains("scripts") || !payload["scripts"].is_array())
        return reject("invalid-payload");
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    std::unordered_set<std::string> seenIds;
    std::size_t totalBytes = 0;
    for (const json& entry : payload["scripts"])
    {
        MimitaWorldProject::WorldProjectScriptDocument doc;
        doc.scriptId = entry.value("script_id", std::string());
        doc.path = entry.value("path", std::string());
        doc.kind = entry.value("kind", std::string());
        doc.context = entry.value("context", std::string());
        doc.apiVersion = entry.value("api_version", std::string());
        doc.source = entry.value("source", std::string());
        const std::string declaredHash =
            entry.value("source_sha256", std::string());
        if (entry.contains("capabilities") &&
            entry["capabilities"].is_array())
        {
            for (const json& capability : entry["capabilities"])
                if (capability.is_string())
                    doc.capabilities.push_back(capability.get<std::string>());
        }
        if (doc.scriptId.empty() || seenIds.count(doc.scriptId) != 0 ||
            doc.context != "client" || doc.kind != "world" ||
            doc.apiVersion != "1" || doc.path.empty() ||
            doc.path.find("..") != std::string::npos ||
            doc.source.empty() || doc.source.size() > 256u * 1024u)
            return reject("invalid-document");
        seenIds.insert(doc.scriptId);
        totalBytes += doc.source.size();
        if (totalBytes > 256u * 1024u)
            return reject("payload-too-large");
        if (MimitaWorldProject::sha256Hex(doc.source) != declaredHash)
            return reject("source-hash-mismatch");
        const std::size_t declaredBytes =
            entry.value("byte_length", std::size_t{0});
        if (declaredBytes != doc.source.size())
            return reject("byte-length-mismatch");
        for (std::size_t i = 1; i < doc.capabilities.size(); ++i)
            if (doc.capabilities[i - 1] >= doc.capabilities[i])
                return reject("capabilities-not-sorted-unique");
        doc.sourceSha256 = declaredHash;
        docs.push_back(std::move(doc));
    }
    if (docs.empty())
        return reject("no-client-scripts");
    gClientRuntime.remoteActive = true;
    gClientRuntime.remoteProjectId = projectId;
    gClientRuntime.remoteDocs = std::move(docs);
    gClientRuntime.forceReload = true;
    gClientRuntime.nextPollMs = 0;
    emitEvent("luau.remote_project.received", "received", {},
              json{{"project_id", projectId},
                   {"revision", revision},
                   {"script_count", gClientRuntime.remoteDocs.size()},
                   {"bytes", totalBytes},
                   {"applied", true}});
    return true;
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
            ? !owned->attackFns.empty()
            : (!owned->interactFns.empty() ||
               (event == "interact" && !owned->interactionFns.empty())));
    }
    if (!hasCallback && gServerRuntime.interactions.empty())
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
    // The admin/test fire path reaches script interaction targets too, so the
    // same activation code is exercised without a live input edge.
    if (event == "interact" && !gServerRuntime.interactions.empty() &&
        gServerRuntime.lastTick.players)
    {
        const auto* players =
            static_cast<Players*>(gServerRuntime.lastTick.players);
        const auto player = players->find(playerId);
        if (player != players->end())
        {
            for (const ScriptVolume& target : gServerRuntime.interactions)
            {
                if (!volumeContains(target, player->second.pos))
                    continue;
                emitEvent("luau.interaction.activate", "activate", {},
                          json{{"target", target.id},
                               {"tag", target.tag},
                               {"player", playerId},
                               {"tick", t_runtime->clock}});
                for (auto& owned : gServerRuntime.scripts)
                {
                    if (!owned || owned->failed || owned->context == "client")
                        continue;
                    for (const int ref : owned->interactionFns)
                    {
                        if (owned->failed)
                            break;
                        callRefWithTable(gServerRuntime, *owned, ref,
                                         [&](lua_State* L) {
                            lua_pushinteger(L,
                                static_cast<lua_Integer>(playerId));
                            lua_setfield(L, -2, "player");
                            lua_pushinteger(L,
                                static_cast<lua_Integer>(target.id));
                            lua_setfield(L, -2, "target");
                            lua_pushstring(L, target.tag.c_str());
                            lua_setfield(L, -2, "tag");
                        });
                    }
                }
            }
        }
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
        "luau_scroll", "Forward a wheel delta to the active world script",
        "luau_scroll <delta>",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                Terminal::instance().addLog("[LUAU] usage: luau_scroll <delta>");
                return;
            }
            float delta = 0.0f;
            try { delta = std::stof(args.front()); }
            catch (...) { return; }
            auto* context = ::mimita::game::mpContextPtr();
            if (context && context->active)
                MimitaNet::mpSendServerCommand(*context, "luau_scroll " + args.front());
            else
                LuauScriptHost::pushScroll(0, delta);
            Terminal::instance().addLog("[LUAU] scroll sent");
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "agent.input", "Hold or release an agent input action for your player",
        "agent.input <attack|grab|interact> <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2)
            {
                Terminal::instance().addLog(
                    "[AGENT] usage: agent.input <attack|grab|interact> <0|1>");
                return;
            }
            auto* context = ::mimita::game::mpContextPtr();
            if (context && context->active)
                MimitaNet::mpSendServerCommand(*context,
                    "luau_input " + args[0] + " " + args[1]);
            else
                LuauScriptHost::pushInput(0, args[0],
                                          std::atoi(args[1].c_str()));
            Terminal::instance().addLog("[AGENT] input sent");
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "agent.scroll", "Send an agent wheel delta to the active world script",
        "agent.scroll <delta>",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                Terminal::instance().addLog("[AGENT] usage: agent.scroll <delta>");
                return;
            }
            auto* context = ::mimita::game::mpContextPtr();
            if (context && context->active)
                MimitaNet::mpSendServerCommand(*context, "luau_scroll " + args[0]);
            else
                LuauScriptHost::pushScroll(0, static_cast<float>(std::atof(args[0].c_str())));
            Terminal::instance().addLog("[AGENT] scroll sent");
        }}, CommandCategory::Debug);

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

// Behavior rule R-LUAU-EDIT-01 / issue-848a5ba01470
// 2026-12-10
/* purpose
 * Implement the Luau world-script runtime: per-project sandbox VMs, a reviewed
 * capability dispatcher, fixed-tick server execution, client presentation
 * execution, project loading, and bounded live reload.
 * Does NOT own physics, damage, NPC, interaction, audio, or networking; every
 * capability calls the existing owner. Does NOT expose OS, filesystem, network,
 * process, or C++ reflection to a script.
 */
#include "combat/weapon-definition.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-common.h"
#include "luau/luau-script-host.h"
#include "perf/vehicle-ai-tick-profiler.h"
#include "luau/capability-registry.h"
#include "luau/luau-app-ui.h"
#include "luau/updater-ui-script.generated.h"
#include "update/update-client.h"
#include "ai/model-service.h"
#include "vehicles/vehicle-script-capabilities.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

#include "Luau/BytecodeBuilder.h"
#include "Luau/Compiler.h"
#include "Luau/ParseResult.h"
#include "lua.h"
#include "lualib.h"

#include "audio/audio.h"
#include "editor/creative-authoring.h"
#include "camera.h"
#include "creative/creative-audio.h"
#include "creative/creative-kernel.h"
#include "creative/creative-service.h"
#include "creative/creative-video.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-runtime.h"
#include "config/material-config.h"
#include "effects/effect-part.h"
#include "effects/cosmetic-effect-presets.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "gamemode/disaster-script-registry.h"
#include "gamemode/map-config.h"
#include "gamemode/match-roles.h"
#include "game/job-bridge-module.h"
#include "game/resident-state-module.h"
#include "game/window-bridge-module.h"
#include "impact/impact-system.h"
#include "input/input-router.h"
#include "gui/ui-scale.h"
#include "gui/ui-typography.h"
#include "render/post-fx.h"
#include "replay/replay.h"
#include "replay/video-project-store.h"
#include "mapeditor/map-editor-projects.h"
#include "network/multiplayer-context.h"
#include "network/schema/packet-physical.h"
#include "network/script-sound-codes.h"
#include "network/server-gamemode.h"
#include "network/server.h"
#include "network/server-npc-admission.h"
#include "notifications/notifications.h"
#include "npc/npc.h"
#include "npc/npc-behavior.h"
#include "npc/npc-internal.h"
#include "npc/npc-template-runtime.h"
#include "network/actor-lifecycle.h"
#include "motion/motion-policy.h"
#include "entities/luau-animation-authoring.h"
#include "physics/constraints/constraint-system.h"
#include "physics/physical-entity.h"
#include "physics/ray-utils.h"
#include "rpg/rpg-profile-store.h"
#include "rpg/rpg-shop.h"
#include "world/world.h"
#include "entities/player.h"
#include "worldproject/world-project-sha256.h"
#include "worldproject/world-project-store.h"

namespace fs = std::filesystem;
using json = nlohmann::json;
using MimitaWorldProject::WorldProjectStore;

namespace ReplayWorld {
bool capabilityCall(const std::string& operation,
                    const nlohmann::json& options,
                    nlohmann::json& result, std::string& error);
}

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

std::string extractColumn(const std::string& message)
{
    // Match the shared message shape "path:line:column: ..." so compile
    // diagnostics can surface the exact authored column when available.
    for (std::size_t i = 0; i + 1 < message.size(); ++i)
    {
        if (message[i] != ':' || message[i + 1] < '0' || message[i + 1] > '9')
            continue;
        std::size_t j = i + 1;
        while (j < message.size() && message[j] >= '0' && message[j] <= '9')
            ++j;
        if (j >= message.size() || message[j] != ':')
            continue;
        std::size_t k = j + 1;
        if (k >= message.size() || message[k] < '0' || message[k] > '9')
            continue;
        std::size_t m = k;
        while (m < message.size() && message[m] >= '0' && message[m] <= '9')
            ++m;
        if (m == message.size() || message[m] == ':' ||
            std::isspace(static_cast<unsigned char>(message[m])))
            return message.substr(k, m - k);
    }
    return {};
}

struct LuauCompileOutcome
{
    bool ok = false;
    std::string bytecode;
    std::string error;
    int line = 0;
    int column = 0;
};

LuauCompileOutcome compileLuauSource(const std::string& source,
                                     const std::string& chunkName,
                                     const std::string& path)
{
    LuauCompileOutcome out;
    const std::string display = path.empty() ? chunkName : path;
    auto fail = [&](int line, int column, const std::string& message) {
        out.line = std::max(1, line);
        out.column = std::max(1, column);
        out.error = display + ":" + std::to_string(out.line) + ":" +
            std::to_string(out.column) + ": " + message;
        return out;
    };
    try
    {
        Luau::BytecodeBuilder builder;
        Luau::compileOrThrow(builder, source);
        out.bytecode = builder.getBytecode();
        if (out.bytecode.empty())
            return fail(1, 1, "Luau compiler produced no bytecode");
        out.ok = true;
        return out;
    }
    catch (const Luau::ParseErrors& errors)
    {
        const auto& list = errors.getErrors();
        if (!list.empty())
        {
            const auto& first = list.front();
            const auto& begin = first.getLocation().begin;
            return fail(static_cast<int>(begin.line) + 1,
                        static_cast<int>(begin.column) + 1,
                        first.what());
        }
        return fail(1, 1, errors.what());
    }
    catch (const Luau::ParseError& error)
    {
        const auto& begin = error.getLocation().begin;
        return fail(static_cast<int>(begin.line) + 1,
                    static_cast<int>(begin.column) + 1, error.what());
    }
    catch (const Luau::CompileError& error)
    {
        const auto& begin = error.getLocation().begin;
        return fail(static_cast<int>(begin.line) + 1,
                    static_cast<int>(begin.column) + 1, error.what());
    }
    catch (const std::exception& failure)
    {
        return fail(1, 1, failure.what());
    }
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
    bool hasStateSchema = false;
    int stateSchema = 0;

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
        else if (name == "state_schema")
        {
            try
            {
                header.hasStateSchema = true;
                header.stateSchema = std::stoi(value);
            }
            catch (const std::exception&)
            {
                header.error = "@state_schema must be an integer";
            }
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
        header.context != "server" && header.context != "client" &&
        header.context != "editor")
        header.error = "@context must be server, client or editor";
    if (header.error.empty() && header.hasStateSchema &&
        (header.stateSchema < 0 || header.stateSchema > 1000))
        header.error = "@state_schema must be 0..1000";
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

struct ScriptJob
{
    std::uint64_t id = 0;
    std::string scriptId;
    std::string kind;
    std::string state = "pending"; // pending | completed | cancelled
    std::uint64_t generation = 0;
    std::uint64_t createdTick = 0;
    std::uint64_t completeTick = 0;
    bool ready = false;
    std::string resultJson = "null";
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
    std::vector<ScriptJob> jobs;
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
    int stateSchema = 0;

    lua_State* state = nullptr;
    lua_State* thread = nullptr;
    int threadRef = LUA_NOREF;
    int stateTableRef = LUA_NOREF;
    std::uint64_t generation = 0;
    std::string restoredStateJson;
    int restoredStateSchema = -1;
    std::size_t restoredStateBytes = 0;
    bool statePreserved = false;
    bool pendingMigration = false;
    std::string pendingMigrationJson;
    int pendingMigrationSchema = 0;
    std::vector<int> jobCompleteFns;
    std::vector<int> dropFns;
    std::vector<int> tickFns;
    std::vector<int> interactFns;
    std::vector<int> attackFns;
    std::vector<int> roundPhaseFns;
    std::vector<int> rewardKillFns;
    std::vector<int> combatHitFns;
    std::vector<int> interactionFns;
    std::vector<int> objectClickFns;
    std::vector<int> objectHoverFns;
    std::vector<int> triggerTouchFns;
    std::vector<int> triggerLeaveFns;
    std::uint32_t eventSerial = 0;
    std::uint64_t lastCapabilityEmitTick = 0;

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
    std::size_t memoryDeniedBytes = 0;
    bool memoryExceeded = false;
    bool budgetExceeded = false;
    std::uint64_t execStartedMs = 0;
    std::uint64_t safepoints = 0;
    std::uint64_t safepointMax = kScriptSafepointCap;

    // Parts this script created. The host removes leftovers when the script
    // stops, unregisters, or is deleted, so a broken or deleted script cannot
    // orphan replicated bodies.
    std::vector<std::uint32_t> ownedParts;

    struct ApiCallStat
    {
        std::uint64_t calls = 0;
        std::uint64_t denied = 0;
        std::uint64_t lastEmitTick = 0;
        bool pendingEmit = false;
    };
    std::unordered_map<std::string, ApiCallStat> apiStats;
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
ScriptRuntime gEditorRuntime;
ScriptRuntime gUpdaterUiRuntime;
constexpr const char* kUpdaterUiRuntimeProject = "updater-ui-runtime";
std::atomic<std::uint64_t> gNextScriptGeneration{1};

// C07 Lua-authored video editor session state. The native Create -> Video
// menu entry launches a WorldProjectStore runtime project holding the Lua app
// script and a small session metadata file; the script drives the real C01/C04
// operation pipeline and the C09 export binding.
constexpr const char* kVideoEditorRuntimeProject = "video-editor-runtime";
bool gVideoEditorActive = false;
bool gVideoEditorCloseRequested = false;
bool gVideoEditorAudioLoaded = false;
std::string gVideoEditorProjectId;
void applyPendingVideoEditorOpen();
bool videoEditorOpenPending();
std::atomic<std::uint64_t> gNextJobId{1};

// Non-blocking inline preview client. The C09 provider owns the actual frame
// rendering/child process; this state only tracks one in-flight request and the
// latest PNG path returned to the Lua editor.
struct VideoPreviewFrameClientState {
    bool pending = false;
    std::uint64_t requestId = 0;
    std::string projectId;
    std::int64_t requestTimelineUs = -1;
    int requestWidth = 0;
    int requestHeight = 0;
    std::uint64_t requestEditEpoch = 0;
    bool hasFrame = false;
    std::int64_t frameTimelineUs = -1;
    int frameWidth = 0;
    int frameHeight = 0;
    std::uint64_t frameEditEpoch = 0;
    std::string framePath;
    nlohmann::json frameMeta = nlohmann::json::object();
};
VideoPreviewFrameClientState gVideoPreviewFrame;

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
    {
        script->memoryExceeded = true;
        script->memoryDeniedBytes = newSize;
        return nullptr;
    }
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
    {
        script->budgetExceeded = true;
        luaL_error(state, "script exceeded its execution budget");
    }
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

bool contextMatchesRole(const std::string& role, const std::string& context)
{
    if (role == "client") return context == "client";
    if (role == "editor") return context == "editor";
    return context == "server";
}

json jsonFromLua(lua_State* state, int index, int depth)
{
    if (depth > 16) return nullptr;
    const int type = lua_type(state, index);
    if (type == LUA_TNIL) return nullptr;
    if (type == LUA_TBOOLEAN) return lua_toboolean(state, index) != 0;
    if (type == LUA_TNUMBER)
    {
        const double value = lua_tonumber(state, index);
        if (std::isfinite(value) && std::floor(value) == value &&
            std::fabs(value) < 9.0e15)
            return static_cast<std::int64_t>(value);
        return value;
    }
    if (type == LUA_TSTRING)
    {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, index, &length);
        return text ? std::string(text, length) : std::string();
    }
    if (type == LUA_TTABLE)
    {
        const int absolute = index < 0 ? lua_gettop(state) + index + 1 : index;
        bool allArray = true;
        int count = 0;
        lua_pushnil(state);
        while (lua_next(state, absolute) != 0)
        {
            ++count;
            if (lua_type(state, -2) != LUA_TNUMBER) allArray = false;
            lua_pop(state, 1);
        }
        if (allArray && count > 0)
        {
            json array = json::array();
            for (int i = 1; i <= count; ++i)
            {
                lua_rawgeti(state, absolute, i);
                array.push_back(jsonFromLua(state, -1, depth + 1));
                lua_pop(state, 1);
            }
            return array;
        }
        json object = json::object();
        lua_pushnil(state);
        while (lua_next(state, absolute) != 0)
        {
            std::string key;
            if (lua_type(state, -2) == LUA_TSTRING)
            {
                std::size_t length = 0;
                const char* text = lua_tolstring(state, -2, &length);
                key = text ? std::string(text, length) : std::string();
            }
            else
            {
                lua_pop(state, 1);
                continue;
            }
            object[key] = jsonFromLua(state, -1, depth + 1);
            lua_pop(state, 1);
        }
        return object;
    }
    return nullptr;
}

void pushJson(lua_State* state, const json& value)
{
    if (value.is_null())
        lua_pushnil(state);
    else if (value.is_boolean())
        lua_pushboolean(state, value.get<bool>() ? 1 : 0);
    else if (value.is_number_unsigned())
        lua_pushnumber(state, static_cast<double>(value.get<std::uint64_t>()));
    else if (value.is_number_integer())
        lua_pushnumber(state, static_cast<double>(value.get<std::int64_t>()));
    else if (value.is_number_float())
        lua_pushnumber(state, value.get<double>());
    else if (value.is_string())
    {
        const std::string text = value.get<std::string>();
        lua_pushlstring(state, text.data(), text.size());
    }
    else if (value.is_array())
    {
        lua_createtable(state, static_cast<int>(value.size()), 0);
        int index = 1;
        for (const auto& item : value)
        {
            pushJson(state, item);
            lua_rawseti(state, -2, index++);
        }
    }
    else if (value.is_object())
    {
        lua_createtable(state, 0, static_cast<int>(value.size()));
        for (auto it = value.begin(); it != value.end(); ++it)
        {
            lua_pushlstring(state, it.key().data(), it.key().size());
            pushJson(state, it.value());
            lua_settable(state, -3);
        }
    }
    else
        lua_pushnil(state);
}

// ── Persistent per-script app state ────────────────────────────────────
// State lives in a Lua table bound to the script VM; hot reload serializes it
// to bounded JSON and restores or explicitly migrates it in the new VM.

bool pushStateTable(Script& script, lua_State* state)
{
    if (!state || script.stateTableRef == LUA_NOREF)
        return false;
    lua_rawgeti(state, LUA_REGISTRYINDEX, script.stateTableRef);
    if (!lua_istable(state, -1))
    {
        lua_pop(state, 1);
        return false;
    }
    return true;
}

bool captureScriptState(Script& script, std::string& out)
{
    out.clear();
    if (!script.state || script.stateTableRef == LUA_NOREF)
        return false;
    lua_State* state = script.state;
    const int base = lua_gettop(state);
    if (!pushStateTable(script, state))
        return false;
    const json value = jsonFromLua(state, -1, 0);
    lua_settop(state, base);
    if (!value.is_object() || value.empty())
        return false;
    const std::string dumped = value.dump();
    if (dumped.size() > 256u * 1024u)
        return false;
    out = dumped;
    return true;
}

void restoreScriptState(Script& script, const std::string& jsonText)
{
    if (!script.state || script.stateTableRef == LUA_NOREF || jsonText.empty())
        return;
    json parsed = json::parse(jsonText, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object())
        return;
    lua_State* state = script.state;
    const int base = lua_gettop(state);
    if (!pushStateTable(script, state))
        return;
    for (auto it = parsed.begin(); it != parsed.end(); ++it)
    {
        lua_pushlstring(state, it.key().data(), it.key().size());
        pushJson(state, it.value());
        lua_settable(state, -3);
    }
    lua_settop(state, base);
}

void emitScriptStateEvent(Script& script, const char* event, const char* reason,
                          const json& extra)
{
    json fields = scriptFields(script);
    if (extra.is_object())
        for (auto it = extra.begin(); it != extra.end(); ++it)
            fields[it.key()] = it.value();
    emitEvent(event, reason, {}, fields);
}

void finishPendingMigration(Script& script)
{
    if (!script.pendingMigration || !script.state)
        return;
    const int base = lua_gettop(script.state);
    // Globals defined by script source live in the sandboxed thread's
    // environment table (luaL_sandboxthread), not the frozen main globals.
    bool hasMigrator = false;
    if (script.threadRef != LUA_NOREF)
    {
        lua_rawgeti(script.state, LUA_REGISTRYINDEX, script.threadRef);
        lua_getfenv(script.state, -1);
        lua_getfield(script.state, -1, "migrateState");
        lua_remove(script.state, -2);
        lua_remove(script.state, -2);
        hasMigrator = lua_isfunction(script.state, -1) != 0;
    }
    if (!hasMigrator)
    {
        lua_settop(script.state, base);
        script.pendingMigration = false;
        emitScriptStateEvent(script, "luau.script.state.discarded",
                             "migration_missing",
                             json{{"old_schema", script.pendingMigrationSchema},
                                  {"schema", script.stateSchema},
                                  {"state_bytes", script.pendingMigrationJson.size()}});
        return;
    }
    // Call migrateState(oldSchema, oldStateTable) with the old schema data.
    json oldState = json::parse(script.pendingMigrationJson, nullptr, false);
    if (oldState.is_discarded()) oldState = json::object();
    lua_pushinteger(script.state, script.pendingMigrationSchema);
    lua_newtable(script.state);
    for (auto it = oldState.begin(); it != oldState.end(); ++it)
    {
        lua_pushlstring(script.state, it.key().data(), it.key().size());
        pushJson(script.state, it.value());
        lua_settable(script.state, -3);
    }
    script.safepoints = 0;
    script.budgetExceeded = false;
    script.memoryExceeded = false;
    script.memoryDeniedBytes = 0;
    script.execStartedMs = steadyNowMs();
    t_script = &script;
    const int status = lua_pcall(script.state, 2, 1, 0);
    t_script = nullptr;
    bool migrated = false;
    if (status == 0 && lua_istable(script.state, -1))
    {
        json newState = jsonFromLua(script.state, -1, 0);
        if (newState.is_object() && newState.dump().size() <= 256u * 1024u)
        {
            const std::string dumped = newState.dump();
            restoreScriptState(script, dumped);
            migrated = true;
        }
    }
    else if (status != 0)
    {
        emitScript(script, "luau.script.log", "migration_error",
                   stackMessage(script.state));
    }
    lua_settop(script.state, base);
    script.pendingMigration = false;
    if (!migrated)
    {
        emitScriptStateEvent(script, "luau.script.state.discarded",
                             "migration_failed",
                             json{{"old_schema", script.pendingMigrationSchema},
                                  {"schema", script.stateSchema}});
        return;
    }
    emitScriptStateEvent(script, "luau.script.state.migrated",
                         "hot_reload_migration",
                         json{{"old_schema", script.pendingMigrationSchema},
                              {"schema", script.stateSchema},
                              {"state_bytes", script.pendingMigrationJson.size()}});
}

// ── Background job bridge with VM-generation leases ────────────────────

template <typename Fill>
bool callRefWithTable(ScriptRuntime& runtime, Script& script, int ref,
                      Fill&& fill);

struct JobCompletion
{
    int runtimeSlot = 0;
    std::uint64_t jobId = 0;
    std::uint64_t generation = 0;
    std::string scriptId;
    std::string resultJson;
};

std::mutex gJobCompletionMutex;
std::vector<JobCompletion> gJobCompletions;

int runtimeSlotFor(const ScriptRuntime& runtime)
{
    if (&runtime == &gServerRuntime) return 0;
    if (&runtime == &gClientRuntime) return 1;
    return 2;
}

void completeJobBackground(int slot, std::uint64_t jobId,
                           std::uint64_t generation, const std::string& scriptId,
                           const std::string& resultJson)
{
    std::lock_guard<std::mutex> lock(gJobCompletionMutex);
    gJobCompletions.push_back(
        JobCompletion{slot, jobId, generation, scriptId, resultJson});
}

void cancelJobsForScript(ScriptRuntime& runtime, const std::string& scriptId,
                         std::uint64_t generation, const char* reason,
                         bool keepForReload = false)
{
    for (auto it = runtime.jobs.begin(); it != runtime.jobs.end();)
    {
        if (it->scriptId == scriptId && it->generation == generation &&
            it->state == "pending")
        {
            it->state = "cancelled";
            emitEvent("luau.job.cancelled", reason, {},
                      json{{"job_id", it->id},
                           {"script_id", scriptId},
                           {"generation", generation},
                           {"tick", runtime.clock},
                           {"reason", reason}});
            if (keepForReload) { ++it; continue; }
            it = runtime.jobs.erase(it);
            continue;
        }
        ++it;
    }
}

void drainJobs(ScriptRuntime& runtime)
{
    std::vector<JobCompletion> local;
    {
        std::lock_guard<std::mutex> lock(gJobCompletionMutex);
        const int slot = runtimeSlotFor(runtime);
        std::vector<JobCompletion> keep;
        keep.reserve(gJobCompletions.size());
        for (auto& completion : gJobCompletions)
        {
            if (completion.runtimeSlot == slot)
                local.push_back(std::move(completion));
            else
                keep.push_back(std::move(completion));
        }
        gJobCompletions.swap(keep);
    }
    for (const JobCompletion& completion : local)
    {
        auto job = std::find_if(runtime.jobs.begin(), runtime.jobs.end(),
            [&](const ScriptJob& candidate) {
                return candidate.id == completion.jobId;
            });
        if (job == runtime.jobs.end() || job->state != "pending" ||
            job->generation != completion.generation)
            continue;
        job->resultJson = completion.resultJson;
        job->ready = true;
    }
    for (auto it = runtime.jobs.begin(); it != runtime.jobs.end();)
    {
        ScriptJob& job = *it;
        if (job.state != "pending")
        {
            ++it;
            continue;
        }
        if (job.kind == "defer" && runtime.clock >= job.completeTick)
            job.ready = true;
        if (!job.ready)
        {
            ++it;
            continue;
        }
        Script* owner = nullptr;
        for (auto& script : runtime.scripts)
        {
            if (script && script->id == job.scriptId &&
                script->generation == job.generation &&
                !script->failed && script->state)
            {
                owner = script.get();
                break;
            }
        }
        if (!owner)
        {
            job.state = "cancelled";
            emitEvent("luau.job.cancelled", "generation_unloaded", {},
                      json{{"job_id", job.id},
                           {"script_id", job.scriptId},
                           {"generation", job.generation},
                           {"tick", runtime.clock},
                           {"reason", "generation_unloaded"}});
            ++it;
            continue;
        }
        job.state = "completed";
        const std::string kind = job.kind;
        const std::uint64_t jobId = job.id;
        emitEvent("luau.job.completed", "completed", {},
                  json{{"job_id", jobId},
                       {"script_id", owner->id},
                       {"generation", owner->generation},
                       {"kind", kind},
                       {"tick", runtime.clock}});
        const std::vector<int> callbacks = owner->jobCompleteFns;
        json parsed = json::parse(job.resultJson, nullptr, false);
        if (parsed.is_discarded()) parsed = json(nullptr);
        for (const int ref : callbacks)
        {
            if (owner->failed) break;
            callRefWithTable(runtime, *owner, ref, [&](lua_State* L) {
                lua_pushinteger(L, static_cast<lua_Integer>(jobId));
                lua_setfield(L, -2, "job_id");
                lua_pushstring(L, kind.c_str());
                lua_setfield(L, -2, "kind");
                pushJson(L, parsed);
                lua_setfield(L, -2, "result");
            });
        }
        ++it;
    }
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

CapabilityRegistry::Principal scriptPrincipal(const Script& script)
{
    CapabilityRegistry::Principal principal;
    principal.id = script.id.empty() ? std::string("console-script") : script.id;
    principal.remote = false;
    // Empty capability manifest is default-deny; only explicit declarations
    // grant permissions.
    for (const std::string& declared : script.capabilities)
    {
        principal.permissions.insert(declared);
        CapabilityRegistry::Capability entry;
        if (CapabilityRegistry::find(declared, &entry) &&
            !entry.permission.empty())
            principal.permissions.insert(entry.permission);
    }
    return principal;
}

std::uint32_t capabilityTick()
{
    return t_runtime ? static_cast<std::uint32_t>(t_runtime->clock) : 0;
}

void emitApiDenied(Script& script, const char* reason, const char* capability)
{
    json fields = scriptFields(script);
    fields["api"] = capability ? capability : "";
    fields["capability"] = capability ? capability : "";
    fields["reason_code"] = reason ? reason : "";
    fields["tick"] = capabilityTick();
    emitEvent("luau.api.denied", reason ? reason : "capability-denied",
              capability ? capability : "", fields, StructuredLevel::Important);
}

void emitApiStat(Script& script, const char* capability,
                 Script::ApiCallStat& stat, std::uint32_t tick)
{
    if (stat.calls > 0)
    {
        json extra = scriptFields(script);
        extra["calls"] = stat.calls;
        extra["aggregated"] = stat.calls > 1;
        CapabilityRegistry::emitCalled(
            capability, scriptPrincipal(script), script.context, "", 0.0,
            tick, extra);
    }
    CapabilityRegistry::emitLuauApiCall(capability, scriptFields(script),
                                        stat.calls, stat.denied, tick);
    stat.calls = 0;
    stat.denied = 0;
    stat.lastEmitTick = std::max<std::uint64_t>(1, tick);
    stat.pendingEmit = false;
    script.lastCapabilityEmitTick = stat.lastEmitTick;
}

void flushCapabilityEmits(Script& script)
{
    const std::uint32_t tick = capabilityTick();
    const std::uint64_t compareTick = std::max<std::uint64_t>(1, tick);
    const bool clockAdvances = t_runtime && t_runtime->clock > 0;
    if (clockAdvances && compareTick <= script.lastCapabilityEmitTick)
        return;
    for (auto& entry : script.apiStats)
    {
        if (!entry.second.pendingEmit)
            continue;
        emitApiStat(script, entry.first.c_str(), entry.second, tick);
        return; // at most one aggregate event per script per tick
    }
}

void recordApiUse(Script& script, const char* capability, bool denied)
{
    Script::ApiCallStat& stat = script.apiStats[capability];
    if (denied)
        ++stat.denied;
    else
        ++stat.calls;
    const std::uint32_t tick = capabilityTick();
    const std::uint64_t compareTick = std::max<std::uint64_t>(1, tick);
    const bool due = stat.lastEmitTick == 0 ||
        compareTick >= stat.lastEmitTick + 60;
    if (!due)
        return;
    const bool clockAdvances = t_runtime && t_runtime->clock > 0;
    const bool emitSlotFree = !clockAdvances ||
        compareTick > script.lastCapabilityEmitTick;
    if (emitSlotFree)
        emitApiStat(script, capability, stat, tick);
    else
        stat.pendingEmit = true;
}

bool requireCapability(Script& script, const char* capability)
{
    CapabilityRegistry::Capability entry;
    const bool known = CapabilityRegistry::find(capability, &entry);
    // Default-deny: an empty capability manifest grants nothing.
    bool allowed = false;
    for (const std::string& declared : script.capabilities)
    {
        if (declared == "*" || declared == capability ||
            (!entry.permission.empty() && declared == entry.permission))
        {
            allowed = true;
            break;
        }
    }
    if (!allowed)
    {
        emitApiDenied(script, "capability-not-declared", capability);
        recordApiUse(script, capability, true);
        CapabilityRegistry::emitDenied(
            capability, scriptPrincipal(script), script.context,
            "capability-not-declared", capability, "", capabilityTick(),
            scriptFields(script));
        return false;
    }
    if (!known)
    {
        emitApiDenied(script, "capability-not-registered", capability);
        recordApiUse(script, capability, true);
        CapabilityRegistry::emitDenied(
            capability, scriptPrincipal(script), script.context,
            "unregistered-capability", capability, "", capabilityTick(),
            scriptFields(script));
        return false;
    }
    if (!CapabilityRegistry::contextAllowed(entry, script.context))
    {
        emitApiDenied(script, "context-not-allowed", capability);
        recordApiUse(script, capability, true);
        CapabilityRegistry::emitDenied(
            capability, scriptPrincipal(script), script.context,
            "context-not-allowed", entry.permission, "", capabilityTick(),
            scriptFields(script));
        return false;
    }
    recordApiUse(script, capability, false);
    return true;
}

bool requireServer(Script& script, const char* capability)
{
    if (t_runtime && t_runtime->role == "server" && t_runtime->tick)
        return true;
    emitScript(script, "luau.authority.attempt", "server-only-api", capability);
    recordApiUse(script, capability, true);
    CapabilityRegistry::emitDenied(
        capability, scriptPrincipal(script), script.context,
        "context-not-allowed", capability, "", capabilityTick(),
        scriptFields(script));
    return false;
}

bool requireClient(Script& script, const char* capability)
{
    if (t_runtime && t_runtime->role == "client")
        return true;
    emitScript(script, "luau.authority.attempt", "client-only-api", capability);
    recordApiUse(script, capability, true);
    CapabilityRegistry::emitDenied(
        capability, scriptPrincipal(script), script.context,
        "context-not-allowed", capability, "", capabilityTick(),
        scriptFields(script));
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
    if (!script || !requireCapability(*script, "log.info"))
        return 0;
    const char* text = luaL_checkstring(L, 1);
    emitScript(*script, "luau.script.print", "print", text,
               StructuredLevel::Important); // R-CODE-EXPLORER-OUTPUT-01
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

json luaValueToJson(lua_State* L, int index, int depth = 0);

int api_world_set_labels(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "world.set_labels") ||
        !requireCapability(*script, "world.set_labels"))
        return 0;
    const nlohmann::json labels = luaValueToJson(L, 1);
    std::string error;
    const bool ok = VehicleScriptCapabilities::setWorldLabels(
        labels, activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    if (!ok) lua_pushstring(L, error.c_str());
    else lua_pushnil(L);
    return 2;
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
    const std::string preset = fieldString(L, 1, "preset", "").substr(0, 64);
    if (!preset.empty()) {
        if (!MimitaEffects::isCosmeticEffectPreset(preset)) {
            emitEvent("creative.effect.preset.rejected", preset.c_str(), {},
                      json{{"preset", preset}, {"source", "luau"},
                           {"script_id", script->id},
                           {"reason", "unknown_preset"},
                           {"label", effect.label}},
                      StructuredLevel::Errors);
            return 0;
        }
        const int spawned = MimitaEffects::spawnCosmeticEffectPreset(
            EffectPartSystem::instance(), preset, effect);
        emitEvent("creative.effect.preset.spawned", preset.c_str(), {},
                  json{{"preset", preset}, {"source", "luau"},
                       {"script_id", script->id}, {"label", effect.label},
                       {"x", effect.position.x}, {"y", effect.position.y},
                       {"z", effect.position.z}, {"spawned", spawned},
                       {"lifetime", effect.maxLifetime}});
        emitEffect(*script, "luau.effect.spawn",
                   json{{"label", effect.label}, {"preset", preset},
                        {"spawned", spawned},
                        {"replay_type", "cosmetic_preset"},
                        {"x", effect.position.x},
                        {"y", effect.position.y},
                        {"z", effect.position.z},
                        {"lifetime", effect.maxLifetime}});
        return 0;
    }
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

// ── Luau-authored motion/camera/animation policy ───────────────────────
// Server validates one bounded policy, publishes a revision for client
// prediction/presentation, and retains the last valid revision on rejection.
int api_motion_set_policy(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "motion.set_policy") ||
        !requireCapability(*script, "motion.set_policy"))
        return 0;
    const std::uint32_t tick = capabilityTick();
    if (!lua_istable(L, 1))
    {
        LuauMotionPolicy::reject(script->id, script->hash, tick,
                                 "policy must be a table");
        emitEffect(*script, "luau.motion.policy_rejected",
                   json{{"reason", "policy must be a table"}, {"tick", tick}});
        lua_pushinteger(L, 0);
        return 1;
    }
    const json spec = jsonFromLua(L, 1, 0);
    std::uint64_t revision = 0;
    std::string error;
    if (!LuauMotionPolicy::setFromJson(script->id, script->hash, tick, spec,
                                       revision, error))
    {
        LuauMotionPolicy::reject(script->id, script->hash, tick, error);
        emitEffect(*script, "luau.motion.policy_rejected",
                   json{{"reason", error}, {"tick", tick}});
        lua_pushinteger(L, 0);
        return 1;
    }
    emitEffect(*script, "luau.motion.policy_set",
               json{{"revision", revision}, {"tick", tick}});
    lua_pushinteger(L, static_cast<lua_Integer>(revision));
    return 1;
}

int api_motion_clear_policy(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "motion.clear_policy") ||
        !requireCapability(*script, "motion.clear_policy"))
        return 0;
    const std::uint32_t tick = capabilityTick();
    const bool cleared =
        LuauMotionPolicy::clear("script_clear_policy", tick);
    emitEffect(*script, "luau.motion.policy_cleared",
               json{{"cleared", cleared}, {"tick", tick}});
    lua_pushboolean(L, cleared ? 1 : 0);
    return 1;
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

// ── R-ANIM-LUA-03: full Luau skeleton-pose ownership ──────────────────────
// The server script's on_tick callback claims live actors and submits their
// complete local pose. The existing Player animation owner validates and
// applies it once; no legacy branch runs for a claimed actor.

bool parseLuauAnimationVec3(const json& value, glm::vec3& out,
                            const std::string& what, std::string& error)
{
    if (!value.is_array() || value.size() != 3 ||
        !value[0].is_number() || !value[1].is_number() || !value[2].is_number())
    {
        error = what + " must be {x,y,z}";
        return false;
    }
    out = glm::vec3(value[0].get<float>(), value[1].get<float>(),
                    value[2].get<float>());
    return true;
}

bool parseLuauAnimationPart(const json& value, const std::string& name,
                            LuauAnim::PartPose& out, std::string& error)
{
    if (!value.is_object())
    {
        error = "part " + name + " must be a table";
        return false;
    }
    out.name = name;
    out.space = value.value("space", std::string("local"));
    if (value.contains("rotation"))
    {
        if (!parseLuauAnimationVec3(value["rotation"], out.rotation,
                                    "rotation of " + name, error))
            return false;
        out.hasRotation = true;
    }
    if (value.contains("translation"))
    {
        if (!parseLuauAnimationVec3(value["translation"], out.translation,
                                    "translation of " + name, error))
            return false;
        out.hasTranslation = true;
    }
    if (value.contains("scale"))
    {
        if (!parseLuauAnimationVec3(value["scale"], out.scale,
                                    "scale of " + name, error))
            return false;
        out.hasScale = true;
    }
    if (!out.hasRotation && !out.hasTranslation && !out.hasScale)
    {
        error = "part " + name + " has no rotation/translation/scale";
        return false;
    }
    return true;
}

bool parseLuauAnimationParts(const json& table,
                             std::vector<LuauAnim::PartPose>& out,
                             std::string& error)
{
    if (!table.is_object())
    {
        error = "parts must be a table keyed by rig node";
        return false;
    }
    if (table.size() > 64)
    {
        error = "parts exceeds 64 rig nodes";
        return false;
    }
    for (auto it = table.begin(); it != table.end(); ++it)
    {
        LuauAnim::PartPose part;
        if (!parseLuauAnimationPart(it.value(), it.key(), part, error))
            return false;
        out.push_back(std::move(part));
    }
    return true;
}

Player* resolveLuauAnimationActor(std::uint32_t actorId,
                                  std::string& kind, std::string& name)
{
    Players* players = activePlayers();
    Npcs* npcs = activeNpcs();
    if (actorId == 0 || !players || !npcs)
        return nullptr;
    if (Npc* npc = findNpcById(actorId))
    {
        kind = "npc";
        name = npc->body.username;
        return &npc->body;
    }
    const auto player = players->find(actorId);
    if (player != players->end())
    {
        // Dedicated servers do not own a live render Player per remote human.
        // Player claims use the canonical virtual rig and replicate rotations.
        kind = "player";
        name = player->second.name;
        return nullptr;
    }
    return nullptr;
}

int api_animation_rig_info(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "animation.rig_info") ||
        !requireCapability(*script, "animation.rig_info"))
        return 0;
    const std::uint32_t actorId = static_cast<std::uint32_t>(
        luaL_checkinteger(L, 1));
    std::string kind;
    std::string actorName;
    Player* actor = resolveLuauAnimationActor(actorId, kind, actorName);
    if (!actor && kind.empty())
    {
        lua_pushnil(L);
        lua_pushstring(L, "actor has no live skeleton");
        return 2;
    }
    const LuauAnim::RigInfo info = LuauAnim::describeRig(actor);
    if (!info.accepted)
    {
        lua_pushnil(L);
        lua_pushstring(L, info.reason.c_str());
        return 2;
    }
    lua_newtable(L);
    lua_pushstring(L, info.rigHash.c_str());
    lua_setfield(L, -2, "rig_hash");
    lua_pushstring(L, kind.c_str());
    lua_setfield(L, -2, "actor_kind");
    lua_newtable(L);
    int index = 1;
    for (const std::string& node : info.nodes)
    {
        lua_pushstring(L, node.c_str());
        lua_rawseti(L, -2, index++);
    }
    lua_setfield(L, -2, "nodes");
    return 1;
}

int api_animation_claim(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "animation.claim") ||
        !requireCapability(*script, "animation.claim"))
        return 0;
    const std::uint32_t actorId = static_cast<std::uint32_t>(
        luaL_checkinteger(L, 1));
    json options = json::object();
    if (lua_istable(L, 2))
        options = jsonFromLua(L, 2, 0);
    std::vector<LuauAnim::PartPose> neutral;
    std::string parseError;
    if (options.contains("neutral") &&
        !parseLuauAnimationParts(options["neutral"], neutral, parseError))
    {
        emitEffect(*script, "luau.animation.claim_rejected",
                   json{{"actor_id", actorId}, {"reason", parseError},
                        {"script_hash", script->hash}, {"tick", capabilityTick()}});
        lua_pushinteger(L, 0);
        return 1;
    }
    std::string kind;
    std::string actorName;
    Player* actor = resolveLuauAnimationActor(actorId, kind, actorName);
    const std::uint64_t tick = capabilityTick();
    const LuauAnim::ClaimOutcome outcome = LuauAnim::claimActor(
        actorId, kind, actorName, actor, script->id, script->hash, tick, neutral);
    if (!outcome.accepted)
    {
        emitEffect(*script, "luau.animation.claim_rejected",
                   json{{"actor_id", actorId}, {"actor_kind", kind},
                        {"reason", outcome.reason}, {"script_hash", script->hash},
                        {"tick", tick}});
        lua_pushinteger(L, 0);
        return 1;
    }
    if (outcome.activated)
    {
        emitEvent("anim.script.activated", "luau_full", {},
                  json{{"actor_id", actorId}, {"actor", actorName},
                       {"actor_kind", kind}, {"script_id", script->id},
                       {"script_hash", script->hash}, {"revision", outcome.revision},
                       {"rig_hash", outcome.rigHash}, {"tick", tick},
                       {"owner_mode", "luau_full"},
                       {"owned_channels", "all_local_rotation_translation_scale"},
                       {"legacy_contribution", 0.0f},
                       {"neutral_parts", neutral.size()}});
    }
    lua_pushinteger(L, static_cast<lua_Integer>(outcome.revision));
    return 1;
}

int api_animation_set_pose(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "animation.set_pose") ||
        !requireCapability(*script, "animation.set_pose"))
        return 0;
    const auto started = std::chrono::steady_clock::now();
    const std::uint32_t actorId = static_cast<std::uint32_t>(
        luaL_checkinteger(L, 1));
    json payload = json::object();
    if (lua_istable(L, 2))
        payload = jsonFromLua(L, 2, 0);
    std::vector<LuauAnim::PartPose> parts;
    std::string parseError;
    static std::unordered_map<std::uint32_t, std::uint64_t> lastRejectMs;
    auto rejectPose = [&](const std::string& reason) {
        const std::uint64_t nowMs = steadyNowMs();
        if (nowMs - lastRejectMs[actorId] < 1000)
            return;
        lastRejectMs[actorId] = nowMs;
        emitEffect(*script, "luau.animation.pose_rejected",
                   json{{"actor_id", actorId}, {"reason", reason},
                        {"script_hash", script->hash}, {"tick", capabilityTick()}});
    };
    if (!payload.contains("parts") ||
        !parseLuauAnimationParts(payload["parts"], parts, parseError))
    {
        rejectPose(parseError.empty() ? "pose.parts required" : parseError);
        lua_pushinteger(L, 0);
        return 1;
    }
    const double evalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    const std::uint64_t tick = capabilityTick();
    const LuauAnim::SubmitOutcome outcome = LuauAnim::submitPose(
        actorId, script->id, script->hash, tick, parts, evalMs);
    if (!outcome.accepted)
    {
        rejectPose(outcome.reason);
        lua_pushinteger(L, 0);
        return 1;
    }
    if (outcome.sampleDue)
    {
        std::string kind;
        std::string actorName;
        resolveLuauAnimationActor(actorId, kind, actorName);
        json requested = json::object();
        for (const LuauAnim::PartPose& part : parts)
            requested[part.name] = {
                {"rotation", {part.rotation.x, part.rotation.y, part.rotation.z}},
                {"translation", {part.translation.x, part.translation.y, part.translation.z}},
                {"scale", {part.scale.x, part.scale.y, part.scale.z}},
                {"space", part.space}};
        emitEvent("anim.script.evaluated", "luau_callback", {},
                  json{{"actor_id", actorId}, {"actor", actorName},
                       {"actor_kind", kind}, {"script_id", script->id},
                       {"script_hash", script->hash}, {"revision", outcome.revision},
                       {"pose_revision", outcome.poseRevision},
                       {"pose_intent_id", outcome.intentId},
                       {"rig_hash", outcome.rigHash}, {"tick", tick},
                       {"evaluation_ms", evalMs},
                       {"input_snapshot_tick", tick},
                       {"owner_mode", "luau_full"},
                       {"owned_channels", "all_local_rotation_translation_scale"},
                       {"ownership_mask", "full_skeleton"},
                       {"legacy_contribution", 0.0f},
                       {"validation", "accepted"},
                       {"requested_parts", requested}});
    }
    lua_pushinteger(L, static_cast<lua_Integer>(outcome.poseRevision));
    return 1;
}

void closeLuauAnimationScript(const std::string& scriptId)
{
    LuauAnim::closeScript(scriptId);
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
    // caller can still override hp/loadout/weapon explicitly. An authored
    // template (map NpcPreset) can supply the role and template-owned defaults.
    std::string roleId =
        fieldString(L, 1, "role",
                    fieldString(L, 1, "preset", "")).substr(0, 64);
    const std::string templateId =
        fieldString(L, 1, "template",
                    fieldString(L, 1, "npc_template", "")).substr(0, 64);
    MimitaNpcTemplate::TemplateData npcTemplate;
    bool hasTemplate = false;
    if (!templateId.empty())
    {
        const bool templateFound =
            MimitaNpcTemplate::findTemplate(templateId, npcTemplate);
        if (!templateFound || !npcTemplate.enabled)
        {
            emitEffect(*script, "luau.actor.spawn.rejected",
                       json{{"name", fieldString(L, 1, "name", "luau_npc")},
                            {"template", templateId},
                            {"reason", templateFound
                                ? "template_disabled" : "unknown_template"}});
            lua_pushinteger(L, 0);
            return 1;
        }
        hasTemplate = true;
        if (roleId.empty())
            roleId = npcTemplate.roleId;
    }
    const std::string spawnZone = fieldString(L, 1, "spawn_zone", "").substr(0, 128);
    if (!spawnZone.empty())
    {
        const MapEntity* zone = MapConfigRegistry::instance().findEntity(spawnZone);
        if (!zone || zone->type != "monster_zone" || !activeNpcs())
        {
            emitEffect(*script, "luau.actor.spawn.rejected",
                       json{{"reason", "invalid_spawn_zone"}, {"spawn_zone", spawnZone}});
            lua_pushinteger(L, 0);
            return 1;
        }
    }
    const MatchRoleDefinition* role = roleId.empty()
        ? nullptr : MatchRoleRegistry::instance().get(roleId);
    if (!roleId.empty() && !role)
    {
        emitEffect(*script, "luau.actor.spawn.rejected",
                   json{{"name", fieldString(L, 1, "name", "luau_npc")},
                        {"role", roleId}, {"template", templateId},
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
        // The hot NPC behavior module reads tuning.aggression; propagate the
        // authored profile aggression so zero-aggression idle stays idle.
        if (npc->behavior.active && npc->behavior.aggression >= 0.0f)
            npc->tuning.aggression = npc->behavior.aggression;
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
    if (hasTemplate)
    {
        // R-NPC-TEMPLATE-UPDATE-01 / R-NPC-IDLE-ANIM-01: template fields own
        // the spawn identity for this instance; existing actors keep their ID
        // and binding revision for future-mode updates.
        if (!npcTemplate.appearance.empty())
        {
            npc->avatarName = npcTemplate.appearance;
            npc->avatarIsPlaceholder = false;
        }
        if (!npcTemplate.movementProfile.empty())
            npc->movementProfileId = npcTemplate.movementProfile;
        MimitaNpcTemplate::Binding binding;
        binding.actorId = id;
        binding.templateId = npcTemplate.id;
        binding.revision = npcTemplate.revision;
        binding.avatar = npc->avatarName;
        binding.animation = npcTemplate.animation;
        MimitaNpcTemplate::bindActor(binding);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "npc.template.spawned", std::to_string(id),
            "NPC instance spawned from authored template revision", 0,
            json{{"actor", id}, {"name", name},
                 {"template", npcTemplate.id},
                 {"template_revision", npcTemplate.revision},
                 {"update_mode", npcTemplate.updateMode},
                 {"avatar", npc->avatarName},
                 {"animation", npcTemplate.animation}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (Npcs* npcs = activeNpcs())
    {
        MimitaNet::admitServerNpc(*npcs, *npc, "luau.actor.spawn");
        if (!spawnZone.empty())
        {
            const auto admitted = npcs->find(id);
            if (admitted != npcs->end())
                admitted->second.spawnZoneId = spawnZone;
        }
    }
    emitEffect(*script, "luau.actor.spawn",
               json{{"actor", id},
                    {"name", name},
                    {"role", roleId},
                    {"behavior", behavior},
                    {"team", npc->body.matchTeam},
                    {"hp", npc->body.currentHp},
                    {"max_hp", npc->body.maxHp},
                    {"avatar", npc->avatarName},
                    {"template", hasTemplate ? npcTemplate.id : std::string()},
                    {"template_revision", hasTemplate ? npcTemplate.revision : 0},
                    {"template_update_mode", hasTemplate ? npcTemplate.updateMode : std::string()},
                    {"animation", hasTemplate ? npcTemplate.animation : std::string()},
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
        MimitaNpcTemplate::unbindActor(static_cast<std::uint32_t>(id));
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

// R-PAYLOAD-LUAU-NAV-01: project the server's objective without duplicating
// its simulation. Bound the route so a script cannot allocate unbounded data.
int api_objective_get_state(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "objective.get_state") ||
        !requireCapability(*script, "objective.get_state"))
        return 0;
    const auto& mode = MimitaNet::serverGamemodeState();
    const auto& payload = mode.payloadRuntime;
    if (!mode.payloadMode || !payload.active || payload.routePoints.empty() ||
        payload.routePoints.size() > 256 ||
        payload.routePoints.size() != payload.cumulativeDistances.size())
    {
        lua_pushnil(L);
        return 1;
    }
    auto numberField = [L](const char* key, double value) {
        lua_pushnumber(L, value);
        lua_setfield(L, -2, key);
    };
    auto positionField = [&](const char* key, const glm::vec3& pos) {
        lua_createtable(L, 0, 3);
        numberField("x", pos.x);
        numberField("y", pos.y);
        numberField("z", pos.z);
        lua_setfield(L, -2, key);
    };
    lua_createtable(L, 0, 7);
    lua_pushstring(L, "payload");
    lua_setfield(L, -2, "kind");
    positionField("position", payload.cartPosition);
    numberField("attacker_team", payload.attackerTeam);
    numberField("defender_team", payload.defenderTeam);
    numberField("distance", payload.distanceTravelled);
    numberField("total_distance", payload.totalDistance);
    lua_createtable(L, static_cast<int>(payload.routePoints.size()), 0);
    for (std::size_t i = 0; i < payload.routePoints.size(); ++i)
    {
        const glm::vec3& pos = payload.routePoints[i];
        lua_createtable(L, 0, 4);
        numberField("x", pos.x);
        numberField("y", pos.y);
        numberField("z", pos.z);
        numberField("distance", payload.cumulativeDistances[i]);
        lua_rawseti(L, -2, static_cast<int>(i + 1));
    }
    lua_setfield(L, -2, "route");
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
    if (!script || !requireCapability(*script, "log.warn"))
        return 0;
    const char* text = luaL_checkstring(L, 1);
    emitScript(*script, "luau.script.log", "warn", text,
               StructuredLevel::Important);
    return 0;
}

int api_log_error(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "log.error"))
        return 0;
    const char* text = luaL_checkstring(L, 1);
    emitScript(*script, "luau.script.log", "error", text,
               StructuredLevel::Important);
    return 0;
}

// R-NPC-GOAL-01: bounded authored-goal lifetime and unique decision identity.
// The host rejects malformed requests visibly; the native NpcSystem owns
// arbitration/acceptance and reports the movement outcome.
static std::atomic<std::uint64_t> gNpcGoalDecisionSerial{1};
constexpr double kMaxScriptGoalSeconds = 600.0;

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
    const std::uint32_t callTick = capabilityTick();
    auto reject = [&](const char* reasonCode, const std::string& reason,
                      int actor = 0) {
        emitEffect(*script, "luau.world.npc_goal.rejected",
                   json{{"accepted", false}, {"reason_code", reasonCode},
                        {"reason", reason}, {"actor", actor},
                        {"tick", callTick}});
        lua_pushinteger(L, 0);
        return 1;
    };

    NpcGoal goal;
    const std::string kind = fieldString(L, 2, "kind", "reach");
    if (kind == "follow") goal.kind = NpcGoalKind::FollowActor;
    else if (kind == "maintain") goal.kind = NpcGoalKind::MaintainDistance;
    else if (kind == "flee") goal.kind = NpcGoalKind::FleeActor;
    else if (kind == "los") goal.kind = NpcGoalKind::ReachLineOfSight;
    else if (kind == "explore") goal.kind = NpcGoalKind::Explore;
    else if (kind == "reach") goal.kind = NpcGoalKind::ReachPosition;
    else return reject("invalid_kind", "unknown goal kind " + kind);
    const double rawX = fieldNumber(L, 2, "x", 0.0);
    const double rawY = fieldNumber(L, 2, "y", 0.0);
    const double rawZ = fieldNumber(L, 2, "z", 0.0);
    if (!std::isfinite(rawX) || !std::isfinite(rawY) || !std::isfinite(rawZ))
        return reject("invalid_position", "goal position must be finite");
    goal.targetPos = glm::vec3(static_cast<float>(rawX),
                               static_cast<float>(rawY),
                               static_cast<float>(rawZ));
    const double rawActor = fieldNumber(L, 2, "actor_id", 0.0);
    if (!std::isfinite(rawActor) || rawActor < 0.0)
        return reject("invalid_actor", "target actor_id must be non-negative");
    goal.targetActorId = static_cast<std::uint32_t>(rawActor);
    const double rawTolerance = fieldNumber(L, 2, "tolerance", 1.0);
    const double rawDistance = fieldNumber(L, 2, "desired_distance", 0.0);
    if (!std::isfinite(rawTolerance) || rawTolerance < 0.0)
        return reject("invalid_tolerance",
                      "tolerance must be finite and non-negative");
    if (!std::isfinite(rawDistance) || rawDistance < 0.0)
        return reject("invalid_distance",
                      "desired_distance must be finite and non-negative");
    goal.tolerance = static_cast<float>(rawTolerance);
    goal.desiredDistance = static_cast<float>(rawDistance);
    const double seconds = fieldNumber(L, 2, "duration_seconds", 5.0);
    if (!std::isfinite(seconds) || seconds <= 0.0 ||
        seconds > kMaxScriptGoalSeconds)
        return reject("invalid_duration", "duration_seconds must be in (0, 600]");
    const int ticks = std::max(1, static_cast<int>(std::lround(
        seconds * kSecondsToTicks)));
    const std::string label = fieldString(L, 2, "label", "").substr(0, 64);

    struct Accepted { std::uint32_t actor; std::uint64_t decisionId; };
    std::vector<Accepted> accepted;
    auto request = [&](std::uint32_t id) {
        const std::uint64_t decisionId =
            gNpcGoalDecisionSerial.fetch_add(1, std::memory_order_relaxed);
        NpcScriptGoalOrigin origin;
        origin.decisionId = decisionId;
        origin.scriptId = script->id;
        origin.sourceHash = script->hash;
        origin.requestTick = callTick;
        origin.label = label;
        if (id != 0 && npcRequestScriptGoal(*system, id, goal, ticks, origin))
        {
            accepted.push_back({id, decisionId});
            return;
        }
        emitEffect(*script, "luau.world.npc_goal.rejected",
                   json{{"actor", id}, {"decision_id", decisionId},
                        {"accepted", false}, {"reason_code", "unknown_actor"},
                        {"reason", "no living NPC with this actor id"},
                        {"kind", kind}, {"tick", callTick}});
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
    for (const Accepted& item : accepted)
    {
        emitEffect(*script, "luau.world.npc_goal",
                   json{{"actor", item.actor},
                        {"actor_id", item.actor},
                        {"decision_id", item.decisionId},
                        {"accepted", true},
                        {"count", accepted.size()},
                        {"kind", kind},
                        {"ticks", ticks},
                        {"x", rawX}, {"y", rawY}, {"z", rawZ},
                        {"tolerance", rawTolerance},
                        {"desired_distance", rawDistance},
                        {"target_actor", goal.targetActorId},
                        {"label", label},
                        {"tick", callTick}});
    }
    lua_pushinteger(L, static_cast<lua_Integer>(accepted.size()));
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

// R-NPC-MOVE-01: bounded raw NPC movement input from server Luau. The host
// validates/normalizes the request and emits one accepted row per actor with a
// unique decision_id; the native NpcSystem owns arbitration, application and
// the one-shot outcome/distance record.
static std::atomic<std::uint64_t> gNpcMoveInputDecisionSerial{1};
constexpr double kMaxScriptMoveInputSeconds = 30.0;

int api_npc_set_move_input(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "npc.set_move_input") ||
        !requireCapability(*script, "npc.set_move_input"))
        return 0;
    NpcSystem* system = (t_runtime && t_runtime->tick && t_runtime->tick->npcSystem)
        ? static_cast<NpcSystem*>(t_runtime->tick->npcSystem) : nullptr;
    if (!system)
        return 0;
    const std::uint32_t callTick = capabilityTick();
    auto reject = [&](const char* reasonCode, const std::string& reason,
                      int actor = 0) {
        emitEffect(*script, "luau.world.npc_move_input.rejected",
                   json{{"accepted", false}, {"reason_code", reasonCode},
                        {"reason", reason}, {"actor", actor},
                        {"tick", callTick}});
        lua_pushinteger(L, 0);
        return 1;
    };
    if (!lua_istable(L, 2))
        return reject("invalid_input", "input must be a table");
    const double rawX = fieldNumber(L, 2, "x", 0.0);
    const double rawY = fieldNumber(L, 2, "y", 0.0);
    if (!std::isfinite(rawX) || !std::isfinite(rawY))
        return reject("invalid_direction", "x and y must be finite");
    double x = rawX;
    double y = rawY;
    const double len = std::sqrt(x * x + y * y);
    if (len > 1.0)
    {
        x /= len;
        y /= len;
    }
    else if (len <= 0.0005)
    {
        x = 0.0;
        y = 0.0;
    }
    const bool jump = fieldBool(L, 2, "jump", false);
    const bool dash = fieldBool(L, 2, "dash", false);
    const bool downDash = fieldBool(L, 2, "down_dash", false);
    const bool sprint = fieldBool(L, 2, "sprint", false);
    const bool crouch = fieldBool(L, 2, "crouch", false);
    const double rawLookPitch = fieldNumber(L, 2, "look_pitch_deg", 0.0);
    const double rawLookYaw = fieldNumber(L, 2, "look_yaw_deg", 0.0);
    if (!std::isfinite(rawLookPitch) || rawLookPitch < -89.0 ||
        rawLookPitch > 89.0)
        return reject("invalid_look",
                      "look_pitch_deg must be finite and in [-89, 89]");
    if (!std::isfinite(rawLookYaw) || rawLookYaw < -180.0 ||
        rawLookYaw > 180.0)
        return reject("invalid_look",
                      "look_yaw_deg must be finite and in [-180, 180]");
    const double seconds = fieldNumber(L, 2, "duration_seconds", 2.0);
    if (!std::isfinite(seconds) || seconds <= 0.0 ||
        seconds > kMaxScriptMoveInputSeconds)
        return reject("invalid_duration",
                      "duration_seconds must be in (0, 30]");
    const int ticks = std::max(1, static_cast<int>(std::lround(
        seconds * kSecondsToTicks)));

    struct Accepted { std::uint32_t actor; std::uint64_t decisionId; };
    std::vector<Accepted> accepted;
    auto request = [&](std::uint32_t id) {
        const std::uint64_t decisionId =
            gNpcMoveInputDecisionSerial.fetch_add(1, std::memory_order_relaxed);
        NpcScriptMoveInputRequest req;
        req.decisionId = decisionId;
        req.scriptId = script->id;
        req.sourceHash = script->hash;
        req.requestTick = callTick;
        req.moveX = static_cast<float>(x);
        req.moveY = static_cast<float>(y);
        req.jump = jump;
        req.dash = dash;
        req.downDash = downDash;
        req.sprint = sprint;
        req.crouch = crouch;
        req.lookPitchDeg = static_cast<float>(rawLookPitch);
        req.lookYawDeg = static_cast<float>(rawLookYaw);
        req.ticks = ticks;
        if (id != 0 && npcSetScriptMoveInput(*system, id, req))
        {
            accepted.push_back({id, decisionId});
            return;
        }
        emitEffect(*script, "luau.world.npc_move_input.rejected",
                   json{{"actor", id}, {"decision_id", decisionId},
                        {"accepted", false}, {"reason_code", "unknown_actor"},
                        {"reason", "no living NPC with this actor id"},
                        {"x", x}, {"y", y}, {"ticks", ticks},
                        {"tick", callTick}});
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
    for (const Accepted& item : accepted)
    {
        emitEffect(*script, "luau.world.npc_move_input",
                   json{{"actor", item.actor},
                        {"actor_id", item.actor},
                        {"decision_id", item.decisionId},
                        {"accepted", true},
                        {"count", accepted.size()},
                        {"x", x}, {"y", y},
                        {"jump", jump}, {"dash", dash},
                        {"down_dash", downDash},
                        {"sprint", sprint}, {"crouch", crouch},
                        {"look_pitch_deg", rawLookPitch},
                        {"look_yaw_deg", rawLookYaw},
                        {"duration_seconds", seconds},
                        {"ticks", ticks}, {"tick", callTick}});
    }
    lua_pushinteger(L, static_cast<lua_Integer>(accepted.size()));
    return 1;
}

int api_npc_clear_move_input(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "npc.clear_move_input") ||
        !requireCapability(*script, "npc.clear_move_input"))
        return 0;
    NpcSystem* system = (t_runtime && t_runtime->tick && t_runtime->tick->npcSystem)
        ? static_cast<NpcSystem*>(t_runtime->tick->npcSystem) : nullptr;
    if (!system)
        return 0;
    int cleared = 0;
    auto clear = [&](std::uint32_t id) {
        npcClearScriptMoveInput(*system, id);
        ++cleared;
    };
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
    emitEffect(*script, "luau.world.npc_move_input_cleared",
               json{{"count", cleared}});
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

int api_ui_get_scale(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "ui.get_scale")) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, UiScale::current());
    return 1;
}

int api_ui_set_scale(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "ui.set_scale")) {
        lua_pushnil(L);
        return 1;
    }
    const double requested = luaL_checknumber(L, 1);
    const float actual = UiScale::set(static_cast<float>(requested), "lua", true);
    lua_pushnumber(L, actual);
    return 1;
}

int api_ui_get_typography(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "ui.get_typography")) {
        lua_pushnil(L);
        return 1;
    }
    const nlohmann::json s = UiTypography::status();
    lua_newtable(L);
    lua_pushnumber(L, s.value("text_scale", 1.0)); lua_setfield(L, -2, "text_scale");
    lua_pushnumber(L, s.value("dpi_scale", 1.0)); lua_setfield(L, -2, "dpi_scale");
    lua_pushstring(L, s.value("font_family", "default").c_str()); lua_setfield(L, -2, "font_family");
    const auto& typo = s["typography"];
    lua_pushnumber(L, typo.value("body_size", 16.0)); lua_setfield(L, -2, "body_size");
    lua_pushnumber(L, typo.value("label_size", 16.0)); lua_setfield(L, -2, "label_size");
    lua_pushnumber(L, typo.value("button_size", 16.0)); lua_setfield(L, -2, "button_size");
    lua_pushnumber(L, typo.value("heading_size", 24.0)); lua_setfield(L, -2, "heading_size");
    lua_pushnumber(L, typo.value("small_text_size", 14.0)); lua_setfield(L, -2, "small_text_size");
    lua_pushnumber(L, typo.value("minimum_readable_size", 14.0)); lua_setfield(L, -2, "minimum_readable_size");
    return 1;
}

int api_update_get_snapshot(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "update.get_snapshot")) {
        lua_pushnil(L);
        return 1;
    }
    const UpdateClient::UpdateState& state = UpdateClient::state();
    const UpdateClient::BuildInfo& build = UpdateClient::buildInfo();
    lua_newtable(L);
    lua_pushstring(L, state.state.c_str()); lua_setfield(L, -2, "state");
    lua_pushstring(L, state.channel.empty() ? build.channel.c_str() : state.channel.c_str()); lua_setfield(L, -2, "channel");
    lua_pushstring(L, state.installedBuildId.c_str()); lua_setfield(L, -2, "installed_build_id");
    lua_pushstring(L, state.candidateBuildId.c_str()); lua_setfield(L, -2, "candidate_build_id");
    lua_pushstring(L, build.buildId.c_str()); lua_setfield(L, -2, "active_build_id");
    lua_pushstring(L, state.message.c_str()); lua_setfield(L, -2, "message");
    lua_pushstring(L, state.reasonCode.c_str()); lua_setfield(L, -2, "reason_code");
    lua_pushboolean(L, state.autoDownload ? 1 : 0); lua_setfield(L, -2, "auto_download");
    lua_pushstring(L, state.restartBehavior.c_str()); lua_setfield(L, -2, "restart_behavior");
    lua_pushnumber(L, state.percent); lua_setfield(L, -2, "percent");
    lua_pushnumber(L, static_cast<double>(state.bytesDone)); lua_setfield(L, -2, "bytes_done");
    lua_pushnumber(L, static_cast<double>(state.bytesTotal)); lua_setfield(L, -2, "bytes_total");
    lua_pushboolean(L, UpdateClient::isPromptActive() ? 1 : 0); lua_setfield(L, -2, "prompt_active");
    lua_pushboolean(L, UpdateClient::uiOpenRequested() ? 1 : 0); lua_setfield(L, -2, "ui_open");
    lua_pushboolean(L, UpdateClient::luauUiActive() ? 1 : 0); lua_setfield(L, -2, "luau_active");
    return 1;
}

int api_update_ui_report(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "update.ui_report")) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const char* phase = lua_isstring(L, 1) ? lua_tostring(L, 1) : "";
    const char* detail = lua_isstring(L, 2) ? lua_tostring(L, 2) : "";
    std::string safePhase(phase ? phase : "");
    std::string safeDetail(detail ? detail : "");
    if (safePhase.size() > 48) safePhase.resize(48);
    if (safeDetail.size() > 120) safeDetail.resize(120);
    if (safePhase.empty()) { lua_pushboolean(L, 0); return 1; }
    UpdateClient::reportLuauUi(safePhase, safeDetail);
    lua_pushboolean(L, 1);
    return 1;
}

int api_update_set_preferences(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "update.set_preferences")) {
        lua_pushboolean(L, 0);
        return 1;
    }
    if (!lua_istable(L, 1)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const UpdateClient::UpdateState& state = UpdateClient::state();
    std::string channel = state.channel.empty() ? "stable" : state.channel;
    bool autoDownload = state.autoDownload;
    std::string restart = state.restartBehavior.empty() ? "ask" : state.restartBehavior;
    lua_getfield(L, 1, "channel");
    if (lua_isstring(L, -1)) channel = lua_tostring(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, 1, "auto_download");
    if (lua_isboolean(L, -1)) autoDownload = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    lua_getfield(L, 1, "restart_behavior");
    if (lua_isstring(L, -1)) restart = lua_tostring(L, -1);
    lua_pop(L, 1);
    if (channel != "stable" && channel != "unstable") { lua_pushboolean(L, 0); return 1; }
    if (restart != "ask" && restart != "next_launch" && restart != "auto_safe_menu") { lua_pushboolean(L, 0); return 1; }
    const std::string detail = "channel=" + channel + ",auto_download=" +
        (autoDownload ? "true" : "false") + ",restart=" + restart;
    const bool ok = UpdateClient::writeSettingsCommand(channel, autoDownload, restart);
    if (ok) UpdateClient::reportUiAction("set_preferences", detail);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_update_request(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "update.request")) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const char* action = lua_isstring(L, 1) ? lua_tostring(L, 1) : "";
    const UpdateClient::UpdateState& state = UpdateClient::state();
    const std::string buildId = state.candidateBuildId.empty() ? state.buildId : state.candidateBuildId;
    if (std::string(action) == "open_ui") {
        UpdateClient::openSettingsUi();
        UpdateClient::reportUiAction("open_ui", "from_luau");
        lua_pushboolean(L, 1);
        return 1;
    }
    if (std::string(action) == "close_ui") {
        UpdateClient::closeSettingsUi();
        UpdateClient::reportUiAction("close_ui", "from_luau");
        lua_pushboolean(L, 1);
        return 1;
    }
    std::string command;
    if (std::string(action) == "check_now") command = "check_now";
    else if (std::string(action) == "accept") command = "accept";
    else if (std::string(action) == "dismiss") command = "dismiss";
    else if (std::string(action) == "restart_now") command = "exit";
    else { lua_pushboolean(L, 0); return 1; }
    if (command != "check_now" && (buildId.empty() || !UpdateClient::isPromptActive())) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const bool ok = UpdateClient::writeCommand(command, buildId);
    if (ok) UpdateClient::reportUiAction(std::string(action), buildId);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_ui_set_typography(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "ui.set_typography")) {
        lua_pushnil(L);
        return 1;
    }
    if (!lua_istable(L, 1)) {
        lua_pushnil(L);
        return 1;
    }
    auto field = [&](const char* key) -> double {
        lua_getfield(L, 1, key);
        double v = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : 0.0;
        lua_pop(L, 1);
        return v;
    };
    lua_getfield(L, 1, "text_scale");
    if (lua_isnumber(L, -1)) UiTypography::setTextScale(static_cast<float>(lua_tonumber(L, -1)), "lua", true);
    lua_pop(L, 1);
    const char* roles[] = {"body", "label", "button", "heading", "small", nullptr};
    for (int i = 0; roles[i]; ++i) {
        char key[32]; std::snprintf(key, sizeof(key), "%s_size", roles[i]);
        double v = field(key);
        if (v > 0.0) UiTypography::setRoleSize(roles[i], static_cast<float>(v), "lua", true);
    }
    lua_getfield(L, 1, "font_family");
    bool familyOk = true;
    if (lua_isstring(L, -1)) {
        familyOk = UiTypography::setFontFamily(lua_tostring(L, -1), "lua", true);
    }
    lua_pop(L, 1);
    if (!familyOk) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, UiTypography::textScale());
    return 1;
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

int api_game_request_map(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "game.request_map") ||
        !requireCapability(*script, "game.request_map"))
        return 0;
    const char* mapArg = luaL_optstring(L, 1, "");
    const std::string mapId = mapArg ? mapArg : "";
    bool accepted = false;
    if (!mapId.empty() && mapId.size() <= 96)
    {
        // The native map loader validates the id and rejects missing maps.
        MimitaNet::serverGamemodeRequestMapChange(mapId);
        accepted = true;
    }
    emitEffect(*script, "luau.game.request_map",
               json{{"map", mapId}, {"accepted", accepted}});
    lua_pushboolean(L, accepted ? 1 : 0);
    return 1;
}

int api_game_mode(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "game.mode") ||
        !requireCapability(*script, "game.mode"))
        return 0;
    const std::string mode = MimitaNet::serverGamemodeState().matchMode;
    lua_pushlstring(L, mode.data(), mode.size());
    return 1;
}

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

void pushJsonToLua(lua_State* L, const json& value)
{
    if (value.is_null())
    {
        lua_pushnil(L);
    }
    else if (value.is_boolean())
    {
        lua_pushboolean(L, value.get<bool>() ? 1 : 0);
    }
    else if (value.is_number_integer())
    {
        lua_pushinteger(L, static_cast<lua_Integer>(value.get<long long>()));
    }
    else if (value.is_number())
    {
        lua_pushnumber(L, value.get<double>());
    }
    else if (value.is_string())
    {
        lua_pushstring(L, value.get<std::string>().c_str());
    }
    else if (value.is_array())
    {
        lua_newtable(L);
        int index = 1;
        for (const auto& item : value)
        {
            pushJsonToLua(L, item);
            lua_rawseti(L, -2, index++);
        }
    }
    else if (value.is_object())
    {
        lua_newtable(L);
        for (auto it = value.begin(); it != value.end(); ++it)
        {
            pushJsonToLua(L, it.value());
            lua_setfield(L, -2, it.key().c_str());
        }
    }
    else
    {
        lua_pushnil(L);
    }
}

CapabilityRegistry::Principal principalFromLuaOptions(
    lua_State* L, int index, const Script& script, bool& remote)
{
    CapabilityRegistry::Principal principal = scriptPrincipal(script);
    remote = false;
    if (!lua_istable(L, index))
        return principal;
    lua_getfield(L, index, "remote");
    if (lua_isboolean(L, -1))
        remote = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    lua_getfield(L, index, "principal");
    if (lua_isstring(L, -1))
        principal.id = lua_tostring(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, index, "permissions");
    if (lua_istable(L, -1))
    {
        principal.permissions.clear();
        lua_pushnil(L);
        while (lua_next(L, -2) != 0)
        {
            if (lua_isstring(L, -1))
                principal.permissions.insert(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    principal.remote = remote;
    return principal;
}

int api_functions_list(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "functions.list"))
        return 0;
    std::string filter;
    if (lua_isstring(L, 1))
        filter = lua_tostring(L, 1);
    bool remote = false;
    const CapabilityRegistry::Principal principal =
        principalFromLuaOptions(L, 2, *script, remote);
    const std::vector<CapabilityRegistry::Capability> entries =
        CapabilityRegistry::list(filter, principal, remote);
    CapabilityRegistry::emitListEvents("lua_list", filter, entries,
                                       principal, remote, capabilityTick(),
                                       scriptFields(*script));
    lua_newtable(L);
    int index = 1;
    for (const auto& entry : entries)
    {
        pushJsonToLua(L, CapabilityRegistry::capabilityJson(entry));
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

int api_functions_describe(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "functions.describe"))
        return 0;
    const char* name = luaL_checkstring(L, 1);
    bool remote = false;
    const CapabilityRegistry::Principal principal =
        principalFromLuaOptions(L, 2, *script, remote);
    CapabilityRegistry::Capability entry;
    std::string reasonCode;
    std::string requiredCapability;
    if (!CapabilityRegistry::describe(name ? name : "", principal, remote,
                                      entry, reasonCode, requiredCapability))
    {
        emitApiDenied(*script, reasonCode.c_str(), name ? name : "");
        CapabilityRegistry::emitDenied(name ? name : "", principal,
                                       script->context, reasonCode,
                                       requiredCapability, "",
                                       capabilityTick(), scriptFields(*script));
        return 0;
    }
    CapabilityRegistry::emitDescribed(entry, principal, "lua_describe",
                                      capabilityTick(), scriptFields(*script));
    pushJsonToLua(L, CapabilityRegistry::capabilityJson(entry));
    return 1;
}

int api_functions_call(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "functions.call"))
        return 0;
    const char* nameText = luaL_checkstring(L, 1);
    const std::string name = nameText ? nameText : "";
    CapabilityRegistry::Capability entry;
    std::string reasonCode;
    std::string requiredCapability;
    if (!CapabilityRegistry::authorizeCall(name, scriptPrincipal(*script),
                                           script->context, false, entry,
                                           reasonCode, requiredCapability))
    {
        emitApiDenied(*script, reasonCode.c_str(), name.c_str());
        CapabilityRegistry::emitDenied(name, scriptPrincipal(*script),
                                       script->context, reasonCode,
                                       requiredCapability, "",
                                       capabilityTick(), scriptFields(*script));
        return 0;
    }
    if (entry.kind != "lua")
    {
        emitApiDenied(*script, "not-lua-callable", name.c_str());
        CapabilityRegistry::emitDenied(name, scriptPrincipal(*script),
                                       script->context, "not-lua-callable",
                                       entry.permission, "", capabilityTick(),
                                       scriptFields(*script));
        return 0;
    }
    const int originalTop = lua_gettop(L);
    const int nargs = originalTop - 1;
    lua_getglobal(L, "mimita");
    const std::size_t dot = name.find('.');
    if (dot != std::string::npos)
    {
        const std::string ns = name.substr(0, dot);
        const std::string field = name.substr(dot + 1);
        lua_getfield(L, -1, ns.c_str());
        lua_remove(L, -2);
        lua_getfield(L, -1, field.c_str());
        lua_remove(L, -2);
    }
    else
    {
        lua_getfield(L, -1, name.c_str());
        lua_remove(L, -2);
    }
    if (!lua_isfunction(L, -1))
    {
        lua_pop(L, 1);
        CapabilityRegistry::emitDenied(name, scriptPrincipal(*script),
                                       script->context, "binding-not-callable",
                                       entry.permission, "", capabilityTick(),
                                       scriptFields(*script));
        return 0;
    }
    lua_insert(L, 2);
    const int status = lua_pcall(L, nargs, LUA_MULTRET, 0);
    if (status != 0)
    {
        const std::string error = stackMessage(L);
        luaL_error(L, "%s", error.c_str());
        return 0;
    }
    return lua_gettop(L) - 1;
}

// ── Vehicle AI capabilities (docs/specs/gamemodes/vehicle-ai.md) ───────

json luaValueToJson(lua_State* L, int index, int depth)
{
    if (depth > 8)
        return nullptr;
    const int type = lua_type(L, index);
    if (type == LUA_TNIL)
        return nullptr;
    if (type == LUA_TBOOLEAN)
        return lua_toboolean(L, index) != 0;
    if (type == LUA_TNUMBER)
    {
        const double value = lua_tonumber(L, index);
        if (std::isfinite(value) && value == std::floor(value) &&
            std::fabs(value) < 9.0e15)
            return static_cast<int64_t>(value);
        return value;
    }
    if (type == LUA_TSTRING)
    {
        std::size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        return std::string(text ? text : "", length);
    }
    if (type != LUA_TTABLE)
        return nullptr;
    const int absolute = index < 0 ? lua_gettop(L) + index + 1 : index;
    const int arrayLength = static_cast<int>(lua_objlen(L, absolute));
    if (arrayLength > 0)
    {
        json array = json::array();
        for (int i = 1; i <= arrayLength; ++i)
        {
            lua_rawgeti(L, absolute, i);
            array.push_back(luaValueToJson(L, -1, depth + 1));
            lua_pop(L, 1);
        }
        return array;
    }
    json object = json::object();
    lua_pushnil(L);
    while (lua_next(L, absolute) != 0)
    {
        std::string key;
        if (lua_type(L, -2) == LUA_TSTRING)
            key = lua_tostring(L, -2);
        else if (lua_type(L, -2) == LUA_TNUMBER)
            key = std::to_string(static_cast<long long>(lua_tonumber(L, -2)));
        else
        {
            lua_pop(L, 1);
            continue;
        }
        object[key] = luaValueToJson(L, -1, depth + 1);
        lua_pop(L, 1);
    }
    return object;
}

bool luaTensorToFloats(lua_State* L, int index, std::vector<float>& out)
{
    if (!lua_istable(L, index))
        return false;
    const int absolute = index < 0 ? lua_gettop(L) + index + 1 : index;
    const int count = static_cast<int>(lua_objlen(L, absolute));
    if (count <= 0)
        return false;
    out.clear();
    out.reserve(static_cast<std::size_t>(count));
    for (int i = 1; i <= count; ++i)
    {
        lua_rawgeti(L, absolute, i);
        if (!lua_isnumber(L, -1))
        {
            lua_pop(L, 1);
            return false;
        }
        out.push_back(static_cast<float>(lua_tonumber(L, -1)));
        lua_pop(L, 1);
    }
    return true;
}

int api_vehicle_list(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.list") ||
        !requireCapability(*script, "vehicle.list"))
        return 0;
    MimitaPerf::Scope obsScope(
        &MimitaPerf::counters().observationNativeUs);
    pushJsonToLua(L, VehicleScriptCapabilities::listVehicles(activeTick()));
    return 1;
}

int api_vehicle_observe(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.observe") ||
        !requireCapability(*script, "vehicle.observe"))
        return 0;
    MimitaPerf::Scope obsScope(
        &MimitaPerf::counters().observationNativeUs);
    const json handle = luaValueToJson(L, 1);
    std::string error;
    const json out = VehicleScriptCapabilities::observeVehicle(handle, activeTick(), &error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    pushJsonToLua(L, out);
    return 1;
}

int api_vehicle_claim_controller(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.claim_controller") ||
        !requireCapability(*script, "vehicle.claim_controller"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::claimController(
        luaValueToJson(L, 1), luaValueToJson(L, 2), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_release_controller(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.release_controller") ||
        !requireCapability(*script, "vehicle.release_controller"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::releaseController(
        luaValueToJson(L, 1), luaValueToJson(L, 2), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_set_controls(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.set_controls") ||
        !requireCapability(*script, "vehicle.set_controls"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::setControls(
        luaValueToJson(L, 1), luaValueToJson(L, 2), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_set_input_gate(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.set_input_gate") ||
        !requireCapability(*script, "vehicle.set_input_gate"))
        return 0;
    const bool frozen = lua_toboolean(L, 2) != 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::setInputGate(
        luaValueToJson(L, 1), frozen, activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_set_boost_policy(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.set_boost_policy") ||
        !requireCapability(*script, "vehicle.set_boost_policy"))
        return 0;
    const char* policy = luaL_optstring(L, 2, "normal");
    std::string error;
    const bool ok = VehicleScriptCapabilities::setBoostPolicy(
        luaValueToJson(L, 1), policy ? policy : "", &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_reset(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.reset") ||
        !requireCapability(*script, "vehicle.reset"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::resetVehicle(
        luaValueToJson(L, 1), luaValueToJson(L, 2), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_spawn(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.spawn") ||
        !requireCapability(*script, "vehicle.spawn"))
        return 0;
    std::string error;
    const json out = VehicleScriptCapabilities::spawnVehicle(
        luaValueToJson(L, 1), activeTick(), &error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    pushJsonToLua(L, out);
    return 1;
}

int api_vehicle_despawn(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.despawn") ||
        !requireCapability(*script, "vehicle.despawn"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::despawnVehicle(
        luaValueToJson(L, 1), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_vehicle_pads(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.pads") ||
        !requireCapability(*script, "vehicle.pads"))
        return 0;
    MimitaPerf::Scope obsScope(
        &MimitaPerf::counters().observationNativeUs);
    pushJsonToLua(L, VehicleScriptCapabilities::observePads(activeTick()));
    return 1;
}

int api_vehicle_bot_config(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "vehicle.bot_config") ||
        !requireCapability(*script, "vehicle.bot_config"))
        return 0;
    pushJsonToLua(L, VehicleScriptCapabilities::botConfig());
    return 1;
}

int api_ball_observe(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ball.observe") ||
        !requireCapability(*script, "ball.observe"))
        return 0;
    MimitaPerf::Scope obsScope(
        &MimitaPerf::counters().observationNativeUs);
    std::string error;
    const json out = VehicleScriptCapabilities::observeBall(&error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    pushJsonToLua(L, out);
    return 1;
}

int api_ball_reset(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ball.reset") ||
        !requireCapability(*script, "ball.reset"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::resetBall(
        luaValueToJson(L, 1), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_team_set(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "team.set") ||
        !requireCapability(*script, "team.set"))
        return 0;
    const char* team = luaL_optstring(L, 2, "");
    std::string error;
    const bool ok = VehicleScriptCapabilities::setTeam(
        luaValueToJson(L, 1), team ? team : "", activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_team_roster(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "team.roster") ||
        !requireCapability(*script, "team.roster"))
        return 0;
    pushJsonToLua(L, VehicleScriptCapabilities::roster(activeTick()));
    return 1;
}

int api_score_get(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "score.get") ||
        !requireCapability(*script, "score.get"))
        return 0;
    pushJsonToLua(L, VehicleScriptCapabilities::getScore());
    return 1;
}

int api_score_set(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "score.set") ||
        !requireCapability(*script, "score.set"))
        return 0;
    std::string error;
    const bool ok = VehicleScriptCapabilities::setScore(
        static_cast<int>(luaL_checkinteger(L, 1)),
        static_cast<int>(luaL_checkinteger(L, 2)), activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_mode_commit(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "mode.commit") ||
        !requireCapability(*script, "mode.commit"))
        return 0;
    MimitaPerf::Scope hudScope(
        &MimitaPerf::counters().hudCommitUs);
    std::string error;
    const bool ok = VehicleScriptCapabilities::commitMode(
        luaValueToJson(L, 1), luaValueToJson(L, 2), luaValueToJson(L, 3),
        activeTick(), &error);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_mode_read(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "mode.read") ||
        !requireCapability(*script, "mode.read"))
        return 0;
    pushJsonToLua(L, VehicleScriptCapabilities::readMode());
    return 1;
}

int api_ui_announce(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ui.announce") ||
        !requireCapability(*script, "ui.announce"))
        return 0;
    MimitaPerf::Scope hudScope(
        &MimitaPerf::counters().hudCommitUs);
    const char* text = luaL_optstring(L, 1, "");
    const double seconds = luaL_optnumber(L, 2, 2.0);
    const json out = VehicleScriptCapabilities::announce(
        text ? text : "", seconds, activeTick());
    lua_pushinteger(L, static_cast<lua_Integer>(out.value("event_id", uint64_t(0))));
    return 1;
}

int api_ai_load_model(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ai.load_model") ||
        !requireCapability(*script, "ai.load_model"))
        return 0;
    const char* id = luaL_optstring(L, 1, "");
    std::string error;
    const json out = ModelService::instance().loadModel(id ? id : "", &error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(out.value("model", uint64_t(0))));
    return 1;
}

int api_ai_create_session(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ai.create_session") ||
        !requireCapability(*script, "ai.create_session"))
        return 0;
    const uint64_t model = static_cast<uint64_t>(luaL_checkinteger(L, 1));
    const json shape = lua_istable(L, 2) ? luaValueToJson(L, 2) : json(nullptr);
    std::string error;
    const json out = ModelService::instance().createSession(model, shape, &error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(out.value("session", uint64_t(0))));
    return 1;
}

int api_ai_infer(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ai.infer") ||
        !requireCapability(*script, "ai.infer"))
        return 0;
    const uint64_t session = static_cast<uint64_t>(luaL_checkinteger(L, 1));
    std::vector<float> tensor;
    if (!luaTensorToFloats(L, 2, tensor))
    {
        lua_pushnil(L);
        lua_pushstring(L, "tensor must be a non-empty float array");
        return 2;
    }
    std::string error;
    const json out = ModelService::instance().infer(session, tensor, activeTick(), &error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(out.value("job", uint64_t(0))));
    return 1;
}

int api_ai_poll(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ai.poll") ||
        !requireCapability(*script, "ai.poll"))
        return 0;
    const uint64_t job = static_cast<uint64_t>(luaL_checkinteger(L, 1));
    pushJsonToLua(L, ModelService::instance().poll(job));
    return 1;
}

int api_ai_run_for_test(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ai.run_for_test") ||
        !requireCapability(*script, "ai.run_for_test"))
        return 0;
    const uint64_t session = static_cast<uint64_t>(luaL_checkinteger(L, 1));
    std::vector<float> tensor;
    if (!luaTensorToFloats(L, 2, tensor))
    {
        lua_pushnil(L);
        lua_pushstring(L, "tensor must be a non-empty float array");
        return 2;
    }
    std::string error;
    const json out = ModelService::instance().runForTest(
        session, tensor, activeTick(), &error);
    if (out.is_null())
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    pushJsonToLua(L, out.at("tensor"));
    return 1;
}

int api_ai_destroy(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireServer(*script, "ai.destroy") ||
        !requireCapability(*script, "ai.destroy"))
        return 0;
    const uint64_t session = static_cast<uint64_t>(luaL_checkinteger(L, 1));
    lua_pushboolean(L, ModelService::instance().destroySession(session) ? 1 : 0);
    return 1;
}

// ── C03 Lua application layer bindings ─────────────────────────────────

void readColorField(lua_State* L, int index, const char* name, float& r,
                    float& g, float& b, float& a)
{
    if (!lua_istable(L, index))
        return;
    lua_getfield(L, index, name);
    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "r");
        if (lua_isnumber(L, -1)) r = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, -1, "g");
        if (lua_isnumber(L, -1)) g = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, -1, "b");
        if (lua_isnumber(L, -1)) b = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, -1, "a");
        if (lua_isnumber(L, -1)) a = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_rawgeti(L, -1, 1);
        if (lua_isnumber(L, -1)) r = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_rawgeti(L, -1, 2);
        if (lua_isnumber(L, -1)) g = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_rawgeti(L, -1, 3);
        if (lua_isnumber(L, -1)) b = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_rawgeti(L, -1, 4);
        if (lua_isnumber(L, -1)) a = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

bool parseWidgetSpec(lua_State* L, int index, const char* type,
                     LuauAppUi::Widget& out)
{
    out = LuauAppUi::Widget{};
    out.type = type;
    if (!lua_istable(L, index))
        return false;
    out.id = fieldString(L, index, "id", "");
    out.x = static_cast<float>(fieldNumber(L, index, "x", 0.0));
    out.y = static_cast<float>(fieldNumber(L, index, "y", 0.0));
    out.w = static_cast<float>(fieldNumber(L, index, "w", 120.0));
    out.h = static_cast<float>(fieldNumber(L, index, "h", 36.0));
    out.title = fieldString(L, index, "title", "");
    out.text = fieldString(L, index, "text", "");
    out.placeholder = fieldString(L, index, "placeholder", "");
    out.imagePath = fieldString(L, index, "path",
        fieldString(L, index, "image",
            fieldString(L, index, "image_path",
                fieldString(L, index, "source", ""))));
    out.reloadImage = fieldBool(L, index, "reload", false);
    out.fontSize = static_cast<float>(fieldNumber(L, index, "font_size",
        fieldNumber(L, index, "fontSize", 0.36)));
    out.fontRole = fieldString(L, index, "font_role",
        fieldString(L, index, "role",
            fieldString(L, index, "text_style", "")));
    out.anchorX = fieldString(L, index, "anchor_x",
        fieldString(L, index, "anchorX", "left"));
    out.anchorY = fieldString(L, index, "anchor_y",
        fieldString(L, index, "anchorY", "top"));
    out.minW = static_cast<float>(fieldNumber(L, index, "min_w",
        fieldNumber(L, index, "minWidth", 0.0)));
    out.maxW = static_cast<float>(fieldNumber(L, index, "max_w",
        fieldNumber(L, index, "maxWidth", 0.0)));
    out.minH = static_cast<float>(fieldNumber(L, index, "min_h",
        fieldNumber(L, index, "minHeight", 0.0)));
    out.maxH = static_cast<float>(fieldNumber(L, index, "max_h",
        fieldNumber(L, index, "maxHeight", 0.0)));
    out.wrap = fieldBool(L, index, "wrap", false);
    out.value = static_cast<float>(fieldNumber(L, index, "value", 0.0));
    out.minValue = static_cast<float>(fieldNumber(L, index, "min",
        fieldNumber(L, index, "min_value", 0.0)));
    out.maxValue = static_cast<float>(fieldNumber(L, index, "max",
        fieldNumber(L, index, "max_value", 1.0)));
    out.checked = fieldBool(L, index, "checked", false);
    out.draggable = fieldBool(L, index, "draggable", true);
    out.resizable = fieldBool(L, index, "resizable", true);
    out.visible = fieldBool(L, index, "visible", true);
    out.enabled = fieldBool(L, index, "enabled", true);
    out.contentHeight = static_cast<float>(fieldNumber(L, index,
        "content_height", fieldNumber(L, index, "contentHeight", 0.0)));
    readColorField(L, index, "color", out.bgR, out.bgG, out.bgB, out.bgA);
    readColorField(L, index, "background", out.bgR, out.bgG, out.bgB, out.bgA);
    readColorField(L, index, "text_color", out.fgR, out.fgG, out.fgB, out.fgA);
    readColorField(L, index, "foreground", out.fgR, out.fgG, out.fgB, out.fgA);
    return true;
}

void pushWidgetResultTable(lua_State* L, Script& script,
                           const LuauAppUi::Widget& spec)
{
    const LuauAppUi::WidgetResult r = LuauAppUi::result(script.id, spec.id);
    lua_newtable(L);
    lua_pushstring(L, spec.id.c_str());
    lua_setfield(L, -2, "id");
    lua_pushnumber(L, r.valid ? r.x : spec.x);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, r.valid ? r.y : spec.y);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, r.valid ? r.w : spec.w);
    lua_setfield(L, -2, "w");
    lua_pushnumber(L, r.valid ? r.h : spec.h);
    lua_setfield(L, -2, "h");
    lua_pushboolean(L, r.hovered ? 1 : 0);
    lua_setfield(L, -2, "hovered");
    lua_pushboolean(L, r.pressed ? 1 : 0);
    lua_setfield(L, -2, "pressed");
    lua_pushboolean(L, r.clicked ? 1 : 0);
    lua_setfield(L, -2, "clicked");
    lua_pushboolean(L, r.focused ? 1 : 0);
    lua_setfield(L, -2, "focused");
    lua_pushboolean(L, r.dragging ? 1 : 0);
    lua_setfield(L, -2, "dragging");
    lua_pushboolean(L, r.resized ? 1 : 0);
    lua_setfield(L, -2, "resized");
    lua_pushboolean(L, (r.valid ? r.checked : spec.checked) ? 1 : 0);
    lua_setfield(L, -2, "checked");
    lua_pushnumber(L, r.valid ? r.value : spec.value);
    lua_setfield(L, -2, "value");
    const std::string text = r.valid ? r.text : spec.text;
    lua_pushlstring(L, text.data(), text.size());
    lua_setfield(L, -2, "text");
}

int api_object_on_click(lua_State* L)
{
    Script* script = t_script;
    if (!script || !t_runtime ||
        (t_runtime->role != "client" && t_runtime->role != "editor"))
    {
        if (script)
            emitScript(*script, "luau.authority.attempt",
                       "client-only-api", "object.on_click");
        return 0;
    }
    if (!requireCapability(*script, "object.on_click"))
        return 0;
    if (!lua_isfunction(L, 1))
        return 0;
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->objectClickFns.push_back(ref);
    lua_pushboolean(L, 1);
    return 1;
}

int api_object_on_hover(lua_State* L)
{
    Script* script = t_script;
    if (!script || !t_runtime ||
        (t_runtime->role != "client" && t_runtime->role != "editor"))
    {
        if (script)
            emitScript(*script, "luau.authority.attempt",
                       "client-only-api", "object.on_hover");
        return 0;
    }
    if (!requireCapability(*script, "object.on_hover"))
        return 0;
    if (!lua_isfunction(L, 1))
        return 0;
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->objectHoverFns.push_back(ref);
    lua_pushboolean(L, 1);
    return 1;
}

int api_gui_begin(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.begin"))
        return 0;
    std::string app;
    if (lua_istable(L, 1))
        app = fieldString(L, 1, "app", "");
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::beginScriptFrame(script->id, app);
    const std::string active = LuauAppUi::activeApp(script->id);
    pushJson(L, LuauAppUi::appInfo(script->id, active));
    return 1;
}

int api_gui_window(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.window"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "window", widget) || widget.id.empty())
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_panel(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.panel"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "panel", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_label(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.label"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "label", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_button(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.button"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "button", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_checkbox(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.checkbox"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "checkbox", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_slider(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.slider"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "slider", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_text_input(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.text_input"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "text_input", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_image(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.image"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "image", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_draw_rect(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.draw_rect"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "draw_rect", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_draw_text(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.draw_text"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "draw_text", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_scroll_begin(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.scroll_begin"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "scroll_begin", widget) || widget.id.empty())
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_scroll_end(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.scroll_end"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "scroll_end", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    return 0;
}

int api_gui_clip_begin(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.clip_begin"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "clip_begin", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    return 0;
}

int api_gui_clip_end(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.clip_end"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "clip_end", widget))
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    return 0;
}

int api_gui_drop_target(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.drop_target"))
        return 0;
    LuauAppUi::Widget widget;
    if (!parseWidgetSpec(L, 1, "drop_target", widget) || widget.id.empty())
        return 0;
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::submitWidget(script->id, widget);
    pushWidgetResultTable(L, *script, widget);
    return 1;
}

int api_gui_set_focus(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.set_focus"))
        return 0;
    const char* id = luaL_optstring(L, 1, "");
    LuauAppUi::ensureScript(script->id);
    LuauAppUi::setFocus(script->id, id ? id : "");
    json fields = scriptFields(*script);
    fields["widget_id"] = id ? id : "";
    fields["focused"] = id && *id;
    emitEvent("gui.widget.focus", "set_focus", {}, fields);
    lua_pushboolean(L, 1);
    return 1;
}

int api_gui_screen_size(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.screen_size"))
        return 0;
    lua_pushnumber(L, LuauAppUi::screenWidth());
    lua_pushnumber(L, LuauAppUi::screenHeight());
    return 2;
}

int api_gui_on_drop(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "gui.on_drop"))
        return 0;
    if (!lua_isfunction(L, 1))
        return 0;
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->dropFns.push_back(ref);
    return 0;
}

int api_app_register(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "app.register"))
        return 0;
    if (!lua_istable(L, 1))
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    const std::string id = fieldString(L, 1, "id", "");
    const std::string title = fieldString(L, 1, "title", id);
    const float width = static_cast<float>(fieldNumber(L, 1, "width", 520.0));
    const float height = static_cast<float>(fieldNumber(L, 1, "height", 360.0));
    const bool nav = fieldBool(L, 1, "nav", true);
    LuauAppUi::ensureScript(script->id);
    lua_pushboolean(L, LuauAppUi::registerApp(script->id, id, title, width,
                                              height, nav) ? 1 : 0);
    return 1;
}

int api_app_navigate(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "app.navigate"))
        return 0;
    const char* id = luaL_optstring(L, 1, "");
    LuauAppUi::ensureScript(script->id);
    lua_pushboolean(L, LuauAppUi::navigateApp(script->id, id ? id : "") ? 1 : 0);
    return 1;
}

int api_app_current(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "app.current"))
        return 0;
    pushJson(L, LuauAppUi::appInfo(script->id, ""));
    return 1;
}

int api_app_list(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "app.list"))
        return 0;
    const std::vector<std::string> apps = LuauAppUi::appList(script->id);
    lua_createtable(L, static_cast<int>(apps.size()), 0);
    int index = 1;
    for (const std::string& id : apps)
    {
        lua_pushlstring(L, id.data(), id.size());
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

int api_app_time(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "app.time"))
        return 0;
    const double seconds = t_runtime
        ? static_cast<double>(t_runtime->clock) / kSecondsToTicks : 0.0;
    lua_pushnumber(L, seconds);
    return 1;
}

int api_app_now_ms(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "app.now_ms"))
        return 0;
    lua_pushnumber(L, static_cast<double>(steadyNowMs()));
    return 1;
}

int api_state_get(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "state.get"))
        return 0;
    const int argCount = lua_gettop(L);
    const char* key = luaL_optstring(L, 1, "");
    if (!pushStateTable(*script, L))
    {
        if (argCount >= 2) lua_pushvalue(L, 2); else lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, key ? key : "");
    lua_rawget(L, -2);
    if (lua_isnil(L, -1) && argCount >= 2)
    {
        lua_pop(L, 1);
        lua_pushvalue(L, 2);
    }
    return 1;
}

int api_state_set(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "state.set"))
        return 0;
    const char* key = luaL_optstring(L, 1, "");
    if (!pushStateTable(*script, L))
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    lua_pushstring(L, key ? key : "");
    if (lua_gettop(L) >= 2) lua_pushvalue(L, 2); else lua_pushnil(L);
    lua_rawset(L, -3);
    lua_pushboolean(L, 1);
    return 1;
}

int api_state_all(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "state.all"))
        return 0;
    lua_newtable(L);
    if (!pushStateTable(*script, L))
        return 1;
    const int source = lua_gettop(L);
    const int destination = source - 1;
    lua_pushnil(L);
    while (lua_next(L, source) != 0)
    {
        lua_pushvalue(L, -2); // key copy
        lua_pushvalue(L, -2); // value copy
        lua_settable(L, destination);
        lua_pop(L, 1); // pop value; loop leaves next key
    }
    lua_pop(L, 1); // pop source table; destination is top
    return 1;
}

int api_state_clear(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "state.clear"))
        return 0;
    if (pushStateTable(*script, L))
    {
        const int table = lua_gettop(L);
        std::vector<std::string> keys;
        lua_pushnil(L);
        while (lua_next(L, table) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING)
            {
                std::size_t length = 0;
                const char* text = lua_tolstring(L, -2, &length);
                if (text) keys.emplace_back(text, length);
            }
            lua_pop(L, 1);
        }
        for (const std::string& key : keys)
        {
            lua_pushlstring(L, key.data(), key.size());
            lua_pushnil(L);
            lua_settable(L, table);
        }
    }
    lua_pushboolean(L, 1);
    return 1;
}

int api_state_schema(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "state.schema"))
        return 0;
    lua_pushinteger(L, script->stateSchema);
    return 1;
}

int api_input_cursor(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "input.cursor"))
        return 0;
    pushJson(L, LuauAppUi::cursorInfo());
    return 1;
}

int api_input_key_down(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "input.key_down"))
        return 0;
    const char* name = luaL_optstring(L, 1, "");
    lua_pushboolean(L, LuauAppUi::keyDown(name ? name : "") ? 1 : 0);
    return 1;
}

int api_input_key_pressed(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "input.key_pressed"))
        return 0;
    const char* name = luaL_optstring(L, 1, "");
    lua_pushboolean(L, LuauAppUi::keyPressed(name ? name : "") ? 1 : 0);
    return 1;
}

int api_input_mouse_down(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "input.mouse_down"))
        return 0;
    const int button = static_cast<int>(luaL_optinteger(L, 1, 0));
    lua_pushboolean(L, LuauAppUi::mouseDown(button) ? 1 : 0);
    return 1;
}

int api_window_info(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "window.info"))
        return 0;
    int width = 0, height = 0, fbWidth = 0, fbHeight = 0;
    int x = 0, y = 0;
    double cursorX = 0.0, cursorY = 0.0;
    const bool hasSize = mimita::game::hostWindowSize(width, height);
    const bool hasFb = mimita::game::hostFramebufferSize(fbWidth, fbHeight);
    const bool hasPos = mimita::game::hostWindowPosition(x, y);
    const bool hasCursor = mimita::game::hostCursorPos(cursorX, cursorY);
    lua_newtable(L);
    lua_pushboolean(L, hasSize ? 1 : 0);
    lua_setfield(L, -2, "ok");
    lua_pushinteger(L, width);
    lua_setfield(L, -2, "width");
    lua_pushinteger(L, height);
    lua_setfield(L, -2, "height");
    lua_pushinteger(L, fbWidth);
    lua_setfield(L, -2, "framebuffer_width");
    lua_pushinteger(L, fbHeight);
    lua_setfield(L, -2, "framebuffer_height");
    lua_pushinteger(L, x);
    lua_setfield(L, -2, "x");
    lua_pushinteger(L, y);
    lua_setfield(L, -2, "y");
    lua_pushboolean(L, hasPos ? 1 : 0);
    lua_setfield(L, -2, "has_position");
    lua_pushnumber(L, cursorX);
    lua_setfield(L, -2, "cursor_x");
    lua_pushnumber(L, cursorY);
    lua_setfield(L, -2, "cursor_y");
    lua_pushboolean(L, hasCursor ? 1 : 0);
    lua_setfield(L, -2, "has_cursor");
    lua_pushboolean(L, mimita::game::hostWindowFocused() ? 1 : 0);
    lua_setfield(L, -2, "focused");
    lua_pushboolean(L, mimita::game::hostWindowIconified() ? 1 : 0);
    lua_setfield(L, -2, "iconified");
    lua_pushinteger(L, mimita::game::hostCursorMode());
    lua_setfield(L, -2, "cursor_mode");
    return 1;
}

int api_window_set_cursor_mode(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "window.set_cursor_mode"))
        return 0;
    const int mode = static_cast<int>(luaL_checkinteger(L, 1));
    const bool ok = mimita::game::hostSetCursorMode(mode);
    json fields = scriptFields(*script);
    fields["cursor_mode"] = mode;
    fields["applied"] = ok;
    emitEvent("gui.window.cursor_mode", "set_cursor_mode", {}, fields);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_clipboard_get(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "clipboard.get"))
        return 0;
    const std::string text = mimita::game::hostClipboardGet();
    json fields = scriptFields(*script);
    fields["bytes"] = text.size();
    emitEvent("gui.clipboard.get", "read", {}, fields);
    lua_pushlstring(L, text.data(), text.size());
    return 1;
}

int api_clipboard_set(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "clipboard.set"))
        return 0;
    const char* text = luaL_optstring(L, 1, "");
    const std::string value = text ? text : "";
    const bool ok = mimita::game::hostClipboardSet(value);
    json fields = scriptFields(*script);
    fields["bytes"] = value.size();
    fields["applied"] = ok;
    emitEvent("gui.clipboard.set", "write", {}, fields);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_notification_show(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "notification.show"))
        return 0;
    std::string title = "Luau";
    std::string message;
    double durationSeconds = 3.0;
    std::string kind = "info";
    if (lua_istable(L, 1))
    {
        title = fieldString(L, 1, "title", "Luau");
        message = fieldString(L, 1, "message", fieldString(L, 1, "text", ""));
        durationSeconds = fieldNumber(L, 1, "duration_seconds", 3.0);
        kind = fieldString(L, 1, "kind", "info");
    }
    else
    {
        const char* text = luaL_optstring(L, 1, "");
        message = text ? text : "";
    }
    const uint64_t ticks = static_cast<uint64_t>(
        std::max(1.0, durationSeconds * kSecondsToTicks));
    NotificationSystem::instance().push(title, message, ticks,
                                        NotificationSystem::Action{});
    static std::atomic<uint64_t> notificationSerial{0};
    const uint64_t id = ++notificationSerial;
    json fields = scriptFields(*script);
    fields["notification_id"] = id;
    fields["kind"] = kind;
    fields["title"] = title;
    fields["duration_ticks"] = ticks;
    fields["action"] = "none";
    fields["tick"] = capabilityTick();
    emitEvent("notification.shown", "luau", {}, fields);
    lua_pushinteger(L, static_cast<lua_Integer>(id));
    return 1;
}

std::string activeProjectId()
{
    if (t_runtime && !t_runtime->projectId.empty())
        return t_runtime->projectId;
    return currentWorldProjectId();
}

bool resolveProjectRelative(const std::string& relative, fs::path& out,
                            std::string& error, bool allowMissingLeaf = false)
{
    error.clear();
    if (relative.empty() || relative.size() > 256)
    {
        error = "invalid-path";
        return false;
    }
    if (relative.find('\0') != std::string::npos ||
        relative.find('\\') != std::string::npos || relative[0] == '/' ||
        relative.find(':') != std::string::npos)
    {
        error = "invalid-path";
        return false;
    }
    const std::string projectId = activeProjectId();
    if (projectId.empty())
    {
        error = "no-project";
        return false;
    }
    const fs::path root = fs::path(WorldProjectStore::instance().root()) /
        projectId / "working";
    std::error_code ec;
    fs::create_directories(root, ec);
    fs::path candidate = root;
    std::size_t start = 0;
    while (start < relative.size())
    {
        const std::size_t end = relative.find('/', start);
        const std::string part = relative.substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        if (part.empty() || part == "." || part == "..")
        {
            error = "path-escape";
            return false;
        }
        candidate /= part;
        start = end == std::string::npos ? relative.size() : end + 1;
    }
    const fs::path normalized = candidate.lexically_normal();
    const fs::path normalizedRoot = root.lexically_normal();
    const std::string rootText = normalizedRoot.generic_string();
    const std::string candidateText = normalized.generic_string();
    if (candidateText.rfind(rootText + "/", 0) != 0)
    {
        error = "path-escape";
        return false;
    }
    if (!allowMissingLeaf && !fs::exists(normalized, ec))
    {
        error = "not-found";
        return false;
    }
    out = normalized;
    return true;
}

bool nativeFileDialog(bool save, const std::string& title,
                      const std::string& initialDir, std::string& outPath,
                      const char* filter = nullptr,
                      const char* defaultExt = nullptr)
{
    outPath.clear();
#ifdef _WIN32
    using DialogFn = BOOL (WINAPI*)(LPOPENFILENAMEA);
    HMODULE library = LoadLibraryA("comdlg32.dll");
    if (!library)
        return false;
    DialogFn function = reinterpret_cast<DialogFn>(
        GetProcAddress(library, save ? "GetSaveFileNameA" : "GetOpenFileNameA"));
    if (!function)
    {
        FreeLibrary(library);
        return false;
    }
    char fileBuffer[1024] = {};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filter
        ? filter
        : "Luau Scripts (*.luau)\0*.luau\0All Files (*.*)\0*.*\0";
    ofn.lpstrDefExt = defaultExt;
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = sizeof(fileBuffer);
    ofn.lpstrTitle = title.c_str();
    ofn.lpstrInitialDir = initialDir.empty() ? nullptr : initialDir.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
        (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    const BOOL ok = function(&ofn);
    FreeLibrary(library);
    if (!ok)
        return false;
    outPath = fileBuffer;
    return true;
#else
    (void)save; (void)title; (void)initialDir; (void)filter; (void)defaultExt;
    return false;
#endif
}

int api_file_dialog_open(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "file_dialog.open"))
        return 0;
    std::string requested;
    if (lua_istable(L, 1))
        requested = fieldString(L, 1, "path", "");
    if (!requested.empty())
    {
        fs::path resolved;
        std::string error;
        if (!resolveProjectRelative(requested, resolved, error, false))
        {
            json fields = scriptFields(*script);
            fields["reason"] = error;
            fields["requested"] = requested;
            emitEvent("file_dialog.rejected", error.c_str(), {}, fields);
            lua_pushnil(L);
            lua_pushstring(L, error.c_str());
            return 2;
        }
        json fields = scriptFields(*script);
        fields["path"] = requested;
        emitEvent("file_dialog.selected", "project_path", {}, fields);
        lua_newtable(L);
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, "ok");
        lua_pushlstring(L, requested.data(), requested.size());
        lua_setfield(L, -2, "path");
        return 1;
    }
    const std::string projectId = activeProjectId();
    const std::string initial = projectId.empty() ? std::string() :
        (fs::path(WorldProjectStore::instance().root()) / projectId /
         "working" / "scripts").string();
    std::string selected;
    if (!nativeFileDialog(false, "Open Project File", initial, selected))
    {
        json fields = scriptFields(*script);
        fields["reason"] = "cancelled_or_unavailable";
        emitEvent("file_dialog.rejected", "cancelled", {}, fields);
        lua_pushnil(L);
        lua_pushstring(L, "cancelled");
        return 2;
    }
    const fs::path root = fs::path(WorldProjectStore::instance().root()) /
        projectId / "working";
    std::error_code ec;
    const fs::path canonicalFile = fs::weakly_canonical(selected, ec);
    const fs::path canonicalRoot = fs::weakly_canonical(root, ec);
    const std::string relative = fs::relative(canonicalFile, canonicalRoot, ec)
        .generic_string();
    if (ec || relative.empty() || relative.rfind("..", 0) == 0 ||
        relative.find(':') != std::string::npos)
    {
        json fields = scriptFields(*script);
        fields["reason"] = "outside_project";
        emitEvent("file_dialog.rejected", "outside_project", {}, fields);
        lua_pushnil(L);
        lua_pushstring(L, "outside_project");
        return 2;
    }
    json fields = scriptFields(*script);
    fields["path"] = relative;
    emitEvent("file_dialog.selected", "native_dialog", {}, fields);
    lua_newtable(L);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushlstring(L, relative.data(), relative.size());
    lua_setfield(L, -2, "path");
    return 1;
}

int api_file_dialog_save(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "file_dialog.save"))
        return 0;
    std::string requested;
    if (lua_istable(L, 1))
        requested = fieldString(L, 1, "path", "");
    if (!requested.empty())
    {
        fs::path resolved;
        std::string error;
        if (!resolveProjectRelative(requested, resolved, error, true))
        {
            json fields = scriptFields(*script);
            fields["reason"] = error;
            fields["requested"] = requested;
            emitEvent("file_dialog.rejected", error.c_str(), {}, fields);
            lua_pushnil(L);
            lua_pushstring(L, error.c_str());
            return 2;
        }
        json fields = scriptFields(*script);
        fields["path"] = requested;
        emitEvent("file_dialog.selected", "project_path", {}, fields);
        lua_newtable(L);
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, "ok");
        lua_pushlstring(L, requested.data(), requested.size());
        lua_setfield(L, -2, "path");
        return 1;
    }
    const std::string projectId = activeProjectId();
    const std::string initial = projectId.empty() ? std::string() :
        (fs::path(WorldProjectStore::instance().root()) / projectId /
         "working" / "scripts").string();
    std::string selected;
    if (!nativeFileDialog(true, "Save Project File", initial, selected))
    {
        json fields = scriptFields(*script);
        fields["reason"] = "cancelled_or_unavailable";
        emitEvent("file_dialog.rejected", "cancelled", {}, fields);
        lua_pushnil(L);
        lua_pushstring(L, "cancelled");
        return 2;
    }
    const fs::path root = fs::path(WorldProjectStore::instance().root()) /
        projectId / "working";
    std::error_code ec;
    const fs::path canonicalRoot = fs::weakly_canonical(root, ec);
    const fs::path candidate = fs::weakly_canonical(selected, ec);
    const std::string relative = fs::relative(candidate, canonicalRoot, ec)
        .generic_string();
    if (ec || relative.empty() || relative.rfind("..", 0) == 0 ||
        relative.find(':') != std::string::npos)
    {
        json fields = scriptFields(*script);
        fields["reason"] = "outside_project";
        emitEvent("file_dialog.rejected", "outside_project", {}, fields);
        lua_pushnil(L);
        lua_pushstring(L, "outside_project");
        return 2;
    }
    json fields = scriptFields(*script);
    fields["path"] = relative;
    emitEvent("file_dialog.selected", "native_dialog", {}, fields);
    lua_newtable(L);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "ok");
    lua_pushlstring(L, relative.data(), relative.size());
    lua_setfield(L, -2, "path");
    return 1;
}

int api_project_file_list(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "project.file_list"))
        return 0;
    const std::string prefix = luaL_optstring(L, 1, "");
    const std::string projectId = activeProjectId();
    lua_newtable(L);
    if (projectId.empty())
        return 1;
    const fs::path root = fs::path(WorldProjectStore::instance().root()) /
        projectId / "working";
    std::error_code ec;
    std::vector<std::string> files;
    if (fs::is_directory(root, ec))
    {
        for (const auto& entry : fs::recursive_directory_iterator(root, ec))
        {
            if (ec) break;
            if (!entry.is_regular_file()) continue;
            const std::string relative =
                fs::relative(entry.path(), root, ec).generic_string();
            if (ec || relative.empty()) continue;
            if (!prefix.empty() && relative.rfind(prefix, 0) != 0) continue;
            files.push_back(relative);
            if (files.size() >= 512) break;
        }
    }
    std::sort(files.begin(), files.end());
    int index = 1;
    for (const std::string& file : files)
    {
        lua_pushlstring(L, file.data(), file.size());
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

int api_project_file_read(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "project.file_read"))
        return 0;
    const char* relative = luaL_optstring(L, 1, "");
    fs::path resolved;
    std::string error;
    if (!resolveProjectRelative(relative ? relative : "", resolved, error, false))
    {
        lua_pushnil(L);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    std::error_code ec;
    const auto size = fs::file_size(resolved, ec);
    if (ec || size > 256u * 1024u)
    {
        lua_pushnil(L);
        lua_pushstring(L, "size-limit");
        return 2;
    }
    std::ifstream input(resolved, std::ios::binary);
    if (!input)
    {
        lua_pushnil(L);
        lua_pushstring(L, "read-failed");
        return 2;
    }
    std::string text((std::istreambuf_iterator<char>(input)),
                     std::istreambuf_iterator<char>());
    lua_pushlstring(L, text.data(), text.size());
    return 1;
}

int api_project_file_write(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "project.file_write"))
        return 0;
    const char* relative = luaL_optstring(L, 1, "");
    std::size_t length = 0;
    const char* text = luaL_optlstring(L, 2, "", &length);
    if (length > 256u * 1024u)
    {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "size-limit");
        return 2;
    }
    fs::path resolved;
    std::string error;
    if (!resolveProjectRelative(relative ? relative : "", resolved, error, true))
    {
        lua_pushboolean(L, 0);
        lua_pushstring(L, error.c_str());
        return 2;
    }
    std::error_code ec;
    fs::create_directories(resolved.parent_path(), ec);
    std::ofstream output(resolved, std::ios::binary | std::ios::trunc);
    if (!output)
    {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "write-failed");
        return 2;
    }
    output.write(text ? text : "", static_cast<std::streamsize>(length));
    const bool ok = output.good();
    json fields = scriptFields(*script);
    fields["relative_path"] = relative ? relative : "";
    fields["bytes"] = length;
    fields["applied"] = ok;
    emitEvent("luau.project.file_written", "write", {}, fields);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

int api_job_start(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "job.start") || !t_runtime)
        return 0;
    std::string kind = "echo";
    json payload = nullptr;
    if (lua_istable(L, 1))
    {
        kind = fieldString(L, 1, "kind", "echo");
        lua_getfield(L, 1, "payload");
        if (!lua_isnil(L, -1)) payload = jsonFromLua(L, -1, 0);
        lua_pop(L, 1);
        if (payload.is_null())
        {
            lua_getfield(L, 1, "data");
            if (!lua_isnil(L, -1)) payload = jsonFromLua(L, -1, 0);
            lua_pop(L, 1);
        }
    }
    const std::uint64_t jobId = ++gNextJobId;
    ScriptJob job;
    job.id = jobId;
    job.scriptId = script->id;
    job.kind = kind;
    job.generation = script->generation;
    job.createdTick = t_runtime->clock;
    const double requestedTicks = lua_istable(L, 1)
        ? fieldNumber(L, 1, "ticks", 60.0) : 60.0;
    job.completeTick = t_runtime->clock +
        static_cast<std::uint64_t>(std::max(1.0, requestedTicks));
    if (kind == "defer")
    {
        job.resultJson = payload.is_null()
            ? json{{"kind", kind}, {"echo", true}}.dump() : payload.dump();
    }
    t_runtime->jobs.push_back(job);
    const int slot = runtimeSlotFor(*t_runtime);
    const std::string scriptId = script->id;
    const std::uint64_t generation = script->generation;
    const std::string payloadText = payload.dump();
    json fields = scriptFields(*script);
    fields["job_id"] = jobId;
    fields["kind"] = kind;
    fields["generation"] = generation;
    fields["tick"] = t_runtime->clock;
    emitEvent("luau.job.started", "started", {}, fields);
    if (kind != "defer")
    {
        mimita::game::runDetached(
            [slot, jobId, generation, scriptId, kind, payloadText]() {
                json result;
                json parsed = json::parse(payloadText, nullptr, false);
                if (parsed.is_discarded()) parsed = nullptr;
                if (kind == "hash")
                {
                    result = json{{"kind", kind},
                                  {"hash", CapabilityRegistry::argsDigest(
                                      parsed.is_null() ? std::string() : parsed.dump())}};
                }
                else if (parsed.is_null())
                {
                    result = json{{"kind", kind}, {"echo", true}};
                }
                else
                {
                    result = parsed;
                }
                completeJobBackground(slot, jobId, generation, scriptId,
                                      result.dump());
            },
            "luau-job");
    }
    lua_pushinteger(L, static_cast<lua_Integer>(jobId));
    return 1;
}

int api_job_poll(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "job.poll") || !t_runtime)
        return 0;
    const std::uint64_t jobId = static_cast<std::uint64_t>(
        luaL_optinteger(L, 1, 0));
    for (const ScriptJob& job : t_runtime->jobs)
    {
        if (job.id != jobId || job.scriptId != script->id ||
            job.generation != script->generation)
            continue;
        lua_newtable(L);
        lua_pushinteger(L, static_cast<lua_Integer>(job.id));
        lua_setfield(L, -2, "id");
        lua_pushlstring(L, job.kind.data(), job.kind.size());
        lua_setfield(L, -2, "kind");
        lua_pushlstring(L, job.state.data(), job.state.size());
        lua_setfield(L, -2, "state");
        if (job.state == "completed")
        {
            json parsed = json::parse(job.resultJson, nullptr, false);
            if (parsed.is_discarded()) parsed = nullptr;
            pushJson(L, parsed);
            lua_setfield(L, -2, "result");
        }
        return 1;
    }
    lua_pushnil(L);
    return 1;
}

int api_job_cancel(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "job.cancel") || !t_runtime)
        return 0;
    const std::uint64_t jobId = static_cast<std::uint64_t>(
        luaL_optinteger(L, 1, 0));
    for (ScriptJob& job : t_runtime->jobs)
    {
        if (job.id != jobId || job.scriptId != script->id ||
            job.generation != script->generation || job.state != "pending")
            continue;
        job.state = "cancelled";
        json fields = scriptFields(*script);
        fields["job_id"] = jobId;
        fields["tick"] = t_runtime->clock;
        fields["reason"] = "cancelled_by_script";
        emitEvent("luau.job.cancelled", "cancelled_by_script", {}, fields);
        lua_pushboolean(L, 1);
        return 1;
    }
    lua_pushboolean(L, 0);
    return 1;
}

int api_job_on_complete(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "job.on_complete"))
        return 0;
    if (!lua_isfunction(L, 1))
        return 0;
    lua_pushvalue(L, 1);
    const int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    script->jobCompleteFns.push_back(ref);
    return 0;
}

json scriptTableFieldJson(lua_State* L, int index, const char* key)
{
    if (!lua_istable(L, index)) return nullptr;
    lua_getfield(L, index, key);
    json value = jsonFromLua(L, -1, 0);
    lua_pop(L, 1);
    return value;
}

std::string videoProjectIdAt(lua_State* L, int index)
{
    std::string projectId = lua_istable(L, index)
        ? fieldString(L, index, "project_id", "")
        : std::string();
    if (projectId.empty()) projectId = gVideoEditorProjectId;
    return projectId;
}

std::string rationalFpsText(double fpsValue)
{
    if (!std::isfinite(fpsValue) || fpsValue <= 0.0) return "60";
    const long long rounded = static_cast<long long>(std::llround(fpsValue));
    if (std::fabs(fpsValue - static_cast<double>(rounded)) < 0.001)
        return std::to_string(rounded);
    char buffer[48] = {};
    std::snprintf(buffer, sizeof(buffer), "%.3f", fpsValue);
    return buffer;
}

std::string audioClipAtTimelineTime(const json& state, std::int64_t timelineUs)
{
    if (!state.is_object() || !state.contains("audio") ||
        !state["audio"].is_object())
        return {};
    const json& audio = state["audio"];
    if (!audio.contains("clips") || !audio["clips"].is_object()) return {};
    const json& clips = audio["clips"];
    std::string best;
    std::int64_t bestStart = -1;
    for (auto it = clips.begin(); it != clips.end(); ++it)
    {
        if (!it.value().is_object()) continue;
        std::int64_t start = it.value().value("timeline_start_us", 0LL);
        std::int64_t end = it.value().value("timeline_end_us", 0LL);
        if (end <= start)
            end = start + it.value().value("duration_us", 0LL);
        if (timelineUs >= start && timelineUs < end && start >= bestStart)
        {
            best = it.key();
            bestStart = start;
        }
    }
    return best;
}

int api_video_preview(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "video.preview"))
        return 0;
    const std::string action = lua_istable(L, 1)
        ? fieldString(L, 1, "action", "seek") : std::string("seek");
    const std::string projectId = videoProjectIdAt(L, 1);
    const std::int64_t timelineUs = static_cast<std::int64_t>(std::llround(
        lua_istable(L, 1) ? fieldNumber(L, 1, "timeline_us", 0.0) : 0.0));
    const std::string fpsText = rationalFpsText(
        lua_istable(L, 1) ? fieldNumber(L, 1, "fps", 60.0) : 60.0);
    const std::string trackId = lua_istable(L, 1)
        ? fieldString(L, 1, "track_id", "video") : std::string("video");

    json out = {
        {"ok", false}, {"action", action}, {"project_id", projectId},
        {"timeline_us", timelineUs}, {"fps", fpsText}, {"track_id", trackId}};
    const MimitaCreative::ProjectQuery query =
        MimitaCreative::CreativeKernel::instance().queryProject(
            projectId, "main");
    if (!query.found)
    {
        out["error"] = query.error.empty() ? "project-not-found" : query.error;
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["action"] = action;
        fields["reason"] = out["error"];
        emitEvent("video_editor.preview.failed", "project-not-found", {},
                  fields);
        pushJson(L, out);
        return 1;
    }
    json state = json::parse(query.state_json, nullptr, false);
    if (state.is_discarded() || !state.is_object()) state = json::object();
    double cameraFov = 0.0;
    bool hasCameraFov = false;
    int cameraKeyframes = 0;
    if (state.contains("properties") && state["properties"].is_object())
    {
        const json& props = state["properties"];
        const auto it = props.find("camera-main/fov");
        if (it != props.end() && it->is_object())
        {
            cameraKeyframes = static_cast<int>(
                it->value("keyframes", json::array()).size());
            const MimitaCreative::PropertyEvaluation evaluated =
                MimitaCreative::evaluateProperty(projectId, "camera-main",
                                                 "fov", timelineUs, "main",
                                                 nullptr);
            if (evaluated.ok)
            {
                const json parsed = json::parse(evaluated.value_json,
                                                nullptr, false);
                if (parsed.is_number())
                {
                    cameraFov = parsed.get<double>();
                    hasCameraFov = true;
                }
            }
        }
    }
    out["camera_keyframes"] = cameraKeyframes;
    if (hasCameraFov) out["camera_fov"] = cameraFov;

    const std::string replayPath = fieldString(
        L, 1, "replay_path", fieldString(L, 1, "path", ""));
    if (action == "recorded_camera")
    {
        if (replayPath.empty())
        {
            out["ok"] = false;
            out["error"] = "replay_path-required";
            pushJson(L, out);
            return 1;
        }
        const double tick = fieldNumber(L, 1, "tick",
                                        fieldNumber(L, 1, "source_tick", 0.0));
        const json options = {
            {"replay_path", replayPath},
            {"tick", tick},
            {"project_id", ""},
            {"camera_id", "recorded"}
        };
        json presentation = json::object();
        std::string error;
        if (!ReplayWorld::capabilityCall("replay.world.presentation", options,
                                         presentation, error))
        {
            out["ok"] = false;
            out["error"] = error.empty() ? "recorded-camera-unavailable" : error;
            out["replay_path"] = replayPath;
            out["tick"] = tick;
            pushJson(L, out);
            return 1;
        }
        const auto pickNumber = [&](const char* key, double fallback) {
            return presentation.contains(key) &&
                   presentation[key].is_number()
                ? presentation[key].get<double>() : fallback;
        };
        const double px = pickNumber("camera_pos_x", 0.0);
        const double py = pickNumber("camera_pos_y", 2.0);
        const double pz = pickNumber("camera_pos_z", 6.0);
        const double qx = pickNumber("camera_quat_x", 0.0);
        const double qy = pickNumber("camera_quat_y", 0.0);
        const double qz = pickNumber("camera_quat_z", 0.0);
        const double qw = pickNumber("camera_quat_w", 1.0);
        const double fov = pickNumber("camera_fov", 70.0);
        const double pitch = pickNumber("camera_pitch", 0.0);
        const double roll = pickNumber("camera_roll", 0.0);
        const double yaw = pickNumber("camera_yaw", 0.0);
        out["ok"] = true;
        out["action"] = "recorded_camera";
        out["replay_path"] = replayPath;
        out["source_hash"] =
            presentation.value("source_hash", std::string());
        out["source_tick"] = presentation.contains("source_tick")
            ? presentation["source_tick"] : json(tick);
        out["tick_rate"] = presentation.value("tick_rate", 60);
        out["position"] = json::array({px, py, pz});
        out["quaternion"] = json::array({qx, qy, qz, qw});
        out["camera_pos_x"] = px;
        out["camera_pos_y"] = py;
        out["camera_pos_z"] = pz;
        out["camera_quat_x"] = qx;
        out["camera_quat_y"] = qy;
        out["camera_quat_z"] = qz;
        out["camera_quat_w"] = qw;
        out["camera_pitch"] = pitch;
        out["camera_roll"] = roll;
        out["camera_yaw"] = yaw;
        out["camera_fov"] = fov;
        out["actor_count"] = presentation.value("actor_count", 0);
        out["visible_actor_count"] = presentation.value("visible_actor_count", 0);
        out["map_path"] = presentation.value("map_path", std::string());
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["action"] = "recorded_camera";
        fields["replay_path"] = replayPath;
        fields["source_tick"] = out["source_tick"];
        fields["camera_pos_x"] = px;
        fields["camera_pos_y"] = py;
        fields["camera_pos_z"] = pz;
        fields["camera_quat_x"] = qx;
        fields["camera_quat_y"] = qy;
        fields["camera_quat_z"] = qz;
        fields["camera_quat_w"] = qw;
        fields["camera_fov"] = fov;
        fields["actor_count"] = out["actor_count"];
        emitEvent("video_editor.preview.recorded_camera", "recorded_camera",
                  {}, fields);
        pushJson(L, out);
        return 1;
    }

    if (action == "status")
    {
        json status = MimitaCreative::previewSchedulerStatus();
        status["ok"] = true;
        pushJson(L, status);
        return 1;
    }

    if (action == "frame")
    {
        const int width = std::clamp(static_cast<int>(std::llround(
            fieldNumber(L, 1, "width", 640.0))), 64, 1920);
        const int height = std::clamp(static_cast<int>(std::llround(
            fieldNumber(L, 1, "height", 360.0))), 36, 1080);
        out["width"] = width;
        out["height"] = height;
        const std::uint64_t editEpoch = static_cast<std::uint64_t>(
            std::max(0.0, fieldNumber(L, 1, "edit_epoch", 0.0)));
        const auto emitFrameEvent = [&](const char* name, const char* reason,
                                        const json& fields) {
            json all = scriptFields(*script);
            all["project_id"] = projectId;
            for (auto it = fields.begin(); it != fields.end(); ++it)
                all[it.key()] = it.value();
            emitEvent(name, reason, {}, all);
        };
        const auto publishReady = [&](const json& result,
                                      std::int64_t frameTimelineUs,
                                      int frameWidth, int frameHeight)
        {
            gVideoPreviewFrame.hasFrame = true;
            gVideoPreviewFrame.frameTimelineUs = frameTimelineUs;
            gVideoPreviewFrame.frameWidth = frameWidth;
            gVideoPreviewFrame.frameHeight = frameHeight;
            gVideoPreviewFrame.frameEditEpoch = gVideoPreviewFrame.requestEditEpoch;
            gVideoPreviewFrame.framePath =
                result.value("path", std::string());
            gVideoPreviewFrame.frameMeta = result;
            json ready = result;
            ready["ok"] = true;
            ready["ready"] = true;
            ready["pending"] = false;
            ready["timeline_us"] = frameTimelineUs;
            json fields = ready;
            fields.erase("project_id");
            emitFrameEvent("video_editor.preview.frame_ready", "frame_ready",
                           fields);
            return ready;
        };
        bool forceNew = false;
        const bool samePending = gVideoPreviewFrame.pending &&
            gVideoPreviewFrame.projectId == projectId &&
            gVideoPreviewFrame.requestTimelineUs == timelineUs &&
            gVideoPreviewFrame.requestEditEpoch == editEpoch &&
            gVideoPreviewFrame.requestWidth == width &&
            gVideoPreviewFrame.requestHeight == height;
        if (samePending)
        {
            // Polling never blocks on the worker. Only the newest request can
            // return a publishable frame; superseded results are discarded and
            // trigger a fresh request below instead of becoming stale UI.
            json result = json::object();
            std::string error;
            const bool polled = MimitaCreative::pollReplayPreviewFrame(
                gVideoPreviewFrame.requestId, result, error);
            if (!polled)
            {
                gVideoPreviewFrame.pending = false;
                gVideoPreviewFrame.requestId = 0;
                out["ok"] = false;
                out["error"] = error.empty() ? "preview-frame-failed" : error;
                emitFrameEvent("video_editor.preview.frame_failed",
                               "poll_failed",
                               {{"timeline_us", timelineUs},
                                {"error", out["error"]}});
                pushJson(L, out);
                return 1;
            }
            if (result.value("superseded", false))
            {
                gVideoPreviewFrame.pending = false;
                gVideoPreviewFrame.requestId = 0;
                forceNew = true;
            }
            else if (result.value("ready", false) && result.value("ok", false) &&
                     result.contains("path") && result["path"].is_string() &&
                     !result.value("path", std::string()).empty())
            {
                const std::int64_t readyTimeline =
                    gVideoPreviewFrame.requestTimelineUs;
                gVideoPreviewFrame.pending = false;
                gVideoPreviewFrame.requestId = 0;
                json ready = publishReady(result, readyTimeline, width, height);
                for (auto it = ready.begin(); it != ready.end(); ++it)
                    out[it.key()] = it.value();
                out["stale"] = readyTimeline != timelineUs;
                pushJson(L, out);
                return 1;
            }
            else if (result.value("ready", false) && !result.value("ok", false))
            {
                gVideoPreviewFrame.pending = false;
                gVideoPreviewFrame.requestId = 0;
                out["ok"] = false;
                out["error"] = result.value(
                    "error", std::string("preview-frame-failed"));
                emitFrameEvent("video_editor.preview.frame_failed",
                               "provider_failed",
                               {{"timeline_us", timelineUs},
                                {"error", out["error"]}});
                pushJson(L, out);
                return 1;
            }
            else
            {
                out["ok"] = true;
                out["ready"] = false;
                out["pending"] = true;
                out["request_id"] = gVideoPreviewFrame.requestId;
                out["timeline_us"] = timelineUs;
                pushJson(L, out);
                return 1;
            }
        }
        // A different timeline/size while a request is in flight supersedes it:
        // do not wait for the obsolete render and never publish it.
        if (gVideoPreviewFrame.pending && !samePending)
        {
            gVideoPreviewFrame.pending = false;
            gVideoPreviewFrame.requestId = 0;
        }
        if (!forceNew && gVideoPreviewFrame.hasFrame &&
            !fieldBool(L, 1, "force", false) &&
            gVideoPreviewFrame.projectId == projectId &&
            gVideoPreviewFrame.frameTimelineUs == timelineUs &&
            gVideoPreviewFrame.frameEditEpoch == editEpoch &&
            gVideoPreviewFrame.frameWidth == width &&
            gVideoPreviewFrame.frameHeight == height &&
            !gVideoPreviewFrame.framePath.empty())
        {
            json cached = gVideoPreviewFrame.frameMeta;
            cached["ok"] = true;
            cached["ready"] = true;
            cached["pending"] = false;
            cached["cached"] = true;
            cached["timeline_us"] = timelineUs;
            for (auto it = cached.begin(); it != cached.end(); ++it)
                out[it.key()] = it.value();
            pushJson(L, out);
            return 1;
        }
        gVideoPreviewFrame.projectId = projectId;
        gVideoPreviewFrame.requestTimelineUs = timelineUs;
        gVideoPreviewFrame.requestWidth = width;
        gVideoPreviewFrame.requestHeight = height;
        gVideoPreviewFrame.requestEditEpoch = editEpoch;
        std::uint64_t requestId = 0;
        std::string queuedPngPath;
        json queuedMeta = json::object();
        std::string error;
        const bool requested = MimitaCreative::requestReplayPreviewFrame(
            projectId, timelineUs, width, height, requestId, queuedPngPath,
            &queuedMeta, error);
        if (!requested)
        {
            gVideoPreviewFrame.pending = false;
            out["ok"] = false;
            out["error"] = error.empty() ? "preview-frame-unavailable" : error;
            emitFrameEvent("video_editor.preview.frame_failed", "request_failed",
                           {{"timeline_us", timelineUs},
                            {"error", out["error"]}});
            pushJson(L, out);
            return 1;
        }
        if (queuedMeta.value("ready", false) && queuedMeta.contains("path") &&
            queuedMeta["path"].is_string() &&
            !queuedMeta.value("path", std::string()).empty())
        {
            gVideoPreviewFrame.pending = false;
            gVideoPreviewFrame.requestId = 0;
            json ready = publishReady(queuedMeta, timelineUs, width, height);
            for (auto it = ready.begin(); it != ready.end(); ++it)
                out[it.key()] = it.value();
            pushJson(L, out);
            return 1;
        }
        gVideoPreviewFrame.pending = true;
        gVideoPreviewFrame.requestId = requestId;
        out["ok"] = true;
        out["ready"] = false;
        out["pending"] = true;
        out["request_id"] = requestId;
        out["timeline_us"] = timelineUs;
        if (queuedMeta.contains("superseded_request_id"))
            out["superseded_request_id"] = queuedMeta["superseded_request_id"];
        emitFrameEvent("video_editor.preview.frame_requested", "frame_requested",
                       {{"timeline_us", timelineUs},
                        {"request_id", requestId},
                        {"superseded_request_id",
                         queuedMeta.value("superseded_request_id", 0ULL)},
                        {"width", width},
                        {"height", height}});
        pushJson(L, out);
        return 1;
    }

    if (action == "seek")
    {
        const MimitaCreative::TimelineSeekResult seek =
            MimitaCreative::seekTimeline(projectId, "main", timelineUs,
                                          trackId, fpsText, "main");
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["action"] = "seek";
        fields["timeline_us"] = timelineUs;
        fields["track_id"] = trackId;
        fields["fps"] = fpsText;
        if (cameraKeyframes > 0 || hasCameraFov)
        {
            fields["camera_keyframes"] = cameraKeyframes;
            if (hasCameraFov) fields["camera_fov"] = cameraFov;
        }
        if (seek.ok)
        {
            out["ok"] = true;
            out["clip_id"] = seek.clip_id;
            out["source_us"] = seek.source_us;
            out["source_time"] = seek.source_time;
            out["timeline_time"] = seek.timeline_time;
            out["output_frame"] = seek.output_frame;
            out["has_remap"] = seek.has_remap;
            out["revision"] = seek.revision;
            fields["ok"] = true;
            fields["clip_id"] = seek.clip_id;
            fields["source_us"] = seek.source_us;
            fields["source_time"] = seek.source_time;
            fields["timeline_time"] = seek.timeline_time;
            fields["output_frame"] = seek.output_frame;
            fields["has_remap"] = seek.has_remap;
            emitEvent("video_editor.preview.scrubbed", "scrubbed", {},
                      fields);
        }
        else
        {
            out["error"] = seek.error;
            fields["ok"] = false;
            fields["reason"] = seek.error;
            emitEvent("video_editor.preview.scrubbed", "empty", {}, fields);
        }
        if (gVideoEditorAudioLoaded || fieldBool(L, 1, "audition", false))
        {
            const std::string audioClipId =
                audioClipAtTimelineTime(state, timelineUs);
            const bool audition = fieldBool(L, 1, "audition", false);
            if (audition) {
                out["audition"] = true;
                fields["audition"] = true;
            }
            if (!audioClipId.empty())
            {
                MimitaCreative::AudioTransportResult audio;
                if (audition && !gVideoEditorAudioLoaded)
                {
                    audio = MimitaCreative::audioTransportPlay(
                        projectId, audioClipId, timelineUs, "main");
                    if (audio.ok) gVideoEditorAudioLoaded = true;
                }
                else
                {
                    audio = MimitaCreative::audioTransportSeek(
                        projectId, audioClipId, timelineUs, "main");
                }
                out["audio_clip_id"] = audioClipId;
                out["audio_ok"] = audio.ok;
                fields["audio_clip_id"] = audioClipId;
                fields["audio_ok"] = audio.ok;
                if (!audio.ok)
                {
                    out["audio_error"] = audio.error;
                    fields["audio_error"] = audio.error;
                }
            }
            else if (audition)
            {
                out["audio_ok"] = false;
                fields["audio_ok"] = false;
            }
        }
        pushJson(L, out);
        return 1;
    }

    if (action == "play" || action == "pause" || action == "stop")
    {
        out["ok"] = true;
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["action"] = action;
        fields["timeline_us"] = timelineUs;
        fields["fps"] = fpsText;
        if (hasCameraFov) fields["camera_fov"] = cameraFov;
        const std::string audioClipId =
            audioClipAtTimelineTime(state, timelineUs);
        if (action == "play" && !audioClipId.empty())
        {
            const MimitaCreative::AudioTransportResult audio =
                MimitaCreative::audioTransportPlay(projectId, audioClipId,
                                                   timelineUs, "main");
            gVideoEditorAudioLoaded = audio.ok;
            out["audio_clip_id"] = audioClipId;
            out["audio_ok"] = audio.ok;
            if (!audio.ok) out["audio_error"] = audio.error;
            fields["audio_clip_id"] = audioClipId;
            fields["audio_ok"] = audio.ok;
        }
        else if (action != "play" && gVideoEditorAudioLoaded)
        {
            (void)MimitaCreative::audioTransportStop();
            gVideoEditorAudioLoaded = false;
        }
        const MimitaCreative::TimelineSeekResult seek =
            MimitaCreative::seekTimeline(projectId, "main", timelineUs,
                                          trackId, fpsText, "main");
        if (seek.ok)
        {
            out["clip_id"] = seek.clip_id;
            out["source_us"] = seek.source_us;
            out["source_time"] = seek.source_time;
            out["output_frame"] = seek.output_frame;
            fields["clip_id"] = seek.clip_id;
            fields["source_us"] = seek.source_us;
            fields["source_time"] = seek.source_time;
        }
        std::string eventName =
            action == "play" ? "video_editor.preview.played" :
            (action == "pause" ? "video_editor.preview.paused"
                               : "video_editor.preview.stopped");
        emitEvent(eventName.c_str(), action.c_str(), {}, fields);
        pushJson(L, out);
        return 1;
    }
    out["error"] = "unknown-preview-action";
    pushJson(L, out);
    return 1;
}

int api_video_editor(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "video.editor"))
        return 0;
    const std::string action = lua_istable(L, 1)
        ? fieldString(L, 1, "action", "") : std::string();
    const std::string projectId = videoProjectIdAt(L, 1);
    json out = {{"ok", false}, {"action", action},
                {"project_id", projectId}};
    MimitaCreative::CreativeKernel& kernel =
        MimitaCreative::CreativeKernel::instance();

    if (action == "close")
    {
        gVideoEditorCloseRequested = true;
        const MimitaCreative::ProjectQuery query =
            kernel.queryProject(projectId, "main");
        out["ok"] = true;
        out["revision"] = query.found ? query.revision : 0;
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["action"] = "close";
        emitEvent("video_editor.app.close_requested", "close", {}, fields);
        pushJson(L, out);
        return 1;
    }
    if (action == "save")
    {
        const MimitaCreative::ProjectQuery query =
            kernel.queryProject(projectId, "main");
        if (!query.found)
        {
            out["error"] = query.error.empty() ? "project-not-found"
                                               : query.error;
        }
        else
        {
            out["ok"] = true;
            out["revision"] = query.revision;
            out["content_hash"] = query.content_hash;
            json fields = scriptFields(*script);
            fields["project_id"] = projectId;
            fields["revision"] = query.revision;
            fields["content_hash"] = query.content_hash;
            fields["result"] = "saved";
            fields["source"] = "editor_explicit_save";
            fields["saved_at_utc"] = MimitaCreative::utcNow();
            emitEvent("video_editor.project.saved", "save", {}, fields);
        }
        pushJson(L, out);
        return 1;
    }
    if (action == "reopen")
    {
        kernel.clearCache();
        const MimitaCreative::OperationResult opened = kernel.openProject(
            projectId, "main", "lua-video-editor", "video-editor",
            "video_editor");
        if (!opened.accepted)
        {
            out["error"] = opened.reason.empty() ? opened.reason_code
                                                 : opened.reason;
        }
        else
        {
            out["ok"] = true;
            out["revision"] = opened.revision;
            out["content_hash"] = opened.content_hash;
            out["restored"] = opened.restored;
        }
        pushJson(L, out);
        return 1;
    }
    if (action == "edit_rejected")
    {
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["operation"] = fieldString(L, 1, "operation", "");
        fields["target_object_id"] =
            fieldString(L, 1, "target", fieldString(L, 1, "target_id", ""));
        fields["target_property"] =
            fieldString(L, 1, "property", "");
        fields["reason_code"] = fieldString(L, 1, "reason_code", "");
        fields["reason"] = fieldString(L, 1, "reason", "");
        const MimitaCreative::ProjectQuery query =
            kernel.queryProject(projectId, "main");
        fields["revision"] = query.found ? query.revision : 0;
        const std::string reasonCode =
            fieldString(L, 1, "reason_code", "");
        const std::string reason = fieldString(L, 1, "reason", "");
        emitEvent("video_editor.edit.rejected", reasonCode.c_str(), reason,
                  fields);
        out["ok"] = true;
        pushJson(L, out);
        return 1;
    }
    if (action == "camera_keyframed")
    {
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        fields["target_id"] =
            fieldString(L, 1, "target_id", "camera-main");
        fields["property"] = fieldString(L, 1, "property", "");
        fields["time_us"] = static_cast<std::int64_t>(std::llround(
            fieldNumber(L, 1, "time_us", 0.0)));
        fields["value"] = scriptTableFieldJson(L, 1, "value");
        fields["interpolation"] =
            fieldString(L, 1, "interpolation", "linear");
        const MimitaCreative::ProjectQuery query =
            kernel.queryProject(projectId, "main");
        fields["revision"] = query.found ? query.revision : 0;
        emitEvent("video_editor.camera.keyframed", "keyframe", {}, fields);
        out["ok"] = true;
        pushJson(L, out);
        return 1;
    }
    if (action == "audio_waveform")
    {
        const std::string assetId = fieldString(L, 1, "asset_id", "");
        const int requested = static_cast<int>(std::llround(
            fieldNumber(L, 1, "buckets", 64.0)));
        const std::uint32_t buckets = static_cast<std::uint32_t>(
            std::clamp(requested, 8, 1024));
        if (assetId.empty())
        {
            out["error"] = "asset_id-required";
            pushJson(L, out);
            return 1;
        }
        const MimitaCreative::AudioWaveformResult result =
            MimitaCreative::generateWaveformForAsset(
                projectId, assetId, buckets, "main");
        out["ok"] = result.ok;
        out["asset_id"] = assetId;
        out["waveform"] = result.waveform;
        out["generation_ms"] = result.generation_ms;
        if (!result.ok) out["error"] = result.error;
        pushJson(L, out);
        return 1;
    }
    if (action == "audio_ui")
    {
        const std::string kind = fieldString(L, 1, "kind", "");
        static const std::pair<const char*, const char*> kAllowed[] = {
            {"waveform.rendered", "video_editor.audio.waveform.rendered"},
            {"drag.committed", "video_editor.audio.drag.committed"},
            {"trim.committed", "video_editor.audio.trim.committed"},
            {"split.committed", "video_editor.audio.split.committed"},
            {"volume.changed", "video_editor.audio.volume.changed"},
            {"fade.changed", "video_editor.audio.fade.changed"},
            {"keyframe.changed", "video_editor.audio.keyframe.changed"},
            {"tempo.changed", "video_editor.audio.tempo.changed"},
            {"lyric.added", "video_editor.audio.lyric.added"},
            {"snap.changed", "video_editor.audio.snap.changed"},
            {"audition", "video_editor.audio.audition"},
            {"picker.opened", "video_editor.audio.picker.opened"},
            {"file.imported", "video_editor.audio.file.imported"}
        };
        const char* eventName = nullptr;
        for (const auto& candidate : kAllowed)
            if (kind == candidate.first) { eventName = candidate.second; break; }
        if (!eventName)
        {
            out["error"] = "unsupported-audio-ui-kind";
            pushJson(L, out);
            return 1;
        }
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        const MimitaCreative::ProjectQuery query =
            kernel.queryProject(projectId, "main");
        fields["revision"] = query.found ? query.revision : 0;
        const json extra = scriptTableFieldJson(L, 1, "fields");
        if (extra.is_object())
            for (auto it = extra.begin(); it != extra.end(); ++it)
                fields[it.key()] = it.value();
        emitEvent(eventName, kind.c_str(), {}, fields);
        out["ok"] = true;
        out["event"] = eventName;
        pushJson(L, out);
        return 1;
    }
    if (action == "world_call")
    {
        const std::string operation = fieldString(L, 1, "operation", "");
        if (operation.rfind("replay.world.", 0) != 0)
        {
            out["error"] = "unsupported-world-operation";
            pushJson(L, out);
            return 1;
        }
        json options = scriptTableFieldJson(L, 1, "options");
        if (!options.is_object()) options = json::object();
        if (!options.contains("project_id") && !projectId.empty())
            options["project_id"] = projectId;
        json result = json::object();
        std::string error;
        const bool ok = ReplayWorld::capabilityCall(operation, options,
                                                    result, error);
        out["ok"] = ok;
        out["operation"] = operation;
        if (result.is_object())
        {
            for (auto it = result.begin(); it != result.end(); ++it)
                out[it.key()] = it.value();
        }
        if (!ok)
            out["error"] = error.empty() ? "replay-world-call-failed" : error;
        pushJson(L, out);
        return 1;
    }
    if (action == "ui_event")
    {
        const std::string kind = fieldString(L, 1, "kind", "");
        static const std::pair<const char*, const char*> kAllowed[] = {
            {"timeline_split", "video_editor.timeline.split"},
            {"timeline_zoom", "video_editor.timeline.zoom"},
            {"timeline_scroll", "video_editor.timeline.scroll"},
            {"marker_shortcut", "video_editor.marker.shortcut"},
            {"save_shortcut", "video_editor.save.shortcut"},
            {"export_settings_changed", "video_editor.export.settings.changed"},
            {"export_cancel_requested", "video_editor.export.cancel_requested"}
        };
        const char* eventName = nullptr;
        for (const auto& candidate : kAllowed)
            if (kind == candidate.first) { eventName = candidate.second; break; }
        if (!eventName)
        {
            out["error"] = "unsupported-ui-event-kind";
            pushJson(L, out);
            return 1;
        }
        json fields = scriptFields(*script);
        fields["project_id"] = projectId;
        const MimitaCreative::ProjectQuery query =
            kernel.queryProject(projectId, "main");
        fields["revision"] = query.found ? query.revision : 0;
        const json extra = scriptTableFieldJson(L, 1, "fields");
        if (extra.is_object())
            for (auto it = extra.begin(); it != extra.end(); ++it)
                fields[it.key()] = it.value();
        emitEvent(eventName, kind.c_str(), {}, fields);
        out["ok"] = true;
        out["event"] = eventName;
        pushJson(L, out);
        return 1;
    }
    if (action == "audio_sync")
    {
        const std::string clipId = fieldString(L, 1, "clip_id", "");
        if (clipId.empty())
        {
            out["error"] = "clip_id-required";
            pushJson(L, out);
            return 1;
        }
        const std::int64_t timelineUs = static_cast<std::int64_t>(std::llround(
            fieldNumber(L, 1, "timeline_us", 0.0)));
        const std::string fpsText = fieldString(L, 1, "fps", "60");
        const MimitaCreative::AudioSyncResult result =
            MimitaCreative::audioProjectSync(
                projectId, clipId, timelineUs, fpsText, "main");
        if (result.fields.is_object())
            for (auto it = result.fields.begin(); it != result.fields.end(); ++it)
                out[it.key()] = it.value();
        out["ok"] = result.ok;
        if (!result.ok) out["error"] = result.error;
        pushJson(L, out);
        return 1;
    }
    out["error"] = "unknown-editor-action";
    pushJson(L, out);
    return 1;
}

int api_video_export(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "video.export"))
        return 0;
    const std::string action = lua_istable(L, 1)
        ? fieldString(L, 1, "action", "") : std::string();
    const std::string projectId = videoProjectIdAt(L, 1);
    json out = {{"ok", false}, {"action", action},
                {"project_id", projectId}};

    if (action == "start")
    {
        MimitaCreative::VideoExportOptions options;
        options.width = static_cast<int>(
            std::llround(fieldNumber(L, 1, "width", 0.0)));
        options.height = static_cast<int>(
            std::llround(fieldNumber(L, 1, "height", 0.0)));
        options.fps = fieldString(L, 1, "fps", "");
        options.container = fieldString(L, 1, "container", "");
        options.outputPath = fieldString(
            L, 1, "output_path", fieldString(L, 1, "outputPath", ""));
        options.crf = static_cast<int>(
            std::llround(fieldNumber(L, 1, "crf", 23.0)));
        options.audioBitrateKbps = static_cast<int>(
            std::llround(fieldNumber(L, 1, "audio_bitrate_kbps", 192.0)));
        options.includeAudio = fieldBool(L, 1, "include_audio", true);
        std::string jobId;
        std::string error;
        const bool ok = MimitaCreative::startVideoExport(
            projectId, options, jobId, error);
        out["ok"] = ok;
        out["job_id"] = jobId;
        if (!ok) out["error"] = error;
        pushJson(L, out);
        return 1;
    }
    if (action == "status")
    {
        const json status = MimitaCreative::videoExportStatus();
        if (status.is_object())
        {
            for (auto it = status.begin(); it != status.end(); ++it)
                out[it.key()] = it.value();
        }
        out["ok"] = true;
        out["action"] = "status";
        pushJson(L, out);
        return 1;
    }
    if (action == "cancel")
    {
        std::string error;
        const bool ok = MimitaCreative::cancelVideoExport(error);
        out["ok"] = ok;
        if (!ok) out["error"] = error;
        pushJson(L, out);
        return 1;
    }
    if (action == "preview")
    {
        MimitaCreative::VideoPreviewOptions options;
        options.width = static_cast<int>(
            std::llround(fieldNumber(L, 1, "width", 0.0)));
        options.height = static_cast<int>(
            std::llround(fieldNumber(L, 1, "height", 0.0)));
        options.outputPath = fieldString(
            L, 1, "path", fieldString(L, 1, "output_path", ""));
        const std::int64_t timelineUs = static_cast<std::int64_t>(
            std::llround(fieldNumber(L, 1, "timeline_us", 0.0)));
        json result = json::object();
        std::string error;
        const bool ok = MimitaCreative::renderVideoPreview(
            projectId, timelineUs, options, result, error);
        out["ok"] = ok;
        if (ok && result.is_object())
        {
            for (auto it = result.begin(); it != result.end(); ++it)
                out[it.key()] = it.value();
        }
        else
        {
            out["error"] = error;
        }
        pushJson(L, out);
        return 1;
    }
    if (action == "open_output")
    {
        const std::string mode = fieldString(L, 1, "mode", "folder");
        const bool dryRun = fieldBool(L, 1, "dry_run", false);
        json result = json::object();
        std::string error;
        const bool ok = MimitaCreative::openVideoExportOutput(
            projectId, mode, dryRun, result, error);
        out["ok"] = ok;
        if (result.is_object())
        {
            for (auto it = result.begin(); it != result.end(); ++it)
                out[it.key()] = it.value();
        }
        if (!ok) out["error"] = error;
        pushJson(L, out);
        return 1;
    }
    out["error"] = "unknown-export-action";
    pushJson(L, out);
    return 1;
}

namespace {

std::string utcIsoFromFileTime(const fs::file_time_type& ft)
{
    using namespace std::chrono;
    const auto sctp = time_point_cast<system_clock::duration>(
        ft - fs::file_time_type::clock::now() + system_clock::now());
    std::time_t tt = system_clock::to_time_t(sctp);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif
    char buf[40];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

bool readFileFirstLine(const fs::path& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::getline(in, out);
    if (!out.empty() && out.back() == '\r') out.pop_back();
    return !out.empty();
}

bool readFileLastNonEmptyLine(const fs::path& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamoff size = in.tellg();
    if (size <= 0) return false;
    const std::streamoff chunk = std::min<std::streamoff>(size, 256 * 1024);
    in.seekg(size - chunk);
    std::string tail(static_cast<std::size_t>(chunk), '\0');
    in.read(tail.data(), chunk);
    while (!tail.empty() &&
           (tail.back() == '\n' || tail.back() == '\r' || tail.back() == ' '))
        tail.pop_back();
    if (tail.empty()) return false;
    const std::size_t pos = tail.find_last_of('\n');
    out = pos == std::string::npos ? tail : tail.substr(pos + 1);
    if (!out.empty() && out.back() == '\r') out.pop_back();
    return !out.empty();
}

bool isReplayStreamPath(const fs::path& path)
{
    const std::string name = path.filename().string();
    const std::string suffix = ".replaylog.jsonl";
    return name.size() >= suffix.size() &&
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
}

json videoRecordingMetadata(const fs::path& path, std::string& error)
{
    error.clear();
    json out = json::object();
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec)
    {
        error = "file-missing";
        return out;
    }
    const auto writeTime = fs::last_write_time(path, ec);
    const std::string modifiedUtc = ec ? std::string() : utcIsoFromFileTime(writeTime);
    std::string firstLine;
    if (!readFileFirstLine(path, firstLine))
    {
        error = "empty-file";
        return out;
    }
    json header = json::parse(firstLine, nullptr, false);
    if (header.is_discarded() || !header.is_object() ||
        header.value("format", std::string()) != "mimita-replay-stream")
    {
        error = "not-replay-stream";
        return out;
    }
    const std::string record = header.value("r", header.value("record", std::string()));
    if (record != "header")
    {
        error = "missing-stream-header";
        return out;
    }
    const std::string created = header.value("start_at_utc", std::string());
    const int tickRate = header.value("tick_rate", 60);
    const int schema = header.value("schema_version", 0);
    const std::string formula = header.value("capture_schema", std::string());
    std::string footerLine;
    json footer = json::object();
    bool complete = false;
    if (readFileLastNonEmptyLine(path, footerLine))
    {
        json parsed = json::parse(footerLine, nullptr, false);
        if (parsed.is_object() &&
            parsed.value("r", parsed.value("record", std::string())) == "footer")
        {
            footer = std::move(parsed);
            complete = true;
        }
    }
    int totalTicks = footer.value("total_ticks", 0);
    const int rate = footer.value("tick_rate", tickRate > 0 ? tickRate : 60);
    const double durationMs = rate > 0 ? (1000.0 * totalTicks / rate) : 0.0;
    out = {
        {"path", path.generic_string()},
        {"filename", path.filename().string()},
        {"name", path.filename().string()},
        {"created_utc", created.empty() ? modifiedUtc : created},
        {"modified_utc", modifiedUtc},
        {"size_bytes", static_cast<std::uint64_t>(size)},
        {"duration_ms", durationMs},
        {"tick_rate", rate},
        {"total_ticks", totalTicks},
        {"schema_version", schema},
        {"capture_schema", formula},
        {"record_id", header.value("record_id", std::string())},
        {"source_kind", header.value("source_kind", std::string())},
        {"map_name", header.value("map_name", std::string())},
        {"map_path", header.value("map_path", std::string())},
        {"source_hash", footer.value("source_hash", std::string())},
        {"stop_at_utc", footer.value("stop_at_utc", std::string())},
        {"complete", complete},
        {"categories_present", footer.value("categories_present", json::array())},
        {"categories_absent", footer.value("categories_absent", json::array())},
        {"categories_unsupported", footer.value("categories_unsupported", json::array())}
    };
    return out;
}

json listVideoRecordings()
{
    json list = json::array();
    const fs::path dir = fs::path("replays") / "recordings";
    std::error_code ec;
    if (!fs::is_directory(dir, ec))
        return list;
    struct Entry { fs::file_time_type writeTime; fs::path path; };
    std::vector<Entry> entries;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    {
        if (!it->is_regular_file(ec)) continue;
        if (!isReplayStreamPath(it->path())) continue;
        const auto wt = it->last_write_time(ec);
        if (!ec) entries.push_back({wt, it->path()});
    }
    std::sort(entries.begin(), entries.end(),
        [](const Entry& a, const Entry& b) { return a.writeTime > b.writeTime; });
    for (const auto& entry : entries)
    {
        std::string metaError;
        json meta = videoRecordingMetadata(entry.path, metaError);
        if (!metaError.empty())
        {
            list.push_back({
                {"path", entry.path.generic_string()},
                {"filename", entry.path.filename().string()},
                {"name", entry.path.filename().string()},
                {"error", metaError},
                {"size_bytes", static_cast<std::uint64_t>(fs::file_size(entry.path, ec))}
            });
            continue;
        }
        meta["supported"] = meta.value("schema_version", 0) >= 2 &&
                            meta.value("complete", false) &&
                            meta.value("total_ticks", 0) > 0;
        meta["media_type"] = "replay_stream";
        list.push_back(std::move(meta));
    }
    return list;
}

} // namespace

int api_video_media(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "video.media"))
        return 0;
    const std::string action = lua_istable(L, 1)
        ? fieldString(L, 1, "action", "list_recordings") : std::string("list_recordings");
    const std::string requestedPath = lua_istable(L, 1)
        ? fieldString(L, 1, "path", "") : std::string();
    json out = {{"ok", false}, {"action", action}};
    if (action == "list_recordings")
    {
        json recordings = listVideoRecordings();
        out["ok"] = true;
        out["count"] = recordings.size();
        out["recordings"] = std::move(recordings);
        json fields = scriptFields(*script);
        fields["action"] = action;
        fields["count"] = out["count"];
        emitEvent("video_editor.media.recordings.listed", "listed", {}, fields);
        pushJson(L, out);
        return 1;
    }
    if (action == "inspect")
    {
        if (requestedPath.empty())
        {
            out["error"] = "path-required";
            pushJson(L, out);
            return 1;
        }
        const fs::path path = fs::path(requestedPath);
        std::error_code ec;
        if (!fs::is_regular_file(path, ec))
        {
            out["error"] = "file-missing";
            pushJson(L, out);
            return 1;
        }
        std::string lower = path.extension().string();
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (isReplayStreamPath(path))
        {
            std::string metaError;
            json meta = videoRecordingMetadata(path, metaError);
            if (!metaError.empty())
            {
                out["error"] = metaError;
                pushJson(L, out);
                return 1;
            }
            out = meta;
            out["ok"] = true;
            out["action"] = "inspect";
            out["media_type"] = "replay_stream";
            out["supported"] = out.value("schema_version", 0) >= 2 &&
                                out.value("complete", false) &&
                                out.value("total_ticks", 0) > 0;
            pushJson(L, out);
            return 1;
        }
        out["ok"] = true;
        out["path"] = path.generic_string();
        out["filename"] = path.filename().string();
        out["size_bytes"] = static_cast<std::uint64_t>(fs::file_size(path, ec));
        out["media_type"] = (lower == ".wav") ? "audio_wav" :
            (lower == ".png" || lower == ".jpg" || lower == ".jpeg") ? "image" : "file";
        pushJson(L, out);
        return 1;
    }
    if (action == "pick_replay" || action == "pick_music" || action == "pick_export_path")
    {
        const bool save = action == "pick_export_path";
        std::string initialDir;
        const char* title = "Open Replay Recording";
        const char* filter = "MiMITA Replay Recordings (*.replaylog.jsonl)\0*.replaylog.jsonl\0All Files (*.*)\0*.*\0";
        const char* defaultExt = nullptr;
        if (action == "pick_replay")
        {
            initialDir = fs::absolute(fs::path("replays") / "recordings").string();
        }
        else if (action == "pick_music")
        {
            title = "Import WAV Music";
            filter = "WAV Audio (*.wav)\0*.wav\0All Files (*.*)\0*.*\0";
            initialDir = fs::absolute(fs::path("replays")).string();
            std::error_code ec;
            fs::create_directories(initialDir, ec);
        }
        else
        {
            title = "Export Video As";
            filter = "MP4 Video (*.mp4)\0*.mp4\0MOV Video (*.mov)\0*.mov\0";
            defaultExt = "mp4";
            initialDir = fs::absolute(fs::path("replays") / "exports").string();
            std::error_code ec;
            fs::create_directories(initialDir, ec);
        }
        std::string selected;
        const bool picked = nativeFileDialog(save, title, initialDir, selected,
                                             filter, defaultExt);
        if (!picked || selected.empty())
        {
            out["ok"] = false;
            out["cancelled"] = true;
            pushJson(L, out);
            return 1;
        }
        out["ok"] = true;
        out["path"] = fs::path(selected).generic_string();
        out["filename"] = fs::path(selected).filename().string();
        json fields = scriptFields(*script);
        fields["action"] = action;
        fields["path"] = out["path"];
        emitEvent("video_editor.media.picked", "picked", {}, fields);
        pushJson(L, out);
        return 1;
    }
    out["error"] = "unknown-media-action";
    pushJson(L, out);
    return 1;
}

int api_video_project_state(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "video.project_state"))
        return 0;
    const char* projectId = luaL_optstring(L, 1, "");
    std::string document;
    std::uint64_t revision = 0;
    std::string contentHash;
    std::string error;
    const bool ok = VideoProjectStore::loadDocumentSync(
        projectId ? projectId : "", std::nullopt, document, revision,
        contentHash, error);
    lua_newtable(L);
    lua_pushboolean(L, ok ? 1 : 0);
    lua_setfield(L, -2, "found");
    lua_pushinteger(L, static_cast<lua_Integer>(revision));
    lua_setfield(L, -2, "revision");
    lua_pushlstring(L, contentHash.data(), contentHash.size());
    lua_setfield(L, -2, "content_hash");
    lua_pushlstring(L, document.data(), document.size());
    lua_setfield(L, -2, "document");
    lua_pushlstring(L, error.data(), error.size());
    lua_setfield(L, -2, "error");
    json fields = scriptFields(*script);
    fields["project_id"] = projectId ? projectId : "";
    fields["found"] = ok;
    fields["revision"] = revision;
    emitEvent("luau.video.project_state", ok ? "found" : "missing", {}, fields);
    return 1;
}

int api_video_queue_open(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "video.queue_open"))
        return 0;
    const char* projectId = luaL_optstring(L, 1, "");
    std::string jobId;
    std::string error;
    const bool ok = VideoProjectStore::queueOpen(projectId ? projectId : "",
                                                 std::nullopt, jobId, error);
    json fields = scriptFields(*script);
    fields["project_id"] = projectId ? projectId : "";
    fields["queued"] = ok;
    fields["job_id"] = jobId;
    emitEvent("luau.video.queue_open", ok ? "queued" : "rejected", {}, fields);
    if (!ok)
    {
        lua_pushnil(L);
        lua_pushlstring(L, error.data(), error.size());
        return 2;
    }
    lua_pushlstring(L, jobId.data(), jobId.size());
    return 1;
}

int api_render_postfx(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "render.postfx"))
        return 0;
    if (!lua_istable(L, 1))
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    PostFX& fx = PostFX::instance();
    PostFXData data = fx.data();
    data.brightness = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "brightness", data.brightness)), 0.0f, 8.0f);
    data.contrast = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "contrast", data.contrast)), 0.0f, 8.0f);
    data.saturation = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "saturation", data.saturation)), 0.0f, 8.0f);
    data.gamma = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "gamma", data.gamma)), 0.1f, 8.0f);
    data.hueShift = static_cast<float>(fieldNumber(L, 1, "hue_shift", data.hueShift));
    data.vignette = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "vignette", data.vignette)), 0.0f, 2.0f);
    data.filmGrain = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "film_grain", data.filmGrain)), 0.0f, 2.0f);
    data.chromaticAberration = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "chromatic_aberration", data.chromaticAberration)),
        0.0f, 8.0f);
    data.scanlines = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "scanlines", data.scanlines)), 0.0f, 4.0f);
    data.pixelation = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "pixelation", data.pixelation)), 0.0f, 64.0f);
    data.posterize = std::clamp(static_cast<float>(
        fieldNumber(L, 1, "posterize", data.posterize)), 0.0f, 64.0f);
    fx.applyConfig(data);
    if (const char* preset = luaL_optstring(L, 2, nullptr);
        preset && *preset)
        fx.applyPreset(preset);
    json fields = scriptFields(*script);
    fields["kind"] = "render.postfx";
    fields["brightness"] = data.brightness;
    fields["contrast"] = data.contrast;
    fields["saturation"] = data.saturation;
    fields["vignette"] = data.vignette;
    fields["chromatic_aberration"] = data.chromaticAberration;
    emitEvent("luau.client.presentation", "postfx", {}, fields);
    lua_pushboolean(L, 1);
    return 1;
}

std::string creativeTableString(lua_State* L, int table, const char* key,
                                const std::string& fallback = "")
{
    return fieldString(L, table, key, fallback);
}

void pushCreativeResult(lua_State* L,
                        const MimitaCreative::OperationResult& result)
{
    nlohmann::json parsed = nlohmann::json::parse(
        result.result_json.empty() ? "{}" : result.result_json, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object())
        parsed = nlohmann::json::object();
    parsed["accepted"] = result.accepted;
    parsed["rejected"] = result.rejected;
    parsed["conflict"] = result.conflict;
    parsed["restored"] = result.restored;
    parsed["operation_id"] = result.operation_id;
    parsed["project_id"] = result.project_id;
    parsed["branch_id"] = result.branch_id;
    parsed["operation_type"] = result.operation_type;
    parsed["stage"] = result.stage;
    parsed["reason_code"] = result.reason_code;
    parsed["reason"] = result.reason;
    parsed["revision"] = result.revision;
    parsed["server_seq"] = result.server_seq;
    parsed["current_revision"] = result.current_revision;
    parsed["content_hash"] = result.content_hash;
    parsed["normalized_hash"] = result.normalized_hash;
    pushJson(L, parsed);
}

int api_creative_create_project(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.create_project"))
        return 0;
    if (!lua_istable(L, 1))
    {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "create_project requires an options table");
        return 2;
    }
    const std::string projectId = creativeTableString(L, 1, "project_id");
    const std::string kind = creativeTableString(L, 1, "kind", "test");
    const std::string owner = creativeTableString(L, 1, "owner", "local");
    const std::string name = creativeTableString(L, 1, "name", projectId);
    const std::string client = creativeTableString(L, 1, "client_id", "lua");
    const std::string session = creativeTableString(L, 1, "session_id", "lua");
    const MimitaCreative::OperationResult result =
        MimitaCreative::CreativeKernel::instance().createProject(
            projectId, kind, owner, name, client, session, "lua");
    pushCreativeResult(L, result);
    return 1;
}

int api_creative_open_project(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.open_project"))
        return 0;
    std::string projectId;
    std::string branch = "main";
    std::string client = "lua";
    std::string session = "lua";
    if (lua_isstring(L, 1))
    {
        projectId = lua_tostring(L, 1);
        if (lua_isstring(L, 2)) branch = lua_tostring(L, 2);
    }
    else if (lua_istable(L, 1))
    {
        projectId = creativeTableString(L, 1, "project_id");
        branch = creativeTableString(L, 1, "branch_id", "main");
        client = creativeTableString(L, 1, "client_id", "lua");
        session = creativeTableString(L, 1, "session_id", "lua");
    }
    pushCreativeResult(L, MimitaCreative::CreativeKernel::instance().openProject(
        projectId, branch, client, session, "lua"));
    return 1;
}

int api_editor_request(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.submit"))
        return 0;
    std::string payload;
    if (lua_isstring(L, 1)) {
        payload = lua_tostring(L, 1);
    } else if (lua_istable(L, 1)) {
        payload = jsonFromLua(L, 1, 0).dump();
    } else {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "editor.request requires a JSON string or request table");
        return 2;
    }
    Script* snapshot = t_script;
    Terminal::instance().executeWithRequestId("editor " + payload, "luau-editor");
    t_script = snapshot;
    json result;
    try {
        result = json::parse(MimitaEditor::lastEditorResultJson());
    } catch (...) {
        result = json{{"ok", false}, {"error", "no_structured_result"}};
    }
    pushJsonToLua(L, result);
    return 1;
}

int api_creative_submit(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.submit"))
        return 0;
    if (!lua_istable(L, 1))
    {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "submit requires an operation table");
        return 2;
    }
    MimitaCreative::OperationRequest request;
    request.schema_version = creativeTableString(L, 1, "schema_version", "2");
    request.operation_id = creativeTableString(L, 1, "operation_id");
    request.project_id = creativeTableString(L, 1, "project_id");
    request.branch_id = creativeTableString(L, 1, "branch_id", "main");
    request.operation_type = creativeTableString(L, 1, "operation_type");
    request.author = creativeTableString(L, 1, "author",
        creativeTableString(L, 1, "principal_id",
            creativeTableString(L, 1, "author_user_id")));
    request.client_id = creativeTableString(L, 1, "client_id", "lua");
    request.session_id = creativeTableString(L, 1, "session_id", "lua");
    request.interface_name = "lua";
    request.target_object_id = creativeTableString(L, 1, "target_object_id");
    request.target_property = creativeTableString(L, 1, "target_property");
    request.client_tick = static_cast<std::uint64_t>(std::max(0.0,
        fieldNumber(L, 1, "client_tick", static_cast<double>(capabilityTick()))));
    double base = 0.0;
    bool hasBase = false;
    lua_getfield(L, 1, "base_revision");
    if (lua_isnumber(L, -1)) { base = lua_tonumber(L, -1); hasBase = true; }
    lua_pop(L, 1);
    if (hasBase)
        request.base_revision = static_cast<std::uint64_t>(std::max(0.0, base));
    else
    {
        const MimitaCreative::ProjectQuery query =
            MimitaCreative::CreativeKernel::instance().queryProject(
                request.project_id, request.branch_id);
        request.base_revision = query.found ? query.revision : 0;
    }
    lua_getfield(L, 1, "args");
    if (lua_istable(L, -1))
        request.args_json = jsonFromLua(L, -1, 0).dump();
    else if (lua_isstring(L, -1))
        request.args_json = lua_tostring(L, -1);
    lua_pop(L, 1);
    if (request.args_json.empty()) request.args_json = "{}";
    pushCreativeResult(L, MimitaCreative::CreativeKernel::instance().submit(request));
    return 1;
}

int api_creative_query(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.query"))
        return 0;
    std::string projectId;
    std::string branch = "main";
    bool includeHistory = false;
    if (lua_isstring(L, 1))
        projectId = lua_tostring(L, 1);
    else if (lua_istable(L, 1))
    {
        projectId = creativeTableString(L, 1, "project_id");
        branch = creativeTableString(L, 1, "branch_id", "main");
        includeHistory = fieldBool(L, 1, "include_history", false);
    }
    const MimitaCreative::ProjectQuery query =
        MimitaCreative::CreativeKernel::instance().queryProject(
            projectId, branch, includeHistory);
    lua_newtable(L);
    lua_pushboolean(L, query.found ? 1 : 0);
    lua_setfield(L, -2, "found");
    lua_pushstring(L, query.error.c_str());
    lua_setfield(L, -2, "error");
    lua_pushlstring(L, query.project_id.data(), query.project_id.size());
    lua_setfield(L, -2, "project_id");
    lua_pushlstring(L, query.kind.data(), query.kind.size());
    lua_setfield(L, -2, "kind");
    lua_pushlstring(L, query.branch_id.data(), query.branch_id.size());
    lua_setfield(L, -2, "branch_id");
    lua_pushlstring(L, query.owner_principal.data(), query.owner_principal.size());
    lua_setfield(L, -2, "owner_principal");
    lua_pushinteger(L, query.schema_version);
    lua_setfield(L, -2, "schema_version");
    lua_pushinteger(L, static_cast<lua_Integer>(query.revision));
    lua_setfield(L, -2, "revision");
    lua_pushinteger(L, static_cast<lua_Integer>(query.server_seq));
    lua_setfield(L, -2, "server_seq");
    lua_pushlstring(L, query.content_hash.data(), query.content_hash.size());
    lua_setfield(L, -2, "content_hash");
    auto pushParsed = [&](const char* key, const std::string& text) {
        json parsed = json::parse(text.empty() ? "null" : text, nullptr, false);
        if (parsed.is_discarded()) parsed = nullptr;
        pushJson(L, parsed);
        lua_setfield(L, -2, key);
    };
    pushParsed("state", query.state_json);
    pushParsed("info", query.info_json);
    pushParsed("history", query.history_json);
    return 1;
}

int api_creative_undo(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.undo"))
        return 0;
    if (!lua_istable(L, 1))
        return 0;
    pushCreativeResult(L, MimitaCreative::CreativeKernel::instance().undo(
        creativeTableString(L, 1, "project_id"),
        creativeTableString(L, 1, "author", "local"),
        creativeTableString(L, 1, "branch_id", "main"),
        creativeTableString(L, 1, "target_operation_id"),
        creativeTableString(L, 1, "client_id", "lua"),
        creativeTableString(L, 1, "session_id", "lua"),
        static_cast<std::uint64_t>(capabilityTick())));
    return 1;
}

int api_creative_redo(lua_State* L)
{
    Script* script = t_script;
    if (!script || !requireCapability(*script, "creative.redo"))
        return 0;
    if (!lua_istable(L, 1))
        return 0;
    pushCreativeResult(L, MimitaCreative::CreativeKernel::instance().redo(
        creativeTableString(L, 1, "project_id"),
        creativeTableString(L, 1, "author", "local"),
        creativeTableString(L, 1, "branch_id", "main"),
        creativeTableString(L, 1, "target_operation_id"),
        creativeTableString(L, 1, "client_id", "lua"),
        creativeTableString(L, 1, "session_id", "lua"),
        static_cast<std::uint64_t>(capabilityTick())));
    return 1;
}

void installFunction(lua_State* L, const char* name, lua_CFunction fn)
{
    lua_pushcfunction(L, fn, name);
    lua_setfield(L, -2, name);
}

struct ApiFunctionDef
{
    const char* ns;
    const char* name;
    lua_CFunction fn;
};

const ApiFunctionDef kApiFunctions[] = {
    {"world", "get_time", api_world_get_time},
    {"world", "set_labels", api_world_set_labels},
    {"world", "find_actors", api_world_find_actors},
    {"world", "get_aim_point", api_world_get_aim_point},
    {"world", "raycast", api_world_raycast},
    {"world", "set_spawn", api_world_set_spawn},
    {"world", "return_to_spawn", api_world_return_to_spawn},
    {"objective", "get_state", api_objective_get_state},
    {"vehicle", "list", api_vehicle_list},
    {"vehicle", "observe", api_vehicle_observe},
    {"vehicle", "claim_controller", api_vehicle_claim_controller},
    {"vehicle", "release_controller", api_vehicle_release_controller},
    {"vehicle", "set_controls", api_vehicle_set_controls},
    {"vehicle", "set_input_gate", api_vehicle_set_input_gate},
    {"vehicle", "set_boost_policy", api_vehicle_set_boost_policy},
    {"vehicle", "reset", api_vehicle_reset},
    {"vehicle", "spawn", api_vehicle_spawn},
    {"vehicle", "despawn", api_vehicle_despawn},
    {"vehicle", "pads", api_vehicle_pads},
    {"vehicle", "bot_config", api_vehicle_bot_config},
    {"ball", "observe", api_ball_observe},
    {"ball", "reset", api_ball_reset},
    {"team", "set", api_team_set},
    {"team", "roster", api_team_roster},
    {"score", "get", api_score_get},
    {"score", "set", api_score_set},
    {"mode", "commit", api_mode_commit},
    {"mode", "read", api_mode_read},
    {"ai", "load_model", api_ai_load_model},
    {"ai", "create_session", api_ai_create_session},
    {"ai", "infer", api_ai_infer},
    {"ai", "poll", api_ai_poll},
    {"ai", "run_for_test", api_ai_run_for_test},
    {"ai", "destroy", api_ai_destroy},
    {"player", "input", api_player_input},
    {"player", "grant_weapon", api_player_grant_weapon},
    {"player", "equip_weapon", api_player_equip_weapon},
    {"player", "unequip_weapon", api_player_unequip_weapon},
    {"player", "weapon_state", api_player_weapon_state},
    {"profile", "get", api_profile_get},
    {"profile", "grant", api_profile_grant},
    {"profile", "save", api_profile_save},
    {"profile", "load", api_profile_load},
    {"profile", "has_item", api_profile_has_item},
    {"profile", "items", api_profile_items},
    {"item", "pickup", api_item_pickup},
    {"item", "drop", api_item_drop},
    {"reward", "on_kill", api_reward_on_kill},
    {"reward", "get_share", api_reward_get_share},
    {"shop", "offers", api_shop_offers},
    {"shop", "purchase", api_shop_purchase},
    {"combat", "on_hit", api_combat_on_hit},
    {"effect", "spawn", api_effect_spawn},
    {"camera", "shake", api_camera_shake},
    {"motion", "set_policy", api_motion_set_policy},
    {"motion", "clear_policy", api_motion_clear_policy},
    {"animation", "claim", api_animation_claim},
    {"animation", "set_pose", api_animation_set_pose},
    {"animation", "rig_info", api_animation_rig_info},
    {"npc", "request_goal", api_npc_request_goal},
    {"npc", "clear_goal", api_npc_clear_goal},
    {"npc", "set_move_input", api_npc_set_move_input},
    {"npc", "clear_move_input", api_npc_clear_move_input},
    {"npc", "set_behavior", api_npc_set_behavior},
    {"npc", "set_loadout", api_npc_set_loadout},
    {"interaction", "add", api_interaction_add},
    {"interaction", "on_activate", api_interaction_on_activate},
    {"trigger", "add", api_trigger_add},
    {"trigger", "on_touch", api_trigger_on_touch},
    {"trigger", "on_leave", api_trigger_on_leave},
    {"environment", "set", api_environment_set},
    {"entity", "spawn_part", api_entity_spawn_part},
    {"entity", "remove_part", api_entity_remove_part},
    {"entity", "spawn_item", api_entity_spawn_item},
    {"entity", "remove_item", api_entity_remove_item},
    {"part", "set_physics", api_part_set_physics},
    {"part", "get_state", api_part_get_state},
    {"part", "apply_force", api_part_apply_force},
    {"part", "impulse", api_part_impulse},
    {"part", "find_nearest", api_part_find_nearest},
    {"part", "grab", api_part_grab},
    {"part", "set_grab_distance", api_part_set_grab_distance},
    {"part", "release", api_part_release},
    {"part", "throw", api_part_throw},
    {"actor", "apply_damage", api_actor_apply_damage},
    {"actor", "get_state", api_actor_get_state},
    {"actor", "spawn", api_actor_spawn},
    {"actor", "remove", api_actor_remove},
    {"actor", "heal", api_actor_heal},
    {"actor", "grab", api_actor_grab},
    {"actor", "release", api_actor_release},
    {"actor", "throw", api_actor_throw},
    {"ui", "get_scale", api_ui_get_scale},
    {"ui", "get_typography", api_ui_get_typography},
    {"ui", "set_typography", api_ui_set_typography},
    {"update", "get_snapshot", api_update_get_snapshot},
    {"update", "set_preferences", api_update_set_preferences},
    {"update", "request", api_update_request},
    {"update", "ui_report", api_update_ui_report},
    {"ui", "set_scale", api_ui_set_scale},
    {"ui", "notify", api_ui_notify},
    {"ui", "damage_number", api_ui_damage_number},
    {"ui", "announce", api_ui_announce},
    {"sound", "play", api_sound_play},
    {"sound", "broadcast", api_sound_broadcast},
    {"log", "info", api_log_info},
    {"log", "warn", api_log_warn},
    {"log", "error", api_log_error},
    {"game", "mode", api_game_mode},
    {"game", "request_map", api_game_request_map},
    {"game", "round", api_game_round},
    {"game", "on_round_phase", api_game_on_round_phase},
    {"functions", "list", api_functions_list},
    {"functions", "describe", api_functions_describe},
    {"functions", "call", api_functions_call},
    {"object", "on_click", api_object_on_click},
    {"object", "on_hover", api_object_on_hover},
    {"gui", "begin", api_gui_begin},
    {"gui", "window", api_gui_window},
    {"gui", "panel", api_gui_panel},
    {"gui", "label", api_gui_label},
    {"gui", "button", api_gui_button},
    {"gui", "checkbox", api_gui_checkbox},
    {"gui", "slider", api_gui_slider},
    {"gui", "text_input", api_gui_text_input},
    {"gui", "draw_rect", api_gui_draw_rect},
    {"gui", "image", api_gui_image},
    {"gui", "draw_text", api_gui_draw_text},
    {"gui", "scroll_begin", api_gui_scroll_begin},
    {"gui", "scroll_end", api_gui_scroll_end},
    {"gui", "clip_begin", api_gui_clip_begin},
    {"gui", "clip_end", api_gui_clip_end},
    {"gui", "drop_target", api_gui_drop_target},
    {"gui", "set_focus", api_gui_set_focus},
    {"gui", "screen_size", api_gui_screen_size},
    {"gui", "on_drop", api_gui_on_drop},
    {"app", "register", api_app_register},
    {"app", "navigate", api_app_navigate},
    {"app", "current", api_app_current},
    {"app", "list", api_app_list},
    {"app", "time", api_app_time},
    {"app", "now_ms", api_app_now_ms},
    {"state", "get", api_state_get},
    {"state", "set", api_state_set},
    {"state", "all", api_state_all},
    {"state", "clear", api_state_clear},
    {"state", "schema", api_state_schema},
    {"input", "cursor", api_input_cursor},
    {"input", "key_down", api_input_key_down},
    {"input", "key_pressed", api_input_key_pressed},
    {"input", "mouse_down", api_input_mouse_down},
    {"window", "info", api_window_info},
    {"window", "set_cursor_mode", api_window_set_cursor_mode},
    {"clipboard", "get", api_clipboard_get},
    {"clipboard", "set", api_clipboard_set},
    {"notification", "show", api_notification_show},
    {"project", "file_list", api_project_file_list},
    {"project", "file_read", api_project_file_read},
    {"project", "file_write", api_project_file_write},
    {"file_dialog", "open", api_file_dialog_open},
    {"file_dialog", "save", api_file_dialog_save},
    {"job", "start", api_job_start},
    {"job", "poll", api_job_poll},
    {"job", "cancel", api_job_cancel},
    {"job", "on_complete", api_job_on_complete},
    {"video", "project_state", api_video_project_state},
    {"video", "queue_open", api_video_queue_open},
    {"video", "preview", api_video_preview},
    {"video", "media", api_video_media},
    {"video", "editor", api_video_editor},
    {"video", "export", api_video_export},
    {"render", "postfx", api_render_postfx},
    {"creative", "create_project", api_creative_create_project},
    {"creative", "open_project", api_creative_open_project},
    {"creative", "submit", api_creative_submit},
    {"creative", "query", api_creative_query},
    {"creative", "undo", api_creative_undo},
    {"creative", "redo", api_creative_redo},
    {"editor", "request", api_editor_request},
    {"", "on_tick", api_on_tick},
    {"", "on_interact", api_on_interact},
    {"", "on_attack", api_on_attack},
};

std::vector<std::string> luauApiBindingNames()
{
    std::vector<std::string> names;
    for (const ApiFunctionDef& def : kApiFunctions)
    {
        if (def.ns && def.ns[0] != '\0')
            names.push_back(std::string(def.ns) + "." + def.name);
        else
            names.push_back(def.name);
    }
    names.push_back("wait");
    return names;
}

void installApi(lua_State* L)
{
    lua_newtable(L);
    const char* currentNs = nullptr;
    for (const ApiFunctionDef& def : kApiFunctions)
    {
        const bool hasNs = def.ns && def.ns[0] != '\0';
        if (hasNs && (!currentNs ||
                      std::strcmp(currentNs, def.ns) != 0))
        {
            if (currentNs && currentNs[0] != '\0')
                lua_setfield(L, -2, currentNs);
            lua_newtable(L);
            currentNs = def.ns;
        }
        else if (!hasNs && currentNs && currentNs[0] != '\0')
        {
            lua_setfield(L, -2, currentNs);
            currentNs = "";
        }
        installFunction(L, def.name, def.fn);
    }
    if (currentNs && currentNs[0] != '\0')
        lua_setfield(L, -2, currentNs);

    lua_setglobal(L, "mimita");

    lua_pushcfunction(L, api_wait, "wait");
    lua_setglobal(L, "wait");
}

void stripUnsafeLibraries(lua_State* L)
{
    const char* names[] = {"io", "os", "package", "debug", "require",
                           "dofile", "loadfile", "load", "loadstring",
                           "getfenv", "setfenv"};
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
    script.memoryDeniedBytes = 0;
    script.memoryExceeded = false;
    script.budgetExceeded = false;
    script.execStartedMs = 0;
    script.safepoints = 0;
    script.safepointMax = kScriptSafepointCap;

    lua_State* state = lua_newstate(boundedAllocator, &script);
    if (!state)
    {
        error = "script memory cap prevented VM creation";
        return false;
    }
    script.state = state;
    script.generation = ++gNextScriptGeneration;
    lua_callbacks(state)->userdata = &script;
    lua_callbacks(state)->interrupt = interruptThunk;
    luaL_openlibs(state);
    stripUnsafeLibraries(state);
    installApi(state);
    lua_newtable(state);
    script.stateTableRef = lua_ref(state, -1);
    lua_pop(state, 1);
    LuauAppUi::ensureScript(script.id);
    luaL_sandbox(state);

    const std::string chunkName = "@" + script.path;
    const LuauCompileOutcome compiled =
        compileLuauSource(script.source, chunkName, script.path);
    if (!compiled.ok)
    {
        error = compiled.error;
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

    const int loadStatus = luau_load(thread, chunkName.c_str(),
                                     compiled.bytecode.data(),
                                     compiled.bytecode.size(), 0);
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
    script.objectClickFns.clear();
    script.objectHoverFns.clear();
    script.triggerTouchFns.clear();
    script.triggerLeaveFns.clear();
    script.roundPhaseFns.clear();
    script.jobCompleteFns.clear();
    script.dropFns.clear();
    script.stateTableRef = LUA_NOREF;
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
    if (script.context == "server")
    {
        const auto policy = LuauMotionPolicy::active();
        if (policy && policy->active && policy->sourceHash == script.hash)
            LuauMotionPolicy::clear("script_failed",
                                    t_runtime ? t_runtime->clock : 0);
    }
    json fields = scriptFields(script);
    fields["phase"] = phase;
    fields["error"] = error;
    fields["quarantined"] = true;
    const std::string line = extractLine(error);
    if (!line.empty())
        fields["line"] = line;
    const std::string column = extractColumn(error);
    if (!column.empty())
        fields["column"] = column;
    const bool budget = script.budgetExceeded;
    const bool memory = script.memoryExceeded;
    const std::uint64_t now = steadyNowMs();
    const std::uint64_t elapsedMs =
        script.execStartedMs > 0 && now >= script.execStartedMs
            ? now - script.execStartedMs : 0;
    const std::string quarantineReason = budget
        ? "execution_budget" : (memory ? "memory_cap" : std::string(phase));
    fields["reason"] = quarantineReason;
    if (budget)
    {
        script.budgetExceeded = false;
        json eventFields = fields;
        eventFields["tick"] = t_runtime ? t_runtime->clock : 0;
        eventFields["elapsed_ms"] = static_cast<double>(elapsedMs);
        eventFields["safepoint_cap"] = kScriptSafepointCap;
        emitEvent("luau.tick.budget_exceeded", "execution_budget", error,
                  eventFields);
    }
    if (memory)
    {
        script.memoryExceeded = false;
        json eventFields = fields;
        eventFields["tick"] = t_runtime ? t_runtime->clock : 0;
        eventFields["elapsed_ms"] = static_cast<double>(elapsedMs);
        eventFields["bytes"] = script.memoryUsed;
        eventFields["cap_bytes"] = script.memoryMax;
        eventFields["requested_bytes"] = script.memoryDeniedBytes;
        emitEvent("luau.memory.cap_exceeded", "memory_cap", error,
                  eventFields);
    }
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
    if (runtime.role == "server")
        LuauMotionPolicy::clear(
            reason ? reason : "runtime_closed",
            runtime.clock);
    unregisterAllScriptDisasters(runtime, "runtime_closed");
    for (auto& script : runtime.scripts)
    {
        if (script)
        {
            cancelJobsForScript(runtime, script->id, script->generation,
                                "runtime_unloaded", true);
            emitScript(*script, "luau.script.stopped", reason);
            LuauAppUi::forgetScript(script->id);
            closeScript(*script);
        }
    }
    runtime.jobs.clear();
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
    script.budgetExceeded = false;
    script.memoryExceeded = false;
    script.memoryDeniedBytes = 0;
    script.execStartedMs = steadyNowMs();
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
    script.budgetExceeded = false;
    script.memoryExceeded = false;
    script.memoryDeniedBytes = 0;
    script.execStartedMs = steadyNowMs();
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
    script.budgetExceeded = false;
    script.memoryExceeded = false;
    script.memoryDeniedBytes = 0;
    script.execStartedMs = steadyNowMs();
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
            const std::string column = extractColumn(message);
            if (!column.empty())
                fields["column"] = column;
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

        const LuauCompileOutcome compiled =
            compileLuauSource(file.text, relativePath, relativePath);
        if (!compiled.ok)
        {
            reject("external_compile_error", compiled.error);
            continue;
        }

        MimitaWorldProject::WorldProjectScriptDocument next;
        if (isNew)
        {
            next.scriptId = scriptIdFromFileName(file.name);
            next.path = relativePath;
            next.context = header.hasContext ? header.context : "server";
            next.kind = next.context == "editor" ? "editor_automation" : "world";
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
    for (const auto& doc : docs)
    {
        if (!contextMatchesRole(role, doc.context))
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

bool scriptManifestMatches(const Script& script,
                           const MimitaWorldProject::WorldProjectScriptDocument& doc)
{
    return script.hash == doc.sourceSha256 && script.path == doc.path &&
           script.kind == doc.kind && script.context == doc.context &&
           script.capabilities == doc.capabilities;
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
    // callbacks and state; a failed candidate never replaces last-good.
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
    int rejectedCount = 0;
    for (const auto& doc : docs)
    {
        if (!contextMatchesRole(runtime.role, doc.context))
            continue;
        const auto existing = reusable.find(doc.scriptId);
        if (existing != reusable.end() && existing->second &&
            scriptManifestMatches(*existing->second, doc))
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
        const ScriptFileHeader header = parseScriptFileHeader(doc.source);
        script->stateSchema = header.hasStateSchema ? header.stateSchema : 0;
        if (!compileScript(*script, error))
        {
            const std::string activeHash =
                existing != reusable.end() && existing->second
                    ? existing->second->hash : std::string();
            json fields{{"world_id", runtime.projectId},
                        {"script_id", doc.scriptId},
                        {"path", doc.path},
                        {"source_hash", doc.sourceSha256},
                        {"context", doc.context},
                        {"phase", "compile"},
                        {"reason", "compile_error"},
                        {"error", error},
                        {"active_hash", activeHash}};
            const std::string line = extractLine(error);
            if (!line.empty())
                fields["line"] = line;
            const std::string column = extractColumn(error);
            if (!column.empty())
                fields["column"] = column;
            emitEvent("luau.script.failed", "compile_error", error, fields);
            emitEvent("code_editor.live_reload.rejected", "compile_error",
                      error, fields);
            ++rejectedCount;
            // Per-script rejection: keep the previous valid VM for this id
            // and continue compiling the peers in the same batch.
            if (existing != reusable.end() && existing->second &&
                !existing->second->failed)
            {
                pending.push_back(PendingScript{existing->second, nullptr});
                reusable.erase(existing);
            }
            continue;
        }
        Script* old = existing != reusable.end() ? existing->second : nullptr;
        if (old)
        {
            std::string stateJson;
            if (captureScriptState(*old, stateJson))
            {
                script->restoredStateJson = stateJson;
                script->restoredStateSchema = old->stateSchema;
                script->restoredStateBytes = stateJson.size();
            }
            cancelJobsForScript(runtime, old->id, old->generation,
                                "script_reloaded");
            if (!script->restoredStateJson.empty())
            {
                if (script->restoredStateSchema == script->stateSchema)
                {
                    restoreScriptState(*script, script->restoredStateJson);
                    script->statePreserved = true;
                }
                else
                {
                    script->pendingMigration = true;
                    script->pendingMigrationJson = script->restoredStateJson;
                    script->pendingMigrationSchema = script->restoredStateSchema;
                }
            }
            reusable.erase(existing);
        }
        pending.push_back(PendingScript{nullptr, std::move(script)});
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
    std::unordered_set<std::string> freshIds;
    for (const auto& item : pending)
        if (item.fresh)
            freshIds.insert(item.fresh->id);
    for (auto& script : runtime.scripts)
        if (script && kept.count(script.get()) == 0)
        {
            if (freshIds.count(script->id) == 0)
            {
                cancelJobsForScript(runtime, script->id, script->generation,
                                    "script_removed");
                LuauAppUi::forgetScript(script->id);
            }
            emitScript(*script, "luau.script.stopped", "reload");
            if (runtime.role == "server")
                closeLuauAnimationScript(script->id);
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
        if (kept.count(script.get()) != 0)
            continue;  // unchanged or last-good script kept its VM and state
        const auto old = oldHashes.find(script->id);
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
            if (script->statePreserved)
            {
                json stateFields = scriptFields(*script);
                stateFields["from_hash"] = old->second;
                stateFields["to_hash"] = script->hash;
                stateFields["state_schema"] = script->stateSchema;
                stateFields["state_bytes"] = script->restoredStateBytes;
                stateFields["tick"] = runtime.clock;
                emitEvent("luau.script.state.preserved", "hot_reload", {},
                          stateFields);
            }
        }
        script->statePreserved = false;
    }

    if (runtime.changeDetectedMs != 0)
    {
        json applied{{"world_id", runtime.projectId},
                     {"script_count", runtime.scripts.size()},
                     {"rejected_count", rejectedCount},
                     {"tick", runtime.clock},
                     {"reload_latency_ms", reloadMs}};
        emitEvent("code_editor.live_reload.applied", "live_reload", {},
                  applied);
        if (rejectedCount > 0)
            emitEvent("code_editor.live_reload.rejected", "partial_batch",
                      {}, applied);
        emitEvent("code_editor.external_change.applied", "external", {},
                  json{{"world_id", runtime.projectId},
                       {"script_count", runtime.scripts.size()},
                       {"apply_latency_ms", reloadMs}},
                  StructuredLevel::Verbose);
        runtime.changeDetectedMs = 0;
    }
    return true;
}

// R-MAP-EDITOR-SCRIPT-01: map-object Script attachments share project script
// identity and execute in the same world script runtime as project scripts.
void appendAttachmentScripts(
    const std::string& projectId,
    std::vector<MimitaWorldProject::WorldProjectScriptDocument>& docs)
{
    if (projectId.empty()) return;
    static std::unordered_map<std::string, std::string> loadedHashes;
    for (const MapAttachment& attachment :
         MapConfigRegistry::instance().attachments()) {
        if (attachment.type != "Script" || attachment.value.empty()) continue;
        const std::string scriptId = "attach_" + attachment.id;
        const bool exists = std::any_of(docs.begin(), docs.end(),
            [&](const MimitaWorldProject::WorldProjectScriptDocument& d) {
                return d.scriptId == scriptId;
            });
        if (exists) continue;
        const ScriptFileHeader header = parseScriptFileHeader(attachment.value);
        MimitaWorldProject::WorldProjectScriptDocument doc;
        doc.scriptId = scriptId;
        doc.path = "scripts/" + scriptId + ".luau";
        doc.context = header.hasContext ? header.context : "server";
        doc.kind = doc.context == "editor" ? "editor_automation" : "world";
        doc.apiVersion = "1";
        doc.capabilities = header.capabilities;
        doc.source = attachment.value;
        doc.byteLength = doc.source.size();
        doc.sourceSha256 = MimitaWorldProject::sha256Hex(doc.source);
        const std::string key = projectId + "|" + attachment.id;
        if (loadedHashes[key] != doc.sourceSha256) {
            loadedHashes[key] = doc.sourceSha256;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "map-editor.script.attachment.loaded", attachment.id,
                "map object Script attachment loaded into world runtime", 0,
                json{{"world_id", projectId}, {"attachment_id", attachment.id},
                     {"parent_kind", attachment.parentKind},
                     {"parent_id", attachment.parentId},
                     {"script_id", scriptId},
                     {"source_sha256", doc.sourceSha256},
                     {"context", doc.context}});
        }
        docs.push_back(std::move(doc));
    }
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

    if (runtime.projectOverride.empty())
    {
        if (const char* envProject = std::getenv("MIMITA_LUAU_PROJECT");
            envProject && *envProject)
            runtime.projectOverride = envProject;
    }
    std::string projectId = runtime.projectOverride.empty()
        ? currentWorldProjectId() : runtime.projectOverride;
    // Generic map-world binding: a server with no explicit project uses the
    // WorldProjectStore project whose ID equals the loaded map ID when it
    // exists. The project's working scripts are the editable world policy;
    // no mode-specific C++ branch selects or invents a script here.
    if (projectId.empty() && runtime.role == "server")
    {
        const std::string mapProjectId = MapConfigRegistry::instance().mapId();
        if (WorldProjectStore::validProjectId(mapProjectId))
        {
            std::error_code ec;
            const fs::path manifest =
                fs::path(WorldProjectStore::instance().root()) / mapProjectId /
                "project.json";
            if (fs::is_regular_file(manifest, ec))
                projectId = mapProjectId;
        }
    }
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
    appendAttachmentScripts(projectId, docs);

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
            if (!owned || owned->failed || owned->context != "server")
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
    drainJobs(runtime);
    for (auto& owned : runtime.scripts)
    {
        Script& script = *owned;
        if (script.failed)
            continue;
        if (!contextMatchesRole(runtime.role, script.context))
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
        if (script.pendingMigration)
            finishPendingMigration(script);
        if (script.failed)
            continue;
        flushCapabilityEmits(script);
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
        if (!owned || owned->failed || owned->context != "server")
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
            if (!owned || owned->failed || owned->context != "server" ||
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
                if (!owned || owned->failed || owned->context != "server")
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
                    if (!owned || owned->failed || owned->context != "server")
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
                if (!owned || owned->failed || owned->context != "server")
                    continue;
                callList(runtime, *owned, owned->attackFns,
                         static_cast<int>(entry.first));
            }
        }
    }
}

bool ensureVehicleModeProjectAuto(std::uint32_t tick);
bool ensureTdmModeProjectAuto(std::uint32_t tick);

// R-CREATIVE-EFFECT-ZONE-01: authored CosmeticEffect map attachments trigger a
// bounded client presentation effect when the local actor enters the radius.
// State is per client attachment and re-arms only after leaving the radius.
void tickAuthoredCosmeticEffects()
{
    Player* player = mimita::game::playerPtr();
    if (!player) return;
    struct ZoneRuntime {
        bool inside = false;
        bool exhausted = false;
        int triggers = 0;
        std::uint64_t lastTriggerMs = 0;
        float lastLandingCooldown = 0.0f;
    };
    static std::unordered_map<std::string, ZoneRuntime> runtime;
    const std::uint64_t nowMs = steadyNowMs();
    for (const MapAttachment& attachment :
         MapConfigRegistry::instance().attachments()) {
        if (attachment.type != "CosmeticEffect" || attachment.value.empty())
            continue;
        nlohmann::json spec = nlohmann::json::parse(
            attachment.value, nullptr, false);
        if (spec.is_discarded() || !spec.is_object()) continue;
        if (!spec.value("enabled", true)) continue;
        const glm::vec3 center(
            static_cast<float>(spec.value("x", 0.0)),
            static_cast<float>(spec.value("y", 0.0)),
            static_cast<float>(spec.value("z", 0.0)));
        const float radius = std::clamp(
            static_cast<float>(spec.value("radius", 3.0)), 0.1f, 100.0f);
        const float distance = glm::length(glm::vec3(player->pos.x,
            player->pos.y, player->pos.z) - center);
        const bool inside = distance <= radius;
        std::string triggerMode = spec.value("trigger", std::string("zone"));
        std::transform(triggerMode.begin(), triggerMode.end(),
                       triggerMode.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        const bool physicsContact = triggerMode == "physics_contact" ||
            triggerMode == "physics" || triggerMode == "landing";
        const float minImpactSpeed = std::max(
            0.0f, static_cast<float>(spec.value("min_impact_speed", 0.5)));
        ZoneRuntime& state = runtime[attachment.id];
        // updateAudio consumes ground.didLand before Luau clientTick runs, so
        // a landing edge is also detected from the persistent landing cooldown
        // reset (0.3 s) while grounded. Updated before the radius cull so a
        // landing outside the zone cannot look like a fresh edge on entry.
        const float landingCooldown = player->ground.landingCooldown;
        const bool landingEdge = player->ground.didLand ||
            (player->ground.onGround &&
             landingCooldown > state.lastLandingCooldown + 0.01f);
        state.lastLandingCooldown = landingCooldown;
        if (!inside) {
            state.inside = false;
            continue;
        }
        const std::uint64_t cooldownMs = static_cast<std::uint64_t>(
            std::max(0, spec.value("cooldown_ms", 500)));
        const int maxTriggers = std::max(0, spec.value("max_triggers", 0));
        const bool entered = !state.inside;
        state.inside = true;
        if (state.exhausted) continue;
        if (physicsContact) {
            // Physics-contact zones require an actual landing contact from the
            // fixed-tick movement solver; standing/entering the radius alone
            // does not fire.
            if (!landingEdge || !player->ground.onGround ||
                player->ground.landingImpactSpeed < minImpactSpeed)
                continue;
            if (state.lastTriggerMs != 0 &&
                nowMs - state.lastTriggerMs < cooldownMs)
                continue;
        } else if (!entered && nowMs - state.lastTriggerMs < cooldownMs) {
            continue;
        }
        if (maxTriggers > 0 && state.triggers >= maxTriggers) {
            state.exhausted = true;
            continue;
        }
        EffectPart effect;
        effect.position = center;
        auto readColor = [&](const char* key, glm::vec3& out) {
            if (!spec.contains(key) || !spec[key].is_array() ||
                spec[key].size() < 3) return;
            for (int i = 0; i < 3; ++i)
                if (spec[key][i].is_number())
                    out[i] = spec[key][i].get<float>();
        };
        effect.color = glm::vec3(0.45f, 0.85f, 1.0f);
        readColor("color", effect.color);
        effect.endColor = effect.color;
        readColor("end_color", effect.endColor);
        effect.halfSize = glm::vec3(0.28f);
        if (spec.contains("half_size") && spec["half_size"].is_array() &&
            spec["half_size"].size() >= 3) {
            for (int i = 0; i < 3; ++i)
                if (spec["half_size"][i].is_number())
                    effect.halfSize[i] = spec["half_size"][i].get<float>();
        }
        effect.lifetime = std::clamp(
            static_cast<float>(spec.value("lifetime", 1.5)), 0.05f, 120.0f);
        effect.maxLifetime = effect.lifetime;
        effect.scale = static_cast<float>(spec.value("scale", 1.0));
        effect.endScale = static_cast<float>(
            spec.value("end_scale", effect.scale));
        effect.alpha = static_cast<float>(spec.value("alpha", 1.0));
        effect.endAlpha = static_cast<float>(
            spec.value("end_alpha", effect.alpha));
        effect.useEndAlpha = spec.value("use_end_alpha", false);
        effect.box = spec.value("box", false);
        effect.gravity = static_cast<float>(spec.value("gravity", 0.0));
        effect.label = spec.value("label", attachment.id).substr(0, 64);
        effect.replayType = "effect_zone";
        effect.sourceActorId = attachment.id.substr(0, 64);
        const std::string preset = spec.value("preset", std::string()).substr(0, 64);
        int spawnedParts = 0;
        if (!preset.empty()) {
            if (!MimitaEffects::isCosmeticEffectPreset(preset)) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Errors,
                    "creative.effect.preset.rejected", attachment.id,
                    "authored cosmetic effect zone preset rejected", 0,
                    nlohmann::json{{"attachment_id", attachment.id},
                                   {"preset", preset},
                                   {"reason", "unknown_preset"}},
                    __FILE__, __LINE__, __FUNCTION__);
                state.exhausted = true;
                state.lastTriggerMs = nowMs;
                continue;
            }
            spawnedParts = MimitaEffects::spawnCosmeticEffectPreset(
                EffectPartSystem::instance(), preset, effect);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "creative.effect.preset.spawned", attachment.id,
                "authored cosmetic effect zone spawned reusable preset", 0,
                nlohmann::json{{"preset", preset},
                               {"source", "map_attachment"},
                               {"attachment_id", attachment.id},
                               {"label", effect.label},
                               {"x", center.x}, {"y", center.y}, {"z", center.z},
                               {"spawned", spawnedParts},
                               {"lifetime", effect.maxLifetime}});
        } else {
            spawnedParts = EffectPartSystem::instance().spawn(effect) ? 1 : 0;
        }
        ++state.triggers;
        state.lastTriggerMs = nowMs;
        if (maxTriggers > 0 && state.triggers >= maxTriggers)
            state.exhausted = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "creative.effect.zone.triggered", attachment.id,
            "authored cosmetic effect zone triggered by actor contact", 0,
            nlohmann::json{{"attachment_id", attachment.id},
                           {"label", effect.label},
                           {"preset", preset},
                           {"spawned_parts", spawnedParts},
                           {"x", center.x}, {"y", center.y}, {"z", center.z},
                           {"radius", radius}, {"distance", distance},
                           {"lifetime", effect.maxLifetime},
                           {"cooldown_ms", cooldownMs},
                           {"max_triggers", maxTriggers},
                           {"trigger_count", state.triggers},
                           {"trigger", physicsContact ? "physics_contact" : "zone"},
                           {"physics_contact", physicsContact},
                           {"landing_impact_speed", player->ground.landingImpactSpeed},
                           {"airborne_seconds", player->ground.landingAirborneDuration},
                           {"on_ground", player->ground.onGround},
                           {"source", "map_attachment"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

} // namespace

namespace LuauScriptHost {

std::vector<std::string> declaredSourceCapabilities(const std::string& source)
{
    return parseScriptFileHeader(source).capabilities;
}

std::string declaredSourceContext(const std::string& source)
{
    return parseScriptFileHeader(source).context;
}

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
    LuauMotionPolicy::bindServerThread();
    VehicleScriptCapabilities::setNextEntityId(context.nextEntityId);
    VehicleScriptCapabilities::setServerVehicleState(context.vehicleState);
    VehicleScriptCapabilities::setServerPlayers(context.players);
    ensureVehicleModeProjectAuto(context.tick);
    ensureTdmModeProjectAuto(context.tick);
    static const bool sModelSinkInstalled = []() {
        ModelService::instance().setEventSink(
            [](const char* event, const char* reason, uint32_t tick,
               const json& fields) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    event, "ai", reason, tick, fields, __FILE__, __LINE__, __func__);
            });
        return true;
    }();
    (void)sModelSinkInstalled;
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

void deliverDrops(ScriptRuntime& runtime,
                  const std::vector<LuauAppUi::DropEvent>& drops)
{
    if (drops.empty())
        return;
    for (auto& owned : runtime.scripts)
    {
        if (!owned || owned->failed || owned->dropFns.empty())
            continue;
        if (!contextMatchesRole(runtime.role, owned->context))
            continue;
        for (const LuauAppUi::DropEvent& drop : drops)
        {
            if (owned->failed)
                break;
            std::vector<int> callbacks = owned->dropFns;
            int delivered = 0;
            for (const int ref : callbacks)
            {
                if (owned->failed)
                    break;
                callRefWithTable(runtime, *owned, ref, [&](lua_State* L) {
                    lua_createtable(L, static_cast<int>(drop.paths.size()), 0);
                    int index = 1;
                    for (const std::string& path : drop.paths)
                    {
                        lua_pushlstring(L, path.data(), path.size());
                        lua_rawseti(L, -2, index++);
                    }
                    lua_setfield(L, -2, "paths");
                    lua_pushinteger(L, static_cast<lua_Integer>(drop.paths.size()));
                    lua_setfield(L, -2, "count");
                    lua_pushlstring(L, drop.target.data(), drop.target.size());
                    lua_setfield(L, -2, "target");
                });
                ++delivered;
            }
            if (delivered > 0)
            {
                json fields = scriptFields(*owned);
                fields["target"] = drop.target;
                fields["path_count"] = drop.paths.size();
                fields["tick"] = runtime.clock;
                fields["delivered"] = delivered;
                emitEvent("gui.drop.accepted", "delivered", {}, fields);
            }
        }
    }
}

void clientTick(float dt)
{
    LuauMotionPolicy::bindClientThread();
    tickAuthoredCosmeticEffects();
    if (gClientRuntime.projectId.empty() && gClientRuntime.scripts.empty() &&
        gEditorRuntime.projectId.empty() && gEditorRuntime.scripts.empty() &&
        currentWorldProjectId().empty() &&
        gClientRuntime.projectOverride.empty() &&
        gEditorRuntime.projectOverride.empty() &&
        !gClientRuntime.remoteActive)
        return;
    t_runtime = &gClientRuntime;
    gClientRuntime.role = "client";
    gClientRuntime.pollIntervalMs = 100;
    gClientRuntime.clientSeconds += static_cast<double>(std::max(0.0f, dt));
    gClientRuntime.clock = static_cast<std::uint64_t>(
        gClientRuntime.clientSeconds * kSecondsToTicks);
    gClientRuntime.tick = nullptr;
    pollRuntime(gClientRuntime);
    if (!gClientRuntime.scripts.empty())
        runRuntime(gClientRuntime);

    t_runtime = &gEditorRuntime;
    gEditorRuntime.role = "editor";
    gEditorRuntime.pollIntervalMs = 100;
    gEditorRuntime.clientSeconds += static_cast<double>(std::max(0.0f, dt));
    gEditorRuntime.clock = static_cast<std::uint64_t>(
        gEditorRuntime.clientSeconds * kSecondsToTicks);
    gEditorRuntime.tick = nullptr;
    pollRuntime(gEditorRuntime);
    if (!gEditorRuntime.scripts.empty())
        runRuntime(gEditorRuntime);
    const std::vector<LuauAppUi::DropEvent> drops = LuauAppUi::takeDrops();
    if (!drops.empty())
    {
        deliverDrops(gClientRuntime, drops);
        deliverDrops(gEditorRuntime, drops);
    }
    t_runtime = nullptr;
}

void editorTick(float dt)
{
    applyPendingVideoEditorOpen();
    if (!gVideoEditorActive)
        return;
    t_runtime = &gEditorRuntime;
    gEditorRuntime.role = "editor";
    gEditorRuntime.pollIntervalMs = 100;
    gEditorRuntime.clientSeconds += static_cast<double>(std::max(0.0f, dt));
    gEditorRuntime.clock = static_cast<std::uint64_t>(
        gEditorRuntime.clientSeconds * kSecondsToTicks);
    gEditorRuntime.tick = nullptr;
    pollRuntime(gEditorRuntime);
    if (!gEditorRuntime.scripts.empty())
        runRuntime(gEditorRuntime);
    const std::vector<LuauAppUi::DropEvent> drops = LuauAppUi::takeDrops();
    if (!drops.empty())
        deliverDrops(gEditorRuntime, drops);
    t_runtime = nullptr;
}

bool videoEditorActive() { return gVideoEditorActive || videoEditorOpenPending(); }

std::string videoEditorProjectId() { return gVideoEditorProjectId; }

bool takeVideoEditorCloseRequested()
{
    const bool requested = gVideoEditorCloseRequested;
    gVideoEditorCloseRequested = false;
    return requested;
}

void stopVideoEditorProject(const char* reason)
{
    if (gVideoEditorAudioLoaded)
    {
        (void)MimitaCreative::audioTransportStop();
        gVideoEditorAudioLoaded = false;
    }
    MimitaCreative::stopReplayPreviewProvider();
    gVideoPreviewFrame = VideoPreviewFrameClientState{};
    if (gEditorRuntime.hasLoaded || !gEditorRuntime.scripts.empty())
    {
        ScriptRuntime* previousRuntime = t_runtime;
        t_runtime = &gEditorRuntime;
        closeRuntime(gEditorRuntime, reason ? reason : "closed");
        t_runtime = previousRuntime;
    }
    gEditorRuntime.projectOverride.clear();
    gEditorRuntime.projectId.clear();
    gEditorRuntime.signature.clear();
    gEditorRuntime.forceReload = false;
    gEditorRuntime.changeDetectedMs = 0;
    gVideoEditorActive = false;
    gVideoEditorCloseRequested = false;
    gEditorRuntime.clientSeconds = 0.0;
    gEditorRuntime.clock = 0;
}

void reset(const char* reason)
{
    (void)reason;
    gServerRuntime.resetRequested = true;
    gClientRuntime.resetRequested = true;
    gEditorRuntime.resetRequested = true;
}

void shutdown()
{
    closeRuntime(gServerRuntime, "shutdown");
    closeRuntime(gClientRuntime, "shutdown");
    closeRuntime(gEditorRuntime, "shutdown");
    LuauAppUi::clearAll();
}

bool loaded()
{
    return !gServerRuntime.scripts.empty() || !gClientRuntime.scripts.empty() ||
           !gEditorRuntime.scripts.empty();
}

std::string status()
{
    std::string text = "luau project=";
    text += gServerRuntime.projectId.empty() ? "(none)" : gServerRuntime.projectId;
    text += " server_scripts=" + std::to_string(gServerRuntime.scripts.size());
    text += " client_scripts=" + std::to_string(gClientRuntime.scripts.size());
    text += " editor_scripts=" + std::to_string(gEditorRuntime.scripts.size());
    text += " jobs=" + std::to_string(gServerRuntime.jobs.size() +
        gClientRuntime.jobs.size() + gEditorRuntime.jobs.size());
    text += " loaded=";
    text += (gServerRuntime.hasLoaded || gClientRuntime.hasLoaded ||
             gEditorRuntime.hasLoaded) ? "true" : "false";
    return text;
}

bool invokeFromConsole(const std::string& capabilityName,
                       const std::string& argsText,
                       std::string& resultOut, std::string& errorOut)
{
    resultOut.clear();
    errorOut.clear();
    Script script;
    script.id = "console";
    script.path = "console.luau";
    script.kind = "world";
    script.context = "server";
    script.apiVersion = "2";
    script.hash = "console";
    script.capabilities = {capabilityName};
    script.source = "return mimita." + capabilityName + "(" + argsText + ")";

    ScriptRuntime consoleRuntime;
    consoleRuntime.role = "server";
    consoleRuntime.projectId = "console";
    consoleRuntime.clock = 0;
    consoleRuntime.tick = nullptr;
    ScriptRuntime* previousRuntime = t_runtime;
    Script* previousScript = t_script;
    t_runtime = &consoleRuntime;
    const bool compiled = compileScript(script, errorOut);
    if (!compiled)
    {
        t_runtime = previousRuntime;
        t_script = previousScript;
        return false;
    }
    t_script = &script;
    script.safepoints = 0;
    const int status = lua_resume(script.thread, nullptr, 0);
    t_script = previousScript;
    t_runtime = previousRuntime;
    if (status == LUA_YIELD)
    {
        errorOut = "capability yielded during console call";
        closeScript(script);
        return false;
    }
    if (status != LUA_OK)
    {
        errorOut = stackMessage(script.thread);
        closeScript(script);
        return false;
    }
    if (lua_gettop(script.thread) > 0)
    {
        if (lua_isstring(script.thread, -1))
            resultOut = lua_tostring(script.thread, -1);
        else if (lua_isboolean(script.thread, -1))
            resultOut = lua_toboolean(script.thread, -1) ? "true" : "false";
        else if (lua_isnumber(script.thread, -1))
            resultOut = std::to_string(lua_tonumber(script.thread, -1));
        else
            resultOut = "nil";
    }
    closeScript(script);
    return true;
}

void setProject(const std::string& projectId)
{
    for (ScriptRuntime* runtime : {&gServerRuntime, &gClientRuntime,
                                   &gEditorRuntime})
    {
        runtime->projectOverride = projectId;
        runtime->forceReload = true;
        runtime->nextPollMs = 0;
    }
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
        if (!owned || owned->failed || owned->context != "server")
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
        if (!owned || owned->failed || owned->context != "server")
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
                    if (!owned || owned->failed || owned->context != "server")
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

void notifyAuthoredGuiObjectEvent(const std::string& objectId,
                                  const std::string& event)
{
    if (objectId.empty() || event.empty()) return;
    const bool click = event == "click";
    const char* callbackName = click ? "object.on_click" : "object.on_hover";
    int callbacks = 0;
    ScriptRuntime* previousRuntime = t_runtime;
    Script* previousScript = t_script;
    for (ScriptRuntime* runtime : {&gClientRuntime, &gEditorRuntime}) {
        if (runtime->scripts.empty()) continue;
        t_runtime = runtime;
        for (auto& owned : runtime->scripts) {
            if (!owned || owned->failed) continue;
            if (owned->context != "client" && owned->context != "editor")
                continue;
            const auto& fns = click ? owned->objectClickFns
                                    : owned->objectHoverFns;
            const char* capability = click ? "object.on_click"
                                           : "object.on_hover";
            if (fns.empty()) continue;
            if (!requireCapability(*owned, capability)) continue;
            for (const int ref : fns) {
                if (owned->failed) break;
                if (callRefWithTable(*runtime, *owned, ref,
                        [&](lua_State* L) {
                            lua_pushlstring(L, objectId.data(),
                                            objectId.size());
                            lua_setfield(L, -2, "id");
                            lua_pushlstring(L, event.data(), event.size());
                            lua_setfield(L, -2, "event");
                        }))
                    ++callbacks;
            }
        }
    }
    t_runtime = previousRuntime;
    t_script = previousScript;
    emitEvent(click ? "luau.object.click" : "luau.object.hover",
              objectId.c_str(), {},
              json{{"object_id", objectId}, {"event", event},
                   {"callback_kind", callbackName},
                   {"callbacks", callbacks}});
}

void notifyAuthoredGuiButtonClicked(const std::string& objectId)
{
    notifyAuthoredGuiObjectEvent(objectId, "click");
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

const char* kCapabilityProbeScript = R"LUAU(
-- @bind world
-- C02 discoverable capability registry probe (runs once on load).
local ran = false
mimita.on_tick(function()
    if ran then return end
    ran = true
    local listed = mimita.functions.list("world")
    local info = mimita.functions.describe("world.get_time")
    local now = mimita.functions.call("world.get_time")
    local remote = mimita.functions.list("", {
        remote = true,
        principal = "lua-remote-low",
        permissions = { "functions.read", "world.get_time" }
    })
    local remoteDescribe = mimita.functions.describe("entity.spawn_part", {
        remote = true,
        principal = "lua-remote-low",
        permissions = { "functions.read", "entity.spawn_part" }
    })
    mimita.log.info("capability probe listed=" .. tostring(#listed) ..
        " remote=" .. tostring(#remote) ..
        " described=" .. tostring(info and info.name) ..
        " remote_describe=" .. tostring(remoteDescribe) ..
        " now=" .. tostring(now))
    mimita.functions.call("entity.spawn_part")
    mimita.entity.spawn_part({})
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
    docs.push_back(makeDoc("capability-probe", "scripts/capability-probe.luau",
                           "world", "server",
                           {"functions.call", "functions.describe",
                            "functions.list", "log.info", "world.get_time"},
                           kCapabilityProbeScript));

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
        " (scripts/gravity-gun.luau, npc-zap.luau, client-hud.luau, denied-probe.luau, capability-probe.luau)");
}

std::string findRepoScriptSource(const std::string& relativeText)
{
    const fs::path relative(relativeText);
    std::error_code ec;
    if (fs::exists(relative, ec))
        return relative.string();
    fs::path dir = fs::current_path(ec);
    for (int i = 0; i < 8 && !dir.empty(); ++i)
    {
        const fs::path candidate = dir / relative;
        if (fs::exists(candidate, ec))
            return candidate.string();
        const fs::path parent = dir.parent_path();
        if (parent == dir)
            break;
        dir = parent;
    }
    return relative.string();
}

std::string findVehicleAiScriptSource()
{
    return findRepoScriptSource("scripts/modes/whiskers_adapter.luau");
}

bool createVehicleAiProject()
{
    const bool vehicleMatchMode =
        MimitaNet::serverGamemodeState().matchMode == "vehicle_match";
    const std::string projectId = vehicleMatchMode ? "vehicle-match" : "vehicle-ai-whiskers";
    std::ifstream sourceInput(findVehicleAiScriptSource(), std::ios::binary);
    if (!sourceInput)
    {
        Terminal::instance().addLog(
            "[LUAU] missing scripts/modes/whiskers_adapter.luau");
        return false;
    }
    std::string source((std::istreambuf_iterator<char>(sourceInput)),
                       std::istreambuf_iterator<char>());
    if (source.empty())
    {
        Terminal::instance().addLog("[LUAU] empty whiskers adapter script");
        return false;
    }
    const ScriptFileHeader header = parseScriptFileHeader(source);
    if (!header.error.empty())
    {
        Terminal::instance().addLog("[LUAU] whiskers adapter header error: " +
                                    header.error);
        return false;
    }
    CreatorProjectResult created;
    const bool createOk = creatorProjectCreate(
        projectId, vehicleMatchMode ? "Vehicle Match" : "Vehicle AI Whiskers", created);
    if (!createOk)
    {
        MimitaWorldProject::WorldProjectManifest manifest;
        std::string error;
        if (!WorldProjectStore::instance().readManifest(projectId, manifest, &error))
        {
            Terminal::instance().addLog("[LUAU] vehicle AI project create failed: " + error);
            return false;
        }
    }
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    docs.push_back(makeDoc("whiskers-adapter", "scripts/whiskers_adapter.luau",
                           "world", "server", header.capabilities, source.c_str()));
    if (vehicleMatchMode)
    {
        std::ifstream matchInput(findRepoScriptSource(
            "scripts/modes/vehicle_match/init.luau"), std::ios::binary);
        if (!matchInput)
        {
            Terminal::instance().addLog(
                "[LUAU] missing scripts/modes/vehicle_match/init.luau");
            return false;
        }
        std::string matchSource((std::istreambuf_iterator<char>(matchInput)),
                                std::istreambuf_iterator<char>());
        if (matchSource.empty())
        {
            Terminal::instance().addLog("[LUAU] empty vehicle match script");
            return false;
        }
        const ScriptFileHeader matchHeader = parseScriptFileHeader(matchSource);
        if (!matchHeader.error.empty())
        {
            Terminal::instance().addLog("[LUAU] vehicle match header error: " +
                                        matchHeader.error);
            return false;
        }
        docs.push_back(makeDoc("vehicle-match", "scripts/vehicle_match.luau",
                               "world", "server", matchHeader.capabilities,
                               matchSource.c_str()));
    }
    std::string error;
    if (!WorldProjectStore::instance().writeWorkingScripts(projectId, docs, &error))
    {
        Terminal::instance().addLog("[LUAU] vehicle AI script save failed: " + error);
        return false;
    }
    LuauScriptHost::setProject(projectId);
    Terminal::instance().addLog(
        "[LUAU] vehicle AI project ready: " + projectId +
        (vehicleMatchMode ? " (scripts/whiskers_adapter.luau, vehicle_match.luau)"
                          : " (scripts/whiskers_adapter.luau)"));
    return true;
}

bool ensureVehicleModeProjectAuto(std::uint32_t tick)
{
    static bool sDone = false;
    static std::uint32_t sLastAttemptTick = 0;
    static bool sLoggedFailure = false;
    if (sDone)
        return true;
    // Wait until the authoritative server has completed its first publish
    // ticks so authored vehicles, ball and server vehicle state exist before
    // the adapter claims/spawns any bot.
    if (tick < 60u)
        return false;
    const std::string mode = MimitaNet::serverGamemodeState().matchMode;
    if (mode != "vehicle_freeplay" && mode != "vehicle_arena" &&
        mode != "vehicle_match")
        return false;
    const std::string expectedProject =
        mode == "vehicle_match" ? "vehicle-match" : "vehicle-ai-whiskers";
    // Preserve an explicit different project pinned by the user/editor.
    if (!gServerRuntime.projectOverride.empty() &&
        gServerRuntime.projectOverride != expectedProject)
        return false;
    if (sLastAttemptTick != 0 && tick < sLastAttemptTick + 300u &&
        tick >= sLastAttemptTick)
        return false;
    sLastAttemptTick = tick == 0 ? 1u : tick;
    const bool ok = createVehicleAiProject();
    if (ok)
    {
        sDone = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "vehicle.ai.project_auto_loaded", expectedProject,
            "vehicle mode automatically created and pinned the Luau vehicle AI project",
            0,
            {{"mode", mode}, {"project_id", expectedProject},
             {"script", mode == "vehicle_match"
                 ? "scripts/vehicle_match.luau"
                 : "scripts/whiskers_adapter.luau"},
             {"result", "ok"}},
            __FILE__, __LINE__, __func__);
        return true;
    }
    if (!sLoggedFailure)
    {
        sLoggedFailure = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "vehicle.ai.project_auto_failed", expectedProject,
            "vehicle mode could not automatically load the Luau vehicle AI project",
            0,
            {{"mode", mode}, {"project_id", expectedProject},
             {"script", "scripts/modes/whiskers_adapter.luau"},
             {"result", "failed"}},
            __FILE__, __LINE__, __func__);
    }
    return false;
}

bool createTdmLuauProject(std::string& sourceHash)
{
    constexpr const char* projectId = "tdm-luau";
    constexpr const char* scriptPath = "scripts/modes/tdm/init.luau";
    std::ifstream sourceInput(findRepoScriptSource(scriptPath), std::ios::binary);
    if (!sourceInput)
    {
        Terminal::instance().addLog("[LUAU] missing " + std::string(scriptPath));
        return false;
    }
    std::string source((std::istreambuf_iterator<char>(sourceInput)),
                       std::istreambuf_iterator<char>());
    if (source.empty())
    {
        Terminal::instance().addLog("[LUAU] empty TDM Luau script");
        return false;
    }
    const ScriptFileHeader header = parseScriptFileHeader(source);
    if (!header.error.empty())
    {
        Terminal::instance().addLog("[LUAU] TDM script header error: " + header.error);
        return false;
    }
    sourceHash = MimitaWorldProject::sha256Hex(source);
    CreatorProjectResult created;
    if (!creatorProjectCreate(projectId, "Team Deathmatch (Luau)", created))
    {
        MimitaWorldProject::WorldProjectManifest manifest;
        std::string error;
        if (!WorldProjectStore::instance().readManifest(projectId, manifest, &error))
        {
            Terminal::instance().addLog("[LUAU] TDM project create failed: " + error);
            return false;
        }
    }
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    docs.push_back(makeDoc("tdm-main", "scripts/tdm.luau", "world", "server",
                           header.capabilities, source.c_str()));
    std::string error;
    if (!WorldProjectStore::instance().writeWorkingScripts(projectId, docs, &error))
    {
        Terminal::instance().addLog("[LUAU] TDM script save failed: " + error);
        return false;
    }
    LuauScriptHost::setProject(projectId);
    Terminal::instance().addLog("[LUAU] TDM project ready: tdm-luau (" +
                                std::string(scriptPath) + ")");
    return true;
}

bool ensureTdmModeProjectAuto(std::uint32_t tick)
{
    static bool sDone = false;
    static std::uint32_t sLastAttemptTick = 0;
    static bool sLoggedFailure = false;
    if (sDone)
        return true;
    if (tick < 1u)
        return false;
    const std::string mode = MimitaNet::serverGamemodeState().matchMode;
    if (mode != "tdm")
        return false;
    const std::string expectedProject = "tdm-luau";
    // Preserve an explicit different project pinned by the user/editor.
    if (!gServerRuntime.projectOverride.empty() &&
        gServerRuntime.projectOverride != expectedProject)
        return false;
    if (sLastAttemptTick != 0 && tick < sLastAttemptTick + 300u &&
        tick >= sLastAttemptTick)
        return false;
    sLastAttemptTick = tick;
    std::string sourceHash;
    const bool ok = createTdmLuauProject(sourceHash);
    if (ok)
    {
        sDone = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "luau.tdm.project_loaded", expectedProject,
            "TDM mode automatically created and pinned the bundled Luau project",
            tick,
            {{"mode_id", mode}, {"project_id", expectedProject},
             {"script", "scripts/modes/tdm/init.luau"},
             {"script_hash", sourceHash}, {"result", "ok"}},
            __FILE__, __LINE__, __func__);
        return true;
    }
    if (!sLoggedFailure)
    {
        sLoggedFailure = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "luau.tdm.project_failed", expectedProject,
            "TDM mode could not load the bundled Luau project; native fallback remains active",
            tick,
            {{"mode_id", mode}, {"project_id", expectedProject},
             {"script", "scripts/modes/tdm/init.luau"},
             {"result", "failed"}},
            __FILE__, __LINE__, __func__);
    }
    return false;
}

const char* kLuaAppEditorScript = R"LUAU(
-- @context editor
-- @state_schema 1
-- @capabilities app.current, app.navigate, app.now_ms, app.register, app.time, clipboard.set, creative.create_project, creative.query, creative.submit, file_dialog.open, gui.begin, gui.button, gui.checkbox, gui.clip_begin, gui.clip_end, gui.draw_rect, gui.drop_target, gui.label, gui.on_drop, gui.panel, gui.scroll_begin, gui.scroll_end, gui.set_focus, gui.slider, gui.text_input, gui.window, job.on_complete, job.poll, job.start, log.info, notification.show, project.file_list, project.file_read, render.postfx, state.get, state.schema, state.set, video.project_state

local RUN_TAG = tostring(math.floor(mimita.app.now_ms()))
local PROJECT = "luau-app-demo-project"
local OBJECT = "panel-status"
local APP = "editor-panel"

local clicks = mimita.state.get("clicks", 0)
local note = mimita.state.get("note", "hello lua")
local highlight = mimita.state.get("highlight", false)
local tint = mimita.state.get("tint", 0.5)
local drops = mimita.state.get("drops", 0)
local lastDrop = mimita.state.get("last_drop", "none")
local jobState = mimita.state.get("job_state", "idle")
local opseq = mimita.state.get("opseq", 0)
local reloads = mimita.state.get("reloads", 0) + 1
mimita.state.set("reloads", reloads)
local lastAction = mimita.state.get("last_action", "none")
local fxOn = mimita.state.get("fx_on", false)
local cachedValue = 0
local cachedLabel = "Lua panel ready"
local needQuery = true
local tickCounter = 0

local function nextOpId(prefix)
  opseq = opseq + 1
  mimita.state.set("opseq", opseq)
  return prefix .. "-" .. RUN_TAG .. "-" .. tostring(opseq)
end

local function ensureProject()
  local q = mimita.creative.query{project_id=PROJECT, branch_id="main"}
  if not (q and q.found) then
    mimita.creative.create_project{project_id=PROJECT, kind="video", owner="local", name="Lua App Demo", client_id="lua-editor", session_id="luau-panel"}
    q = mimita.creative.query{project_id=PROJECT, branch_id="main"}
  end
  if not (q and q.found and q.state and q.state.objects and q.state.objects[OBJECT]) then
    mimita.creative.submit{project_id=PROJECT, operation_type="create", operation_id=nextOpId("luau-panel-create"), author="local", client_id="lua-editor", session_id="luau-panel", interface_name="lua", target_object_id=OBJECT, args={object_type="test_object", properties={value=0, label="Lua panel ready", text="Lua panel ready"}}}
  end
  q = mimita.creative.query{project_id=PROJECT, branch_id="main"}
  if q and q.found and q.state and q.state.objects and q.state.objects[OBJECT] then
    local props = q.state.objects[OBJECT].properties or {}
    cachedValue = props.value or 0
    cachedLabel = props.text or props.label or cachedLabel
  end
end

function migrateState(oldVersion, oldState)
  local out = oldState or {}
  out.migrated_from = oldVersion
  out.clicks = out.clicks or 0
  return out
end

ensureProject()
local selfText = mimita.project.file_read("scripts/editor-panel.luau")
local selfList = mimita.project.file_list("scripts/")
local videoInfo = mimita.video.project_state("luau-app-demo-video")
local initNote = (selfText and #selfText or 0) .. "/" .. tostring(#selfList) .. "/" .. tostring(videoInfo and videoInfo.found)
mimita.app.register{id=APP, title="Lua Creative Panel", width=640, height=490, nav=true}
mimita.app.register{id="editor-help", title="Help", width=420, height=240, nav=true}
mimita.app.navigate("editor-help")
mimita.app.navigate(APP)

mimita.gui.on_drop(function(ev)
  drops = drops + 1
  lastDrop = (ev.paths and ev.paths[1]) or "none"
  mimita.state.set("drops", drops)
  mimita.state.set("last_drop", lastDrop)
end)

mimita.job.on_complete(function(ev)
  jobState = "done:" .. tostring(ev.result and ev.result.hash or "ok")
  mimita.state.set("job_state", jobState)
end)

mimita.on_tick(function()
  clicks = mimita.state.get("clicks", clicks)
  note = mimita.state.get("note", note)
  highlight = mimita.state.get("highlight", highlight)
  tint = mimita.state.get("tint", tint)
  drops = mimita.state.get("drops", drops)
  lastDrop = mimita.state.get("last_drop", lastDrop)
  jobState = mimita.state.get("job_state", jobState)
  lastAction = mimita.state.get("last_action", lastAction)
  reloads = mimita.state.get("reloads", reloads)
  fxOn = mimita.state.get("fx_on", fxOn)
  tickCounter = tickCounter + 1
  if needQuery or (tickCounter % 30) == 0 then
    needQuery = false
    local q = mimita.creative.query{project_id=PROJECT, branch_id="main"}
    if q and q.found and q.state and q.state.objects and q.state.objects[OBJECT] then
      local props = q.state.objects[OBJECT].properties or {}
      cachedValue = props.value or 0
      cachedLabel = props.text or props.label or cachedLabel
    end
  end
  local value = cachedValue
  local label = cachedLabel
  mimita.gui.begin{app=APP}
  local bg = highlight and {r=0.18,g=0.12,b=0.24,a=0.95} or {r=0.08,g=0.10,b=0.16,a=0.94}
  local accent = tint
  local win = mimita.gui.window{id="main", title="Lua Creative Panel", x=70, y=60, w=640, h=490, color=bg, resizable=true, draggable=true}
  mimita.gui.panel{id="body", x=win.x+14, y=win.y+42, w=win.w-28, h=win.h-56, color={r=0.10,g=0.12,b=0.18,a=0.9}}
  mimita.gui.label{id="title", text="Lua-authored editor panel  (reloads="..tostring(reloads)..")", x=win.x+26, y=win.y+52, font_size=0.40, text_color={r=0.65,g=0.9,b=1.0,a=1}}
  mimita.gui.label{id="value", text="Project "..PROJECT.." / "..OBJECT.." = "..tostring(value).." ("..tostring(label)..")", x=win.x+26, y=win.y+86, font_size=0.34}
  mimita.gui.label{id="stats", text="clicks="..tostring(clicks).." drops="..tostring(drops).." last="..tostring(lastDrop).." job="..tostring(jobState).." last_action="..tostring(lastAction), x=win.x+26, y=win.y+112, font_size=0.29, text_color={r=0.8,g=0.85,b=0.95,a=1}}
  local bump = mimita.gui.button{id="bump", text="Bump Value", x=win.x+26, y=win.y+144, w=170, h=42, color={r=0.16+accent*0.2,g=0.36,b=0.62,a=1}, font_size=0.38}
  if bump.clicked then
    clicks = clicks + 1
    mimita.state.set("clicks", clicks)
    local r = mimita.creative.submit{project_id=PROJECT, operation_type="set", operation_id=nextOpId("luau-panel-set"), author="local", client_id="lua-editor", session_id="luau-panel", interface_name="lua", target_object_id=OBJECT, target_property="value", args={value=(value or 0)+1}}
    if r and r.accepted then cachedValue = (value or 0) + 1; needQuery = true end
    lastAction = "bump:" .. tostring(r and r.accepted) .. ":" .. tostring(r and r.revision or 0)
    mimita.state.set("last_action", lastAction)
    mimita.notification.show{title="Lua Panel", message="value -> "..tostring((value or 0)+1), duration_seconds=2}
  end
  local noteBox = mimita.gui.text_input{id="note", x=win.x+208, y=win.y+144, w=200, h=42, text=note, placeholder="type a note"}
  if noteBox.focused or noteBox.text ~= "" then
    if noteBox.text ~= note then note = noteBox.text; mimita.state.set("note", note) end
  end
  local hl = mimita.gui.checkbox{id="highlight", x=win.x+428, y=win.y+144, w=48, h=30, text="Theme", checked=highlight}
  if hl.checked ~= highlight then highlight = hl.checked; mimita.state.set("highlight", highlight) end
  local tintRes = mimita.gui.slider{id="tint", x=win.x+26, y=win.y+220, w=260, h=26, text="Accent", value=tint, min=0, max=1}
  if math.abs((tintRes.value or tint) - tint) > 0.0001 then tint = tintRes.value; mimita.state.set("tint", tint) end
  local copy = mimita.gui.button{id="copy", text="Copy State", x=win.x+310, y=win.y+220, w=130, h=34, color={r=0.22,g=0.30,b=0.46,a=1}, font_size=0.32}
  if copy.clicked then
    mimita.clipboard.set("luau-panel:"..tostring(value)..":"..tostring(clicks))
    lastAction = "clipboard"
    mimita.state.set("last_action", lastAction)
  end
  local jobBtn = mimita.gui.button{id="job", text="Run Job", x=win.x+450, y=win.y+220, w=130, h=34, color={r=0.24,g=0.38,b=0.30,a=1}, font_size=0.32}
  if jobBtn.clicked then
    local jobId = mimita.job.start{kind="hash", payload={note=note, value=value, clicks=clicks}}
    jobState = "pending:"..tostring(jobId)
    mimita.state.set("job_state", jobState)
    mimita.state.set("job_id", jobId)
  end
  local fxBtn = mimita.gui.button{id="fx", text=fxOn and "FX Off" or "FX On", x=win.x+26, y=win.y+270, w=130, h=34, color={r=0.42,g=0.24,b=0.46,a=1}, font_size=0.32}
  if fxBtn.clicked then
    fxOn = not fxOn
    mimita.state.set("fx_on", fxOn)
    if fxOn then mimita.render.postfx{brightness=1.05, contrast=1.12, saturation=1.25, vignette=0.3, chromatic_aberration=0.45} else mimita.render.postfx{brightness=1.0, contrast=1.0, saturation=1.0, vignette=0.0, chromatic_aberration=0.0} end
    lastAction = "fx:"..tostring(fxOn); mimita.state.set("last_action", lastAction)
  end
  local fileBtn = mimita.gui.button{id="file", text="Project File", x=win.x+170, y=win.y+270, w=130, h=34, color={r=0.30,g=0.28,b=0.22,a=1}, font_size=0.32}
  if fileBtn.clicked then
    local f = mimita.file_dialog.open{path="scripts/editor-panel.luau"}
    local files = mimita.project.file_list("scripts/")
    lastAction = "file:"..tostring(f and f.ok) .. ":"..tostring(#files)
    mimita.state.set("last_action", lastAction)
  end
  local slowBtn = mimita.gui.button{id="slow", text="Slow Job", x=win.x+384, y=win.y+270, w=130, h=34, color={r=0.34,g=0.24,b=0.36,a=1}, font_size=0.32}
  if slowBtn.clicked then
    local jobId = mimita.job.start{kind="defer", ticks=300, payload={slow=true}}
    jobState = "slow_pending:"..tostring(jobId)
    mimita.state.set("job_state", jobState)
  end
  mimita.gui.drop_target{id="drop", x=win.x+26, y=win.y+314, w=win.w-52, h=38}
  mimita.gui.label{id="drop_label", text="Drop target: drop count "..tostring(drops), x=win.x+36, y=win.y+324, font_size=0.30, text_color={r=0.65,g=0.95,b=0.75,a=1}}
  local listY = win.y + 366
  mimita.gui.scroll_begin{id="list", x=win.x+26, y=listY, w=win.w-52, h=92, content_height=340}
  for i = 1, 10 do
    mimita.gui.label{id="row"..i, text="Item "..tostring(i).." - shared widget row", x=win.x+36, y=listY + (i-1)*32, font_size=0.28, text_color={r=0.82,g=0.88,b=0.96,a=1}}
  end
  mimita.gui.scroll_end{id="list"}
  mimita.gui.clip_begin{id="clip", x=win.x+26, y=win.y+312, w=win.w-52, h=42}
  mimita.gui.draw_rect{id="clip_bar", x=win.x+26, y=win.y+314, w=30, h=38, color={r=0.6,g=0.8,b=1.0,a=0.35}}
  mimita.gui.clip_end{id="clip"}
end)
)LUAU";

const char* kLuaAppClientScript = R"LUAU(
-- @context client
-- @capabilities app.register, clipboard.get, gui.begin, gui.button, gui.label, gui.panel, gui.window, input.cursor, input.key_down, input.mouse_down, log.info, sound.play, state.get, state.set, ui.notify, window.info

local APP = "client-badge"
local pings = mimita.state.get("pings", 0)
local clipLen = #tostring(mimita.clipboard.get() or "")
mimita.app.register{id=APP, title="Client Badge", width=360, height=210, nav=true}
mimita.on_tick(function()
  local cursor = mimita.input.cursor()
  local winInfo = mimita.window.info()
  local space = mimita.input.key_down("space")
  local mouse = mimita.input.mouse_down(0)
  mimita.gui.begin{app=APP}
  local win = mimita.gui.window{id="badge", title="Lua Client Badge", x=760, y=64, w=380, h=220, color={r=0.07,g=0.14,b=0.15,a=0.93}}
  mimita.gui.panel{id="bg", x=win.x+12, y=win.y+40, w=win.w-24, h=win.h-52, color={r=0.09,g=0.16,b=0.17,a=0.9}}
  mimita.gui.label{id="cursor", text="cursor "..tostring(math.floor(cursor.x))..","..tostring(math.floor(cursor.y)).." down="..tostring(mouse).." space="..tostring(space), x=win.x+22, y=win.y+52, font_size=0.30}
  mimita.gui.label{id="window", text="window "..tostring(winInfo.width).."x"..tostring(winInfo.height).." focused="..tostring(winInfo.focused), x=win.x+22, y=win.y+80, font_size=0.30}
  mimita.gui.label{id="pings", text="pings="..tostring(pings).." clipboard="..tostring(clipLen), x=win.x+22, y=win.y+108, font_size=0.30}
  local ping = mimita.gui.button{id="ping", text="Notify + Sound", x=win.x+22, y=win.y+144, w=200, h=42, color={r=0.20,g=0.42,b=0.44,a=1}, font_size=0.34}
  if ping.clicked then
    pings = pings + 1
    mimita.state.set("pings", pings)
    mimita.sound.play("ui_click", 0.4)
    mimita.ui.notify("Lua badge button "..tostring(pings))
  end
end)
)LUAU";

const char* kLuaAppServerProbeScript = R"LUAU(
-- @context server
local probed = false
mimita.on_tick(function()
  if probed then return end
  probed = true
  mimita.log.info("empty manifest probe ran")
  mimita.world.get_time()
  mimita.functions.list("world")
end)
)LUAU";

const char* kLuaAppDeniedScript = R"LUAU(
-- @context editor
-- @capabilities log.info

local probed = false
mimita.on_tick(function()
  if probed then return end
  probed = true
  mimita.gui.window{id="denied-window", x=0, y=0, w=10, h=10}
  mimita.gui.drop_target{id="denied-drop", x=0, y=0, w=10, h=10}
  mimita.gui.on_drop(function() end)
  mimita.input.cursor()
  mimita.window.info()
  mimita.project.file_list("scripts/")
  mimita.job.on_complete(function() end)
  mimita.state.set("denied", true)
  mimita.file_dialog.open{path="scripts/denied-probe.luau"}
  mimita.clipboard.set("denied")
  mimita.notification.show{title="denied", message="denied"}
  mimita.job.start{kind="echo"}
  mimita.video.project_state("denied")
  mimita.render.postfx{brightness=1.1}
  mimita.project.file_read("scripts/denied-probe.luau")
  mimita.creative.submit{project_id="denied", operation_type="set", operation_id="denied-op", author="local", target_object_id="x", target_property="value", args={value=1}}
  mimita.sound.play("ui_click", 0.1)
  mimita.app.register{id="denied", title="denied"}
  mimita.log.info("sandbox probe os="..tostring(os).." io="..tostring(io).." debug="..tostring(debug).." require="..tostring(require).." dofile="..tostring(dofile).." loadfile="..tostring(loadfile))
end)
)LUAU";

std::string gLuaAppLastValidEditorSource = kLuaAppEditorScript;

void triggerLuaProjectReload()
{
    const std::uint64_t now = steadyNowMs();
    for (ScriptRuntime* runtime : {&gServerRuntime, &gClientRuntime, &gEditorRuntime})
    {
        runtime->changeDetectedMs = now;
        runtime->forceReload = true;
        runtime->nextPollMs = 0;
    }
}

bool writeProjectScriptSources(
    const std::string& projectId,
    const std::vector<std::pair<std::string, std::string>>& updates,
    std::string& error)
{
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    if (!WorldProjectStore::instance().readWorkingScripts(projectId, docs, &error))
        return false;
    for (const auto& update : updates)
    {
        const std::string& scriptId = update.first;
        const std::string& source = update.second;
        const ScriptFileHeader header = parseScriptFileHeader(source);
        if (!header.error.empty())
        {
            error = header.error;
            return false;
        }
        auto found = std::find_if(docs.begin(), docs.end(),
            [&](const MimitaWorldProject::WorldProjectScriptDocument& doc) {
                return doc.scriptId == scriptId;
            });
        std::string oldHash;
        if (found == docs.end())
        {
            MimitaWorldProject::WorldProjectScriptDocument doc;
            doc.scriptId = scriptId;
            doc.path = "scripts/" + scriptId + ".luau";
            doc.context = header.hasContext ? header.context : "server";
            doc.kind = doc.context == "editor" ? "editor_automation" : "world";
            doc.apiVersion = "1";
            doc.capabilities = header.capabilities;
            doc.source = source;
            doc.byteLength = source.size();
            doc.sourceSha256 = MimitaWorldProject::sha256Hex(source);
            docs.push_back(std::move(doc));
        }
        else
        {
            oldHash = found->sourceSha256;
            found->source = source;
            found->byteLength = source.size();
            found->sourceSha256 = MimitaWorldProject::sha256Hex(source);
            if (header.hasCapabilities)
                found->capabilities = header.capabilities;
        }
        emitEvent("code_editor.script.saved", "save_command", {},
                  json{{"world_id", projectId},
                       {"script_id", scriptId},
                       {"relative_path", "scripts/" + scriptId + ".luau"},
                       {"old_hash", oldHash},
                       {"new_hash", MimitaWorldProject::sha256Hex(source)},
                       {"change_source", "save_command"}});
    }
    if (!WorldProjectStore::instance().writeWorkingScripts(projectId, docs, &error))
        return false;
    triggerLuaProjectReload();
    return true;
}

void createLuaAppDemoProject()
{
    const std::string projectId = "luau-editor-demo";
    CreatorProjectResult created;
    const bool createOk = creatorProjectCreate(projectId, "Lua Editor Demo", created);
    if (!createOk)
    {
        MimitaWorldProject::WorldProjectManifest manifest;
        std::string error;
        if (!WorldProjectStore::instance().readManifest(projectId, manifest, &error))
        {
            Terminal::instance().addLog("[LUAU] app demo project create failed: " + error);
            return;
        }
        const std::string workingMap = (fs::path(WorldProjectStore::instance().root())
            / projectId / "working" / "map.json").string();
        activateWorldProject(projectId, workingMap, "");
    }
    auto capabilitiesOf = [](const char* source) {
        return parseScriptFileHeader(source).capabilities;
    };
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    docs.push_back(makeDoc("editor-panel", "scripts/editor-panel.luau",
                           "editor_automation", "editor",
                           capabilitiesOf(kLuaAppEditorScript),
                           kLuaAppEditorScript));
    docs.push_back(makeDoc("client-badge", "scripts/client-badge.luau",
                           "world", "client",
                           capabilitiesOf(kLuaAppClientScript),
                           kLuaAppClientScript));
    docs.push_back(makeDoc("denied-probe", "scripts/denied-probe.luau",
                           "editor_automation", "editor",
                           capabilitiesOf(kLuaAppDeniedScript),
                           kLuaAppDeniedScript));
    docs.push_back(makeDoc("empty-manifest-probe", "scripts/empty-manifest-probe.luau",
                           "world", "server",
                           capabilitiesOf(kLuaAppServerProbeScript),
                           kLuaAppServerProbeScript));
    std::string error;
    if (!WorldProjectStore::instance().writeWorkingScripts(projectId, docs, &error))
    {
        Terminal::instance().addLog("[LUAU] app demo script save failed: " + error);
        return;
    }
    gLuaAppLastValidEditorSource = kLuaAppEditorScript;
    LuauScriptHost::setProject(projectId);
    Terminal::instance().addLog(
        "[LUAU] app demo project ready: " + projectId +
        " (editor-panel.luau, client-badge.luau, denied-probe.luau)");
}

bool findVideoEditorScriptSource(std::string& outPath)
{
    const fs::path candidates[] = {
        fs::path("scripts/apps/video-editor-c07.luau"),
        fs::path("scripts/apps/video-editor.luau")
    };
    std::error_code ec;
    for (const fs::path& relative : candidates)
    {
        if (fs::exists(relative, ec))
        {
            outPath = relative.string();
            return true;
        }
        fs::path dir = fs::current_path(ec);
        for (int i = 0; i < 8 && !dir.empty(); ++i)
        {
            const fs::path candidate = dir / relative;
            if (fs::exists(candidate, ec))
            {
                outPath = candidate.string();
                return true;
            }
            const fs::path parent = dir.parent_path();
            if (parent == dir) break;
            dir = parent;
        }
    }
    return false;
}

std::string sanitizeSessionField(std::string value)
{
    for (char& c : value)
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    return value;
}

// Sits beside the former synchronous openVideoEditorProjectSession flow, now
// split into launchVideoEditorProject (main thread validation/queue) and this
// worker-side file preparation.
struct PendingVideoEditorOpen
{
    std::mutex mutex;
    std::uint64_t generation = 0;
    bool ready = false;
    bool ok = false;
    bool inFlight = false;
    std::string projectId;
    std::string title;
    std::string sourceHash;
    std::string error;
    double totalMs = 0.0;
};

PendingVideoEditorOpen gPendingVideoOpen;
std::uint64_t gPendingVideoGeneration = 0;

double videoOpenNowMs()
{
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

void emitVideoOpenStage(const std::string& projectId, const char* stage,
                        double startedMs, std::uint64_t generation)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "video_editor.open.stage", projectId,
        "video editor project open stage completed", 0,
        json{{"project_id", projectId},
             {"correlation_id", projectId + ":open:" + std::to_string(generation)},
             {"stage", stage},
             {"duration_ms", std::round((videoOpenNowMs() - startedMs) * 100.0) / 100.0},
             {"thread", "worker"}},
        __FILE__, __LINE__, __func__);
}

bool writePreparedVideoEditorSession(const std::string& projectId,
                                     const std::string& title,
                                     std::string& sourceHash,
                                     std::string& error,
                                     std::uint64_t generation,
                                     double startedMs)
{
    double stageMs = videoOpenNowMs();
    if (projectId.empty()) {
        error = "video project id is required";
        return false;
    }
    std::string scriptPath;
    if (!findVideoEditorScriptSource(scriptPath)) {
        error = "missing scripts/apps/video-editor.luau";
        return false;
    }
    std::ifstream scriptInput(scriptPath, std::ios::binary);
    if (!scriptInput) {
        error = "cannot open video editor script: " + scriptPath;
        return false;
    }
    std::string source((std::istreambuf_iterator<char>(scriptInput)),
                       std::istreambuf_iterator<char>());
    if (source.empty()) {
        error = "video editor script is empty";
        return false;
    }
    sourceHash = MimitaWorldProject::sha256Hex(source);
    const ScriptFileHeader header = parseScriptFileHeader(source);
    if (!header.error.empty()) {
        error = "video editor script header: " + header.error;
        return false;
    }
    emitVideoOpenStage(projectId, "read_script", stageMs, generation);
    stageMs = videoOpenNowMs();

    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    docs.push_back(makeDoc("video-editor", "scripts/video-editor.luau",
                           "editor_automation", "editor",
                           header.capabilities, source.c_str()));
    if (!WorldProjectStore::instance().writeWorkingScripts(
            kVideoEditorRuntimeProject, docs, &error))
        return false;
    emitVideoOpenStage(projectId, "write_runtime_scripts", stageMs, generation);
    stageMs = videoOpenNowMs();

    const fs::path working =
        fs::path(WorldProjectStore::instance().root()) /
        kVideoEditorRuntimeProject / "working";
    std::error_code ec;
    fs::create_directories(working, ec);
    if (ec) {
        error = "cannot create video editor runtime working directory";
        return false;
    }
    const fs::path sessionPath = working / "video-editor-session.txt";
    const fs::path tempSessionPath =
        working / ("video-editor-session.tmp." +
                   std::to_string(static_cast<unsigned long long>(GetCurrentProcessId())));
    {
        std::ofstream session(tempSessionPath, std::ios::binary | std::ios::trunc);
        if (!session) {
            error = "cannot write video editor session file";
            return false;
        }
        session << "project_id\t" << sanitizeSessionField(projectId) << "\n";
        session << "title\t" << sanitizeSessionField(
            title.empty() ? projectId : title) << "\n";
        int replayCount = 0;
        const json recordings = listVideoRecordings();
        for (const auto& recording : recordings) {
            if (replayCount >= 8) break;
            if (!recording.is_object()) continue;
            const std::string replayPath =
                recording.value("path", std::string());
            if (replayPath.empty()) continue;
            const std::string replayName =
                recording.value("filename", fs::path(replayPath).filename().string());
            const std::uint64_t totalTicks =
                recording.value("total_ticks", 0ull);
            const std::uint64_t tickRate =
                recording.value("tick_rate", 60ull);
            if (tickRate == 0) continue;
            std::string categories;
            if (recording.contains("categories_present") &&
                recording["categories_present"].is_array()) {
                for (const auto& category : recording["categories_present"]) {
                    if (!category.is_string()) continue;
                    if (!categories.empty()) categories += ",";
                    categories += category.get<std::string>();
                }
            }
            session << "replay\t" << sanitizeSessionField(replayPath) << "\t"
                    << sanitizeSessionField(replayName) << "\t"
                    << totalTicks << "\t" << tickRate << "\t"
                    << sanitizeSessionField(recording.value("created_utc", std::string())) << "\t"
                    << recording.value("size_bytes", static_cast<std::uint64_t>(0)) << "\t"
                    << sanitizeSessionField(categories) << "\n";
            ++replayCount;
        }
        session.flush();
        if (!session.good()) {
            error = "cannot complete video editor session file";
            return false;
        }
    }
    // Replace the active session atomically so a cancelled/failed open cannot
    // leave a half-written session for the editor to load.
    if (!MoveFileExW(tempSessionPath.wstring().c_str(),
                     sessionPath.wstring().c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(tempSessionPath, ec);
        error = "cannot replace video editor session file";
        return false;
    }
    emitVideoOpenStage(projectId, "write_session", stageMs, generation);
    emitVideoOpenStage(projectId, "prepare_total", startedMs, generation);
    return true;
}

void applyPendingVideoEditorOpen()
{
    struct State { bool ok=false; std::string projectId, title, sourceHash, error; double totalMs=0.0; };
    State state;
    bool apply = false;
    std::uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(gPendingVideoOpen.mutex);
        if (!gPendingVideoOpen.inFlight || !gPendingVideoOpen.ready) return;
        gPendingVideoOpen.ready = false;
        gPendingVideoOpen.inFlight = false;
        state.ok = gPendingVideoOpen.ok;
        state.projectId = gPendingVideoOpen.projectId;
        state.title = gPendingVideoOpen.title;
        state.sourceHash = gPendingVideoOpen.sourceHash;
        state.error = gPendingVideoOpen.error;
        state.totalMs = gPendingVideoOpen.totalMs;
        generation = gPendingVideoOpen.generation;
        apply = true;
    }
    if (!apply) return;
    if (!state.ok) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "video_editor.open.failed", state.projectId,
            "video editor project open failed", 0,
            json{{"project_id", state.projectId}, {"error", state.error},
                 {"correlation_id", state.projectId + ":open:" + std::to_string(generation)},
                 {"total_ms", state.totalMs}},
            __FILE__, __LINE__, __func__);
        gVideoEditorCloseRequested = true;
        return;
    }
    if (gEditorRuntime.hasLoaded || !gEditorRuntime.scripts.empty())
    {
        ScriptRuntime* previousRuntime = t_runtime;
        t_runtime = &gEditorRuntime;
        closeRuntime(gEditorRuntime, "video_editor_reopen");
        t_runtime = previousRuntime;
    }
    LuauAppUi::clearAll();
    gEditorRuntime.projectOverride = kVideoEditorRuntimeProject;
    gEditorRuntime.projectId.clear();
    gEditorRuntime.signature.clear();
    gEditorRuntime.hasLoaded = false;
    gEditorRuntime.changeDetectedMs = steadyNowMs();
    gEditorRuntime.forceReload = true;
    gEditorRuntime.nextPollMs = 0;
    gEditorRuntime.clientSeconds = 0.0;
    gEditorRuntime.clock = 0;
    gEditorRuntime.tick = nullptr;
    gVideoEditorActive = true;
    gVideoEditorCloseRequested = false;
    gVideoEditorAudioLoaded = false;
    gVideoEditorProjectId = state.projectId;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "video_editor.app.launched", state.projectId,
        "Video editor project session prepared asynchronously; loading editor", 0,
        json{{"project_id", state.projectId},
             {"title", state.title.empty() ? state.projectId : state.title},
             {"runtime_project", kVideoEditorRuntimeProject},
             {"script_path", "scripts/video-editor.luau"},
             {"source_hash", state.sourceHash},
             {"correlation_id", state.projectId + ":open:" + std::to_string(generation)},
             {"prepare_ms", state.totalMs},
             {"async", true}},
        __FILE__, __LINE__, __func__);
}

bool videoEditorOpenPending()
{
    std::lock_guard<std::mutex> lock(gPendingVideoOpen.mutex);
    return gPendingVideoOpen.inFlight;
}

} // namespace

namespace LuauScriptHost {
void updaterUiTick(float dt)
{
    static bool projectReady = false;
    if (!projectReady) {
        projectReady = true;
        MimitaWorldProject::WorldProjectManifest manifest;
        if (!WorldProjectStore::instance().readManifest(kUpdaterUiRuntimeProject, manifest, nullptr)) {
            CreatorProjectResult created;
            if (creatorProjectCreate(kUpdaterUiRuntimeProject, "Updater UI Runtime", created)) {
                manifest = MimitaWorldProject::WorldProjectManifest{};
            }
        }
        const ScriptFileHeader header = parseScriptFileHeader(kUpdaterUiScript);
        std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
        docs.push_back(makeDoc("update-settings", "scripts/update-settings.luau",
                               "world", "client", header.capabilities, kUpdaterUiScript));
        std::string error;
        WorldProjectStore::instance().writeWorkingScripts(kUpdaterUiRuntimeProject, docs, &error);
        gUpdaterUiRuntime.projectOverride = kUpdaterUiRuntimeProject;
        gUpdaterUiRuntime.projectId.clear();
        gUpdaterUiRuntime.signature.clear();
        gUpdaterUiRuntime.hasLoaded = false;
        gUpdaterUiRuntime.forceReload = true;
        gUpdaterUiRuntime.nextPollMs = 0;
    }
    t_runtime = &gUpdaterUiRuntime;
    gUpdaterUiRuntime.role = "client";
    gUpdaterUiRuntime.pollIntervalMs = 250;
    gUpdaterUiRuntime.clientSeconds += static_cast<double>(std::max(0.0f, dt));
    gUpdaterUiRuntime.clock = static_cast<std::uint64_t>(gUpdaterUiRuntime.clientSeconds * kSecondsToTicks);
    gUpdaterUiRuntime.tick = nullptr;
    pollRuntime(gUpdaterUiRuntime);
    if (!gUpdaterUiRuntime.scripts.empty())
        runRuntime(gUpdaterUiRuntime);
    t_runtime = nullptr;
}

bool launchVideoEditorProject(const std::string& projectId,
                              const std::string& title,
                              std::string& error)
{
    if (projectId.empty()) {
        error = "video project id is required";
        return false;
    }
    // C01 validation/creation is small (~20ms in the human session); the
    // expensive runtime-project/script/session preparation runs on a worker.
    MimitaCreative::CreativeKernel& kernel =
        MimitaCreative::CreativeKernel::instance();
    const MimitaCreative::ProjectQuery query =
        kernel.queryProject(projectId, "main");
    if (!query.found) {
        const MimitaCreative::OperationResult created = kernel.createProject(
            projectId, "video", "local",
            title.empty() ? projectId : title,
            "gui", "video-editor-menu", "video_editor_menu");
        if (!created.accepted) {
            error = created.reason.empty() ? created.reason_code
                                           : created.reason;
            return false;
        }
    } else if (query.kind != "video") {
        error = "project is not a video project: " + projectId;
        return false;
    }
    // Ensure the runtime world project exists before leaving the main thread
    // (only needed on first use; does not touch the live world when present).
    MimitaWorldProject::WorldProjectManifest runtimeManifest;
    if (!WorldProjectStore::instance().readManifest(
            kVideoEditorRuntimeProject, runtimeManifest, nullptr)) {
        CreatorProjectResult runtimeCreated;
        if (!creatorProjectCreate(kVideoEditorRuntimeProject,
                                  "Video Editor Runtime", runtimeCreated)) {
            error = runtimeCreated.error.empty()
                ? "cannot initialize video editor runtime project"
                : runtimeCreated.error;
            return false;
        }
    }
    std::uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(gPendingVideoOpen.mutex);
        if (gPendingVideoOpen.inFlight) {
            error = "video editor is already opening";
            return false;
        }
        generation = ++gPendingVideoGeneration;
        gPendingVideoOpen.inFlight = true;
        gPendingVideoOpen.ready = false;
        gPendingVideoOpen.ok = false;
        gPendingVideoOpen.generation = generation;
        gPendingVideoOpen.projectId = projectId;
        gPendingVideoOpen.title = title;
        gPendingVideoOpen.sourceHash.clear();
        gPendingVideoOpen.error.clear();
        gPendingVideoOpen.totalMs = 0.0;
    }
    gVideoEditorProjectId = projectId;
    gVideoEditorCloseRequested = false;
    const double startedMs = videoOpenNowMs();
    try {
        std::thread([projectId, title, generation, startedMs]() {
            std::string sourceHash;
            std::string localError;
            const bool ok = writePreparedVideoEditorSession(
                projectId, title, sourceHash, localError, generation, startedMs);
            {
                std::lock_guard<std::mutex> lock(gPendingVideoOpen.mutex);
                if (gPendingVideoOpen.generation == generation) {
                    gPendingVideoOpen.ok = ok;
                    gPendingVideoOpen.sourceHash = sourceHash;
                    gPendingVideoOpen.error = localError;
                    gPendingVideoOpen.totalMs = videoOpenNowMs() - startedMs;
                    gPendingVideoOpen.ready = true;
                }
            }
        }).detach();
    } catch (const std::exception& e) {
        std::lock_guard<std::mutex> lock(gPendingVideoOpen.mutex);
        gPendingVideoOpen.inFlight = false;
        error = std::string("could not start video editor open worker: ") + e.what();
        return false;
    }
    return true;
}
} // namespace LuauScriptHost

void registerLuauScriptCommands()
{
    // Load the reviewed capability registry once and validate its declaration
    // against the installed Lua bindings before any script can call them.
    std::string registryError;
    if (!CapabilityRegistry::reload(&registryError))
        Terminal::instance().addLog("[CAPABILITY] registry load failed: " + registryError);
    CapabilityRegistry::registerLuaBindings(luauApiBindingNames());
    const CapabilityRegistry::ValidationResult validation =
        CapabilityRegistry::validate();
    if (!validation.ok)
    {
        Terminal::instance().addLog(
            "[CAPABILITY] validation failed: " + validation.error);
        CapabilityRegistry::Principal startup;
        startup.id = "startup-validator";
        startup.permissions.insert("*");
        CapabilityRegistry::emitListEvents(
            "validate_failed", "", CapabilityRegistry::all(), startup, false, 0);
    }

    Terminal::instance().registerCommand({
        "update_ui", "Open or close the Luau updater settings app",
        "update_ui [open|close|status]",
        [](const std::vector<std::string>& args) {
            const std::string action = args.empty() ? "open" : args[0];
            if (action == "open") UpdateClient::openSettingsUi();
            else if (action == "close") UpdateClient::closeSettingsUi();
            const UpdateClient::UpdateState& s = UpdateClient::state();
            Terminal::instance().addLog("[UPDATE] ui=" + std::string(UpdateClient::uiOpenRequested() ? "open" : "closed") +
                " state=" + s.state + " channel=" + s.channel + " build=" + s.buildId +
                " auto_download=" + (s.autoDownload ? "on" : "off") +
                " restart=" + s.restartBehavior);
        }}, CommandCategory::Editor);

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
        "luau_vehicle_demo",
        "Create and activate the Luau Whiskers vehicle AI project",
        "luau_vehicle_demo",
        [](const std::vector<std::string>&) {
            (void)createVehicleAiProject();
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "vehicle_bots",
        "Configure server-authoritative vehicle AI bot rosters",
        "vehicle_bots blue|orange <n> [model] | clear",
        [](const std::vector<std::string>& args) {
            std::string joined;
            for (const std::string& arg : args) {
                if (!joined.empty()) joined += ' ';
                joined += arg;
            }
            if (joined.empty()) {
                Terminal::instance().addLog(
                    "[VEHICLE_BOTS] usage: vehicle_bots blue|orange <n> [model] | clear");
                return;
            }
            const std::string command = "vehicle_bots " + joined;
            if (auto* context = ::mimita::game::mpContextPtr();
                context && context->active) {
                MimitaNet::mpSendServerCommand(*context, command);
                Terminal::instance().addLog("[VEHICLE_BOTS] sent to server: " + command);
                return;
            }
            std::string message;
            const bool ok = VehicleScriptCapabilities::applyVehicleBotsCommand(
                joined, activeTick(), &message);
            Terminal::instance().addLog("[VEHICLE_BOTS] " + message);
        }}, CommandCategory::Player);

    Terminal::instance().registerCommand({
        "vehicle_team",
        "Choose your Vehicle Freeplay team: blue, orange or spectator",
        "vehicle_team blue|orange|spectator",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[VEHICLE_TEAM] usage: vehicle_team blue|orange|spectator");
                return;
            }
            const std::string team = args.front();
            const std::string command = "vehicle_team " + team;
            if (auto* context = ::mimita::game::mpContextPtr();
                context && context->active) {
                MimitaNet::mpSendServerCommand(*context, command);
                Terminal::instance().addLog("[VEHICLE_TEAM] sent to server: " + command);
                return;
            }
            std::string message;
            VehicleScriptCapabilities::setPlayerTeam(1, team, activeTick(), &message);
            Terminal::instance().addLog("[VEHICLE_TEAM] " + message);
        }}, CommandCategory::Player);

    Terminal::instance().registerCommand({
        "vehicle_roster",
        "Show the current Vehicle Match roster (name, team, controller, model)",
        "vehicle_roster",
        [](const std::vector<std::string>&) {
            if (auto* context = ::mimita::game::mpContextPtr();
                context && context->active) {
                MimitaNet::mpSendServerCommand(*context, "vehicle_roster");
                Terminal::instance().addLog("[VEHICLE_ROSTER] sent to server");
                return;
            }
            Terminal::instance().addLog(
                "[VEHICLE_ROSTER]\n" + VehicleScriptCapabilities::vehicleRosterReport());
        }}, CommandCategory::Player);

    Terminal::instance().registerCommand({
        "vehicle_match_timescale",
        "Set authoritative Vehicle Match timer scale (1 = real gameplay)",
        "vehicle_match_timescale <1-1000>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] usage: vehicle_match_timescale <1-1000>");
                return;
            }
            int scale = 1;
            try { scale = std::stoi(args.front()); } catch (...) { scale = 0; }
            if (scale < 1 || scale > 1000) {
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] rejected: scale must be 1-1000");
                return;
            }
            if (auto* context = ::mimita::game::mpContextPtr();
                context && context->active) {
                MimitaNet::mpSendServerCommand(*context,
                    "vehicle_match_timescale " + std::to_string(scale));
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] timescale sent to server");
                return;
            }
            VehicleScriptCapabilities::setMatchTimeScale(scale);
            Terminal::instance().addLog(
                "[VEHICLE_MATCH] timescale=" + std::to_string(scale));
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "vehicle_match_lab",
        "Select a Vehicle Match initial-condition preset for the next kickoff (verification only)",
        "vehicle_match_lab <preset>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] usage: vehicle_match_lab <preset>");
                return;
            }
            const std::string preset = args.front();
            if (auto* context = ::mimita::game::mpContextPtr();
                context && context->active) {
                MimitaNet::mpSendServerCommand(*context,
                    "vehicle_match_lab " + preset);
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] lab preset sent to server");
                return;
            }
            std::string error;
            if (!VehicleScriptCapabilities::setLabSetup(preset, &error)) {
                Terminal::instance().addLog("[VEHICLE_MATCH] rejected: " + error);
                return;
            }
            Terminal::instance().addLog("[VEHICLE_MATCH] lab=" + preset);
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "vehicle_match_soak",
        "Accelerated Vehicle Match continuous-round verification (test only)",
        "vehicle_match_soak <rounds>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] usage: vehicle_match_soak <rounds>");
                return;
            }
            int rounds = 0;
            try { rounds = std::stoi(args.front()); } catch (...) { rounds = 0; }
            if (rounds < 1 || rounds > 10000) {
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] rejected: rounds must be 1-10000");
                return;
            }
            if (auto* context = ::mimita::game::mpContextPtr();
                context && context->active) {
                MimitaNet::mpSendServerCommand(*context,
                    "vehicle_match_soak " + std::to_string(rounds));
                Terminal::instance().addLog(
                    "[VEHICLE_MATCH] soak request sent to server");
                return;
            }
            VehicleScriptCapabilities::setSoakRounds(rounds);
            Terminal::instance().addLog(
                "[VEHICLE_MATCH] soak rounds=" + std::to_string(rounds));
        }}, CommandCategory::Debug);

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

    // The shared normalized owner is `agent.input` (registerAgentCommands in
    // main-systems.cpp). Keep the world-script-only form under its own name
    // so the two registrations cannot compete for one command.
    Terminal::instance().registerCommand({
        "luau_agent_input", "Hold or release an agent input action for your player",
        "luau_agent_input <attack|grab|interact> <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2)
            {
                Terminal::instance().addLog(
                    "[AGENT] usage: luau_agent_input <attack|grab|interact> <0|1>");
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
    Terminal::instance().registerCommand({
        "luau_app_demo",
        "Create and activate the Lua-native editor app demo project",
        "luau_app_demo",
        [](const std::vector<std::string>&) {
            createLuaAppDemoProject();
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_script_write",
        "Write/update one script in the active project and trigger Lua hot reload",
        "luau_script_write <script_id> <source...>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2)
            {
                Terminal::instance().addLog(
                    "[LUAU] usage: luau_script_write <script_id> <source...>");
                return;
            }
            const std::string projectId = !gEditorRuntime.projectId.empty()
                ? gEditorRuntime.projectId
                : (!gServerRuntime.projectId.empty()
                    ? gServerRuntime.projectId : currentWorldProjectId());
            if (projectId.empty())
            {
                Terminal::instance().addLog("[LUAU] no active project for script write");
                return;
            }
            const std::string scriptId = args[0];
            std::string source;
            for (std::size_t i = 1; i < args.size(); ++i)
            {
                if (!source.empty()) source.push_back(' ');
                source += args[i];
            }
            std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
            std::string error;
            if (!WorldProjectStore::instance().readWorkingScripts(projectId, docs, &error))
            {
                Terminal::instance().addLog("[LUAU] script write read failed: " + error);
                return;
            }
            auto found = std::find_if(docs.begin(), docs.end(),
                [&](const MimitaWorldProject::WorldProjectScriptDocument& doc) {
                    return doc.scriptId == scriptId;
                });
            const ScriptFileHeader header = parseScriptFileHeader(source);
            if (!header.error.empty())
            {
                Terminal::instance().addLog("[LUAU] script write header error: " +
                                            header.error);
                return;
            }
            std::string oldHash;
            if (found == docs.end())
            {
                MimitaWorldProject::WorldProjectScriptDocument doc;
                doc.scriptId = scriptId;
                doc.path = "scripts/" + scriptId + ".luau";
                doc.context = header.hasContext ? header.context : "server";
                doc.kind = doc.context == "editor" ? "editor_automation" : "world";
                doc.apiVersion = "1";
                doc.capabilities = header.capabilities;
                doc.source = source;
                doc.byteLength = source.size();
                doc.sourceSha256 = MimitaWorldProject::sha256Hex(source);
                docs.push_back(std::move(doc));
            }
            else
            {
                oldHash = found->sourceSha256;
                found->source = source;
                found->byteLength = source.size();
                found->sourceSha256 = MimitaWorldProject::sha256Hex(source);
                if (header.hasCapabilities)
                    found->capabilities = header.capabilities;
            }
            if (!WorldProjectStore::instance().writeWorkingScripts(projectId, docs, &error))
            {
                Terminal::instance().addLog("[LUAU] script write failed: " + error);
                return;
            }
            const std::uint64_t now = steadyNowMs();
            for (ScriptRuntime* runtime : {&gServerRuntime, &gClientRuntime,
                                           &gEditorRuntime})
            {
                runtime->changeDetectedMs = now;
                runtime->forceReload = true;
                runtime->nextPollMs = 0;
            }
            json fields{{"world_id", projectId},
                        {"script_id", scriptId},
                        {"relative_path", "scripts/" + scriptId + ".luau"},
                        {"old_hash", oldHash},
                        {"new_hash", MimitaWorldProject::sha256Hex(source)},
                        {"change_source", "save_command"}};
            emitEvent("code_editor.script.saved", "save_command", {}, fields);
            Terminal::instance().addLog("[LUAU] script written: " + scriptId);
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_app_hot_reload_variant",
        "Apply a Lua-only layout/style/button change to the demo editor panel and hot reload",
        "luau_app_hot_reload_variant",
        [](const std::vector<std::string>&) {
            std::string source = kLuaAppEditorScript;
            auto replace = [&](const std::string& from, const std::string& to) {
                const std::size_t pos = source.find(from);
                if (pos != std::string::npos)
                    source.replace(pos, from.size(), to);
            };
            replace("x=70, y=60, w=640, h=490", "x=110, y=90, w=660, h=520");
            replace("text=\"Bump Value\"", "text=\"Bump Value v2\"");
            replace("color={r=0.16+accent*0.2,g=0.36,b=0.62,a=1}",
                    "color={r=0.62,g=0.26,b=0.20,a=1}");
            gLuaAppLastValidEditorSource = source;
            std::string error;
            if (!writeProjectScriptSources("luau-editor-demo",
                                           {{"editor-panel", source}}, error))
                Terminal::instance().addLog("[LUAU] hot reload variant failed: " + error);
            else
                Terminal::instance().addLog("[LUAU] hot reload variant written");
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_app_hot_reload_batch",
        "Write one invalid editor script and one valid peer script in the same reload batch",
        "luau_app_hot_reload_batch",
        [](const std::vector<std::string>&) {
            std::string invalid = gLuaAppLastValidEditorSource +
                "\nthis is not valid luau !!!\n";
            std::string peer = kLuaAppClientScript;
            const std::size_t pos = peer.find("\"Lua Client Badge\"");
            if (pos != std::string::npos)
                peer.replace(pos, 18, "\"Lua Client Badge v2\"");
            std::string error;
            if (!writeProjectScriptSources("luau-editor-demo",
                                           {{"editor-panel", invalid},
                                            {"client-badge", peer}}, error))
                Terminal::instance().addLog("[LUAU] hot reload batch failed: " + error);
            else
                Terminal::instance().addLog("[LUAU] hot reload batch written");
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_app_hot_reload_migrate",
        "Apply the demo editor panel state schema 1 -> 2 migration through hot reload",
        "luau_app_hot_reload_migrate",
        [](const std::vector<std::string>&) {
            std::string source = gLuaAppLastValidEditorSource;
            const std::size_t pos = source.find("-- @state_schema 1");
            if (pos != std::string::npos)
                source.replace(pos, 18, "-- @state_schema 2");
            source += "\n-- migrated schema 2 marker\n";
            gLuaAppLastValidEditorSource = source;
            std::string error;
            if (!writeProjectScriptSources("luau-editor-demo",
                                           {{"editor-panel", source}}, error))
                Terminal::instance().addLog("[LUAU] hot reload migrate failed: " + error);
            else
                Terminal::instance().addLog("[LUAU] hot reload migrate written");
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_gui_pointer",
        "Inject a synthetic pointer position in 1920x1080 design coordinates",
        "luau_gui_pointer <x> <y>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) return;
            LuauAppUi::simulatePointerDesign(
                static_cast<float>(std::atof(args[0].c_str())),
                static_cast<float>(std::atof(args[1].c_str())));
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "luau_gui_mouse",
        "Inject a synthetic primary mouse press/release for Lua app UI widgets",
        "luau_gui_mouse down|up",
        [](const std::vector<std::string>& args) {
            if (args.empty()) return;
            LuauAppUi::simulateMouseButton(args[0] == "down");
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "luau_gui_key",
        "Inject a synthetic key down/up for Lua app UI widgets",
        "luau_gui_key <name> down|up",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) return;
            LuauAppUi::simulateKey(args[0], args[1] == "down");
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "luau_gui_char",
        "Inject a synthetic text codepoint for Lua app text inputs",
        "luau_gui_char <codepoint>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) return;
            LuauAppUi::simulateChar(
                static_cast<unsigned int>(std::strtoul(args[0].c_str(), nullptr, 10)));
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "luau_gui_scroll",
        "Inject a synthetic wheel delta for Lua app scroll areas",
        "luau_gui_scroll <delta>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) return;
            LuauAppUi::simulateScroll(static_cast<float>(std::atof(args[0].c_str())));
        }}, CommandCategory::Debug);

    Terminal::instance().registerCommand({
        "luau_gui_drop",
        "Inject a synthetic file drop for Lua app drop targets",
        "luau_gui_drop <path...>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) return;
            LuauAppUi::queueDrop(args);
        }}, CommandCategory::Debug);
}

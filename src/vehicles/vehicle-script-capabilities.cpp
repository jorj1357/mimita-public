// Native vehicle AI capability layer exposed to Luau.
#include "vehicles/vehicle-script-capabilities.h"
#include "network/server-player.h"

#include "ai/model-manifest.h"
#include "debug/structured-log.h"
#include "gamemode/arena-ball.h"
#include "gamemode/map-config.h"
#include "gui/hud/world-labels.h"
#include "network/server-gamemode.h"
#include "network/server.h"
#include "network/schema/packet-gamemode.h"
#include "physics/physical-entity.h"
#include "vehicles/vehicle-system.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace VehicleScriptCapabilities {
namespace {

using json = nlohmann::json;
using MimitaNet::ServerGamemodeState;
using MimitaNet::serverGamemodeState;

std::mutex gStateMutex;
uint32_t* gNextEntityId = nullptr;
MimitaNet::ServerVehicleState* gServerVehicleState = nullptr;
using ServerPlayersMap =
    std::unordered_map<uint32_t, MimitaNet::ServerPlayer>;
ServerPlayersMap* gServerPlayers = nullptr;
int gMatchTimeScale = 1;
uint32_t gSoakUntilRound = 0;
std::string gLabSetup;
struct GoalProposalState {
    uint64_t serial = 0;
    std::string goalId;
    int scoringTeam = -1;
    int goalTeam = -1;
    uint32_t tick = 0;
    uint32_t lastTouchNetworkId = 0;
};
GoalProposalState gGoalProposal;
std::unordered_map<uint32_t, int> gVehicleTeamOverride;
std::unordered_map<uint32_t, uint64_t> gLastAppliedHash;
std::unordered_map<uint32_t, uint32_t> gLastAppliedTick;
std::unordered_map<uint32_t, bool> gLastSubmitBlocked;

struct ModeState {
    int64_t revision = 0;
    json state = json::object();
    int64_t sequence = 0;
    std::string fault;
    uint64_t instance = 1;
    // Last values mirrored into the authoritative replicated mode state so an
    // unchanged tick does not force a network broadcast.
    std::string lastPhase;
    int lastBlueScore = -1;
    int lastOrangeScore = -1;
    int lastRound = -1;
    std::string lastAnnouncement;
    uint8_t lastMappedPhase = 0xFF;
};
ModeState gMode;
uint64_t gAnnounceSerial = 0;

struct ModeHudState {
    std::string phase;
    uint32_t epoch = 0;
    bool overtime = false;
    float regulationSeconds = 0.0f;
    float overtimeSeconds = 0.0f;
    float phaseTimerSeconds = 0.0f;
    float announcementTimer = 0.0f;
    std::string announcement;
};
ModeHudState gModeHud;

struct BotTeamSetting {
    int count = 0;
    std::string model = "whiskers_v5";
};
BotTeamSetting gBotTeam[2];
bool gBotLegacyAuto = true;
std::once_flag gPresetOnce;
std::string gLaunchPreset;
bool gPresetWaitForHuman = false;

// Dev-loop launch presets (modes 83/84/85) carry the requested roster through
// the existing environment bridge so no post-launch terminal command is
// required. Explicit vehicle_bots/vehicle_team commands still override the
// mutable roster normally afterwards.
void initializeLaunchPreset()
{
    std::call_once(gPresetOnce, []() {
        const char* env = std::getenv("MIMITA_VEHICLE_MATCH_PRESET");
        const std::string preset = env ? std::string(env) : std::string();
        if (preset != "1v1" && preset != "2v2" && preset != "3v3")
            return;
        gLaunchPreset = preset;
        gPresetWaitForHuman = true;
        gBotLegacyAuto = (preset == "1v1");
        gBotTeam[0] = BotTeamSetting{};
        gBotTeam[1] = BotTeamSetting{};
        if (preset == "2v2") {
            gBotTeam[0].count = 1;
            gBotTeam[1].count = 2;
        } else if (preset == "3v3") {
            gBotTeam[0].count = 2;
            gBotTeam[1].count = 3;
        }
        const int effectiveBlueBots = gBotTeam[0].count;
        const int effectiveOrangeBots = gBotTeam[1].count +
            (gBotLegacyAuto ? 1 : 0);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.match.preset_configured", preset,
            "dev-loop launch preset configured the initial Vehicle Match roster",
            0,
            json{{"preset", preset},
                 {"blue_bots", effectiveBlueBots},
                 {"orange_bots", effectiveOrangeBots},
                 {"model", gBotTeam[0].model},
                 {"legacy_auto", gBotLegacyAuto},
                 {"wait_for_human", gPresetWaitForHuman}},
            __FILE__, __LINE__, __FUNCTION__);
    });
}

bool repoFileExists(const std::string& relative)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (fs::exists(relative, ec))
        return true;
    fs::path dir = fs::current_path(ec);
    for (int i = 0; i < 8 && !dir.empty(); ++i) {
        if (fs::exists(dir / relative, ec))
            return true;
        const fs::path parent = dir.parent_path();
        if (parent == dir)
            break;
        dir = parent;
    }
    return false;
}

bool onnxRuntimeAvailable()
{
    if (const char* env = std::getenv("MIMITA_ONNXRUNTIME_DLL"); env && *env)
        return repoFileExists(env);
    for (const char* candidate : {
             "models/onnxruntime/1.24.3/onnxruntime.dll",
             "build/deps/onnxruntime/1.24.3/onnxruntime.dll",
             "third_party/onnxruntime/windows-x64/onnxruntime.dll"})
        if (repoFileExists(candidate))
            return true;
    return false;
}

int engineTeamCapacity()
{
    std::ifstream in("config/gamemodes/vehicle_match.json", std::ios::binary);
    if (!in) {
        in.clear();
        in.open("config/gamemodes/vehicle_freeplay.json", std::ios::binary);
    }
    if (!in)
        return 8;
    try {
        json doc;
        in >> doc;
        int capacity = 0;
        if (doc.contains("teams") && doc.at("teams").is_array()) {
            for (const auto& team : doc.at("teams"))
                if (team.is_object() && team.contains("capacity") &&
                    team.at("capacity").is_number_integer())
                    capacity = std::max(capacity, team.at("capacity").get<int>());
        }
        return capacity > 0 ? capacity : 8;
    } catch (...) {
        return 8;
    }
}

int humanCountOnTeam(int teamIdx, uint32_t excludeActorId = 0)
{
    ServerPlayersMap* players = nullptr;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        players = gServerPlayers;
    }
    if (!players)
        return 0;
    const ServerGamemodeState& d = serverGamemodeState();
    int count = 0;
    for (const auto& entry : *players) {
        if (entry.first == 0 || entry.first == excludeActorId)
            continue;
        auto it = d.communityTeams.find(entry.first);
        // Unassigned humans default to the blue side (authored blue kickoff car).
        const int team = it == d.communityTeams.end() ? 0 : it->second;
        if (team == teamIdx)
            ++count;
    }
    return count;
}

void emit(const char* name, const std::string& correlationId, const std::string& reason,
          uint32_t tick, const json& fields = json::object())
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important, name, correlationId,
        reason, tick, fields, __FILE__, __LINE__, __func__);
}

void emitRosterChanged(const std::string& team, const std::string& actorOrBot,
                       const std::string& result, uint32_t tick, const json& extra = json::object())
{
    json fields{{"round", 0}, {"team", team}, {"actor_or_bot", actorOrBot},
                {"result", result}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        fields[it.key()] = it.value();
    emit("vehicle.match.roster_changed", "roster", result, tick, fields);
}

uint64_t controlsHash(const VehicleInput& in)
{
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](float value) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        h ^= bits;
        h *= 1099511628211ull;
    };
    mix(in.throttle); mix(in.brake); mix(in.steer); mix(in.pitch); mix(in.yaw);
    mix(in.roll);
    mix(in.jumpHeld ? 1.0f : 0.0f);
    mix(in.boost);
    mix(in.powerslide ? 1.0f : 0.0f);
    mix(in.handbrake);
    return h;
}

bool parseHandle(const json& arg, VehicleHandle& out, std::string* error)
{
    if (!arg.is_object() || !arg.contains("id") || !arg.contains("generation") ||
        !arg.at("id").is_number_integer() || !arg.at("generation").is_number_integer()) {
        if (error) *error = "handle must be {id, generation}";
        return false;
    }
    out.id = static_cast<uint32_t>(arg.at("id").get<int64_t>());
    out.generation = static_cast<uint32_t>(arg.at("generation").get<int64_t>());
    return out.id != 0 && out.generation != 0;
}

VehicleState* resolveHandle(const json& arg, VehicleHandle* outHandle, std::string* error)
{
    VehicleHandle handle;
    if (!parseHandle(arg, handle, error))
        return nullptr;
    VehicleSystem& vehicles = VehicleSystem::instance();
    VehicleState* state = vehicles.find(handle.id);
    if (!state) {
        if (error) *error = "unknown or despawned vehicle handle";
        return nullptr;
    }
    const VehicleControlTicket ticket = vehicles.controlTicket(handle.id);
    if (ticket.generation == 0 || ticket.generation != handle.generation) {
        if (error) *error = "stale vehicle handle generation";
        return nullptr;
    }
    if (outHandle)
        *outHandle = handle;
    return state;
}

json handleJson(uint32_t vehicleId)
{
    json out = json::object();
    const VehicleControlTicket ticket = VehicleSystem::instance().controlTicket(vehicleId);
    out["id"] = ticket.vehicleId;
    out["generation"] = ticket.generation;
    return out;
}

int teamIndexForVehicle(const VehicleState& state)
{
    // Authoritative human team membership always wins over stale authored-car
    // side or a previous bot team override left on the vehicle. This keeps
    // nametag/HUD colors correct after vehicle_team switches and when a human
    // auto-seats into a formerly bot-owned authored car.
    const VehicleControlOwner owner =
        VehicleSystem::instance().controlOwnerForScript(state.id);
    uint32_t driver = static_cast<uint32_t>(std::max(0, state.driverActorId));
    if (driver == 0 && owner.kind == VehicleOwnerKind::Human && owner.id != 0)
        driver = static_cast<uint32_t>(owner.id);
    const ServerGamemodeState& d = serverGamemodeState();
    if (owner.kind == VehicleOwnerKind::Human) {
        if (driver != 0) {
            auto it = d.communityTeams.find(driver);
            if (it != d.communityTeams.end())
                return it->second;
        }
        // Unassigned active humans default to the blue team.
        return 0;
    }
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        auto overrideIt = gVehicleTeamOverride.find(state.id);
        if (overrideIt != gVehicleTeamOverride.end())
            return overrideIt->second;
    }
    if (driver != 0) {
        auto it = d.communityTeams.find(driver);
        if (it != d.communityTeams.end())
            return it->second;
    }
    return state.spawnOrigin.x < 0.0f ? 0 : 1;
}

std::string teamName(int team)
{
    return team == 1 ? "orange" : (team == 0 ? "blue" : "spectator");
}

int teamFromName(const std::string& name)
{
    if (name == "blue") return 0;
    if (name == "orange") return 1;
    if (name == "spectator") return -1;
    return -2;
}

VehicleControlOwner parseOwner(const json& arg)
{
    VehicleControlOwner owner;
    if (!arg.is_object())
        return owner;
    std::string kind = arg.value("kind", "none");
    uint64_t id = arg.value("id", static_cast<uint64_t>(0));
    if (kind == "human" && id != 0)
        owner.kind = VehicleOwnerKind::Human;
    else if (kind == "bot" && id != 0)
        owner.kind = VehicleOwnerKind::Bot;
    owner.id = id;
    return owner;
}

json ownerJson(VehicleControlOwner owner)
{
    const char* kind = owner.kind == VehicleOwnerKind::Human ? "human"
                     : owner.kind == VehicleOwnerKind::Bot ? "bot" : "none";
    return json{{"kind", kind}, {"id", owner.id}};
}

float numberOr(const json& obj, const char* key, float fallback)
{
    if (!obj.is_object() || !obj.contains(key) || !obj.at(key).is_number())
        return fallback;
    return obj.at(key).get<float>();
}

float signedUnit(const json& obj, const char* key)
{
    return std::clamp(numberOr(obj, key, 0.0f), -1.0f, 1.0f);
}

float unit(const json& obj, const char* key)
{
    return std::clamp(numberOr(obj, key, 0.0f), 0.0f, 1.0f);
}

bool boolField(const json& obj, const char* key, bool fallback = false)
{
    if (!obj.is_object() || !obj.contains(key))
        return fallback;
    const json& v = obj.at(key);
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number()) return v.get<double>() != 0.0;
    return fallback;
}

json vec3Json(const glm::vec3& v)
{
    return json::array({v.x, v.y, v.z});
}

json quatJson(const glm::quat& q)
{
    return json{{"w", q.w}, {"x", q.x}, {"y", q.y}, {"z", q.z}};
}

bool vec3FromJson(const json& arg, glm::vec3& out)
{
    if (arg.is_array() && arg.size() == 3) {
        out = glm::vec3(arg[0].get<float>(), arg[1].get<float>(), arg[2].get<float>());
        return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
    }
    if (arg.is_object() && arg.contains("x") && arg.contains("y") && arg.contains("z")) {
        out = glm::vec3(arg.at("x").get<float>(), arg.at("y").get<float>(),
                        arg.at("z").get<float>());
        return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
    }
    return false;
}

glm::quat attitudeFromPose(float pitch, float yaw, float roll)
{
    return glm::angleAxis(yaw, glm::vec3(0.0f, 0.0f, 1.0f)) *
           glm::angleAxis(pitch, glm::vec3(0.0f, 1.0f, 0.0f)) *
           glm::angleAxis(roll, glm::vec3(1.0f, 0.0f, 0.0f));
}

} // namespace

void setNextEntityId(uint32_t* nextEntityId)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    gNextEntityId = nextEntityId;
}

uint32_t* nextEntityId()
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    return gNextEntityId;
}

void setServerVehicleState(void* vehicleState)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    gServerVehicleState = static_cast<MimitaNet::ServerVehicleState*>(vehicleState);
}

void setServerPlayers(void* players)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    gServerPlayers = static_cast<ServerPlayersMap*>(players);
}

json listVehicles(uint32_t tick)
{
    (void)tick;
    json out = json::array();
    VehicleSystem& vehicles = VehicleSystem::instance();
    for (const VehicleState& state : vehicles.vehicles()) {
        if (!state.serverAuthoritative)
            continue;
        out.push_back(handleJson(state.id));
    }
    return out;
}

json observeVehicle(const json& handleArg, uint32_t tick, std::string* error)
{
    VehicleHandle handle;
    VehicleState* state = resolveHandle(handleArg, &handle, error);
    if (!state)
        return json();
    VehicleSystem& vehicles = VehicleSystem::instance();
    const VehicleControlTicket ticket = vehicles.controlTicket(handle.id);
    const VehicleControlOwner owner = vehicles.controlOwnerForScript(handle.id);
    (void)ticket;
    json out = json::object();
    out["id"] = handle.id;
    out["generation"] = handle.generation;
    out["tick"] = tick;
    out["team"] = teamName(teamIndexForVehicle(*state));
    out["chassis_network_id"] = state->chassisNetworkId;
    out["driver_actor_id"] = static_cast<uint32_t>(std::max(0, state->driverActorId));
    out["position"] = vec3Json(state->origin);
    out["velocity"] = vec3Json(state->originVelocity);
    out["orientation"] = quatJson(state->orientation);
    out["angular_velocity"] = vec3Json(state->originAngularVelocity);
    const glm::vec3 forward = state->orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 up = state->orientation * glm::vec3(0.0f, 0.0f, 1.0f);
    out["forward"] = vec3Json(forward);
    out["up"] = vec3Json(up);
    const bool onGround = state->wheelMask != 0 || state->allWheelsGrounded;
    out["on_ground"] = onGround;
    out["wheel_contact"] = json::array({(state->wheelMask & 1) != 0,
                                        (state->wheelMask & 2) != 0,
                                        (state->wheelMask & 4) != 0,
                                        (state->wheelMask & 8) != 0});
    out["boost"] = state->boostCharge;
    out["jump_available"] = onGround || !state->hasJumped;
    out["dodge_available"] = state->dodgeAvailable;
    out["has_jumped"] = state->hasJumped;
    out["has_double_jumped"] = state->jumpCount >= 2;
    out["has_flipped"] = state->hasFlipped;
    out["is_jumping"] = state->isJumping;
    out["is_flipping"] = state->isFlipping;
    out["is_supersonic"] = state->isSupersonic;
    out["is_demoed"] = false;
    out["dodge_time_left"] = std::max(0.0f, state->flipAvailableSeconds);
    out["demo_time_left"] = 0.0f;
    out["controls"] = json{
        {"throttle", state->throttle},
        {"brake", state->brake},
        {"steer", state->steer},
        {"pitch", state->pitchInput},
        {"yaw", state->yawInput},
        {"roll", state->rollInput},
        {"jump", state->jumpHeld},
        {"boost", state->boostInput},
        {"handbrake", state->handbrake},
        {"powerslide", state->powerslide},
    };
    out["controller"] = ownerJson(owner);
    std::string driverName;
    uint32_t nameActorId = 0;
    if (owner.kind == VehicleOwnerKind::Human && owner.id != 0)
        nameActorId = static_cast<uint32_t>(owner.id);
    else if (state->driverActorId > 0)
        nameActorId = static_cast<uint32_t>(state->driverActorId);
    if (nameActorId != 0) {
        ServerPlayersMap* players = nullptr;
        {
            std::lock_guard<std::mutex> lock(gStateMutex);
            players = gServerPlayers;
        }
        if (players) {
            auto it = players->find(nameActorId);
            if (it != players->end())
                driverName = it->second.name;
        }
    }
    out["driver_name"] = driverName;
    out["controller_name"] = driverName;
    return out;
}

bool claimController(const json& handleArg, const json& ownerArg, uint32_t tick,
                     std::string* error)
{
    VehicleHandle handle;
    if (!resolveHandle(handleArg, &handle, error)) {
        emit("vehicle.controller.deny", "claim", error ? *error : "invalid handle", tick,
             json{{"vehicle_id", handle.id}, {"owner_kind", "unknown"},
                  {"owner_id", 0}, {"reason", error ? *error : "invalid handle"}});
        return false;
    }
    const VehicleControlOwner owner = parseOwner(ownerArg);
    if (owner.kind == VehicleOwnerKind::None) {
        if (error) *error = "owner must be {kind='human'|'bot', id>0}";
        emit("vehicle.controller.deny", "claim", "invalid-owner", tick,
             json{{"vehicle_id", handle.id}, {"owner_kind", "none"}, {"owner_id", 0},
                  {"reason", "invalid-owner"}});
        return false;
    }
    const bool ok = VehicleSystem::instance().claimVehicleController(handle.id, owner);
    const char* kindName = owner.kind == VehicleOwnerKind::Human ? "human" : "bot";
    if (ok) {
        emit("vehicle.controller.claim", "claim", "owner-claimed", tick,
             json{{"vehicle_id", handle.id}, {"owner_kind", kindName},
                  {"owner_id", owner.id}, {"reason", "ok"}});
    } else {
        if (error) *error = "controller already owned";
        emit("vehicle.controller.deny", "claim", "already-owned", tick,
             json{{"vehicle_id", handle.id}, {"owner_kind", kindName},
                  {"owner_id", owner.id}, {"reason", "already-owned"}});
    }
    return ok;
}

bool releaseController(const json& handleArg, const json& ownerArg, uint32_t tick,
                       std::string* error)
{
    VehicleHandle handle;
    if (!resolveHandle(handleArg, &handle, error))
        return false;
    const VehicleControlOwner owner = parseOwner(ownerArg);
    if (owner.kind == VehicleOwnerKind::None) {
        if (error) *error = "invalid owner";
        return false;
    }
    const bool ok = VehicleSystem::instance().releaseVehicleController(handle.id, owner);
    if (!ok && error)
        *error = "owner does not match";
    emit(ok ? "vehicle.controller.released" : "vehicle.controller.deny", "release",
         ok ? "owner-released" : "not-owner", tick,
         json{{"vehicle_id", handle.id},
              {"owner_kind", owner.kind == VehicleOwnerKind::Human ? "human" : "bot"},
              {"owner_id", owner.id}, {"reason", ok ? "ok" : "not-owner"}});
    return ok;
}

bool setControls(const json& handleArg, const json& controlsArg, uint32_t tick,
                 std::string* error)
{
    VehicleHandle handle;
    VehicleState* state = resolveHandle(handleArg, &handle, error);
    if (!state)
        return false;
    if (!controlsArg.is_object()) {
        if (error) *error = "controls must be a table";
        return false;
    }
    VehicleSystem& vehicles = VehicleSystem::instance();
    const VehicleControlOwner owner = vehicles.controlOwnerForScript(handle.id);
    const bool frozen = vehicles.vehicleInputFrozen(handle.id);
    auto emitBlocked = [&](const char* reason) {
        bool report = true;
        {
            std::lock_guard<std::mutex> lock(gStateMutex);
            auto it = gLastSubmitBlocked.find(handle.id);
            if (it != gLastSubmitBlocked.end() && it->second)
                report = false;
            gLastSubmitBlocked[handle.id] = true;
        }
        if (report || frozen) {
            emit("vehicle.input.blocked", "input", reason, tick,
                 json{{"tick", tick}, {"vehicle_id", handle.id}, {"owner_id", owner.id},
                      {"frozen", frozen}, {"reason", reason}});
        }
        if (error) *error = reason;
    };
    if (owner.kind != VehicleOwnerKind::Bot) {
        emitBlocked("not-bot-owner");
        return false;
    }
    if (frozen) {
        emitBlocked("input-frozen");
        return false;
    }
    VehicleInput input;
    float throttle = std::clamp(numberOr(controlsArg, "throttle", 0.0f), -1.0f, 1.0f);
    float brake = unit(controlsArg, "brake");
    if (controlsArg.contains("throttle") && throttle < 0.0f && !controlsArg.contains("brake")) {
        brake = -throttle;
        throttle = 0.0f;
    }
    input.throttle = std::clamp(throttle, 0.0f, 1.0f);
    input.brake = std::clamp(brake, 0.0f, 1.0f);
    input.steer = signedUnit(controlsArg, "steer");
    input.pitch = signedUnit(controlsArg, "pitch");
    input.yaw = signedUnit(controlsArg, "yaw");
    input.roll = signedUnit(controlsArg, "roll");
    const bool jump = boolField(controlsArg, "jump", false);
    input.jumpHeld = jump;
    input.jumpPressed = jump;
    input.boost = unit(controlsArg, "boost");
    const bool handbrake = boolField(controlsArg, "handbrake", false) ||
                           boolField(controlsArg, "powerslide", false);
    input.powerslide = handbrake;
    input.handbrake = handbrake ? 1.0f : 0.0f;
    input.airRollModifier = handbrake;
    input.clutch = 1.0f;
    if (!vehicles.submitVehicleControllerInput(handle.id, owner, input)) {
        emitBlocked("submit-rejected");
        return false;
    }
    const uint64_t hash = controlsHash(input);
    bool changed = false;
    bool telemetryDue = false;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        auto it = gLastAppliedHash.find(handle.id);
        changed = it == gLastAppliedHash.end() || it->second != hash;
        gLastAppliedHash[handle.id] = hash;
        gLastSubmitBlocked[handle.id] = false;
        auto tickIt = gLastAppliedTick.find(handle.id);
        telemetryDue = tickIt == gLastAppliedTick.end() ||
                       tick >= tickIt->second + 30u;
        if (telemetryDue)
            gLastAppliedTick[handle.id] = tick;
    }
    if (changed || telemetryDue) {
        const float speed = glm::length(state->originVelocity);
        const float distance = glm::length(state->origin - state->spawnOrigin);
        emit("vehicle.input.applied", "input", "bot-input-applied", tick,
             json{{"tick", tick}, {"vehicle_id", handle.id}, {"owner_id", owner.id},
                  {"frozen", false}, {"controls_hash", std::to_string(hash)},
                  {"throttle", input.throttle}, {"brake", input.brake},
                  {"steer", input.steer}, {"boost", input.boost},
                  {"jump", input.jumpHeld}, {"handbrake", input.handbrake > 0.5f},
                  {"position", json::array({state->origin.x, state->origin.y, state->origin.z})},
                  {"speed_mps", speed}, {"distance_from_spawn_m", distance}});
    }
    return true;
}

bool setInputGate(const json& handleArg, bool frozen, uint32_t tick, std::string* error)
{
    VehicleHandle handle;
    if (!resolveHandle(handleArg, &handle, error))
        return false;
    VehicleSystem& vehicles = VehicleSystem::instance();
    if (!vehicles.setVehicleInputGate(handle.id, frozen)) {
        if (error) *error = "gate update failed";
        return false;
    }
    emit(frozen ? "vehicle.input.gate_closed" : "vehicle.input.gate_open", "gate",
         frozen ? "input-frozen" : "input-released", tick,
         json{{"vehicle_id", handle.id}, {"frozen", frozen}});
    return true;
}

bool setBoostPolicy(const json& handleArg, const std::string& policy, std::string* error)
{
    VehicleHandle handle;
    VehicleState* state = resolveHandle(handleArg, &handle, error);
    if (!state)
        return false;
    if (policy == "infinite") {
        state->infiniteBoost = true;
        return true;
    }
    if (policy == "normal") {
        state->infiniteBoost = false;
        return true;
    }
    if (error) *error = "boost policy must be 'normal' or 'infinite'";
    return false;
}

bool resetVehicle(const json& handleArg, const json& poseArg, uint32_t tick,
                  std::string* error)
{
    VehicleHandle handle;
    VehicleState* state = resolveHandle(handleArg, &handle, error);
    if (!state)
        return false;
    if (!poseArg.is_object()) {
        if (error) *error = "pose must be a table";
        return false;
    }
    VehiclePose pose;
    pose.x = numberOr(poseArg, "x", 0.0f);
    pose.y = numberOr(poseArg, "y", 0.0f);
    pose.z = numberOr(poseArg, "z", 0.0f);
    pose.pitch = numberOr(poseArg, "pitch", 0.0f);
    pose.yaw = numberOr(poseArg, "yaw", 0.0f);
    pose.roll = numberOr(poseArg, "roll", 0.0f);
    if (!std::isfinite(pose.x) || !std::isfinite(pose.y) || !std::isfinite(pose.z) ||
        !std::isfinite(pose.pitch) || !std::isfinite(pose.yaw) ||
        !std::isfinite(pose.roll)) {
        if (error) *error = "pose contains non-finite numbers";
        return false;
    }
    VehicleSystem& vehicles = VehicleSystem::instance();
    const VehicleControlOwner owner = vehicles.controlOwnerForScript(handle.id);
    if (!vehicles.resetToPose(handle.id, glm::vec3(pose.x, pose.y, pose.z),
                              glm::degrees(pose.yaw))) {
        if (error) *error = "reset failed";
        return false;
    }
    state = vehicles.find(handle.id);
    PhysicalEntity* entity = state
        ? PhysicalEntitySystem::instance().find(state->entityId) : nullptr;
    const glm::quat attitude = attitudeFromPose(pose.pitch, pose.yaw, pose.roll);
    if (state && entity) {
        entity->transform = glm::translate(glm::mat4(1.0f),
            glm::vec3(pose.x, pose.y, pose.z)) * glm::mat4_cast(attitude);
        entity->previousTransform = entity->transform;
        entity->orientation = glm::normalize(attitude);
        state->orientation = entity->orientation;
        state->pendingInput = VehicleInput{};
        state->inputOverride = false;
        state->inputOverrideTicks = 0;
        state->jumpHeld = false;
        state->jumpHeldPrev = false;
        state->jumpPressed = false;
        state->powerslide = false;
        state->handbrakeVal = 0.0f;
        state->infiniteBoost = false;
        state->flipAvailableSeconds = -1.0f;
        state->dodgeAvailable = false;
        state->prevDodgeAvailable = false;
        state->hasJumped = false;
        state->hasFlipped = false;
        state->isFlipping = false;
        state->isJumping = false;
        state->jumpCount = 0;
        for (VehicleWheelState& wheel : state->wheels) {
            wheel.spinAngle = 0.0f;
            wheel.spinVelocity = 0.0f;
            wheel.compression = 0.0f;
            wheel.previousCompression = 0.0f;
            wheel.compressionVelocity = 0.0f;
            wheel.load = 0.0f;
            wheel.slipRatio = 0.0f;
            wheel.slipAngle = 0.0f;
        }
        if (auto profile = vehicles.profileFor(*state))
            state->boostCharge = std::min(profile->boost.max, 33.0f);
        // Clear the prior controller's held action without changing ownership.
        if (owner.kind != VehicleOwnerKind::None) {
            vehicles.releaseVehicleController(handle.id, owner);
            vehicles.claimVehicleController(handle.id, owner);
        }
        emit("vehicle.reset.cleared", "reset", "reset cleared held action and edges", tick,
             json{{"vehicle_id", handle.id}});
    }
    return true;
}

json spawnVehicle(const json& specArg, uint32_t tick, std::string* error)
{
    if (!specArg.is_object()) {
        if (error) *error = "spawn spec must be a table";
        return json();
    }
    const std::string tmpl = specArg.value("template", std::string("octane_rl"));
    glm::vec3 position(0.0f, 0.0f, 0.35f);
    if (specArg.contains("position") && !vec3FromJson(specArg.at("position"), position)) {
        if (error) *error = "invalid spawn position";
        return json();
    }
    float yawDegrees = specArg.value("yaw", 0.0f);
    if (specArg.contains("pose") && specArg.at("pose").is_object())
        yawDegrees = glm::degrees(numberOr(specArg.at("pose"), "yaw", 0.0f));
    uint32_t driverActorId = specArg.value("driver_actor_id", static_cast<uint32_t>(0));
    int teamIdx = specArg.value("team", std::string("blue")) == "orange" ? 1 : 0;
    uint32_t* nextId = nextEntityId();
    if (!nextId) {
        if (error) *error = "spawn requires authoritative server tick context";
        return json();
    }
    const uint32_t chassisNetworkId = (*nextId)++;
    const glm::mat4 transform =
        glm::translate(glm::mat4(1.0f), position) *
        glm::mat4_cast(glm::angleAxis(glm::radians(yawDegrees), glm::vec3(0.0f, 0.0f, 1.0f)));
    const uint32_t vehicleId = VehicleSystem::instance().spawnAuthoritative(
        tmpl, transform, chassisNetworkId, driverActorId);
    if (vehicleId == 0) {
        if (error) *error = "vehicle spawn failed (template or entity creation)";
        return json();
    }
    if (driverActorId != 0)
        serverGamemodeState().communityTeams[driverActorId] = teamIdx;
    emit("vehicle.spawned", std::to_string(vehicleId), "script spawned authoritative vehicle",
         tick, json{{"vehicle_id", vehicleId}, {"template", tmpl},
                    {"chassis_network_id", chassisNetworkId},
                    {"driver_actor_id", driverActorId}, {"team", teamName(teamIdx)}});
    return handleJson(vehicleId);
}

bool despawnVehicle(const json& handleArg, uint32_t tick, std::string* error)
{
    VehicleHandle handle;
    if (!resolveHandle(handleArg, &handle, error))
        return false;
    const bool ok = VehicleSystem::instance().despawn(handle.id);
    if (ok) {
        std::lock_guard<std::mutex> lock(gStateMutex);
        gVehicleTeamOverride.erase(handle.id);
        gLastAppliedHash.erase(handle.id);
        gLastAppliedTick.erase(handle.id);
        gLastSubmitBlocked.erase(handle.id);
        emit("vehicle.despawned", std::to_string(handle.id), "script despawned vehicle",
             tick, json{{"vehicle_id", handle.id}});
    } else if (error) {
        *error = "despawn failed";
    }
    return ok;
}

json observePads(uint32_t tick)
{
    const MapObjectiveConfig& map = MapConfigRegistry::instance().current();
    MimitaNet::ServerVehicleState* vs = nullptr;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        vs = gServerVehicleState;
    }
    json out = json::array();
    for (size_t i = 0; i < map.boostPads.size(); ++i) {
        const BoostPadConfig& pad = map.boostPads[i];
        uint32_t readyTick = 0;
        if (vs && i < vs->boostPadReadyTick.size())
            readyTick = vs->boostPadReadyTick[i];
        const uint32_t remaining = readyTick > tick ? readyTick - tick : 0;
        out.push_back(json{
            {"index", static_cast<int>(i)},
            {"position", json::array({pad.position.x, pad.position.y, pad.position.z})},
            {"active", pad.enabled && remaining == 0},
            {"time_left", static_cast<float>(remaining) / 60.0f},
            {"big", pad.kind == "big"},
        });
    }
    return out;
}

json observeBall(std::string* error)
{
    const PhysicalEntity* ball = ArenaBall::find();
    if (!ball) {
        if (error) *error = "arena ball does not exist";
        return json();
    }
    json out = json::object();
    out["position"] = vec3Json(glm::vec3(ball->transform[3]));
    out["velocity"] = vec3Json(ball->velocity);
    out["orientation"] = quatJson(ball->orientation);
    out["angular_velocity"] = vec3Json(ball->angularVelocity);
    out["last_touched_vehicle_network_id"] = ball->lastTouchedVehicleNetworkId;
    out["last_touch_tick"] = ball->lastTouchedTick;
    out["last_touch_height_m"] = ball->lastTouchedHeightM;
    GoalProposalState proposal;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        proposal = gGoalProposal;
    }
    out["goal_serial"] = proposal.serial;
    out["goal_id"] = proposal.goalId;
    out["goal_scoring_team"] = proposal.scoringTeam;
    out["goal_team"] = proposal.goalTeam;
    out["goal_tick"] = proposal.tick;
    out["goal_last_touch_network_id"] = proposal.lastTouchNetworkId;
    return out;
}

uint64_t recordGoalProposal(const std::string& goalId, int scoringTeam,
                            int goalTeam, uint32_t tick,
                            uint32_t lastTouchNetworkId)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    ++gGoalProposal.serial;
    gGoalProposal.goalId = goalId;
    gGoalProposal.scoringTeam = scoringTeam;
    gGoalProposal.goalTeam = goalTeam;
    gGoalProposal.tick = tick;
    gGoalProposal.lastTouchNetworkId = lastTouchNetworkId;
    return gGoalProposal.serial;
}

bool resetBall(const json& poseArg, uint32_t tick, std::string* error)
{
    PhysicalEntity* ball = ArenaBall::find();
    if (!ball) {
        if (error) *error = "arena ball does not exist";
        return false;
    }
    glm::vec3 position(0.0f);
    if (poseArg.is_object()) {
        const json& pos = poseArg.contains("position") ? poseArg.at("position") : poseArg;
        if (!vec3FromJson(pos, position)) {
            if (error) *error = "ball reset pose must provide {x,y,z}";
            return false;
        }
    } else if (!vec3FromJson(poseArg, position)) {
        if (error) *error = "ball reset pose must provide {x,y,z}";
        return false;
    }
    glm::vec3 resetVelocity(0.0f);
    if (poseArg.is_object() && poseArg.contains("velocity"))
        vec3FromJson(poseArg.at("velocity"), resetVelocity);
    ArenaBall::setState(*ball, position, resetVelocity, glm::vec3(0.0f));
    ball->lastTouchedVehicleNetworkId = 0;
    ball->lastTouchedTick = 0;
    ball->lastTouchedHeightM = 0.0f;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        if (gServerVehicleState)
            gServerVehicleState->arenaGoalInside.clear();
    }
    emit("ball.reset", "ball", "script reset ball pose", tick,
         json{{"position", vec3Json(position)}});
    return true;
}

bool setTeam(const json& targetArg, const std::string& team, uint32_t tick,
             std::string* error)
{
    const int teamIdx = teamFromName(team);
    if (teamIdx == -2) {
        if (error) *error = "team must be blue, orange or spectator";
        return false;
    }
    ServerGamemodeState& d = serverGamemodeState();
    std::string targetName;
    bool ok = false;
    if (targetArg.is_number_integer()) {
        const uint32_t actorId = static_cast<uint32_t>(targetArg.get<int64_t>());
        if (actorId != 0) {
            d.communityTeams[actorId] = teamIdx;
            d.stateBroadcastPending = true;
            targetName = std::to_string(actorId);
            ok = true;
        }
    } else if (targetArg.is_object()) {
        VehicleHandle handle;
        if (resolveHandle(targetArg, &handle, error)) {
            const int idx = teamIdx < 0 ? 0 : teamIdx;
            {
                std::lock_guard<std::mutex> lock(gStateMutex);
                gVehicleTeamOverride[handle.id] = idx;
            }
            d.stateBroadcastPending = true;
            targetName = "vehicle:" + std::to_string(handle.id);
            ok = true;
        }
    } else if (error) {
        *error = "team target must be an actor id or vehicle handle";
    }
    if (!ok) {
        emit("vehicle.match.roster_changed", "roster", error ? *error : "invalid target",
             tick, json{{"round", 0}, {"team", team}, {"actor_or_bot", targetName},
                        {"result", "rejected"}});
        return false;
    }
    emit("vehicle.match.roster_changed", "roster", "team-assigned", tick,
         json{{"round", 0}, {"team", team}, {"actor_or_bot", targetName},
              {"result", "ok"}});
    return true;
}

json roster(uint32_t tick)
{
    (void)tick;
    json blue = json::array();
    json orange = json::array();
    json spectators = json::array();
    const ServerGamemodeState& d = serverGamemodeState();
    for (const auto& entry : d.communityTeams) {
        if (entry.second == 0) blue.push_back(entry.first);
        else if (entry.second == 1) orange.push_back(entry.first);
        else spectators.push_back(entry.first);
    }
    return json{{"blue", blue}, {"orange", orange}, {"spectators", spectators}};
}

json getScore()
{
    const ServerGamemodeState& d = serverGamemodeState();
    return json{{"blue", d.communityTeamScore[0]}, {"orange", d.communityTeamScore[1]}};
}

bool setScore(int blue, int orange, uint32_t tick, std::string* error)
{
    if (blue < 0 || orange < 0) {
        if (error) *error = "scores must be non-negative";
        return false;
    }
    ServerGamemodeState& d = serverGamemodeState();
    d.communityTeamScore[0] = blue;
    d.communityTeamScore[1] = orange;
    d.scoreA = blue;
    d.scoreB = orange;
    d.stateBroadcastPending = true;
    emit("vehicle.score.set", "score", "script set score", tick,
         json{{"blue", blue}, {"orange", orange}});
    return true;
}

bool commitMode(const json& revisionArg, const json& stateArg, const json& eventsArg,
                uint32_t tick, std::string* error)
{
    if (!revisionArg.is_number_integer()) {
        if (error) *error = "revision must be an integer";
        return false;
    }
    const int64_t revision = revisionArg.get<int64_t>();
    const std::string stateText = stateArg.dump();
    if (stateText.size() > 16u * 1024u) {
        if (error) *error = "mode state exceeds 16 KiB";
        return false;
    }
    if (!eventsArg.is_array() || eventsArg.size() > 32) {
        if (error) *error = "events must be an array of at most 32 entries";
        return false;
    }
    for (const auto& event : eventsArg) {
        if (!event.is_object() || !event.contains("type") ||
            !event.at("type").is_string() ||
            (event.contains("fields") && !event.at("fields").is_object())) {
            if (error) *error = "each event must be {type:string, fields:table}";
            return false;
        }
    }
    std::vector<json> toEmit;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        if (revision != gMode.revision) {
            gMode.fault = "stale revision";
            if (error) *error = "stale revision";
            return false;
        }
        gMode.revision += 1;
        gMode.state = stateArg;
        gMode.fault.clear();
        // Mirror committed Lua match state into the generic replicated mode
        // state and HUD projection. Only the active Vehicle Match script owns
        // these fields; other scripts using mode.commit are unaffected.
        ServerGamemodeState& d = serverGamemodeState();
        if (d.matchMode == "vehicle_match" && stateArg.is_object() &&
            stateArg.contains("phase") && stateArg.at("phase").is_string()) {
            const std::string phase = stateArg.at("phase").get<std::string>();
            const int blue = stateArg.value("blue_score", 0);
            const int orange = stateArg.value("orange_score", 0);
            const int round = stateArg.value("round", 1);
            const float phaseTimer =
                stateArg.value("phase_timer_seconds", 0.0f);
            const bool overtime = stateArg.value("overtime", false);
            const float regulation = stateArg.value("regulation_seconds", 0.0f);
            const float overtimeSeconds =
                stateArg.value("overtime_seconds", 0.0f);
            const float announcementTimer =
                stateArg.value("announcement_timer", 0.0f);
            const std::string announcement =
                stateArg.value("announcement", std::string());
            const uint32_t epoch = stateArg.value("epoch", 0u);
            gModeHud.phase = phase;
            gModeHud.epoch = epoch;
            gModeHud.overtime = overtime;
            gModeHud.regulationSeconds = regulation;
            gModeHud.overtimeSeconds = overtimeSeconds;
            gModeHud.phaseTimerSeconds = phaseTimer;
            gModeHud.announcementTimer = announcementTimer;
            gModeHud.announcement = announcement;
            uint8_t mapped = MimitaNet::DUEL_PHASE_ACTIVE;
            if (phase == "INTERMISSION")
                mapped = MimitaNet::DUEL_PHASE_INTERMISSION;
            else if (phase == "KICKOFF")
                mapped = MimitaNet::DUEL_PHASE_COUNTDOWN;
            else if (phase == "GOAL_ANNOUNCEMENT")
                mapped = MimitaNet::DUEL_PHASE_GO;
            else if (phase == "ROUND_COMPLETE")
                mapped = MimitaNet::DUEL_PHASE_RESULTS;
            const bool changed =
                phase != gMode.lastPhase || blue != gMode.lastBlueScore ||
                orange != gMode.lastOrangeScore ||
                round != gMode.lastRound ||
                announcement != gMode.lastAnnouncement ||
                mapped != gMode.lastMappedPhase;
            if (changed) {
                gMode.lastPhase = phase;
                gMode.lastBlueScore = blue;
                gMode.lastOrangeScore = orange;
                gMode.lastRound = round;
                gMode.lastAnnouncement = announcement;
                gMode.lastMappedPhase = mapped;
                d.phase = mapped;
                d.communityTeamScore[0] = blue;
                d.communityTeamScore[1] = orange;
                d.scoreA = blue;
                d.scoreB = orange;
                d.roundNumber = static_cast<uint32_t>(std::max(0, round));
                d.roundVersion = epoch;
                d.matchOver = false;
                d.winnerTeam = -1;
                d.timeLimitSeconds = 300;
                d.countdownSeconds = 3.0f;
                d.goSeconds = 0.5f;
                ++d.stateVersion;
                d.stateBroadcastPending = true;
            }
            d.phaseTimer = phaseTimer;
            d.countdown = (phase == "KICKOFF") ? phaseTimer : 0.0f;
            d.countdownDeadlineMs = 0;
            d.currentServerTick = tick;
        }
        for (int i = 0; i < static_cast<int>(eventsArg.size()); ++i) {
            json event = eventsArg[i];
            json fields = event.contains("fields") && event.at("fields").is_object()
                ? event.at("fields") : json::object();
            fields["mode_instance"] = gMode.instance;
            fields["sequence"] = ++gMode.sequence;
            fields["revision"] = gMode.revision;
            toEmit.push_back(json{{"type", event.at("type").get<std::string>()},
                                  {"fields", fields}});
        }
    }
    for (const auto& event : toEmit)
        emit(event.at("type").get<std::string>().c_str(), "mode", "luau mode event", tick,
             event.at("fields"));
    return true;
}

json readMode()
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    json out = json::object();
    out["revision"] = gMode.revision;
    out["state"] = gMode.state;
    out["time_scale"] = gMatchTimeScale;
    out["soak_until_round"] = gSoakUntilRound;
    out["lab_setup"] = gLabSetup;
    if (!gMode.fault.empty())
        out["fault"] = gMode.fault;
    else
        out["fault"] = nullptr;
    return out;
}

void markModeFault(const std::string& reason)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    gMode.fault = reason;
}

void setMatchTimeScale(int scale)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    gMatchTimeScale = std::clamp(scale, 1, 1000);
}

void setSoakRounds(int rounds)
{
    const uint32_t current = serverGamemodeState().roundNumber;
    std::lock_guard<std::mutex> lock(gStateMutex);
    gSoakUntilRound = rounds > 0
        ? current + static_cast<uint32_t>(rounds) - 1
        : 0;
}

bool setLabSetup(const std::string& name, std::string* error)
{
    static const char* kAllowed[] = {
        "score_1v1", "score_2v2", "score_3v3",
        "save_1v1", "save_2v2", "save_3v3",
        "save_counter_1v1", "save_counter_2v2", "save_counter_3v3",
        "adapt_a", "adapt_b",
    };
    bool allowed = name.empty();
    for (const char* candidate : kAllowed)
        if (name == candidate)
            allowed = true;
    if (!allowed) {
        if (error) *error = "unknown lab setup preset";
        return false;
    }
    std::lock_guard<std::mutex> lock(gStateMutex);
    gLabSetup = name;
    return true;
}

json labSetupState()
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    return json{{"lab_setup", gLabSetup}};
}

int matchTimeScale()
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    return gMatchTimeScale;
}

json modeHud()
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    return json{
        {"phase", gModeHud.phase},
        {"epoch", gModeHud.epoch},
        {"overtime", gModeHud.overtime},
        {"regulation_seconds", gModeHud.regulationSeconds},
        {"overtime_seconds", gModeHud.overtimeSeconds},
        {"phase_timer_seconds", gModeHud.phaseTimerSeconds},
        {"announcement_timer", gModeHud.announcementTimer},
        {"announcement", gModeHud.announcement},
    };
}

json botConfig()
{
    initializeLaunchPreset();
    std::lock_guard<std::mutex> lock(gStateMutex);
    return json{
        {"auto", gBotLegacyAuto},
        {"preset", gLaunchPreset},
        {"wait_for_human", gPresetWaitForHuman},
        {"blue", {{"count", gBotTeam[0].count}, {"model", gBotTeam[0].model}}},
        {"orange", {{"count", gBotTeam[1].count}, {"model", gBotTeam[1].model}}},
    };
}

bool applyVehicleBotsCommand(const std::string& args, uint32_t tick, std::string* message)
{
    initializeLaunchPreset();
    std::istringstream stream(args);
    std::string first;
    stream >> first;
    auto reply = [&](bool ok, const std::string& text, const std::string& team,
                     const std::string& target) {
        if (message) *message = text;
        emitRosterChanged(team, target, ok ? "ok" : "rejected", tick,
                          json{{"reason", ok ? "ok" : text}});
        return ok;
    };
    if (first.empty()) {
        if (message) *message = "rejected: usage vehicle_bots blue|orange <n> [model] | clear";
        return false;
    }
    if (first == "clear") {
        std::lock_guard<std::mutex> lock(gStateMutex);
        gBotTeam[0].count = 0;
        gBotTeam[1].count = 0;
        gBotLegacyAuto = false;
        if (message) *message = "applied: vehicle_bots clear";
        emitRosterChanged("blue", "bots:0", "ok", tick, json{{"reason", "ok"}});
        emitRosterChanged("orange", "bots:0", "ok", tick, json{{"reason", "ok"}});
        return true;
    }
    const int teamIdx = first == "blue" ? 0 : (first == "orange" ? 1 : -1);
    if (teamIdx < 0)
        return reply(false, "rejected: team must be blue|orange", "", first);
    std::string countText;
    if (!(stream >> countText))
        return reply(false, "rejected: usage vehicle_bots blue|orange <n> [model]",
                     first, first);
    int count = -1;
    try {
        size_t used = 0;
        count = std::stoi(countText, &used);
        if (used != countText.size()) count = -1;
    } catch (...) {
        count = -1;
    }
    if (count < 0)
        return reply(false, "rejected: invalid bot count", first, countText);
    std::string model;
    stream >> model;
    std::string currentModel;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        currentModel = gBotTeam[teamIdx].model;
    }
    if (model.empty())
        model = currentModel;
    if (count == 0) {
        if (!model.empty() && model != currentModel) {
            ModelManifest manifest;
            std::string err;
            const std::string manifestPath = "config/models/" + model + ".json";
            if (!loadModelManifest(manifestPath, manifest, &err))
                return reply(false, "rejected: unknown model " + model, first, model);
        }
        {
            std::lock_guard<std::mutex> lock(gStateMutex);
            gBotTeam[teamIdx].count = 0;
            gBotTeam[teamIdx].model = model;
            gBotLegacyAuto = false;
        }
        std::string text = "applied: vehicle_bots " + first + " 0";
        if (message) *message = text;
        emitRosterChanged(first, "bots:0", "ok", tick, json{{"reason", "ok"}});
        return true;
    }
    ModelManifest manifest;
    std::string err;
    const std::string manifestPath = "config/models/" + model + ".json";
    if (!loadModelManifest(manifestPath, manifest, &err))
        return reply(false, "rejected: unknown model " + model, first, model);
    if (!repoFileExists("scripts/modes/whiskers_adapter.luau"))
        return reply(false, "rejected: vehicle AI Luau adapter script unavailable", first, model);
    if (!onnxRuntimeAvailable())
        return reply(false, "rejected: ONNX runtime unavailable for " + model, first, model);
    const std::string resolvedModel = resolveModelFile(manifestPath, manifest.modelFile);
    if (resolvedModel.empty())
        return reply(false, "rejected: model file unavailable for " + model, first, model);
    const auto& sizes = manifest.declaredTeamSizes;
    if (std::find(sizes.begin(), sizes.end(), count) == sizes.end()) {
        const int maxSupported = sizes.empty() ? 0 : *std::max_element(sizes.begin(), sizes.end());
        return reply(false, "rejected: model " + model + " supports team sizes up to " +
                     std::to_string(maxSupported) + " (got " + std::to_string(count) + ")",
                     first, model);
    }
    if (serverGamemodeState().matchMode == "vehicle_match") {
        const int maxSupported = sizes.empty() ? 0
            : *std::max_element(sizes.begin(), sizes.end());
        const int humans = humanCountOnTeam(teamIdx);
        if (humans + count > maxSupported) {
            return reply(false, "rejected: model " + model +
                " supports at most " + std::to_string(maxSupported) +
                " total participants per team (" + std::to_string(humans) +
                " human" + (humans == 1 ? "" : "s") + " + " +
                std::to_string(count) + " bot" + (count == 1 ? "" : "s") +
                " = " + std::to_string(humans + count) + ")",
                first, model);
        }
    }
    const int capacity = engineTeamCapacity();
    if (count > capacity)
        return reply(false, "rejected: engine team capacity is " + std::to_string(capacity),
                     first, model);
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        gBotTeam[teamIdx].count = count;
        gBotTeam[teamIdx].model = model;
        gBotLegacyAuto = false;
    }
    if (message)
        *message = "applied: vehicle_bots " + first + " " + std::to_string(count) +
                   " " + model;
    emitRosterChanged(first, "bots:" + std::to_string(count) + ":" + model, "ok", tick,
                      json{{"reason", "ok"}, {"count", count}, {"model", model}});
    return true;
}

bool setPlayerTeam(uint32_t actorId, const std::string& team, uint32_t tick,
                   std::string* message)
{
    initializeLaunchPreset();
    const int teamIdx = teamFromName(team);
    if (actorId == 0 || teamIdx == -2) {
        if (message) *message = "rejected: usage vehicle_team blue|orange|spectator";
        return false;
    }
    ServerGamemodeState& d = serverGamemodeState();
    if (teamIdx >= 0 && d.matchMode == "vehicle_match") {
        std::string model;
        int botCount = 0;
        bool legacyAuto = false;
        {
            std::lock_guard<std::mutex> lock(gStateMutex);
            model = gBotTeam[teamIdx].model;
            botCount = gBotTeam[teamIdx].count;
            legacyAuto = gBotLegacyAuto;
        }
        if (legacyAuto && teamIdx == 1)
            botCount = std::max(botCount, 1);
        if (botCount > 0) {
            ModelManifest manifest;
            std::string err;
            const std::string manifestPath = "config/models/" + model + ".json";
            int maxSupported = 0;
            if (loadModelManifest(manifestPath, manifest, &err) &&
                !manifest.declaredTeamSizes.empty()) {
                maxSupported = *std::max_element(manifest.declaredTeamSizes.begin(),
                                                 manifest.declaredTeamSizes.end());
            }
            const int humans = humanCountOnTeam(teamIdx, actorId) + 1;
            if (maxSupported > 0 && humans + botCount > maxSupported) {
                const std::string text =
                    "rejected: model " + model + " supports at most " +
                    std::to_string(maxSupported) +
                    " total participants per team (" + std::to_string(humans) +
                    " human" + (humans == 1 ? "" : "s") + " + " +
                    std::to_string(botCount) + " bot" +
                    (botCount == 1 ? "" : "s") + " = " +
                    std::to_string(humans + botCount) + ")";
                if (message) *message = text;
                emitRosterChanged(team, std::to_string(actorId), "rejected", tick,
                                  json{{"reason", text}});
                return false;
            }
        }
    }
    d.communityTeams[actorId] = teamIdx;
    d.stateBroadcastPending = true;
    if (message) *message = "applied: vehicle_team " + team;
    emitRosterChanged(team, std::to_string(actorId), "ok", tick,
                      json{{"reason", "ok"}});
    return true;
}

std::string vehicleRosterReport()
{
    initializeLaunchPreset();
    ServerPlayersMap* players = nullptr;
    BotTeamSetting teamBots[2];
    bool legacyAuto = true;
    {
        std::lock_guard<std::mutex> lock(gStateMutex);
        players = gServerPlayers;
        teamBots[0] = gBotTeam[0];
        teamBots[1] = gBotTeam[1];
        legacyAuto = gBotLegacyAuto;
    }
    ServerGamemodeState& d = serverGamemodeState();
    std::ostringstream out;
    auto appendTeam = [&](int teamIdx, const char* label) {
        const std::string teamKey = teamIdx == 0 ? "blue" : "orange";
        out << label << ":";
        int humans = 0;
        if (players) {
            for (const auto& entry : *players) {
                if (entry.first == 0)
                    continue;
                auto it = d.communityTeams.find(entry.first);
                const int assigned =
                    it == d.communityTeams.end() ? 0 : it->second;
                if (assigned != teamIdx)
                    continue;
                ++humans;
                const std::string& nm = entry.second.name;
                out << " " << (nm.empty() ? ("Player" + std::to_string(entry.first)) : nm)
                    << " [human team=" << teamKey << "] |";
            }
        }
        if (humans == 0)
            out << " 0 humans |";
        int botCount = teamBots[teamIdx].count;
        std::string model = teamBots[teamIdx].model;
        int slotBase = teamIdx == 0 ? 1000 : 2000;
        if (legacyAuto && teamIdx == 1) {
            botCount = std::max(botCount, 1);
            slotBase = 1000;
        }
        for (int slot = 1; slot <= botCount; ++slot) {
            const uint64_t ownerId = static_cast<uint64_t>(slotBase + slot);
            uint32_t vehicleId = 0;
            for (const VehicleState& vehicle : VehicleSystem::instance().vehicles()) {
                const VehicleControlOwner owner =
                    VehicleSystem::instance().controlOwnerForScript(vehicle.id);
                if (owner.kind == VehicleOwnerKind::Bot && owner.id == ownerId) {
                    vehicleId = vehicle.id;
                    break;
                }
            }
            const std::string labelName =
                (model == "whiskers_v5" ? "Whiskers V5" : model) + " " +
                (teamIdx == 0 ? "Blue" : "Orange") + " " + std::to_string(slot);
            out << " " << labelName << " [bot model=" << model
                << " team=" << teamKey << " owner=" << ownerId;
            if (vehicleId != 0)
                out << " v=" << vehicleId;
            out << "] |";
        }
        if (botCount == 0)
            out << " 0 bots\n";
        else
            out << "\n";
    };
    appendTeam(0, "BLUE");
    appendTeam(1, "ORANGE");
    out << "SPECTATORS:";
    int spectators = 0;
    if (players) {
        for (const auto& entry : *players) {
            if (entry.first == 0)
                continue;
            auto it = d.communityTeams.find(entry.first);
            if (it == d.communityTeams.end() || it->second >= 0)
                continue;
            ++spectators;
            const std::string& nm = entry.second.name;
            out << " " << (nm.empty() ? ("Player" + std::to_string(entry.first)) : nm)
                << " [human team=spectator]";
        }
    }
    if (spectators == 0)
        out << " 0";
    return out.str();
}

json announce(const std::string& text, double seconds, uint32_t tick)
{
    std::lock_guard<std::mutex> lock(gStateMutex);
    const uint64_t id = ++gAnnounceSerial;
    const double clamped = std::clamp(seconds, 0.0, 60.0);
    std::string trimmed = text.substr(0, 512);
    emit("vehicle.ui.announce", "announce", "HUD announcement queued", tick,
         json{{"event_id", id}, {"text", trimmed}, {"seconds", clamped}});
    return json{{"event_id", id}, {"text", trimmed}, {"seconds", clamped}};
}

bool setWorldLabels(const json& labelsArg, uint32_t tick, std::string* error)
{
    return WorldLabels::setServerLabels(labelsArg, tick, error);
}

} // namespace VehicleScriptCapabilities

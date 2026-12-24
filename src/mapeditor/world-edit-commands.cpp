// 2026-11-05
#include "mapeditor/world-edit-commands.h"

#include <cstdlib>
#include <chrono>
#include <exception>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "editor/creative-authoring.h"
#include "gamemode/map-edit-applier.h"
#include "gamemode/map-config.h"
#include "npc/npc-template-runtime.h"
#include "worldproject/world-edit-session.h"
#include "creative/creative-kernel.h"

namespace {

using namespace MimitaWorldProject;

WorldEditSession gSession;
uint64_t gNextOperationId = 1;
std::string gKernelProjectId;
bool gKernelActive = false;
uint64_t gKernelOpCounter = 1;

std::string nextKernelOpId(const char* prefix)
{
    const auto stamp = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    return std::string(prefix) + "-" + std::to_string(stamp) + "-" +
           std::to_string(gKernelOpCounter++);
}

MimitaWorldProject::WorldEditValue worldValueFromJson(const nlohmann::json& value)
{
    using namespace MimitaWorldProject;
    if (value.is_boolean()) return WorldEditValue::boolean(value.get<bool>());
    if (value.is_number_unsigned())
        return WorldEditValue::integer(static_cast<int64_t>(value.get<uint64_t>()));
    if (value.is_number_integer()) return WorldEditValue::integer(value.get<int64_t>());
    if (value.is_number_float()) return WorldEditValue::number(value.get<double>());
    if (value.is_string()) return WorldEditValue::text(value.get<std::string>());
    if (value.is_array() && value.size() == 3) {
        return WorldEditValue::vector(value[0].get<double>(),
                                      value[1].get<double>(),
                                      value[2].get<double>());
    }
    return WorldEditValue::text(value.dump());
}

void log(const std::string& message)
{
    Terminal::instance().addLog(message);
}

bool parseTarget(const std::string& text, WorldEditTargetKind& out)
{
    if (text == "entity") out = WorldEditTargetKind::Entity;
    else if (text == "block") out = WorldEditTargetKind::Block;
    else if (text == "vehicle") out = WorldEditTargetKind::Vehicle;
    else if (text == "bombsite" || text == "bomb_site") out = WorldEditTargetKind::BombSite;
    else if (text == "payload") out = WorldEditTargetKind::Payload;
    else if (text == "npc" || text == "npc_preset") out = WorldEditTargetKind::NpcPreset;
    else if (text == "zone" || text == "generation_zone") out = WorldEditTargetKind::GenerationZone;
    else if (text == "interaction") out = WorldEditTargetKind::Interaction;
    else if (text == "world") out = WorldEditTargetKind::World;
    else return false;
    return true;
}

bool parseCapability(const std::string& text, WorldEditCapability& out)
{
    if (text == "geometry") out = WorldEditCapability::Geometry;
    else if (text == "chunks") out = WorldEditCapability::Chunks;
    else if (text == "npcs") out = WorldEditCapability::Npcs;
    else if (text == "weapons") out = WorldEditCapability::Weapons;
    else if (text == "interactions") out = WorldEditCapability::Interactions;
    else if (text == "undo") out = WorldEditCapability::Undo;
    else if (text == "publish") out = WorldEditCapability::Publish;
    else if (text == "all") out = WorldEditCapability::All;
    else return false;
    return true;
}

WorldEditCapability defaultCapability(WorldEditTargetKind target)
{
    switch (target) {
    case WorldEditTargetKind::NpcPreset: return WorldEditCapability::Npcs;
    case WorldEditTargetKind::GenerationZone: return WorldEditCapability::Chunks;
    case WorldEditTargetKind::Interaction: return WorldEditCapability::Interactions;
    default: return WorldEditCapability::Geometry;
    }
}

bool parseValue(const std::string& type, const std::vector<std::string>& args,
                size_t first, WorldEditValue& out)
{
    try {
        if (type == "bool") {
            if (first >= args.size()) return false;
            out = WorldEditValue::boolean(args[first] == "1" || args[first] == "true");
            return true;
        }
        if (type == "int") {
            if (first >= args.size()) return false;
            out = WorldEditValue::integer(std::stoll(args[first]));
            return true;
        }
        if (type == "float") {
            if (first >= args.size()) return false;
            out = WorldEditValue::number(std::stod(args[first]));
            return true;
        }
        if (type == "vec3") {
            if (first + 2 >= args.size()) return false;
            out = WorldEditValue::vector(std::stod(args[first]),
                                         std::stod(args[first + 1]),
                                         std::stod(args[first + 2]));
            return true;
        }
        if (type == "string") {
            if (first >= args.size()) return false;
            std::string joined = args[first];
            for (size_t i = first + 1; i < args.size(); ++i)
                joined += " " + args[i];
            out = WorldEditValue::text(std::move(joined));
            return true;
        }
    } catch (const std::exception&) {
        return false;
    }
    return false;
}

nlohmann::json valueToJson(const WorldEditValue& value)
{
    switch (value.type) {
    case WorldEditValueType::Bool: return value.boolValue;
    case WorldEditValueType::Int: return value.intValue;
    case WorldEditValueType::Float: return value.floatValue;
    case WorldEditValueType::Vec3:
        return nlohmann::json::array({value.vec3Value.x, value.vec3Value.y,
                                      value.vec3Value.z});
    case WorldEditValueType::String: return value.stringValue;
    default: return nullptr;
    }
}

const char* valueTypeName(WorldEditValueType type)
{
    switch (type) {
    case WorldEditValueType::Bool: return "bool";
    case WorldEditValueType::Int: return "int";
    case WorldEditValueType::Float: return "float";
    case WorldEditValueType::Vec3: return "vec3";
    case WorldEditValueType::String: return "string";
    default: return "none";
    }
}

void logResult(const WorldEditResult& result, const std::string& action,
               const std::string& target, const std::string& objectId,
               uint16_t propertyId)
{
    nlohmann::json fields = {
        {"action", action},
        {"accepted", result.accepted},
        {"conflict", result.conflict},
        {"reason", result.reason},
        {"sequence", result.sequence},
        {"revision", result.revision},
        {"current_property_revision", result.currentPropertyRevision},
        {"target", target},
        {"object_id", objectId},
        {"property_id", propertyId},
    };
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World,
        result.accepted ? StructuredLevel::Important : StructuredLevel::Errors,
        result.accepted ? "world-edit.accepted"
                        : (result.conflict ? "world-edit.conflict"
                                           : "world-edit.rejected"),
        "world-edit", "host edit-session decision", 0, fields,
        __FILE__, __LINE__, __func__);
    log(std::string("[WORLDEDIT] ") + (result.accepted ? "accepted" :
        (result.conflict ? "conflict" : "rejected")) +
        " seq=" + std::to_string(result.sequence) +
        " rev=" + std::to_string(result.revision) +
        (result.reason.empty() ? std::string() : " reason=" + result.reason));
}

} // namespace

void registerWorldEditCommands()
{
    Terminal::instance().registerCommand({
        "worldedit",
        "Local host-authoritative world-edit session (trial/error validation)",
        "worldedit <begin <project> <version>|grant <account> <cap>|revoke <account> <cap>|set <account> <target> <id> <property> <type> <value...> [base=<rev>]|get <target> <id> <property>|undo <account> <seq>|ack <account> <seq>|replay <after>|snapshot|status>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                log("[WORLDEDIT] active=" + std::string(gSession.active() ? "1" : "0") +
                    " revision=" + std::to_string(gSession.revision()) +
                    " sequence=" + std::to_string(gSession.lastSequence()));
                return;
            }
            const std::string& command = args[0];

            if (command == "begin") {
                if (args.size() < 3) {
                    log("[WORLDEDIT] begin <project> <version>");
                    return;
                }
                gSession.begin(args[1], args[2], "local");
                gSession.setTargetExistsCallback(
                    [](WorldEditTargetKind target, const std::string& id) {
                        MapConfigRegistry& registry = MapConfigRegistry::instance();
                        switch (target) {
                        case WorldEditTargetKind::Entity:
                            return registry.findEntity(id) != nullptr;
                        case WorldEditTargetKind::Block:
                            return registry.findBlock(id) != nullptr;
                        case WorldEditTargetKind::Vehicle:
                            return registry.findVehicle(id) != nullptr;
                        case WorldEditTargetKind::BombSite:
                            return registry.findSite(id) != nullptr;
                        case WorldEditTargetKind::NpcPreset:
                            for (const auto& item : registry.npcPresets())
                                if (item.id == id) return true;
                            return false;
                        case WorldEditTargetKind::GenerationZone:
                            for (const auto& item : registry.generationZones())
                                if (item.id == id) return true;
                            return false;
                        case WorldEditTargetKind::Interaction:
                            for (const auto& item : registry.interactions())
                                if (item.id == id) return true;
                            return false;
                        default:
                            return true;
                        }
                    });
                {
                    auto& kernel = MimitaCreative::CreativeKernel::instance();
                    MimitaCreative::OperationResult kr;
                    if (kernel.projectExists(args[1])) {
                        kr = kernel.openProject(args[1], "main", "console", "local", "worldedit");
                    } else {
                        kr = kernel.createProject(args[1], "world", "local", args[2],
                                                  "console", "local", "worldedit");
                    }
                    if (kr.accepted) {
                        gKernelActive = true;
                        gKernelProjectId = args[1];
                    } else {
                        log("[WORLDEDIT] pipeline project rejected: " +
                            (kr.reason.empty() ? kr.reason_code : kr.reason));
                    }
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "world-edit.begin", args[1], "edit session began", 0,
                    {{"project", args[1]}, {"version", args[2]},
                     {"owner", "local"}, {"identity_mode", "local-unsigned"}},
                    __FILE__, __LINE__, __func__);
                log("[WORLDEDIT] session " + args[1] + " @" + args[2] +
                    " owner=local identity=local-unsigned");
                return;
            }

            if (command == "grant" || command == "revoke") {
                if (args.size() < 3) {
                    log("[WORLDEDIT] " + command + " <account> <capability>");
                    return;
                }
                WorldEditCapability capability;
                if (!parseCapability(args[2], capability)) {
                    log("[WORLDEDIT] unknown capability " + args[2]);
                    return;
                }
                if (command == "grant")
                    gSession.grantCapabilities(args[1], capability);
                else
                    gSession.revokeCapabilities(args[1], capability);
                log("[WORLDEDIT] " + command + " " + args[1] + " -> " +
                    std::to_string(static_cast<uint32_t>(
                        gSession.capabilities(args[1]))));
                return;
            }

            if (command == "set") {
                if (args.size() < 7) {
                    log("[WORLDEDIT] set <account> <target> <id> <property> <type> <value...> [base=<rev>]");
                    return;
                }
                WorldEditTargetKind target;
                if (!parseTarget(args[2], target)) {
                    log("[WORLDEDIT] unknown target " + args[2]);
                    return;
                }
                uint16_t propertyId = 0;
                try {
                    propertyId = static_cast<uint16_t>(std::stoul(args[4]));
                } catch (const std::exception&) {
                    log("[WORLDEDIT] property id must be a number");
                    return;
                }
                const std::string propertyName = args[4];

                size_t valueEnd = args.size();
                uint32_t baseRevision = 0;
                for (size_t i = 6; i < args.size(); ++i) {
                    if (args[i].rfind("base=", 0) == 0) {
                        try { baseRevision = static_cast<uint32_t>(std::stoul(args[i].substr(5))); }
                        catch (const std::exception&) {}
                        valueEnd = i;
                        break;
                    }
                }
                std::vector<std::string> valueArgs(args.begin() + 6,
                                                   args.begin() + valueEnd);
                WorldEditValue value;
                if (!parseValue(args[5], valueArgs, 0, value)) {
                    log("[WORLDEDIT] invalid value for type " + args[5]);
                    return;
                }

                WorldEditOperation operation;
                operation.opId = gNextOperationId++;
                operation.baseRevision = baseRevision;
                operation.capability = defaultCapability(target);
                operation.kind = WorldEditOpKind::Set;
                operation.target = target;
                operation.objectId = args[3];
                operation.propertyId = propertyId;
                operation.value = value;
                WorldEditValue previousValue;
                bool hasPrevious = false;
                readWorldEditProperty(operation, previousValue, hasPrevious);
                operation.hasPrevious = hasPrevious;
                operation.previousValue = previousValue;

                WorldEditResult result;
                if (gKernelActive) {
                    auto& kernel = MimitaCreative::CreativeKernel::instance();
                    const std::string objectKey = args[2] + ":" + args[3];
                    auto query = kernel.queryProject(gKernelProjectId, "main");
                    if (!query.found) {
                        log("[WORLDEDIT] pipeline project unavailable: " + query.error);
                        return;
                    }
                    bool exists = false;
                    try {
                        const auto state = nlohmann::json::parse(query.state_json);
                        const auto objectsIt = state.find("objects");
                        if (objectsIt != state.end() && objectsIt->is_object()) {
                            const auto objectIt = objectsIt->find(objectKey);
                            exists = objectIt != objectsIt->end() && objectIt->is_object() &&
                                     !objectIt->value("deleted", false);
                        }
                    } catch (...) {
                        exists = false;
                    }
                    std::uint64_t base = query.revision;
                    if (!exists) {
                        MimitaCreative::OperationRequest createRequest;
                        createRequest.operation_id = nextKernelOpId("worldedit-create");
                        createRequest.project_id = gKernelProjectId;
                        createRequest.branch_id = "main";
                        createRequest.operation_type = "create";
                        createRequest.author = args[1];
                        createRequest.client_id = "console";
                        createRequest.session_id = "worldedit";
                        createRequest.interface_name = "worldedit";
                        createRequest.base_revision = base;
                        createRequest.target_object_id = objectKey;
                        createRequest.args_json = nlohmann::json{
                            {"object_type", "world_object"},
                            {"properties", nlohmann::json::object()}}.dump();
                        const auto created = kernel.submit(createRequest);
                        if (!created.accepted) {
                            log("[WORLDEDIT] pipeline create rejected: " +
                                (created.reason.empty() ? created.reason_code : created.reason));
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::World,
                                created.conflict ? StructuredLevel::Important : StructuredLevel::Errors,
                                created.conflict ? "world-edit.conflict" : "world-edit.rejected",
                                args[3], "pipeline create rejected", 0,
                                {{"action", "set"}, {"reason", created.reason},
                                 {"reason_code", created.reason_code},
                                 {"conflict", created.conflict}, {"target", args[2]},
                                 {"object_id", args[3]}, {"property_id", propertyId}},
                                __FILE__, __LINE__, __func__);
                            return;
                        }
                        base = created.revision;
                    }
                    MimitaCreative::OperationRequest request;
                    request.operation_id = nextKernelOpId("worldedit-set");
                    request.project_id = gKernelProjectId;
                    request.branch_id = "main";
                    request.operation_type = "set";
                    request.author = args[1];
                    request.client_id = "console";
                    request.session_id = "worldedit";
                    request.interface_name = "worldedit";
                    request.base_revision = base;
                    request.target_object_id = objectKey;
                    request.target_property = "prop_" + std::to_string(propertyId);
                    request.args_json = nlohmann::json{
                        {"value", valueToJson(value)},
                        {"world_target", args[2]},
                        {"property_id", propertyId},
                        {"world_value_type", args[5]}}.dump();
                    const auto submitted = kernel.submit(request);
                    if (!submitted.accepted) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World,
                            submitted.conflict ? StructuredLevel::Important : StructuredLevel::Errors,
                            submitted.conflict ? "world-edit.conflict" : "world-edit.rejected",
                            args[3], "pipeline set rejected", 0,
                            {{"action", "set"}, {"reason", submitted.reason},
                             {"reason_code", submitted.reason_code},
                             {"conflict", submitted.conflict},
                             {"sequence", submitted.current_revision},
                             {"revision", submitted.current_revision},
                             {"target", args[2]}, {"object_id", args[3]},
                             {"property_id", propertyId}},
                            __FILE__, __LINE__, __func__);
                        log("[WORLDEDIT] pipeline rejected: " +
                            (submitted.reason.empty() ? submitted.reason_code : submitted.reason));
                        return;
                    }
                    result.accepted = true;
                    result.sequence = static_cast<uint32_t>(submitted.server_seq);
                    result.revision = static_cast<uint32_t>(submitted.revision);
                    result.currentPropertyRevision = gSession.propertyRevisionFor(
                        target, operation.objectId, propertyId);
                    operation.baseRevision = result.currentPropertyRevision;
                    WorldEditResult mirrored = gSession.submit(args[1], operation);
                    if (!mirrored.accepted)
                        gSession.setCapabilities(args[1], WorldEditCapability::All);
                    logResult(result, "set", args[2], args[3], propertyId);
                } else {
                    result = gSession.submit(args[1], operation);
                    logResult(result, "set", args[2], args[3], propertyId);
                }
                if (!result.accepted) return;

                std::string reason;
                if (!applyWorldEditOperation(operation, &reason)) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Errors,
                        "world-edit.apply-failed", args[3],
                        "accepted edit could not be applied", 0,
                        {{"reason", reason}, {"target", args[2]},
                         {"object_id", args[3]},
                         {"property_id", propertyId}},
                        __FILE__, __LINE__, __func__);
                    log("[WORLDEDIT] apply failed: " + reason);
                    return;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "world-edit.applied", args[3],
                    "host-accepted edit applied to map data", 0,
                    {{"action", "set"},
                     {"sequence", result.sequence},
                     {"revision", result.revision},
                     {"target", args[2]},
                     {"object_id", args[3]},
                     {"property_id", propertyId},
                     {"before_exists", operation.hasPrevious},
                     {"before_type", valueTypeName(operation.previousValue.type)},
                     {"before", valueToJson(operation.previousValue)},
                     {"after_type", valueTypeName(operation.value.type)},
                     {"after", valueToJson(operation.value)}},
                    __FILE__, __LINE__, __func__);
                log("[WORLDEDIT] applied " + args[2] + " " + args[3] +
                    " property=" + propertyName);
                return;
            }

            if (command == "get") {
                if (args.size() < 4) {
                    log("[WORLDEDIT] get <target> <id> <property>");
                    return;
                }
                WorldEditTargetKind target;
                if (!parseTarget(args[1], target)) {
                    log("[WORLDEDIT] unknown target " + args[1]);
                    return;
                }
                uint16_t propertyId = 0;
                try {
                    propertyId = static_cast<uint16_t>(std::stoul(args[3]));
                } catch (const std::exception&) {
                    log("[WORLDEDIT] property id must be a number");
                    return;
                }
                WorldEditOperation operation;
                operation.target = target;
                operation.objectId = args[2];
                operation.propertyId = propertyId;
                WorldEditValue value;
                bool exists = false;
                const bool supported = readWorldEditProperty(operation, value,
                                                             exists);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "world-edit.read", args[2],
                    "read current authored property", 0,
                    {{"target", args[1]}, {"object_id", args[2]},
                     {"property_id", propertyId}, {"supported", supported},
                     {"exists", exists}, {"type", valueTypeName(value.type)},
                     {"value", valueToJson(value)}},
                    __FILE__, __LINE__, __func__);
                log(std::string("[WORLDEDIT] get ") +
                    (exists ? "exists" : "missing") +
                    " type=" + valueTypeName(value.type) +
                    " value=" + valueToJson(value).dump());
                return;
            }

            if (command == "undo") {
                if (args.size() < 3) {
                    log("[WORLDEDIT] undo <account> <sequence>");
                    return;
                }
                uint32_t sequence = 0;
                try { sequence = static_cast<uint32_t>(std::stoul(args[2])); }
                catch (const std::exception&) {
                    log("[WORLDEDIT] invalid sequence");
                    return;
                }
                if (gKernelActive) {
                    auto& kernel = MimitaCreative::CreativeKernel::instance();
                    const auto undone = kernel.undo(gKernelProjectId, args[1], "main", "");
                    if (!undone.accepted) {
                        log("[WORLDEDIT] pipeline undo rejected: " +
                            (undone.reason.empty() ? undone.reason_code : undone.reason));
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Errors,
                            undone.conflict ? "world-edit.conflict" : "world-edit.rejected",
                            "world-edit", "pipeline undo rejected", 0,
                            {{"action", "undo"}, {"reason", undone.reason},
                             {"reason_code", undone.reason_code},
                             {"conflict", undone.conflict},
                             {"revision", undone.current_revision}},
                            __FILE__, __LINE__, __func__);
                        return;
                    }
                    const auto historyQuery = kernel.queryProject(
                        gKernelProjectId, "main", true);
                    bool appliedMap = false;
                    try {
                        const auto history = nlohmann::json::parse(historyQuery.history_json);
                        const auto state = nlohmann::json::parse(historyQuery.state_json);
                        std::string targetOperationId;
                        if (history.is_array()) {
                            for (auto it = history.rbegin(); it != history.rend(); ++it) {
                                if (it->is_object() &&
                                    it->value("operation_type", std::string()) == "undo") {
                                    targetOperationId = it->value("target_operation_id", std::string());
                                    break;
                                }
                            }
                        }
                        nlohmann::json targetOp;
                        if (history.is_array()) {
                            for (const auto& item : history) {
                                if (item.is_object() &&
                                    item.value("operation_id", std::string()) == targetOperationId) {
                                    targetOp = item;
                                    break;
                                }
                            }
                        }
                        if (targetOp.is_object() && targetOp.contains("args")) {
                            const auto& opArgs = targetOp["args"];
                            const std::string worldTarget = opArgs.value("world_target", std::string());
                            const std::uint16_t pid = static_cast<std::uint16_t>(
                                opArgs.value("property_id", 0));
                            std::string objectKey = targetOp.value("target_object_id", std::string());
                            const std::size_t colon = objectKey.find(':');
                            const std::string mapObjectId = colon == std::string::npos
                                ? objectKey : objectKey.substr(colon + 1);
                            WorldEditTargetKind mappedTarget;
                            if (parseTarget(worldTarget, mappedTarget) &&
                                state.contains("objects") && state["objects"].is_object() &&
                                state["objects"].contains(objectKey)) {
                                const auto& props = state["objects"][objectKey].value(
                                    "properties", nlohmann::json::object());
                                const std::string propKey = "prop_" + std::to_string(pid);
                                if (props.contains(propKey)) {
                                    WorldEditOperation inverse;
                                    inverse.kind = WorldEditOpKind::Set;
                                    inverse.target = mappedTarget;
                                    inverse.objectId = mapObjectId;
                                    inverse.propertyId = pid;
                                    inverse.value = worldValueFromJson(props[propKey]);
                                    std::string reason;
                                    appliedMap = applyWorldEditOperation(inverse, &reason);
                                    if (appliedMap) {
                                        StructuredLogger::instance().writeEvent(
                                            StructuredCategory::World,
                                            StructuredLevel::Important,
                                            "world-edit.applied", mapObjectId,
                                            "host-accepted undo applied to map data", 0,
                                            {{"action", "undo"},
                                             {"sequence", undone.server_seq},
                                             {"revision", undone.revision},
                                             {"target", worldTarget},
                                             {"object_id", mapObjectId},
                                             {"property_id", pid},
                                             {"after_type", valueTypeName(inverse.value.type)},
                                             {"after", valueToJson(inverse.value)}},
                                            __FILE__, __LINE__, __func__);
                                    }
                                }
                            }
                        }
                    } catch (...) {
                        appliedMap = false;
                    }
                    WorldEditResult result;
                    result.accepted = true;
                    result.sequence = static_cast<uint32_t>(undone.server_seq);
                    result.revision = static_cast<uint32_t>(undone.revision);
                    logResult(result, appliedMap ? "undo" : "undo-kernel-only", "", "", 0);
                    return;
                }
                const WorldEditResult result = gSession.submitUndo(args[1], sequence);
                logResult(result, "undo", "", "", 0);
                if (!result.accepted) return;

                WorldEditAccepted accepted;
                if (gSession.acceptedBySequence(result.sequence, accepted)) {
                    WorldEditOperation inverse;
                    inverse.kind = accepted.kind;
                    inverse.target = accepted.target;
                    inverse.objectId = accepted.objectId;
                    inverse.propertyId = accepted.propertyId;
                    inverse.value = accepted.value;
                    std::string reason;
                    if (!applyWorldEditOperation(inverse, &reason)) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Errors,
                            "world-edit.apply-failed", accepted.objectId,
                            "accepted undo could not be applied", 0,
                            {{"reason", reason}, {"sequence", result.sequence},
                             {"target", static_cast<int>(accepted.target)},
                             {"object_id", accepted.objectId},
                             {"property_id", accepted.propertyId}},
                            __FILE__, __LINE__, __func__);
                        log("[WORLDEDIT] undo apply failed: " + reason);
                    } else {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Important,
                            "world-edit.applied", accepted.objectId,
                            "host-accepted undo applied to map data", 0,
                            {{"action", "undo"},
                             {"sequence", result.sequence},
                             {"revision", result.revision},
                             {"target", static_cast<int>(accepted.target)},
                             {"object_id", accepted.objectId},
                             {"property_id", accepted.propertyId},
                             {"before_type", valueTypeName(accepted.previousValue.type)},
                             {"before", valueToJson(accepted.previousValue)},
                             {"after_type", valueTypeName(accepted.value.type)},
                             {"after", valueToJson(accepted.value)}},
                            __FILE__, __LINE__, __func__);
                    }
                }
                return;
            }

            if (command == "ack") {
                if (args.size() < 3) {
                    log("[WORLDEDIT] ack <account> <sequence>");
                    return;
                }
                try {
                    const uint32_t sequence = static_cast<uint32_t>(std::stoul(args[2]));
                    log(std::string("[WORLDEDIT] ack ") +
                        (gSession.acknowledge(args[1], sequence) ? "ok" : "rejected") +
                        " last=" + std::to_string(gSession.acknowledged(args[1])));
                } catch (const std::exception&) {
                    log("[WORLDEDIT] invalid sequence");
                }
                return;
            }

            if (command == "replay") {
                const uint32_t after = args.size() >= 2
                    ? static_cast<uint32_t>(std::stoul(args[1])) : 0;
                std::vector<WorldEditAccepted> accepted;
                const bool retained = gSession.replay("local", after, accepted);
                log(std::string("[WORLDEDIT] replay ") +
                    (retained ? "retained" : "snapshot-required") +
                    " count=" + std::to_string(accepted.size()));
                return;
            }

            if (command == "snapshot") {
                WorldEditSnapshot snapshot;
                gSession.snapshot(snapshot);
                log("[WORLDEDIT] snapshot seq=" +
                    std::to_string(snapshot.lastSequence) +
                    " rev=" + std::to_string(snapshot.revision) +
                    " properties=" + std::to_string(snapshot.properties.size()) +
                    " hash=" + snapshot.stateHash.substr(0, 16));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "world-edit.snapshot", "world-edit",
                    "authoritative snapshot built", 0,
                    {{"sequence", snapshot.lastSequence},
                     {"revision", snapshot.revision},
                     {"properties", snapshot.properties.size()},
                     {"hash", snapshot.stateHash}},
                    __FILE__, __LINE__, __func__);
                return;
            }

            if (command == "status") {
                log("[WORLDEDIT] active=" + std::string(gSession.active() ? "1" : "0") +
                    " project=" + gSession.projectId() +
                    " version=" + gSession.projectVersion() +
                    " revision=" + std::to_string(gSession.revision()) +
                    " sequence=" + std::to_string(gSession.lastSequence()) +
                    " log=" + std::to_string(gSession.logSize()));
                return;
            }

            log("[WORLDEDIT] unknown command: " + command);
        }
    });

    // R-NPC-TEMPLATE-UPDATE-01: authored NPC templates are map-config
    // NpcPresets. This command creates/updates them on the live map document and
    // publishes the new revision to the runtime mirror for existing/new spawns.
    Terminal::instance().registerCommand({
        "npc_template",
        "Author or update a reusable NPC template (map NpcPreset)",
        "npc_template <create <id> <role_id> [avatar] [animation]|set <id> <role_id|appearance|animation|movement_profile|weapon_set|update_mode|enabled> <value...>|list|show <id>>",
        [](const std::vector<std::string>& args) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            if (args.empty() || args[0] == "list") {
                for (const NpcPreset& preset : registry.npcPresets()) {
                    log("[NPC_TEMPLATE] id=" + preset.id +
                        " role=" + preset.roleId +
                        " avatar=" + preset.appearance +
                        " animation=" + preset.animation +
                        " mode=" + preset.updateMode +
                        " revision=" + std::to_string(preset.revision) +
                        " enabled=" + (preset.enabled ? "1" : "0"));
                }
                if (registry.npcPresets().empty())
                    log("[NPC_TEMPLATE] no templates in current map");
                return;
            }
            if (args[0] == "show" && args.size() >= 2) {
                for (const NpcPreset& preset : registry.npcPresets()) {
                    if (preset.id != args[1]) continue;
                    log("[NPC_TEMPLATE] " + nlohmann::json{
                        {"id", preset.id}, {"role_id", preset.roleId},
                        {"movement_profile", preset.movementProfile},
                        {"weapon_set", preset.weaponSet},
                        {"appearance", preset.appearance},
                        {"animation", preset.animation},
                        {"update_mode", preset.updateMode},
                        {"revision", preset.revision},
                        {"enabled", preset.enabled}}.dump());
                    return;
                }
                log("[NPC_TEMPLATE] missing " + args[1]);
                return;
            }
            if (args[0] == "create") {
                if (args.size() < 3) {
                    log("[NPC_TEMPLATE] create <id> <role_id> [avatar] [animation]");
                    return;
                }
                const std::string& id = args[1];
                for (const NpcPreset& existing : registry.npcPresets()) {
                    if (existing.id == id) {
                        log("[NPC_TEMPLATE] already exists: " + id);
                        return;
                    }
                }
                NpcPreset preset;
                preset.id = id;
                preset.roleId = args[2];
                preset.appearance = args.size() >= 4 ? args[3] : std::string();
                preset.animation = args.size() >= 5 ? args[4] : std::string();
                preset.revision = 1;
                preset.updateMode = "future";
                preset.enabled = true;
                registry.npcPresetsMutable().push_back(preset);
                registry.markChanged();
                MimitaNpcTemplate::upsertTemplate(preset);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "npc.template.created", id,
                    "authored NPC template created in the current map document", 0,
                    {{"template", preset.id}, {"role_id", preset.roleId},
                     {"avatar", preset.appearance},
                     {"animation", preset.animation},
                     {"update_mode", preset.updateMode},
                     {"revision", preset.revision}},
                    __FILE__, __LINE__, __func__);
                log("[NPC_TEMPLATE] created " + id + " rev=1 mode=future");
                return;
            }
            if (args[0] == "set") {
                if (args.size() < 4) {
                    log("[NPC_TEMPLATE] set <id> <property> <value...>");
                    return;
                }
                NpcPreset* preset = nullptr;
                for (NpcPreset& candidate : registry.npcPresetsMutable()) {
                    if (candidate.id == args[1]) { preset = &candidate; break; }
                }
                if (!preset) {
                    log("[NPC_TEMPLATE] missing " + args[1]);
                    return;
                }
                std::string value = args[3];
                for (std::size_t i = 4; i < args.size(); ++i)
                    value += " " + args[i];
                const std::string property = args[2];
                const NpcPreset before = *preset;
                if (property == "role_id") preset->roleId = value;
                else if (property == "appearance") preset->appearance = value;
                else if (property == "animation") preset->animation = value;
                else if (property == "movement_profile") preset->movementProfile = value;
                else if (property == "weapon_set") preset->weaponSet = value;
                else if (property == "update_mode") {
                    if (value != "existing" && value != "future") {
                        log("[NPC_TEMPLATE] update_mode must be existing or future");
                        return;
                    }
                    preset->updateMode = value;
                } else if (property == "enabled") {
                    preset->enabled = value == "1" || value == "true";
                } else {
                    log("[NPC_TEMPLATE] unknown property " + property);
                    return;
                }
                preset->revision = std::max(1, preset->revision) + 1;
                registry.markChanged();
                MimitaNpcTemplate::upsertTemplate(*preset);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "npc.template.updated", preset->id,
                    "authored NPC template revision updated", 0,
                    {{"template", preset->id}, {"property", property},
                     {"value", value}, {"update_mode", preset->updateMode},
                     {"from_revision", before.revision},
                     {"revision", preset->revision}},
                    __FILE__, __LINE__, __func__);
                log("[NPC_TEMPLATE] updated " + preset->id + " " + property +
                    "=" + value + " rev=" + std::to_string(preset->revision) +
                    " mode=" + preset->updateMode);
                return;
            }
            log("[NPC_TEMPLATE] unknown command " + args[0]);
        }
    });

    // R-EDITOR-AGENT-01 / R-MAP-EDITOR-PATH-01: terminal facade over the same
    // `editor` request owner. It builds a JSON request and calls the shared
    // bridge directly (no duplicate state or dispatch) so object path
    // selection, inspection, property edits and folder requests match GUI and
    // Luau callers.
    Terminal::instance().registerCommand({
        "object",
        "Shared MapEditor object path/selection/property/folder terminal facade",
        "object selection | select <path|id> [additive 0|1] | inspect <path|id> | rename <path|id> <name...> | delete <path|id> | set <path|id> <enabled|visible|collision|anchored|name> <value...> | folder_create <name...> [members=<p1,p2>] [parent=<folder>] | folder_move <folder> <parent|root> | reparent_folder <folder> <parent|root> | move_to_folder <path|id> <folder|root>",
        [](const std::vector<std::string>& args) {
            if (args.empty() || args[0] == "help") {
                log("[OBJECT] object selection | select <path|id> [additive 0|1]");
                log("[OBJECT] object inspect <path|id> | rename <path|id> <name...> | delete <path|id>");
                log("[OBJECT] object set <path|id> <enabled|visible|collision|anchored|name> <value...>");
                log("[OBJECT] object folder_create <name...> [members=<p1,p2>] [parent=<folder>]");
                log("[OBJECT] object move_to_folder <path|id> <folder|root> | folder_move <folder> <parent|root> | reparent_folder <folder> <parent|root>");
                return;
            }
            const std::string& sub = args[0];
            nlohmann::json request = {{"request_id", nextKernelOpId("object")}};
            auto requireTarget = [&](size_t index) -> bool {
                if (index < args.size() && !args[index].empty()) return true;
                log("[OBJECT] " + sub + " requires a path or id");
                return false;
            };
            if (sub == "selection") {
                request["op"] = "world.selection";
            } else if (sub == "select") {
                if (!requireTarget(1)) return;
                request["op"] = "world.select";
                request["id"] = args[1];
                if (args.size() >= 3)
                    request["additive"] =
                        args[2] == "1" || args[2] == "true" || args[2] == "on";
            } else if (sub == "inspect") {
                if (!requireTarget(1)) return;
                request["op"] = "world.inspect";
                request["id"] = args[1];
            } else if (sub == "rename") {
                if (!requireTarget(1)) return;
                if (args.size() < 3) {
                    log("[OBJECT] object rename <path|id> <name...>");
                    return;
                }
                std::string name = args[2];
                for (size_t i = 3; i < args.size(); ++i) name += " " + args[i];
                request["op"] = "world.rename";
                request["id"] = args[1];
                request["name"] = name;
            } else if (sub == "delete") {
                if (!requireTarget(1)) return;
                request["op"] = "world.delete";
                request["id"] = args[1];
            } else if (sub == "set") {
                if (!requireTarget(1)) return;
                if (args.size() < 4) {
                    log("[OBJECT] object set <path|id> <enabled|visible|collision|anchored|name> <value...>");
                    return;
                }
                std::string value = args[3];
                for (size_t i = 4; i < args.size(); ++i) value += " " + args[i];
                request["op"] = "world.set_property";
                request["id"] = args[1];
                request["property"] = args[2];
                request["value"] = value;
            } else if (sub == "folder_create") {
                request["op"] = "world.folder_create";
                std::string name;
                std::string parent;
                nlohmann::json members = nlohmann::json::array();
                for (size_t i = 1; i < args.size(); ++i) {
                    if (args[i].rfind("parent=", 0) == 0) {
                        parent = args[i].substr(7);
                    } else if (args[i].rfind("members=", 0) == 0) {
                        const std::string list = args[i].substr(8);
                        size_t start = 0;
                        while (start <= list.size()) {
                            const size_t comma = list.find(',', start);
                            const std::string item = list.substr(
                                start, comma == std::string::npos
                                           ? std::string::npos
                                           : comma - start);
                            if (!item.empty()) members.push_back(item);
                            if (comma == std::string::npos) break;
                            start = comma + 1;
                        }
                    } else {
                        if (!name.empty()) name += " ";
                        name += args[i];
                    }
                }
                if (!name.empty()) request["name"] = name;
                if (!parent.empty()) request["parent"] = parent;
                if (!members.empty()) request["members"] = members;
            } else if (sub == "move_to_folder") {
                if (!requireTarget(1)) return;
                if (args.size() < 3) {
                    log("[OBJECT] object move_to_folder <path|id> <folder|root>");
                    return;
                }
                request["op"] = "world.move_to_folder";
                request["id"] = args[1];
                request["folder"] = args[2];
            } else if (sub == "folder_move" || sub == "reparent_folder") {
                if (!requireTarget(1)) return;
                if (args.size() < 3) {
                    log("[OBJECT] object folder_move <folder> <parent|root>");
                    return;
                }
                request["op"] = sub == "folder_move" ? "world.folder_move"
                                                     : "world.reparent_folder";
                request["id"] = args[1];
                request["parent"] = args[2];
            } else {
                log("[OBJECT] unknown action " + sub + " (try object help)");
                return;
            }
            MimitaEditor::invokeEditorRequest(request.dump());
        },
        "2026-12-23",
        CommandCategory::Editor
    });
}

// 2026-12-20
// R-EDITOR-AGENT-01/02/03: one command/request owner for external agents and
// the in-game command surface. It never edits files directly: buffer edits go
// through LuauCodeEditor, world edits through MapEditor/MapConfigRegistry, and
// physics through PhysicalEntitySystem/ConstraintSystem.
#include "editor/creative-authoring.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "editor/authored-physics-preview.h"
#include "gamemode/map-config.h"
#include "luau/luau-code-editor.h"
#include "mapeditor/map-editor.h"
#include "mapeditor/map-editor-projects.h"
#include "physics/constraints/constraint-system.h"
#include "physics/physical-entity.h"
#include "worldproject/world-project-sha256.h"
#include "worldproject/world-project-store.h"

namespace MimitaEditor {
namespace {

using json = nlohmann::json;

std::string gLastEditorResultJson;

} // namespace

std::string lastEditorResultJson()
{
    return gLastEditorResultJson;
}

namespace {

json vec3Json(const glm::vec3& value)
{
    return json::array({value.x, value.y, value.z});
}

bool readVec3(const json& value, glm::vec3& out)
{
    if (!value.is_array() || value.size() < 3)
        return false;
    if (!value[0].is_number() || !value[1].is_number() ||
        !value[2].is_number())
        return false;
    out = glm::vec3(value[0].get<float>(), value[1].get<float>(),
                    value[2].get<float>());
    return std::isfinite(out.x) && std::isfinite(out.y) &&
           std::isfinite(out.z);
}

json blockJson(const AuthoredBlock& block)
{
    return json{{"kind", "block"}, {"id", block.id}, {"name", block.name},
                {"shape", block.shape},
                {"position", vec3Json(block.position)},
                {"size", vec3Json(block.size)},
                {"anchored", block.anchored}, {"density", block.density},
                {"friction", block.friction},
                {"restitution", block.restitution},
                {"mass", block.massOverride},
                {"enabled", block.enabled}, {"visible", block.visible}};
}

json ropeJson(const AuthoredRope& rope)
{
    return json{{"kind", "rope"}, {"id", rope.id}, {"name", rope.name},
                {"from", rope.from}, {"to", rope.to},
                {"length", rope.length}, {"enabled", rope.enabled}};
}

json attachmentJson(const MapAttachment& attachment)
{
    return json{{"kind", "attachment"}, {"id", attachment.id},
                {"name", attachment.name}, {"type", attachment.type},
                {"parent_kind", attachment.parentKind},
                {"parent_id", attachment.parentId},
                {"position", vec3Json(attachment.localPosition)},
                {"rotation", vec3Json(attachment.localRotation)},
                {"scale", vec3Json(attachment.localScale)},
                {"value", attachment.value}};
}

json bufferJson(const LuauCodeEditor::BufferState& state, bool includeSource)
{
    json result{{"open", state.open},
                {"project_id", state.projectId},
                {"script_id", state.scriptId},
                {"path", state.path},
                {"source_hash", state.sourceHash},
                {"saved_source_hash", state.savedSourceHash},
                {"project_revision", state.projectRevision},
                {"buffer_revision", state.revision},
                {"dirty", state.dirty},
                {"cursor", state.cursor},
                {"selection", state.selection}};
    if (includeSource)
        result["source"] = state.source;
    return result;
}

void emitEvent(const char* event, const std::string& requestId,
               const std::string& reason, const json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, event,
        requestId, reason, 0, fields, __FILE__, __LINE__, __FUNCTION__);
}

json discoveryResult()
{
    return json{
        {"schema_version", 1},
        {"context", "editor"},
        {"capabilities", json::array({"editor.buffer", "editor.world",
                                      "editor.project"})},
        {"units", {{"position", "metres"}, {"length", "metres"},
                   {"density", "kg/m^3"}}},
        {"operations", json::array({
            json{{"op", "discover"}, {"capability", ""},
                 {"description", "Return this command schema list"}},
            json{{"op", "buffer.get"}, {"capability", "editor.buffer"},
                 {"description", "Read the open visible Luau buffer, revision and content hash"},
                 {"args", {{"include_source", "bool (default true)"}}}},
            json{{"op", "buffer.replace"}, {"capability", "editor.buffer"},
                 {"description", "Revision-checked replacement of full text or range"},
                 {"args", {{"expected_revision", "string"}, {"expected_hash", "sha256"},
                           {"text", "string"}, {"range_start", "int optional"},
                           {"range_end", "int optional"}}}},
            json{{"op", "buffer.undo"}, {"capability", "editor.buffer"}},
            json{{"op", "buffer.redo"}, {"capability", "editor.buffer"}},
            json{{"op", "buffer.save"}, {"capability", "editor.buffer"},
                 {"description", "Save the open project script buffer through WorldProjectStore"}},
            json{{"op", "world.create"}, {"capability", "editor.world"},
                 {"description", "Create an authored block/sphere with stable id"},
                 {"args", {{"id", "string"}, {"shape", "box|sphere"},
                           {"position", "vec3 metres"}, {"size", "vec3 metres"},
                           {"anchored", "bool"}, {"density", "kg/m^3"},
                           {"name", "string optional"}, {"color", "vec4 optional"}}}},
            json{{"op", "world.connect"}, {"capability", "editor.world"},
                 {"description", "Create a physical rope constraint between two block ids"},
                 {"args", {{"id", "string"}, {"from", "block id"}, {"to", "block id"},
                           {"length", "metres > 0"}}}},
            json{{"op", "world.inspect"}, {"capability", "editor.world"},
                 {"args", {{"id", "block, attachment, child or rope id"}}}},
            json{{"op", "world.list"}, {"capability", "editor.world"}},
            json{{"op", "world.create_child"}, {"capability", "editor.world"},
                 {"description", "Create an Attachment, valued child, GUI object or Script under a parent"},
                 {"args", {{"parent_kind", "block|attachment"}, {"parent_id", "string"},
                           {"type", "Attachment|Tag|BoolValue|IntValue|StringValue|ScreenGui|Frame|Label|Button|Script"},
                           {"id", "string optional"}, {"position", "vec3 metres"},
                           {"value", "string optional"}}}},
            json{{"op", "world.transform"}, {"capability", "editor.world"},
                 {"args", {{"id", "string"}, {"position", "vec3 metres"},
                           {"rotation", "vec3 degrees optional"}, {"scale", "vec3 optional"}}}},
            json{{"op", "world.parent"}, {"capability", "editor.world"},
                 {"args", {{"id", "child id"}, {"parent_kind", "block|attachment"},
                           {"parent_id", "string"}}}},
            json{{"op", "world.unparent"}, {"capability", "editor.world"},
                 {"args", {{"id", "child id"}}}},
            json{{"op", "world.rope_set"}, {"capability", "editor.world"},
                 {"args", {{"id", "rope id"}, {"from", "attachment id"},
                           {"to", "attachment id"}, {"length", "metres > 0"}}}},
            json{{"op", "world.material_set"}, {"capability", "editor.world"},
                 {"args", {{"id", "block id"}, {"field", "density|mass|friction|restitution"},
                           {"value", "number"}}}},
            json{{"op", "world.anchor"}, {"capability", "editor.world"},
                 {"args", {{"id", "block id"}, {"anchored", "bool"}}}},
            json{{"op", "simulation.play"}, {"capability", "editor.world"}},
            json{{"op", "simulation.pause"}, {"capability", "editor.world"}},
            json{{"op", "simulation.inspect"}, {"capability", "editor.world"}},
            json{{"op", "world.undo"}, {"capability", "editor.world"}},
            json{{"op", "world.redo"}, {"capability", "editor.world"}},
            json{{"op", "project.save"}, {"capability", "editor.project"}},
            json{{"op", "project.open"}, {"capability", "editor.project"},
                 {"args", {{"project_id", "string"}, {"version", "string optional"}}}},
            json{{"op", "evidence.read"}, {"capability", "editor.project"},
                 {"args", {{"limit", "int default 50"}, {"event", "substring filter optional"}}}}
        })},
        {"example",
         "editor {\"op\":\"world.create\",\"id\":\"anchor\",\"shape\":\"sphere\",\"position\":[0,20,0],\"size\":[2,2,2],\"anchored\":true}"}
    };
}

bool hasCapability(const json& request, const std::string& required,
                   std::string& reason)
{
    if (required.empty() || !request.contains("capabilities"))
        return true; // local terminal default grant
    if (!request["capabilities"].is_array()) {
        reason = "invalid_capability_grant";
        return false;
    }
    for (const auto& item : request["capabilities"]) {
        if (item.is_string() && item.get<std::string>() == required)
            return true;
    }
    reason = "capability_not_granted";
    return false;
}

std::string requestProjectId(const json& request)
{
    if (request.contains("project_id") && request["project_id"].is_string())
        return request["project_id"].get<std::string>();
    return {};
}

bool validateProject(const json& request, std::string& error)
{
    const std::string requested = requestProjectId(request);
    const std::string current = currentWorldProjectId();
    if (!requested.empty() && !current.empty() && requested != current) {
        error = "wrong_project";
        return false;
    }
    if (!requested.empty() && current.empty()) {
        error = "no_project_open";
        return false;
    }
    return true;
}

struct AuthoredRuntimeState
{
    std::string signature;
    std::string mapId;
    std::string projectId;
    std::vector<std::uint32_t> constraints;
    std::vector<std::uint32_t> entities;
    std::unordered_map<std::string, std::uint32_t> blockEntities;
    std::uint32_t resyncTick = 0;
    std::uint32_t sampleCount = 0;
    std::uint32_t generation = 0;
};

AuthoredRuntimeState& runtimeState()
{
    static AuthoredRuntimeState state;
    return state;
}

void clearRuntime(AuthoredRuntimeState& state)
{
    for (std::uint32_t id : state.constraints)
        ConstraintSystem::instance().remove(id);
    for (std::uint32_t id : state.entities)
        PhysicalEntitySystem::instance().remove(id);
    state.constraints.clear();
    state.entities.clear();
    state.blockEntities.clear();
}

static bool authoredPointLocalOffset(const MapConfigRegistry& registry,
                                     const std::string& id,
                                     const std::string& blockId,
                                     glm::vec3& out)
{
    if (registry.findBlock(id)) {
        if (id != blockId) return false;
        out = glm::vec3(0.0f);
        return true;
    }
    for (const MapAttachment& attachment : registry.attachments()) {
        if (attachment.id != id) continue;
        glm::vec3 local = attachment.localPosition;
        const MapAttachment* current = &attachment;
        int guard = 0;
        while (current && guard++ < 64) {
            if (current->parentKind == "block") {
                if (current->parentId != blockId) return false;
                out = local;
                return true;
            }
            if (current->parentKind != "attachment") return false;
            const MapAttachment* parent = nullptr;
            for (const MapAttachment& candidate : registry.attachments())
                if (candidate.id == current->parentId) { parent = &candidate; break; }
            if (!parent) return false;
            local += parent->localPosition;
            current = parent;
        }
        return false;
    }
    return false;
}

static std::string authoredEndpointBlock(const MapConfigRegistry& registry,
                                         const std::string& id)
{
    if (registry.findBlock(id)) return id;
    const MapAttachment* current = nullptr;
    for (const MapAttachment& attachment : registry.attachments())
        if (attachment.id == id) { current = &attachment; break; }
    int guard = 0;
    while (current && guard++ < 64) {
        if (current->parentKind == "block") return current->parentId;
        if (current->parentKind != "attachment") return {};
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : registry.attachments())
            if (candidate.id == current->parentId) { parent = &candidate; break; }
        current = parent;
    }
    return {};
}

static bool runtimePointPosition(const MapConfigRegistry& registry,
                                 const AuthoredRuntimeState& state,
                                 const std::string& id, glm::vec3& out)
{
    const std::string blockId = authoredEndpointBlock(registry, id);
    if (blockId.empty()) return false;
    glm::vec3 local(0.0f);
    if (!authoredPointLocalOffset(registry, id, blockId, local))
        return false;
    const auto entityIt = state.blockEntities.find(blockId);
    if (entityIt != state.blockEntities.end()) {
        if (const PhysicalEntity* entity =
                PhysicalEntitySystem::instance().find(entityIt->second))
            out = glm::vec3(entity->transform[3]) + entity->orientation * local;
        else
            out = local;
        return true;
    }
    if (const AuthoredBlock* block = registry.findBlock(blockId)) {
        out = block->position + local;
        return true;
    }
    return false;
}

void syncRuntime(AuthoredRuntimeState& state, std::uint32_t tick)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const std::string signature =
        registry.mapId() + ":" + std::to_string(registry.revision());
    if (signature == state.signature)
        return;
    state.signature = signature;
    state.mapId = registry.mapId();
    state.projectId = currentWorldProjectId();
    ++state.generation;
    state.resyncTick = tick;
    state.sampleCount = 0;

    const auto& config = registry.current();
    // Remove entities whose authored block disappeared or became static. Keep
    // surviving dynamic bodies and their exact pose/velocity so unrelated
    // edits (for example a child attachment or material tweak) never reset
    // simulation state, including while paused.
    for (auto it = state.blockEntities.begin(); it != state.blockEntities.end();) {
        const AuthoredBlock* block = registry.findBlock(it->first);
        const bool stillDynamic = block && block->enabled && !block->anchored &&
            block->collision;
        if (!stillDynamic) {
            PhysicalEntitySystem::instance().remove(it->second);
            state.entities.erase(std::remove(state.entities.begin(),
                                             state.entities.end(), it->second),
                                 state.entities.end());
            it = state.blockEntities.erase(it);
        } else {
            if (PhysicalEntity* entity = PhysicalEntitySystem::instance().find(it->second)) {
                entity->density = block->density;
                entity->friction = block->friction;
                entity->restitution = block->restitution;
                if (block->massOverride > 0.0f) entity->mass = block->massOverride;
            }
            ++it;
        }
    }

    for (const AuthoredBlock& block : config.blocks) {
        if (!block.enabled || block.anchored || !block.collision) continue;
        if (state.blockEntities.find(block.id) != state.blockEntities.end())
            continue;
        PartSpawnSpec spec;
        const bool sphere = block.shape == "sphere";
        spec.shape = sphere ? PhysicalEntityShape::Sphere
                            : PhysicalEntityShape::Box;
        spec.motion = PhysicalEntityMotion::Dynamic;
        spec.transform = glm::translate(glm::mat4(1.0f), block.position);
        spec.halfExtents = sphere
            ? glm::vec3(std::max(0.05f, block.size.x * 0.5f))
            : glm::vec3(std::max(0.05f, block.size.x * 0.5f),
                        std::max(0.05f, block.size.y * 0.5f),
                        std::max(0.05f, block.size.z * 0.5f));
        spec.density = std::max(0.001f, block.density);
        spec.friction = block.friction;
        spec.restitution = block.restitution;
        spec.linearDamping = 0.05f;
        spec.angularDamping = 0.2f;
        spec.gravityScale = 1.0f;
        spec.serverSimulated = true;
        spec.replicate = true;
        spec.collidesWithActors = false;
        spec.modelPath = sphere ? "generated:sphere" : "generated:crate-box";
        spec.persistenceId = "authored-block:" + block.id;
        const std::uint32_t entityId =
            PhysicalEntitySystem::instance().spawnPart(spec);
        PhysicalEntity* entity = PhysicalEntitySystem::instance().find(entityId);
        if (!entity) continue;
        if (block.massOverride > 0.0f) entity->mass = block.massOverride;
        entity->networkId = entityId;
        entity->persistenceId = "authored-block:" + block.id;
        entity->sleeping = false;
        entity->sleepTicks = 0;
        entity->sleepAnchorValid = false;
        state.entities.push_back(entityId);
        state.blockEntities[block.id] = entityId;
    }

    // Rebuild constraints from current authored data while preserving body
    // state. Endpoints may be attachment points or legacy block ids.
    for (std::uint32_t id : state.constraints)
        ConstraintSystem::instance().remove(id);
    state.constraints.clear();
    for (const AuthoredRope& rope : config.ropes) {
        if (!rope.enabled) continue;
        const std::string fromBlock = authoredEndpointBlock(registry, rope.from);
        const std::string toBlock = authoredEndpointBlock(registry, rope.to);
        const auto fromEntity = state.blockEntities.find(fromBlock);
        const auto toEntity = state.blockEntities.find(toBlock);
        const bool fromDynamic = fromEntity != state.blockEntities.end();
        const bool toDynamic = toEntity != state.blockEntities.end();
        if (!fromDynamic && !toDynamic) continue;
        glm::vec3 fromLocal(0.0f), toLocal(0.0f);
        if (!authoredPointLocalOffset(registry, rope.from, fromBlock, fromLocal) ||
            !authoredPointLocalOffset(registry, rope.to, toBlock, toLocal))
            continue;
        Constraint constraint;
        constraint.type = ConstraintType::Rope;
        constraint.ropeLength = rope.length;
        if (fromDynamic) {
            constraint.entityA = fromEntity->second;
            constraint.localAnchorA = fromLocal;
        } else {
            const AuthoredBlock* block = registry.findBlock(fromBlock);
            if (!block) continue;
            constraint.entityA = 0;
            constraint.localAnchorA = block->position + fromLocal;
        }
        if (toDynamic) {
            constraint.entityB = toEntity->second;
            constraint.localAnchorB = toLocal;
        } else {
            const AuthoredBlock* block = registry.findBlock(toBlock);
            if (!block) continue;
            constraint.entityB = 0;
            constraint.localAnchorB = block->position + toLocal;
        }
        const std::uint32_t id = ConstraintSystem::instance().add(constraint);
        state.constraints.push_back(id);
    }

    json ropes = json::array();
    for (const AuthoredRope& rope : config.ropes)
        ropes.push_back(ropeJson(rope));
    json entities = json::array();
    for (const auto& kv : state.blockEntities) {
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(kv.second);
        if (!entity) continue;
        entities.push_back(json{{"block_id", kv.first},
                                {"entity_id", entity->id},
                                {"network_id", entity->networkId},
                                {"mass_kg", entity->mass},
                                {"density_kg_m3", entity->density},
                                {"position", vec3Json(glm::vec3(entity->transform[3]))}});
    }
    emitEvent("editor.runtime.spawned", "editor-runtime",
              "authored physics runtime synchronized",
              {{"request_id", "editor-runtime"},
               {"project_id", state.projectId},
               {"map_id", state.mapId},
               {"map_revision", registry.revision()},
               {"runtime_generation", state.generation},
               {"server_tick", tick},
               {"entity_count", state.entities.size()},
               {"constraint_count", state.constraints.size()},
               {"rope_count", config.ropes.size()},
               {"entities", entities},
               {"ropes", ropes}});
}
void sampleRuntime(AuthoredRuntimeState& state, std::uint32_t tick)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const auto& config = registry.current();
    if (config.ropes.empty())
        return;
    const std::uint32_t sinceSpawn = tick - state.resyncTick;
    const std::uint32_t cadence = sinceSpawn < 1200u ? 6u : 60u;
    if (state.sampleCount > 0 && tick % cadence != 0u)
        return;
    for (const AuthoredRope& rope : config.ropes) {
        if (!rope.enabled) continue;
        glm::vec3 fromPos(0.0f), toPos(0.0f);
        if (!runtimePointPosition(registry, state, rope.from, fromPos) ||
            !runtimePointPosition(registry, state, rope.to, toPos))
            continue;
        const std::string fromBlock = authoredEndpointBlock(registry, rope.from);
        const std::string toBlock = authoredEndpointBlock(registry, rope.to);
        const AuthoredBlock* fromAuthored = registry.findBlock(fromBlock);
        const AuthoredBlock* toAuthored = registry.findBlock(toBlock);
        const auto fromIt = state.blockEntities.find(fromBlock);
        const auto toIt = state.blockEntities.find(toBlock);
        const PhysicalEntity* dynamic = nullptr;
        if (toIt != state.blockEntities.end())
            dynamic = PhysicalEntitySystem::instance().find(toIt->second);
        else if (fromIt != state.blockEntities.end())
            dynamic = PhysicalEntitySystem::instance().find(fromIt->second);
        const float distance = glm::length(toPos - fromPos);
        const float excess = std::max(0.0f, distance - rope.length);
        const bool withinLimit = distance <= rope.length + 0.25f;
        const bool taut = distance >= rope.length - 0.25f;
        emitEvent("editor.rope.sample", "editor-runtime",
                  withinLimit ? "rope endpoint distance within limit tolerance"
                              : "rope endpoint distance exceeds limit tolerance",
                  {{"request_id", "editor-runtime"},
                   {"project_id", state.projectId},
                   {"map_id", registry.mapId()},
                   {"rope_id", rope.id},
                   {"from_id", rope.from}, {"to_id", rope.to},
                   {"from_block", fromBlock}, {"to_block", toBlock},
                   {"from_anchored", fromAuthored ? fromAuthored->anchored : false},
                   {"to_anchored", toAuthored ? toAuthored->anchored : false},
                   {"length_limit_m", rope.length},
                   {"endpoint_distance_m", distance},
                   {"excess_m", excess}, {"within_limit", withinLimit},
                   {"taut", taut},
                   {"from_position_m", vec3Json(fromPos)},
                   {"to_position_m", vec3Json(toPos)},
                   {"dynamic_position_m",
                    dynamic ? vec3Json(glm::vec3(dynamic->transform[3]))
                            : json::array()},
                   {"dynamic_velocity_mps",
                    dynamic ? vec3Json(dynamic->velocity) : json::array()},
                   {"dynamic_mass_kg", dynamic ? dynamic->mass : 0.0f},
                   {"dynamic_density_kg_m3", dynamic ? dynamic->density : 0.0f},
                   {"dynamic_entity_id", dynamic ? dynamic->id : 0u},
                   {"simulation_paused", MimitaEditor::simulationPaused()},
                   {"server_tick", tick},
                   {"runtime_generation", state.generation}});
    }
    if (state.sampleCount < 100000)
        ++state.sampleCount;
}
} // namespace

void tickAuthoredPhysicsRuntime(std::uint32_t tick)
{
    AuthoredRuntimeState& state = runtimeState();
    syncRuntime(state, tick);
    sampleRuntime(state, tick);
}

void registerCreativeAuthoringCommands()
{
    Terminal::instance().registerCommand({
        "editor",
        "Discover and invoke the shared editor authoring request surface",
        "editor <json request>",
        [](const std::vector<std::string>& args) {
            std::string payload;
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (!payload.empty()) payload.push_back(' ');
                payload += args[i];
            }
            std::string envelopeRequestId =
                Terminal::instance().currentRequestId();
            if (payload.empty()) {
                payload = "{\"op\":\"discover\"}";
            }
            json request;
            try {
                request = json::parse(payload);
            } catch (const std::exception& error) {
                emitEvent("editor.request.rejected", envelopeRequestId,
                          "invalid_json",
                          {{"request_id", envelopeRequestId},
                           {"op", ""}, {"ok", false},
                           {"reason", "invalid_json"},
                           {"error", error.what()}});
                Terminal::instance().addLog(
                    "[EDITOR] invalid request JSON: " + std::string(error.what()));
                return;
            }
            const std::string requestId = request.value(
                "request_id", envelopeRequestId);
            const std::string op = request.value("op", std::string());
            const std::string capability = op == "buffer.get" ||
                    op == "buffer.replace" || op == "buffer.undo" ||
                    op == "buffer.redo" || op == "buffer.save"
                ? std::string("editor.buffer")
                : op == "project.save" || op == "project.open" ||
                  op == "project.reopen" || op == "evidence.read"
                    ? std::string("editor.project")
                    : (op.rfind("world.", 0) == 0 ||
                       op.rfind("simulation.", 0) == 0)
                        ? std::string("editor.world")
                        : std::string();
            std::string reason;
            if (!hasCapability(request, capability, reason)) {
                emitEvent("editor.request.rejected", requestId, reason,
                          {{"request_id", requestId}, {"op", op},
                           {"ok", false}, {"reason", reason},
                           {"error", "capability is not granted"}});
                Terminal::instance().addLog(
                    "[EDITOR] rejected " + op + ": " + reason);
                return;
            }
            if (!validateProject(request, reason)) {
                emitEvent("editor.request.rejected", requestId, reason,
                          {{"request_id", requestId}, {"op", op},
                           {"ok", false}, {"reason", reason},
                           {"error", "requested project does not match open project"},
                           {"open_project_id", currentWorldProjectId()}});
                Terminal::instance().addLog(
                    "[EDITOR] rejected " + op + ": " + reason);
                return;
            }

            json result = json::object();
            bool ok = true;
            std::string error;
            const std::string projectBefore = currentWorldProjectId();

            if (op == "discover") {
                result = discoveryResult();
            } else if (op == "buffer.get") {
                const LuauCodeEditor::BufferState state =
                    LuauCodeEditor::bufferState();
                if (!state.open) {
                    ok = false;
                    error = "editor_not_open";
                } else {
                    const std::string wantProject =
                        requestProjectId(request);
                    const std::string wantScript = request.value(
                        "script_id", std::string());
                    if ((!wantProject.empty() && wantProject != state.projectId) ||
                        (!wantScript.empty() && wantScript != state.scriptId)) {
                        ok = false;
                        error = "wrong_document";
                    } else {
                        result = bufferJson(
                            state, request.value("include_source", true));
                    }
                }
                if (ok) {
                    emitEvent("code_editor.buffer.inspected", requestId,
                              "buffer state read through agent request",
                              {{"request_id", requestId},
                               {"project_id", result.value("project_id", state.projectId)},
                               {"script_id", result.value("script_id", state.scriptId)},
                               {"buffer_revision", result.value("buffer_revision", 0ULL)},
                               {"source_hash", result.value("source_hash", std::string())},
                               {"saved_source_hash", result.value("saved_source_hash", std::string())},
                               {"dirty", result.value("dirty", false)},
                               {"source_bytes", result.value("source", std::string()).size()}});
                }
            } else if (op == "buffer.replace") {
                const std::string expectedRevision =
                    request.value("expected_revision", std::string());
                const std::string expectedHash =
                    request.value("expected_hash", std::string());
                const std::string text =
                    request.value("text", std::string());
                const int rangeStart = request.value("range_start", -1);
                const int rangeEnd = request.value("range_end", -1);
                const LuauCodeEditor::BufferEditResult edit =
                    LuauCodeEditor::replaceBufferText(
                        expectedRevision, expectedHash, text,
                        rangeStart, rangeEnd);
                if (!edit.ok) {
                    ok = false;
                    error = edit.reason;
                    result = bufferJson(edit.state, false);
                } else {
                    result = bufferJson(edit.state, true);
                }
            } else if (op == "buffer.undo" || op == "buffer.redo") {
                const LuauCodeEditor::BufferEditResult edit =
                    LuauCodeEditor::restoreBufferHistory(op == "buffer.redo");
                if (!edit.ok) {
                    ok = false;
                    error = edit.reason;
                }
                result = bufferJson(edit.state, true);
            } else if (op == "buffer.save") {
                LuauCodeEditor::BufferState state = LuauCodeEditor::bufferState();
                if (!state.open || state.projectId.empty() || state.scriptId.empty()) {
                    ok = false;
                    error = "no_project_document";
                } else {
                    ok = saveActiveProjectScriptBuffer();
                    if (!ok) error = "save_failed";
                    state = LuauCodeEditor::bufferState();
                    result = bufferJson(state, true);
                }
            } else if (op == "world.create") {
                const std::string id = request.value("id", std::string());
                const std::string shape = request.value("shape", std::string("box"));
                glm::vec3 position(0.0f);
                glm::vec3 size(2.0f);
                if (request.contains("position") &&
                    !readVec3(request["position"], position)) {
                    ok = false;
                    error = "invalid_position";
                }
                if (ok && request.contains("size")) {
                    if (!readVec3(request["size"], size)) {
                        ok = false;
                        error = "invalid_size";
                    }
                } else if (ok && request.contains("radius")) {
                    const float radius = request.value("radius", 1.0f);
                    if (!std::isfinite(radius) || radius <= 0.0f) {
                        ok = false;
                        error = "invalid_radius";
                    } else {
                        size = glm::vec3(radius * 2.0f);
                    }
                }
                const bool anchored = request.value("anchored", true);
                const float density = request.value("density", 1000.0f);
                const std::string name = request.value("name", std::string());
                glm::vec4 color(1.0f);
                if (request.contains("color") && request["color"].is_array() &&
                    request["color"].size() >= 3) {
                    color = glm::vec4(
                        request["color"][0].get<float>(),
                        request["color"][1].get<float>(),
                        request["color"][2].get<float>(),
                        request["color"].size() > 3
                            ? request["color"][3].get<float>() : 1.0f);
                }
                if (ok) {
                    std::string createError;
                    const std::string created =
                        MapEditor::instance().createAuthoredBlock(
                            id, shape, position, size, anchored, density,
                            name, color, createError);
                    if (created.empty()) {
                        ok = false;
                        error = createError;
                    } else if (const AuthoredBlock* block =
                                   MapConfigRegistry::instance().findBlock(created)) {
                        result = blockJson(*block);
                    }
                }
            } else if (op == "world.connect") {
                AuthoredRope rope;
                rope.id = request.value("id", std::string());
                rope.from = request.value("from", std::string());
                rope.to = request.value("to", std::string());
                rope.length = request.value("length", 0.0f);
                rope.name = request.value("name", std::string());
                rope.enabled = request.value("enabled", true);
                if (rope.id.empty()) {
                    int suffix = 1;
                    do {
                        rope.id = "rope" + std::to_string(suffix++);
                    } while (MapConfigRegistry::instance().findRope(rope.id));
                }
                std::string createError;
                const std::string created =
                    MapEditor::instance().createAuthoredRope(rope, createError);
                if (created.empty()) {
                    ok = false;
                    error = createError;
                } else if (const AuthoredRope* stored =
                               MapConfigRegistry::instance().findRope(created)) {
                    result = ropeJson(*stored);
                }
            } else if (op == "world.create_child") {
                const std::string parentKind =
                    request.value("parent_kind", std::string("block"));
                const std::string parentId =
                    request.value("parent_id", std::string());
                const std::string type =
                    request.value("type", std::string("Attachment"));
                const std::string requestedId =
                    request.value("id", std::string());
                const std::string value =
                    request.value("value", std::string());
                glm::vec3 position(0.0f, 0.0f, 1.0f);
                if (request.contains("position") &&
                    !readVec3(request["position"], position)) {
                    ok = false;
                    error = "invalid_position";
                }
                if (ok) {
                    const std::string created =
                        MapEditor::instance().createAuthoredChild(
                            parentKind, parentId, type, requestedId,
                            position, value, error);
                    if (created.empty()) {
                        ok = false;
                    } else {
                        for (const MapAttachment& attachment :
                             MapConfigRegistry::instance().attachments())
                            if (attachment.id == created) {
                                result = attachmentJson(attachment);
                                break;
                            }
                    }
                }
            } else if (op == "world.transform") {
                const std::string id = request.value("id", std::string());
                glm::vec3 position(0.0f), rotation(0.0f), scale(1.0f);
                bool hasPosition = false;
                if (request.contains("position")) {
                    hasPosition = readVec3(request["position"], position);
                    if (!hasPosition) { ok = false; error = "invalid_position"; }
                }
                if (ok && request.contains("rotation") &&
                    !readVec3(request["rotation"], rotation)) {
                    ok = false; error = "invalid_rotation";
                }
                if (ok && request.contains("scale") &&
                    !readVec3(request["scale"], scale)) {
                    ok = false; error = "invalid_scale";
                }
                if (ok) {
                    const MapAttachment* attachment = nullptr;
                    for (const MapAttachment& candidate :
                         MapConfigRegistry::instance().attachments())
                        if (candidate.id == id) { attachment = &candidate; break; }
                    if (attachment) {
                        const glm::vec3 targetPosition =
                            hasPosition ? position : attachment->localPosition;
                        if (!MapEditor::instance().setAuthoredChildTransform(
                                id, targetPosition, rotation, scale, error)) {
                            ok = false;
                        } else {
                            result = json{{"kind", "attachment"}, {"id", id},
                                          {"position", vec3Json(targetPosition)},
                                          {"rotation", vec3Json(rotation)},
                                          {"scale", vec3Json(scale)}};
                        }
                    } else if (const AuthoredBlock* block =
                                   MapConfigRegistry::instance().findBlock(id)) {
                        MapEditor::instance().selectObject(id);
                        if (hasPosition)
                            MapEditor::instance().setSelectedPosition(position);
                        if (request.contains("rotation"))
                            MapEditor::instance().setSelectedRotation(rotation);
                        if (request.contains("scale"))
                            MapEditor::instance().setSelectedSize(scale);
                        if (const AuthoredBlock* updated =
                                MapConfigRegistry::instance().findBlock(id))
                            result = blockJson(*updated);
                        (void)block;
                    } else {
                        ok = false;
                        error = "not_found";
                    }
                }
            } else if (op == "world.parent") {
                const std::string id = request.value("id", std::string());
                const std::string parentKind =
                    request.value("parent_kind", std::string("attachment"));
                const std::string parentId =
                    request.value("parent_id", std::string());
                if (!MapEditor::instance().reparentAuthoredChild(
                        id, parentKind, parentId, error)) {
                    ok = false;
                } else {
                    result = json{{"id", id}, {"parent_kind", parentKind},
                                  {"parent_id", parentId}};
                }
            } else if (op == "world.unparent") {
                const std::string id = request.value("id", std::string());
                if (!MapEditor::instance().unparentAuthoredChild(id, error)) {
                    ok = false;
                } else {
                    result = json{{"id", id}, {"parent_kind", "world"}};
                }
            } else if (op == "world.rope_set") {
                const std::string id = request.value("id", std::string());
                const std::string from = request.value("from", std::string());
                const std::string to = request.value("to", std::string());
                const float length = request.value("length", 0.0f);
                if (!MapEditor::instance().setRopeEndpoints(
                        id, from, to, length, error)) {
                    ok = false;
                } else if (const AuthoredRope* rope =
                               MapConfigRegistry::instance().findRope(id)) {
                    result = ropeJson(*rope);
                }
            } else if (op == "world.material_set") {
                const std::string id = request.value("id", std::string());
                const std::string field = request.value("field", std::string());
                const float value = request.value("value", 0.0f);
                if (!MapEditor::instance().setBlockMaterialProperty(
                        id, field, value, error)) {
                    ok = false;
                } else if (const AuthoredBlock* block =
                               MapConfigRegistry::instance().findBlock(id)) {
                    result = blockJson(*block);
                    result["field"] = field;
                    result["value"] = value;
                }
            } else if (op == "world.anchor") {
                const std::string id = request.value("id", std::string());
                const bool anchored = request.value("anchored", true);
                AuthoredBlock* target = nullptr;
                for (AuthoredBlock& block :
                     MapConfigRegistry::instance().blocksMutable())
                    if (block.id == id) { target = &block; break; }
                if (!target) {
                    ok = false;
                    error = "block_not_found";
                } else if (target->anchored != anchored) {
                    MapEditor::instance().selectObject(id);
                    MapEditor::instance().setAttachmentAnchored(anchored);
                    if (const AuthoredBlock* updated =
                            MapConfigRegistry::instance().findBlock(id))
                        result = blockJson(*updated);
                } else {
                    result = blockJson(*target);
                }
            } else if (op == "simulation.play" || op == "simulation.pause") {
                const bool paused = op == "simulation.pause";
                MapEditor::instance().setSimulationPaused(paused);
                result = json{{"paused", paused},
                              {"physics_entities",
                               PhysicalEntitySystem::instance().entities().size()},
                              {"constraints",
                               ConstraintSystem::instance().count()}};
            } else if (op == "simulation.inspect") {
                json entities = json::array();
                for (const PhysicalEntity& entity :
                     PhysicalEntitySystem::instance().entities()) {
                    entities.push_back(json{
                        {"id", entity.id},
                        {"persistence_id", entity.persistenceId},
                        {"position", vec3Json(glm::vec3(entity.transform[3]))},
                        {"velocity", vec3Json(entity.velocity)},
                        {"mass_kg", entity.mass},
                        {"density_kg_m3", entity.density}});
                }
                result = json{
                    {"paused", MimitaEditor::simulationPaused()},
                    {"physics_tick",
                     PhysicalEntitySystem::instance().simulationTick()},
                    {"constraint_count", ConstraintSystem::instance().count()},
                    {"entities", entities},
                    {"map_revision",
                     MapConfigRegistry::instance().revision()}};
            } else if (op == "world.inspect") {
                const std::string id = request.value("id", std::string());
                if (const AuthoredBlock* block =
                        MapConfigRegistry::instance().findBlock(id))
                    result = blockJson(*block);
                else if (const AuthoredRope* rope =
                             MapConfigRegistry::instance().findRope(id))
                    result = ropeJson(*rope);
                else {
                    bool found = false;
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments())
                        if (attachment.id == id) {
                            result = attachmentJson(attachment);
                            found = true;
                            break;
                        }
                    if (!found) {
                        ok = false;
                        error = "not_found";
                    }
                }
            } else if (op == "world.list") {
                json blocks = json::array();
                for (const AuthoredBlock& block :
                     MapConfigRegistry::instance().blocks())
                    blocks.push_back(blockJson(block));
                json ropes = json::array();
                for (const AuthoredRope& rope : MapConfigRegistry::instance().ropes())
                    ropes.push_back(ropeJson(rope));
                json attachmentsJson = json::array();
                for (const MapAttachment& attachment :
                     MapConfigRegistry::instance().attachments())
                    attachmentsJson.push_back(attachmentJson(attachment));
                result = json{{"blocks", blocks}, {"ropes", ropes},
                              {"attachments", attachmentsJson},
                              {"map_revision",
                               MapConfigRegistry::instance().revision()}};
            } else if (op == "world.undo" || op == "world.redo") {
                if (op == "world.undo") MapEditor::instance().undoEdit();
                else MapEditor::instance().redoEdit();
                result = json{{"map_revision",
                               MapConfigRegistry::instance().revision()},
                              {"undo_available", true}};
            } else if (op == "evidence.read") {
                const int limit = std::clamp(request.value("limit", 50), 1, 500);
                const std::string filter = request.value("event", std::string());
                const std::string path =
                    StructuredLogger::instance().eventsPath();
                std::ifstream file(path, std::ios::binary);
                if (!file) {
                    ok = false;
                    error = "events_unavailable";
                } else {
                    std::vector<std::string> lines;
                    std::string line;
                    while (std::getline(file, line)) {
                        if (!filter.empty() && line.find(filter) == std::string::npos)
                            continue;
                        lines.push_back(line);
                    }
                    json events = json::array();
                    const int first = std::max(0, (int)lines.size() - limit);
                    for (int i = first; i < (int)lines.size(); ++i) {
                        try {
                            events.push_back(json::parse(lines[i]));
                        } catch (...) {
                            events.push_back(lines[i]);
                        }
                    }
                    result = json{{"path", path}, {"count", events.size()},
                                  {"events", events}};
                }
            } else if (op == "project.save") {
                if (currentWorldProjectId().empty()) {
                    ok = false;
                    error = "no_project_open";
                } else {
                    const std::string projectId = currentWorldProjectId();
                    const std::string mapJson =
                        MapConfigRegistry::instance().toJsonString();
                    std::string version;
                    MimitaWorldProject::WorldProjectStore& store =
                        MimitaWorldProject::WorldProjectStore::instance();
                    if (!store.writeWorking(projectId, mapJson, &error) ||
                        !store.saveVersion(
                            projectId, "agent", mapJson,
                            request.value("title", std::string()),
                            &version, &error)) {
                        ok = false;
                        if (error.empty()) error = "project_save_failed";
                    } else {
                        result = json{{"project_id", projectId},
                                      {"version", version},
                                      {"map_hash",
                                       MimitaWorldProject::sha256Hex(mapJson)},
                                      {"map_revision",
                                       MapConfigRegistry::instance().revision()},
                                      {"block_count",
                                       MapConfigRegistry::instance().blocks().size()},
                                      {"rope_count",
                                       MapConfigRegistry::instance().ropes().size()}};
                        emitEvent("editor.project.saved", requestId,
                                  "project saved through WorldProjectStore",
                                  {{"request_id", requestId},
                                   {"project_id", projectId},
                                   {"version", version},
                                   {"map_hash", result["map_hash"]},
                                   {"rope_count", result["rope_count"]},
                                   {"block_count", result["block_count"]}});
                    }
                }
            } else if (op == "project.open" || op == "project.reopen") {
                const std::string projectId =
                    request.value("project_id", requestProjectId(request));
                const std::string version =
                    request.value("version", std::string());
                if (projectId.empty()) {
                    ok = false;
                    error = "project_id_required";
                } else {
                    CreatorProjectResult opened;
                    if (!creatorProjectOpen(projectId, version, opened)) {
                        ok = false;
                        error = opened.error.empty() ? "project_open_failed"
                                                     : opened.error;
                    } else {
                        result = json{{"project_id", opened.projectId},
                                      {"map_id", opened.mapId},
                                      {"title", opened.title},
                                      {"working_path", opened.workingPath},
                                      {"manifest_hash", opened.manifestHash},
                                      {"map_revision",
                                       MapConfigRegistry::instance().revision()}};
                    }
                }
            } else {
                ok = false;
                error = "unknown_operation";
            }

            json fields = {{"request_id", requestId},
                           {"op", op},
                           {"ok", ok},
                           {"reason", ok ? std::string("completed") : error},
                           {"error", error},
                           {"project_id", currentWorldProjectId().empty()
                                ? projectBefore : currentWorldProjectId()},
                           {"result", result},
                           {"capability", capability}};
            if (result.is_object()) {
                for (const char* key : {"source_hash", "saved_source_hash",
                                        "buffer_revision", "project_revision",
                                        "dirty", "id", "from", "to", "length",
                                        "version", "map_revision", "velocity",
                                        "shape", "anchored", "density",
                                        "paused", "physics_tick", "constraint_count",
                                        "parent_kind", "parent_id", "type", "value",
                                        "field", "friction", "restitution", "mass"}) {
                    if (result.contains(key))
                        fields[key] = result[key];
                }
                if (result.contains("id") && result.contains("kind"))
                    fields["object_kind"] = result["kind"];
            }
            emitEvent(ok ? "editor.request.completed" : "editor.request.rejected",
                      requestId, ok ? "editor request completed"
                                    : "editor request rejected", fields);
            gLastEditorResultJson = fields.dump();
            Terminal::instance().addLog(
                std::string("[EDITOR] ") + (ok ? "completed " : "rejected ") +
                op + (ok ? "" : " reason=" + error) + " " +
                result.dump(-1, ' ', false, json::error_handler_t::replace));
        }
    }, CommandCategory::Editor);
}

} // namespace MimitaEditor

// 2026-12-20
// R-EDITOR-AGENT-01/02/03: one command/request owner for external agents and
// the in-game command surface. It never edits files directly: buffer edits go
// through LuauCodeEditor, world edits through MapEditor/MapConfigRegistry, and
// physics through PhysicalEntitySystem/ConstraintSystem.
#include "map/map-mesh-types.h"
#include "editor/creative-authoring.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "editor/authored-physics-preview.h"
#include "game/resident-state-module.h"
#include "gamemode/map-config.h"
#include "luau/luau-code-editor.h"
#include "mapeditor/map-editor.h"
#include "mapeditor/map-editor-projects.h"
#include "map/map-authored-geometry.h"
#include "physics/constraints/constraint-system.h"
#include "physics/physical-entity.h"
#include "world/world.h"
#include "world/world-render.h"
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

json constraintJson(const AuthoredConstraint& constraint)
{
    return json{{"kind", "rope"}, {"type", constraint.kind},
                {"constraint_type", constraint.kind},
                {"id", constraint.id}, {"name", constraint.name},
                {"from", constraint.from}, {"to", constraint.to},
                {"enabled", constraint.enabled},
                {"length", constraint.length},
                {"rest_length", constraint.restLength},
                {"stiffness", constraint.stiffness},
                {"damping", constraint.damping},
                {"max_force", constraint.maxForce},
                {"axis", vec3Json(constraint.axis)},
                {"motor_speed", constraint.motorSpeed},
                {"motor_max_force", constraint.motorMaxForce},
                {"break_force", constraint.breakForce}};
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
                {"value", attachment.value},
                {"anchored", attachment.anchored},
                {"mass", attachment.mass},
                {"density", attachment.density},
                {"material_strength", attachment.materialStrength}};
}

// R-MAP-EDITOR-AGENT-01 / R-MAP-EDITOR-PATH-01 (bridge side): canonical path
// strings are an address alias for stable IDs. Agent 2 owns the authoritative
// MapEditor resolver; this formatter mirrors the documented layout until a
// public MapEditor path method is exposed for the bridge to call.
std::string percentEncodePathSegment(const std::string& value)
{
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve(value.size());
    for (unsigned char c : value) {
        const bool safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                          (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                          c == '.' || c == '~';
        if (safe) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 0x0F]);
        }
    }
    return out;
}

std::string percentDecodePathSegment(const std::string& value)
{
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            const int hi = hex(value[i + 1]);
            const int lo = hex(value[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(value[i]);
    }
    return out;
}

std::string editorKindName(int kind)
{
    switch (static_cast<EditorObjectKind>(kind)) {
    case EditorObjectKind::Entity: return "entity";
    case EditorObjectKind::Block: return "block";
    case EditorObjectKind::Vehicle: return "vehicle";
    case EditorObjectKind::BombSite: return "bombsite";
    case EditorObjectKind::PayloadRoutePoint: return "route";
    case EditorObjectKind::PayloadCartOrigin: return "cart";
    case EditorObjectKind::MapGLBObject: return "glb";
    case EditorObjectKind::ChunkPart: return "chunk_part";
    case EditorObjectKind::ChunkConnector: return "chunk_connector";
    case EditorObjectKind::ChunkSpawn: return "chunk_spawn";
    case EditorObjectKind::Chunk: return "chunk";
    case EditorObjectKind::GenerationZone: return "zone";
    case EditorObjectKind::GoalVolume: return "goal";
    case EditorObjectKind::Attachment: return "attachment";
    case EditorObjectKind::Rope: return "rope";
    case EditorObjectKind::Actor: return "actor";
    case EditorObjectKind::AuthoredActor: return "authored_actor";
    case EditorObjectKind::Folder: return "folder";
    case EditorObjectKind::SpawnPoint: return "spawnpoint";
    }
    return "object";
}

bool editorKindFromName(const std::string& kind, EditorObjectKind& out)
{
    if (kind == "entity") out = EditorObjectKind::Entity;
    else if (kind == "block") out = EditorObjectKind::Block;
    else if (kind == "vehicle") out = EditorObjectKind::Vehicle;
    else if (kind == "bombsite" || kind == "bomb_site")
        out = EditorObjectKind::BombSite;
    else if (kind == "route") out = EditorObjectKind::PayloadRoutePoint;
    else if (kind == "cart") out = EditorObjectKind::PayloadCartOrigin;
    else if (kind == "glb") out = EditorObjectKind::MapGLBObject;
    else if (kind == "chunk_part") out = EditorObjectKind::ChunkPart;
    else if (kind == "chunk_connector")
        out = EditorObjectKind::ChunkConnector;
    else if (kind == "chunk_spawn") out = EditorObjectKind::ChunkSpawn;
    else if (kind == "chunk") out = EditorObjectKind::Chunk;
    else if (kind == "zone" || kind == "generation_zone")
        out = EditorObjectKind::GenerationZone;
    else if (kind == "goal" || kind == "goal_volume")
        out = EditorObjectKind::GoalVolume;
    else if (kind == "attachment") out = EditorObjectKind::Attachment;
    else if (kind == "rope") out = EditorObjectKind::Rope;
    else if (kind == "actor") out = EditorObjectKind::Actor;
    else if (kind == "authored_actor" || kind == "authoredactor")
        out = EditorObjectKind::AuthoredActor;
    else if (kind == "folder") out = EditorObjectKind::Folder;
    else if (kind == "spawnpoint" || kind == "spawn_point" || kind == "spawn")
        out = EditorObjectKind::SpawnPoint;
    else return false;
    return true;
}

bool parsePathTail(const std::string& target, std::string& kind,
                   std::string& id)
{
    if (target.rfind("world/", 0) != 0) return false;
    const std::size_t slash = target.find_last_of('/');
    if (slash == std::string::npos || slash + 1 >= target.size()) return false;
    const std::string segment = target.substr(slash + 1);
    const std::size_t colon = segment.find(':');
    if (colon == std::string::npos || colon == 0 ||
        colon + 1 >= segment.size())
        return false;
    kind = segment.substr(0, colon);
    id = percentDecodePathSegment(segment.substr(colon + 1));
    return !kind.empty() && !id.empty();
}

std::string localObjectPath(const std::string& kind, const std::string& id)
{
    // Authoritative canonical path from MapEditor (Agent 2 owner). Fall back
    // only for kind strings unknown to the current editor enum.
    EditorObjectKind enumKind;
    if (editorKindFromName(kind, enumKind))
        return MapEditor::instance().objectPath(EditorObjectRef{enumKind, id});
    return "world/" + kind + ":" + percentEncodePathSegment(id);
}

std::vector<EditorObjectRef> snapshotSelection(MapEditor& editor)
{
    return editor.selection();
}

void restoreSelection(MapEditor& editor,
                      const std::vector<EditorObjectRef>& refs)
{
    if (!editor.moduleSetSelection(refs)) editor.moduleClearSelection();
}

bool primarySelectionRef(MapEditor& editor, EditorObjectRef& out)
{
    if (editor.selection().empty()) return false;
    out = editor.selection().front();
    return true;
}

json entityJson(const MapEntity& entity)
{
    return json{{"kind", "entity"}, {"id", entity.id}, {"name", entity.name},
                {"type", entity.type}, {"position", vec3Json(entity.position)},
                {"size", vec3Json(entity.size)}, {"radius", entity.radius},
                {"yaw", entity.yaw}, {"enabled", entity.enabled},
                {"visible", entity.visible}, {"one_shot", entity.oneShot},
                {"tag", entity.tag}, {"monster_pool", entity.monsterPool},
                {"spawn_count", entity.spawnCount},
                {"max_alive", entity.maxAlive},
                {"spawn_cooldown_ticks", entity.spawnCooldownTicks},
                {"damage", entity.damage}, {"damage_type", entity.damageType},
                {"pickup_id", entity.pickupId}, {"boss_id", entity.bossId},
                {"preset_id", entity.presetId},
                {"interaction_id", entity.interactionId},
                {"reward_gold", entity.rewardGold},
                {"reward_xp", entity.rewardXp}};
}

json glbObjectJson(const MapGLBObjectOverride& object)
{
    return json{{"kind", "glb"}, {"id", object.id}, {"name", object.name},
                {"position", vec3Json(object.position)},
                {"rotation", vec3Json(object.rotation)},
                {"scale", vec3Json(object.scale)},
                {"material", object.material}, {"source", object.source},
                {"instance_id", object.instanceId},
                {"visible", object.visible}, {"collision", object.collision},
                {"deleted", object.deleted}, {"clone", object.clone}};
}

json glbMeshObjectJson(const MapGLBObject& object)
{
    return json{{"kind", "glb"}, {"id", object.id}, {"name", object.name},
                {"node_index", object.nodeIndex},
                {"position", vec3Json(glm::vec3(object.transform[3]))},
                {"base_position", vec3Json(object.basePosition)},
                {"bounds_min", vec3Json(object.boundsMin)},
                {"bounds_max", vec3Json(object.boundsMax)},
                {"material", object.materialName},
                {"visible", !object.hidden}, {"collision", object.collision},
                {"collision_solid_id", object.collisionSolidId},
                {"vertex_count", object.vertexCount},
                {"source", "loaded_glb"}};
}

json vehicleJson(const MapVehicleSpawn& vehicle)
{
    return json{{"kind", "vehicle"}, {"id", vehicle.id},
                {"name", vehicle.name}, {"template", vehicle.templateId},
                {"position", vec3Json(vehicle.position)}, {"yaw", vehicle.yaw},
                {"enabled", vehicle.enabled}};
}

json bombSiteJson(const BombSite& site)
{
    return json{{"kind", "bombsite"}, {"id", site.id}, {"name", site.name},
                {"position", vec3Json(site.position)},
                {"radius", site.radius},
                {"visible_debug", site.visibleDebug},
                {"has_position", site.hasPosition}};
}

json routePointJson(const PayloadRoutePoint& route)
{
    return json{{"kind", "route"}, {"id", route.id}, {"name", route.name},
                {"position", vec3Json(route.position)},
                {"radius", route.radius}, {"order", route.order},
                {"wait_ticks", route.waitTicks}, {"enabled", route.enabled},
                {"checkpoint", route.checkpoint}, {"final", route.final},
                {"time_bonus_seconds", route.timeBonusSeconds}};
}

json goalVolumeJson(const ArenaGoalConfig& goal)
{
    return json{{"kind", "goal"}, {"id", goal.id}, {"team", goal.team},
                {"center", vec3Json(goal.center)},
                {"half_extents", vec3Json(goal.halfExtents)},
                {"facing", vec3Json(goal.facing)},
                {"enabled", goal.enabled}};
}

json chunkPartJson(const AuthoredChunk& chunk, const ChunkPart& part)
{
    return json{{"kind", "chunk_part"}, {"id", chunk.id + "/" + part.id},
                {"chunk_id", chunk.id}, {"name", part.name},
                {"part_kind", part.kind}, {"position", vec3Json(part.position)},
                {"size", vec3Json(part.size)},
                {"rotation", vec3Json(part.rotationEuler)},
                {"material", part.material}, {"enabled", chunk.enabled},
                {"visible", part.visible}, {"collision", part.collision},
                {"anchored", part.anchored}};
}

json chunkConnectorJson(const AuthoredChunk& chunk,
                        const AuthoredChunkConnector& connector)
{
    return json{{"kind", "chunk_connector"},
                {"id", chunk.id + "/" + connector.id},
                {"chunk_id", chunk.id}, {"name", connector.name},
                {"side", connector.side},
                {"orientation", connector.orientation},
                {"role", connector.role}, {"position", vec3Json(connector.position)},
                {"radius", connector.radius}, {"enabled", chunk.enabled},
                {"visible", chunk.visible}};
}

json chunkSpawnJson(const AuthoredChunk& chunk,
                    const ChunkSpawnPoint& spawn)
{
    return json{{"kind", "chunk_spawn"}, {"id", chunk.id + "/" + spawn.id},
                {"chunk_id", chunk.id}, {"name", spawn.name},
                {"position", vec3Json(spawn.position)},
                {"radius", spawn.radius},
                {"allowed_actors", spawn.allowedActors},
                {"enabled", spawn.enabled}, {"source", "chunk_spawn"}};
}

json chunkJson(const AuthoredChunk& chunk)
{
    return json{{"kind", "chunk"}, {"id", chunk.id}, {"name", chunk.name},
                {"origin", vec3Json(chunk.origin)}, {"yaw", chunk.yaw},
                {"enabled", chunk.enabled}, {"visible", chunk.visible},
                {"part_count", chunk.parts.size()},
                {"connector_count", chunk.connectors.size()},
                {"spawn_count", chunk.spawnPoints.size()}};
}

json zoneJson(const GenerationZone& zone)
{
    return json{{"kind", "zone"}, {"id", zone.id}, {"name", zone.name},
                {"origin", vec3Json(zone.origin)},
                {"bounds_min", vec3Json(zone.boundsMin)},
                {"bounds_max", vec3Json(zone.boundsMax)},
                {"enabled", zone.enabled}, {"mode_id", zone.modeId},
                {"generator_version", zone.generatorVersion}};
}

json authoredActorJson(const AuthoredActor& actor)
{
    return json{{"kind", "authored_actor"}, {"id", actor.id},
                {"name", actor.name}, {"preset_id", actor.presetId},
                {"behavior_profile", actor.behaviorProfile},
                {"avatar", actor.avatar},
                {"position", vec3Json(actor.position)}, {"yaw", actor.yaw},
                {"enabled", actor.enabled},
                {"player_character", actor.playerCharacter}};
}

json folderJson(const MapObjectGroup& group)
{
    json members = json::array();
    for (const MapGroupMember& member : group.members)
        members.push_back(json{{"kind", member.kind}, {"id", member.id}});
    return json{{"kind", "folder"}, {"id", group.id},
                {"group_type", group.type}, {"name", group.name},
                {"parent_folder_id", group.parentFolderId},
                {"primary_kind", group.primaryKind},
                {"primary_id", group.primaryId}, {"members", members},
                {"member_count", group.members.size()}};
}

bool worldIsLoaded()
{
    return mimita::game::worldPtr() != nullptr &&
           mimita::game::worldLoadedRef();
}

std::string sanitizedSpawnStem(const std::string& tag)
{
    std::string out;
    out.reserve(tag.size());
    for (unsigned char c : tag) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out.push_back(static_cast<char>(c));
        else
            out.push_back('_');
    }
    return out;
}

// Mirrors MapEditor::spawnPointId (private); stable ID is spawn_glb_<tag>.
std::string inheritedSpawnId(const World& world, std::size_t index)
{
    const SpawnPoint& spawn = world.spawnPoints[index];
    const std::string stem = sanitizedSpawnStem(spawn.tag);
    const std::string base = "spawn_glb_" +
        (stem.empty() ? std::to_string(index) : stem);
    int duplicate = 0;
    for (std::size_t i = 0; i < index; ++i) {
        const std::string otherStem =
            sanitizedSpawnStem(world.spawnPoints[i].tag);
        const std::string candidate = "spawn_glb_" +
            (otherStem.empty() ? std::to_string(i) : otherStem);
        if (candidate == base) ++duplicate;
    }
    return duplicate == 0 ? base : base + "_" + std::to_string(duplicate + 1);
}

bool inheritedSpawnShadowedByAuthored(const World& world, std::size_t index)
{
    const SpawnPoint& spawn = world.spawnPoints[index];
    for (const MapEntity& entity :
         MapConfigRegistry::instance().current().entities) {
        if (entity.type != "spawnpoint") continue;
        const bool sameTag = !spawn.tag.empty() &&
            (entity.tag == spawn.tag || entity.name == spawn.tag ||
             entity.id == spawn.tag);
        const bool samePosition =
            glm::length(entity.position - spawn.position) <= 0.05f;
        if (sameTag || samePosition) return true;
    }
    return false;
}

json inheritedSpawnJson(const World& world, std::size_t index)
{
    const SpawnPoint& spawn = world.spawnPoints[index];
    return json{{"kind", "spawnpoint"}, {"id", inheritedSpawnId(world, index)},
                {"name", spawn.tag}, {"tag", spawn.tag},
                {"index", index}, {"position", vec3Json(spawn.position)},
                {"arena_index", spawn.arenaIndex},
                {"source", "inherited_glb_spawn"}, {"enabled", true}};
}

bool findFolder(const std::string& id, const MapObjectGroup*& out)
{
    const MapObjectGroup* group =
        MapConfigRegistry::instance().findObjectGroup(id);
    if (!group || group->type != "folder") return false;
    out = group;
    return true;
}

bool describeObject(const std::string& kind, const std::string& id, json& out)
{
    if (kind.empty() || id.empty()) return false;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const MapObjectiveConfig& config = registry.current();
    bool found = false;
    if (kind == "block") {
        if (const AuthoredBlock* block = registry.findBlock(id)) {
            out = blockJson(*block);
            out["collision"] = block->collision;
            out["source"] = "authored_block";
            found = true;
        }
    } else if (kind == "entity") {
        if (const MapEntity* entity = registry.findEntity(id)) {
            out = entityJson(*entity);
            if (entity->type == "spawnpoint") out["source"] = "map_spawnpoint";
            else out["source"] = "authored_entity";
            found = true;
        }
    } else if (kind == "rope" || kind == "constraint" ||
               kind == "point" || kind == "rod" || kind == "spring" ||
               kind == "hinge" || kind == "motor" || kind == "weld") {
        if (const AuthoredConstraint* constraint = registry.findConstraint(id)) {
            out = constraintJson(*constraint);
            found = true;
        }
    } else if (kind == "attachment") {
        for (const MapAttachment& attachment : config.attachments) {
            if (attachment.id != id) continue;
            out = attachmentJson(attachment);
            out["source"] = "authored_child";
            found = true;
            break;
        }
    } else if (kind == "glb") {
        const MapGLBObjectOverride* override =
            registry.findGLBObjectOverride(id);
        const MapGLBObject* meshObject = nullptr;
        if (worldIsLoaded()) {
            for (const MapGLBObject& object :
                 mimita::game::worldPtr()->render().mesh.objects) {
                if (object.id == id) { meshObject = &object; break; }
            }
        }
        if (override) out = glbObjectJson(*override);
        if (meshObject) {
            const json mesh = glbMeshObjectJson(*meshObject);
            if (!override) {
                out = mesh;
            } else {
                out["node_index"] = mesh["node_index"];
                out["base_position"] = mesh["base_position"];
                out["bounds_min"] = mesh["bounds_min"];
                out["bounds_max"] = mesh["bounds_max"];
                out["vertex_count"] = mesh["vertex_count"];
                if (!out.contains("material") || out["material"].get<std::string>().empty())
                    out["material"] = mesh["material"];
                out["loaded_visible"] = mesh["visible"];
                out["loaded_collision"] = mesh["collision"];
            }
            found = true;
        } else if (override) {
            found = true;
        }
    } else if (kind == "spawnpoint") {
        if (worldIsLoaded()) {
            const World& world = *mimita::game::worldPtr();
            for (std::size_t i = 0; i < world.spawnPoints.size(); ++i) {
                if (inheritedSpawnId(world, i) != id) continue;
                out = inheritedSpawnJson(world, i);
                found = true;
                break;
            }
        }
    } else if (kind == "folder") {
        const MapObjectGroup* group = nullptr;
        if (findFolder(id, group)) {
            out = folderJson(*group);
            found = true;
        }
    } else if (kind == "vehicle") {
        if (const MapVehicleSpawn* vehicle = registry.findVehicle(id)) {
            out = vehicleJson(*vehicle);
            found = true;
        }
    } else if (kind == "bombsite" || kind == "bomb_site") {
        if (const BombSite* site = registry.findSite(id)) {
            out = bombSiteJson(*site);
            found = true;
        }
    } else if (kind == "route") {
        if (const PayloadRoutePoint* route =
                registry.findPayloadRoutePoint(id)) {
            out = routePointJson(*route);
            found = true;
        }
    } else if (kind == "cart") {
        if (id == "cart_origin" && config.payload.hasCartOrigin) {
            out = json{{"kind", "cart"}, {"id", "cart_origin"},
                       {"position", vec3Json(config.payload.cartOrigin)},
                       {"yaw", config.payload.cartYaw}};
            found = true;
        }
    } else if (kind == "goal") {
        for (const ArenaGoalConfig& goal : config.arena.goals) {
            if (goal.id != id) continue;
            out = goalVolumeJson(goal);
            found = true;
            break;
        }
    } else if (kind == "authored_actor") {
        if (const AuthoredActor* actor = registry.findAuthoredActor(id)) {
            out = authoredActorJson(*actor);
            found = true;
        }
    } else if (kind == "zone" || kind == "generation_zone") {
        for (const GenerationZone& zone : config.generationZones) {
            if (zone.id != id) continue;
            out = zoneJson(zone);
            found = true;
            break;
        }
    } else if (kind == "chunk") {
        for (const AuthoredChunk& chunk : config.chunks) {
            if (chunk.id != id) continue;
            out = chunkJson(chunk);
            found = true;
            break;
        }
    } else if (kind == "chunk_part" || kind == "chunk_connector" ||
               kind == "chunk_spawn") {
        const std::size_t slash = id.find('/');
        if (slash != std::string::npos) {
            const std::string chunkId = id.substr(0, slash);
            const std::string itemId = id.substr(slash + 1);
            for (const AuthoredChunk& chunk : config.chunks) {
                if (chunk.id != chunkId) continue;
                if (kind == "chunk_part") {
                    for (const ChunkPart& part : chunk.parts)
                        if (part.id == itemId) { out = chunkPartJson(chunk, part); found = true; break; }
                } else if (kind == "chunk_connector") {
                    for (const AuthoredChunkConnector& connector : chunk.connectors)
                        if (connector.id == itemId) { out = chunkConnectorJson(chunk, connector); found = true; break; }
                } else {
                    for (const ChunkSpawnPoint& spawn : chunk.spawnPoints)
                        if (spawn.id == itemId) { out = chunkSpawnJson(chunk, spawn); found = true; break; }
                }
                break;
            }
        }
    }
    if (!found) return false;
    out["kind"] = kind == "bomb_site" ? std::string("bombsite") : kind;
    out["id"] = id;
    out["path"] = localObjectPath(kind, id);
    return true;
}

bool findIdentityByRawId(const std::string& id, std::string& kind, std::string& foundId)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const MapObjectiveConfig& config = registry.current();
    for (const MapAttachment& attachment : config.attachments)
        if (attachment.id == id) { kind = "attachment"; foundId = id; return true; }
    for (const AuthoredConstraint& constraint : config.constraints)
        if (constraint.id == id) { kind = "rope"; foundId = id; return true; }
    if (id == "cart_origin" && config.payload.hasCartOrigin) {
        kind = "cart"; foundId = id; return true;
    }
    for (const BombSite& site : config.bombSites)
        if (site.id == id) { kind = "bombsite"; foundId = id; return true; }
    for (const ArenaGoalConfig& goal : config.arena.goals)
        if (goal.id == id) { kind = "goal"; foundId = id; return true; }
    for (const PayloadRoutePoint& route : config.payload.route)
        if (route.id == id) { kind = "route"; foundId = id; return true; }
    if (worldIsLoaded()) {
        const World& world = *mimita::game::worldPtr();
        for (const MapGLBObject& object : world.render().mesh.objects)
            if (object.id == id) { kind = "glb"; foundId = id; return true; }
        for (std::size_t i = 0; i < world.spawnPoints.size(); ++i)
            if (inheritedSpawnId(world, i) == id) {
                kind = "spawnpoint"; foundId = id; return true;
            }
    }
    for (const MapGLBObjectOverride& object : config.glbObjects)
        if (object.id == id) { kind = "glb"; foundId = id; return true; }
    for (const MapEntity& entity : config.entities)
        if (entity.id == id) { kind = "entity"; foundId = id; return true; }
    for (const AuthoredActor& actor : config.authoredActors)
        if (actor.id == id) { kind = "authored_actor"; foundId = id; return true; }
    for (const AuthoredBlock& block : config.blocks)
        if (block.id == id) { kind = "block"; foundId = id; return true; }
    for (const MapVehicleSpawn& vehicle : config.vehicles)
        if (vehicle.id == id) { kind = "vehicle"; foundId = id; return true; }
    for (const GenerationZone& zone : config.generationZones)
        if (zone.id == id) { kind = "zone"; foundId = id; return true; }
    for (const AuthoredChunk& chunk : config.chunks) {
        if (chunk.id == id) { kind = "chunk"; foundId = id; return true; }
        for (const ChunkPart& part : chunk.parts)
            if (chunk.id + "/" + part.id == id) {
                kind = "chunk_part"; foundId = id; return true;
            }
        for (const AuthoredChunkConnector& connector : chunk.connectors)
            if (chunk.id + "/" + connector.id == id) {
                kind = "chunk_connector"; foundId = id; return true;
            }
        for (const ChunkSpawnPoint& spawn : chunk.spawnPoints)
            if (chunk.id + "/" + spawn.id == id) {
                kind = "chunk_spawn"; foundId = id; return true;
            }
    }
    for (const MapObjectGroup& group : config.objectGroups) {
        if (group.type == "folder" && group.id == id) {
            kind = "folder"; foundId = id; return true;
        }
    }
    return false;
}

bool resolveIdentity(const std::string& target, std::string& kind,
                     std::string& id, json* detail = nullptr)
{
    std::string parsedKind, parsedId;
    if (target.rfind("world/", 0) == 0) {
        if (!parsePathTail(target, parsedKind, parsedId)) return false;
        json local;
        if (!describeObject(parsedKind, parsedId, local)) return false;
        kind = parsedKind;
        id = parsedId;
        if (detail) *detail = std::move(local);
        return true;
    }
    std::string rawKind, rawId;
    if (!findIdentityByRawId(target, rawKind, rawId)) return false;
    json local;
    if (!describeObject(rawKind, rawId, local)) return false;
    kind = rawKind;
    id = rawId;
    if (detail) *detail = std::move(local);
    return true;
}

bool readTarget(const json& request, std::string& target, std::string& error)
{
    if (request.contains("path") && request["path"].is_string() &&
        !request["path"].get<std::string>().empty()) {
        target = request["path"].get<std::string>();
        return true;
    }
    if (request.contains("id") && request["id"].is_string() &&
        !request["id"].get<std::string>().empty()) {
        target = request["id"].get<std::string>();
        return true;
    }
    error = "target_required";
    return false;
}

bool readBoolValue(const json& value, bool& out)
{
    if (value.is_boolean()) {
        out = value.get<bool>();
        return true;
    }
    if (value.is_number_integer()) {
        const int n = value.get<int>();
        if (n == 0 || n == 1) { out = n != 0; return true; }
        return false;
    }
    if (value.is_string()) {
        std::string text = value.get<std::string>();
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        if (text == "1" || text == "true" || text == "on" || text == "yes") {
            out = true;
            return true;
        }
        if (text == "0" || text == "false" || text == "off" || text == "no") {
            out = false;
            return true;
        }
    }
    return false;
}

json selectedRefJson(const EditorObjectRef& ref)
{
    const std::string kind = editorKindName(static_cast<int>(ref.kind));
    json out{{"kind", kind}, {"id", ref.id},
             {"path", localObjectPath(kind, ref.id)}};
    json detail;
    if (describeObject(kind, ref.id, detail)) {
        if (detail.contains("name")) out["name"] = detail["name"];
        if (detail.contains("type")) out["object_type"] = detail["type"];
    }
    return out;
}

json selectionResultJson(MapEditor& editor)
{
    json objects = json::array();
    json ids = json::array();
    json paths = json::array();
    for (const EditorObjectRef& ref : snapshotSelection(editor)) {
        const json item = selectedRefJson(ref);
        ids.push_back(item["id"]);
        paths.push_back(item["path"]);
        objects.push_back(item);
    }
    json primary = objects.empty() ? json(nullptr) : objects.front();
    return json{{"count", objects.size()}, {"ids", ids}, {"paths", paths},
                {"objects", objects}, {"primary", primary},
                {"map_revision", MapConfigRegistry::instance().revision()}};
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
                 {"description", "Create an authored part with stable id"},
                 {"args", {{"id", "string"},
                           {"shape", "box|sphere|wedge|cylinder|cone|ladder"},
                           {"position", "vec3 metres"}, {"size", "vec3 metres"},
                           {"rotation", "vec3 degrees optional"},
                           {"anchored", "bool"}, {"density", "kg/m^3"},
                           {"name", "string optional"}, {"color", "vec4 optional"}}}},
            json{{"op", "world.shape"}, {"capability", "editor.world"},
                 {"description", "Change an authored block's shape and optional shape parameters"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"},
                           {"shape", "box|sphere|wedge|cylinder|cone|ladder"},
                           {"arc", "degrees optional"}, {"segments", "int optional"},
                           {"convex", "0|1 optional"}, {"axis", "0|1|2 optional"},
                           {"radius_top", "metres optional"}, {"flip", "0|1 optional"}}}},
            json{{"op", "world.connect"}, {"capability", "editor.world"},
                 {"description", "Create a physical rope constraint between two block ids"},
                 {"args", {{"id", "string"}, {"from", "block id"}, {"to", "block id"},
                           {"length", "metres > 0"}}}},
            json{{"op", "world.constraint_create"}, {"capability", "editor.world"},
                 {"description", "Create a physical constraint between two stable block/attachment endpoints"},
                 {"args", {{"id", "string optional"},
                           {"type", "rope|point|rod|spring|hinge|motor|weld"},
                           {"from", "block or attachment id"},
                           {"to", "block or attachment id"},
                           {"length", "rope max metres optional"},
                           {"rest_length", "rod/spring metres; 0 = authored separation"},
                           {"stiffness", "spring N/m"}, {"damping", "spring N*s/m"},
                           {"max_force", "spring cap N optional"},
                           {"axis", "hinge/motor world axis vector"},
                           {"motor_speed", "rad/s"}, {"motor_max_force", "N*m"},
                           {"break_force", "spring break force N optional"},
                           {"enabled", "bool optional"}}}},
            json{{"op", "world.constraint_set"}, {"capability", "editor.world"},
                 {"description", "Update endpoints or parameters of an authored constraint through MapEditor with one undo entry"},
                 {"args", {{"id", "constraint id"}, {"from", "optional"},
                           {"to", "optional"}, {"enabled", "optional bool"},
                           {"length", "optional"}, {"rest_length", "optional"},
                           {"stiffness", "optional"}, {"damping", "optional"},
                           {"max_force", "optional"}, {"axis", "optional vec3"},
                           {"motor_speed", "optional"},
                           {"motor_max_force", "optional"},
                           {"break_force", "optional"}}}},
            json{{"op", "world.constraint_delete"}, {"capability", "editor.world"},
                 {"args", {{"id", "constraint id"}}}},
            json{{"op", "world.inspect"}, {"capability", "editor.world"},
                 {"description", "Inspect any addressable authored, GLB, spawnpoint, child, rope or folder object by id or canonical path"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"}}}},
            json{{"op", "world.list"}, {"capability", "editor.world"},
                 {"description", "List every addressable editor object with stable id, kind and path"}},
            json{{"op", "world.selection"}, {"capability", "editor.world"},
                 {"description", "Return selected stable ids and paths without changing selection"}},
            json{{"op", "world.select"}, {"capability", "editor.world"},
                 {"description", "Select one object by stable id or canonical path; optional additive selection"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"},
                           {"additive", "bool (default false)"}}}},
            json{{"op", "world.rename"}, {"capability", "editor.world"},
                 {"description", "Rename one object's display name through MapEditor with one undo entry"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"},
                           {"name", "string"}}}},
            json{{"op", "world.delete"}, {"capability", "editor.world"},
                 {"description", "Delete one object through MapEditor with one undo entry"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"}}}},
            json{{"op", "world.set_property"}, {"capability", "editor.world"},
                 {"description", "Set one authored object property through MapEditor with one undo entry"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"},
                           {"property", "enabled|visible|collision|anchored|name"},
                           {"value", "bool or string"}}}},
            json{{"op", "world.group_model"}, {"capability", "editor.world"},
                 {"description", "Group selected object ids into one Model or Folder"},
                 {"args", {{"id", "model id optional"}, {"name", "string optional"},
                           {"type", "model|folder optional"},
                           {"members", "array of stable ids or canonical paths"}}}},
            json{{"op", "world.set_primary"}, {"capability", "editor.world"},
                 {"description", "Set a Model primary part by stable member id"},
                 {"args", {{"id", "model id optional"},
                           {"member", "member stable id or canonical path"}}}},
            json{{"op", "world.folder_create"}, {"capability", "editor.world"},
                 {"description", "Create an organization folder from selected/member objects through MapEditor"},
                 {"args", {{"name", "string optional"},
                           {"parent", "folder path/id optional (requires MapEditor folder API)"},
                           {"members", "array of stable ids or paths optional"}}}},
            json{{"op", "world.move_to_folder"}, {"capability", "editor.world"},
                 {"description", "Move an organization object into a folder or root (requires MapEditor folder API)"},
                 {"args", {{"id", "stable id or canonical path"},
                           {"path", "canonical path alias for id"},
                           {"folder", "folder path/id or root"}}}},
            json{{"op", "world.folder_move"}, {"capability", "editor.world"},
                 {"description", "Reparent an organization folder (requires MapEditor folder API)"},
                 {"args", {{"id", "folder id or path"},
                           {"parent", "folder path/id or root"}}}},
            json{{"op", "world.reparent_folder"}, {"capability", "editor.world"},
                 {"description", "Alias for world.folder_move"},
                 {"args", {{"id", "folder id or path"},
                           {"parent", "folder path/id or root"}}}},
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

struct AuthoredBlockSnapshot
{
    glm::vec3 position{0.0f};
    glm::vec3 rotation{0.0f};
    glm::vec3 size{0.0f};
    std::string shape;
    bool collision = true;
};

struct AuthoredRuntimeState
{
    std::string signature;
    std::string mapId;
    std::string projectId;
    std::vector<std::uint32_t> constraints;
    std::vector<std::uint32_t> entities;
    std::unordered_map<std::string, std::uint32_t> blockEntities;
    std::unordered_map<std::string, std::uint32_t> constraintRuntime;
    // Authored properties last pushed to each surviving runtime body. Used to
    // distinguish an authored transform edit from unrelated registry edits so
    // a simulated body keeps its pose/velocity unless its own Part changed.
    std::unordered_map<std::string, AuthoredBlockSnapshot> blockSnapshots;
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
    state.constraintRuntime.clear();
    state.blockSnapshots.clear();
}

static bool constraintKindSupported(const std::string& kind)
{
    return kind == "rope" || kind == "point" || kind == "rod" ||
           kind == "spring" || kind == "hinge" || kind == "motor" ||
           kind == "weld";
}

static glm::vec3 runtimeAnchorWorld(const PhysicalEntity* entity,
                                    const glm::vec3& localAnchor)
{
    return entity ? glm::vec3(entity->transform[3]) +
                        entity->orientation * localAnchor
                  : localAnchor;
}

static glm::vec3 runtimeAxisWorld(const PhysicalEntity* entity,
                                  const glm::vec3& localAxis)
{
    glm::vec3 axis = entity ? entity->orientation * localAxis : localAxis;
    const float lengthSq = glm::dot(axis, axis);
    return lengthSq > 1.0e-8f ? axis / std::sqrt(lengthSq)
                              : glm::vec3(0.0f, 1.0f, 0.0f);
}

static bool blockIsDynamic(const MapConfigRegistry& registry,
                           const std::string& blockId)
{
    const AuthoredBlock* block = registry.findBlock(blockId);
    return block && block->enabled && !block->anchored && block->collision;
}

static AuthoredBlockSnapshot authBlockSnapshot(const AuthoredBlock& block)
{
    AuthoredBlockSnapshot snapshot;
    snapshot.position = block.position;
    snapshot.rotation = block.rotationEuler;
    snapshot.size = block.size;
    snapshot.shape = block.shape;
    snapshot.collision = block.collision;
    return snapshot;
}

static bool sameAuthoredSnapshot(const AuthoredBlockSnapshot& a,
                                 const AuthoredBlockSnapshot& b)
{
    return glm::length(a.position - b.position) <= 1e-5f &&
           glm::length(a.rotation - b.rotation) <= 1e-4f &&
           glm::length(a.size - b.size) <= 1e-5f &&
           a.shape == b.shape && a.collision == b.collision;
}

static bool buildAuthoredPartSpec(const MapConfigRegistry& registry,
                                  const AuthoredBlock& block,
                                  PartSpawnSpec& spec)
{
    spec = PartSpawnSpec{};
    spec.motion = PhysicalEntityMotion::Dynamic;
    AuthoredEndpointFrame blockFrame;
    const glm::quat blockRotation =
        registry.resolveAuthoredEndpoint(block.id, blockFrame)
            ? glm::normalize(blockFrame.blockRotation)
            : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    spec.transform = glm::translate(glm::mat4(1.0f), block.position) *
                     glm::mat4_cast(blockRotation);
    const glm::vec3 s = glm::abs(block.size);
    const bool sphereShape = block.shape == "sphere";
    const bool uniformSphere = sphereShape &&
        std::fabs(s.x - s.y) <= 1e-3f && std::fabs(s.x - s.z) <= 1e-3f;
    if (uniformSphere) {
        spec.shape = PhysicalEntityShape::Sphere;
        // Authored sphere size is its radius in the shared shape generator.
        spec.halfExtents = glm::vec3(std::max(0.05f, s.x));
    } else if (block.shape.empty() || block.shape == "box") {
        spec.shape = PhysicalEntityShape::Box;
        spec.halfExtents = glm::max(s * 0.5f, glm::vec3(0.05f));
    } else {
        // Exact authored surface: cone/cylinder/wedge/profile/boolean and
        // non-uniform ellipsoid use the same triangles as render and collision.
        AuthoredBlock local = block;
        local.position = glm::vec3(0.0f);
        local.rotationEuler = glm::vec3(0.0f);
        std::vector<CollisionTriangle> localTriangles;
        if (!buildAuthoredBlockWorldTriangles(local, localTriangles))
            return false;
        glm::vec3 lo(std::numeric_limits<float>::max());
        glm::vec3 hi(std::numeric_limits<float>::lowest());
        for (const CollisionTriangle& tri : localTriangles)
            for (const glm::vec3& v : {tri.a, tri.b, tri.c}) {
                lo = glm::min(lo, v);
                hi = glm::max(hi, v);
            }
        spec.shape = PhysicalEntityShape::TriangleMesh;
        spec.localTriangles = std::move(localTriangles);
        spec.halfExtents = glm::max((hi - lo) * 0.5f, glm::vec3(0.05f));
    }
    // Stable authored identity plus compact shape parameters travel in the
    // existing replication modelPath field so every mirror keeps the authored
    // id and can build the exact shape even before its map snapshot arrives.
    char descriptor[128];
    const std::string shapeName = block.shape.empty() ? "box" : block.shape;
    const int written = std::snprintf(
        descriptor, sizeof(descriptor),
        "authored-block:%s|s=%s|z=%.4g,%.4g,%.4g|a=%d|rt=%.4g|g=%d|c=%.4g|v=%d|f=%d",
        block.id.c_str(), shapeName.c_str(),
        block.size.x, block.size.y, block.size.z,
        block.profileAxis, block.radiusTop, block.segments,
        block.arcDegrees, block.convex ? 1 : 0,
        block.profileFlip ? 1 : 0);
    if (written > 0 && written < static_cast<int>(sizeof(descriptor)))
        spec.modelPath = descriptor;
    else
        spec.modelPath = "authored-block:" + block.id;
    spec.density = std::max(0.001f, block.density);
    spec.friction = block.friction;
    spec.restitution = block.restitution;
    spec.linearDamping = 0.05f;
    spec.angularDamping = 0.2f;
    spec.gravityScale = 1.0f;
    spec.serverSimulated = true;
    spec.replicate = true;
    spec.collidesWithActors = false;
    spec.persistenceId = "authored-block:" + block.id;
    return true;
}

static void applyAuthoredPartMass(PhysicalEntity& entity,
                                  const PartSpawnSpec& spec)
{
    entity.density = std::isfinite(spec.density) && spec.density > 0.0f
        ? spec.density : 1.0f;
    float volume = 1.0f;
    if (spec.shape == PhysicalEntityShape::Sphere) {
        const float radius = std::max(0.001f, spec.halfExtents.x);
        volume = (4.0f / 3.0f) * 3.14159265358979323846f *
                 radius * radius * radius;
    } else {
        const glm::vec3 dimensions =
            glm::max(spec.halfExtents * 2.0f, glm::vec3(0.001f));
        volume = dimensions.x * dimensions.y * dimensions.z;
    }
    entity.mass = std::max(entity.density * volume, 0.0001f);
    refreshEntityMassProperties(entity);
}

static void applyAuthoredBlockToBody(PhysicalEntity& entity,
                                     const PartSpawnSpec& spec)
{
    entity.shape = spec.shape;
    entity.transform = spec.transform;
    entity.previousTransform = spec.transform;
    entity.orientation =
        glm::normalize(glm::quat_cast(glm::mat3(spec.transform)));
    entity.halfExtents = spec.halfExtents;
    entity.localTriangles = spec.localTriangles;
    // Invalidate the cached world-surface triangles for this entity id.
    ++entity.destructible.geometryRevision;
    entity.friction = spec.friction;
    entity.restitution = spec.restitution;
    entity.linearDamping = spec.linearDamping;
    entity.angularDamping = spec.angularDamping;
    entity.gravityScale = spec.gravityScale;
    entity.modelPath = spec.modelPath;
    entity.velocity = glm::vec3(0.0f);
    entity.angularVelocity = glm::vec3(0.0f);
    entity.sleeping = false;
    entity.sleepTicks = 0;
    entity.sleepAnchorValid = false;
    applyAuthoredPartMass(entity, spec);
}

void syncRuntime(AuthoredRuntimeState& state, std::uint32_t tick)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    // The authored preview owns unanchored blocks while the Map Editor is in
    // editing mode. Dynamic physical bodies are created only while simulation
    // is active (Play Test or editor Play), otherwise the same Part would have
    // a static editor copy and a second simulated/rendered body.
    const bool editorOwnedSimulation =
        MapEditor::instance().active() || MapEditor::instance().playtestActive();
    if (!MimitaEditor::authoredPhysicsPreviewActive() &&
        editorOwnedSimulation) {
        if (!state.entities.empty() || !state.constraints.empty() ||
            !state.blockEntities.empty()) {
            clearRuntime(state);
            state.signature.clear();
            emitEvent("editor.runtime.reset", "editor-runtime",
                      "authored physics runtime cleared while editor preview inactive",
                      {{"reason", "editor_preview_inactive"},
                       {"generation", state.generation}});
        }
        return;
    }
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
            const std::uint32_t removedId = it->second;
            PhysicalEntity* body =
                PhysicalEntitySystem::instance().find(removedId);
            glm::vec3 frozenPosition(0.0f);
            glm::vec3 frozenRotation(0.0f);
            bool wroteBackPose = false;
            // Re-anchoring stops the same logical Part at its current valid
            // simulated pose; the authored record remains the single owner.
            if (block && block->anchored && block->enabled && body) {
                frozenPosition = glm::vec3(body->transform[3]);
                frozenRotation = glm::degrees(
                    glm::eulerAngles(glm::normalize(body->orientation)));
                if (AuthoredBlock* mutableBlock =
                        registry.findBlockMutable(it->first)) {
                    mutableBlock->position = frozenPosition;
                    mutableBlock->rotationEuler = frozenRotation;
                    registry.markChanged();
                    wroteBackPose = true;
                }
            }
            PhysicalEntitySystem::instance().remove(removedId);
            state.entities.erase(std::remove(state.entities.begin(),
                                             state.entities.end(), removedId),
                                 state.entities.end());
            state.blockSnapshots.erase(it->first);
            emitEvent("map-editor.authored.body.removed", it->first,
                      "authored part stopped simulating; stable authored id kept",
                      {{"authored_id", it->first},
                       {"runtime_body_id", removedId},
                       {"persistence_id", "authored-block:" + it->first},
                       {"anchored", block ? block->anchored : true},
                       {"wrote_back_pose", wroteBackPose},
                       {"frozen_position", vec3Json(frozenPosition)},
                       {"frozen_rotation", vec3Json(frozenRotation)},
                       {"map_id", registry.mapId()},
                       {"server_tick", tick}});
            it = state.blockEntities.erase(it);
        } else {
            if (PhysicalEntity* entity = PhysicalEntitySystem::instance().find(it->second)) {
                PartSpawnSpec spec;
                const AuthoredBlockSnapshot currentSnapshot = authBlockSnapshot(*block);
                const auto snapIt = state.blockSnapshots.find(it->first);
                const bool authoredChanged = snapIt == state.blockSnapshots.end() ||
                    !sameAuthoredSnapshot(snapIt->second, currentSnapshot);
                if (authoredChanged &&
                    buildAuthoredPartSpec(registry, *block, spec)) {
                    // Same runtime body id: an authored transform/size edit
                    // updates the existing body instead of removing/recreating
                    // it, preserving identity and endpoint references.
                    applyAuthoredBlockToBody(*entity, spec);
                    if (block->massOverride > 0.0f)
                        entity->mass = block->massOverride;
                    state.blockSnapshots[it->first] = currentSnapshot;
                    emitEvent("map-editor.authored.body.updated", it->first,
                              "authored transform/size applied to existing runtime body",
                              {{"authored_id", it->first},
                               {"runtime_body_id", entity->id},
                               {"shape", static_cast<int>(entity->shape)},
                               {"position", vec3Json(block->position)},
                               {"rotation", vec3Json(block->rotationEuler)},
                               {"size", vec3Json(block->size)},
                               {"anchored", block->anchored},
                               {"map_id", registry.mapId()},
                               {"map_revision", registry.revision()},
                               {"server_tick", tick}});
                } else if (block->massOverride > 0.0f) {
                    entity->mass = block->massOverride;
                }
                ++it;
            } else {
                // Underlying runtime object was cleared (play test, map switch,
                // network shutdown): drop the stale id so the block respawns at
                // its authored pose instead of aliasing a reused entity id.
                const std::uint32_t stale = it->second;
                state.entities.erase(std::remove(state.entities.begin(),
                                                 state.entities.end(), stale),
                                     state.entities.end());
                state.blockSnapshots.erase(it->first);
                it = state.blockEntities.erase(it);
            }
        }
    }

    for (const AuthoredBlock& block : config.blocks) {
        if (!block.enabled || block.anchored || !block.collision) continue;
        if (state.blockEntities.find(block.id) != state.blockEntities.end())
            continue;
        PartSpawnSpec spec;
        if (!buildAuthoredPartSpec(registry, block, spec)) {
            emitEvent("map-editor.authored.body.rejected", block.id,
                      "authored shape geometry unavailable for dynamic body",
                      {{"authored_id", block.id}, {"shape", block.shape},
                       {"map_id", registry.mapId()},
                       {"server_tick", tick}});
            continue;
        }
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
        state.blockSnapshots[block.id] = authBlockSnapshot(block);
        emitEvent("map-editor.authored.body.spawned", block.id,
                  "authored part became the simulated runtime body",
                  {{"authored_id", block.id},
                   {"runtime_body_id", entityId},
                   {"network_id", entity->networkId},
                   {"persistence_id", entity->persistenceId},
                   {"shape", block.shape},
                   {"physics_shape", static_cast<int>(entity->shape)},
                   {"position", vec3Json(block.position)},
                   {"rotation", vec3Json(block.rotationEuler)},
                   {"size", vec3Json(block.size)},
                   {"anchored", block.anchored},
                   {"collision", block.collision},
                   {"map_id", registry.mapId()},
                   {"map_revision", registry.revision()},
                   {"server_tick", tick}});
    }

    // Rebuild constraints from current authored data while preserving body
    // state. ConstraintsSystem owns all solving; this layer only resolves
    // stable endpoint ids/frames into runtime bodies and local anchors/axes.
    for (std::uint32_t id : state.constraints)
        ConstraintSystem::instance().remove(id);
    state.constraints.clear();
    state.constraintRuntime.clear();
    for (const AuthoredConstraint& authored : config.constraints) {
        if (!authored.enabled || !constraintKindSupported(authored.kind))
            continue;
        AuthoredEndpointFrame frameA, frameB;
        if (!registry.resolveAuthoredEndpoint(authored.from, frameA) ||
            !registry.resolveAuthoredEndpoint(authored.to, frameB) ||
            frameA.blockId == frameB.blockId)
            continue;
        const auto fromEntity = state.blockEntities.find(frameA.blockId);
        const auto toEntity = state.blockEntities.find(frameB.blockId);
        const bool fromDynamic = fromEntity != state.blockEntities.end();
        const bool toDynamic = toEntity != state.blockEntities.end();
        if (!fromDynamic && !toDynamic) continue;
        PhysicalEntity* entityA = fromDynamic
            ? PhysicalEntitySystem::instance().find(fromEntity->second) : nullptr;
        PhysicalEntity* entityB = toDynamic
            ? PhysicalEntitySystem::instance().find(toEntity->second) : nullptr;
        if ((fromDynamic && !entityA) || (toDynamic && !entityB)) continue;

        Constraint constraint;
        switch (authored.kind[0]) {
            case 'r':
                if (authored.kind == "rope") {
                    constraint.type = ConstraintType::Rope;
                    constraint.ropeLength = authored.length;
                } else {
                    constraint.type = ConstraintType::Rod;
                }
                break;
            case 'p': constraint.type = ConstraintType::Point; break;
            case 's':
                constraint.type = ConstraintType::Spring;
                constraint.springStiffness = authored.stiffness;
                constraint.springDamping = authored.damping;
                constraint.maxForce = authored.maxForce;
                constraint.breakForce = authored.breakForce;
                break;
            case 'h': constraint.type = ConstraintType::Hinge; break;
            case 'm':
                constraint.type = ConstraintType::Hinge;
                constraint.motorEnabled = true;
                constraint.motorSpeed = authored.motorSpeed;
                constraint.motorMaxForce = authored.motorMaxForce;
                break;
            case 'w': constraint.type = ConstraintType::Fixed; break;
            default: break;
        }
        const float authoredSeparation =
            glm::length(frameB.worldPosition - frameA.worldPosition);
        if (constraint.type == ConstraintType::Rod) {
            constraint.restLength = authored.restLength > 0.0f
                ? authored.restLength : authoredSeparation;
        } else if (constraint.type == ConstraintType::Spring) {
            constraint.restLength = authored.restLength > 0.0f
                ? authored.restLength : authoredSeparation;
        }

        const bool welding = constraint.type == ConstraintType::Fixed;
        const glm::vec3 weldWorldAnchor = frameA.worldPosition;
        if (fromDynamic) {
            constraint.entityA = entityA->id;
            constraint.localAnchorA = welding
                ? inverse(frameA.blockRotation) *
                      (weldWorldAnchor - frameA.blockPosition)
                : frameA.localPosition;
        } else {
            constraint.entityA = 0;
            constraint.localAnchorA = welding
                ? weldWorldAnchor : frameA.worldPosition;
        }
        if (toDynamic) {
            constraint.entityB = entityB->id;
            constraint.localAnchorB = welding
                ? inverse(frameB.blockRotation) *
                      (weldWorldAnchor - frameB.blockPosition)
                : frameB.localPosition;
        } else {
            constraint.entityB = 0;
            constraint.localAnchorB = welding
                ? weldWorldAnchor : frameB.worldPosition;
        }

        if (constraint.type == ConstraintType::Hinge) {
            const float axisLength = glm::length(authored.axis);
            const glm::vec3 worldAxis = axisLength > 1.0e-5f
                ? authored.axis / axisLength : glm::vec3(0.0f, 1.0f, 0.0f);
            constraint.localAxisA = fromDynamic
                ? glm::inverse(frameA.blockRotation) * worldAxis : worldAxis;
            constraint.localAxisB = toDynamic
                ? glm::inverse(frameB.blockRotation) * worldAxis : worldAxis;
        }
        if (welding) {
            // Preserve the current relative orientation at reconciliation.
            if (fromDynamic && toDynamic) {
                constraint.refOrientationA =
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                constraint.refOrientationB = glm::normalize(
                    glm::inverse(entityB->orientation) * entityA->orientation);
            } else if (fromDynamic) {
                constraint.refOrientationA = glm::normalize(
                    glm::inverse(entityA->orientation) * frameB.worldRotation);
                constraint.refOrientationB = frameB.worldRotation;
            } else {
                constraint.refOrientationA = frameA.worldRotation;
                constraint.refOrientationB = glm::normalize(
                    glm::inverse(entityB->orientation) * frameA.worldRotation);
            }
        }
        const std::uint32_t runtimeId =
            ConstraintSystem::instance().add(constraint);
        state.constraints.push_back(runtimeId);
        state.constraintRuntime[authored.id] = runtimeId;
    }

    json constraints = json::array();
    json ropes = json::array();
    for (const AuthoredConstraint& constraint : config.constraints) {
        json item = constraintJson(constraint);
        constraints.push_back(item);
        if (constraint.kind == "rope") ropes.push_back(item);
    }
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
    std::size_t ropeCount = 0;
    for (const AuthoredConstraint& constraint : config.constraints)
        if (constraint.kind == "rope") ++ropeCount;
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
               {"rope_count", ropeCount},
               {"entities", entities},
               {"constraints", constraints},
               {"ropes", ropes}});
}
void sampleRuntime(AuthoredRuntimeState& state, std::uint32_t tick)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const auto& config = registry.current();
    if (config.constraints.empty())
        return;
    const std::uint32_t sinceSpawn = tick - state.resyncTick;
    const std::uint32_t cadence = sinceSpawn < 1200u ? 6u : 60u;
    if (state.sampleCount > 0 && tick % cadence != 0u)
        return;
    const auto& runtimeConstraints =
        ConstraintSystem::instance().constraints();
    for (const AuthoredConstraint& authored : config.constraints) {
        if (!authored.enabled) continue;
        const auto runtimeIt = state.constraintRuntime.find(authored.id);
        if (runtimeIt == state.constraintRuntime.end()) continue;
        const auto constraintIt = std::find_if(
            runtimeConstraints.begin(), runtimeConstraints.end(),
            [&](const Constraint& candidate) {
                return candidate.id == runtimeIt->second;
            });
        if (constraintIt == runtimeConstraints.end()) continue;
        const Constraint& runtime = *constraintIt;
        const PhysicalEntity* entityA = runtime.entityA != 0
            ? PhysicalEntitySystem::instance().find(runtime.entityA) : nullptr;
        const PhysicalEntity* entityB = runtime.entityB != 0
            ? PhysicalEntitySystem::instance().find(runtime.entityB) : nullptr;
        const glm::vec3 fromPos =
            runtimeAnchorWorld(entityA, runtime.localAnchorA);
        const glm::vec3 toPos =
            runtimeAnchorWorld(entityB, runtime.localAnchorB);
        const float distance = glm::length(toPos - fromPos);
        AuthoredEndpointFrame frameA, frameB;
        registry.resolveAuthoredEndpoint(authored.from, frameA);
        registry.resolveAuthoredEndpoint(authored.to, frameB);
        const AuthoredBlock* fromAuthored =
            registry.findBlock(frameA.blockId);
        const AuthoredBlock* toAuthored =
            registry.findBlock(frameB.blockId);

        float targetDistance = 0.0f;
        if (authored.kind == "rope") targetDistance = authored.length;
        else if (authored.kind == "rod" || authored.kind == "spring")
            targetDistance = runtime.restLength;
        const float distanceError = distance - targetDistance;
        const bool anchorKind = authored.kind == "point" ||
            authored.kind == "hinge" || authored.kind == "motor" ||
            authored.kind == "weld";
        const glm::vec3 axisA =
            runtimeAxisWorld(entityA, runtime.localAxisA);
        const glm::vec3 axisB =
            runtimeAxisWorld(entityB, runtime.localAxisB);
        const float axisDot = std::clamp(glm::dot(axisA, axisB), -1.0f, 1.0f);
        const float axisErrorDeg = std::acos(axisDot) * 57.2957795f;
        const glm::vec3 omegaA = entityA ? entityA->angularVelocity : glm::vec3(0.0f);
        const glm::vec3 omegaB = entityB ? entityB->angularVelocity : glm::vec3(0.0f);
        const float relativeAngularSpeed = glm::dot(omegaA - omegaB, axisA);
        float orientationErrorDeg = 0.0f;
        if (authored.kind == "weld") {
            const glm::quat frameRotA = entityA
                ? glm::normalize(entityA->orientation * runtime.refOrientationA)
                : glm::normalize(runtime.refOrientationA);
            const glm::quat frameRotB = entityB
                ? glm::normalize(entityB->orientation * runtime.refOrientationB)
                : glm::normalize(runtime.refOrientationB);
            glm::quat error = glm::normalize(frameRotB * glm::inverse(frameRotA));
            if (error.w < 0.0f) error = -error;
            orientationErrorDeg = 2.0f * std::acos(
                std::clamp(error.w, -1.0f, 1.0f)) * 57.2957795f;
        }

        const PhysicalEntity* dynamic = entityB ? entityB : entityA;
        const bool withinLimit =
            authored.kind != "rope" || distance <= authored.length + 0.25f;
        const bool taut =
            authored.kind != "rope" || distance >= authored.length - 0.25f;
        json fields{
            {"request_id", "editor-runtime"},
            {"project_id", state.projectId},
            {"map_id", registry.mapId()},
            {"constraint_id", authored.id},
            {"constraint_type", authored.kind},
            {"type", authored.kind},
            {"from_id", authored.from}, {"to_id", authored.to},
            {"from_block", frameA.blockId}, {"to_block", frameB.blockId},
            {"from_anchored", fromAuthored ? fromAuthored->anchored : false},
            {"to_anchored", toAuthored ? toAuthored->anchored : false},
            {"runtime_constraint_id", runtime.id},
            {"endpoint_distance_m", distance},
            {"target_distance_m", targetDistance},
            {"distance_error_m", distanceError},
            {"anchor_error_m", anchorKind ? distance : 0.0f},
            {"axis_error_deg", axisErrorDeg},
            {"relative_angular_speed_radps", relativeAngularSpeed},
            {"target_angular_speed_radps", authored.motorSpeed},
            {"orientation_error_deg", orientationErrorDeg},
            {"within_limit", withinLimit},
            {"taut", taut},
            {"from_position_m", vec3Json(fromPos)},
            {"to_position_m", vec3Json(toPos)},
            {"dynamic_position_m",
             dynamic ? vec3Json(glm::vec3(dynamic->transform[3]))
                     : json::array()},
            {"dynamic_velocity_mps",
             dynamic ? vec3Json(dynamic->velocity) : json::array()},
            {"dynamic_angular_velocity_radps",
             dynamic ? vec3Json(dynamic->angularVelocity) : json::array()},
            {"dynamic_mass_kg", dynamic ? dynamic->mass : 0.0f},
            {"dynamic_density_kg_m3", dynamic ? dynamic->density : 0.0f},
            {"dynamic_entity_id", dynamic ? dynamic->id : 0u},
            {"simulation_paused", MimitaEditor::simulationPaused()},
            {"playtest_active", MapEditor::instance().playtestActive()},
            {"server_tick", tick},
            {"runtime_generation", state.generation}};
        if (authored.kind == "rope") {
            const float excess = std::max(0.0f, distance - authored.length);
            fields["rope_id"] = authored.id;
            fields["length_limit_m"] = authored.length;
            fields["excess_m"] = excess;
            emitEvent("editor.rope.sample", "editor-runtime",
                      withinLimit ? "rope endpoint distance within limit tolerance"
                                  : "rope endpoint distance exceeds limit tolerance",
                      fields);
        }
        emitEvent("editor.constraint.sample", "editor-runtime",
                  "authored constraint runtime sample",
                  fields);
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

void resetAuthoredPhysicsRuntime(const char* reason)
{
    AuthoredRuntimeState& state = runtimeState();
    state.signature.clear();
    state.constraints.clear();
    state.entities.clear();
    state.blockEntities.clear();
    state.sampleCount = 0;
    emitEvent("editor.runtime.reset", "editor-runtime",
              "authored physics runtime tracking cleared after engine objects cleared",
              {{"reason", reason ? reason : "unspecified"},
               {"generation", state.generation}});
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
                glm::vec3 rotation(0.0f);
                const bool hasRotation = request.contains("rotation");
                if (ok && hasRotation && !readVec3(request["rotation"], rotation)) {
                    ok = false;
                    error = "invalid_rotation";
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
                    } else {
                        MapEditor& editor = MapEditor::instance();
                        if (hasRotation)
                            editor.setSelectedRotation(rotation);
                        static const struct ParamEntry {
                            const char* key;
                            const char* name;
                        } kParams[] = {
                            {"arc", "arc"}, {"segments", "segments"},
                            {"convex", "convex"}, {"axis", "axis"},
                            {"radius_top", "radius_top"}, {"flip", "flip"}};
                        for (const ParamEntry& param : kParams)
                            if (request.contains(param.key) &&
                                request[param.key].is_number())
                                editor.setSelectedBlockShapeParam(
                                    param.name,
                                    request[param.key].get<float>());
                        if (const AuthoredBlock* block =
                                MapConfigRegistry::instance().findBlock(created))
                            result = blockJson(*block);
                    }
                }
            } else if (op == "world.shape") {
                std::string target, targetError;
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    std::string resolvedKind, resolvedId;
                    const bool resolved =
                        resolveIdentity(target, resolvedKind, resolvedId);
                    const std::string shape =
                        request.value("shape", std::string());
                    if (!editor.selectObject(target)) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "not_found";
                    } else {
                        if (resolved && resolvedKind == "block") {
                            editor.moduleSetSelection(
                                {EditorObjectRef{EditorObjectKind::Block,
                                                 resolvedId}});
                        }
                        if (shape.empty())
                            ok = false, error = "shape_required";
                        else if (!editor.setSelectedBlockShape(shape))
                            ok = false, error = "shape_rejected";
                        else {
                            static const struct ParamEntry {
                                const char* key;
                                const char* name;
                            } kParams[] = {
                                {"arc", "arc"}, {"segments", "segments"},
                                {"convex", "convex"}, {"axis", "axis"},
                                {"radius_top", "radius_top"},
                                {"flip", "flip"}};
                            for (const ParamEntry& param : kParams)
                                if (request.contains(param.key) &&
                                    request[param.key].is_number() &&
                                    !editor.setSelectedBlockShapeParam(
                                        param.name,
                                        request[param.key].get<float>())) {
                                    ok = false;
                                    error = "shape_param_rejected";
                                    break;
                                }
                            if (ok) {
                                const std::string blockId =
                                    resolved && !resolvedId.empty()
                                        ? resolvedId : target;
                                if (const AuthoredBlock* block =
                                        MapConfigRegistry::instance()
                                            .findBlock(blockId))
                                    result = blockJson(*block);
                                else if (!describeObject("block", blockId,
                                                         result)) {
                                    ok = false;
                                    error = "not_found";
                                }
                            }
                        }
                    }
                }
            } else if (op == "world.connect") {
                AuthoredConstraint rope;
                rope.kind = "rope";
                rope.id = request.value("id", std::string());
                rope.from = request.value("from", std::string());
                rope.to = request.value("to", std::string());
                rope.length = request.value("length", 0.0f);
                rope.name = request.value("name", std::string());
                rope.enabled = request.value("enabled", true);
                if (rope.id.empty())
                    rope.id = MapConfigRegistry::instance()
                                  .uniqueConstraintId("rope");
                std::string createError;
                const std::string created =
                    MapEditor::instance().createAuthoredConstraint(rope, createError);
                if (created.empty()) {
                    ok = false;
                    error = createError;
                } else if (const AuthoredConstraint* stored =
                               MapConfigRegistry::instance().findConstraint(created)) {
                    result = constraintJson(*stored);
                }
            } else if (op == "world.constraint_create") {
                AuthoredConstraint constraint;
                constraint.kind = request.value("type",
                    request.value("kind", std::string("point")));
                std::transform(constraint.kind.begin(), constraint.kind.end(),
                    constraint.kind.begin(), [](unsigned char ch) {
                        return static_cast<char>(std::tolower(ch));
                    });
                constraint.id = request.value("id", std::string());
                constraint.from = request.value("from", std::string());
                constraint.to = request.value("to", std::string());
                constraint.name = request.value("name", std::string());
                constraint.enabled = request.value("enabled", true);
                constraint.length = request.value("length", 1.0f);
                constraint.restLength = request.value("rest_length", 0.0f);
                constraint.stiffness = request.value("stiffness", 0.0f);
                constraint.damping = request.value("damping", 0.0f);
                constraint.maxForce = request.value("max_force", 0.0f);
                constraint.motorSpeed = request.value("motor_speed", 0.0f);
                constraint.motorMaxForce =
                    request.value("motor_max_force", 0.0f);
                constraint.breakForce = request.value("break_force", 0.0f);
                if (request.contains("axis"))
                    readVec3(request["axis"], constraint.axis);
                if (constraint.id.empty())
                    constraint.id = MapConfigRegistry::instance()
                                        .uniqueConstraintId(constraint.kind);
                std::string createError;
                const std::string created =
                    MapEditor::instance().createAuthoredConstraint(
                        constraint, createError);
                if (created.empty()) {
                    ok = false;
                    error = createError;
                } else if (const AuthoredConstraint* stored =
                               MapConfigRegistry::instance()
                                   .findConstraint(created)) {
                    result = constraintJson(*stored);
                }
            } else if (op == "world.constraint_set") {
                const std::string id = request.value("id", std::string());
                AuthoredConstraint* current =
                    MapConfigRegistry::instance().findConstraintMutable(id);
                if (!current) {
                    ok = false;
                    error = "constraint_not_found";
                } else {
                    AuthoredConstraint updated = *current;
                    updated.name = request.value("name", updated.name);
                    updated.enabled = request.value("enabled", updated.enabled);
                    updated.length = request.value("length", updated.length);
                    updated.restLength =
                        request.value("rest_length", updated.restLength);
                    updated.stiffness =
                        request.value("stiffness", updated.stiffness);
                    updated.damping = request.value("damping", updated.damping);
                    updated.maxForce =
                        request.value("max_force", updated.maxForce);
                    updated.motorSpeed =
                        request.value("motor_speed", updated.motorSpeed);
                    updated.motorMaxForce = request.value(
                        "motor_max_force", updated.motorMaxForce);
                    updated.breakForce =
                        request.value("break_force", updated.breakForce);
                    if (request.contains("axis"))
                        readVec3(request["axis"], updated.axis);
                    if (request.contains("from"))
                        updated.from = request.value("from", updated.from);
                    if (request.contains("to"))
                        updated.to = request.value("to", updated.to);
                    std::string updateError;
                    if (!MapEditor::instance().updateAuthoredConstraint(
                            updated, updateError)) {
                        ok = false;
                        error = updateError;
                    } else if (const AuthoredConstraint* stored =
                                   MapConfigRegistry::instance()
                                       .findConstraint(id)) {
                        result = constraintJson(*stored);
                    }
                }
            } else if (op == "world.constraint_delete") {
                const std::string id = request.value("id", std::string());
                if (!MapEditor::instance().deleteAuthoredConstraint(id, error)) {
                    ok = false;
                } else {
                    result = json{{"id", id}, {"deleted", true}};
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
                } else if (const AuthoredConstraint* rope =
                               MapConfigRegistry::instance().findRope(id)) {
                    result = constraintJson(*rope);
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
                        {"network_id", entity.networkId},
                        {"server_driven", entity.serverDriven},
                        {"shape", static_cast<int>(entity.shape)},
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
            } else if (op == "world.selection") {
                result = selectionResultJson(MapEditor::instance());
            } else if (op == "world.select") {
                std::string target, targetError;
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    const bool additive = request.value("additive", false);
                    if (!editor.selectObject(target)) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "not_found";
                    } else if (additive) {
                        std::vector<EditorObjectRef> combined = saved;
                        for (const EditorObjectRef& ref : snapshotSelection(editor))
                            if (std::find(combined.begin(), combined.end(), ref) ==
                                combined.end())
                                combined.push_back(ref);
                        if (!editor.moduleSetSelection(combined)) {
                            restoreSelection(editor, saved);
                            ok = false;
                            error = "selection_failed";
                        }
                    }
                    if (ok) result = selectionResultJson(editor);
                }
            } else if (op == "world.rename") {
                std::string target, targetError;
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else if (!request.contains("name") ||
                           !request["name"].is_string()) {
                    ok = false;
                    error = "invalid_name";
                } else {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    std::string resolvedKind, resolvedId;
                    const bool resolved =
                        resolveIdentity(target, resolvedKind, resolvedId);
                    if (!editor.selectObject(target)) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "not_found";
                    } else {
                        if (resolved) {
                            EditorObjectKind exactKind;
                            if (editorKindFromName(resolvedKind, exactKind))
                                editor.moduleSetSelection(
                                    {EditorObjectRef{exactKind, resolvedId}});
                        }
                        const std::string name =
                            request["name"].get<std::string>();
                        if (!editor.setSelectedName(name)) {
                            ok = false;
                            error = "rename_rejected";
                        } else {
                            EditorObjectRef selected;
                            std::string kind = resolvedKind;
                            std::string id = resolvedId;
                            if (kind.empty() && primarySelectionRef(editor, selected)) {
                                kind = editorKindName(static_cast<int>(selected.kind));
                                id = selected.id;
                            }
                            if (!describeObject(kind, id, result)) {
                                result = json{{"id", id}, {"name", name}};
                                if (!kind.empty()) result["kind"] = kind;
                            }
                        }
                        restoreSelection(editor, saved);
                    }
                }
            } else if (op == "world.delete") {
                std::string target, targetError;
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    std::string kind, id;
                    const bool resolved = resolveIdentity(target, kind, id);
                    if (!editor.selectObject(target)) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "not_found";
                    } else {
                        EditorObjectKind exactKind;
                        if (resolved && editorKindFromName(kind, exactKind))
                            editor.moduleSetSelection(
                                {EditorObjectRef{exactKind, id}});
                        if (!resolved) {
                            EditorObjectRef selected;
                            if (primarySelectionRef(editor, selected)) {
                                kind = editorKindName(static_cast<int>(selected.kind));
                                id = selected.id;
                            }
                        }
                        static const char* kDeletableKinds[] = {
                            "entity", "attachment", "authored_actor", "rope",
                            "block", "glb", "vehicle", "route", "bombsite",
                            "goal", "cart", "chunk", "chunk_part",
                            "chunk_connector", "chunk_spawn", "folder"};
                        bool deletable = false;
                        for (const char* candidate : kDeletableKinds)
                            if (kind == candidate) { deletable = true; break; }
                        if (kind == "actor") {
                            ok = false;
                            error = "read_only";
                        } else if (kind == "spawnpoint") {
                            ok = false;
                            error = "map_editor_spawnpoint_api_missing";
                            result = json{{"required_api",
                                           "MapEditor::deleteSpawnPoint override/disable"}};
                        } else if (!deletable) {
                            ok = false;
                            error = "unsupported_kind";
                        } else {
                            const std::string deletedPath = localObjectPath(kind, id);
                            editor.deleteEdit();
                            json after;
                            bool stillExists = describeObject(kind, id, after);
                            if (stillExists && kind == "glb" &&
                                after.value("deleted", false))
                                stillExists = false;
                            if (stillExists) {
                                ok = false;
                                error = "delete_rejected";
                            } else {
                                result = json{{"deleted", true}, {"kind", kind},
                                              {"id", id}, {"path", deletedPath},
                                              {"map_revision",
                                               MapConfigRegistry::instance().revision()}};
                            }
                        }
                        std::vector<EditorObjectRef> filtered;
                        for (const EditorObjectRef& ref : saved) {
                            if (ref.id == id &&
                                editorKindName(static_cast<int>(ref.kind)) == kind)
                                continue;
                            filtered.push_back(ref);
                        }
                        restoreSelection(editor, filtered);
                    }
                }
            } else if (op == "world.set_property") {
                std::string target, targetError;
                const std::string property =
                    request.value("property", std::string());
                bool boolValue = false;
                std::string nameValue;
                bool valueValid = false;
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else if (property.empty()) {
                    ok = false;
                    error = "property_required";
                } else if (property == "name") {
                    valueValid = request.contains("value") &&
                                 request["value"].is_string();
                    if (valueValid) nameValue = request["value"].get<std::string>();
                    if (!valueValid) { ok = false; error = "invalid_value"; }
                } else if (property == "enabled" || property == "visible" ||
                           property == "collision" || property == "anchored") {
                    valueValid = request.contains("value") &&
                                 readBoolValue(request["value"], boolValue);
                    if (!valueValid) { ok = false; error = "invalid_value"; }
                } else {
                    ok = false;
                    error = "unsupported_property";
                }
                if (ok) {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    std::string resolvedKind, resolvedId;
                    const bool resolved =
                        resolveIdentity(target, resolvedKind, resolvedId);
                    if (!editor.selectObject(target)) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "not_found";
                    } else if (resolvedKind == "spawnpoint") {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "map_editor_spawnpoint_api_missing";
                        result = json{{"required_api",
                                       "MapEditor per-world inherited spawnpoint override"}};
                    } else {
                        if (resolved) {
                            EditorObjectKind exactKind;
                            if (editorKindFromName(resolvedKind, exactKind))
                                editor.moduleSetSelection(
                                    {EditorObjectRef{exactKind, resolvedId}});
                        }
                        bool applied = false;
                        if (property == "name") {
                            applied = editor.setSelectedName(nameValue);
                        } else if (property == "enabled") {
                            applied = editor.setSelectedEnabled(boolValue);
                        } else if (property == "visible") {
                            applied = editor.setSelectedVisible(boolValue);
                        } else if (property == "collision") {
                            applied = editor.setSelectedCollision(boolValue);
                        } else if (property == "anchored") {
                            applied = editor.setSelectedAnchored(boolValue);
                        }
                        std::string kind = resolvedKind;
                        std::string id = resolvedId;
                        EditorObjectRef selected;
                        if (kind.empty() && primarySelectionRef(editor, selected)) {
                            kind = editorKindName(static_cast<int>(selected.kind));
                            id = selected.id;
                        }
                        json currentDetail;
                        const bool haveCurrent =
                            describeObject(kind, id, currentDetail);
                        if (!applied && haveCurrent) {
                            // MapEditor setters return false when the value is
                            // already in the requested state; treat that as an
                            // idempotent no-op if the field matches.
                            if (property == "name" &&
                                currentDetail.contains("name") &&
                                currentDetail["name"].is_string() &&
                                currentDetail["name"].get<std::string>() == nameValue) {
                                applied = true;
                            } else if (currentDetail.contains(property) &&
                                       currentDetail[property].is_boolean() &&
                                       currentDetail[property].get<bool>() == boolValue) {
                                applied = true;
                            }
                        }
                        if (!applied) {
                            ok = false;
                            error = "property_not_supported";
                        } else {
                            if (haveCurrent) result = currentDetail;
                            else result = json{{"kind", kind}, {"id", id}};
                            result["property"] = property;
                            if (property == "name") result["value"] = nameValue;
                            else result["value"] = boolValue;
                        }
                        restoreSelection(editor, saved);
                    }
                }
            } else if (op == "world.group_model") {
                MapEditor& editor = MapEditor::instance();
                const auto saved = snapshotSelection(editor);
                const std::string type =
                    request.value("type", std::string("model"));
                const std::string name =
                    request.value("name", std::string());
                if ((type != "model" && type != "folder") ||
                    !request.contains("members") ||
                    !request["members"].is_array()) {
                    ok = false;
                    error = "invalid_members";
                } else {
                    std::vector<EditorObjectRef> refs;
                    for (const auto& item : request["members"]) {
                        if (!item.is_string() ||
                            !editor.selectObject(item.get<std::string>())) {
                            ok = false;
                            error = "not_found";
                            break;
                        }
                        const auto snap = snapshotSelection(editor);
                        if (snap.empty()) {
                            ok = false;
                            error = "not_found";
                            break;
                        }
                        refs.push_back(snap.front());
                    }
                    if (ok) {
                        if (!editor.moduleSetSelection(refs)) {
                            restoreSelection(editor, saved);
                            ok = false;
                            error = "selection_failed";
                        } else {
                            const std::string created =
                                editor.groupSelection(type, name);
                            if (created.empty()) {
                                restoreSelection(editor, saved);
                                ok = false;
                                error = "group_rejected";
                            } else {
                                const MapObjectGroup* group =
                                    MapConfigRegistry::instance()
                                        .findObjectGroup(created);
                                result = json{{"id", created},
                                              {"type", type},
                                              {"name", group ? group->name
                                                             : name},
                                              {"member_count",
                                               refs.size()}};
                            }
                        }
                    }
                }
            } else if (op == "world.set_primary") {
                std::string target, targetError;
                const std::string member =
                    request.value("member",
                                  request.value("member_id", std::string()));
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else if (member.empty()) {
                    ok = false;
                    error = "member_required";
                } else {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    std::string kind, memberId;
                    if (!resolveIdentity(member, kind, memberId)) {
                        kind.clear();
                        memberId = member;
                    }
                    if (!editor.setPrimaryPart(memberId)) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = "primary_rejected";
                    } else {
                        result = json{{"id", target},
                                      {"primary_kind", kind},
                                      {"primary_id", memberId}};
                    }
                }
            } else if (op == "world.folder_create") {
                const std::string name = request.value("name", std::string());
                const std::string parentArg = request.value(
                    "parent", request.value("parent_id", std::string()));
                MapEditor& editor = MapEditor::instance();
                const auto saved = snapshotSelection(editor);
                std::string parentId;
                std::string folderError;
                auto resolveFolderTarget = [&](const std::string& argument,
                                               std::string& outId,
                                               std::string& targetError) -> bool {
                    std::string text = argument;
                    std::transform(text.begin(), text.end(), text.begin(),
                                   [](unsigned char c) { return (char)std::tolower(c); });
                    if (argument.empty() || text == "root" || text == "world") {
                        outId.clear();
                        return true;
                    }
                    EditorObjectRef ref;
                    if (!editor.resolveObjectPath(argument, ref, targetError)) {
                        targetError = "parent_not_folder";
                        return false;
                    }
                    if (ref.kind != EditorObjectKind::Folder) {
                        targetError = "parent_not_folder";
                        return false;
                    }
                    outId = ref.id;
                    return true;
                };
                bool valid = resolveFolderTarget(parentArg, parentId, folderError);
                std::vector<EditorObjectRef> memberRefs;
                if (valid && request.contains("members")) {
                    if (!request["members"].is_array()) {
                        valid = false;
                        folderError = "invalid_members";
                    } else {
                        for (const auto& item : request["members"]) {
                            if (!item.is_string()) {
                                valid = false;
                                folderError = "invalid_members";
                                break;
                            }
                            EditorObjectRef ref;
                            std::string itemError;
                            if (!editor.resolveObjectPath(
                                    item.get<std::string>(), ref, itemError)) {
                                valid = false;
                                folderError = itemError.empty() ? "not_found" : itemError;
                                break;
                            }
                            if (ref.kind == EditorObjectKind::Folder) {
                                valid = false;
                                folderError = "folder_member_not_supported";
                                break;
                            }
                            if (std::find(memberRefs.begin(), memberRefs.end(), ref) ==
                                memberRefs.end())
                                memberRefs.push_back(ref);
                        }
                    }
                }
                if (!valid) {
                    restoreSelection(editor, saved);
                    ok = false;
                    error = folderError.empty() ? "invalid_folder_request" : folderError;
                } else {
                    std::string created;
                    if (memberRefs.size() >= 2 && parentId.empty()) {
                        // groupSelection creates a populated folder in one
                        // undo transaction (no parent nesting).
                        if (!editor.moduleSetSelection(memberRefs)) {
                            restoreSelection(editor, saved);
                            ok = false;
                            error = "invalid_members";
                        } else {
                            created = editor.groupSelection("folder", name);
                            if (created.empty()) folderError = "folder_create_rejected";
                        }
                    } else {
                        created = editor.createFolder(
                            name, parentId, folderError.empty() ? &folderError : nullptr);
                        if (created.empty()) {
                            if (folderError.empty()) folderError = "folder_create_failed";
                        } else if (!memberRefs.empty()) {
                            // Single-member folder creation needs createFolder +
                            // moveObjectToFolder because groupSelection requires
                            // two members; each public mutation is undoable, but
                            // this currently spans multiple undo entries.
                            for (const EditorObjectRef& ref : memberRefs) {
                                std::string moveError;
                                if (!editor.moveObjectToFolder(ref, created, moveError)) {
                                    folderError = moveError.empty()
                                        ? "folder_member_move_failed" : moveError;
                                    break;
                                }
                            }
                        }
                    }
                    if (created.empty() || !folderError.empty()) {
                        restoreSelection(editor, saved);
                        ok = false;
                        error = folderError.empty() ? "folder_create_rejected"
                                                    : folderError;
                    } else {
                        if (const MapObjectGroup* group =
                                MapConfigRegistry::instance().findObjectGroup(created)) {
                            result = folderJson(*group);
                        } else {
                            result = json{{"kind", "folder"}, {"id", created}};
                        }
                        result["path"] = localObjectPath("folder", created);
                        result["map_revision"] =
                            MapConfigRegistry::instance().revision();
                        restoreSelection(editor, saved);
                    }
                }
            } else if (op == "world.move_to_folder" ||
                       op == "world.folder_move" ||
                       op == "world.reparent_folder") {
                std::string target, targetError;
                if (op == "world.move_to_folder") {
                    if (!readTarget(request, target, targetError)) {
                        ok = false;
                        error = targetError;
                    }
                } else if (request.contains("id") && request["id"].is_string()) {
                    target = request["id"].get<std::string>();
                } else if (request.contains("path") && request["path"].is_string()) {
                    target = request["path"].get<std::string>();
                } else {
                    ok = false;
                    error = "target_required";
                }
                if (ok) {
                    MapEditor& editor = MapEditor::instance();
                    const std::string folderArg = request.value(
                        "folder", request.value("parent",
                        request.value("parent_id", std::string())));
                    std::string parentId;
                    std::string targetError2;
                    std::string text = folderArg;
                    std::transform(text.begin(), text.end(), text.begin(),
                                   [](unsigned char c) { return (char)std::tolower(c); });
                    bool folderValid = true;
                    if (folderArg.empty() || text == "root" || text == "world") {
                        parentId.clear();
                    } else {
                        EditorObjectRef folderRef;
                        if (!editor.resolveObjectPath(folderArg, folderRef, targetError2) ||
                            folderRef.kind != EditorObjectKind::Folder) {
                            folderValid = false;
                            targetError2 = "target_not_folder";
                        } else {
                            parentId = folderRef.id;
                        }
                    }
                    if (!folderValid) {
                        ok = false;
                        error = targetError2;
                    } else {
                        std::string errorMessage;
                        bool moved = false;
                        if (op == "world.move_to_folder") {
                            moved = editor.moveObjectToFolder(
                                target, parentId, errorMessage);
                        } else {
                            EditorObjectRef ref;
                            std::string resolveError;
                            if (!editor.resolveObjectPath(target, ref, resolveError)) {
                                errorMessage = resolveError.empty()
                                    ? "folder_not_found" : resolveError;
                            } else if (ref.kind != EditorObjectKind::Folder) {
                                errorMessage = "not_a_folder";
                            } else {
                                moved = editor.moveFolder(ref.id, parentId, errorMessage);
                                target = ref.id;
                            }
                        }
                        if (!moved) {
                            ok = false;
                            error = errorMessage.empty() ? "folder_move_rejected"
                                                         : errorMessage;
                        } else {
                            result = json{{"id", target}, {"folder_id", parentId},
                                          {"map_revision",
                                           MapConfigRegistry::instance().revision()}};
                            EditorObjectRef movedRef;
                            std::string pathError;
                            if (editor.resolveObjectPath(target, movedRef, pathError))
                                result["path"] = editor.objectPath(movedRef);
                            if (op != "world.move_to_folder") {
                                if (const MapObjectGroup* group =
                                        MapConfigRegistry::instance().findObjectGroup(target))
                                    result["folder"] = folderJson(*group);
                            }
                        }
                    }
                }
            } else if (op == "world.inspect") {
                std::string target, targetError;
                if (!readTarget(request, target, targetError)) {
                    ok = false;
                    error = targetError;
                } else {
                    MapEditor& editor = MapEditor::instance();
                    const auto saved = snapshotSelection(editor);
                    std::string kind, id;
                    json detail;
                    bool haveDetail = resolveIdentity(target, kind, id, &detail);
                    const bool selected = editor.selectObject(target);
                    EditorObjectRef primary;
                    const bool hasPrimary =
                        selected && primarySelectionRef(editor, primary);
                    restoreSelection(editor, saved);
                    if (!haveDetail && hasPrimary) {
                        kind = editorKindName(static_cast<int>(primary.kind));
                        id = primary.id;
                        haveDetail = describeObject(kind, id, detail);
                        if (!haveDetail) detail = selectedRefJson(primary);
                        haveDetail = true;
                    }
                    // A canonical path must resolve through MapEditor's shared
                    // path resolver as well as the detail lookup.
                    const bool pathNeedsSelection =
                        target.rfind("world/", 0) == 0;
                    if (!haveDetail || (pathNeedsSelection && !selected)) {
                        ok = false;
                        error = "not_found";
                    } else {
                        result = std::move(detail);
                    }
                }
            } else if (op == "world.list") {
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                const MapObjectiveConfig& config = registry.current();
                json blocks = json::array();
                json entities = json::array();
                json ropes = json::array();
                json constraints = json::array();
                json attachmentsJson = json::array();
                json glbObjects = json::array();
                json spawnpoints = json::array();
                json folders = json::array();
                json vehicles = json::array();
                json bombSites = json::array();
                json routes = json::array();
                json goals = json::array();
                json zones = json::array();
                json chunks = json::array();
                json authoredActors = json::array();
                json objects = json::array();
                auto addObject = [&](const std::string& kind,
                                     const std::string& id, json value) {
                    value["kind"] = kind;
                    value["id"] = id;
                    value["path"] = localObjectPath(kind, id);
                    objects.push_back(std::move(value));
                };
                if (config.payload.hasCartOrigin) {
                    json cart = json{{"kind", "cart"}, {"id", "cart_origin"},
                                     {"position", vec3Json(config.payload.cartOrigin)},
                                     {"yaw", config.payload.cartYaw}};
                    addObject("cart", "cart_origin", std::move(cart));
                }
                for (const BombSite& site : config.bombSites) {
                    json item = bombSiteJson(site);
                    item["path"] = localObjectPath("bombsite", site.id);
                    bombSites.push_back(item);
                    addObject("bombsite", site.id, std::move(item));
                }
                for (const ArenaGoalConfig& goal : config.arena.goals) {
                    json item = goalVolumeJson(goal);
                    item["path"] = localObjectPath("goal", goal.id);
                    goals.push_back(item);
                    addObject("goal", goal.id, std::move(item));
                }
                for (const PayloadRoutePoint& route : config.payload.route) {
                    json item = routePointJson(route);
                    item["path"] = localObjectPath("route", route.id);
                    routes.push_back(item);
                    addObject("route", route.id, std::move(item));
                }
                std::unordered_map<std::string, json> glbById;
                std::vector<std::string> glbOrder;
                if (worldIsLoaded()) {
                    for (const MapGLBObject& object :
                         mimita::game::worldPtr()->render().mesh.objects) {
                        if (glbById.find(object.id) == glbById.end())
                            glbOrder.push_back(object.id);
                        glbById[object.id] = glbMeshObjectJson(object);
                    }
                }
                for (const MapGLBObjectOverride& object : config.glbObjects) {
                    if (glbById.find(object.id) == glbById.end())
                        glbOrder.push_back(object.id);
                    json overrideJson = glbObjectJson(object);
                    auto found = glbById.find(object.id);
                    if (found != glbById.end()) {
                        json merged = found->second;
                        for (auto item = overrideJson.begin();
                             item != overrideJson.end(); ++item)
                            merged[item.key()] = item.value();
                        merged["loaded_visible"] = found->second["visible"];
                        merged["loaded_collision"] = found->second["collision"];
                        glbById[object.id] = std::move(merged);
                    } else {
                        glbById[object.id] = std::move(overrideJson);
                    }
                }
                for (const std::string& id : glbOrder) {
                    json item = glbById[id];
                    item["path"] = localObjectPath("glb", id);
                    glbObjects.push_back(item);
                    addObject("glb", id, std::move(item));
                }
                for (const MapEntity& entity : config.entities) {
                    json item = entityJson(entity);
                    if (entity.type == "spawnpoint")
                        item["source"] = "map_spawnpoint";
                    else
                        item["source"] = "authored_entity";
                    item["path"] = localObjectPath("entity", entity.id);
                    entities.push_back(item);
                    if (entity.type == "spawnpoint") spawnpoints.push_back(item);
                    addObject("entity", entity.id, std::move(item));
                }
                for (const AuthoredActor& actor : config.authoredActors) {
                    json item = authoredActorJson(actor);
                    item["path"] = localObjectPath("authored_actor", actor.id);
                    authoredActors.push_back(item);
                    addObject("authored_actor", actor.id, std::move(item));
                }
                for (const MapAttachment& attachment : config.attachments) {
                    json item = attachmentJson(attachment);
                    item["path"] = localObjectPath("attachment", attachment.id);
                    attachmentsJson.push_back(item);
                    addObject("attachment", attachment.id, std::move(item));
                }
                for (const AuthoredBlock& block : config.blocks) {
                    json item = blockJson(block);
                    item["collision"] = block.collision;
                    item["path"] = localObjectPath("block", block.id);
                    blocks.push_back(item);
                    addObject("block", block.id, std::move(item));
                }
                for (const AuthoredConstraint& constraint : config.constraints) {
                    json item = constraintJson(constraint);
                    item["path"] = localObjectPath("rope", constraint.id);
                    if (constraint.kind == "rope") ropes.push_back(item);
                    constraints.push_back(item);
                    addObject("rope", constraint.id, std::move(item));
                }
                for (const MapVehicleSpawn& vehicle : config.vehicles) {
                    json item = vehicleJson(vehicle);
                    item["path"] = localObjectPath("vehicle", vehicle.id);
                    vehicles.push_back(item);
                    addObject("vehicle", vehicle.id, std::move(item));
                }
                for (const GenerationZone& zone : config.generationZones) {
                    json item = zoneJson(zone);
                    item["path"] = localObjectPath("zone", zone.id);
                    zones.push_back(item);
                    addObject("zone", zone.id, std::move(item));
                }
                for (const AuthoredChunk& chunk : config.chunks) {
                    json chunkItem = chunkJson(chunk);
                    chunkItem["path"] = localObjectPath("chunk", chunk.id);
                    chunks.push_back(chunkItem);
                    addObject("chunk", chunk.id, std::move(chunkItem));
                    for (const ChunkPart& part : chunk.parts) {
                        const std::string id = chunk.id + "/" + part.id;
                        addObject("chunk_part", id, chunkPartJson(chunk, part));
                    }
                    for (const AuthoredChunkConnector& connector : chunk.connectors) {
                        const std::string id = chunk.id + "/" + connector.id;
                        addObject("chunk_connector", id,
                                  chunkConnectorJson(chunk, connector));
                    }
                    for (const ChunkSpawnPoint& spawn : chunk.spawnPoints) {
                        const std::string id = chunk.id + "/" + spawn.id;
                        json item = chunkSpawnJson(chunk, spawn);
                        item["path"] = localObjectPath("chunk_spawn", id);
                        spawnpoints.push_back(item);
                        addObject("chunk_spawn", id, std::move(item));
                    }
                }
                if (worldIsLoaded()) {
                    const World& world = *mimita::game::worldPtr();
                    for (std::size_t i = 0; i < world.spawnPoints.size(); ++i) {
                        if (inheritedSpawnShadowedByAuthored(world, i)) continue;
                        const std::string id = inheritedSpawnId(world, i);
                        json item = inheritedSpawnJson(world, i);
                        item["path"] = localObjectPath("spawnpoint", id);
                        spawnpoints.push_back(item);
                        addObject("spawnpoint", id, std::move(item));
                    }
                }
                for (const MapObjectGroup& group : config.objectGroups) {
                    if (group.type != "folder") continue;
                    json item = folderJson(group);
                    item["path"] = localObjectPath("folder", group.id);
                    folders.push_back(item);
                    addObject("folder", group.id, std::move(item));
                }
                result = json{
                    {"blocks", blocks}, {"entities", entities},
                    {"ropes", ropes}, {"constraints", constraints},
                    {"attachments", attachmentsJson},
                    {"glb_objects", glbObjects}, {"spawnpoints", spawnpoints},
                    {"folders", folders}, {"vehicles", vehicles},
                    {"bomb_sites", bombSites}, {"routes", routes},
                    {"goals", goals}, {"zones", zones}, {"chunks", chunks},
                    {"authored_actors", authoredActors}, {"objects", objects},
                    {"object_count", objects.size()},
                    {"map_revision", registry.revision()}};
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
                        std::size_t ropeCount = 0;
                        for (const AuthoredConstraint& c :
                             MapConfigRegistry::instance().constraints())
                            if (c.kind == "rope") ++ropeCount;
                        result = json{{"project_id", projectId},
                                      {"version", version},
                                      {"map_hash",
                                       MimitaWorldProject::sha256Hex(mapJson)},
                                      {"map_revision",
                                       MapConfigRegistry::instance().revision()},
                                      {"block_count",
                                       MapConfigRegistry::instance().blocks().size()},
                                      {"constraint_count",
                                       MapConfigRegistry::instance().constraints().size()},
                                      {"rope_count", ropeCount}};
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
                                        "constraint_type", "constraint_id",
                                        "rest_length", "stiffness", "damping",
                                        "max_force", "motor_speed",
                                        "motor_max_force", "axis", "break_force",
                                        "field", "friction", "restitution", "mass",
                                        "path", "name", "collision", "visible",
                                        "enabled", "deleted", "object_count"}) {
                    if (result.contains(key))
                        fields[key] = result[key];
                }
                if (result.contains("id") && result.contains("kind"))
                    fields["object_kind"] = result["kind"];
            }
            if (!fields.contains("path")) {
                std::string target;
                if (request.contains("path") && request["path"].is_string())
                    target = request["path"].get<std::string>();
                else if (request.contains("id") && request["id"].is_string())
                    target = request["id"].get<std::string>();
                if (!target.empty()) fields["target_path"] = target;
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

std::string invokeEditorRequest(const std::string& requestJson)
{
    const std::string payload = requestJson.empty()
        ? std::string("{\"op\":\"discover\"}") : requestJson;
    Terminal::instance().invokeRegisteredCommand("editor", {payload});
    return gLastEditorResultJson;
}

} // namespace MimitaEditor

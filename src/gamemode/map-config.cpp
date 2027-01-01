// 10 02 2026
// Per-map objective config: bomb sites + mode objective timers.
#include "gamemode/map-config.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <filesystem>
#include <cctype>
#include <new>
#include <random>
#include <sstream>
#include <system_error>
#include <unordered_set>

#include <nlohmann/json.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "gamemode/match-roles.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "game/state-bridge-module.h"
#include "gamemode/gamemode.h"
#include "map/map-boolean-geometry.h"
#include "utils/json-comments.h"
#include "utils/path_utils.h"
#include "gamemode/map-project-id.h"
#include "worldproject/world-project-store.h"

using json = nlohmann::json;

namespace {

uint64_t diagnosticContentHash(const std::string& value)
{
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : value) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

float wrapHours(float hour)
{
    hour = std::fmod(hour, 24.0f);
    if (hour < 0.0f) hour += 24.0f;
    return hour;
}

} // namespace

void clampMapEnvironment(MapEnvironmentConfig& env)
{
    auto clamp01 = [](float value) {
        return std::clamp(value, 0.0f, 1.0f);
    };
    env.fogColor = glm::vec3(clamp01(env.fogColor.r), clamp01(env.fogColor.g),
                             clamp01(env.fogColor.b));
    env.ambientColor = glm::vec3(clamp01(env.ambientColor.r),
                                 clamp01(env.ambientColor.g),
                                 clamp01(env.ambientColor.b));
    env.fogStartM = std::clamp(env.fogStartM, 0.0f, 5000.0f);
    env.fogEndM = std::clamp(env.fogEndM, 0.0f, 5000.0f);
    if (env.fogEndM > 0.0f && env.fogEndM < env.fogStartM)
        env.fogEndM = env.fogStartM;
    env.fogDensity = std::clamp(env.fogDensity, 0.0f, 0.25f);
    env.skyboxScaleX = std::clamp(env.skyboxScaleX, 0.01f, 32.0f);
    env.skyboxScaleY = std::clamp(env.skyboxScaleY, 0.01f, 32.0f);
    env.skyboxRotationSpeed = std::clamp(env.skyboxRotationSpeed, -360.0f, 360.0f);
    env.skyboxRainbowSpeed = std::clamp(env.skyboxRainbowSpeed, -4.0f, 4.0f);
    env.skyboxOffsetX = std::clamp(env.skyboxOffsetX, -32.0f, 32.0f);
    env.skyboxOffsetY = std::clamp(env.skyboxOffsetY, -32.0f, 32.0f);
    env.rainIntensity = clamp01(env.rainIntensity);
    env.rainSpeed = std::clamp(env.rainSpeed, 0.1f, 5.0f);
    env.rainWindX = std::clamp(env.rainWindX, -30.0f, 30.0f);
    env.rainWindY = std::clamp(env.rainWindY, -30.0f, 30.0f);
    env.rainStreakLength = std::clamp(env.rainStreakLength, 0.05f, 5.0f);
    env.ambientIntensity = std::clamp(env.ambientIntensity, 0.0f, 4.0f);
    env.startHour = wrapHours(env.startHour);
    env.cycleSeconds = std::clamp(env.cycleSeconds, 10.0f, 86400.0f);
    env.dayIntensity = std::clamp(env.dayIntensity, 0.0f, 4.0f);
    env.nightIntensity = std::clamp(env.nightIntensity, 0.0f, 4.0f);
    env.skyboxFolder.erase(0, env.skyboxFolder.find_first_not_of(" \t\r\n"));
    if (!env.skyboxFolder.empty())
        env.skyboxFolder.erase(env.skyboxFolder.find_last_not_of(" \t\r\n") + 1);
}

uint64_t mapEnvironmentHash(const MapEnvironmentConfig& env)
{
    std::ostringstream out;
    out.precision(6);
    out << (env.present ? 1 : 0) << '|'
        << (env.skyboxEnabled ? 1 : 0) << '|' << env.skyboxFolder << '|'
        << env.skyboxRotationSpeed << ',' << env.skyboxRainbowSpeed << '|'
        << env.skyboxScaleX << ',' << env.skyboxScaleY << ',' << env.skyboxOffsetX << ',' << env.skyboxOffsetY << '|'
        << (env.fogEnabled ? 1 : 0) << '|'
        << env.fogColor.r << ',' << env.fogColor.g << ',' << env.fogColor.b << '|'
        << env.fogStartM << ',' << env.fogEndM << ',' << env.fogDensity << '|'
        << (env.fogDensityMode ? 1 : 0) << '|'
        << (env.rainEnabled ? 1 : 0) << '|'
        << env.rainIntensity << ',' << env.rainSpeed << ',' << env.rainWindX << ',' << env.rainWindY << ',' << env.rainStreakLength << '|'
        << env.ambientColor.r << ',' << env.ambientColor.g << ',' << env.ambientColor.b << '|'
        << env.ambientIntensity << '|'
        << (env.dayNightEnabled ? 1 : 0) << '|'
        << env.startHour << ',' << env.cycleSeconds << ','
        << env.dayIntensity << ',' << env.nightIntensity;
    return diagnosticContentHash(out.str());
}

float mapEnvironmentTimeOfDay(const MapEnvironmentConfig& env, uint64_t tick)
{
    const float cycle = std::max(10.0f, env.cycleSeconds);
    const double tickSeconds = (double)tick / 60.0;
    const double dayLength = (double)cycle;
    double phase = std::fmod(tickSeconds / dayLength, 1.0);
    if (phase < 0.0) phase += 1.0;
    return wrapHours(env.startHour + (float)(phase * 24.0));
}

namespace {

std::filesystem::file_time_type getLastWrite(const std::string& path)
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    return ec ? std::filesystem::file_time_type{} : time;
}

// Resolve config/maps/<file>.json across candidate roots (cwd + exe parents),
// the same discovery pattern used for actor presets.
std::string resolveUnderConfig(const std::string& relative)
{
    std::vector<std::filesystem::path> candidates;
    const std::filesystem::path requested(relative);
    candidates.push_back(requested);
    std::error_code ec;
    const auto cwd = std::filesystem::current_path(ec);
    if (!ec) candidates.push_back(cwd / requested);
    std::filesystem::path exeDir(getExecutableDirectory());
    for (int level = 0; level < 6 && !exeDir.empty(); ++level) {
        candidates.push_back(exeDir / requested);
        const auto parent = exeDir.parent_path();
        if (parent == exeDir) break;
        exeDir = parent;
    }
    for (const auto& candidate : candidates) {
        std::error_code cec;
        if (std::filesystem::exists(candidate, cec) && !cec)
            return candidate.string();
    }
    return requested.string();
}

json buildAuthoredDocument(const MapObjectiveConfig& current, const json& base)
{
    json root = base.is_object() ? base : json::object();

    root["bomb_sites"] = json::array();
    for (const auto& site : current.bombSites) {
        root["bomb_sites"].push_back({
            {"id", site.id}, {"name", site.name},
            {"position", {site.position.x, site.position.y, site.position.z}},
            {"radius", site.radius},
            {"visible_debug", site.visibleDebug},
        });
    }
    root["bomb"] = {
        {"plant_seconds", current.plantSeconds},
        {"defuse_seconds", current.defuseSeconds},
        {"explosion_seconds", current.explosionSeconds},
    };
    root["entities"] = json::array();
    for (const auto& entity : current.entities) {
        root["entities"].push_back({
            {"id", entity.id}, {"name", entity.name}, {"type", entity.type},
            {"position", {entity.position.x, entity.position.y, entity.position.z}},
            {"size", {entity.size.x, entity.size.y, entity.size.z}},
            {"yaw", entity.yaw},
            {"radius", entity.radius}, {"enabled", entity.enabled}, {"visible", entity.visible},
            {"oneShot", entity.oneShot}, {"tag", entity.tag}, {"monsterPool", entity.monsterPool},
            {"pickupId", entity.pickupId}, {"bossId", entity.bossId}, {"damageType", entity.damageType},
            {"spawnCount", entity.spawnCount}, {"maxAlive", entity.maxAlive}, {"damage", entity.damage},
            {"damageIntervalTicks", entity.damageIntervalTicks},
            {"spawnCooldownTicks", entity.spawnCooldownTicks},
            {"checkpointRequirement", entity.checkpointRequirement},
            {"order", entity.order}, {"required", entity.required},
            {"activationRadius", entity.activationRadius},
            {"healthMultiplier", entity.healthMultiplier},
            {"presetId", entity.presetId}, {"interactionId", entity.interactionId},
            {"rewardGold", entity.rewardGold}, {"rewardXp", entity.rewardXp}
        });
    }
    root["blocks"] = json::array();
    root["boolean_parts"] = json::array();
    bool hasBooleanParts = false;
    for (const auto& block : current.blocks) {
        json b = {
            {"id", block.id}, {"name", block.name}, {"shape", block.shape},
            {"position", {block.position.x, block.position.y, block.position.z}},
            {"size", {block.size.x, block.size.y, block.size.z}},
            {"rotationEuler", {block.rotationEuler.x, block.rotationEuler.y, block.rotationEuler.z}},
            {"material", block.material},
            {"faces", {block.faceMaterials[0], block.faceMaterials[1],
                       block.faceMaterials[2], block.faceMaterials[3],
                       block.faceMaterials[4], block.faceMaterials[5]}},
            {"color", {block.color.r, block.color.g, block.color.b, block.color.a}},
            {"opacity", block.opacity},
            {"material_preset", block.materialPreset},
            {"uv_scale", {block.uvScale.x, block.uvScale.y}},
            {"face_uv_scale", {block.faceUvScale[0].x, block.faceUvScale[0].y,
                               block.faceUvScale[1].x, block.faceUvScale[1].y,
                               block.faceUvScale[2].x, block.faceUvScale[2].y,
                               block.faceUvScale[3].x, block.faceUvScale[3].y,
                               block.faceUvScale[4].x, block.faceUvScale[4].y,
                               block.faceUvScale[5].x, block.faceUvScale[5].y}},
            {"collision", block.collision},
            {"anchored", block.anchored},
            {"density", block.density},
            {"friction", block.friction},
            {"restitution", block.restitution},
            {"mass", block.massOverride},
            {"enabled", block.enabled},
            {"visible", block.visible}
        };
        if (block.shape == "profile")
        {
            json pts = json::array();
            for (const glm::vec2& pt : block.profile)
                pts.push_back({pt.x, pt.y});
            b["profile"] = std::move(pts);
            b["profile_axis"] = block.profileAxis;
            b["profile_flip"] = block.profileFlip;
        }
        if (block.shape == "cylinder" || block.shape == "cone" ||
            block.shape == "sphere")
        {
            b["arc_degrees"] = block.arcDegrees;
            b["convex"] = block.convex;
            b["segments"] = block.segments;
            b["radius_top"] = block.radiusTop;
        }
        b["tags"] = block.tags;
        if (block.shape == "boolean")
        {
            hasBooleanParts = true;
            if (!block.booleanData.empty())
            {
                json parsed = json::parse(block.booleanData, nullptr, false);
                b["boolean_data"] = parsed.is_discarded()
                    ? json(block.booleanData) : std::move(parsed);
            }
            root["boolean_parts"].push_back(std::move(b));
        }
        else
        {
            root["blocks"].push_back(std::move(b));
        }
    }
    if (hasBooleanParts)
    {
        root["geometry_format_version"] = 2;
        root["required_features"] = json::array({"boolean_parts_v1"});
    }
    else
    {
        root.erase("geometry_format_version");
        root.erase("required_features");
    }
    root["constraints"] = json::array();
    for (const auto& constraint : current.constraints) {
        root["constraints"].push_back({
            {"id", constraint.id}, {"name", constraint.name},
            {"type", constraint.kind},
            {"from", constraint.from}, {"to", constraint.to},
            {"enabled", constraint.enabled},
            {"length", constraint.length},
            {"rest_length", constraint.restLength},
            {"stiffness", constraint.stiffness},
            {"damping", constraint.damping},
            {"max_force", constraint.maxForce},
            {"axis", {constraint.axis.x, constraint.axis.y, constraint.axis.z}},
            {"motor_speed", constraint.motorSpeed},
            {"motor_max_force", constraint.motorMaxForce},
            {"break_force", constraint.breakForce}
        });
    }
    // Compatibility mirror for readers that still inspect the legacy rope list.
    root["ropes"] = json::array();
    for (const auto& constraint : current.constraints) {
        if (constraint.kind != "rope") continue;
        root["ropes"].push_back({
            {"id", constraint.id}, {"name", constraint.name},
            {"from", constraint.from}, {"to", constraint.to},
            {"length", constraint.length}, {"enabled", constraint.enabled}
        });
    }
    // R-MAP-EDITOR-OBJECT-01: authored object tree attachment/child nodes are
    // persisted in the existing attachments array with typed fields.

    root["vehicles"] = json::array();
    for (const auto& vehicle : current.vehicles) {
        root["vehicles"].push_back({
            {"id", vehicle.id}, {"name", vehicle.name},
            {"template", vehicle.templateId},
            {"position", {vehicle.position.x, vehicle.position.y, vehicle.position.z}},
            {"yaw", vehicle.yaw},
            {"pitch", vehicle.pitch},
            {"roll", vehicle.roll},
            {"enabled", vehicle.enabled}
        });
    }
    root["glb_objects"] = json::array();
    for (const auto& object : current.glbObjects) {
        root["glb_objects"].push_back({
            {"id", object.id}, {"name", object.name},
            {"position", {object.position.x, object.position.y, object.position.z}},
            {"rotation", {object.rotation.x, object.rotation.y, object.rotation.z}},
            {"scale", {object.scale.x, object.scale.y, object.scale.z}},
            {"material", object.material},
            {"source", object.source},
            {"instance_id", object.instanceId},
            {"visible", object.visible},
            {"collision", object.collision},
            {"deleted", object.deleted},
            {"clone", object.clone}
        });
    }

    root["generate_whole_world"] = current.generateWholeWorld;
    root["world_mode"] = current.worldMode.empty()
        ? std::string(current.generateWholeWorld ? "procedural" : "static")
        : current.worldMode;
    root["chunks"] = json::array();
    for (const auto& chunk : current.chunks) {
        json connectors = json::array();
        for (const auto& connector : chunk.connectors) {
            connectors.push_back({
                {"id", connector.id}, {"name", connector.name},
                {"side", connector.side},
                {"orientation", connector.orientation},
                {"role", connector.role}, {"tags", connector.tags},
                {"links", connector.links},
                {"position", {connector.position.x, connector.position.y,
                              connector.position.z}},
                {"radius", connector.radius},
            });
        }
        json parts = json::array();
        for (const auto& part : chunk.parts) {
            parts.push_back({
                {"id", part.id}, {"name", part.name}, {"kind", part.kind},
                {"position", {part.position.x, part.position.y, part.position.z}},
                {"size", {part.size.x, part.size.y, part.size.z}},
                {"rotation", {part.rotationEuler.x, part.rotationEuler.y,
                              part.rotationEuler.z}},
                {"material", part.material},
                {"faces", {part.faceMaterials[0], part.faceMaterials[1],
                           part.faceMaterials[2], part.faceMaterials[3],
                           part.faceMaterials[4], part.faceMaterials[5]}},
                {"uv_scale", {part.uvScale.x, part.uvScale.y}},
                {"color", {part.color.r, part.color.g, part.color.b, part.color.a}},
                {"opacity", part.opacity},
                {"material_preset", part.materialPreset},
                {"anchored", part.anchored},
                {"face_uv_scale", {
                    {part.faceUvScale[0].x, part.faceUvScale[0].y},
                    {part.faceUvScale[1].x, part.faceUvScale[1].y},
                    {part.faceUvScale[2].x, part.faceUvScale[2].y},
                    {part.faceUvScale[3].x, part.faceUvScale[3].y},
                    {part.faceUvScale[4].x, part.faceUvScale[4].y},
                    {part.faceUvScale[5].x, part.faceUvScale[5].y}}},
                {"collision", part.collision}, {"visible", part.visible},
            });
        }
        json spawns = json::array();
        for (const auto& spawn : chunk.spawnPoints) {
            spawns.push_back({
                {"id", spawn.id}, {"name", spawn.name},
                {"position", {spawn.position.x, spawn.position.y,
                              spawn.position.z}},
                {"radius", spawn.radius},
                {"allowed_actors", spawn.allowedActors},
                {"enabled", spawn.enabled},
            });
        }
        root["chunks"].push_back({
            {"id", chunk.id}, {"name", chunk.name},
            {"geometry", chunk.geometryPath},
            {"blob_sha256", chunk.blobSha256},
            {"origin", {chunk.origin.x, chunk.origin.y, chunk.origin.z}},
            {"yaw", chunk.yaw},
            {"visible", chunk.visible},
            {"bounds_min", {chunk.boundsMin.x, chunk.boundsMin.y, chunk.boundsMin.z}},
            {"bounds_max", {chunk.boundsMax.x, chunk.boundsMax.y, chunk.boundsMax.z}},
            {"parts", parts}, {"connectors", connectors},
            {"spawn_points", spawns}, {"tags", chunk.tags},
            {"enabled", chunk.enabled},
        });
    }
    root["attachments"] = json::array();
    for (const auto& attachment : current.attachments) {
        root["attachments"].push_back({
            {"id", attachment.id}, {"name", attachment.name},
            {"type", attachment.type},
            {"parent_kind", attachment.parentKind},
            {"parent_id", attachment.parentId},
            {"child_kind", attachment.childKind},
            {"child_id", attachment.childId},
            {"local_position", {attachment.localPosition.x,
                                attachment.localPosition.y,
                                attachment.localPosition.z}},
            {"local_rotation", {attachment.localRotation.x,
                                attachment.localRotation.y,
                                attachment.localRotation.z}},
            {"local_scale", {attachment.localScale.x,
                             attachment.localScale.y,
                             attachment.localScale.z}},
            {"value", attachment.value},
            {"anchored", attachment.anchored},
            {"mass", attachment.mass},
            {"density", attachment.density},
            {"material_strength", attachment.materialStrength},
        });
    }
    root["object_groups"] = json::array();
    for (const auto& group : current.objectGroups) {
        json members = json::array();
        for (const auto& member : group.members)
            members.push_back({{"kind", member.kind}, {"id", member.id}});
        root["object_groups"].push_back({
            {"id", group.id}, {"type", group.type}, {"name", group.name},
            {"primary_kind", group.primaryKind},
            {"primary_id", group.primaryId},
            {"parent_folder_id", group.parentFolderId},
            {"members", members},
        });
    }
    root["generation_zones"] = json::array();
    root["spawn_manifest"] = {
        {"complete", current.spawnManifestComplete},
        {"entries", json::array()},
    };
    for (const auto& entry : current.spawnManifest)
        root["spawn_manifest"]["entries"].push_back({
            {"id", entry.id},
            {"source", entry.source},
            {"source_node_id", entry.sourceNodeId},
            {"source_node_index", entry.sourceNodeIndex},
            {"enabled", entry.enabled},
            {"orphaned", entry.orphaned},
            {"position", {entry.position.x, entry.position.y, entry.position.z}},
            {"yaw", entry.yaw},
            {"tag", entry.tag},
        });
    for (const auto& zone : current.generationZones) {
        root["generation_zones"].push_back({
            {"id", zone.id}, {"name", zone.name},
            {"bounds_min", {zone.boundsMin.x, zone.boundsMin.y, zone.boundsMin.z}},
            {"bounds_max", {zone.boundsMax.x, zone.boundsMax.y, zone.boundsMax.z}},
            {"seed", zone.seed}, {"generator_version", zone.generatorVersion},
            {"rule_set", zone.ruleSet}, {"chunk_dependencies", zone.chunkDependencies},
            {"mode", zone.modeId}, {"plane", zone.plane},
            {"origin", {zone.origin.x, zone.origin.y, zone.origin.z}},
            {"cell_size", {zone.cellSize.x, zone.cellSize.y, zone.cellSize.z}},
            {"chunk_size_vec", {zone.chunkSizeVec.x, zone.chunkSizeVec.y, zone.chunkSizeVec.z}},
            {"repeat_axes", {zone.repeatAxes.x != 0, zone.repeatAxes.y != 0,
                             zone.repeatAxes.z != 0}},
            {"stream_radius", {zone.streamRadius.x, zone.streamRadius.y,
                               zone.streamRadius.z}},
            {"spacing_mode", zone.spacingMode},
            {"connector_gap", zone.connectorGap},
            {"max_branch_depth", zone.maxBranchDepth},
            {"allow_cycles", zone.allowCycles},
            {"allow_crossings", zone.allowCrossings},
            {"chunk_size", zone.chunkSize},
            {"stream_radius_chunks", zone.streamRadiusChunks},
            {"enabled", zone.enabled},
        });
    }
    root["npc_presets"] = json::array();
    for (const auto& preset : current.npcPresets) {
        root["npc_presets"].push_back({
            {"id", preset.id}, {"role_id", preset.roleId},
            {"movement_profile", preset.movementProfile},
            {"weapon_set", preset.weaponSet}, {"appearance", preset.appearance},
            {"animation", preset.animation}, {"reward_gold", preset.rewardGold},
            {"reward_xp", preset.rewardXp}, {"tags", preset.tags},
            {"enabled", preset.enabled}, {"revision", preset.revision},
            {"update_mode", preset.updateMode},
        });
    }
    root["authored_actors"] = json::array();
    for (const auto& actor : current.authoredActors) {
        root["authored_actors"].push_back({
            {"id", actor.id}, {"name", actor.name},
            {"preset_id", actor.presetId},
            {"behavior_profile", actor.behaviorProfile},
            {"avatar", actor.avatar},
            {"position", {actor.position.x, actor.position.y, actor.position.z}},
            {"yaw", actor.yaw}, {"enabled", actor.enabled},
            {"player_character", actor.playerCharacter}});
    }
    root["weapon_overrides"] = json::array();
    for (const auto& overrideValue : current.weaponOverrides) {
        root["weapon_overrides"].push_back({
            {"id", overrideValue.id}, {"weapon_id", overrideValue.weaponId},
            {"field", overrideValue.field}, {"value", overrideValue.value},
            {"enabled", overrideValue.enabled},
        });
    }
    root["interactions"] = json::array();
    for (const auto& interaction : current.interactions) {
        root["interactions"].push_back({
            {"id", interaction.id}, {"action", interaction.actionId},
            {"prompt", interaction.prompt}, {"target_kind", interaction.targetKind},
            {"target_id", interaction.targetId}, {"range", interaction.range},
            {"mode", interaction.inputMode}, {"hold_ticks", interaction.holdTicks},
            {"tool_id", interaction.toolId},
            {"required_survival_points", interaction.requiredSurvivalPoints},
            {"touch_cooldown_ticks", interaction.touchCooldownTicks},
            {"enabled", interaction.enabled},
        });
    }

    if (current.payload.present || current.payload.hasCartOrigin ||
        !current.payload.route.empty()) {
        json payload;
        payload["cart_origin"] = {
            {"position", {current.payload.cartOrigin.x,
                          current.payload.cartOrigin.y,
                          current.payload.cartOrigin.z}},
            {"yaw", current.payload.cartYaw}
        };
        payload["cart_size"] = {current.payload.cartSize.x,
                                current.payload.cartSize.y,
                                current.payload.cartSize.z};
        payload["facing_mode"] = current.payload.cartFixedFacing ? "fixed" : "route";
        payload["interaction_box"] = {
            {"size", {current.payload.interactionSize.x,
                      current.payload.interactionSize.y,
                      current.payload.interactionSize.z}},
            {"offset", {current.payload.interactionOffset.x,
                        current.payload.interactionOffset.y,
                        current.payload.interactionOffset.z}},
            {"rotationEuler", {current.payload.interactionRotationEuler.x,
                               current.payload.interactionRotationEuler.y,
                               current.payload.interactionRotationEuler.z}}
        };
        payload["route"] = json::array();
        for (const auto& point : current.payload.route) {
            payload["route"].push_back({
                {"id", point.id}, {"name", point.name},
                {"position", {point.position.x, point.position.y, point.position.z}},
                {"radius", point.radius}, {"order", point.order},
                {"waitTicks", point.waitTicks}, {"enabled", point.enabled},
                {"checkpoint", point.checkpoint}, {"final", point.final},
                {"time_bonus_seconds", point.timeBonusSeconds}
            });
        }
        root["payload"] = std::move(payload);
    }
    if (current.arena.present) {
        json arena;
        arena["ball"] = {
            {"spawn", {current.arena.ball.spawn.x,
                       current.arena.ball.spawn.y,
                       current.arena.ball.spawn.z}},
            {"radius", current.arena.ball.radius},
            {"visualRadius", current.arena.ball.visualRadius},
            {"massKg", current.arena.ball.massKg},
            {"restitution", current.arena.ball.restitution},
            {"friction", current.arena.ball.friction},
            {"linearDamping", current.arena.ball.linearDamping},
            {"gravityMps2", current.arena.ball.gravityMps2},
            {"maxSpeed", current.arena.ball.maxSpeed}
        };
        arena["goals"] = json::array();
        for (const auto& goal : current.arena.goals) {
            arena["goals"].push_back({
                {"id", goal.id}, {"team", goal.team},
                {"center", {goal.center.x, goal.center.y, goal.center.z}},
                {"halfExtents", {goal.halfExtents.x, goal.halfExtents.y, goal.halfExtents.z}},
                {"facing", {goal.facing.x, goal.facing.y, goal.facing.z}},
                {"enabled", goal.enabled}
            });
        }
        arena["kickoffs"] = json::array();
        for (const auto& kickoff : current.arena.kickoffs) {
            arena["kickoffs"].push_back({
                {"id", kickoff.id}, {"team", kickoff.team},
                {"position", {kickoff.position.x, kickoff.position.y, kickoff.position.z}},
                {"yaw", kickoff.yaw}, {"enabled", kickoff.enabled}
            });
        }
        root["arena"] = std::move(arena);
    }
    root["boost_pads"] = json::array();
    for (const auto& pad : current.boostPads) {
        root["boost_pads"].push_back({
            {"id", pad.id}, {"kind", pad.kind},
            {"position", {pad.position.x, pad.position.y, pad.position.z}},
            {"radius", pad.radius}, {"rechargeTicks", pad.rechargeTicks},
            {"enabled", pad.enabled}, {"alpha", pad.alpha}
        });
    }
    if (current.environment.present) {
        const MapEnvironmentConfig& env = current.environment;
        root["environment"] = {
            {"present", true},
            {"skybox_enabled", env.skyboxEnabled},
            {"skybox_folder", env.skyboxFolder},
            {"skybox_rotation_speed", env.skyboxRotationSpeed},
            {"skybox_rainbow_speed", env.skyboxRainbowSpeed},
            {"skybox_scale_x", env.skyboxScaleX}, {"skybox_scale_y", env.skyboxScaleY},
            {"skybox_offset_x", env.skyboxOffsetX}, {"skybox_offset_y", env.skyboxOffsetY},
            {"fog_enabled", env.fogEnabled},
            {"fog_color", {env.fogColor.r, env.fogColor.g, env.fogColor.b}},
            {"fog_start_m", env.fogStartM},
            {"fog_end_m", env.fogEndM},
            {"fog_density", env.fogDensity},
            {"fog_density_mode", env.fogDensityMode},
            {"rain_enabled", env.rainEnabled},
            {"rain_intensity", env.rainIntensity}, {"rain_speed", env.rainSpeed},
            {"rain_wind_x", env.rainWindX}, {"rain_wind_y", env.rainWindY},
            {"rain_streak_length", env.rainStreakLength},
            {"ambient_color", {env.ambientColor.r, env.ambientColor.g,
                               env.ambientColor.b}},
            {"ambient_intensity", env.ambientIntensity},
            {"daynight_enabled", env.dayNightEnabled},
            {"start_hour", env.startHour},
            {"cycle_seconds", env.cycleSeconds},
            {"day_intensity", env.dayIntensity},
            {"night_intensity", env.nightIntensity}
        };
    } else {
        // The registry owns this key now: a reset removes the authored block
        // instead of leaving the previous file copy in place.
        root.erase("environment");
    }
    return root;
}

} // namespace

bool mapEntityContainsPoint(const MapEntity& entity, const glm::vec3& point)
{
    const glm::vec3 d = point - entity.position;
    const bool hasBox = entity.size.x > 1.001f || entity.size.y > 1.001f ||
                        entity.size.z > 1.001f;
    if (hasBox) {
        const glm::vec3 half(std::max(entity.size.x, 0.0f) * 0.5f,
                             std::max(entity.size.y, 0.0f) * 0.5f,
                             std::max(entity.size.z, 0.0f) * 0.5f);
        if (std::abs(d.x) <= half.x && std::abs(d.y) <= half.y &&
            std::abs(d.z) <= half.z)
            return true;
    }
    return glm::dot(d, d) <= entity.radius * entity.radius;
}

namespace {
bool gResidentRegistryRejected = false;
}

bool MapConfigRegistry::residentRejected()
{
    return gResidentRegistryRejected;
}

MapConfigRegistry& MapConfigRegistry::instance()
{
    // R-MAP-EDITOR-SESSION-01 / issue-d73c3dfb4d78: keep the authored map
    // document (including unsaved draft and revision history) in the host's
    // resident object store so a whole-game generation swap cannot reset it.
    // A layout-incompatible build rejects the resident object and falls back
    // to a fresh local registry rather than corrupting/misreading its memory.
    static MapConfigRegistry* sResident = nullptr;
    if (sResident) return *sResident;
    bool created = false;
    constexpr std::uint64_t kResidentSchema = 4;
    void* storage = mimita::game::ensureResidentObject(
        mimita::host::StateObjectId::MapConfigRegistry,
        sizeof(MapConfigRegistry), alignof(MapConfigRegistry), &created);
    if (storage) {
        auto* resident = static_cast<MapConfigRegistry*>(storage);
        if (created) new (resident) MapConfigRegistry();
        if (resident->mResidentSchema == kResidentSchema) {
            sResident = resident;
            return *sResident;
        }
        if (!gResidentRegistryRejected) {
            gResidentRegistryRejected = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.session.rejected", "map-config",
                "resident map registry layout mismatch; using fresh registry",
                0, nlohmann::json{{"expected_schema", kResidentSchema},
                                  {"found_schema", resident->mResidentSchema}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    static MapConfigRegistry fallback;
    return fallback;
}

std::string MapConfigRegistry::pathForMap(const std::string& mapId)
{
    return "config/maps/" + mapId + ".json";
}



uint64_t mapConfigContentHash(const std::string& json)
{
    uint64_t hash = 1469598103934665603ull;
    for (unsigned char c : json) {
        hash ^= (uint64_t)c;
        hash *= 1099511628211ull;
    }
    return hash ? hash : 1ull;
}

std::string MapConfigRegistry::resolveConfigPath() const
{
    return resolveUnderConfig(pathForMap(mCurrent.mapId));
}

bool MapConfigRegistry::load(const std::string& mapId)
{
    // R-TDM-LUAU-LIFECYCLE-01: authored project maps are read directly from
    // the project's working revision. The server pins that revision; remote
    // clients receive the same document through the authoritative snapshot.
    if (MimitaMapProject::isProjectMapId(mapId)) {
        const std::string projectId =
            MimitaMapProject::projectIdFromMapId(mapId);
        MimitaWorldProject::WorldProjectStore& store =
            MimitaWorldProject::WorldProjectStore::instance();
        std::string mapJson;
        std::string error;
        if (!MimitaWorldProject::WorldProjectStore::validProjectId(projectId) ||
            !store.readWorking(projectId, mapJson, &error)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map-entity.load-failed", mapId,
                "project map working document could not be read", 0,
                nlohmann::json{{"map", mapId}, {"project_id", projectId},
                               {"error", error},
                               {"result", "project_working_unreadable"}},
                __FILE__, __LINE__, __FUNCTION__);
            return false;
        }
        const std::filesystem::path workingPath =
            std::filesystem::path(store.root()) / projectId / "working" /
            "map.json";
        std::istringstream input(mapJson);
        // trackFile=true keeps the working path so toJsonString() marks the
        // document with creation_base_map=arena1 for remote clients.
        return loadFromStream(mapId, workingPath.string(), input, true);
    }
    // R-CREATION-HOST-01: retain the active creation's working map when the
    // authoritative session reloads its map by ID.
    const std::filesystem::path currentPath(mPath);
    if (!mRemoteSnapshot && mCurrent.mapId == mapId &&
        currentPath.filename() == "map.json" &&
        currentPath.parent_path().filename() == "working") {
        const std::string workingPath = mPath;
        return loadFromFile(mapId, workingPath);
    }
    return loadFromFile(mapId, resolveUnderConfig(pathForMap(mapId)));
}

bool MapConfigRegistry::loadFromFile(const std::string& mapId,
                                     const std::string& nextPath)
{
    std::ifstream file(nextPath);
    if (!file.is_open()) {
        Debug::warn(Debug::Category::Duel,
            "[MAP CONFIG] no config file for map=%s (path=%s)\n",
            mapId.c_str(), nextPath.c_str());
        if (mCurrent.mapId != mapId) {
            mCurrent = MapObjectiveConfig{};
            mCurrent.mapId = mapId;
            mPath = nextPath;
            mLastWrite = {};
        }
        mRemoteSnapshot = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-entity.load-failed", mapId, "map config file could not be opened", 0,
            nlohmann::json{{"map", mapId}, {"config_path", nextPath},
                           {"result", "missing_or_unreadable"}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    return loadFromStream(mapId, nextPath, file, true);
}

bool MapConfigRegistry::loadFromJsonString(const std::string& mapId,
                                           const std::string& jsonText,
                                           const std::string& sourceLabel)
{
    std::istringstream input(jsonText);
    return loadFromStream(mapId, sourceLabel, input, false);
}

bool MapConfigRegistry::loadFromStream(const std::string& mapId,
                                       const std::string& nextPath,
                                       std::istream& input,
                                       bool trackFile)
{
    try {
        const json root = parseJsonConfig(input);
        const uint64_t contentHash = diagnosticContentHash(root.dump());
        MapObjectiveConfig next;
        next.mapId = mapId;
        next.loaded = true;
        const auto recordRejectedFile = [&]() {
            // Advance the tracked mtime on a rejected authored file so the
            // hot-reload poller retries only after the file changes instead of
            // emitting the same rejection event every frame.
            if (trackFile && mCurrent.mapId == mapId)
                mLastWrite = getLastWrite(nextPath);
        };

        // Reject unsupported authored geometry before touching the active map.
        // Older readers that do not know this gate are documented as
        // incompatible with Boolean maps; new builds fail closed here.
        if (root.contains("geometry_format_version"))
        {
            const json& versionValue = root["geometry_format_version"];
            if (!versionValue.is_number_integer() || versionValue.get<int>() < 0 ||
                versionValue.get<int>() > 2)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Errors,
                    "map.geometry-format.rejected", mapId,
                    "unsupported authored geometry format version", 0,
                    nlohmann::json{{"map", mapId}, {"config_path", nextPath},
                                   {"geometry_format_version",
                                    versionValue.is_number_integer()
                                        ? versionValue.get<int>() : -1},
                                   {"supported_max", 2}},
                    __FILE__, __LINE__, __FUNCTION__);
                recordRejectedFile();
                return false;
            }
        }
        if (root.contains("required_features"))
        {
            if (!root["required_features"].is_array())
            {
                recordRejectedFile();
                return false;
            }
            for (const auto& feature : root["required_features"])
            {
                if (!feature.is_string() ||
                    feature.get<std::string>() != "boolean_parts_v1")
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Errors,
                        "map.geometry-format.rejected", mapId,
                        "unsupported required geometry feature", 0,
                        nlohmann::json{{"map", mapId}, {"config_path", nextPath},
                                       {"feature", feature.is_string()
                                           ? feature.get<std::string>() : std::string{}}},
                        __FILE__, __LINE__, __FUNCTION__);
                    recordRejectedFile();
                    return false;
                }
            }
        }
        if (root.contains("boolean_parts") &&
            root["boolean_parts"].is_array() &&
            !root["boolean_parts"].empty())
        {
            const int version = root.value("geometry_format_version", 0);
            if (version < 2)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Errors,
                    "map.geometry-format.rejected", mapId,
                    "boolean geometry requires format version 2", 0,
                    nlohmann::json{{"map", mapId}, {"config_path", nextPath},
                                   {"geometry_format_version", version}},
                    __FILE__, __LINE__, __FUNCTION__);
                recordRejectedFile();
                return false;
            }
        }

        if (root.contains("bomb") && root["bomb"].is_object()) {
            const auto& bomb = root["bomb"];
            if (bomb.contains("plant_seconds") && bomb["plant_seconds"].is_number())
                next.plantSeconds = std::max(0.0f, bomb["plant_seconds"].get<float>());
            if (bomb.contains("defuse_seconds") && bomb["defuse_seconds"].is_number())
                next.defuseSeconds = std::max(0.0f, bomb["defuse_seconds"].get<float>());
            if (bomb.contains("explosion_seconds") && bomb["explosion_seconds"].is_number())
                next.explosionSeconds = std::max(0.0f, bomb["explosion_seconds"].get<float>());
        }

        // Accept both the plan's nested {"objectives":{"bomb_sites":[...]}} and a
        // flat top-level "bomb_sites":[...] shape.
        const json* sites = nullptr;
        if (root.contains("objectives") && root["objectives"].is_object() &&
            root["objectives"].contains("bomb_sites") &&
            root["objectives"]["bomb_sites"].is_array())
            sites = &root["objectives"]["bomb_sites"];
        else if (root.contains("bomb_sites") && root["bomb_sites"].is_array())
            sites = &root["bomb_sites"];

        if (sites) {
            for (const auto& item : *sites) {
                if (!item.is_object()) continue;
                BombSite site;
                site.id = item.value("id", std::string{});
                if (site.id.empty()) continue;
                site.name = item.value("name", std::string{});
                site.radius = std::max(0.5f, item.value("radius", site.radius));
                site.visibleDebug = item.value("visible_debug", false);
                if (item.contains("position") && item["position"].is_array() &&
                    item["position"].size() >= 3) {
                    site.position = glm::vec3(
                        item["position"][0].get<float>(),
                        item["position"][1].get<float>(),
                        item["position"][2].get<float>());
                    site.hasPosition = true;
                }
                next.bombSites.push_back(std::move(site));
            }
        }

        auto readMapVec = [](const json& value, const glm::vec3& fallback) {
            if (!value.is_array() || value.size() < 3) return fallback;
            return glm::vec3(value[0].get<float>(), value[1].get<float>(),
                             value[2].get<float>());
        };
        auto readMapVec2 = [](const json& value, const glm::vec2& fallback) {
            if (value.is_number()) return glm::vec2(value.get<float>());
            if (!value.is_array() || value.size() < 2) return fallback;
            return glm::vec2(value[0].get<float>(), value[1].get<float>());
        };
        auto readMapVec4 = [](const json& value, const glm::vec4& fallback) {
            if (!value.is_array() || value.size() < 4) return fallback;
            return glm::vec4(value[0].get<float>(), value[1].get<float>(),
                             value[2].get<float>(), value[3].get<float>());
        };

        if (root.contains("entities") && root["entities"].is_array()) {
            for (const auto& item : root["entities"]) {
                if (!item.is_object()) continue;
                MapEntity entity;
                entity.id = item.value("id", std::string{});
                entity.name = item.value("name", std::string{});
                entity.type = item.value("type", std::string{});
                if (entity.id.empty() || entity.type.empty()) continue;
                if (item.contains("position") && item["position"].is_array() && item["position"].size() >= 3)
                    entity.position = glm::vec3(item["position"][0].get<float>(), item["position"][1].get<float>(), item["position"][2].get<float>());
                if (item.contains("size") && item["size"].is_array() && item["size"].size() >= 3)
                    entity.size = glm::vec3(item["size"][0].get<float>(), item["size"][1].get<float>(), item["size"][2].get<float>());
                entity.yaw = item.value("yaw", entity.yaw);
                entity.radius = std::max(0.1f, item.value("radius", entity.radius));
                entity.enabled = item.value("enabled", entity.enabled);
                entity.visible = item.value("visible", entity.visible);
                entity.oneShot = item.value("oneShot", item.value("one_shot", entity.oneShot));
                entity.tag = item.value("tag", std::string{});
                entity.monsterPool = item.value("monsterPool", item.value("monster_pool", entity.monsterPool));
                entity.pickupId = item.value("pickupId", item.value("pickup_id", std::string{}));
                entity.bossId = item.value("bossId", item.value("boss_id", std::string{}));
                entity.damageType = item.value("damageType", item.value("damage_type", entity.damageType));
                entity.spawnCount = std::max(1, item.value("spawnCount", item.value("spawn_count", entity.spawnCount)));
                entity.maxAlive = std::max(1, item.value("maxAlive", item.value("max_alive", entity.maxAlive)));
                entity.damage = std::max(0, item.value("damage", entity.damage));
                entity.damageIntervalTicks = std::max(1, item.value("damageIntervalTicks", item.value("damage_interval_ticks", entity.damageIntervalTicks)));
                entity.spawnCooldownTicks = std::max(1, item.value("spawnCooldownTicks", item.value("spawn_cooldown_ticks", entity.spawnCooldownTicks)));
                entity.checkpointRequirement = std::max(0, item.value("checkpointRequirement", item.value("checkpoint_requirement", entity.checkpointRequirement)));
                entity.order = std::max(0, item.value("order", entity.order));
                entity.required = item.value("required", entity.required);
                entity.activationRadius = std::max(0.0f, item.value("activationRadius", item.value("activation_radius", entity.activationRadius)));
                entity.healthMultiplier = std::max(0.0f, item.value("healthMultiplier", item.value("health_multiplier", entity.healthMultiplier)));
                entity.presetId = item.value("presetId", item.value("preset_id", std::string{}));
                entity.interactionId = item.value("interactionId", item.value("interaction_id", std::string{}));
                entity.rewardGold = std::max(0, item.value("rewardGold", item.value("reward_gold", entity.rewardGold)));
                entity.rewardXp = std::max(0, item.value("rewardXp", item.value("reward_xp", entity.rewardXp)));
                // Zombie Tower encounter volumes are one-shot unless explicitly
                // authored as repeatable.
                if (entity.type == "monster_zone" &&
                    !item.contains("oneShot") && !item.contains("one_shot"))
                    entity.oneShot = true;
                next.entities.push_back(std::move(entity));
            }
        }

        json blockItems = json::array();
        if (root.contains("blocks") && root["blocks"].is_array())
        {
            for (const auto& item : root["blocks"])
                blockItems.push_back(item);
        }
        if (root.contains("boolean_parts") && root["boolean_parts"].is_array())
        {
            for (const auto& item : root["boolean_parts"])
            {
                if (item.is_object())
                {
                    json copy = item;
                    if (!copy.contains("shape"))
                        copy["shape"] = "boolean";
                    blockItems.push_back(std::move(copy));
                }
            }
        }
        if (!blockItems.empty()) {
            next.blocks.resize(blockItems.size());
            size_t blockIndex = 0;
            for (const auto& item : blockItems) {
                if (!item.is_object()) continue;
                AuthoredBlock& block = next.blocks[blockIndex++];
                block.id = item.value("id", std::string{});
                if (block.id.empty()) continue;
                block.name = item.value("name", std::string{});
                block.shape = item.value("shape", std::string{"box"});
                if (item.contains("position") && item["position"].is_array() &&
                    item["position"].size() >= 3) {
                    block.position = glm::vec3(
                        item["position"][0].get<float>(),
                        item["position"][1].get<float>(),
                        item["position"][2].get<float>());
                }
                if (item.contains("size") && item["size"].is_array() &&
                    item["size"].size() >= 3) {
                    block.size = glm::vec3(
                        item["size"][0].get<float>(),
                        item["size"][1].get<float>(),
                        item["size"][2].get<float>());
                }
                const json* rotation = nullptr;
                if (item.contains("rotationEuler") && item["rotationEuler"].is_array())
                    rotation = &item["rotationEuler"];
                else if (item.contains("rotation_euler") && item["rotation_euler"].is_array())
                    rotation = &item["rotation_euler"];
                if (rotation && rotation->size() >= 3) {
                    block.rotationEuler = glm::vec3(
                        (*rotation)[0].get<float>(),
                        (*rotation)[1].get<float>(),
                        (*rotation)[2].get<float>());
                }
                block.profile.clear();
                if (item.contains("profile") && item["profile"].is_array())
                {
                    for (const auto& pt : item["profile"])
                    {
                        if (!pt.is_array() || pt.size() < 2)
                            continue;
                        block.profile.emplace_back(pt[0].get<float>(),
                                                   pt[1].get<float>());
                    }
                }
                block.profileAxis = std::clamp(
                    item.value("profile_axis", block.profileAxis), 0, 2);
                block.profileFlip = item.value("profile_flip", false);
                block.arcDegrees = item.value("arc_degrees", block.arcDegrees);
                block.convex = item.value("convex", block.convex);
                block.segments = std::clamp(item.value("segments", block.segments),
                                            3, 128);
                block.radiusTop = item.value("radius_top", block.radiusTop);
                block.material = item.value("material", std::string{});
                block.materialPreset = item.value("material_preset",
                    item.value("materialPreset", block.materialPreset));
                if (item.contains("uv_scale"))
                    block.uvScale = readMapVec2(item["uv_scale"], block.uvScale);
                if (item.contains("face_uv_scale") &&
                    item["face_uv_scale"].is_array()) {
                    for (int face = 0;
                         face < 6 && face < item["face_uv_scale"].size(); ++face)
                        block.faceUvScale[face] =
                            readMapVec2(item["face_uv_scale"][face],
                                        block.faceUvScale[face]);
                }
                if (item.contains("color"))
                    block.color = readMapVec4(item["color"], block.color);
                block.opacity = std::clamp(item.value("opacity", block.opacity),
                                           0.0f, 1.0f);
                block.collision = item.value("collision", true);
                block.anchored = item.value("anchored", true);
                block.density = item.value("density", 1000.0f);
                if (!std::isfinite(block.density) || block.density <= 0.0f)
                    block.density = 1000.0f;
                block.friction = std::clamp(
                    item.value("friction", block.friction), 0.0f, 4.0f);
                block.restitution = std::clamp(
                    item.value("restitution", block.restitution), 0.0f, 2.0f);
                block.massOverride = item.value("mass", block.massOverride);
                if (!std::isfinite(block.massOverride) || block.massOverride == 0.0f)
                    block.massOverride = -1.0f;
                if (item.contains("faces") && item["faces"].is_array()) {
                    for (size_t face = 0; face < 6 && face < item["faces"].size(); ++face)
                        if (item["faces"][face].is_string())
                            block.faceMaterials[face] = item["faces"][face].get<std::string>();
                }
                block.enabled = item.value("enabled", true);
                block.visible = item.value("visible", true);
                if (item.contains("tags") && item["tags"].is_array()) {
                    for (const auto& tag : item["tags"])
                        if (tag.is_string()) block.tags.push_back(tag.get<std::string>());
                }
                if (item.contains("boolean_data")) {
                    if (item["boolean_data"].is_string())
                        block.booleanData = item["boolean_data"].get<std::string>();
                    else
                        block.booleanData = item["boolean_data"].dump();
                }
            }
            next.blocks.resize(blockIndex);
            for (const AuthoredBlock& block : next.blocks)
            {
                if (block.shape != "boolean")
                    continue;
                MapBooleanBakedMesh validated;
                std::string validateError;
                if (mapBooleanExtractBaked(block, validated, validateError))
                    continue;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Errors,
                    "map.geometry-format.rejected", mapId,
                    "invalid or stale Boolean baked geometry; map load rejected",
                    0,
                    nlohmann::json{{"map", mapId}, {"config_path", nextPath},
                                   {"block_id", block.id},
                                   {"reason", validateError},
                                   {"result", "rejected"}},
                    __FILE__, __LINE__, __FUNCTION__);
                recordRejectedFile();
                return false;
            }
        }
        const auto parseConstraint = [&](const json& item,
                                         const std::string& fallbackKind) {
            if (!item.is_object()) return;
            AuthoredConstraint constraint;
            constraint.id = item.value("id", std::string{});
            if (constraint.id.empty()) return;
            for (const AuthoredConstraint& existing : next.constraints)
                if (existing.id == constraint.id) return;
            constraint.name = item.value("name", std::string{});
            constraint.kind = item.value("type", item.value("kind",
                                                           fallbackKind));
            if (constraint.kind.empty()) constraint.kind = fallbackKind;
            constraint.from = item.value("from", std::string{});
            constraint.to = item.value("to", std::string{});
            constraint.enabled = item.value("enabled", true);
            constraint.length = item.value("length", 1.0f);
            constraint.restLength = item.value("rest_length", 0.0f);
            constraint.stiffness = item.value("stiffness", 0.0f);
            constraint.damping = item.value("damping", 0.0f);
            constraint.maxForce = item.value("max_force", 0.0f);
            constraint.motorSpeed = item.value("motor_speed", 0.0f);
            constraint.motorMaxForce = item.value("motor_max_force", 0.0f);
            constraint.breakForce = item.value("break_force", 0.0f);
            if (item.contains("axis") && item["axis"].is_array() &&
                item["axis"].size() >= 3) {
                constraint.axis = glm::vec3(
                    item["axis"][0].get<float>(),
                    item["axis"][1].get<float>(),
                    item["axis"][2].get<float>());
            }
            // Load preserves dangling references and malformed values so the
            // editor can report and repair them instead of silently deleting.
            next.constraints.push_back(std::move(constraint));
        };
        if (root.contains("constraints") && root["constraints"].is_array())
            for (const auto& item : root["constraints"])
                parseConstraint(item, "point");
        if (root.contains("ropes") && root["ropes"].is_array())
            for (const auto& item : root["ropes"])
                parseConstraint(item, "rope");

        if (root.contains("vehicles") && root["vehicles"].is_array()) {
            for (const auto& item : root["vehicles"]) {
                if (!item.is_object()) continue;
                MapVehicleSpawn vehicle;
                vehicle.id = item.value("id", std::string{});
                if (vehicle.id.empty()) continue;
                vehicle.name = item.value("name", std::string{});
                vehicle.templateId = item.value("template", std::string{"car_sedan"});
                if (item.contains("position") && item["position"].is_array() &&
                    item["position"].size() >= 3) {
                    vehicle.position = glm::vec3(
                        item["position"][0].get<float>(),
                        item["position"][1].get<float>(),
                        item["position"][2].get<float>());
                }
                vehicle.yaw = item.value("yaw", 0.0f);
                vehicle.pitch = item.value("pitch", 0.0f);
                vehicle.roll = item.value("roll", 0.0f);
                vehicle.enabled = item.value("enabled", true);
                next.vehicles.push_back(std::move(vehicle));
            }
        }

        if (root.contains("glb_objects") && root["glb_objects"].is_array()) {
            next.glbObjects.reserve(root["glb_objects"].size());
            for (const auto& item : root["glb_objects"]) {
                if (!item.is_object()) continue;
                next.glbObjects.emplace_back();
                MapGLBObjectOverride& object = next.glbObjects.back();
                object.id = item.value("id", std::string{});
                if (object.id.empty()) continue;
                object.name = item.value("name", std::string{});
                object.material = item.value("material", std::string{});
                object.source = item.value("source", std::string{});
                object.instanceId = item.value("instance_id", std::string{});
                object.visible = item.value("visible", true);
                object.collision = item.value("collision", true);
                object.deleted = item.value("deleted", false);
                object.clone = item.value("clone", false);
                auto readVec3 = [&item](const char* key, glm::vec3 fallback) {
                    if (!item.contains(key) || !item[key].is_array() ||
                        item[key].size() < 3)
                        return fallback;
                    return glm::vec3(item[key][0].get<float>(),
                                     item[key][1].get<float>(),
                                     item[key][2].get<float>());
                };
                object.position = readVec3("position", object.position);
                object.rotation = readVec3("rotation", object.rotation);
                object.scale = readVec3("scale", object.scale);
            }
        }

        next.generateWholeWorld = root.value("generate_whole_world",
            root.value("generateWholeWorld", next.generateWholeWorld));
        next.worldMode = root.value("world_mode",
            root.value("worldMode", next.worldMode));
        if (next.worldMode != "static" && next.worldMode != "procedural" &&
            next.worldMode != "mixed")
            next.worldMode = next.generateWholeWorld ? "procedural" : "static";

        if (root.contains("chunks") && root["chunks"].is_array()) {
            for (const auto& item : root["chunks"]) {
                if (!item.is_object()) continue;
                AuthoredChunk chunk;
                chunk.id = item.value("id", std::string{});
                if (chunk.id.empty()) continue;
                chunk.name = item.value("name", std::string{});
                chunk.geometryPath = item.value("geometry", item.value("geometry_path", std::string{}));
                chunk.blobSha256 = item.value("blob_sha256", item.value("blobSha256", std::string{}));
                if (item.contains("bounds_min"))
                    chunk.boundsMin = readMapVec(item["bounds_min"], chunk.boundsMin);
                if (item.contains("bounds_max"))
                    chunk.boundsMax = readMapVec(item["bounds_max"], chunk.boundsMax);
                if (item.contains("origin"))
                    chunk.origin = readMapVec(item["origin"], chunk.origin);
                chunk.yaw = item.value("yaw", chunk.yaw);
                chunk.enabled = item.value("enabled", true);
                chunk.visible = item.value("visible", true);
                if (item.contains("tags") && item["tags"].is_array()) {
                    for (const auto& tag : item["tags"])
                        if (tag.is_string()) chunk.tags.push_back(tag.get<std::string>());
                }
                if (item.contains("parts") && item["parts"].is_array()) {
                    for (const auto& partItem : item["parts"]) {
                        if (!partItem.is_object()) continue;
                        ChunkPart part;
                        part.id = partItem.value("id", std::string{});
                        if (part.id.empty()) continue;
                        part.name = partItem.value("name", std::string{});
                        part.kind = partItem.value("kind", part.kind);
                        if (partItem.contains("position"))
                            part.position = readMapVec(partItem["position"], part.position);
                        if (partItem.contains("size"))
                            part.size = readMapVec(partItem["size"], part.size);
                        if (partItem.contains("rotation"))
                            part.rotationEuler = readMapVec(partItem["rotation"], part.rotationEuler);
                        part.material = partItem.value("material", std::string{});
                        part.materialPreset = partItem.value("material_preset",
                            partItem.value("materialPreset", part.materialPreset));
                        if (partItem.contains("color"))
                            part.color = readMapVec4(partItem["color"], part.color);
                        part.opacity = std::clamp(partItem.value("opacity", part.opacity),
                                                 0.0f, 1.0f);
                        part.collision = partItem.value("collision", true);
                        part.anchored = partItem.value("anchored", true);
                        part.visible = partItem.value("visible", true);
                        if (partItem.contains("faces") && partItem["faces"].is_array()) {
                            for (size_t face = 0; face < 6 && face < partItem["faces"].size(); ++face)
                                if (partItem["faces"][face].is_string())
                                    part.faceMaterials[face] = partItem["faces"][face].get<std::string>();
                        }
                        if (partItem.contains("uv_scale"))
                            part.uvScale = readMapVec2(partItem["uv_scale"], part.uvScale);
                        if (partItem.contains("face_uv_scale") &&
                            partItem["face_uv_scale"].is_array()) {
                            for (size_t face = 0; face < 6 &&
                                 face < partItem["face_uv_scale"].size(); ++face)
                                part.faceUvScale[face] = readMapVec2(
                                    partItem["face_uv_scale"][face],
                                    part.faceUvScale[face]);
                        }
                        chunk.parts.push_back(std::move(part));
                    }
                }
                if (item.contains("connectors") && item["connectors"].is_array()) {
                    for (const auto& connectorItem : item["connectors"]) {
                        if (!connectorItem.is_object()) continue;
                        AuthoredChunkConnector connector;
                        connector.id = connectorItem.value("id", std::string{});
                        connector.name = connectorItem.value("name", std::string{});
                        connector.side = connectorItem.value("side", std::string{});
                        connector.orientation = connectorItem.value("orientation", std::string{});
                        connector.role = connectorItem.value("role", connector.role);
                        connector.radius = std::max(0.01f, connectorItem.value(
                            "radius", connector.radius));
                        if (connectorItem.contains("position"))
                            connector.position = readMapVec(connectorItem["position"], connector.position);
                        if (connectorItem.contains("tags") && connectorItem["tags"].is_array()) {
                            for (const auto& tag : connectorItem["tags"])
                                if (tag.is_string()) connector.tags.push_back(tag.get<std::string>());
                        }
                        if (connectorItem.contains("links") && connectorItem["links"].is_array()) {
                            for (const auto& link : connectorItem["links"])
                                if (link.is_string()) connector.links.push_back(link.get<std::string>());
                        }
                        chunk.connectors.push_back(std::move(connector));
                    }
                }
                if (item.contains("spawn_points") && item["spawn_points"].is_array()) {
                    for (const auto& spawnItem : item["spawn_points"]) {
                        if (!spawnItem.is_object()) continue;
                        ChunkSpawnPoint spawn;
                        spawn.id = spawnItem.value("id", std::string{});
                        if (spawn.id.empty()) continue;
                        spawn.name = spawnItem.value("name", std::string{});
                        if (spawnItem.contains("position"))
                            spawn.position = readMapVec(spawnItem["position"], spawn.position);
                        spawn.radius = std::max(0.05f, spawnItem.value(
                            "radius", spawn.radius));
                        spawn.allowedActors = spawnItem.value(
                            "allowed_actors", spawnItem.value(
                                "allowedActors", spawn.allowedActors));
                        if (spawn.allowedActors != "human" &&
                            spawn.allowedActors != "npc" &&
                            spawn.allowedActors != "any")
                            spawn.allowedActors = "any";
                        spawn.enabled = spawnItem.value("enabled", true);
                        chunk.spawnPoints.push_back(std::move(spawn));
                    }
                }
                next.chunks.push_back(std::move(chunk));
            }
        }

        if (root.contains("attachments") && root["attachments"].is_array()) {
            for (const auto& item : root["attachments"]) {
                if (!item.is_object()) continue;
                MapAttachment attachment;
                attachment.id = item.value("id", std::string{});
                if (attachment.id.empty()) continue;
                attachment.name = item.value("name", std::string{});
                attachment.type = item.value("type", std::string{"Attachment"});
                attachment.parentKind = item.value("parent_kind", std::string{});
                attachment.parentId = item.value("parent_id", std::string{});
                attachment.childKind = item.value("child_kind", std::string{});
                attachment.childId = item.value("child_id", std::string{});
                auto readVec = [&](const char* key, glm::vec3& out) {
                    if (item.contains(key) && item[key].is_array() &&
                        item[key].size() >= 3) {
                        out = glm::vec3(item[key][0].get<float>(),
                                        item[key][1].get<float>(),
                                        item[key][2].get<float>());
                    }
                };
                readVec("local_position", attachment.localPosition);
                readVec("local_rotation", attachment.localRotation);
                readVec("local_scale", attachment.localScale);
                attachment.value = item.value("value", std::string{});
                attachment.anchored = item.value("anchored", true);
                attachment.mass = std::max(0.001f, item.value("mass", 1.0f));
                attachment.density = std::max(0.001f, item.value("density", 700.0f));
                attachment.materialStrength = std::max(
                    0.001f, item.value("material_strength", 100.0f));
                next.attachments.push_back(std::move(attachment));
            }
        }

        if (root.contains("object_groups") && root["object_groups"].is_array()) {
            for (const auto& item : root["object_groups"]) {
                if (!item.is_object()) continue;
                MapObjectGroup group;
                group.id = item.value("id", std::string{});
                if (group.id.empty()) continue;
                group.type = item.value("type", std::string{"model"});
                if (group.type != "model" && group.type != "folder") group.type = "model";
                group.name = item.value("name", std::string{});
                group.primaryKind = item.value("primary_kind",
                    item.value("primaryKind", std::string{}));
                group.primaryId = item.value("primary_id",
                    item.value("primaryId", std::string{}));
                group.parentFolderId = item.value("parent_folder_id",
                    item.value("parentFolderId", item.value("parent",
                    std::string{})));
                if (item.contains("members") && item["members"].is_array()) {
                    for (const auto& memberItem : item["members"]) {
                        if (!memberItem.is_object()) continue;
                        MapGroupMember member;
                        member.kind = memberItem.value("kind", std::string{});
                        member.id = memberItem.value("id", std::string{});
                        if (!member.kind.empty() && !member.id.empty())
                            group.members.push_back(std::move(member));
                    }
                }
                // Folders may be empty or hold one member. Models keep their
                // existing at-least-two-members contract.
                if (group.members.empty() && group.type != "folder") continue;
                next.objectGroups.push_back(std::move(group));
            }
        }

        if (root.contains("spawn_manifest") && root["spawn_manifest"].is_object()) {
            const auto& manifest = root["spawn_manifest"];
            next.spawnManifestComplete = manifest.value("complete", false);
            if (manifest.contains("entries") && manifest["entries"].is_array()) {
                for (const auto& item : manifest["entries"]) {
                    if (!item.is_object()) continue;
                    MapSpawnManifestEntry entry;
                    entry.id = item.value("id", std::string{});
                    entry.sourceNodeId = item.value("source_node_id",
                        item.value("sourceNodeId", std::string{}));
                    if (entry.id.empty()) entry.id = entry.sourceNodeId;
                    if (entry.id.empty() && entry.sourceNodeId.empty()) continue;
                    entry.sourceNodeIndex = item.value("source_node_index",
                        item.value("sourceNodeIndex", -1));
                    entry.source = item.value("source", std::string{"map_glb"});
                    entry.enabled = item.value("enabled", true);
                    entry.orphaned = item.value("orphaned", false);
                    entry.position = readMapVec(item.value("position",
                        json::array({0.0f, 0.0f, 0.0f})), entry.position);
                    entry.yaw = item.value("yaw", 0.0f);
                    entry.tag = item.value("tag", std::string{});
                    next.spawnManifest.push_back(std::move(entry));
                }
            }
            // An explicitly empty complete manifest means all inherited
            // spawns were removed. Only malformed manifests need fallback.
            if (!manifest.contains("entries") || !manifest["entries"].is_array() ||
                (next.spawnManifest.empty() && !manifest["entries"].empty()))
                next.spawnManifestComplete = false;
        }

        if (root.contains("generation_zones") && root["generation_zones"].is_array()) {
            for (const auto& item : root["generation_zones"]) {
                if (!item.is_object()) continue;
                GenerationZone zone;
                zone.id = item.value("id", std::string{});
                if (zone.id.empty()) continue;
                zone.name = item.value("name", zone.id);
                if (item.contains("bounds_min"))
                    zone.boundsMin = readMapVec(item["bounds_min"], zone.boundsMin);
                if (item.contains("bounds_max"))
                    zone.boundsMax = readMapVec(item["bounds_max"], zone.boundsMax);
                zone.seed = item.value("seed", 0u);
                zone.generatorVersion = item.value("generator_version",
                    item.value("generatorVersion", zone.generatorVersion));
                zone.ruleSet = item.value("rule_set", item.value("ruleSet", zone.ruleSet));
                zone.modeId = item.value("mode", item.value("mode_id", zone.modeId));
                zone.plane = item.value("plane", zone.plane);
                if (item.contains("origin"))
                    zone.origin = readMapVec(item["origin"], zone.origin);
                if (item.contains("cell_size"))
                    zone.cellSize = readMapVec(item["cell_size"], zone.cellSize);
                if (item.contains("chunk_size_vec"))
                    zone.chunkSizeVec = readMapVec(item["chunk_size_vec"], zone.chunkSizeVec);
                if (item.contains("repeat_axes") && item["repeat_axes"].is_array() &&
                    item["repeat_axes"].size() >= 3) {
                    for (int axis = 0; axis < 3; ++axis) {
                        const json& axisValue = item["repeat_axes"][axis];
                        zone.repeatAxes[axis] = axisValue.is_boolean()
                            ? (axisValue.get<bool>() ? 1 : 0)
                            : (axisValue.is_number() && axisValue.get<int>() != 0 ? 1 : 0);
                    }
                }
                if (item.contains("stream_radius") && item["stream_radius"].is_array() &&
                    item["stream_radius"].size() >= 3) {
                    const std::string radiusSpacing = item.value(
                        "spacing_mode", zone.spacingMode);
                    const int radiusLimit = radiusSpacing == "connector"
                        ? 10000 : 16;
                    for (int axis = 0; axis < 3; ++axis)
                        zone.streamRadius[axis] = std::clamp(
                            item["stream_radius"][axis].get<int>(), 0,
                            radiusLimit);
                }
                zone.spacingMode = item.value("spacing_mode", zone.spacingMode);
                zone.connectorGap = std::max(0.0f, item.value("connector_gap", zone.connectorGap));
                zone.maxBranchDepth = std::max(0, item.value("max_branch_depth", zone.maxBranchDepth));
                zone.allowCycles = item.value("allow_cycles", zone.allowCycles);
                zone.allowCrossings = item.value("allow_crossings", zone.allowCrossings);
                zone.chunkSize = std::max(4.0f, item.value("chunk_size",
                    item.value("chunkSize", zone.chunkSize)));
                zone.streamRadiusChunks = std::clamp(item.value("stream_radius_chunks",
                    item.value("streamRadiusChunks", zone.streamRadiusChunks)), 0, 8);
                zone.enabled = item.value("enabled", true);
                if (item.contains("chunk_dependencies") &&
                    item["chunk_dependencies"].is_array()) {
                    for (const auto& dependency : item["chunk_dependencies"])
                        if (dependency.is_string())
                            zone.chunkDependencies.push_back(dependency.get<std::string>());
                }
                next.generationZones.push_back(std::move(zone));
            }
        }

        if (root.contains("npc_presets") && root["npc_presets"].is_array()) {
            for (const auto& item : root["npc_presets"]) {
                if (!item.is_object()) continue;
                NpcPreset preset;
                preset.id = item.value("id", std::string{});
                if (preset.id.empty()) continue;
                preset.roleId = item.value("role_id", item.value("roleId", std::string{}));
                preset.movementProfile = item.value("movement_profile", item.value("movementProfile", std::string{}));
                preset.weaponSet = item.value("weapon_set", item.value("weaponSet", std::string{}));
                preset.appearance = item.value("appearance", std::string{});
                preset.animation = item.value("animation", std::string{});
                preset.rewardGold = std::max(0, item.value("reward_gold", item.value("rewardGold", preset.rewardGold)));
                preset.rewardXp = std::max(0, item.value("reward_xp", item.value("rewardXp", preset.rewardXp)));
                preset.enabled = item.value("enabled", true);
                preset.revision = std::max(1, item.value("revision", 1));
                const std::string updateMode = item.value("update_mode", item.value("updateMode", std::string("future")));
                preset.updateMode = updateMode == "existing" ? "existing" : "future";
                if (item.contains("tags") && item["tags"].is_array()) {
                    for (const auto& tag : item["tags"])
                        if (tag.is_string()) preset.tags.push_back(tag.get<std::string>());
                }
                next.npcPresets.push_back(std::move(preset));
            }
        }

        if (root.contains("authored_actors") && root["authored_actors"].is_array()) {
            for (const auto& item : root["authored_actors"]) {
                if (!item.is_object()) continue;
                AuthoredActor actor;
                actor.id = item.value("id", std::string{});
                if (actor.id.empty()) continue;
                actor.name = item.value("name", actor.id);
                actor.presetId = item.value("preset_id",
                    item.value("presetId", std::string{}));
                actor.behaviorProfile = item.value("behavior_profile",
                    item.value("behaviorProfile", std::string{}));
                actor.avatar = item.value("avatar", std::string{});
                if (item.contains("position") && item["position"].is_array() &&
                    item["position"].size() >= 3) {
                    actor.position = glm::vec3(
                        item["position"][0].get<float>(),
                        item["position"][1].get<float>(),
                        item["position"][2].get<float>());
                }
                actor.yaw = item.value("yaw", 0.0f);
                actor.enabled = item.value("enabled", true);
                actor.playerCharacter = item.value("player_character",
                    item.value("playerCharacter", false));
                if (std::isfinite(actor.position.x) &&
                    std::isfinite(actor.position.y) &&
                    std::isfinite(actor.position.z) &&
                    std::isfinite(actor.yaw))
                    next.authoredActors.push_back(std::move(actor));
            }
        }

        if (root.contains("weapon_overrides") && root["weapon_overrides"].is_array()) {
            for (const auto& item : root["weapon_overrides"]) {
                if (!item.is_object()) continue;
                WorldWeaponOverride overrideValue;
                overrideValue.id = item.value("id", std::string{});
                if (overrideValue.id.empty()) continue;
                overrideValue.weaponId = item.value("weapon_id", item.value("weaponId", std::string{}));
                overrideValue.field = item.value("field", std::string{});
                overrideValue.value = item.value("value", std::string{});
                overrideValue.enabled = item.value("enabled", true);
                next.weaponOverrides.push_back(std::move(overrideValue));
            }
        }

        if (root.contains("interactions") && root["interactions"].is_array()) {
            for (const auto& item : root["interactions"]) {
                if (!item.is_object()) continue;
                AuthoredInteraction interaction;
                interaction.id = item.value("id", std::string{});
                if (interaction.id.empty()) continue;
                interaction.actionId = item.value("action", item.value("action_id", std::string{}));
                interaction.prompt = item.value("prompt", std::string{});
                interaction.targetKind = item.value("target_kind", item.value("targetKind", std::string{}));
                interaction.targetId = item.value("target_id", item.value("targetId", std::string{}));
                interaction.range = std::max(0.25f, item.value("range", interaction.range));
                interaction.inputMode = item.value("mode", item.value("input_mode", interaction.inputMode));
                interaction.holdTicks = std::max(0, item.value("hold_ticks", item.value("holdTicks", interaction.holdTicks)));
                if (interaction.inputMode != "hold" && interaction.inputMode != "touch")
                    interaction.inputMode = "press";
                if (interaction.inputMode == "hold" && interaction.holdTicks <= 0)
                    interaction.holdTicks = 30;
                interaction.toolId = item.value("tool_id", item.value("toolId", std::string{}));
                interaction.requiredSurvivalPoints = std::max(
                    0, item.value("required_survival_points",
                                  item.value("requiredSurvivalPoints", 0)));
                interaction.touchCooldownTicks = std::max(
                    1, item.value("touch_cooldown_ticks",
                                  item.value("touchCooldownTicks",
                                             interaction.touchCooldownTicks)));
                interaction.enabled = item.value("enabled", true);
                next.interactions.push_back(std::move(interaction));
            }
        }

        if (root.contains("payload") && root["payload"].is_object()) {
            const auto& payload = root["payload"];
            next.payload.present = true;
            auto readVec = [](const json& j, const glm::vec3& fallback) {
                if (!j.is_array() || j.size() < 3) return fallback;
                return glm::vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
            };
            if (payload.contains("cart_origin")) {
                const auto& origin = payload["cart_origin"];
                if (origin.is_array() && origin.size() >= 3) {
                    next.payload.cartOrigin = glm::vec3(
                        origin[0].get<float>(), origin[1].get<float>(), origin[2].get<float>());
                    next.payload.hasCartOrigin = true;
                } else if (origin.is_object()) {
                    if (origin.contains("position") && origin["position"].is_array() &&
                        origin["position"].size() >= 3) {
                        next.payload.cartOrigin = glm::vec3(
                            origin["position"][0].get<float>(),
                            origin["position"][1].get<float>(),
                            origin["position"][2].get<float>());
                        next.payload.hasCartOrigin = true;
                    }
                    next.payload.cartYaw = origin.value("yaw", next.payload.cartYaw);
                }
            }
            if (payload.contains("facing_mode") && payload["facing_mode"].is_string()) {
                const std::string mode = payload["facing_mode"].get<std::string>();
                next.payload.cartFixedFacing = mode == "fixed";
            }
            if (payload.contains("interaction_box") && payload["interaction_box"].is_object()) {
                const auto& box = payload["interaction_box"];
                if (box.contains("size"))
                    next.payload.interactionSize = readVec(box["size"], next.payload.interactionSize);
                if (box.contains("offset"))
                    next.payload.interactionOffset = readVec(box["offset"], next.payload.interactionOffset);
                if (box.contains("rotationEuler"))
                    next.payload.interactionRotationEuler = readVec(box["rotationEuler"], next.payload.interactionRotationEuler);
                else if (box.contains("rotation_euler"))
                    next.payload.interactionRotationEuler = readVec(box["rotation_euler"], next.payload.interactionRotationEuler);
            }
            if (payload.contains("cart_size"))
                next.payload.cartSize = readVec(payload["cart_size"], next.payload.cartSize);
            else if (payload.contains("cartSize"))
                next.payload.cartSize = readVec(payload["cartSize"], next.payload.cartSize);
            if (payload.contains("route") && payload["route"].is_array()) {
                for (const auto& item : payload["route"]) {
                    if (!item.is_object()) continue;
                    PayloadRoutePoint point;
                    point.id = item.value("id", std::string{});
                    if (point.id.empty()) continue;
                    point.name = item.value("name", std::string{});
                    if (item.contains("position") && item["position"].is_array() &&
                        item["position"].size() >= 3) {
                        point.position = glm::vec3(
                            item["position"][0].get<float>(),
                            item["position"][1].get<float>(),
                            item["position"][2].get<float>());
                    }
                    point.radius = std::max(0.1f, item.value("radius", point.radius));
                    point.order = std::max(0, item.value("order", point.order));
                    point.waitTicks = std::max(0, item.value("waitTicks", item.value("wait_ticks", point.waitTicks)));
                    point.enabled = item.value("enabled", true);
                    point.checkpoint = item.value("checkpoint", true);
                    point.final = item.value("final", false);
                    point.timeBonusSeconds = std::max(0.0f,
                        item.value("time_bonus_seconds",
                            item.value("timeBonusSeconds", point.timeBonusSeconds)));
                    next.payload.route.push_back(std::move(point));
                }
                std::sort(next.payload.route.begin(), next.payload.route.end(),
                    [](const PayloadRoutePoint& a, const PayloadRoutePoint& b) {
                        return a.order < b.order;
                    });
            }
        }

        auto readArenaVec = [](const json& j, const glm::vec3& fallback) {
            if (!j.is_array() || j.size() < 3) return fallback;
            return glm::vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
        };
        if (root.contains("arena") && root["arena"].is_object()) {
            const json& arena = root["arena"];
            next.arena.present = true;
            if (arena.contains("ball") && arena["ball"].is_object()) {
                const json& ball = arena["ball"];
                ArenaBallConfig& out = next.arena.ball;
                out.present = true;
                if (ball.contains("spawn"))
                    out.spawn = readArenaVec(ball["spawn"], out.spawn);
                out.radius = std::max(0.01f, ball.value("radius", out.radius));
                out.visualRadius = std::max(out.radius, ball.value("visualRadius", out.visualRadius));
                out.visualTexture = ball.value("visualTexture", out.visualTexture);
                out.visualMaterial = ball.value("visualMaterial", out.visualMaterial);
                out.visualOpacity = std::clamp(
                    ball.value("visualOpacity", out.visualOpacity), 0.0f, 1.0f);
                out.groundIndicator = ball.value("groundIndicator", out.groundIndicator);
                out.massKg = std::max(0.01f, ball.value("massKg", out.massKg));
                out.restitution = std::clamp(ball.value("restitution", out.restitution), 0.0f, 1.5f);
                out.friction = std::max(0.0f, ball.value("friction", out.friction));
                out.linearDamping = std::max(0.0f, ball.value("linearDamping", out.linearDamping));
                out.gravityMps2 = std::clamp(ball.value("gravityMps2", out.gravityMps2), 0.0f, 200.0f);
                out.maxSpeed = std::max(0.0f, ball.value("maxSpeed", out.maxSpeed));
                out.maxAngularSpeed = std::max(
                    0.0f, ball.value("maxAngularSpeed", out.maxAngularSpeed));
                out.angularDamping = std::max(
                    0.0f, ball.value("angularDamping", out.angularDamping));
            }
            if (arena.contains("goals") && arena["goals"].is_array()) {
                for (const auto& item : arena["goals"]) {
                    if (!item.is_object()) continue;
                    ArenaGoalConfig goal;
                    goal.id = item.value("id", std::string{});
                    if (goal.id.empty()) continue;
                    goal.team = item.value("team", std::string{});
                    if (item.contains("center"))
                        goal.center = readArenaVec(item["center"], goal.center);
                    if (item.contains("halfExtents"))
                        goal.halfExtents = readArenaVec(item["halfExtents"], goal.halfExtents);
                    else if (item.contains("radius"))
                        goal.halfExtents = glm::vec3(std::max(0.1f, item.value("radius", 1.0f)));
                    if (item.contains("facing"))
                        goal.facing = readArenaVec(item["facing"], goal.facing);
                    goal.enabled = item.value("enabled", true);
                    next.arena.goals.push_back(std::move(goal));
                }
            }
            if (arena.contains("kickoffs") && arena["kickoffs"].is_array()) {
                for (const auto& item : arena["kickoffs"]) {
                    if (!item.is_object()) continue;
                    ArenaKickoffConfig kickoff;
                    kickoff.id = item.value("id", std::string{});
                    if (kickoff.id.empty()) continue;
                    kickoff.team = item.value("team", std::string{});
                    if (item.contains("position"))
                        kickoff.position = readArenaVec(item["position"], kickoff.position);
                    kickoff.yaw = item.value("yaw", kickoff.yaw);
                    kickoff.enabled = item.value("enabled", true);
                    next.arena.kickoffs.push_back(std::move(kickoff));
                }
            }
        }
        if (root.contains("boost_pads") && root["boost_pads"].is_array()) {
            for (const auto& item : root["boost_pads"]) {
                if (!item.is_object()) continue;
                BoostPadConfig pad;
                pad.id = item.value("id", std::string{});
                if (pad.id.empty()) continue;
                pad.kind = item.value("kind", pad.kind);
                if (pad.kind != "big" && pad.kind != "small") pad.kind = "small";
                if (item.contains("position"))
                    pad.position = readArenaVec(item["position"], pad.position);
                pad.radius = std::max(0.1f, item.value("radius", pad.radius));
                pad.rechargeTicks = std::max(1, item.value(
                    "rechargeTicks", item.value("recharge_ticks", pad.rechargeTicks)));
                pad.enabled = item.value("enabled", true);
                pad.alpha = std::clamp(
                    item.value("alpha", pad.alpha), 0.0f, 1.0f);
                next.boostPads.push_back(std::move(pad));
            }
        }

        if (root.contains("environment") && root["environment"].is_object()) {
            const auto& envJson = root["environment"];
            MapEnvironmentConfig env;
            env.present = envJson.value("present", true);
            env.skyboxEnabled = envJson.value("skybox_enabled", env.skyboxEnabled);
            env.skyboxFolder = envJson.value("skybox_folder", std::string{});
            env.skyboxRotationSpeed = envJson.value("skybox_rotation_speed", env.skyboxRotationSpeed);
            env.skyboxRainbowSpeed = envJson.value("skybox_rainbow_speed", env.skyboxRainbowSpeed);
            env.skyboxScaleX = envJson.value("skybox_scale_x", env.skyboxScaleX);
            env.skyboxScaleY = envJson.value("skybox_scale_y", env.skyboxScaleY);
            env.skyboxOffsetX = envJson.value("skybox_offset_x", env.skyboxOffsetX);
            env.skyboxOffsetY = envJson.value("skybox_offset_y", env.skyboxOffsetY);
            env.fogEnabled = envJson.value("fog_enabled", env.fogEnabled);
            if (envJson.contains("fog_color") && envJson["fog_color"].is_array() &&
                envJson["fog_color"].size() >= 3) {
                env.fogColor = glm::vec3(
                    envJson["fog_color"][0].get<float>(),
                    envJson["fog_color"][1].get<float>(),
                    envJson["fog_color"][2].get<float>());
            }
            env.fogStartM = envJson.value("fog_start_m", env.fogStartM);
            env.fogEndM = envJson.value("fog_end_m", env.fogEndM);
            env.fogDensity = envJson.value("fog_density", env.fogDensity);
            env.fogDensityMode = envJson.value("fog_density_mode", env.fogDensityMode);
            env.rainEnabled = envJson.value("rain_enabled", env.rainEnabled);
            env.rainIntensity = envJson.value("rain_intensity", env.rainIntensity);
            env.rainSpeed = envJson.value("rain_speed", env.rainSpeed);
            env.rainWindX = envJson.value("rain_wind_x", env.rainWindX);
            env.rainWindY = envJson.value("rain_wind_y", env.rainWindY);
            env.rainStreakLength = envJson.value("rain_streak_length", env.rainStreakLength);
            if (envJson.contains("ambient_color") &&
                envJson["ambient_color"].is_array() &&
                envJson["ambient_color"].size() >= 3) {
                env.ambientColor = glm::vec3(
                    envJson["ambient_color"][0].get<float>(),
                    envJson["ambient_color"][1].get<float>(),
                    envJson["ambient_color"][2].get<float>());
            }
            env.ambientIntensity =
                envJson.value("ambient_intensity", env.ambientIntensity);
            env.dayNightEnabled =
                envJson.value("daynight_enabled", env.dayNightEnabled);
            env.startHour = envJson.value("start_hour", env.startHour);
            env.cycleSeconds = envJson.value("cycle_seconds", env.cycleSeconds);
            env.dayIntensity = envJson.value("day_intensity", env.dayIntensity);
            env.nightIntensity =
                envJson.value("night_intensity", env.nightIntensity);
            clampMapEnvironment(env);
            next.environment = std::move(env);
        }

        Debug::warn(Debug::Category::Duel,
            "[MAP CONFIG] loaded map=%s sites=%zu entities=%zu blocks=%zu route=%zu plant=%.1f defuse=%.1f explode=%.1f\n",
            mapId.c_str(), next.bombSites.size(), next.entities.size(),
            next.blocks.size(), next.payload.route.size(),
            next.plantSeconds, next.defuseSeconds, next.explosionSeconds);

        if (next.arena.present || !next.boostPads.empty()) {
            std::vector<PayloadAuthoringIssue> arenaIssues;
            const bool arenaOk = validateArenaAuthoring(next, arenaIssues);
            std::string firstIssue;
            int errorCount = 0;
            for (const PayloadAuthoringIssue& issue : arenaIssues) {
                if (issue.severity == "error") ++errorCount;
                if (firstIssue.empty()) firstIssue = issue.code + ": " + issue.message;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World,
                arenaOk ? StructuredLevel::Important : StructuredLevel::Errors,
                "arena.config.loaded", mapId,
                arenaOk ? "arena authoring is usable"
                        : "arena authoring failed validation; scoring must stay disabled",
                0,
                nlohmann::json{
                    {"map", mapId},
                    {"result", arenaOk ? "success" : "invalid"},
                    {"ball_present", next.arena.ball.present},
                    {"goal_count", next.arena.goals.size()},
                    {"kickoff_count", next.arena.kickoffs.size()},
                    {"boost_pad_count", next.boostPads.size()},
                    {"error_count", errorCount},
                    {"first_issue", firstIssue}},
                __FILE__, __LINE__, __FUNCTION__);
            if (!arenaOk) {
                Debug::warn(Debug::Category::Duel,
                    "[ARENA CONFIG] map=%s invalid: %s\n",
                    mapId.c_str(), firstIssue.c_str());
            }
        }

        mCurrent = std::move(next);
        mPath = nextPath;
        const auto writeTime = trackFile
            ? getLastWrite(mPath) : std::filesystem::file_time_type{};
        mLastWrite = writeTime;
        mRemoteSnapshot = !trackFile;
        ++mRevision;
        mSavedRevision = mRevision;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-entity.loaded", mapId, "valid map config applied", 0,
            nlohmann::json{{"map", mapId}, {"entity_count", mCurrent.entities.size()},
                           {"block_count", mCurrent.blocks.size()},
                           {"route_count", mCurrent.payload.route.size()},
                           {"revision", mRevision}, {"content_hash_fnv1a64", contentHash},
                           {"config_path", mPath}, {"remote_snapshot", mRemoteSnapshot},
                           {"result", "success"}},
            __FILE__, __LINE__, __FUNCTION__);
        return true;
    } catch (const std::exception& e) {
        Debug::error(Debug::Category::Duel,
            "[MAP CONFIG] parse error in %s: %s; keeping last valid state\n",
            nextPath.c_str(), e.what());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-entity.reload-failed", mapId, "invalid JSON; last valid state retained", 0,
            nlohmann::json{{"map", mapId}, {"config_path", nextPath}, {"remote_snapshot", !trackFile}, {"result", "retained"}, {"reason", e.what()}},
            __FILE__, __LINE__, __FUNCTION__);
        if (trackFile && mCurrent.mapId == mapId)
            mLastWrite = getLastWrite(nextPath);
        return false;
    }
}

std::string MapConfigRegistry::toJsonString(bool pretty) const
{
    json document = buildAuthoredDocument(mCurrent, json::object());
    const std::filesystem::path currentPath(mPath);
    if (!mRemoteSnapshot && currentPath.filename() == "map.json" &&
        currentPath.parent_path().filename() == "working") {
        // R-CREATION-HOST-01: creators use the shared arena1 base world.
        // Send its identity with the authored geometry for clients without a
        // local copy of the project. Never accept arbitrary asset paths.
        document["creation_base_map"] = "arena1";
    }
    return pretty ? document.dump(2) + "\n" : document.dump() + "\n";
}

bool MapConfigRegistry::pollReload()
{
    if (mRemoteSnapshot) return false;
    if (mPath.empty() || mCurrent.mapId.empty()) return false;
    const auto write = getLastWrite(mPath);
    if (write == std::filesystem::file_time_type{} || write == mLastWrite)
        return false;
    if (dirty()) {
        static std::filesystem::file_time_type lastDeferred{};
        if (write != lastDeferred) {
            lastDeferred = write;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.reload.deferred-unsaved", mCurrent.mapId,
                "external map change detected while editor edits are unsaved",
                0,
                {{"map", mCurrent.mapId}, {"config_path", mPath},
                 {"revision", mRevision}, {"saved_revision", mSavedRevision}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return false;
    }
    Debug::warn(Debug::Category::Duel,
        "[MAP CONFIG] detected change: %s\n", mPath.c_str());
    return loadFromFile(mCurrent.mapId, mPath);
}

void MapConfigRegistry::resetRuntimeState()
{
    for (auto& entity : mCurrent.entities) {
        entity.runtimeSpawned = 0;
        entity.runtimeCleared = false;
        entity.runtimeActivated = false;
        entity.runtimePlayerActivated = false;
        entity.lastActivationTick = 0;
    }
}

const MapEntity* MapConfigRegistry::findEntity(const std::string& id) const
{
    for (const auto& entity : mCurrent.entities)
        if (entity.id == id) return &entity;
    return nullptr;
}

MapEntity* MapConfigRegistry::findEntityMutable(const std::string& id)
{
    for (auto& entity : mCurrent.entities)
        if (entity.id == id) return &entity;
    return nullptr;
}

const MapObjectGroup* MapConfigRegistry::findObjectGroup(const std::string& id) const
{
    for (const auto& group : mCurrent.objectGroups)
        if (group.id == id) return &group;
    return nullptr;
}

MapObjectGroup* MapConfigRegistry::findObjectGroupMutable(const std::string& id)
{
    for (auto& group : mCurrent.objectGroups)
        if (group.id == id) return &group;
    return nullptr;
}

std::string MapConfigRegistry::createObjectGroup(
    const std::string& type, const std::vector<MapGroupMember>& members,
    const std::string& primaryKind, const std::string& primaryId,
    const std::string& name, const std::string& parentFolderId)
{
    const std::string normalizedType = type == "folder" ? "folder" : "model";
    // Folders support empty and single-member organizations. Models still
    // require at least two members.
    if (normalizedType != "folder" && members.size() < 2) return {};
    if (!parentFolderId.empty()) {
        const MapObjectGroup* parent = findObjectGroup(parentFolderId);
        if (!parent || parent->type != "folder") return {};
    }
    const std::string id = uniqueId(normalizedType);
    if (id.empty() || findObjectGroup(id)) return {};
    MapObjectGroup group;
    group.id = id;
    group.type = normalizedType;
    group.name = name.empty() ? (normalizedType == "folder" ? "Folder" : "Model") : name;
    group.primaryKind = primaryKind.empty()
        ? (members.empty() ? std::string{} : members.front().kind)
        : primaryKind;
    group.primaryId = primaryId.empty()
        ? (members.empty() ? std::string{} : members.front().id)
        : primaryId;
    group.parentFolderId = parentFolderId;
    group.members = members;
    mCurrent.objectGroups.push_back(group);
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-group.created", id, "model or folder grouping created", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"group_id", id},
                       {"group_type", group.type}, {"name", group.name},
                       {"primary_kind", group.primaryKind},
                       {"primary_id", group.primaryId},
                       {"member_count", group.members.size()},
                       {"revision", mRevision}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapConfigRegistry::deleteObjectGroup(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.objectGroups.begin(),
        mCurrent.objectGroups.end(),
        [&](const MapObjectGroup& group) { return group.id == id; });
    if (it == mCurrent.objectGroups.end()) return false;
    mCurrent.objectGroups.erase(it, mCurrent.objectGroups.end());
    markChanged();
    return true;
}

void MapConfigRegistry::pruneObjectGroupMembers(const std::string& kind,
                                                const std::string& id)
{
    bool changed = false;
    for (auto it = mCurrent.objectGroups.begin();
         it != mCurrent.objectGroups.end();) {
        const auto before = it->members.size();
        it->members.erase(std::remove_if(it->members.begin(), it->members.end(),
            [&](const MapGroupMember& member) {
                return member.kind == kind && member.id == id;
            }), it->members.end());
        if (it->members.size() != before) changed = true;
        const bool isFolder = it->type == "folder";
        if (!isFolder && it->members.size() < 2) {
            it = mCurrent.objectGroups.erase(it);
            changed = true;
            continue;
        }
        if (!it->members.empty() &&
            (it->primaryKind == kind && it->primaryId == id ||
             it->primaryKind.empty())) {
            it->primaryKind = it->members.front().kind;
            it->primaryId = it->members.front().id;
            changed = true;
        } else if (it->members.empty() &&
                   (!it->primaryKind.empty() || !it->primaryId.empty())) {
            it->primaryKind.clear();
            it->primaryId.clear();
            changed = true;
        }
        ++it;
    }
    if (changed) markChanged();
}

std::string MapConfigRegistry::uniqueId(const std::string& prefix) const
{
    std::string stem = prefix.empty() ? "object" : prefix;
    for (char& c : stem) {
        if (c == ' ' || c == '/') c = '_';
    }
    auto used = [&](const std::string& id) {
        if (findEntity(id)) return true;
        if (findBlock(id)) return true;
        if (findVehicle(id)) return true;
        if (findPayloadRoutePoint(id)) return true;
        if (findObjectGroup(id)) return true;
        for (const auto& site : mCurrent.bombSites)
            if (site.id == id) return true;
        for (const auto& goal : mCurrent.arena.goals)
            if (goal.id == id) return true;
        for (const auto& object : mCurrent.glbObjects)
            if (object.id == id) return true;
        for (const auto& chunk : mCurrent.chunks) {
            if (chunk.id == id) return true;
            for (const auto& part : chunk.parts)
                if (chunk.id + "/" + part.id == id) return true;
        }
        for (const auto& zone : mCurrent.generationZones)
            if (zone.id == id) return true;
        for (const auto& preset : mCurrent.npcPresets)
            if (preset.id == id) return true;
        for (const auto& interaction : mCurrent.interactions)
            if (interaction.id == id) return true;
        for (const auto& constraint : mCurrent.constraints)
            if (constraint.id == id) return true;
        for (const auto& attachment : mCurrent.attachments)
            if (attachment.id == id) return true;
        return false;
    };
    static std::atomic<uint64_t> allocationCounter{0};
    std::random_device random;
    for (;;) {
        const uint64_t sequence = allocationCounter.fetch_add(1,
            std::memory_order_relaxed);
        const uint64_t a = (static_cast<uint64_t>(random()) << 32) ^
            static_cast<uint64_t>(random());
        const uint64_t b = (static_cast<uint64_t>(random()) << 32) ^
            static_cast<uint64_t>(random()) ^ sequence ^
            static_cast<uint64_t>(std::chrono::steady_clock::now()
                .time_since_epoch().count());
        char suffix[33];
        std::snprintf(suffix, sizeof(suffix), "%016llx%016llx",
                      static_cast<unsigned long long>(a),
                      static_cast<unsigned long long>(b));
        const std::string id = stem + "_" + suffix;
        if (!used(id)) return id;
    }
}

const MapAttachment* findAuthoredActorObject(
    const std::vector<MapAttachment>& attachments,
    const std::string& actorId)
{
    for (const MapAttachment& attachment : attachments) {
        if (attachment.type != "ActorObject") continue;
        if (attachment.parentKind == "authored_actor" &&
            attachment.parentId == actorId)
            return &attachment;
    }
    return nullptr;
}

bool parseAuthoredActorHealthConfig(const MapAttachment& object,
                                    AuthoredActorHealthConfig& out,
                                    std::string& error)
{
    out = AuthoredActorHealthConfig{};
    if (object.value.empty()) return true;
    json parsed = json::parse(object.value, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        error = "invalid_actor_object_json";
        return false;
    }
    const json health = parsed.value("health", json::object());
    if (!health.is_object()) {
        error = "invalid_health_object";
        return false;
    }
    auto readInt = [&](const char* key, int& outValue, bool& present,
                       int minValue) -> bool {
        present = false;
        if (!health.contains(key)) return true;
        const json& value = health[key];
        if (value.is_null()) return true;
        if (!value.is_number_integer()) {
            error = std::string("invalid_") + key;
            return false;
        }
        const int v = value.get<int>();
        if (v < minValue) {
            error = std::string("invalid_") + key;
            return false;
        }
        outValue = v;
        present = true;
        return true;
    };
    bool hasMax = false, hasStart = false, hasDelay = false,
         hasAmount = false, hasInterval = false;
    if (!readInt("maxhp", out.maxHp, hasMax, 1)) return false;
    if (!readInt("starting_hp", out.startingHp, hasStart, 1)) return false;
    if (!readInt("heal_delay_ticks", out.healDelayTicks, hasDelay, 0))
        return false;
    if (!readInt("heal_amount", out.healAmount, hasAmount, 0)) return false;
    if (!readInt("heal_interval_ticks", out.healIntervalTicks, hasInterval, 0))
        return false;
    out.hasMaxHp = hasMax;
    out.hasStartingHp = hasStart;
    if (out.healAmount > 0 && out.healIntervalTicks <= 0) {
        error = "invalid_heal_interval_ticks";
        return false;
    }
    if (out.hasMaxHp && out.hasStartingHp) {
        if (out.startingHp > out.maxHp) {
            error = "starting_hp_exceeds_maxhp";
            return false;
        }
    }
    return true;
}

static int resolveRoleBaseHealth(const std::string& roleId)
{
    if (!roleId.empty()) {
        if (const MatchRoleDefinition* role =
                MatchRoleRegistry::instance().get(roleId)) {
            if (role->health > 0) return role->health;
        }
    }
    return 100;
}

int resolveAuthoredActorInheritedHealth(const std::string& roleId)
{
    return resolveRoleBaseHealth(roleId);
}

bool resolveAuthoredActorSpawnHealth(
    const AuthoredActor& actor, const std::string& roleId,
    const std::vector<MapAttachment>& attachments,
    int& outMaxHp, int& outStartingHp, std::string& error)
{
    int resolvedMax = resolveRoleBaseHealth(roleId);
    AuthoredActorHealthConfig config;
    if (const MapAttachment* object =
            findAuthoredActorObject(attachments, actor.id)) {
        if (!parseAuthoredActorHealthConfig(*object, config, error))
            return false;
        if (config.hasMaxHp) resolvedMax = config.maxHp;
    }
    int resolvedStart = resolvedMax;
    if (config.hasStartingHp) {
        resolvedStart = config.startingHp;
        if (resolvedStart > resolvedMax) {
            error = "starting_hp_exceeds_maxhp";
            return false;
        }
    }
    if (resolvedMax < 1 || resolvedStart < 1 || resolvedStart > resolvedMax) {
        error = "invalid_resolved_health";
        return false;
    }
    outMaxHp = resolvedMax;
    outStartingHp = resolvedStart;
    return true;
}

bool parseAuthoredActorInventoryEntry(const MapAttachment& object,
                                      AuthoredActorInventoryEntry& out,
                                      std::string& error)
{
    out = AuthoredActorInventoryEntry{};
    out.objectId = object.id;
    if (object.value.empty()) {
        error = "invalid_inventory_entry";
        return false;
    }
    json parsed = json::parse(object.value, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        error = "invalid_inventory_entry_json";
        return false;
    }
    out.weaponId = parsed.value("weapon_id", std::string{});
    if (out.weaponId.empty()) {
        error = "weapon_id_required";
        return false;
    }
    if (parsed.contains("count") && !parsed["count"].is_null()) {
        if (!parsed["count"].is_number_integer()) {
            error = "invalid_inventory_count";
            return false;
        }
        out.count = parsed["count"].get<int>();
    }
    if (parsed.contains("slot") && !parsed["slot"].is_null()) {
        if (!parsed["slot"].is_number_integer()) {
            error = "invalid_inventory_slot";
            return false;
        }
        out.slot = parsed["slot"].get<int>();
    }
    if (out.count < 1 || out.count > 64 || out.slot < 0 || out.slot > 9) {
        error = "invalid_inventory_entry_values";
        return false;
    }
    return true;
}

const AuthoredActor* MapConfigRegistry::findAuthoredActor(const std::string& id) const
{
    for (const AuthoredActor& actor : mCurrent.authoredActors)
        if (actor.id == id) return &actor;
    return nullptr;
}

AuthoredActor* MapConfigRegistry::findAuthoredActorMutable(const std::string& id)
{
    for (AuthoredActor& actor : mCurrent.authoredActors)
        if (actor.id == id) return &actor;
    return nullptr;
}

std::string MapConfigRegistry::createAuthoredActor(const std::string& presetId,
                                                   const glm::vec3& position,
                                                   float yaw,
                                                   const std::string& requestedId)
{
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z) || !std::isfinite(yaw))
        return {};
    std::string id = requestedId.empty() ? uniqueId("actor") : requestedId;
    for (const AuthoredActor& actor : mCurrent.authoredActors)
        if (actor.id == id) return {};
    AuthoredActor actor;
    actor.id = id;
    actor.name = id;
    actor.presetId = presetId;
    actor.position = position;
    actor.yaw = yaw;
    actor.enabled = true;
    mCurrent.authoredActors.push_back(std::move(actor));
    return id;
}

bool MapConfigRegistry::deleteAuthoredActor(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.authoredActors.begin(),
        mCurrent.authoredActors.end(),
        [&](const AuthoredActor& actor) { return actor.id == id; });
    if (it == mCurrent.authoredActors.end()) return false;
    mCurrent.authoredActors.erase(it, mCurrent.authoredActors.end());
    return true;
}

std::string MapConfigRegistry::createEntity(const std::string& type, const glm::vec3& position,
                                            const std::string& requestedId)
{
    std::string id = requestedId;
    if (id.empty()) id = uniqueId(type);
    if (findEntity(id)) return {};
    MapEntity entity;
    entity.id = id;
    entity.type = type;
    entity.position = position;
    mCurrent.entities.push_back(std::move(entity));
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-entity.created", id, "terminal authoring", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"entity_id", id}, {"entity_type", type},
                       {"position", {position.x, position.y, position.z}}, {"source", "terminal"}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapConfigRegistry::deleteEntity(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.entities.begin(), mCurrent.entities.end(),
        [&](const MapEntity& entity) { return entity.id == id; });
    if (it == mCurrent.entities.end()) return false;
    mCurrent.entities.erase(it, mCurrent.entities.end());
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-entity.deleted", id, "terminal authoring", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"entity_id", id}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

const AuthoredBlock* MapConfigRegistry::findBlock(const std::string& id) const
{
    for (const auto& block : mCurrent.blocks)
        if (block.id == id) return &block;
    return nullptr;
}

AuthoredBlock* MapConfigRegistry::findBlockMutable(const std::string& id)
{
    for (auto& block : mCurrent.blocks)
        if (block.id == id) return &block;
    return nullptr;
}

std::string MapConfigRegistry::createBlock(const glm::vec3& position, const glm::vec3& size,
                                           const std::string& requestedId,
                                           const std::string& shape)
{
    std::string id = requestedId.empty() ? uniqueId("block") : requestedId;
    if (findBlock(id)) return {};
    AuthoredBlock block;
    block.id = id;
    block.position = position;
    block.size = glm::vec3(std::max(0.05f, size.x), std::max(0.05f, size.y),
                           std::max(0.05f, size.z));
    block.shape = shape.empty() ? std::string{"box"} : shape;
    mCurrent.blocks.push_back(std::move(block));
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-block.created", id, "map editor authored block", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"block_id", id},
                       {"position", {position.x, position.y, position.z}},
                       {"size", {size.x, size.y, size.z}},
                       {"shape", block.shape},
                       {"source", "map_editor"}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapConfigRegistry::deleteBlock(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.blocks.begin(), mCurrent.blocks.end(),
        [&](const AuthoredBlock& block) { return block.id == id; });
    if (it == mCurrent.blocks.end()) return false;
    mCurrent.blocks.erase(it, mCurrent.blocks.end());
    mCurrent.constraints.erase(std::remove_if(
        mCurrent.constraints.begin(), mCurrent.constraints.end(),
        [&](const AuthoredConstraint& constraint) {
            return constraint.from == id || constraint.to == id;
        }), mCurrent.constraints.end());
    markChanged();
    return true;
}

namespace {
glm::quat blockEulerQuat(const glm::vec3& degrees)
{
    const glm::vec3 rad = glm::radians(degrees);
    const glm::quat qx = glm::angleAxis(rad.x, glm::vec3(1, 0, 0));
    const glm::quat qy = glm::angleAxis(rad.y, glm::vec3(0, 1, 0));
    const glm::quat qz = glm::angleAxis(rad.z, glm::vec3(0, 0, 1));
    return qz * qy * qx;
}

glm::quat attachmentEulerQuat(const glm::vec3& degrees)
{
    const glm::vec3 rad = glm::radians(degrees);
    const glm::quat qx = glm::angleAxis(rad.x, glm::vec3(1, 0, 0));
    const glm::quat qy = glm::angleAxis(rad.y, glm::vec3(0, 1, 0));
    const glm::quat qz = glm::angleAxis(rad.z, glm::vec3(0, 0, 1));
    return qx * qy * qz;
}
} // namespace

const AuthoredConstraint* MapConfigRegistry::findConstraint(
    const std::string& id) const
{
    for (const auto& constraint : mCurrent.constraints)
        if (constraint.id == id) return &constraint;
    return nullptr;
}

AuthoredConstraint* MapConfigRegistry::findConstraintMutable(
    const std::string& id)
{
    for (auto& constraint : mCurrent.constraints)
        if (constraint.id == id) return &constraint;
    return nullptr;
}

const AuthoredConstraint* MapConfigRegistry::findRope(
    const std::string& id) const
{
    const AuthoredConstraint* constraint = findConstraint(id);
    return constraint && constraint->kind == "rope" ? constraint : nullptr;
}

AuthoredConstraint* MapConfigRegistry::findRopeMutable(
    const std::string& id)
{
    AuthoredConstraint* constraint = findConstraintMutable(id);
    return constraint && constraint->kind == "rope" ? constraint : nullptr;
}

std::string MapConfigRegistry::uniqueConstraintId(
    const std::string& kind) const
{
    const std::string prefix = kind.empty() ? "constraint" : kind;
    for (int suffix = 1; suffix < 100000; ++suffix) {
        const std::string candidate = prefix + std::to_string(suffix);
        if (findConstraint(candidate) || findBlock(candidate)) continue;
        bool usedByAttachment = false;
        for (const MapAttachment& attachment : mCurrent.attachments)
            if (attachment.id == candidate) { usedByAttachment = true; break; }
        if (!usedByAttachment) return candidate;
    }
    return prefix + "1";
}

bool MapConfigRegistry::resolveAuthoredEndpoint(
    const std::string& endpointId, AuthoredEndpointFrame& out) const
{
    out = AuthoredEndpointFrame{};
    if (endpointId.empty()) return false;
    const AuthoredBlock* block = findBlock(endpointId);
    if (block) {
        out.blockId = block->id;
        out.blockPosition = block->position;
        out.blockRotation = blockEulerQuat(block->rotationEuler);
        out.localPosition = glm::vec3(0.0f);
        out.localRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        out.worldPosition = block->position;
        out.worldRotation = out.blockRotation;
        out.valid = true;
        return true;
    }
    const MapAttachment* start = nullptr;
    for (const MapAttachment& attachment : mCurrent.attachments) {
        if (attachment.id == endpointId) { start = &attachment; break; }
    }
    if (!start) return false;
    std::vector<const MapAttachment*> chain;
    const MapAttachment* current = start;
    int guard = 0;
    while (current && guard++ < 64) {
        chain.push_back(current);
        if (current->parentKind == "block") {
            block = findBlock(current->parentId);
            break;
        }
        if (current->parentKind != "attachment") return false;
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : mCurrent.attachments)
            if (candidate.id == current->parentId) { parent = &candidate; break; }
        current = parent;
        if (!current) return false;
    }
    if (!block) return false;
    glm::vec3 localPos(0.0f);
    glm::quat localRot(1.0f, 0.0f, 0.0f, 0.0f);
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        localPos += localRot * (*it)->localPosition;
        localRot = glm::normalize(localRot * attachmentEulerQuat((*it)->localRotation));
    }
    out.blockId = block->id;
    out.blockPosition = block->position;
    out.blockRotation = blockEulerQuat(block->rotationEuler);
    out.localPosition = localPos;
    out.localRotation = localRot;
    out.worldPosition = block->position + out.blockRotation * localPos;
    out.worldRotation = glm::normalize(out.blockRotation * localRot);
    out.valid = true;
    return true;
}

bool MapConfigRegistry::constraintEndpointCycle(
    const std::string& from, const std::string& to,
    const std::string& excludeId) const
{
    if (from.empty() || to.empty()) return false;
    // Endpoints are stable object ids, not constraint ids. A hierarchy cycle is
    // checked by MapEditor parenting; this checks a constraint-graph loop for
    // the initial two-body constraint set.
    std::unordered_map<std::string, std::vector<std::string>> adjacency;
    for (const AuthoredConstraint& constraint : mCurrent.constraints) {
        if (!constraint.enabled || constraint.id == excludeId) continue;
        adjacency[constraint.from].push_back(constraint.to);
        adjacency[constraint.to].push_back(constraint.from);
    }
    std::vector<std::string> stack{from};
    std::unordered_set<std::string> visited;
    while (!stack.empty()) {
        std::string node = stack.back();
        stack.pop_back();
        if (node == to) return true;
        if (!visited.insert(node).second) continue;
        for (const std::string& next : adjacency[node]) stack.push_back(next);
    }
    return false;
}

std::string MapConfigRegistry::createConstraint(
    const AuthoredConstraint& requested)
{
    if (requested.id.empty() || findConstraint(requested.id) ||
        requested.from.empty() || requested.to.empty() ||
        requested.from == requested.to || !std::isfinite(requested.length) ||
        !std::isfinite(requested.restLength) ||
        !std::isfinite(requested.stiffness) ||
        !std::isfinite(requested.damping) ||
        !std::isfinite(requested.maxForce) ||
        !std::isfinite(requested.motorSpeed) ||
        !std::isfinite(requested.motorMaxForce) ||
        !std::isfinite(requested.axis.x) ||
        !std::isfinite(requested.axis.y) ||
        !std::isfinite(requested.axis.z)) {
        return {};
    }
    mCurrent.constraints.push_back(requested);
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-constraint.created", requested.id, "authored constraint created", 0,
        nlohmann::json{{"map", mCurrent.mapId},
                       {"constraint_id", requested.id},
                       {"constraint_type", requested.kind},
                       {"from", requested.from}, {"to", requested.to},
                       {"revision", mRevision}},
        __FILE__, __LINE__, __FUNCTION__);
    return requested.id;
}

bool MapConfigRegistry::deleteConstraint(const std::string& id)
{
    const auto it = std::remove_if(
        mCurrent.constraints.begin(), mCurrent.constraints.end(),
        [&](const AuthoredConstraint& constraint) { return constraint.id == id; });
    if (it == mCurrent.constraints.end()) return false;
    mCurrent.constraints.erase(it, mCurrent.constraints.end());
    markChanged();
    return true;
}

bool MapConfigRegistry::deleteChunk(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.chunks.begin(), mCurrent.chunks.end(),
        [&](const AuthoredChunk& chunk) { return chunk.id == id; });
    if (it == mCurrent.chunks.end()) return false;
    mCurrent.chunks.erase(it, mCurrent.chunks.end());
    markChanged();
    return true;
}

const MapVehicleSpawn* MapConfigRegistry::findVehicle(const std::string& id) const
{
    for (const auto& vehicle : mCurrent.vehicles)
        if (vehicle.id == id) return &vehicle;
    return nullptr;
}

MapVehicleSpawn* MapConfigRegistry::findVehicleMutable(const std::string& id)
{
    for (auto& vehicle : mCurrent.vehicles)
        if (vehicle.id == id) return &vehicle;
    return nullptr;
}

std::string MapConfigRegistry::createVehicle(const std::string& templateId,
                                             const glm::vec3& position,
                                             float yaw,
                                             const std::string& requestedId)
{
    std::string id = requestedId.empty() ? uniqueId("vehicle") : requestedId;
    if (findVehicle(id)) return {};
    MapVehicleSpawn vehicle;
    vehicle.id = id;
    vehicle.templateId = templateId.empty() ? "car_sedan" : templateId;
    vehicle.position = position;
    vehicle.yaw = yaw;
    mCurrent.vehicles.push_back(std::move(vehicle));
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-vehicle.created", id, "map editor authored vehicle placement", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"vehicle_id", id},
                       {"template", templateId},
                       {"position", {position.x, position.y, position.z}},
                       {"yaw", yaw},
                       {"source", "map_editor"}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapConfigRegistry::deleteVehicle(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.vehicles.begin(), mCurrent.vehicles.end(),
        [&](const MapVehicleSpawn& vehicle) { return vehicle.id == id; });
    if (it == mCurrent.vehicles.end()) return false;
    mCurrent.vehicles.erase(it, mCurrent.vehicles.end());
    markChanged();
    return true;
}

const MapGLBObjectOverride* MapConfigRegistry::findGLBObjectOverride(
    const std::string& id) const
{
    for (const auto& object : mCurrent.glbObjects)
        if (object.id == id) return &object;
    return nullptr;
}

MapGLBObjectOverride* MapConfigRegistry::findGLBObjectOverrideMutable(
    const std::string& id)
{
    for (auto& object : mCurrent.glbObjects)
        if (object.id == id) return &object;
    return nullptr;
}

const MapSpawnManifestEntry* MapConfigRegistry::findSpawnManifestEntry(
    const std::string& sourceNodeId, const std::string& id) const
{
    for (const auto& entry : mCurrent.spawnManifest) {
        if (!sourceNodeId.empty() && entry.sourceNodeId == sourceNodeId)
            return &entry;
        if (!id.empty() && entry.id == id)
            return &entry;
    }
    return nullptr;
}

MapSpawnManifestEntry* MapConfigRegistry::findSpawnManifestEntryMutable(
    const std::string& sourceNodeId, const std::string& id)
{
    for (auto& entry : mCurrent.spawnManifest) {
        if (!sourceNodeId.empty() && entry.sourceNodeId == sourceNodeId)
            return &entry;
        if (!id.empty() && entry.id == id)
            return &entry;
    }
    return nullptr;
}

void MapConfigRegistry::setGLBObjectOverride(const std::string& id,
                                             const std::string& name,
                                             const glm::vec3& position)
{
    if (id.empty()) return;
    if (MapGLBObjectOverride* object = findGLBObjectOverrideMutable(id)) {
        object->name = name;
        object->position = position;
    } else {
        mCurrent.glbObjects.push_back({id, name, position});
    }
    markChanged();
}

void MapConfigRegistry::removeGLBObjectOverride(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.glbObjects.begin(), mCurrent.glbObjects.end(),
        [&](const MapGLBObjectOverride& object) { return object.id == id; });
    if (it == mCurrent.glbObjects.end()) return;
    mCurrent.glbObjects.erase(it, mCurrent.glbObjects.end());
    markChanged();
}

const PayloadRoutePoint* MapConfigRegistry::findPayloadRoutePoint(const std::string& id) const
{
    for (const auto& point : mCurrent.payload.route)
        if (point.id == id) return &point;
    return nullptr;
}

PayloadRoutePoint* MapConfigRegistry::findPayloadRoutePointMutable(const std::string& id)
{
    for (auto& point : mCurrent.payload.route)
        if (point.id == id) return &point;
    return nullptr;
}

std::string MapConfigRegistry::createPayloadRoutePoint(const glm::vec3& position,
                                                       const std::string& requestedId)
{
    std::string id = requestedId.empty() ? uniqueId("route") : requestedId;
    if (findPayloadRoutePoint(id)) return {};
    PayloadRoutePoint point;
    point.id = id;
    point.position = position;
    point.order = (int)mCurrent.payload.route.size();
    mCurrent.payload.present = true;
    mCurrent.payload.route.push_back(std::move(point));
    renumberPayloadRoute();
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-payload-route-point.created", id, "map editor authored route point", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"route_id", id},
                       {"position", {position.x, position.y, position.z}},
                       {"source", "map_editor"}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapConfigRegistry::deletePayloadRoutePoint(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.payload.route.begin(), mCurrent.payload.route.end(),
        [&](const PayloadRoutePoint& point) { return point.id == id; });
    if (it == mCurrent.payload.route.end()) return false;
    mCurrent.payload.route.erase(it, mCurrent.payload.route.end());
    renumberPayloadRoute();
    markChanged();
    return true;
}

void MapConfigRegistry::renumberPayloadRoute()
{
    std::sort(mCurrent.payload.route.begin(), mCurrent.payload.route.end(),
        [](const PayloadRoutePoint& a, const PayloadRoutePoint& b) {
            if (a.order != b.order) return a.order < b.order;
            return a.id < b.id;
        });
    for (size_t i = 0; i < mCurrent.payload.route.size(); ++i)
        mCurrent.payload.route[i].order = (int)i;
}

void MapConfigRegistry::markChanged()
{
    ++mRevision;
}

MapObjectiveConfig MapConfigRegistry::snapshotAuthored() const
{
    MapObjectiveConfig snapshot = mCurrent;
    for (auto& entity : snapshot.entities) {
        entity.runtimeSpawned = 0;
        entity.runtimeCleared = false;
        entity.runtimeActivated = false;
        entity.runtimePlayerActivated = false;
        entity.lastActivationTick = 0;
    }
    return snapshot;
}

void MapConfigRegistry::restoreAuthored(const MapObjectiveConfig& snapshot)
{
    const std::string mapId = mCurrent.mapId;
    const bool loaded = mCurrent.loaded;
    mCurrent = snapshot;
    mCurrent.mapId = mapId;
    mCurrent.loaded = loaded;
    resetRuntimeState();
    markChanged();
}

const BombSite* MapConfigRegistry::findSite(const std::string& id) const
{
    for (const auto& site : mCurrent.bombSites)
        if (site.id == id) return &site;
    return nullptr;
}

int MapConfigRegistry::siteIndexAt(const glm::vec3& position) const
{
    // A bomb site is a horizontal circular zone. Authored Z is presentation
    // and navigation anchoring; floor height can differ from the authored
    // point, so containment must not turn the circle into a small sphere.
    for (size_t i = 0; i < mCurrent.bombSites.size(); ++i) {
        const BombSite& site = mCurrent.bombSites[i];
        if (!site.hasPosition) continue;
        const float dx = position.x - site.position.x;
        const float dy = position.y - site.position.y;
        if (dx * dx + dy * dy <= site.radius * site.radius) return (int)i;
    }
    return -1;
}

std::string MapConfigRegistry::createBombSite(const glm::vec3& position, float radius,
                                              const std::string& requestedId)
{
    std::string id = requestedId;
    if (id.empty()) {
        for (char letter = 'A'; letter <= 'Z'; ++letter) {
            const std::string candidate(1, letter);
            if (!findSite(candidate)) { id = candidate; break; }
        }
    }
    if (id.empty() || findSite(id)) return {};
    BombSite site;
    site.id = id;
    site.position = position;
    site.radius = std::max(0.1f, radius);
    site.visibleDebug = true;
    site.hasPosition = true;
    mCurrent.bombSites.push_back(std::move(site));
    markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-bombsite.created", id, "map editor authoring", 0,
        nlohmann::json{{"map", mCurrent.mapId}, {"site_id", id},
                       {"position", {position.x, position.y, position.z}},
                       {"radius", radius}, {"source", "map_editor"}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapConfigRegistry::deleteBombSite(const std::string& id)
{
    const auto it = std::remove_if(mCurrent.bombSites.begin(), mCurrent.bombSites.end(),
        [&](const BombSite& site) { return site.id == id; });
    if (it == mCurrent.bombSites.end()) return false;
    mCurrent.bombSites.erase(it, mCurrent.bombSites.end());
    markChanged();
    return true;
}

bool MapConfigRegistry::setSitePosition(const std::string& id, const glm::vec3& position)
{
    for (auto& site : mCurrent.bombSites) {
        if (site.id != id) continue;
        site.position = position;
        site.hasPosition = true;
        markChanged();
        return true;
    }
    return false;
}

bool MapConfigRegistry::setSiteVisibility(const std::string& id, bool visible)
{
    for (auto& site : mCurrent.bombSites) {
        if (site.id != id) continue;
        site.visibleDebug = visible;
        markChanged();
        return true;
    }
    return false;
}

bool MapConfigRegistry::setSiteRadius(const std::string& id, float radius)
{
    for (auto& site : mCurrent.bombSites) {
        if (site.id != id) continue;
        site.radius = std::max(0.1f, radius);
        markChanged();
        return true;
    }
    return false;
}

bool MapConfigRegistry::writeBackup()
{
    if (mPath.empty() || mCurrent.mapId.empty()) return false;
    std::error_code ec;
    if (!std::filesystem::exists(mPath, ec) || ec) return false;

    const std::filesystem::path source(mPath);
    const std::filesystem::path dir = source.parent_path() / "backups" / mCurrent.mapId;
    std::filesystem::create_directories(dir, ec);
    if (ec) return false;

    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char stamp[32] = {};
    std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &utc);

    std::filesystem::path target = dir / (mCurrent.mapId + "_" + stamp + "_save.json");
    for (int suffix = 2; std::filesystem::exists(target, ec) && suffix < 100; ++suffix)
        target = dir / (mCurrent.mapId + "_" + stamp + "_save_" + std::to_string(suffix) + ".json");

    std::filesystem::copy_file(source, target,
        std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        Debug::warn(Debug::Category::Duel,
            "[MAP CONFIG] backup failed %s: %s\n", target.string().c_str(), ec.message().c_str());
        return false;
    }
    pruneBackups();
    Debug::warn(Debug::Category::Duel,
        "[MAP CONFIG] backup %s\n", target.string().c_str());
    return true;
}

void MapConfigRegistry::pruneBackups()
{
    constexpr size_t kMaxBackups = 50;
    const std::filesystem::path dir =
        std::filesystem::path(mPath).parent_path() / "backups" / mCurrent.mapId;
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) return;
        if (entry.is_regular_file(ec) && entry.path().extension() == ".json")
            files.push_back(entry.path());
    }
    if (files.size() <= kMaxBackups) return;
    std::sort(files.begin(), files.end());
    for (size_t i = 0; i + kMaxBackups < files.size(); ++i) {
        std::error_code removeError;
        std::filesystem::remove(files[i], removeError);
    }
}

bool MapConfigRegistry::save(bool withBackup)
{
    if (mRemoteSnapshot) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-entity.save-rejected", mCurrent.mapId,
            "remote-authoritative map config cannot overwrite the local file", 0,
            nlohmann::json{{"map", mCurrent.mapId}, {"config_path", mPath},
                           {"reason", "remote_snapshot"}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    if (mPath.empty()) return false;
    // Start from the existing authored file so top-level keys this owner does
    // not understand survive a save. Only authored map sections are rewritten.
    json base = json::object();
    std::string existingContents;
    {
        std::ifstream existing(mPath, std::ios::binary);
        if (existing.is_open()) {
            std::ostringstream buffer;
            buffer << existing.rdbuf();
            existingContents = buffer.str();
            try {
                std::istringstream input(existingContents);
                json parsed = parseJsonConfig(input);
                if (parsed.is_object()) base = std::move(parsed);
            } catch (const std::exception&) {
                // A malformed on-disk file is replaced by the in-memory state.
            }
        }
    }
    const uint64_t beforeContentHash = diagnosticContentHash(base.dump());
    json root = buildAuthoredDocument(mCurrent, base);
    const uint64_t afterContentHash = diagnosticContentHash(root.dump());
    const std::string contents = root.dump(2) + "\n";
    if (!existingContents.empty() && existingContents == contents) {
        mSavedRevision = mRevision;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-entity.saved", mCurrent.mapId, "map config already matched current revision", 0,
            nlohmann::json{{"map", mCurrent.mapId},
                           {"entity_count", mCurrent.entities.size()},
                           {"block_count", mCurrent.blocks.size()},
                           {"route_count", mCurrent.payload.route.size()},
                           {"revision", mRevision},
                           {"content_hash_before_fnv1a64", beforeContentHash},
                           {"content_hash_after_fnv1a64", afterContentHash},
                           {"config_path", mPath}, {"result", "unchanged"}},
            __FILE__, __LINE__, __FUNCTION__);
        return true;
    }

    std::error_code ec;
    const std::filesystem::path p(mPath);
    if (!p.parent_path().empty())
        std::filesystem::create_directories(p.parent_path(), ec);

    const std::string tempPath = mPath + ".tmp";
    {
        std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            Debug::error(Debug::Category::Duel, "[MAP CONFIG] cannot write %s\n", tempPath.c_str());
            return false;
        }
        out << contents;
        if (!out.good()) {
            Debug::error(Debug::Category::Duel, "[MAP CONFIG] write failed %s\n", tempPath.c_str());
            return false;
        }
    }
    {
        std::ifstream verify(tempPath);
        try {
            parseJsonConfig(verify);
        } catch (const std::exception& e) {
            Debug::error(Debug::Category::Duel,
                "[MAP CONFIG] generated JSON invalid: %s\n", e.what());
            std::error_code cleanup;
            std::filesystem::remove(tempPath, cleanup);
            return false;
        }
    }

    if (withBackup && std::filesystem::exists(mPath, ec))
        writeBackup();
    std::filesystem::remove(mPath, ec);
    std::filesystem::rename(tempPath, mPath, ec);
    if (ec) {
        Debug::error(Debug::Category::Duel,
            "[MAP CONFIG] cannot replace %s: %s\n", mPath.c_str(), ec.message().c_str());
        return false;
    }

    mLastWrite = getLastWrite(mPath);
    mSavedRevision = mRevision;
    Debug::warn(Debug::Category::Duel,
        "[MAP CONFIG] saved %s entities=%zu blocks=%zu route=%zu\n",
        mPath.c_str(), mCurrent.entities.size(), mCurrent.blocks.size(),
        mCurrent.payload.route.size());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-entity.saved", mCurrent.mapId, "map editor save", 0,
        nlohmann::json{{"map", mCurrent.mapId},
                       {"entity_count", mCurrent.entities.size()},
                       {"block_count", mCurrent.blocks.size()},
                       {"route_count", mCurrent.payload.route.size()},
                       {"revision", mRevision},
                       {"content_hash_before_fnv1a64", beforeContentHash},
                       {"content_hash_after_fnv1a64", afterContentHash},
                       {"config_path", mPath}, {"result", "success"}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool validatePayloadAuthoring(const PayloadConfig& payload,
                              std::vector<PayloadAuthoringIssue>& issues)
{
    issues.clear();
    auto add = [&](const char* severity, const char* code, const std::string& message) {
        issues.push_back({severity, code, message});
    };

    if (!payload.present) {
        add("error", "payload-missing", "map has no payload section");
        return false;
    }
    if (!payload.hasCartOrigin) {
        add("error", "cart-origin-missing", "payload.cart_origin.position is required");
    }

    std::vector<const PayloadRoutePoint*> enabled;
    std::unordered_set<std::string> ids;
    for (const PayloadRoutePoint& point : payload.route) {
        if (point.id.empty()) {
            add("error", "route-id-empty", "route point has no id");
        } else if (!ids.insert(point.id).second) {
            add("error", "route-id-duplicate",
                "duplicate route point id '" + point.id + "'");
        }
        if (!point.enabled) continue;
        enabled.push_back(&point);
        if (point.radius < 0.1f) {
            add("warning", "route-radius-tiny",
                "route point '" + point.id + "' radius is below 0.1 m");
        }
    }

    if (enabled.size() < 2) {
        add("error", "route-too-short",
            "payload route needs at least two enabled points");
        return false;
    }

    if (payload.hasCartOrigin) {
        const float startDistance = glm::length(enabled.front()->position - payload.cartOrigin);
        if (startDistance > 0.75f) {
            add("warning", "route-start-mismatch",
                "first enabled route point is " + std::to_string(startDistance) +
                " m from payload.cart_origin; move the cart origin with the route start");
        }
    }

    float totalDistance = 0.0f;
    bool hasFinal = false;
    int finalCount = 0;
    int checkpointCount = 0;
    for (size_t i = 0; i < enabled.size(); ++i) {
        const PayloadRoutePoint& point = *enabled[i];
        if (i > 0) {
            const float segment =
                glm::length(point.position - enabled[i - 1]->position);
            totalDistance += segment;
            if (segment > 250.0f) {
                add("warning", "route-long-segment",
                    "route segment into '" + point.id + "' is " +
                    std::to_string(segment) + " m; check for a misplaced point");
            }
            const float rise = std::abs(point.position.z - enabled[i - 1]->position.z);
            if (rise > 150.0f) {
                add("warning", "route-steep-segment",
                    "route segment into '" + point.id + "' rises/falls " +
                    std::to_string(rise) + " m; check for a misplaced point");
            }
        }
        if (point.final) hasFinal = true;
        if (point.checkpoint) ++checkpointCount;
        if (point.checkpoint && !point.final && point.timeBonusSeconds <= 0.0f &&
            i != 0 && i + 1 != enabled.size()) {
            add("warning", "checkpoint-zero-bonus",
                "checkpoint '" + point.id + "' awards no time bonus");
        }
        if (point.waitTicks > 0) {
            // Informational only; wait ticks are a valid authored pause.
            add("info", "route-wait",
                "route point '" + point.id + "' pauses the cart for " +
                std::to_string(point.waitTicks) + " ticks");
        }
    }

    if (totalDistance <= 0.1f) {
        add("error", "route-distance-zero", "payload route has no usable length");
    }
    if (!hasFinal) {
        add("warning", "route-final-implicit",
            "no route point is marked final; the runtime treats the last enabled point as final");
    }
    if (checkpointCount < 2) {
        add("warning", "route-no-checkpoints",
            "fewer than two checkpoints are authored");
    }

    for (const PayloadAuthoringIssue& issue : issues) {
        if (issue.severity == "error") return false;
    }
    return true;
}

bool validateArenaAuthoring(const MapObjectiveConfig& config,
                            std::vector<PayloadAuthoringIssue>& issues)
{
    auto add = [&](const char* severity, const char* code, std::string message) {
        issues.push_back({severity, code, std::move(message)});
    };

    if (!config.arena.present) {
        add("error", "arena-missing", "map has no arena block; scoring is disabled");
        return false;
    }
    if (!config.arena.ball.present) {
        add("error", "arena-ball-missing", "arena.ball spawn is missing");
    }
    if (config.arena.goals.empty()) {
        add("error", "arena-goal-missing",
            "arena.goals is empty; no default scoring zone is created");
    }
    int enabledGoals = 0;
    std::unordered_set<std::string> goalIds;
    for (const ArenaGoalConfig& goal : config.arena.goals) {
        if (!goalIds.insert(goal.id).second)
            add("error", "arena-goal-duplicate", "duplicate goal id '" + goal.id + "'");
        if (!goal.enabled) continue;
        ++enabledGoals;
        if (goal.team.empty())
            add("warning", "arena-goal-team", "goal '" + goal.id + "' has no team");
        if (goal.halfExtents.x <= 0.0f || goal.halfExtents.y <= 0.0f ||
            goal.halfExtents.z <= 0.0f) {
            add("error", "arena-goal-extents",
                "goal '" + goal.id + "' has a non-positive half extent");
        }
        if (glm::dot(goal.facing, goal.facing) <= 1e-6f)
            add("warning", "arena-goal-facing", "goal '" + goal.id + "' has no facing direction");
    }
    if (enabledGoals == 0)
        add("error", "arena-goal-disabled", "all arena goals are disabled");
    for (const ArenaKickoffConfig& kickoff : config.arena.kickoffs) {
        if (kickoff.id.empty())
            add("warning", "arena-kickoff-id", "a kickoff has no id");
        if (kickoff.team.empty())
            add("warning", "arena-kickoff-team", "kickoff '" + kickoff.id + "' has no team");
    }
    std::unordered_set<std::string> padIds;
    for (const BoostPadConfig& pad : config.boostPads) {
        if (!padIds.insert(pad.id).second)
            add("error", "boost-pad-duplicate", "duplicate boost pad id '" + pad.id + "'");
        if (pad.radius <= 0.0f)
            add("error", "boost-pad-radius", "boost pad '" + pad.id + "' has no radius");
        if (pad.rechargeTicks <= 0)
            add("error", "boost-pad-recharge", "boost pad '" + pad.id + "' has no recharge ticks");
    }
    for (const PayloadAuthoringIssue& issue : issues) {
        if (issue.severity == "error") return false;
    }
    return true;
}

bool payloadAuthoringSelfTest(std::string& report)
{
    bool ok = true;
    auto fail = [&](const std::string& why) {
        ok = false;
        report += "FAIL: " + why + "\n";
    };

    auto& modes = GamemodeRegistry::instance();
    if (!modes.has("payload"))
        modes.loadDirectory("config/gamemodes");
    const Gamemode& mode = modes.get("payload");
    if (mode.id != "payload")
        fail("payload gamemode did not load");
    else {
        if (mode.spawnStrategy == "shared")
            fail("payload spawn_strategy must not be shared");
        if (mode.teams.size() < 2) {
            fail("payload must declare two playing teams");
        } else {
            if (mode.teams[0].spawnGroup != "attacker_spawn")
                fail("payload team 0 spawn_group != attacker_spawn");
            if (mode.teams[1].spawnGroup != "defender_spawn")
                fail("payload team 1 spawn_group != defender_spawn");
            if (mode.teams[0].spawnTagContains.empty() ||
                mode.teams[1].spawnTagContains.empty())
                fail("payload teams must declare spawn_tag_contains");
        }
    }

    for (const char* mapId : {"payload1", "payload2"}) {
        MapConfigRegistry& registry = MapConfigRegistry::instance();
        if (!registry.load(mapId)) {
            report += std::string("FAIL: ") + mapId + " map config did not load\n";
            ok = false;
            continue;
        }
        std::vector<PayloadAuthoringIssue> issues;
        const bool valid = validatePayloadAuthoring(registry.current().payload, issues);
        report += std::string(mapId) + ": " + (valid ? "valid" : "invalid") +
                  " route=" + std::to_string(registry.current().payload.route.size()) +
                  " issues=" + std::to_string(issues.size()) + "\n";
        for (const PayloadAuthoringIssue& issue : issues) {
            report += "  " + issue.severity + " " + issue.code + ": " + issue.message + "\n";
        }
        ok = ok && valid;

        auto hasSpawnTag = [&](const std::string& tag) {
            for (const MapEntity& entity : registry.current().entities) {
                if (entity.type == "spawnpoint" && entity.enabled && entity.tag == tag)
                    return true;
            }
            return false;
        };
        if (!hasSpawnTag("attacker_spawn"))
            fail(std::string(mapId) + " has no enabled attacker_spawn entity");
        if (!hasSpawnTag("defender_spawn"))
            fail(std::string(mapId) + " has no enabled defender_spawn entity");
    }
    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

bool mapConfigSelfTest(std::string& report)
{
    bool ok = true;
    auto fail = [&](const std::string& why) { ok = false; report += "FAIL: " + why + "\n"; };

    // Load the real Counter-Strike map config if present.
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    const bool loaded = reg.load("dust2cyberiav4");
    report += "loaded=" + std::string(loaded ? "yes" : "no") +
              " sites=" + std::to_string(reg.current().bombSites.size()) + "\n";

    if (loaded) {
        const auto& cfg = reg.current();
        if (cfg.plantSeconds <= 0.0f) fail("plant_seconds should be > 0");
        if (cfg.defuseSeconds <= 0.0f) fail("defuse_seconds should be > 0");
        if (cfg.explosionSeconds <= 0.0f) fail("explosion_seconds should be > 0");
        // sites may legitimately be empty until authored against the map.
    }

    // siteIndexAt should honor radius and hasPosition.
    MapConfigRegistry::instance();
    const auto& sites = reg.current().bombSites;
    int checked = 0;
    for (const auto& site : sites) {
        if (!site.hasPosition) continue;
        if (reg.siteIndexAt(site.position) < 0) fail("site position should be inside itself");
        // A circular site is horizontal: a different floor Z on the same XY
        // position is still inside the usable area.
        const glm::vec3 sameXyDifferentZ =
            site.position + glm::vec3(0, 0, 15.0f);
        if (reg.siteIndexAt(sameXyDifferentZ) < 0)
            fail("site should remain usable at a different floor height");
        const glm::vec3 outsidePoint =
            site.position + glm::vec3(site.radius + 5.0f, 0, 0);
        if (reg.siteIndexAt(outsidePoint) >= 0) {
            bool insideAnother = false;
            for (const auto& other : sites) {
                if (!other.hasPosition) continue;
                const float dx = outsidePoint.x - other.position.x;
                const float dy = outsidePoint.y - other.position.y;
                if (dx * dx + dy * dy <= other.radius * other.radius) {
                    insideAnother = true; break;
                }
            }
            if (!insideAnother) fail("point outside all sites should not resolve");
        }
        ++checked;
    }
    report += "sites_checked=" + std::to_string(checked) + "\n";

    // Arena authoring is fail-closed: missing arena/ball/goal data is an error,
    // and a valid authored block must pass without inventing a scoring zone.
    {
        MapObjectiveConfig missing;
        std::vector<PayloadAuthoringIssue> issues;
        if (validateArenaAuthoring(missing, issues))
            fail("missing arena data must fail validation");
    }
    {
        MapObjectiveConfig valid;
        valid.arena.present = true;
        valid.arena.ball.present = true;
        ArenaGoalConfig goal;
        goal.id = "blue_goal";
        goal.team = "blue";
        goal.halfExtents = glm::vec3(1, 2, 3);
        valid.arena.goals.push_back(goal);
        BoostPadConfig pad;
        pad.id = "pad_1";
        pad.radius = 1.0f;
        pad.rechargeTicks = 240;
        valid.boostPads.push_back(pad);
        std::vector<PayloadAuthoringIssue> issues;
        if (!validateArenaAuthoring(valid, issues))
            fail("valid arena data must pass validation");
    }

    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

bool mapEntityConfigSelfTest(std::string& report)
{
    bool ok = true;
    auto fail = [&](const std::string& why) { ok = false; report += "FAIL: " + why + "\n"; };

    // Trigger geometry: sphere radius and box size.
    MapEntity sphere;
    sphere.type = "checkpoint";
    sphere.position = glm::vec3(10.0f, 0.0f, 0.0f);
    sphere.radius = 2.0f;
    if (!mapEntityContainsPoint(sphere, glm::vec3(10.0f, 0.0f, 0.0f)))
        fail("sphere center should be inside");
    if (!mapEntityContainsPoint(sphere, glm::vec3(11.5f, 0.0f, 0.0f)))
        fail("point within sphere radius should be inside");
    if (mapEntityContainsPoint(sphere, glm::vec3(13.0f, 0.0f, 0.0f)))
        fail("point outside sphere radius should be outside");

    MapEntity box;
    box.type = "damage_volume";
    box.position = glm::vec3(0.0f);
    box.radius = 0.1f;
    box.size = glm::vec3(4.0f, 2.0f, 2.0f);
    if (!mapEntityContainsPoint(box, glm::vec3(1.9f, 0.9f, 0.9f)))
        fail("point inside box should be inside");
    if (mapEntityContainsPoint(box, glm::vec3(2.5f, 0.0f, 0.0f)))
        fail("point outside box should be outside");

    // Save round-trip must preserve unknown top-level keys.
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    const std::string mapId = "zz_entity_selftest";
    const std::string path = MapConfigRegistry::pathForMap(mapId);
    {
        std::ofstream out(path);
        out << R"({"custom_section":{"note":"keep me"},"entities":[{"id":"cp1","type":"checkpoint","position":[1,2,3],"radius":5}]})";
    }
    if (!reg.load(mapId))
        fail("selftest map failed to load");
    if (!reg.save())
        fail("selftest map failed to save");
    {
        std::ifstream in(path);
        if (!in.is_open()) {
            fail("saved selftest map missing");
        } else {
            try {
                const json root = parseJsonConfig(in);
                if (!root.contains("custom_section"))
                    fail("save dropped unknown top-level key");
                if (!root.contains("entities") || root["entities"].size() != 1)
                    fail("entities not preserved across save");
            } catch (const std::exception& e) {
                fail(std::string("saved json unparsable: ") + e.what());
            }
        }
    }

    // Live reload: an external JSON edit must be picked up by pollReload().
    {
        std::ofstream out(path);
        out << R"({"custom_section":{"note":"keep me"},"entities":[{"id":"cp1","type":"checkpoint","position":[9,9,9],"radius":5}]})";
    }
    {
        // Force a distinct modification time so the mtime poll cannot miss it.
        auto t = std::filesystem::last_write_time(path);
        std::filesystem::last_write_time(path, t + std::chrono::seconds(5));
    }
    if (!reg.pollReload()) {
        fail("pollReload did not detect an external JSON edit");
    } else {
        const MapEntity* cp = reg.findEntity("cp1");
        if (!cp) {
            fail("reloaded entity cp1 missing");
        } else if (std::abs(cp->position.x - 9.0f) > 0.01f ||
                   std::abs(cp->position.y - 9.0f) > 0.01f ||
                   std::abs(cp->position.z - 9.0f) > 0.01f) {
            fail("reloaded checkpoint position not updated from JSON");
        }
    }

    // Blocks and payload routes must round-trip through save/load.
    {
        std::ofstream out(path);
        out << R"({
  "glb_objects":[{"id":"node:2","name":"TestNode","position":[4,5,6]}],
  "blocks":[{"id":"b1","shape":"box","position":[1,2,3],"size":[4,5,6],
             "rotationEuler":[0,0,15],"material":"","enabled":true,"tags":["a"]}],
  "vehicles":[{"id":"v1","template":"car_sedan","position":[10,11,12],
               "yaw":30,"enabled":true}],
  "payload":{"cart_origin":{"position":[7,8,9],"yaw":45},
             "cart_size":[2,1.5,1],
             "route":[{"id":"r1","position":[1,1,1],"radius":2,"order":0},
                      {"id":"r2","position":[2,2,2],"radius":3,"order":1,
                       "checkpoint":true,"final":true,"time_bonus_seconds":300}]}
})";
    }
    if (!reg.load(mapId))
        fail("block/route selftest map failed to load");
    if (reg.current().blocks.size() != 1)
        fail("block was not parsed");
    if (reg.current().vehicles.size() != 1)
        fail("vehicle placement was not parsed");
    else if (reg.current().vehicles[0].id != "v1" ||
             reg.current().vehicles[0].templateId != "car_sedan" ||
             std::abs(reg.current().vehicles[0].position.z - 12.0f) > 0.001f ||
             std::abs(reg.current().vehicles[0].yaw - 30.0f) > 0.001f)
        fail("vehicle placement fields were not parsed");
    if (reg.current().glbObjects.size() != 1)
        fail("glb object override was not parsed");
    else if (reg.current().glbObjects[0].id != "node:2" ||
             std::abs(reg.current().glbObjects[0].position.z - 6.0f) > 0.001f)
        fail("glb object override fields were not parsed");
    if (reg.current().payload.route.size() != 2)
        fail("payload route was not parsed");
    if (reg.current().payload.route[1].id != "r2")
        fail("payload route order was not applied");
    if (!reg.current().payload.route[1].final)
        fail("payload final route flag was not parsed");
    if (reg.current().payload.route[1].timeBonusSeconds != 300.0f)
        fail("payload checkpoint time bonus was not parsed");
    if (std::abs(reg.current().payload.cartSize.x - 2.0f) > 0.001f)
        fail("payload cart size was not parsed");
    if (!reg.save())
        fail("block/route selftest map failed to save");
    {
        std::ifstream in(path);
        try {
            const json root = parseJsonConfig(in);
            if (!root.contains("blocks") || root["blocks"].size() != 1)
                fail("blocks missing after save");
            if (!root.contains("payload") || root["payload"]["route"].size() != 2)
                fail("payload route missing after save");
            if (!root["payload"]["route"][1].value("final", false))
                fail("payload final flag missing after save");
            if (!root["payload"].contains("cart_size"))
                fail("payload cart size missing after save");
            if (!root.contains("glb_objects") || root["glb_objects"].size() != 1)
                fail("glb object override missing after save");
            if (!root.contains("vehicles") || root["vehicles"].size() != 1)
                fail("vehicle placement missing after save");
        } catch (const std::exception& e) {
            fail(std::string("block/route saved json unparsable: ") + e.what());
        }
    }

    std::error_code ec;
    std::filesystem::remove(path, ec);
    std::filesystem::remove_all(
        std::filesystem::path(path).parent_path() / "backups" / mapId, ec);
    reg.load("zombietower4");

    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

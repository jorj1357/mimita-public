// 2026-12-17: template maps and shared gizmo configuration share this command owner (g3).
// 2026-10-23
#include "world/world.h"
#include "entities/player.h"
#include "mapeditor/map-editor-commands.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "camera-projection.h"
#include "creative/creative-property.h"
#include "debug/entity-visibility.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "gui/gui-main.h"
#include "hot-reload/module-host.h"
#include "mapeditor/map-editor.h"
#include "mapeditor/map-editor-projects.h"
#include "modules/api/map-editor-api.h"
#include "terminal/terminal-state.h"
#include "worldgen/worldgen-library.h"
#include "worldproject/world-project-store.h"

namespace {

// Terminal/scenario args are single tokens; decode the conventional escapes so
// multi-line inline Luau attachment sources can be authored from commands.
std::string decodeCommandText(const std::string& raw)
{
    std::string out;
    out.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] != '\\' || i + 1 >= raw.size()) {
            out.push_back(raw[i]);
            continue;
        }
        const char next = raw[++i];
        if (next == 'n') out.push_back('\n');
        else if (next == 't') out.push_back('\t');
        else if (next == 'r') out.push_back('\r');
        else if (next == 's') out.push_back(' ');
        else if (next == '\\') out.push_back('\\');
        else {
            out.push_back('\\');
            out.push_back(next);
        }
    }
    return out;
}

std::vector<MapAttachment> gChildClipboard;

void launchCreatorProject(const CreatorProjectResult& result,
                          const std::string& action = "create",
                          bool playtest = false)
{
    CreatorProjectLaunch launch;
    launch.shouldStart = true;
    launch.action = action;
    launch.playtest = playtest;
    launch.projectId = result.projectId;
    launch.mapId = result.mapId;
    launch.title = result.title;
    launch.workingPath = result.workingPath;
    launch.baseMapPath = result.baseMapPath;
    launch.initialVersion = result.initialVersion;
    launch.manifestHash = result.manifestHash;
    launch.floorId = result.floorId;
    launch.spawnId = result.spawnId;
    requestCreatorProjectLaunch(launch);
    GAME_STATE = GAME_PLAYING;
}

void creatorCreateCommand(const std::vector<std::string>& args)
{
    if (args.size() < 2) {
        Terminal::instance().addLog(
            "[CREATOR] create <project-id> [title]");
        return;
    }
    CreatorProjectResult result;
    if (!creatorProjectCreate(args[1], args.size() >= 3 ? args[2] : args[1],
                              result)) {
        Terminal::instance().addLog("[CREATOR] create failed: " + result.error);
        return;
    }
    launchCreatorProject(result, "create");
    Terminal::instance().addLog("[CREATOR] created " + result.projectId +
        " working=" + result.workingPath);
}

void creatorTemplateCommand(const std::vector<std::string>& args)
{
    if (args.empty()) {
        Terminal::instance().addLog(
            "[CREATOR] template <project-id> [template-id]");
        return;
    }
    const std::string projectId = args[0];
    const std::string templateId = args.size() >= 2 ? args[1]
                                                    : "physics-playground";
    CreatorProjectResult result;
    if (!creatorProjectCreate(projectId, projectId, result)) {
        Terminal::instance().addLog("[CREATOR] template create failed: " +
            result.error);
        return;
    }
    namespace fs = std::filesystem;
    const fs::path root = fs::path("config") / "world-projects" /
        "templates" / templateId;
    std::ifstream manifestIn(root / "template.json");
    if (!manifestIn.is_open()) {
        Terminal::instance().addLog("[CREATOR] template missing: " +
            (root / "template.json").string());
        return;
    }
    nlohmann::json manifest;
    try {
        manifestIn >> manifest;
    } catch (const std::exception& error) {
        Terminal::instance().addLog("[CREATOR] template parse failed: " +
            std::string(error.what()));
        return;
    }
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
    for (const auto& item : manifest.value("scripts", nlohmann::json::array()))
    {
        MimitaWorldProject::WorldProjectScriptDocument doc;
        doc.scriptId = item.value("script_id", std::string());
        doc.path = item.value("path", std::string());
        doc.kind = item.value("kind", std::string("world"));
        doc.context = item.value("context", std::string("server"));
        doc.apiVersion = item.value("api_version", std::string("1"));
        if (item.contains("capabilities") && item["capabilities"].is_array())
            for (const auto& capability : item["capabilities"])
                doc.capabilities.push_back(capability.get<std::string>());
        if (doc.scriptId.empty() || doc.path.empty()) {
            Terminal::instance().addLog("[CREATOR] template script entry invalid");
            return;
        }
        std::ifstream sourceIn(root / doc.path);
        if (!sourceIn.is_open()) {
            Terminal::instance().addLog("[CREATOR] template script missing: " +
                (root / doc.path).string());
            return;
        }
        std::ostringstream source;
        source << sourceIn.rdbuf();
        doc.source = source.str();
        docs.push_back(std::move(doc));
    }
    std::string error;
    if (!MimitaWorldProject::WorldProjectStore::instance().writeWorkingScripts(
            projectId, docs, &error)) {
        Terminal::instance().addLog("[CREATOR] template scripts failed: " + error);
        return;
    }
    const std::string templateMap = manifest.value("map", std::string());
    if (!templateMap.empty()) {
        fs::path mapPath = root / templateMap;
        std::ifstream mapIn(mapPath);
        if (!mapIn.is_open()) {
            mapPath = root / (templateMap + ".json");
            mapIn.open(mapPath);
        }
        if (!mapIn.is_open()) {
            Terminal::instance().addLog("[CREATOR] template map missing: " +
                                        mapPath.string());
            return;
        }
        std::ostringstream mapSource;
        mapSource << mapIn.rdbuf();
        const std::string mapJson = mapSource.str();
        std::string version;
        if (!MimitaWorldProject::WorldProjectStore::instance().writeWorking(
                projectId, mapJson, &error) ||
            !MimitaWorldProject::WorldProjectStore::instance().saveVersion(
                projectId, "local", mapJson, result.title, &version, &error)) {
            Terminal::instance().addLog("[CREATOR] template map failed: " + error);
            return;
        }
        result.initialVersion = version;
        result.workingPath = MimitaWorldProject::WorldProjectStore::instance().root() +
            "\\" + projectId + "\\working\\map.json";
    }
    const std::string templateMode = manifest.value("mode", std::string());
    if (!templateMode.empty()) {
        fs::path modePath = root / templateMode;
        std::ifstream modeIn(modePath, std::ios::binary);
        if (!modeIn.is_open()) {
            Terminal::instance().addLog("[CREATOR] template mode missing: " +
                                        modePath.string());
            return;
        }
        std::ostringstream modeSource;
        modeSource << modeIn.rdbuf();
        const fs::path workingDir =
            fs::path(MimitaWorldProject::WorldProjectStore::instance().root()) /
            projectId / "working";
        std::error_code ec;
        fs::create_directories(workingDir, ec);
        std::ofstream modeOut(workingDir / "mode.json",
                              std::ios::binary | std::ios::trunc);
        if (!modeOut.is_open()) {
            Terminal::instance().addLog("[CREATOR] template mode write failed: " +
                                        (workingDir / "mode.json").string());
            return;
        }
        modeOut << modeSource.str();
    }
    launchCreatorProject(result, "create");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "world-project.template.applied", projectId, "template applied", 0,
        {{"project_id", projectId}, {"template", templateId},
         {"scripts", docs.size()}, {"mode", templateMode}},
        __FILE__, __LINE__, __FUNCTION__);
    Terminal::instance().addLog("[CREATOR] template " + templateId +
        " applied to " + projectId);
}

void creatorCloneCommand(const std::vector<std::string>& args)
{
    if (args.size() < 3) {
        Terminal::instance().addLog(
            "[CREATOR] clone <source-project-id> <project-id> [title]");
        return;
    }
    CreatorProjectResult result;
    if (!creatorProjectClone(args[1], args[2],
                             args.size() >= 4 ? args[3] : args[2], result)) {
        Terminal::instance().addLog("[CREATOR] clone failed: " + result.error);
        return;
    }
    launchCreatorProject(result);
    Terminal::instance().addLog("[CREATOR] cloned " + args[1] + " as " +
                                result.projectId);
}

void creatorOpenCommand(const std::vector<std::string>& args)
{
    if (args.size() < 2) {
        Terminal::instance().addLog("[CREATOR] open <project-id> [version]");
        return;
    }
    CreatorProjectResult result;
    if (!creatorProjectOpen(args[1], args.size() >= 3 ? args[2] : "",
                            result)) {
        Terminal::instance().addLog("[CREATOR] open failed: " + result.error);
        return;
    }
    launchCreatorProject(result, "edit");
    Terminal::instance().addLog("[CREATOR] opened " + result.projectId);
}

void creatorPlayLocalCommand(const std::vector<std::string>& args)
{
    if (args.size() < 2) {
        Terminal::instance().addLog("[CREATOR] play_local <project-id>");
        return;
    }
    CreatorProjectResult result;
    if (!creatorProjectOpen(args[1], "", result)) {
        Terminal::instance().addLog("[CREATOR] play local failed: " +
                                    result.error);
        return;
    }
    launchCreatorProject(result, "play_local", true);
    Terminal::instance().addLog("[CREATOR] play local " + result.projectId);
}

} // namespace

void registerMapEditorCommands()
{
    auto& terminal = Terminal::instance();
    terminal.registerCommand({
        "mapeditor", "Enter/leave the freecam map editor or run an editor action",
        "mapeditor [0|1|status|save|reload|freeze <0|1>|rebuild_collision|autosave|focus|add <entity <type>|block|vehicle [template]|bombsite|goal [team] [id]|route|cart|chunk <geometry>|zone <seed>> [id]|chunk_connector <chunkId> <connectorId> <side> <orientation> [tags...]|spawn_vehicle [id]|vehicle_wheel <index> <hub x y z|radius|width> [values]|goal_field <id> <team|enabled|center|halfExtents|facing|yaw|id> <value...>|route_checkpoint <0|1>|route_final <0|1>|route_enabled <0|1>|route_radius <m>|route_bonus <sec>|route_wait <ticks>|route_move <up|down>|route_validate|cart_origin_to_route_start|route_start_to_cart_origin|nudge <dx> <dy> <dz>|set_position <x> <y> <z>|set_radius <m>|select <path|id>|inspect <path|id>|path <path|id>|copy_path <path|id>|folder [name] [parent]|folder_move <id> <parent|root>|object_move_to_folder <path|id> <folder|root>|folder_delete <id>|select_kind <entity|block|vehicle|bombsite|goal|route|cart|glb|folder|spawnpoint|all>|boolean <subtract|union> <baseId> <operandId>|boolean_apply|boolean_cancel|select_route|selectall|copy|paste|cut|duplicate|delete|undo|redo|glbdump|chunk_field <id> <field> <value>|zone_field <id> <field> <value>|env|env_set <field> <value...>|env_panel <0|1>|help]",
        [](const std::vector<std::string>& args) {
            MapEditor& editor = MapEditor::instance();
            if (args.empty()) {
                editor.toggle();
                return;
            }
            const std::string& command = args[0];
            if (command == "create") {
                creatorCreateCommand(args);
                return;
            }
            if (command == "clone") {
                creatorCloneCommand(args);
                return;
            }
            if (command == "open") {
                creatorOpenCommand(args);
                return;
            }
            if (command == "list") {
                creatorProjectListCommand();
                return;
            }
            if (command == "env") {
                const auto& env = MapConfigRegistry::instance().environment();
                auto b = [](bool v) { return v ? "on" : "off"; };
                char buffer[768];
                std::snprintf(buffer, sizeof(buffer),
                    "[ENV] map=%s authored=%s remote=%d skybox=%s folder=%s "
                    "fog=%s color=(%.2f,%.2f,%.2f) start=%.1f end=%.1f "
                    "density=%.4f density_mode=%s rain=%s "
                    "ambient=(%.2f,%.2f,%.2f) intensity=%.2f "
                    "daynight=%s start_hour=%.2f cycle_s=%.1f day=%.2f night=%.2f",
                    MapConfigRegistry::instance().mapId().c_str(),
                    b(env.present),
                    (int)MapConfigRegistry::instance().remoteSnapshot(),
                    b(env.skyboxEnabled), env.skyboxFolder.c_str(),
                    b(env.fogEnabled), env.fogColor.r, env.fogColor.g,
                    env.fogColor.b, env.fogStartM, env.fogEndM, env.fogDensity,
                    b(env.fogDensityMode), b(env.rainEnabled),
                    env.ambientColor.r, env.ambientColor.g, env.ambientColor.b,
                    env.ambientIntensity, b(env.dayNightEnabled), env.startHour,
                    env.cycleSeconds, env.dayIntensity, env.nightIntensity);
                Terminal::instance().addLog(buffer);
                std::snprintf(buffer, sizeof(buffer),
                    "[ENV] sky_uv_scale=(%.2f,%.2f) offset=(%.2f,%.2f) "
                    "rain_intensity=%.2f speed=%.2f wind=(%.2f,%.2f) streak=%.2f",
                    env.skyboxScaleX, env.skyboxScaleY, env.skyboxOffsetX, env.skyboxOffsetY,
                    env.rainIntensity, env.rainSpeed, env.rainWindX, env.rainWindY,
                    env.rainStreakLength);
                Terminal::instance().addLog(buffer);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "env.state.reported",
                    MapConfigRegistry::instance().mapId(),
                    "authored environment report from the shared command surface",
                    0,
                    nlohmann::json{
                        {"map", MapConfigRegistry::instance().mapId()},
                        {"remote_snapshot",
                         MapConfigRegistry::instance().remoteSnapshot()},
                        {"authored", env.present},
                        {"skybox_enabled", env.skyboxEnabled},
                        {"skybox_folder", env.skyboxFolder},
                        {"skybox_rotation_speed", env.skyboxRotationSpeed},
                        {"skybox_rainbow_speed", env.skyboxRainbowSpeed},
                        {"skybox_scale", {env.skyboxScaleX, env.skyboxScaleY}},
                        {"skybox_offset", {env.skyboxOffsetX, env.skyboxOffsetY}},
                        {"fog_enabled", env.fogEnabled},
                        {"fog_color", {env.fogColor.r, env.fogColor.g,
                                       env.fogColor.b}},
                        {"fog_start_m", env.fogStartM},
                        {"fog_end_m", env.fogEndM},
                        {"fog_density", env.fogDensity},
                        {"fog_density_mode", env.fogDensityMode},
                        {"rain_enabled", env.rainEnabled},
                        {"rain_intensity", env.rainIntensity}, {"rain_speed", env.rainSpeed},
                        {"rain_wind", {env.rainWindX, env.rainWindY}},
                        {"rain_streak_length", env.rainStreakLength},
                        {"ambient_color", {env.ambientColor.r,
                                           env.ambientColor.g,
                                           env.ambientColor.b}},
                        {"ambient_intensity", env.ambientIntensity},
                        {"daynight_enabled", env.dayNightEnabled},
                        {"start_hour", env.startHour},
                        {"cycle_seconds", env.cycleSeconds},
                        {"day_intensity", env.dayIntensity},
                        {"night_intensity", env.nightIntensity}},
                    __FILE__, __LINE__, __FUNCTION__);
                return;
            }
            if (command == "env_set") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[ENV] env_set <field> <value...>; use 'mapeditor env' "
                        "for the current values");
                    return;
                }
                std::string error;
                std::vector<std::string> values(args.begin() + 2, args.end());
                if (!editor.environmentSetField(args[1], values, error))
                    Terminal::instance().addLog("[ENV] " + error);
                else
                    Terminal::instance().addLog("[ENV] set " + args[1]);
                return;
            }
            if (command == "env_panel") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.setEnvironmentOpen(args.size() < 2 || args[1] != "0");
                return;
            }
            if (command == "play_local") {
                creatorPlayLocalCommand(args);
                return;
            }
            if (command == "snap") {
                editor.setSnapEnabled(args.size() < 2 || args[1] != "0");
                return;
            }
            if (command == "snap_grid") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] snap_grid <meters>");
                    return;
                }
                try {
                    editor.setSnapIncrement(std::stof(args[1]));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid snap increment");
                }
                return;
            }
            if (command == "grid") {
                editor.setGridVisible(args.size() < 2 || args[1] != "0");
                return;
            }
            if (command == "view") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] view <front|back|left|right|top|bottom|iso>");
                    return;
                }
                if (!editor.setViewPreset(args[1]))
                    Terminal::instance().addLog(
                        "[MAPEDIT] unknown view preset " + args[1]);
                return;
            }
            if (command == "xray") {
                const bool enabled = args.size() < 2 || args[1] != "0";
                EntityVisibility::setOverlayXray(enabled);
                // Invalidate the cached policy snapshot so config reload
                // chains observe the manual toggle consistently.
                if (const EntityVisibility::CategorySettings* mapSettings =
                        &EntityVisibility::settings(
                            EntityVisibility::Category::MapObjects)) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "overlay.xray.changed", editor.mapId(),
                        "editor overlay X-ray switched", 0,
                        nlohmann::json{{"xray", enabled},
                                       {"source", "command"},
                                       {"map_depth_tested",
                                        EntityVisibility::overlayDepthTested(
                                            EntityVisibility::Category::MapObjects)},
                                       {"map_depth_occlusion",
                                        mapSettings->depthOcclusion}});
                }
                Terminal::instance().addLog(std::string("[MAPEDIT] xray ") +
                                            (enabled ? "on" : "off"));
                return;
            }
            if (command == "ortho") {
                const bool enabled = args.size() < 2 || args[1] != "0";
                float halfHeight = cameraOrthographicHalfHeight();
                if (args.size() >= 3) {
                    try { halfHeight = std::stof(args[2]); }
                    catch (const std::exception&) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] ortho half height must be metres");
                        return;
                    }
                }
                setCameraOrthographic(enabled, halfHeight);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.projection.changed", editor.mapId(),
                    "editor camera projection changed", 0,
                    nlohmann::json{{"enabled", cameraOrthographicEnabled()},
                                   {"orthographic", cameraOrthographicEnabled()},
                                   {"half_height_m",
                                    cameraOrthographicHalfHeight()},
                                   {"projection", cameraOrthographicEnabled()
                                        ? "orthographic" : "perspective"},
                                   {"source", "command"}});
                Terminal::instance().addLog(std::string("[MAPEDIT] ortho ") +
                    (enabled ? "on" : "off") + " half_height=" +
                    std::to_string(cameraOrthographicHalfHeight()));
                return;
            }
            if (command == "mode") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] mode <static|procedural|mixed>");
                    return;
                }
                editor.setMapMode(args[1]);
                return;
            }
            if (command == "delete" || command == "del") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.deleteEdit();
                return;
            }
            if (command == "collide" || command == "collision") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.setSelectedCollision(args.size() < 2 || args[1] != "0");
                return;
            }
            if (command == "anchor") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.setSelectedAnchored(args.size() < 2 || args[1] != "0");
                return;
            }
            if (command == "visible") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.setSelectedVisible(args.size() < 2 || args[1] != "0");
                return;
            }
            if (command == "surface_color" || command == "block_color") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 5) {
                    Terminal::instance().addLog("[MAPEDIT] surface_color <r> <g> <b> <a>");
                    return;
                }
                try {
                    float r = std::stof(args[1]);
                    float g = std::stof(args[2]);
                    float b = std::stof(args[3]);
                    const float a = std::stof(args[4]);
                    // Owner-facing RGB is 0..255; keep legacy normalized 0..1
                    // inputs working when no component exceeds 1.
                    if (r > 1.0f || g > 1.0f || b > 1.0f) {
                        r /= 255.0f; g /= 255.0f; b /= 255.0f;
                    }
                    editor.setSelectedSurfaceColor(glm::vec4(r, g, b, a));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid color");
                }
                return;
            }
            if (command == "boolean") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] boolean <subtract|union> <baseId> <operandId>");
                    return;
                }
                std::string error;
                if (editor.booleanPreview(args[1], args[2], args[3], error))
                    Terminal::instance().addLog("[MAPEDIT] boolean preview " +
                                                args[1] + " " + args[2] +
                                                " " + args[3]);
                else
                    Terminal::instance().addLog("[MAPEDIT] boolean rejected: " +
                                                error);
                return;
            }
            if (command == "boolean_apply") {
                if (!editor.active() && !editor.setActive(true)) return;
                std::string appliedId;
                std::string error;
                if (editor.booleanApply(appliedId, error))
                    Terminal::instance().addLog("[MAPEDIT] boolean applied " +
                                                appliedId);
                else
                    Terminal::instance().addLog("[MAPEDIT] boolean apply rejected: " +
                                                error);
                return;
            }
            if (command == "boolean_cancel") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (editor.booleanCancel())
                    Terminal::instance().addLog("[MAPEDIT] boolean cancelled");
                else
                    Terminal::instance().addLog(
                        "[MAPEDIT] no boolean preview to cancel");
                return;
            }
            if (command == "block_shape") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] block_shape <box|profile|cylinder|cone|sphere|wedge>");
                    return;
                }
                if (!editor.setSelectedBlockShape(args[1]))
                    Terminal::instance().addLog("[MAPEDIT] select a block first");
                return;
            }
            if (command == "block_profile") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 4 || (args.size() % 2) != 0) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] block_profile <u1> <v1> <u2> <v2> ...");
                    return;
                }
                std::vector<glm::vec2> points;
                bool ok = true;
                for (size_t i = 1; i + 1 < args.size(); i += 2) {
                    try {
                        points.emplace_back(std::stof(args[i]),
                                            std::stof(args[i + 1]));
                    } catch (const std::exception&) {
                        ok = false;
                        break;
                    }
                }
                if (!ok || points.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] invalid profile");
                    return;
                }
                if (!editor.setSelectedBlockProfile(points))
                    Terminal::instance().addLog("[MAPEDIT] select a block first");
                return;
            }
            if (command == "block_shape_param") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] block_shape_param <arc|segments|convex|axis|radius_top|flip> <value>");
                    return;
                }
                float value = 0.0f;
                try {
                    value = std::stof(args[2]);
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid value");
                    return;
                }
                if (!editor.setSelectedBlockShapeParam(args[1], value))
                    Terminal::instance().addLog("[MAPEDIT] unknown parameter");
                return;
            }
            if (command == "opacity") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] opacity <0..1>");
                    return;
                }
                try {
                    editor.setSelectedOpacity(std::stof(args[1]));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid opacity");
                }
                return;
            }
            if (command == "playtest") {
                // R-TDM-LUAU-HOST-01: exercise the public hosting owner from the game.
                editor.playTest(args.size() > 1 && args[1] == "public");
                return;
            }
            if (command == "return") {
                editor.returnFromPlayTest();
                return;
            }
            if (command == "group" || command == "group_folder") {
                if (!editor.active() && !editor.setActive(true)) return;
                const std::string type = command == "group_folder"
                    ? "folder" : (args.size() >= 2 ? args[1] : "model");
                const std::string name = args.size() >= 3 ? args[2] : "";
                const std::string grouped = editor.groupSelection(type, name);
                if (grouped.empty())
                    Terminal::instance().addLog("[MAPEDIT] group failed");
                else
                    Terminal::instance().addLog("[MAPEDIT] group " + grouped);
                return;
            }
            if (command == "primary" || command == "primary_part") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] primary <memberId>");
                    return;
                }
                if (!editor.setPrimaryPart(args[1]))
                    Terminal::instance().addLog("[MAPEDIT] primary failed");
                return;
            }
            if (command == "select_model") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] select_model <groupId>");
                    return;
                }
                editor.selectModelById(args[1]);
                return;
            }
            if (command == "groups") {
                const auto& groups = MapConfigRegistry::instance().objectGroups();
                if (groups.empty()) {
                    Terminal::instance().addLog("[MAPEDIT] no groups");
                    return;
                }
                for (const auto& group : groups) {
                    Terminal::instance().addLog("[MAPEDIT] group " + group.id +
                        " type=" + group.type + " name=" + group.name +
                        " primary=" + group.primaryKind + ":" + group.primaryId +
                        " members=" + std::to_string(group.members.size()));
                }
                return;
            }
            if (command == "add_player_spawn") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.addPlayerSpawn(args.size() >= 2 ? args[1]
                                                       : "player_spawn");
                return;
            }
            if (command == "add_monster_volume") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.addMonsterVolume(args.size() >= 2 ? args[1] : "default");
                return;
            }
            if (command == "1" || command == "on") {
                editor.setActive(true);
                return;
            }
            if (command == "0" || command == "off") {
                editor.setActive(false);
                return;
            }
            if (command == "status") {
                Terminal::instance().addLog(
                    std::string("[MAPEDIT] active=") + (editor.active() ? "1" : "0") +
                    " map=" + editor.mapId() +
                    " dirty=" + (editor.dirty() ? "1" : "0") +
                    " freeze=" + (editor.freezeWorld() ? "1" : "0") +
                    " selection=" + std::to_string(editor.selectionCount()));
                return;
            }
            if (command == "save") {
                editor.save();
                return;
            }
            if (command == "reload") {
                editor.reload();
                return;
            }
            if (command == "rebuild_collision") {
                editor.flushCollisionNow();
                return;
            }
            if (command == "autosave") {
                editor.autosave();
                return;
            }
            if (command == "cart_origin_to_route_start") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.cartOriginToRouteStart();
                return;
            }
            if (command == "route_start_to_cart_origin") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.routeStartToCartOrigin();
                return;
            }
            const bool moduleCommand =
                command == "select" || command == "select_kind" ||
                command == "select_route" || command == "selectall" ||
                command == "clear_selection" || command == "select_none" ||
                command == "copy" || command == "paste" || command == "cut" ||
                command == "duplicate" || command == "delete" ||
                command == "undo" || command == "redo" ||
                command == "save" || command == "reload" ||
                command == "autosave" || command == "rebuild_collision" ||
                command == "focus" || command == "nudge" ||
                command == "set_position" || command == "set_pos" ||
                command == "set_rotation" || command == "set_rot" ||
                command == "set_scale" || command == "set_size" ||
                command == "resize" || command == "set_radius" ||
                command == "site_radius" || command == "rename" ||
                command == "glbdump" ||
                command == "inspect" || command == "object_info" ||
                command == "path" || command == "object_path" ||
                command == "copy_path" || command == "folder" ||
                command == "folder_create" || command == "add_folder" ||
                command == "folder_move" || command == "reparent_folder" ||
                command == "object_move_to_folder" || command == "move_to_folder" ||
                command == "folder_delete" || command == "delete_folder" ||
                command == "rename_object";
            if (moduleCommand) {
                const bool needsActive =
                    command != "save" && command != "reload" &&
                    command != "autosave" && command != "rebuild_collision" &&
                    command != "inspect" && command != "object_info" &&
                    command != "path" && command != "object_path" &&
                    command != "copy_path";
                if (needsActive && !editor.active() && !editor.setActive(true))
                    return;
                std::string moduleArgs;
                for (size_t i = 1; i < args.size(); ++i) {
                    if (!moduleArgs.empty()) moduleArgs += ' ';
                    moduleArgs += args[i];
                }
                const bool moduleHandled =
                    ModuleHost::instance().mapEditorLoaded() &&
                    ModuleHost::instance().mapEditorExecuteCommand(
                        command.c_str(), moduleArgs.c_str());
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.command", command,
                    "map editor command dispatched", 0,
                    nlohmann::json{{"command", command},
                                   {"arguments", moduleArgs},
                                   {"handled_by_module", moduleHandled},
                                   {"generation", ModuleHost::instance().activeGeneration(
                                        "map-editor")}},
                    __FILE__, __LINE__, __FUNCTION__);
                if (moduleHandled)
                    return;
            }
            if (command == "inspect" || command == "object_info") {
                std::string target = args.size() >= 2 ? args[1] : std::string();
                if (target.empty()) {
                    if (!editor.active() && !editor.setActive(true)) return;
                    if (editor.selectionCount() == 0) {
                        Terminal::instance().addLog("[MAPEDIT] inspect <path|id> (or select an object)");
                        return;
                    }
                    // Reuse the canonical resolver through the selected path.
                    target = editor.objectPath(editor.selection().front());
                }
                std::string report;
                (void)editor.inspectObject(target, report);
                Terminal::instance().addLog("[MAPEDIT] " + report);
                return;
            }
            if (command == "object_path" || command == "path") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] path <path|id> | copy_path <path|id>");
                    return;
                }
                EditorObjectRef ref;
                std::string error;
                if (!editor.resolveObjectPath(args[1], ref, error)) {
                    Terminal::instance().addLog("[MAPEDIT] path rejected: " + error);
                    return;
                }
                Terminal::instance().addLog("[MAPEDIT] " + editor.objectPath(ref));
                return;
            }
            if (command == "rename_object") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[MAPEDIT] rename_object <path|id> <name>");
                    return;
                }
                std::string error;
                if (!editor.renameObject(args[1], args[2], error))
                    Terminal::instance().addLog("[MAPEDIT] rename rejected: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] renamed " + args[1]);
                return;
            }
            if (command == "copy_path") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] copy_path <path|id>");
                    return;
                }
                EditorObjectRef ref;
                std::string error;
                if (!editor.resolveObjectPath(args[1], ref, error)) {
                    Terminal::instance().addLog("[MAPEDIT] copy_path rejected: " + error);
                    return;
                }
                editor.copyObjectPath(ref);
                return;
            }
            if (command == "folder" || command == "folder_create" ||
                command == "add_folder") {
                if (!editor.active() && !editor.setActive(true)) return;
                const std::string name = args.size() >= 2 ? args[1] : "Folder";
                std::string parentFolder;
                if (args.size() >= 3 && args[2] != "root" && args[2] != "world") {
                    EditorObjectRef parent;
                    std::string parentError;
                    if (!editor.resolveObjectPath(args[2], parent, parentError) ||
                        parent.kind != EditorObjectKind::Folder) {
                        Terminal::instance().addLog("[MAPEDIT] folder parent rejected: " +
                            (parentError.empty() ? std::string("parent_not_folder") : parentError));
                        return;
                    }
                    parentFolder = parent.id;
                }
                std::string error;
                const std::string folderId = editor.createFolder(name, parentFolder, &error);
                if (folderId.empty())
                    Terminal::instance().addLog("[MAPEDIT] folder failed: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] folder " + folderId +
                        " path=" + editor.objectPath({EditorObjectKind::Folder, folderId}));
                return;
            }
            if (command == "folder_move" || command == "reparent_folder") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[MAPEDIT] folder_move <folderId> <parentFolderId|root>");
                    return;
                }
                std::string parentId;
                if (args[2] != "root" && args[2] != "world") {
                    EditorObjectRef parent;
                    std::string parentError;
                    if (!editor.resolveObjectPath(args[2], parent, parentError) ||
                        parent.kind != EditorObjectKind::Folder) {
                        Terminal::instance().addLog("[MAPEDIT] folder move rejected: " +
                            (parentError.empty() ? std::string("parent_not_folder") : parentError));
                        return;
                    }
                    parentId = parent.id;
                }
                std::string error;
                if (!editor.moveFolder(args[1], parentId, error))
                    Terminal::instance().addLog("[MAPEDIT] folder move rejected: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] folder moved " + args[1]);
                return;
            }
            if (command == "object_move_to_folder" || command == "move_to_folder") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[MAPEDIT] object_move_to_folder <path|id> <folderId|root>");
                    return;
                }
                std::string folderId;
                if (args[2] != "root" && args[2] != "world") {
                    EditorObjectRef folderRef;
                    std::string folderError;
                    if (!editor.resolveObjectPath(args[2], folderRef, folderError) ||
                        folderRef.kind != EditorObjectKind::Folder) {
                        Terminal::instance().addLog("[MAPEDIT] folder target rejected: " +
                            (folderError.empty() ? std::string("target_not_folder") : folderError));
                        return;
                    }
                    folderId = folderRef.id;
                }
                std::string error;
                if (!editor.moveObjectToFolder(args[1], folderId, error))
                    Terminal::instance().addLog("[MAPEDIT] folder move rejected: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] moved " + args[1] + " to " +
                        (folderId.empty() ? std::string("root") : folderId));
                return;
            }
            if (command == "folder_delete" || command == "delete_folder") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] folder_delete <folderId>");
                    return;
                }
                std::string error;
                if (!editor.deleteFolder(args[1], error))
                    Terminal::instance().addLog("[MAPEDIT] folder delete rejected: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] folder deleted " + args[1]);
                return;
            }
            if (command == "select") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] select <path|id>");
                    return;
                }
                editor.selectObject(args[1]);
                return;
            }
            if (command == "select_child") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] select_child <id>");
                    return;
                }
                editor.selectObjectChild(args[1]);
                return;
            }
            if (command == "select_kind") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] select_kind <entity|block|vehicle|bombsite|goal|route|cart|glb|all>");
                    return;
                }
                editor.selectKind(args[1]);
                return;
            }
            if (command == "select_route") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.selectKind("route");
                return;
            }
            if (command == "set_position" || command == "set_pos") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 4) {
                    Terminal::instance().addLog("[MAPEDIT] set_position <x> <y> <z>");
                    return;
                }
                try {
                    editor.setSelectedPosition(glm::vec3(std::stof(args[1]),
                        std::stof(args[2]), std::stof(args[3])));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid position");
                }
                return;
            }
            if (command == "set_radius" || command == "site_radius") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] set_radius <m>");
                    return;
                }
                try {
                    editor.setSelectedBombSiteRadius(std::stof(args[1]));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid radius");
                }
                return;
            }
            if (command == "set_size" || command == "resize") {
                if (args.size() < 4) {
                    Terminal::instance().addLog("[MAPEDIT] set_size <x> <y> <z>");
                    return;
                }
                try {
                    editor.setSelectedSize(glm::vec3(std::stof(args[1]),
                        std::stof(args[2]), std::stof(args[3])));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid size");
                }
                return;
            }
            if (command == "rename") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] rename <name>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                editor.setSelectedName(args[1]);
                return;
            }
            if (command == "set_rotation" || command == "set_rot") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] set_rotation <x> <y> <z>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                try {
                    editor.setSelectedRotation(glm::vec3(
                        std::stof(args[1]), std::stof(args[2]),
                        std::stof(args[3])));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid rotation");
                }
                return;
            }
            if (command == "set_scale") {
                if (args.size() < 4) {
                    Terminal::instance().addLog("[MAPEDIT] set_scale <x> <y> <z>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                try {
                    editor.setSelectedScale(glm::vec3(
                        std::stof(args[1]), std::stof(args[2]),
                        std::stof(args[3])));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid scale");
                }
                return;
            }
            if (command == "nudge") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 4) {
                    Terminal::instance().addLog("[MAPEDIT] nudge <dx> <dy> <dz>");
                    return;
                }
                try {
                    editor.nudgeSelection(glm::vec3(std::stof(args[1]),
                        std::stof(args[2]), std::stof(args[3])));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid nudge");
                }
                return;
            }
            if (command == "chunk_connector") {
                if (args.size() < 5) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] chunk_connector <chunkId> <connectorId> <side> <orientation> [tag...]");
                    return;
                }
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                for (auto& chunk : registry.chunksMutable()) {
                    if (chunk.id != args[1]) continue;
                    AuthoredChunkConnector connector;
                    connector.id = args[2];
                    connector.side = args[3];
                    connector.orientation = args[4];
                    for (size_t i = 5; i < args.size(); ++i)
                        connector.tags.push_back(args[i]);
                    chunk.connectors.push_back(std::move(connector));
                    registry.markChanged();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.chunk-connector-added", args[1],
                        "authored chunk connector added through map editor", 0,
                        {{"chunk", args[1]}, {"connector", args[2]},
                         {"side", args[3]}, {"orientation", args[4]}},
                        __FILE__, __LINE__, __func__);
                    Terminal::instance().addLog("[MAPEDIT] connector added to " +
                                                args[1]);
                    return;
                }
                Terminal::instance().addLog("[MAPEDIT] chunk not found");
                return;
            }
            if (command == "chunk_preview") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] chunk_preview <chunkId>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                editor.previewChunk(args[1]);
                return;
            }
            // R-MAP-EDITOR-TEXTURE-01 and R-MAP-EDITOR-SPAWN-01.
            if (command == "selection_material" || command == "selection_enabled") {
                if (args.size() != 2 ||
                    (command == "selection_enabled" && args[1] != "0" && args[1] != "1")) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] selection_material <material> | selection_enabled <0|1>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                if (command == "selection_material")
                    editor.setSelectedChunkPartMaterial(args[1]);
                else
                    editor.setSelectedEnabled(args[1] == "1");
                return;
            }
            if (command == "selection_uv") {
                if (args.size() != 3) {
                    Terminal::instance().addLog("[MAPEDIT] selection_uv <u> <v>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                try {
                    editor.setSelectedChunkPartUvScale(std::stof(args[1]),
                                                      std::stof(args[2]));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid uv scale");
                }
                return;
            }
            if (command == "chunk_part_material" ||
                command == "chunk_material") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] chunk_part_material <chunkId/partId> <material>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                editor.selectObject(args[1]);
                editor.setSelectedChunkPartMaterial(args[2]);
                return;
            }
            if (command == "chunk_part_uv" || command == "chunk_uv") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] chunk_part_uv <chunkId/partId> <u> <v>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                try {
                    editor.selectObject(args[1]);
                    editor.setSelectedChunkPartUvScale(std::stof(args[2]),
                                                      std::stof(args[3]));
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid uv scale");
                }
                return;
            }
            if (command == "chunk_connector_field") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] chunk_connector_field <chunkId/connectorId> <side|role|orientation|tag> <value>");
                    return;
                }
                if (!editor.active() && !editor.setActive(true)) return;
                editor.selectObject(args[1]);
                editor.setSelectedChunkConnectorField(args[2], args[3]);
                return;
            }
            if (command == "focus") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.focusSelection();
                return;
            }
            if (command == "actor_spawn") {
                if (!editor.active() && !editor.setActive(true)) return;
                const std::string avatar = args.size() > 1 ? args[1] : "";
                const std::string preset = args.size() > 2 ? args[2] : "";
                const std::string id = editor.spawnActorModel(
                    avatar == "-" ? "" : avatar,
                    preset == "-" ? "" : preset);
                Terminal::instance().addLog(id.empty()
                    ? "[MAPEDIT] actor_spawn rejected"
                    : "[MAPEDIT] actor spawned " + id);
                return;
            }
            if (command == "actor_primitive_spawn") {
                if (!editor.active() && !editor.setActive(true)) return;
                const std::string requestedId =
                    args.size() > 1 ? args[1] : std::string();
                const std::string id =
                    editor.spawnPrimitiveActorModel(requestedId);
                Terminal::instance().addLog(id.empty()
                    ? "[MAPEDIT] actor_primitive_spawn rejected"
                    : "[MAPEDIT] primitive actor spawned " + id);
                return;
            }
            if (command == "actor_field") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] actor_field <field> <value>");
                    return;
                }
                const std::string value = decodeCommandText(args[2]);
                if (editor.selectionCount() == 1 &&
                    editor.isEditorObjectSelected(
                        EditorObjectKind::AuthoredActor,
                        editor.selection().front().id)) {
                    const bool ok = editor.setSelectedAuthoredActorField(
                        args[1], value);
                    Terminal::instance().addLog(ok
                        ? "[MAPEDIT] actor field " + args[1] + " = " + value
                        : "[MAPEDIT] actor field rejected");
                } else {
                    const bool ok = editor.setSelectedActorChildField(
                        args[1], value);
                    Terminal::instance().addLog(ok
                        ? "[MAPEDIT] actor child field " + args[1] + " = " +
                          value.substr(0, 96)
                        : "[MAPEDIT] actor child field rejected");
                }
                return;
            }
            if (command == "actor_transform") {
                if (args.size() < 10 ||
                    editor.selectionCount() != 1 ||
                    editor.selection().front().kind !=
                        EditorObjectKind::Attachment) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] actor_transform <px py pz rx ry rz sx sy sz>");
                    return;
                }
                std::string error;
                const bool ok = editor.setAuthoredChildTransform(
                    editor.selection().front().id,
                    glm::vec3(std::stof(args[1]), std::stof(args[2]),
                              std::stof(args[3])),
                    glm::vec3(std::stof(args[4]), std::stof(args[5]),
                              std::stof(args[6])),
                    glm::vec3(std::stof(args[7]), std::stof(args[8]),
                              std::stof(args[9])),
                    error);
                Terminal::instance().addLog(ok
                    ? "[MAPEDIT] actor transform applied"
                    : "[MAPEDIT] actor transform rejected: " + error);
                return;
            }
            if (command == "actor_dump") {
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                for (const AuthoredActor& actor : registry.authoredActors()) {
                    std::function<bool(const MapAttachment&)> relatedToActor =
                        [&](const MapAttachment& attachment) {
                            std::string parentKind = attachment.parentKind;
                            std::string parentId = attachment.parentId;
                            int guard = 0;
                            while (guard++ < 64) {
                                if (parentKind == "authored_actor")
                                    return parentId == actor.id;
                                if (parentKind != "attachment") return false;
                                const MapAttachment* parent = nullptr;
                                for (const MapAttachment& candidate : registry.attachments())
                                    if (candidate.id == parentId) { parent = &candidate; break; }
                                if (!parent) return false;
                                parentKind = parent->parentKind;
                                parentId = parent->parentId;
                            }
                            return false;
                        };
                    nlohmann::json children = nlohmann::json::array();
                    for (const MapAttachment& attachment : registry.attachments()) {
                        if (!relatedToActor(attachment)) continue;
                        children.push_back({{"id", attachment.id},
                            {"type", attachment.type},
                            {"name", attachment.name},
                            {"parent_kind", attachment.parentKind},
                            {"parent_id", attachment.parentId},
                            {"value", attachment.value},
                            {"local_position", {attachment.localPosition.x,
                                attachment.localPosition.y,
                                attachment.localPosition.z}},
                            {"local_rotation", {attachment.localRotation.x,
                                attachment.localRotation.y,
                                attachment.localRotation.z}},
                            {"local_scale", {attachment.localScale.x,
                                attachment.localScale.y,
                                attachment.localScale.z}}});
                    }
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.actor.model.dump", actor.id,
                        "authored actor model hierarchy snapshot", 0,
                        nlohmann::json{{"map", registry.mapId()},
                                       {"actor_id", actor.id},
                                       {"preset_id", actor.presetId},
                                       {"avatar", actor.avatar},
                                       {"enabled", actor.enabled},
                                       {"position", {actor.position.x,
                                                     actor.position.y,
                                                     actor.position.z}},
                                       {"children", children},
                                       {"revision", registry.revision()}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                return;
            }
            if (command == "actor_bind") {
                if (!editor.active() && !editor.setActive(true)) return;
                const int bound = editor.bindActorModelParts();
                Terminal::instance().addLog(bound > 0
                    ? "[MAPEDIT] actor parts bound: " + std::to_string(bound)
                    : "[MAPEDIT] actor parts not bound or already bound");
                return;
            }
            if (command == "actor_pick_probe") {
                if (!editor.active() && !editor.setActive(true)) return;
                const std::string actorId = args.size() > 1 ? args[1] : std::string();
                const std::string selector = args.size() > 2 ? args[2] : std::string();
                const bool matched = editor.probeActorPartPick(
                    actorId == "-" ? std::string() : actorId, selector);
                Terminal::instance().addLog(matched
                    ? "[MAPEDIT] actor pick probe matched"
                    : "[MAPEDIT] actor pick probe failed");
                return;
            }
            if (command == "actor_select") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] actor_select <actor|type|role|id>");
                    return;
                }
                const bool ok = editor.selectActorModelChild(args[1]);
                Terminal::instance().addLog(ok
                    ? "[MAPEDIT] selected actor child " + args[1]
                    : "[MAPEDIT] actor child not found: " + args[1]);
                return;
            }
            if (command == "actor_add") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] actor_add <type>");
                    return;
                }
                const std::string created = editor.addActorChildForSelected(args[1]);
                Terminal::instance().addLog(created.empty()
                    ? "[MAPEDIT] actor_add rejected"
                    : "[MAPEDIT] actor child added " + created);
                return;
            }
            if (command == "undo") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.undoEdit();
                return;
            }
            if (command == "redo") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.redoEdit();
                return;
            }
            if (command == "freeze") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(std::string("[MAPEDIT] freeze=") +
                        (editor.freezeWorld() ? "1" : "0"));
                    return;
                }
                editor.setFreezeWorld(args[1] != "0");
                return;
            }
            if (command == "play") {
                editor.setSimulationPaused(false);
                Terminal::instance().addLog("[MAPEDIT] simulation playing");
                return;
            }
            if (command == "pause") {
                editor.setSimulationPaused(true);
                Terminal::instance().addLog("[MAPEDIT] simulation paused");
                return;
            }
            if (command == "simulation") {
                Terminal::instance().addLog(std::string("[MAPEDIT] simulation=") +
                    (editor.simulationPaused() ? "paused" : "playing"));
                return;
            }
            if (command == "child_add") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_add <type> [parentId] [x y z] [value]");
                    return;
                }
                std::string parentKind = "block";
                std::string parentId = args.size() > 2 ? args[2] :
                    (editor.selectionCount() ? std::string() : std::string());
                if (parentId.empty() || parentId == "-") {
                    if (!editor.active() && !editor.setActive(true)) return;
                    // Use first selected or first block.
                    for (const AuthoredBlock& block :
                         MapConfigRegistry::instance().blocks()) {
                        parentId = block.id;
                        break;
                    }
                }
                for (const MapAttachment& attachment :
                     MapConfigRegistry::instance().attachments())
                    if (attachment.id == parentId) parentKind = "attachment";
                glm::vec3 local(0.0f, 0.0f, 1.0f);
                if (args.size() >= 5) {
                    try {
                        local = glm::vec3(std::stof(args[3]), std::stof(args[4]),
                                          args.size() > 5 ? std::stof(args[5]) : 1.0f);
                    } catch (...) {}
                }
                const std::string value = args.size() > 6
                    ? decodeCommandText(args[6]) : "";
                std::string error;
                const std::string created = editor.createAuthoredChild(
                    parentKind, parentId, args[1], {}, local, value, error);
                Terminal::instance().addLog(created.empty()
                    ? "[MAPEDIT] child_add rejected: " + error
                    : "[MAPEDIT] created " + created);
                return;
            }
            if (command == "gui_add") {
                if (args.size() < 7) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] gui_add <ScreenGui|Frame|Label|Button> <parentId> <x> <y> <w> <h> [text...]");
                    return;
                }
                std::string parentKind = "block";
                std::string parentId = args[2];
                if (parentId == "-" || parentId.empty()) {
                    for (const AuthoredBlock& block :
                         MapConfigRegistry::instance().blocks()) {
                        parentId = block.id;
                        break;
                    }
                }
                for (const MapAttachment& attachment :
                     MapConfigRegistry::instance().attachments())
                    if (attachment.id == parentId) parentKind = "attachment";
                float x = 0.0f, y = 0.0f, w = 160.0f, h = 32.0f;
                try {
                    x = std::stof(args[3]);
                    y = std::stof(args[4]);
                    w = std::stof(args[5]);
                    h = std::stof(args[6]);
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] gui_add invalid geometry");
                    return;
                }
                std::string text;
                for (std::size_t i = 7; i < args.size(); ++i) {
                    if (!text.empty()) text.push_back(' ');
                    text += args[i];
                }
                nlohmann::json spec{
                    {"x", x}, {"y", y}, {"w", w}, {"h", h},
                    {"text", text}, {"title", text}};
                if (args[1] == "Label" || args[1] == "label")
                    spec["color"] = {0.0f, 0.0f, 0.0f, 0.0f};
                else if (args[1] == "Button" || args[1] == "button")
                    spec["color"] = {0.16f, 0.34f, 0.58f, 0.96f};
                else
                    spec["color"] = {0.08f, 0.10f, 0.16f, 0.92f};
                std::string error;
                const std::string created = editor.createAuthoredChild(
                    parentKind, parentId, args[1], {},
                    glm::vec3(x, y, 0.0f), spec.dump(), error);
                if (created.empty()) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] gui_add rejected: " + error);
                    return;
                }
                for (MapAttachment& attachment :
                     MapConfigRegistry::instance().attachmentsMutable())
                    if (attachment.id == created)
                        attachment.localScale = glm::vec3(w, h, 1.0f);
                MapConfigRegistry::instance().markChanged();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.gui.object.created", created,
                    "persistent project GUI object authored", 0,
                    nlohmann::json{{"id", created}, {"type", args[1]},
                                   {"parent_kind", parentKind},
                                   {"parent_id", parentId},
                                   {"x", x}, {"y", y}, {"w", w}, {"h", h},
                                   {"text", text},
                                   {"revision", MapConfigRegistry::instance().revision()}});
                Terminal::instance().addLog("[MAPEDIT] gui_add " + created);
                return;
            }
            if (command == "gui_world" || command == "gui_screen" ||
                command == "gui_surface") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] gui_world <id> <x> <y> <z> [max_distance_m] | gui_surface <id> <parentId> <ox> <oy> <oz> [max_distance_m] | gui_screen <id>");
                    return;
                }
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                MapAttachment* found = nullptr;
                for (MapAttachment& attachment : registry.attachmentsMutable()) {
                    if (attachment.id != args[1]) continue;
                    if (attachment.type != "Frame" && attachment.type != "Label" &&
                        attachment.type != "Button")
                        continue;
                    found = &attachment;
                    break;
                }
                if (!found) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] gui_world target not found: " + args[1]);
                    return;
                }
                nlohmann::json spec = nlohmann::json::object();
                if (!found->value.empty() && found->value.front() == '{') {
                    nlohmann::json parsed = nlohmann::json::parse(
                        found->value, nullptr, false);
                    if (!parsed.is_discarded() && parsed.is_object())
                        spec = std::move(parsed);
                } else if (!found->value.empty()) {
                    spec["text"] = found->value;
                }
                glm::vec3 worldPos(0.0f);
                glm::vec3 surfaceOffset(0.0f);
                std::string surfaceParent;
                float maxDistance = 40.0f;
                if (command == "gui_world") {
                    if (args.size() < 5) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] gui_world <id> <x> <y> <z> [max_distance_m]");
                        return;
                    }
                    try {
                        worldPos = glm::vec3(std::stof(args[2]), std::stof(args[3]),
                                             std::stof(args[4]));
                        if (args.size() >= 6)
                            maxDistance = std::max(1.0f, std::stof(args[5]));
                    } catch (const std::exception&) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] gui_world invalid coordinates");
                        return;
                    }
                    spec["space"] = "world";
                    spec["world_pos"] = {worldPos.x, worldPos.y, worldPos.z};
                    spec["max_distance_m"] = maxDistance;
                    spec.erase("surface_parent");
                    spec.erase("surface_offset");
                    found->localPosition = worldPos;
                } else if (command == "gui_surface") {
                    if (args.size() < 6) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] gui_surface <id> <parentId> <ox> <oy> <oz> [max_distance_m]");
                        return;
                    }
                    try {
                        surfaceOffset = glm::vec3(std::stof(args[3]),
                                                  std::stof(args[4]),
                                                  std::stof(args[5]));
                        if (args.size() >= 7)
                            maxDistance = std::max(1.0f, std::stof(args[6]));
                    } catch (const std::exception&) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] gui_surface invalid offset/distance");
                        return;
                    }
                    surfaceParent = args[2];
                    bool parentFound = false;
                    glm::vec3 parentPos(0.0f);
                    if (const AuthoredBlock* block =
                            registry.findBlock(surfaceParent)) {
                        parentPos = block->position;
                        parentFound = true;
                    } else if (const MapEntity* entity =
                                   registry.findEntity(surfaceParent)) {
                        parentPos = entity->position;
                        parentFound = true;
                    } else if (const MapVehicleSpawn* vehicle =
                                   registry.findVehicle(surfaceParent)) {
                        parentPos = vehicle->position;
                        parentFound = true;
                    } else {
                        for (const MapAttachment& attachment :
                             registry.attachments())
                            if (attachment.id == surfaceParent) {
                                parentPos = attachment.localPosition;
                                parentFound = true;
                                break;
                            }
                    }
                    if (!parentFound) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] gui_surface parent not found: " +
                            surfaceParent);
                        return;
                    }
                    worldPos = parentPos + surfaceOffset;
                    spec["space"] = "surface";
                    spec["surface_parent"] = surfaceParent;
                    spec["surface_offset"] = {surfaceOffset.x, surfaceOffset.y,
                                              surfaceOffset.z};
                    spec["world_pos"] = {worldPos.x, worldPos.y, worldPos.z};
                    spec["max_distance_m"] = maxDistance;
                    found->localPosition = worldPos;
                } else {
                    spec["space"] = "screen";
                    spec.erase("world_pos");
                    spec.erase("max_distance_m");
                    spec.erase("surface_parent");
                    spec.erase("surface_offset");
                    surfaceOffset = glm::vec3(0.0f);
                }
                found->value = spec.dump();
                registry.markChanged();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.gui.space.changed", found->id,
                    "authored GUI attachment projection space changed", 0,
                    nlohmann::json{{"id", found->id},
                                   {"type", found->type},
                                   {"space", spec.value("space", std::string("screen"))},
                                   {"world_pos", {worldPos.x, worldPos.y, worldPos.z}},
                                   {"surface_parent", surfaceParent},
                                   {"surface_offset", {surfaceOffset.x, surfaceOffset.y,
                                                       surfaceOffset.z}},
                                   {"max_distance_m", maxDistance},
                                   {"revision", registry.revision()}});
                Terminal::instance().addLog(
                    "[MAPEDIT] gui " + found->id + " space=" +
                    spec.value("space", std::string("screen")));
                return;
            }
            if (command == "child_set_value") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_set_value <attachmentId> <value>");
                    return;
                }
                const std::string value = decodeCommandText(args[2]);
                for (MapAttachment& attachment :
                     MapConfigRegistry::instance().attachmentsMutable()) {
                    if (attachment.id != args[1]) continue;
                    attachment.value = value;
                    MapConfigRegistry::instance().markChanged();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.object.value.changed", attachment.id,
                        "authored child value updated", 0,
                        nlohmann::json{{"id", attachment.id},
                                       {"type", attachment.type},
                                       {"bytes", value.size()},
                                       {"lines", std::count(value.begin(),
                                                            value.end(), '\n') + 1},
                                       {"revision", MapConfigRegistry::instance().revision()}});
                    Terminal::instance().addLog("[MAPEDIT] child_set_value " +
                                                attachment.id);
                    return;
                }
                Terminal::instance().addLog("[MAPEDIT] child_set_value: not found " +
                                            args[1]);
                return;
            }
            if (command == "child_copy") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_copy <parentId>");
                    return;
                }
                std::vector<MapAttachment> collected;
                std::vector<std::string> queue{args[1]};
                for (std::size_t qi = 0; qi < queue.size() && collected.size() < 256; ++qi) {
                    const std::string parent = queue[qi];
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments()) {
                        if (attachment.parentKind != "attachment" &&
                            attachment.parentKind != "block") continue;
                        if (attachment.parentId != parent) continue;
                        collected.push_back(attachment);
                        queue.push_back(attachment.id);
                        if (collected.size() >= 256) break;
                    }
                }
                gChildClipboard = collected;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.object.copied", args[1],
                    "authored child subtree copied to editor clipboard", 0,
                    nlohmann::json{{"source_parent", args[1]},
                                   {"count", gChildClipboard.size()},
                                   {"types", [&]() {
                                        nlohmann::json types = nlohmann::json::array();
                                        for (const MapAttachment& a : gChildClipboard)
                                            types.push_back(a.type);
                                        return types;
                                    }()}});
                Terminal::instance().addLog("[MAPEDIT] child_copy count=" +
                    std::to_string(gChildClipboard.size()));
                return;
            }
            if (command == "child_paste") {
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_paste <parentId>");
                    return;
                }
                if (gChildClipboard.empty()) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_paste: clipboard empty");
                    return;
                }
                const std::string targetParent = args[1];
                std::string targetParentKind = "block";
                if (MapConfigRegistry::instance().findBlock(targetParent))
                    targetParentKind = "block";
                else {
                    bool attachmentFound = false;
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments())
                        if (attachment.id == targetParent) {
                            attachmentFound = true;
                            break;
                        }
                    if (attachmentFound)
                        targetParentKind = "attachment";
                    else if (MapConfigRegistry::instance().findEntity(targetParent))
                        targetParentKind = "entity";
                    else if (MapConfigRegistry::instance().findAuthoredActor(targetParent))
                        targetParentKind = "authored_actor";
                }
                std::unordered_map<std::string, std::string> remap;
                std::vector<std::string> createdIds;
                for (const MapAttachment& source : gChildClipboard) {
                    std::string parentKind = targetParentKind;
                    std::string parentId = targetParent;
                    auto mapped = remap.find(source.parentId);
                    if (mapped != remap.end()) {
                        parentKind = "attachment";
                        parentId = mapped->second;
                    } else if (source.parentId != targetParent &&
                               source.parentKind == "block") {
                        // Keep copied sibling subtrees under the new parent.
                        parentKind = targetParentKind;
                        parentId = targetParent;
                    }
                    std::string error;
                    const std::string created = editor.createAuthoredChild(
                        parentKind, parentId, source.type, {},
                        source.localPosition, source.value, error);
                    if (created.empty()) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] child_paste rejected: " + error);
                        continue;
                    }
                    remap[source.id] = created;
                    for (MapAttachment& attachment :
                         MapConfigRegistry::instance().attachmentsMutable())
                        if (attachment.id == created) {
                            attachment.name = source.name;
                            attachment.localRotation = source.localRotation;
                            attachment.localScale = source.localScale;
                        }
                    createdIds.push_back(created);
                }
                MapConfigRegistry::instance().markChanged();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.object.pasted", targetParent,
                    "authored child subtree pasted under target parent", 0,
                    nlohmann::json{{"target_parent", targetParent},
                                   {"count", createdIds.size()},
                                   {"created_ids", createdIds},
                                   {"revision", MapConfigRegistry::instance().revision()}});
                Terminal::instance().addLog("[MAPEDIT] child_paste count=" +
                    std::to_string(createdIds.size()));
                return;
            }
            if (command == "child_transform") {
                if (args.size() < 5) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_transform <id> <x y z> [rx ry rz] [sx sy sz]");
                    return;
                }
                try {
                    const glm::vec3 p(std::stof(args[2]), std::stof(args[3]),
                                      std::stof(args[4]));
                    const glm::vec3 r = args.size() >= 8
                        ? glm::vec3(std::stof(args[5]), std::stof(args[6]),
                                    std::stof(args[7])) : glm::vec3(0.0f);
                    const glm::vec3 s = args.size() >= 11
                        ? glm::vec3(std::stof(args[8]), std::stof(args[9]),
                                    std::stof(args[10])) : glm::vec3(1.0f);
                    std::string error;
                    if (!editor.setAuthoredChildTransform(args[1], p, r, s, error))
                        Terminal::instance().addLog("[MAPEDIT] child_transform rejected: " + error);
                    else
                        Terminal::instance().addLog("[MAPEDIT] transformed " + args[1]);
                } catch (...) {
                    Terminal::instance().addLog("[MAPEDIT] invalid transform");
                }
                return;
            }
            if (command == "child_parent") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] child_parent <id> <parentId> [block|attachment]");
                    return;
                }
                std::string kind = args.size() > 3 ? args[3] : "attachment";
                if (kind == "block") {}
                else {
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments())
                        if (attachment.id == args[2]) kind = "attachment";
                    if (kind != "attachment" &&
                        MapConfigRegistry::instance().findBlock(args[2]))
                        kind = "block";
                }
                std::string error;
                if (!editor.reparentAuthoredChild(args[1], kind, args[2], error))
                    Terminal::instance().addLog("[MAPEDIT] child_parent rejected: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] reparented " + args[1]);
                return;
            }
            if (command == "child_unparent") {
                if (args.size() < 2) return;
                std::string error;
                if (!editor.unparentAuthoredChild(args[1], error))
                    Terminal::instance().addLog("[MAPEDIT] child_unparent rejected: " + error);
                else
                    Terminal::instance().addLog("[MAPEDIT] unparented " + args[1]);
                return;
            }
            if (command == "rope_set") {
                if (args.size() < 5) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] rope_set <id> <from> <to> <length>");
                    return;
                }
                try {
                    std::string error;
                    if (!editor.setRopeEndpoints(args[1], args[2], args[3],
                            std::stof(args[4]), error))
                        Terminal::instance().addLog("[MAPEDIT] rope_set rejected: " + error);
                    else
                        Terminal::instance().addLog("[MAPEDIT] rope updated " + args[1]);
                } catch (...) {
                    Terminal::instance().addLog("[MAPEDIT] invalid rope length");
                }
                return;
            }
            if (command == "material_set") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] material_set <id> <density|mass|friction|restitution> <value>");
                    return;
                }
                try {
                    std::string error;
                    if (!editor.setBlockMaterialProperty(args[1], args[2],
                            std::stof(args[3]), error))
                        Terminal::instance().addLog("[MAPEDIT] material_set rejected: " + error);
                    else
                        Terminal::instance().addLog("[MAPEDIT] material updated " + args[1]);
                } catch (...) {
                    Terminal::instance().addLog("[MAPEDIT] invalid material value");
                }
                return;
            }
            if (command == "add") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] add <entity <type>|block|bombsite|route|cart> [id] [radius]");
                    return;
                }
                const std::string& kind = args[1];
                if (kind == "entity") {
                    if (args.size() < 3) {
                        Terminal::instance().addLog("[MAPEDIT] add entity <type> [id]");
                        return;
                    }
                    editor.addEntity(args[2], args.size() > 3 ? args[3] : "");
                } else if (kind == "block") {
                    editor.addBlock(args.size() > 2 ? args[2] : "",
                                    args.size() > 3 ? args[3] : "box");
                } else if (kind == "vehicle" || kind == "car") {
                    const std::string templateId =
                        args.size() > 2 ? args[2] : "car_sedan";
                    const std::string vehicleId =
                        args.size() > 3 ? args[3] : "";
                    editor.addVehicle(templateId, vehicleId);
                } else if (kind == "bombsite" || kind == "site") {
                    float radius = 4.0f;
                    if (args.size() > 3) {
                        try { radius = std::max(0.1f, std::stof(args[3])); }
                        catch (...) { radius = 4.0f; }
                    }
                    editor.addBombSite(args.size() > 2 ? args[2] : "", radius);
                } else if (kind == "goal" || kind == "goal_volume" ||
                           kind == "goalvolume") {
                    editor.addGoalVolume(args.size() > 2 ? args[2] : "blue",
                                         args.size() > 3 ? args[3] : "");
                } else if (kind == "route") {
                    editor.addRoutePoint(args.size() > 2 ? args[2] : "");
                } else if (kind == "cart") {
                    editor.addCartOrigin();
                } else if (kind == "chunk") {
                    char created[64] = {};
                    if (!ModuleHost::instance().mapEditorAddChunk(
                            args.size() > 2 ? args[2].c_str() : "", created,
                            sizeof(created)))
                        editor.addChunk(args.size() > 2 ? args[2] : "");
                    else
                        Terminal::instance().addLog(std::string(
                            "[MAPEDIT] module added chunk ") + created);
                } else if (kind == "chunk_part") {
                    char created[64] = {};
                    if (!ModuleHost::instance().mapEditorAddChunkPart(
                            args.size() > 2 ? args[2].c_str() : "box", created,
                            sizeof(created)))
                        editor.addChunkPart(args.size() > 2 ? args[2] : "box");
                    else
                        Terminal::instance().addLog(std::string(
                            "[MAPEDIT] module added chunk part ") + created);
                } else if (kind == "connector") {
                    if (!ModuleHost::instance().mapEditorAddConnector(
                            args.size() > 2 ? args[2].c_str() : "east"))
                        editor.addConnector(args.size() > 2 ? args[2] : "east");
                } else if (kind == "folder") {
                    const std::string folderName = args.size() > 2 ? args[2] : "Folder";
                    std::string parentFolder;
                    if (args.size() > 3 && args[3] != "root" && args[3] != "world") {
                        EditorObjectRef parent;
                        std::string parentError;
                        if (!editor.resolveObjectPath(args[3], parent, parentError) ||
                            parent.kind != EditorObjectKind::Folder) {
                            Terminal::instance().addLog("[MAPEDIT] folder parent rejected: " +
                                (parentError.empty() ? std::string("parent_not_folder") : parentError));
                            return;
                        }
                        parentFolder = parent.id;
                    }
                    std::string error;
                    const std::string created =
                        editor.createFolder(folderName, parentFolder, &error);
                    Terminal::instance().addLog(created.empty()
                        ? "[MAPEDIT] folder failed: " + error
                        : "[MAPEDIT] folder " + created + " path=" +
                          editor.objectPath({EditorObjectKind::Folder, created}));
                } else if (kind == "chunk_spawn" || kind == "spawn") {
                    editor.addChunkSpawn(args.size() > 2 ? args[2] : "any");
                } else if (kind == "zone") {
                    if (args.size() < 3) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] add zone <seed> [id] [generatorVersion]");
                        return;
                    }
                    MapConfigRegistry& registry = MapConfigRegistry::instance();
                    GenerationZone zone;
                    zone.id = args.size() > 3 ? args[3]
                        : "zone_" + std::to_string(registry.generationZones().size() + 1);
                    try {
                        zone.seed = static_cast<uint32_t>(std::stoul(args[2]));
                    } catch (const std::exception&) {
                        Terminal::instance().addLog("[MAPEDIT] invalid seed");
                        return;
                    }
                    zone.generatorVersion = args.size() > 4 ? args[4] : "1";
                    zone.boundsMin = THE_PLAYER.pos + glm::vec3(-400.0f, -100.0f, -400.0f);
                    zone.boundsMax = THE_PLAYER.pos + glm::vec3(400.0f, 200.0f, 400.0f);
                    zone.chunkSize = 104.0f;
                    for (const auto& chunk : registry.chunks())
                        zone.chunkDependencies.push_back(chunk.id);
                    registry.generationZonesMutable().push_back(std::move(zone));
                    registry.markChanged();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.zone-added", args[2],
                        "authored generation zone added through map editor", 0,
                        {{"seed", args[2]},
                         {"zone", registry.generationZones().back().id},
                         {"chunk_dependencies",
                          registry.generationZones().back().chunkDependencies}},
                        __FILE__, __LINE__, __func__);
                    Terminal::instance().addLog("[MAPEDIT] added zone " +
                                                registry.generationZones().back().id);
                } else {
                    Terminal::instance().addLog("[MAPEDIT] unknown add kind " + kind);
                }
                return;
            }
            if (command == "preview_connections") {
                char report[2048] = {};
                if (ModuleHost::instance().mapEditorPreviewConnections(
                        report, sizeof(report))) {
                    Terminal::instance().addLog(std::string("[MAPEDIT] ") +
                                                report);
                } else {
                    editor.previewConnections();
                }
                return;
            }
            if (command == "attach") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.createAttachment();
                return;
            }
            if (command == "attachment_anchor") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] attachment_anchor <0|1>");
                    return;
                }
                editor.setAttachmentAnchored(args[1] != "0");
                return;
            }
            if (command == "attachment_remove") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.removeAttachmentForSelection();
                return;
            }
            if (command == "attachment_set") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] attachment_set <mass> <density> <strength>");
                    return;
                }
                try {
                    editor.setSelectedAttachmentProperties(
                        std::stof(args[1]), std::stof(args[2]),
                        std::stof(args[3]));
                } catch (const std::exception&) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] invalid attachment property");
                }
                return;
            }
            if (command == "spawn_vehicle") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() > 1)
                    editor.selectObject(args[1]);
                editor.spawnSelectedVehicle();
                return;
            }
            if (command == "vehicle_wheel") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] vehicle_wheel <index> <hub x y z|radius|width> [values]");
                    return;
                }
                int wheelIndex = -1;
                try {
                    wheelIndex = std::stoi(args[1]);
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid wheel index");
                    return;
                }
                const std::string& field = args[2];
                try {
                    if (field == "hub") {
                        if (args.size() < 6) {
                            Terminal::instance().addLog(
                                "[MAPEDIT] vehicle_wheel <index> hub <x> <y> <z>");
                            return;
                        }
                        editor.editSelectedVehicleWheel(
                            wheelIndex, field,
                            glm::vec3(std::stof(args[3]), std::stof(args[4]),
                                      std::stof(args[5])));
                    } else {
                        if (args.size() < 4) {
                            Terminal::instance().addLog(
                                "[MAPEDIT] vehicle_wheel <index> radius|width <value>");
                            return;
                        }
                        editor.editSelectedVehicleWheel(
                            wheelIndex, field, std::stof(args[3]));
                    }
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid wheel value");
                }
                return;
            }
            if (command == "goal_field") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] goal_field <id> <team|enabled|center|halfExtents|facing|yaw|id> <value...>");
                    return;
                }
                const std::string goalId = args[1];
                const std::string field = args[2];
                std::vector<std::string> values;
                for (size_t i = 3; i < args.size(); ++i)
                    values.push_back(args[i]);
                std::string error;
                if (!editor.setGoalField(goalId, field, values, error))
                    Terminal::instance().addLog("[MAPEDIT] " + error);
                return;
            }
            if (command == "route_checkpoint" || command == "route_final" ||
                command == "route_enabled") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] " + command + " <0|1>");
                    return;
                }
                const bool value = args[1] != "0";
                if (command == "route_checkpoint") editor.setSelectedRouteCheckpoint(value);
                else if (command == "route_final") editor.setSelectedRouteFinal(value);
                else editor.setSelectedRouteEnabled(value);
                return;
            }
            if (command == "route_radius" || command == "route_bonus" ||
                command == "route_wait") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] " + command + " <value>");
                    return;
                }
                try {
                    const float value = std::stof(args[1]);
                    if (command == "route_radius") editor.setSelectedRouteRadius(value);
                    else if (command == "route_bonus") editor.setSelectedRouteTimeBonus(value);
                    else editor.setSelectedRouteWaitTicks((int)value);
                } catch (const std::exception&) {
                    Terminal::instance().addLog("[MAPEDIT] invalid number " + args[1]);
                }
                return;
            }
            if (command == "route_move") {
                if (!editor.active() && !editor.setActive(true)) return;
                if (args.size() < 2 || (args[1] != "up" && args[1] != "down")) {
                    Terminal::instance().addLog("[MAPEDIT] route_move <up|down>");
                    return;
                }
                editor.moveSelectedRoute(args[1] == "up" ? -1 : 1);
                return;
            }
            if (command == "route_validate") {
                const std::string report = editor.validatePayloadRoute();
                if (report.empty()) {
                    Terminal::instance().addLog("[MAPEDIT] no payload route on this map");
                    return;
                }
                size_t start = 0;
                while (start <= report.size()) {
                    const size_t end = report.find('\n', start);
                    const std::string line = report.substr(start,
                        end == std::string::npos ? std::string::npos : end - start);
                    Terminal::instance().addLog("[MAPEDIT] " + line);
                    if (end == std::string::npos) break;
                    start = end + 1;
                }
                return;
            }
            if (command == "drag_probe") {
                if (!ModuleHost::instance().mapEditorLoaded()) {
                    Terminal::instance().addLog("[MAPEDIT] drag_probe: no map-editor module");
                    return;
                }
                mimita_map_editor::DragMathV1 drag{};
                drag.mode = 0;
                drag.mouseDelta[0] = 10.0f;
                drag.mouseDelta[1] = -5.0f;
                drag.cameraRight[0] = 1.0f;
                drag.cameraUp[1] = 1.0f;
                drag.unitsPerPixel = 0.01f;
                float delta[3] = {0.0f, 0.0f, 0.0f};
                const bool dragOk = ModuleHost::instance().mapEditorComputeDragDelta(
                    &drag, delta);
                mimita_map_editor::GizmoPickV1 pick{};
                pick.cursor[0] = 60.0f;
                pick.cursor[1] = 50.0f;
                pick.center[0] = 50.0f;
                pick.center[1] = 50.0f;
                pick.axisEnd[0][0] = 100.0f;
                pick.axisEnd[0][1] = 50.0f;
                pick.axisEnd[1][0] = 50.0f;
                pick.axisEnd[1][1] = 100.0f;
                pick.axisEnd[2][0] = 50.0f;
                pick.axisEnd[2][1] = 50.0f;
                pick.scaleEnd[0][0] = 0.0f;
                pick.scaleEnd[0][1] = 50.0f;
                pick.scaleEnd[1][0] = 50.0f;
                pick.scaleEnd[1][1] = 0.0f;
                pick.scaleEnd[2][0] = 50.0f;
                pick.scaleEnd[2][1] = 50.0f;
                pick.allowScale = 1;
                pick.pickPixels = 20.0f;
                int axis = -1;
                const bool pickOk = ModuleHost::instance().mapEditorPickGizmoAxis(
                    &pick, &axis);
                char message[256];
                std::snprintf(message, sizeof(message),
                    "[MAPEDIT] drag_probe delta=(%.3f,%.3f,%.3f) axis=%d drag=%d pick=%d",
                    delta[0], delta[1], delta[2], axis,
                    dragOk ? 1 : 0, pickOk ? 1 : 0);
                Terminal::instance().addLog(message);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.drag-probe", "map-editor",
                    "bounded module drag/gizmo math probe", 0,
                    nlohmann::json{{"delta", {delta[0], delta[1], delta[2]}},
                                   {"axis", axis},
                                   {"drag_ok", dragOk},
                                   {"pick_ok", pickOk},
                                   {"generation",
                                    ModuleHost::instance().activeGeneration("map-editor")}},
                    __FILE__, __LINE__, __FUNCTION__);
                return;
            }
            if (command == "selectall") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.selectAllEdit();
                return;
            }
            if (command == "copy") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.copyEdit();
                return;
            }
            if (command == "paste") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.pasteEdit();
                return;
            }
            if (command == "cut") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.cutEdit();
                return;
            }
            if (command == "duplicate") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.duplicateEdit();
                return;
            }
            if (command == "delete") {
                if (!editor.active() && !editor.setActive(true)) return;
                editor.deleteEdit();
                return;
            }
            if (command == "zone_field") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] zone_field <zoneId> <field> <value...>");
                    return;
                }
                auto& zones =
                    MapConfigRegistry::instance().generationZonesMutable();
                GenerationZone* zone = nullptr;
                for (GenerationZone& candidate : zones)
                    if (candidate.id == args[1]) { zone = &candidate; break; }
                if (!zone) {
                    Terminal::instance().addLog("[MAPEDIT] zone not found " + args[1]);
                    return;
                }
                const std::string& field = args[2];
                auto number = [&](size_t index) {
                    return index < args.size() ? std::atof(args[index].c_str())
                                               : 0.0;
                };
                if (field == "seed") zone->seed = static_cast<uint32_t>(
                    std::strtoul(args[3].c_str(), nullptr, 10));
                else if (field == "generator_version") zone->generatorVersion = args[3];
                else if (field == "rule_set") zone->ruleSet = args[3];
                else if (field == "mode") zone->modeId = args[3];
                else if (field == "spacing") zone->spacingMode = args[3];
                else if (field == "name") zone->name = args[3];
                else if (field == "enabled") zone->enabled = std::atoi(args[3].c_str()) != 0;
                else if (field == "radius") {
                    if (args.size() < 6 || number(3) < 0.0 || number(4) < 0.0 ||
                        number(5) < 0.0 ||
                        number(3) > 10000.0 || number(4) > 10000.0 ||
                        number(5) > 10000.0 || !std::isfinite(number(3)) ||
                        !std::isfinite(number(4)) || !std::isfinite(number(5))) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] zone radius values must be 0..10000 in the displayed units");
                        return;
                    }
                    if (!MapEditor::instance().setGenerationZoneStreamRadius(
                        zone->id, glm::ivec3(static_cast<int>(number(3)),
                                             static_cast<int>(number(4)),
                                             static_cast<int>(number(5)))))
                        return;
                    return;
                } else if (field == "cell") {
                    if (args.size() < 6 ||
                        !MapEditor::instance().setGenerationZoneCellSize(
                            zone->id, glm::vec3(number(3), number(4), number(5))))
                        return;
                    return;
                } else if (field == "axes") {
                    if (args.size() < 6 ||
                        (args[3] != "0" && args[3] != "1") ||
                        (args[4] != "0" && args[4] != "1") ||
                        (args[5] != "0" && args[5] != "1")) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] zone_field <zone> axes <x 0|1> <y 0|1> <z 0|1>");
                        return;
                    }
                    const glm::ivec3 axes(number(3) != 0.0,
                                          number(4) != 0.0,
                                          number(5) != 0.0);
                    if (!MapEditor::instance().setGenerationZoneRepeatAxes(
                            zone->id, axes))
                        return;
                    return;
                } else if (field == "origin") {
                    if (args.size() < 6 || !std::isfinite(number(3)) ||
                        !std::isfinite(number(4)) || !std::isfinite(number(5)) ||
                        !MapEditor::instance().setGenerationZoneOrigin(
                            zone->id, glm::vec3(number(3), number(4), number(5))))
                        return;
                    return;
                } else if (field == "chunk_size") {
                    zone->chunkSizeVec = glm::vec3(number(3), number(4), number(5));
                } else if (field == "dependency") {
                    if (args[3] == "add" && args.size() > 4)
                        zone->chunkDependencies.push_back(args[4]);
                    else if (args[3] == "remove" && args.size() > 4) {
                        auto& deps = zone->chunkDependencies;
                        deps.erase(std::remove(deps.begin(), deps.end(), args[4]),
                                   deps.end());
                    }
                } else {
                    Terminal::instance().addLog("[MAPEDIT] unknown zone field " + field);
                    return;
                }
                MapConfigRegistry::instance().markChanged();
                editor.rebuildGeometry();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.zone-field", zone->id,
                    "typed zone field edited", 0,
                    {{"zone", zone->id}, {"field", field}},
                    __FILE__, __LINE__, __FUNCTION__);
                Terminal::instance().addLog("[MAPEDIT] zone " + zone->id +
                                            " field " + field + " updated");
                return;
            }
            if (command == "chunk_field") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] chunk_field <chunkId> <field> <value...>");
                    return;
                }
                AuthoredChunk* chunk = nullptr;
                for (AuthoredChunk& candidate :
                     MapConfigRegistry::instance().chunksMutable())
                    if (candidate.id == args[1]) { chunk = &candidate; break; }
                AuthoredChunk libraryChunk;
                bool libraryChunkSelected = false;
                if (!chunk) {
                    std::string error;
                    MimitaWorldGen::WorldGenMode profile;
                    std::vector<AuthoredChunk> library;
                    if (MimitaWorldGen::WorldGenLibrary::instance().loadMode(
                            MapConfigRegistry::instance().current().mapId,
                            profile, &error) &&
                        MimitaWorldGen::WorldGenLibrary::instance()
                            .loadChunksForMode(profile, library, &error)) {
                        for (AuthoredChunk& candidate : library)
                            if (candidate.id == args[1]) {
                                libraryChunk = candidate;
                                chunk = &libraryChunk;
                                libraryChunkSelected = true;
                                break;
                            }
                    }
                }
                if (!chunk) {
                    Terminal::instance().addLog("[MAPEDIT] chunk not found " + args[1]);
                    return;
                }
                const std::string& field = args[2];
                if (field == "name") chunk->name = args[3];
                else if (field == "geometry") chunk->geometryPath = args[3];
                else if (field == "enabled")
                    chunk->enabled = std::atoi(args[3].c_str()) != 0;
                else if (field == "dependency") {
                    if (args[3] == "add" && args.size() > 4) {
                        for (GenerationZone& zone :
                             MapConfigRegistry::instance().generationZonesMutable())
                            if (zone.enabled) zone.chunkDependencies.push_back(args[4]);
                    } else if (args[3] == "remove" && args.size() > 4) {
                        for (GenerationZone& zone :
                             MapConfigRegistry::instance().generationZonesMutable()) {
                            auto& deps = zone.chunkDependencies;
                            deps.erase(std::remove(deps.begin(), deps.end(), args[4]),
                                       deps.end());
                        }
                    }
                } else {
                    Terminal::instance().addLog("[MAPEDIT] unknown chunk field " + field);
                    return;
                }
                if (libraryChunkSelected) {
                    std::string error;
                    if (!MimitaWorldGen::WorldGenLibrary::instance().saveChunk(
                            *chunk, &error)) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] library chunk save failed: " + error);
                        return;
                    }
                } else {
                    MapConfigRegistry::instance().markChanged();
                    editor.rebuildGeometry();
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.chunk-field", chunk->id,
                    "typed chunk field edited", 0,
                    {{"chunk", chunk->id}, {"field", field}},
                    __FILE__, __LINE__, __FUNCTION__);
                Terminal::instance().addLog("[MAPEDIT] chunk " + chunk->id +
                                            " field " + field + " updated");
                return;
            }
            if (command == "prop_track") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_track <position|rotation|scale|opacity> <target_id>");
                    return;
                }
                const std::string& property = args[1];
                const std::string& targetId = args[2];
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                std::string parentKind;
                if (registry.findBlock(targetId)) parentKind = "block";
                else if (registry.findEntity(targetId)) parentKind = "entity";
                else if (registry.findAuthoredActor(targetId)) parentKind = "authored_actor";
                else if (registry.findVehicle(targetId)) parentKind = "vehicle";
                else if (registry.findGLBObjectOverride(targetId)) parentKind = "glb";
                else {
                    for (const MapAttachment& attachment : registry.attachments())
                        if (attachment.id == targetId) {
                            parentKind = "attachment";
                            break;
                        }
                }
                if (parentKind.empty()) {
                    const std::size_t slash = targetId.find('/');
                    if (slash != std::string::npos) {
                        const std::string chunkId = targetId.substr(0, slash);
                        const std::string partId = targetId.substr(slash + 1);
                        for (const AuthoredChunk& chunk : registry.chunks()) {
                            if (chunk.id != chunkId) continue;
                            for (const ChunkPart& part : chunk.parts)
                                if (part.id == partId) parentKind = "chunk_part";
                        }
                    }
                }
                if (parentKind.empty()) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_track target not found: " + targetId);
                    return;
                }
                if (property != "position" && property != "rotation" &&
                    property != "scale" && property != "opacity") {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_track unsupported property: " + property);
                    return;
                }
                if (property == "opacity" && parentKind != "block" &&
                    parentKind != "chunk_part" && parentKind != "attachment") {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_track opacity unsupported for " + parentKind);
                    return;
                }
                if (property == "scale" && parentKind != "block" &&
                    parentKind != "entity" && parentKind != "chunk_part" &&
                    parentKind != "glb" && parentKind != "attachment") {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_track scale unsupported for " + parentKind);
                    return;
                }
                MimitaCreative::PropertyTrack track;
                track.target_id = targetId;
                track.property = property;
                track.type = property == "opacity"
                    ? MimitaCreative::PropertyType::Scalar
                    : MimitaCreative::PropertyType::Vector3;
                std::string error;
                const std::string created = editor.createAuthoredChild(
                    parentKind, targetId, "property_track", {}, glm::vec3(0.0f),
                    track.toJson().dump(), error);
                if (created.empty()) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_track rejected: " + error);
                    return;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.track.created", created,
                    "general property track created on map object", 0,
                    nlohmann::json{{"attachment_id", created},
                                   {"target_id", targetId},
                                   {"parent_kind", parentKind},
                                   {"property", property},
                                   {"type", MimitaCreative::propertyTypeName(track.type)},
                                   {"revision", registry.revision()}});
                Terminal::instance().addLog("[MAPEDIT] prop_track " + created);
                return;
            }
            if (command == "prop_list") {
                const std::string filter = args.size() > 1 ? args[1] : std::string();
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                nlohmann::json tracks = nlohmann::json::array();
                for (const MapAttachment& attachment : registry.attachments()) {
                    if (attachment.type != "PropertyTrack" || attachment.value.empty())
                        continue;
                    nlohmann::json parsed = nlohmann::json::parse(
                        attachment.value, nullptr, false);
                    if (parsed.is_discarded() || !parsed.is_object()) continue;
                    if (!filter.empty() &&
                        parsed.value("target_id", std::string()) != filter)
                        continue;
                    nlohmann::json keys = nlohmann::json::array();
                    if (parsed.contains("keyframes") && parsed["keyframes"].is_array()) {
                        for (const auto& k : parsed["keyframes"]) {
                            keys.push_back({{"time_us", k.value("time_us", int64_t{0})},
                                            {"value", k.value("value", nlohmann::json())},
                                            {"interpolation", k.value("interpolation",
                                                                      std::string())}});
                        }
                    }
                    tracks.push_back({{"attachment_id", attachment.id},
                                      {"target_id", parsed.value("target_id", std::string())},
                                      {"property", parsed.value("property", std::string())},
                                      {"type", parsed.value("type", std::string())},
                                      {"keyframe_count", keys.size()},
                                      {"keyframes", keys}});
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.track.list", filter.empty() ? "all" : filter,
                    "property tracks listed", 0,
                    nlohmann::json{{"target_filter", filter},
                                   {"count", tracks.size()},
                                   {"tracks", tracks},
                                   {"revision", registry.revision()}});
                Terminal::instance().addLog(
                    "[MAPEDIT] prop_list tracks=" + std::to_string(tracks.size()));
                return;
            }
            if (command == "prop_info") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] prop_info <track_id>");
                    return;
                }
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                const MapAttachment* found = nullptr;
                for (const MapAttachment& attachment : registry.attachments())
                    if (attachment.id == args[1] &&
                        attachment.type == "PropertyTrack") {
                        found = &attachment;
                        break;
                    }
                if (!found) {
                    Terminal::instance().addLog("[MAPEDIT] prop_info not found " + args[1]);
                    return;
                }
                nlohmann::json parsed = nlohmann::json::parse(
                    found->value, nullptr, false);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.track.info", found->id,
                    "property track inspected", 0,
                    nlohmann::json{{"attachment_id", found->id},
                                   {"track", parsed.is_discarded() ? nlohmann::json()
                                                                   : parsed},
                                   {"revision", registry.revision()}});
                Terminal::instance().addLog("[MAPEDIT] prop_info " + found->id);
                return;
            }
            if (command == "prop_delete") {
                if (args.size() < 2) {
                    Terminal::instance().addLog("[MAPEDIT] prop_delete <track_id>");
                    return;
                }
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                auto& attachments = registry.attachmentsMutable();
                for (auto it = attachments.begin(); it != attachments.end(); ++it) {
                    if (it->id != args[1] || it->type != "PropertyTrack") continue;
                    nlohmann::json parsed = nlohmann::json::parse(
                        it->value, nullptr, false);
                    const std::string targetId = parsed.is_object()
                        ? parsed.value("target_id", std::string()) : std::string();
                    const std::string property = parsed.is_object()
                        ? parsed.value("property", std::string()) : std::string();
                    const std::string removedId = it->id;
                    attachments.erase(it);
                    registry.markChanged();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.property.track.deleted", removedId,
                        "property track removed from map object", 0,
                        nlohmann::json{{"attachment_id", removedId},
                                       {"target_id", targetId},
                                       {"property", property},
                                       {"revision", registry.revision()}});
                    Terminal::instance().addLog("[MAPEDIT] prop_delete " + removedId);
                    return;
                }
                Terminal::instance().addLog("[MAPEDIT] prop_delete not found " + args[1]);
                return;
            }
            if (command == "prop_key_delete" || command == "prop_key_move" ||
                command == "prop_key_interp") {
                const int need = command == "prop_key_delete" ? 3 :
                    (command == "prop_key_move" ? 4 : 4);
                if ((int)args.size() < need) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] " + command +
                        " <track_id> <time_us>" +
                        (command == "prop_key_move" ? " <to_time_us>" : " <interp>"));
                    return;
                }
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                MapAttachment* attachment = nullptr;
                for (MapAttachment& candidate : registry.attachmentsMutable())
                    if (candidate.id == args[1] &&
                        candidate.type == "PropertyTrack") attachment = &candidate;
                if (!attachment) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] property track not found: " + args[1]);
                    return;
                }
                MimitaCreative::PropertyTrack track;
                std::string error;
                nlohmann::json trackJson = nlohmann::json::parse(
                    attachment->value, nullptr, false);
                if (trackJson.is_discarded() ||
                    !MimitaCreative::PropertyTrack::fromJson(trackJson, track,
                                                              &error)) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] invalid track: " + error);
                    return;
                }
                std::int64_t timeUs = 0;
                try { timeUs = std::stoll(args[2]); }
                catch (...) {
                    Terminal::instance().addLog("[MAPEDIT] invalid time_us");
                    return;
                }
                const MimitaCreative::PropertyKeyframe* key =
                    track.findByTime(timeUs);
                if (!key) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] no keyframe at " + std::to_string(timeUs));
                    return;
                }
                const std::string keyId = key->id;
                if (command == "prop_key_delete") {
                    if (!MimitaCreative::deletePropertyKeyframe(track, keyId,
                                                                 &error)) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] key delete rejected: " + error);
                        return;
                    }
                    attachment->value = track.toJson().dump();
                    registry.markChanged();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.property.keyframe.deleted", attachment->id,
                        "property keyframe deleted", 0,
                        nlohmann::json{{"attachment_id", attachment->id},
                                       {"target_id", track.target_id},
                                       {"property", track.property},
                                       {"time_us", timeUs},
                                       {"keyframe_count", track.keyframes.size()},
                                       {"revision", registry.revision()}});
                    Terminal::instance().addLog("[MAPEDIT] prop_key_delete ok");
                    return;
                }
                if (command == "prop_key_move") {
                    std::int64_t toUs = 0;
                    try { toUs = std::stoll(args[3]); }
                    catch (...) {
                        Terminal::instance().addLog("[MAPEDIT] invalid to_time_us");
                        return;
                    }
                    if (!MimitaCreative::movePropertyKeyframe(track, keyId, toUs,
                                                               &error)) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] key move rejected: " + error);
                        return;
                    }
                    attachment->value = track.toJson().dump();
                    registry.markChanged();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.property.keyframe.moved", attachment->id,
                        "property keyframe retimed", 0,
                        nlohmann::json{{"attachment_id", attachment->id},
                                       {"target_id", track.target_id},
                                       {"property", track.property},
                                       {"from_time_us", timeUs},
                                       {"to_time_us", toUs},
                                       {"keyframe_count", track.keyframes.size()},
                                       {"revision", registry.revision()}});
                    Terminal::instance().addLog("[MAPEDIT] prop_key_move ok");
                    return;
                }
                MimitaCreative::InterpolationMode interp =
                    MimitaCreative::InterpolationMode::Linear;
                if (!MimitaCreative::parseInterpolationMode(args[3], interp)) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] unknown interpolation: " + args[3]);
                    return;
                }
                MimitaCreative::PropertyKeyframe updated = *key;
                updated.interpolation = interp;
                if (!MimitaCreative::updatePropertyKeyframe(track, keyId,
                                                             updated, &error)) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] key interp rejected: " + error);
                    return;
                }
                attachment->value = track.toJson().dump();
                registry.markChanged();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.keyframe.interp", attachment->id,
                    "property keyframe interpolation changed", 0,
                    nlohmann::json{{"attachment_id", attachment->id},
                                   {"target_id", track.target_id},
                                   {"property", track.property},
                                   {"time_us", timeUs},
                                   {"interpolation",
                                    MimitaCreative::interpolationModeName(interp)},
                                   {"revision", registry.revision()}});
                Terminal::instance().addLog("[MAPEDIT] prop_key_interp ok");
                return;
            }
            if (command == "prop_key") {
                if (args.size() < 4) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_key <attachment_id> <time_us> <value...> [interp]");
                    return;
                }
                const std::string& attachmentId = args[1];
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                MapAttachment* attachment = nullptr;
                for (MapAttachment& candidate : registry.attachmentsMutable())
                    if (candidate.id == attachmentId) attachment = &candidate;
                if (!attachment || attachment->type != "PropertyTrack") {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_key attachment not found: " + attachmentId);
                    return;
                }
                MimitaCreative::PropertyTrack track;
                std::string error;
                nlohmann::json trackJson = nlohmann::json::parse(
                    attachment->value, nullptr, false);
                if (trackJson.is_discarded() ||
                    !MimitaCreative::PropertyTrack::fromJson(trackJson, track,
                                                              &error)) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_key invalid track: " + error);
                    return;
                }
                std::int64_t timeUs = 0;
                try { timeUs = std::stoll(args[2]); }
                catch (...) {
                    Terminal::instance().addLog("[MAPEDIT] prop_key bad time_us");
                    return;
                }
                MimitaCreative::PropertyKeyframe keyframe;
                keyframe.id = "kf_" + std::to_string(timeUs);
                keyframe.time_us = timeUs;
                if (track.type == MimitaCreative::PropertyType::Scalar) {
                    try { keyframe.value = std::stof(args[3]); }
                    catch (...) {
                        Terminal::instance().addLog("[MAPEDIT] prop_key bad scalar value");
                        return;
                    }
                    keyframe.interpolation = MimitaCreative::InterpolationMode::Linear;
                    if (args.size() >= 5) {
                        MimitaCreative::parseInterpolationMode(
                            args[4], keyframe.interpolation);
                    }
                } else {
                    if (args.size() < 6) {
                        Terminal::instance().addLog(
                            "[MAPEDIT] prop_key <attachment_id> <time_us> <x> <y> <z> [interp]");
                        return;
                    }
                    try {
                        keyframe.value = nlohmann::json::array(
                            {std::stof(args[3]), std::stof(args[4]),
                             std::stof(args[5])});
                    } catch (...) {
                        Terminal::instance().addLog("[MAPEDIT] prop_key bad vector value");
                        return;
                    }
                    keyframe.interpolation = MimitaCreative::InterpolationMode::Linear;
                    if (args.size() >= 7) {
                        MimitaCreative::parseInterpolationMode(
                            args[6], keyframe.interpolation);
                    }
                }
                if (!MimitaCreative::insertPropertyKeyframe(
                        track, keyframe, true, &error)) {
                    Terminal::instance().addLog(
                        "[MAPEDIT] prop_key rejected: " + error);
                    return;
                }
                attachment->value = track.toJson().dump();
                registry.markChanged();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.keyframe", attachmentId,
                    "general property keyframe inserted", 0,
                    nlohmann::json{{"attachment_id", attachmentId},
                                   {"target_id", track.target_id},
                                   {"property", track.property},
                                   {"time_us", timeUs},
                                   {"value", keyframe.value},
                                   {"interpolation",
                                    MimitaCreative::interpolationModeName(
                                        keyframe.interpolation)},
                                   {"keyframe_count", track.keyframes.size()},
                                   {"revision", registry.revision()}});
                Terminal::instance().addLog("[MAPEDIT] prop_key ok " +
                                            std::to_string(timeUs));
                return;
            }
            if (command == "help") {
                Terminal::instance().addLog("[MAPEDIT] RMB look | LMB select/drag | Shift+click multi");
                Terminal::instance().addLog("[MAPEDIT] Ctrl+C/V/X | Ctrl+D duplicate | Del delete | Ctrl+A select all");
                Terminal::instance().addLog("[MAPEDIT] Ctrl+Z undo | Ctrl+Shift+Z redo | Ctrl+S save");
                Terminal::instance().addLog("[MAPEDIT] V vertex snap | G grid snap | F frame | Esc back");
                Terminal::instance().addLog("[MAPEDIT] mapeditor add entity <type> [id] | add block [id] | add vehicle [template] [id] | add route [id] | add cart");
                Terminal::instance().addLog("[MAPEDIT] mapeditor spawn_vehicle [id] | vehicle_wheel <index> hub <x> <y> <z> | radius <m> | width <m>");
                Terminal::instance().addLog("[MAPEDIT] select route: route_checkpoint/final/enabled <0|1> | route_radius <m>");
                Terminal::instance().addLog("[MAPEDIT] route_bonus <sec> | route_wait <ticks> | route_move <up|down> | route_validate");
                Terminal::instance().addLog("[MAPEDIT] mapeditor selectall | select_kind route | select_route | copy | paste | cut | duplicate | delete | undo | redo");
                Terminal::instance().addLog("[MAPEDIT] mapeditor set_position <x> <y> <z> | set_size <x> <y> <z> | nudge <dx> <dy> <dz>");
                Terminal::instance().addLog("[MAPEDIT] add chunk [id] | add chunk_part [box|wall|floor] | add connector [side] | preview_connections");
                Terminal::instance().addLog("[MAPEDIT] chunks: chunk_preview <chunk> | chunk_part_material <chunk/part> <material> | chunk_part_uv <chunk/part> <u> <v>");
                Terminal::instance().addLog("[MAPEDIT] selection_material <material> | selection_uv <u> <v>");
                Terminal::instance().addLog("[MAPEDIT] paths: inspect <path|id> | path <path|id> | copy_path <path|id>");
                Terminal::instance().addLog("[MAPEDIT] folders: folder [name] [parent] | folder_move <id> <parent|root> | object_move_to_folder <path|id> <folder|root> | folder_delete <id>");
                Terminal::instance().addLog("[MAPEDIT] chunks: chunk_connector_field <chunk/connector> <side|role|orientation|tag> <value>");
                Terminal::instance().addLog("[MAPEDIT] properties: click an outliner row; edit X/Y/Z fields, Enter applies");
                return;
            }
            Terminal::instance().addLog("[MAPEDIT] unknown action " + command);
        },
        "2026-10-23",
        CommandCategory::Editor
    });

    terminal.registerCommand({
        "mapeditor_camspeed", "Set the map-editor camera speed multiplier",
        "mapeditor_camspeed <multiplier>",
        [](const std::vector<std::string>& args) {
            MapEditor& editor = MapEditor::instance();
            if (args.empty()) {
                Terminal::instance().addLog("[MAPEDIT] camspeed=" +
                    std::to_string(editor.cameraSpeedMultiplier()));
                return;
            }
            try {
                editor.setCameraSpeedMultiplier(std::stof(args[0]));
                Terminal::instance().addLog("[MAPEDIT] camspeed=" +
                    std::to_string(editor.cameraSpeedMultiplier()));
            } catch (const std::exception&) {
                Terminal::instance().addLog("[MAPEDIT] invalid multiplier " + args[0]);
            }
        },
        "2026-10-25",
        CommandCategory::Editor
    });

    terminal.registerCommand({
        "mapeditor_freeze", "Freeze or unfreeze the world while the map editor is active",
        "mapeditor_freeze <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(std::string("[MAPEDIT] freeze=") +
                    (MapEditor::instance().freezeWorld() ? "1" : "0"));
                return;
            }
            MapEditor::instance().setFreezeWorld(args[0] != "0");
        },
        "2026-10-23",
        CommandCategory::Editor
    });

    terminal.registerCommand({
        "mapeditor_gizmo", "Inspect or configure the shared map editor transform gizmo",
        "mapeditor_gizmo <tool 1-4|snap grid|surface|vertex|scale|angle <0|1>|scale_step <m>|angle_step <deg>|state>",
        [](const std::vector<std::string>& args) {
            MapEditor& editor = MapEditor::instance();
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[MAPEDIT] gizmo " + editor.mapToolState());
                return;
            }
            const std::string& action = args[0];
            if (action == "tool" && args.size() >= 2) {
                editor.setMapTool(std::atoi(args[1].c_str()));
            } else if (action == "snap" && args.size() >= 3) {
                const bool on = args[2] != "0";
                if (args[1] == "grid") editor.setSnapEnabled(on);
                else if (args[1] == "surface") editor.setSurfaceSnapEnabled(on);
                else if (args[1] == "vertex") editor.setVertexSnapEnabled(on);
                else if (args[1] == "scale") editor.setScaleSnapEnabled(on);
                else if (args[1] == "angle") editor.setAngleSnapEnabled(on);
                else Terminal::instance().addLog(
                    "[MAPEDIT] gizmo snap expects grid|surface|vertex|scale|angle");
            } else if (action == "scale_step" && args.size() >= 2) {
                editor.setScaleSnapIncrement(std::stof(args[1]));
            } else if (action == "angle_step" && args.size() >= 2) {
                editor.setAngleSnapDegrees(std::stof(args[1]));
            } else if (action == "grid" && args.size() >= 2) {
                editor.setGridVisible(args[1] != "0");
            } else if (action == "state") {
                const nlohmann::json state = nlohmann::json::parse(
                    editor.mapToolState(), nullptr, false);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.gizmo.state", editor.mapId(),
                    "map editor gizmo state snapshot", 0, state,
                    __FILE__, __LINE__, __FUNCTION__);
                Terminal::instance().addLog(
                    "[MAPEDIT] gizmo " + editor.mapToolState());
            } else {
                Terminal::instance().addLog(
                    "[MAPEDIT] mapeditor_gizmo <tool|snap|scale_step|angle_step|state>");
            }
        },
        "2026-12-17",
        CommandCategory::Editor
    });

    terminal.registerCommand({
        "mapeditor_create",
        "Create a native starter map project and enter the map editor",
        "mapeditor_create <project-id> [title]",
        [](const std::vector<std::string>& args) {
            std::vector<std::string> forwarded{"create"};
            forwarded.insert(forwarded.end(), args.begin(), args.end());
            creatorCreateCommand(forwarded);
        },
        "2026-11-19",
        CommandCategory::Editor
    });

    terminal.registerCommand({
        "creator_template",
        "Create a project from a named data-only template",
        "creator_template <project-id> [template-id]",
        [](const std::vector<std::string>& args) {
            creatorTemplateCommand(args);
        },
        "2026-12-10",
        CommandCategory::Editor
    });

    terminal.registerCommand({
        "agent.project.create",
        "Agent parity alias: create a project from a template",
        "agent.project.create <project-id> [template-id]",
        [](const std::vector<std::string>& args) {
            creatorTemplateCommand(args);
        },
        "2026-12-10",
        CommandCategory::Debug
    });

    terminal.registerCommand({
        "mapeditor_clone",
        "Clone a native world project and enter the map editor",
        "mapeditor_clone <source-project-id> <project-id> [title]",
        [](const std::vector<std::string>& args) {
            std::vector<std::string> forwarded{"clone"};
            forwarded.insert(forwarded.end(), args.begin(), args.end());
            creatorCloneCommand(forwarded);
        },
        "2026-11-19",
        CommandCategory::Editor
    });
}

// Behavior rule R-OVERLAY-VISIBILITY-01 / issue-848a5ba01470
// 2026-10-23
// 2026-11-28T21:45Z M1 build revision: force the animation editor shell into a
// fresh whole-game revision after generation 835 no-op'd without compiling it.
// R-MAP-EDITOR-SCRIPT-01: open child scripts and expose their source file.
#include "physics/collision-primitives.h"
#include "network/server-listen-state.h"
#include "physics/physics-body-types.h"
#include "entities/player-geometry.h"
#include "entities/actor-body.h"
#include "video/video-presentation.h"
#include "mapeditor/map-editor.h"
#include "utils/sort-by.h"
#include "world/texture-store.h"
#include "npc/npc.h"
#include "npc/npc-behavior.h"
#include "npc/npc-template-runtime.h"
#include "game/resident-state-module.h"
#include "game/state-bridge-module.h"
#include "game/window-bridge-module.h"
#include "host/abi/state-capability.h"
#include "debug/structured-log.h"
#include "mapeditor/map-editor-projects.h"
#include "mapeditor/map-editor-config.h"
#include "mapeditor/animation-curve.h"
#include "mapeditor/property-animation-overlay.h"
#include "camera-projection.h"
#include "editor/gizmo-math.h"
#include "editor/authored-physics-preview.h"
#include "gui/gui-coord.h"
#include "gui/ui-input-ownership.h"
#include "gui/gui-text-focus.h"
#include "luau/luau-app-ui.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <chrono>
#include <functional>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <new>
#include <process.h>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "camera.h"
#include "config.h"
#include "debug/debug-visuals.h"
#include "debug/entity-visibility.h"
#include "debug/crash-handler.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "avatar/avatar-editor-helpers.h"
#include "entities/player-avatar-animations.h"
#include "entities/actor-part-transforms.h"
#include "entities/animation-clip-sampling.h"
#include "entities/animation-overrides.h"
#include "entities/animation-procedural.h"
#include "combat/weapon-pose.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-model-cache.h"
#include "config/material-config.h"
#include "gamemode/match-roles.h"
#include "entities/animation-rotation.h"
#include "creative/creative-property.h"
#include "physics/physical-entity.h"
#include "game/game-state.h"
#include "game/resident-state-module.h"
#include "rpg/rpg-profile-store.h"
#include "gamemode/map-config.h"
#include "gui/gui-layout.h"
#include "gui/gui-main.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/pause-menu.h"
#include "gui/ui-system.h"
#include "gui/menus/menu-avatar-preview.h"
#include "avatar/avatar.h"
#include "render/render-player.h"
#include "hot-reload/module-host.h"
#include "input/mouse-lock.h"
#include "input/input-router.h"
#include "game/window-bridge-module.h"
#include "modules/api/map-editor-api.h"
#include "luau/luau-code-editor.h"
#include "map/map-authored-geometry.h"
#include "map/map-boolean-geometry.h"
#include "map/map-loader-collision.h"
#include "network/multiplayer-context.h"
#include "network/server-gamemode.h"
#include "network/server.h"
#include "physics/movement/physics-collision.h"
#include "physics/ray-utils.h"
#include "procedural/infinite-world-runtime.h"
#include "render/environment-runtime.h"
#include "renderer/renderer.h"
#include "terminal/terminal-state.h"
#include "vehicles/vehicle-config.h"
#include "vehicles/vehicle-system.h"
#include "world/streamed-world-layer.h"
#include "world/world-gltf-loader.h"
#include "worldgen/worldgen-library.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "world/world-render.h"
#include "worldproject/world-project-store.h"
#include "worldproject/world-project-sha256.h"

extern Renderer* gRenderer;
using namespace ActorParts;

namespace {

constexpr float kVertexSnapRadius = 0.85f;
constexpr float kOutlinerHeaderHeight = 68.0f;
constexpr float kOutlinerListGap = 8.0f;
constexpr size_t kMaxHistory = 60;

// R-ANIM-EDITOR-TARGET-01: transient picker and placed-rig preview state.
struct RigPickerState {
    bool open = false;
    std::string avatar;
    std::string preset;
    UIScrollState scroll;
    std::string targetActor;
    bool targetReady = false;
    std::string targetAvatar;
    std::size_t clipPage = 0;
    std::string lastClip;
};
RigPickerState sRigPicker;
// R-MAP-EDITOR-AUTHORED-ACTOR-01: session overrides for editor settings.
int sAutoRevealOverride = -1;
float sGizmoScaleOverride = 0.0f;
bool sEditorSettingsOpen = false;
bool sRevealSelectionPending = false;
bool autoRevealSelection()
{
    return sAutoRevealOverride < 0 ? MapEditorConfig::instance().data().autoRevealSelection
                                   : sAutoRevealOverride != 0;
}
float editorGizmoScale()
{
    return sGizmoScaleOverride > 0.0f ? sGizmoScaleOverride
                                     : MapEditorConfig::instance().data().gizmoScale;
}
struct ActorLimbPickBounds
{
    std::string actorId, attachmentId;
    glm::mat4 world;
    glm::vec3 min, max;
};
std::vector<ActorLimbPickBounds> sActorLimbPickBounds;
std::unordered_map<std::string, UITextInputState> gActorFieldInputs;
std::unordered_map<std::string, std::string> gActorFieldValues;

UITextInputState& actorFieldInput(const std::string& id)
{
    return gActorFieldInputs[id];
}

std::string placedRigAvatar(const AuthoredActor& actor)
{
    if (!actor.avatar.empty()) return actor.avatar;
    for (const NpcPreset& preset : MapConfigRegistry::instance().npcPresets())
        if (preset.id == actor.presetId && !preset.appearance.empty())
            return preset.appearance;
    return AvatarSystem::instance().currentName();
}

float screenWidth();
float screenHeight();

// R-CODE-EXPLORER-OUTPUT-01: virtual project folders share the existing outliner.
enum class ProjectRowKind { Project, Service, Section, Script };
struct ProjectRow {
    ProjectRowKind kind;
    std::string key;
    std::string label;
    int depth;
    bool expandable;
};
std::string explorerHead;
std::vector<MimitaWorldProject::WorldProjectScriptDocument> explorerScripts;
double explorerNextRefresh = 0.0;
double explorerLastClick = -1.0;
std::string explorerLastScript;
// R-CODE-EXPLORER-SELECTION-01: project rows have no world transform.
std::vector<ProjectRow> explorerSelection;
std::string explorerAnchor;
std::string explorerHover;
std::string projectRowIdentity(const ProjectRow& row)
{
    return std::to_string(static_cast<int>(row.kind)) + ":" + row.key;
}
bool projectRowSelected(const ProjectRow& row)
{
    const std::string id = projectRowIdentity(row);
    return std::any_of(explorerSelection.begin(), explorerSelection.end(),
        [&](const ProjectRow& selected) { return projectRowIdentity(selected) == id; });
}
double attachmentLastClick = -1.0;
std::string attachmentLastClickedId;
bool explorerMenu = false;
glm::vec2 explorerMenuPos{};

bool explorerIsOpen(const std::string& key)
{
    return MapEditor::instance().explorerSectionOpen(key);
}

// R-EDITOR-SCRIPT-FILE-01: select the editable file in the OS file manager.
bool revealScriptFile(const std::filesystem::path& file)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec)) return false;
#if defined(_WIN32)
    const std::wstring args = L"/select,\"" + file.wstring() + L"\"";
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", L"explorer.exe",
                                          args.c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    return false;
#endif
}

std::vector<ProjectRow> projectExplorerRows(bool& showWorld)
{
    showWorld = true;
    const std::string project = currentWorldProjectId();
    if (project.empty()) return {};
    const double now = glfwGetTime();
    MapEditor& editor = MapEditor::instance();
    if (project != editor.explorerProjectId()) {
        editor.setExplorerProjectId(project);
        explorerHead.clear();
        explorerScripts.clear();
        editor.clearExplorerExpanded();
        explorerSelection.clear();
        explorerAnchor.clear();
        explorerNextRefresh = 0;
        explorerMenu = false;
    }
    if (now >= explorerNextRefresh) {
        explorerNextRefresh = now + 1.0;
        MimitaWorldProject::WorldProjectManifest manifest;
        auto& store = MimitaWorldProject::WorldProjectStore::instance();
        if (store.readManifest(project, manifest, nullptr) && manifest.head != explorerHead) {
            std::vector<MimitaWorldProject::WorldProjectScriptDocument> scripts;
            if (store.readWorkingScripts(project, scripts, nullptr)) {
                explorerScripts = std::move(scripts);
                explorerHead = manifest.head;
            }
        }
    }
    std::vector<ProjectRow> rows;
    rows.push_back({ProjectRowKind::Project, "project", project + ".mproj", 0, true});
    if (!explorerIsOpen("project")) { showWorld = false; return rows; }
    rows.push_back({ProjectRowKind::Service, "server", "ServerScriptService", 1, true});
    if (explorerIsOpen("server")) {
        for (const auto& script : explorerScripts)
            if (script.context == "server")
                rows.push_back({ProjectRowKind::Script, script.scriptId, script.scriptId, 2, false});
    }
    for (const char* section : {"2D", "Audio", "Code", "Video", "3D"}) {
        const std::string key = section;
        rows.push_back({ProjectRowKind::Section, section, section, 1,
                        key == "3D" || key == "Code"});
        if (key == "Code" && explorerIsOpen("Code"))
            for (const auto& script : explorerScripts)
                if (script.context != "server")
                    rows.push_back({ProjectRowKind::Script, script.scriptId,
                                    script.scriptId + " (" + script.context + ")", 2, false});
    }
    showWorld = explorerIsOpen("3D");
    return rows;
}

int projectExplorerRowAt(double x, double y, float scrollY)
{
    const auto& cfg = MapEditorConfig::instance().data();
    const float left = screenWidth() - cfg.outlinerWidth;
    const float top = cfg.outlinerTop + kOutlinerHeaderHeight;
    const float height = std::max(40.0f, screenHeight() - cfg.outlinerTop -
        cfg.outlinerBottomPadding - kOutlinerHeaderHeight - cfg.propertiesHeight - kOutlinerListGap);
    if (x < left + 4 || x > left + cfg.outlinerWidth - 12 || y < top || y > top + height)
        return -1;
    bool showWorld;
    const auto rows = projectExplorerRows(showWorld);
    const int row = (int)std::floor((y - top + scrollY) / cfg.rowHeight);
    return row >= 0 && row < (int)rows.size() ? row : -1;
}

std::string activeMapId();

void emitEditorOperation(const char* event, const std::string& mapId,
                         const char* reason,
                         std::chrono::steady_clock::time_point started,
                         nlohmann::json fields)
{
    fields["map_id"] = mapId;
    fields["duration_ms"] = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        event, mapId, reason, 0, fields,
        __FILE__, __LINE__, __FUNCTION__);
}

void emitEditorInput(const char* event, const char* reason,
                     nlohmann::json fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        event, activeMapId(), reason, 0, fields,
        __FILE__, __LINE__, __FUNCTION__);
}

std::string activeMapId()
{
    // An opened creator project owns the editor identity. Without this the
    // registry would reload the previous GLB map and silently discard the
    // project working document.
    const std::string projectId = currentWorldProjectId();
    if (!projectId.empty()) return projectId;
    const std::string& serverMap = MimitaNet::serverGamemodeState().mapId;
    if (!serverMap.empty()) return serverMap;
    if (!ACTIVE_MAP_PATH.empty())
        return mapIdFromAssetPath(ACTIVE_MAP_PATH);
    return "zombietower1";
}

bool saveGenerationZoneProfile(const std::string& mapId,
                              const glm::vec3* origin,
                              const glm::vec3* cellSize,
                              const glm::ivec3* streamRadius,
                              const glm::ivec3* repeatAxes)
{
    auto& library = MimitaWorldGen::WorldGenLibrary::instance();
    MimitaWorldGen::WorldGenMode profile;
    std::string error;
    if (!library.loadMode(mapId, profile, &error))
        return false;
    profile.id = mapId;
    if (origin) profile.grid.origin = *origin;
    if (cellSize) profile.grid.cellSize = *cellSize;
    if (streamRadius) profile.grid.streamRadius = *streamRadius;
    if (repeatAxes) profile.grid.repeatAxes = *repeatAxes;
    return library.saveMode(profile, &error);
}

void syncGenerationZoneProfile(const MapObjectiveConfig& map)
{
    for (const GenerationZone& zone : map.generationZones) {
        if (!zone.enabled || zone.modeId != "connected_world") continue;
        saveGenerationZoneProfile(map.mapId, &zone.origin, &zone.cellSize,
                                  &zone.streamRadius, &zone.repeatAxes);
        return;
    }
}

nlohmann::json editorSceneFields(const std::string& projectId,
                                 const std::string& mapId,
                                 const char* reason)
{
    const MapObjectiveConfig& config = MapConfigRegistry::instance().current();
    size_t enabledBlocks = 0;
    for (const AuthoredBlock& block : config.blocks)
        if (block.enabled) ++enabledBlocks;
    size_t enabledChunks = 0;
    size_t emptyChunks = 0;
    size_t chunkParts = 0;
    for (const AuthoredChunk& chunk : config.chunks) {
        if (chunk.parts.empty()) ++emptyChunks;
        chunkParts += chunk.parts.size();
        if (chunk.enabled && chunk.visible) ++enabledChunks;
    }
    uint64_t renderRevision = 0;
    uint64_t collisionTriangles = 0;
    if (mimita::game::worldPtr()) {
        renderRevision = mimita::game::worldPtr()->render().renderRevision;
        collisionTriangles = mimita::game::worldPtr()->collision().collisionMesh.triangles.size();
    }
    return nlohmann::json{
        {"project_id", projectId}, {"map_id", mapId},
        {"reason", reason},
        {"block_count", config.blocks.size()},
        {"rendered_block_count", enabledBlocks},
        {"chunk_count", config.chunks.size()},
        {"rendered_chunk_count", enabledChunks},
        {"empty_chunk_count", emptyChunks},
        {"chunk_part_count", chunkParts},
        {"hidden_count", config.blocks.size() - enabledBlocks +
                         (config.chunks.size() - enabledChunks)},
        {"render_revision", renderRevision},
        {"collision_triangles", collisionTriangles},
        {"revision", MapConfigRegistry::instance().revision()},
        {"result", "applied"}};
}

void logEditorScene(const std::string& projectId, const std::string& mapId,
                    const char* reason)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.scene.applied", mapId,
        "authored blocks and chunks applied to the editor world", 0,
        editorSceneFields(projectId, mapId, reason),
        __FILE__, __LINE__, __FUNCTION__);
}

MapConfigRegistry& registry()
{
    static std::string loaded;
    auto& reg = MapConfigRegistry::instance();
    const std::string mapId = activeMapId();
    // Do not reload a map that is already active: editor-local authoring and
    // worldchunk/worldedit commands may hold unsaved in-memory changes.
    if (reg.mapId() != mapId) {
        reg.load(mapId);
        loaded = mapId;
    } else if (loaded != mapId) {
        loaded = mapId;
    }
    return reg;
}

glm::mat4 blockTransform(const AuthoredBlock& block)
{
    const glm::mat4 translate = glm::translate(glm::mat4(1.0f), block.position);
    const glm::mat4 rotateZ = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.z), glm::vec3(0, 0, 1));
    const glm::mat4 rotateY = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.y), glm::vec3(0, 1, 0));
    const glm::mat4 rotateX = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.x), glm::vec3(1, 0, 0));
    const glm::mat4 scale = glm::scale(glm::mat4(1.0f), block.size);
    return translate * rotateZ * rotateY * rotateX * scale;
}

float screenWidth()
{
    return gRenderer ? (float)(videoStretchesWholeFrame()
        ? gRenderer->sceneWidth : gRenderer->width) : uiScreenW();
}

float screenHeight()
{
    return gRenderer ? (float)(videoStretchesWholeFrame()
        ? gRenderer->sceneHeight : gRenderer->height) : uiScreenH();
}

glm::vec2 cursorScreen(GLFWwindow* window, double mouseX, double mouseY)
{
    int winW = 1;
    int winH = 1;
    mimita::game::hostWindowSize(winW, winH);
    const float w = screenWidth();
    const float h = screenHeight();
    return {
        (float)mouseX * w / (float)std::max(1, winW),
        (float)mouseY * h / (float)std::max(1, winH)
    };
}

// R-GUI-SCROLL-OWNERSHIP-01 / popup fit: one clamped geometry owner for the
// object context menu and its Add Object submenu, shared by input and render.
UIRect contextMenuScreenRect(const glm::vec2& pos, float viewW, float viewH)
{
    const float w = std::min(210.0f, std::max(60.0f, viewW - 16.0f));
    const float h = std::min(178.0f, std::max(40.0f, viewH - 16.0f));
    return {
        std::clamp(pos.x, 8.0f, std::max(8.0f, viewW - w - 8.0f)),
        std::clamp(pos.y, 8.0f, std::max(8.0f, viewH - h - 8.0f)),
        w, h
    };
}

UIRect addObjectMenuScreenRect(const glm::vec2& pos, float viewW, float viewH)
{
    const UIRect ctx = contextMenuScreenRect(pos, viewW, viewH);
    const float subW = std::min(300.0f, std::max(80.0f, viewW - 16.0f));
    const float subH = std::min(388.0f, std::max(80.0f, viewH - 16.0f));
    float sx = ctx.x + ctx.w;
    if (sx + subW > viewW - 8.0f && ctx.x - subW >= 8.0f)
        sx = ctx.x - subW;
    sx = std::clamp(sx, 8.0f, std::max(8.0f, viewW - subW - 8.0f));
    const float sy = std::clamp(ctx.y, 8.0f, std::max(8.0f, viewH - subH - 8.0f));
    return {sx, sy, subW, subH};
}

bool screenPointInRect(const UIRect& r, const glm::vec2& p)
{
    return r.w > 0.0f && r.h > 0.0f && p.x >= r.x && p.x <= r.x + r.w &&
           p.y >= r.y && p.y <= r.y + r.h;
}

bool isNumberChar(unsigned int codepoint)
{
    return (codepoint >= '0' && codepoint <= '9') || codepoint == '.' ||
           codepoint == '-' || codepoint == '+';
}

float pointSegmentDistance(float px, float py, float ax, float ay, float bx, float by)
{
    const float vx = bx - ax;
    const float vy = by - ay;
    const float wx = px - ax;
    const float wy = py - ay;
    const float len2 = vx * vx + vy * vy;
    float t = len2 > 1e-6f ? (wx * vx + wy * vy) / len2 : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    const float dx = px - (ax + vx * t);
    const float dy = py - (ay + vy * t);
    return std::sqrt(dx * dx + dy * dy);
}

glm::vec3 rayAxisPoint(const glm::vec3& rayOrigin, const glm::vec3& rayDir,
                       const glm::vec3& axisOrigin, const glm::vec3& axisDir)
{
    const glm::vec3 w0 = axisOrigin - rayOrigin;
    const float a = glm::dot(rayDir, rayDir);
    const float b = glm::dot(rayDir, axisDir);
    const float c = glm::dot(axisDir, axisDir);
    const float d = glm::dot(rayDir, w0);
    const float e = glm::dot(axisDir, w0);
    const float denom = a * c - b * b;
    if (std::abs(denom) < 1e-6f) return axisOrigin;
    const float tAxis = (a * e - b * d) / denom;
    return axisOrigin + axisDir * tAxis;
}

// R-OVERLAY-VISIBILITY-01: offset coincident wire edges toward the camera
// without changing their screen projection or disabling scene depth.
void drawEditorLine(const Camera& camera, glm::vec3 a, glm::vec3 b,
                    glm::vec4 color)
{
    const auto bias = [&](glm::vec3 point) {
        const glm::vec3 toward = camera.pos - point;
        const float distance = glm::length(toward);
        if (distance <= 0.0001f) return point;
        return point + toward * (std::clamp(distance * 0.002f, 0.002f, 0.05f) / distance);
    };
    DebugVis::drawDiagnosticLine(camera, bias(a), bias(b), color);
}

void drawOrientedBox(const Camera& camera, const glm::vec3& center,
                     const glm::vec3& size, const glm::vec3& rotationEuler,
                     const glm::vec4& color)
{
    AuthoredBlock block;
    block.position = center;
    block.size = size;
    block.rotationEuler = rotationEuler;
    const glm::mat4 transform = blockTransform(block);
    glm::vec3 corners[8];
    for (int i = 0; i < 8; ++i) {
        const glm::vec3 local(
            (i & 1) ? 0.5f : -0.5f,
            (i & 2) ? 0.5f : -0.5f,
            (i & 4) ? 0.5f : -0.5f);
        corners[i] = glm::vec3(transform * glm::vec4(local, 1.0f));
    }
    static const int edges[12][2] = {
        {0,1},{1,3},{3,2},{2,0},
        {4,5},{5,7},{7,6},{6,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    for (const auto& edge : edges)
        drawEditorLine(camera, corners[edge[0]], corners[edge[1]], color);
}

// Editor overlays are independent of the legacy debug-visual master.
void drawEditorWireBox(const Camera& camera, glm::vec3 center,
                       glm::vec3 half, glm::vec4 color)
{
    drawOrientedBox(camera, center, half * 2.0f, glm::vec3(0.0f), color);
}

void drawEditorPointCross(const Camera& camera, glm::vec3 p, float size,
                          glm::vec4 color)
{
    for (int axis = 0; axis < 3; ++axis) {
        glm::vec3 delta(0.0f);
        delta[axis] = size;
        drawEditorLine(camera, p - delta, p + delta, color);
    }
}

} // namespace

namespace DebugVis { void flushDiagnosticLines(const Camera& camera); }

MapEditor& MapEditor::instance()
{
    // R-MAP-EDITOR-SESSION-01 / issue-d73c3dfb4d78: the whole editor session
    // (active state, selection, undo/redo, clipboard, camera speed, overlays,
    // animation draft, explorer state) lives in the host's resident opaque
    // object store so a whole-game generation swap keeps it alive. A
    // layout-incompatible generation rejects the old object and uses a fresh
    // local editor instead of misreading resident memory.
    static MapEditor* sResident = nullptr;
    if (sResident) return *sResident;
    bool created = false;
    constexpr std::uint64_t kResidentSchema = 2;
    void* storage = mimita::game::ensureResidentObject(
        mimita::host::StateObjectId::MapEditor,
        sizeof(MapEditor), alignof(MapEditor), &created);
    if (storage) {
        auto* resident = static_cast<MapEditor*>(storage);
        if (created) new (resident) MapEditor();
        if (resident->mResidentSchema != kResidentSchema) {
            static bool sMismatchLogged = false;
            if (!sMismatchLogged) {
                sMismatchLogged = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.session.rejected", "map-editor",
                    "resident editor session layout mismatch; using fresh editor",
                    0, nlohmann::json{{"expected_schema", kResidentSchema},
                                      {"found_schema", resident->mResidentSchema}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        } else {
            sResident = resident;
            if (!created)
                resident->reattachResidentPresentation();
            if (!created) {
                // R-MAP-EDITOR-SESSION-01: transient gesture/UI state must not
                // survive a swap as a stuck drag or open popup; durable drafts
                // and search text/scroll/expansion stay intact.
                resident->mDrag = DragState{};
                resident->mClick = ClickCandidate{};
                resident->mBoxSelecting = false;
                resident->mOutlinerDragPending = false;
                resident->mOutlinerDragging = false;
                resident->mContextMenuOpen = false;
                resident->mAddObjectMenuOpen = false;
                resident->mAddObjectSearchFocused = false;
                resident->mAddObjectHoverTicks = 0;
                resident->mAddObjectHoverActive = false;
                resident->mAddObjectSearch.focused = false;
                resident->mMaterialPickerOpen = false;
                resident->mChunkPreviewValid = false;
                resident->mHoverValid = false;
                resident->mHoverAxis = -1;
                resident->mHoverHandle = -1;
                resident->mHoverHandleValid = false;
                resident->mLooking = false;
                resident->mLeftPrev = false;
                resident->mRightPrev = false;
                resident->mOutlinerSearchFocused = false;
                resident->mOutlinerSearch.focused = false;
                resident->mPropertyName.focused = false;
                for (UITextInputState& field : resident->mPropertyPosition)
                    field.focused = false;
                for (UITextInputState& field : resident->mPropertySize)
                    field.focused = false;
                for (UITextInputState& field : resident->mPropertyRotation)
                    field.focused = false;
                for (UITextInputState& field : resident->mPropertyScale)
                    field.focused = false;
                for (UITextInputState& field : resident->mPropertyUvScale)
                    field.focused = false;
                resident->mPropertyMaterial.focused = false;
                resident->mEnvironmentSkyboxFolder.focused = false;
                if (MapConfigRegistry::residentRejected()) {
                    resident->mUndo.clear();
                    resident->mRedo.clear();
                    resident->mUndoLabels.clear();
                    resident->mRedoLabels.clear();
                    resident->mClipboard.clear();
                    resident->mSelection.clear();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.session.history-cleared", "map-editor",
                        "map registry layout changed; incompatible undo/selection cleared",
                        0, nlohmann::json{{"undo_cleared", true},
                                          {"selection_cleared", true}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
            // Revalidate restored selection against the resident map/world so
            // a stale or hand-edited reference cannot drive later edits.
            if (!created && !resident->mSelection.empty()) {
                std::vector<EditorObjectRef> kept;
                kept.reserve(resident->mSelection.size());
                for (const EditorObjectRef& ref : resident->mSelection)
                    if (resident->editorObjectRefAvailable(ref))
                        kept.push_back(ref);
                if (kept.size() != resident->mSelection.size()) {
                    const std::size_t removed =
                        resident->mSelection.size() - kept.size();
                    resident->mSelection = std::move(kept);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.session.selection-pruned", "map-editor",
                        "invalid selected object references removed on session attach",
                        0,
                        nlohmann::json{{"removed", removed},
                                       {"remaining",
                                        resident->mSelection.size()}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
            static bool sSessionLogged = false;
            if (!sSessionLogged) {
                sSessionLogged = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    created ? "map-editor.session.created"
                            : "map-editor.session.attached",
                    "map-editor",
                    created ? "new resident editor session object created"
                            : "existing editor session object attached after generation swap",
                    0,
                    nlohmann::json{{"schema", kResidentSchema},
                                   {"active", resident->mActive},
                                   {"freeze_world", resident->mFreezeWorld},
                                   {"selection_count", resident->mSelection.size()},
                                   {"undo_count", resident->mUndo.size()},
                                   {"redo_count", resident->mRedo.size()},
                                   {"animation_open", resident->mAnimationOpen},
                                   {"explorer_project",
                                    resident->mExplorerProjectId},
                                   {"explorer_sections",
                                    resident->mExplorerExpanded.size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            return *sResident;
        }
    }
    static MapEditor fallback;
    return fallback;
}

// M2 editable clip state. Defined here so every MapEditor method in this TU
// sees the complete type; map-editor.h only forward-declares it.
struct MapEditor::AnimationEditState {
    AnimationClipOverride draft;
    bool loaded = false;
    bool dirty = false;
    int partIndex = 0;
    int newKeyInterp = static_cast<int>(AnimInterp::Linear);
    std::vector<AnimationClipOverride> undo;
    std::vector<AnimationClipOverride> redo;
    std::string status;

    // Slice 9 transport + Slice 10 auto-key state.
    bool transportPaused = false;
    float transportSpeed = 1.0f;
    bool autoKey = true;
    // R-ANIM-EDITOR-CLIP-01: standalone clip draft state, separate from base
    // clip overrides so new clips can be saved/reopened/played.
    bool standalone = false;
    std::string standaloneClipId;
    AnimClip standaloneClip;
    // R-ANIM-EDITOR-TIMELINE-01: timeline playhead/key drag state.
    bool timelineScrubbing = false;
    bool timelineDraggingKey = false;
    bool timelineKeyModified = false;
    int timelineDragKeyTick = -1;
    int timelineDragStartTick = -1;
    // R-ANIM-EDITOR-TIMELINE-01: per-key selection and marker focus.
    int selectedKeyTick = -1;
    std::string selectedMarker;
    // AnimationEditState: clip override draft plus editor transport state.
    // M3 procedural profile draft for live tuning.
    AnimationProceduralProfile procDraft;
    bool procLoaded = false;
    bool procDirty = false;
    bool procOpen = false;

    // M4 weapon pose draft for live tuning.
    WeaponPoseDef weaponPoseDraft;
    bool weaponPoseLoaded = false;
    std::string weaponPoseId;
    // 0=windup, 1=active, 2=recovery, 3=return
    int weaponPosePhase = 0;

    // Attack timeline draft (phases + active spheres).
    int attackSphereIndex = 0;
    // Viewport part gizmo gesture. One undo snapshot is taken at gesture start.
    bool gizmoDragging = false;
    int gizmoAxis = -1;
    glm::vec3 gizmoAxisWorld{0.0f};
    glm::vec3 gizmoStartPoint{0.0f};
    glm::vec2 gizmoStartCursor{0.0f};
    glm::vec3 gizmoStartTranslation{0.0f};
    glm::vec3 gizmoStartEuler{0.0f};
    glm::vec3 gizmoStartScale{1.0f};
    bool gizmoMoved = false;
};

void MapEditor::reattachResidentPresentation()
{
    // Registry preview pointers are generation-local; rebind them to the
    // resident draft objects after a swap so previews stay live.
    // The generation-local picker is reset on a DLL swap. Reattach the
    // preview to the selected placed actor when possible.
    if (mAnimationTargetPreview && mAnimationOpen && mSelection.size() == 1 &&
        mSelection.front().kind == EditorObjectKind::AuthoredActor) {
        sRigPicker.targetActor = mSelection.front().id;
        sRigPicker.targetReady = false;
    }
    if (!mAnimationEdit) return;
    if (mAnimationEdit->loaded)
        AnimationOverrideRegistry::instance().setPreview(&mAnimationEdit->draft);
    if (mAnimationEdit->procOpen && mAnimationEdit->procLoaded)
        AnimationProceduralConfig::instance().setPreview(
            &mAnimationEdit->procDraft);
    if (mAnimationEdit->weaponPoseLoaded)
        WeaponPoseCatalog::instance().setPreview(
            &mAnimationEdit->weaponPoseDraft);
}

MapEditor::~MapEditor()
{
    AnimationOverrideRegistry::instance().setPreview(nullptr);
    AnimationProceduralConfig::instance().setPreview(nullptr);
}

bool MapEditor::setActive(bool enabled)
{
    if (enabled == mActive) return true;
    if (enabled && mPlaytest.valid) return returnFromPlayTest(true);
    if (enabled) {
        if (GAME_STATE != GAME_PLAYING) {
            notify("enter a game before using the map editor");
            return false;
        }
        if (!mimita::game::worldPtr() || !WORLD_LOADED) {
            notify("world is not loaded");
            return false;
        }
        mActive = true;
        mFreezeWorld = true;
        const MapEditorConfigData& editorDefaults =
            MapEditorConfig::instance().data();
        mGridSnap = editorDefaults.snapEnabled;
        mSnapGrid = std::max(0.001f, editorDefaults.snapIncrementM);
        mGridVisible = editorDefaults.gridVisible;
        mSurfaceSnap = editorDefaults.surfaceSnapEnabled;
        mVertexSnap = editorDefaults.vertexSnapEnabled;
        mScaleSnap = editorDefaults.scaleSnapEnabled;
        mScaleSnapGrid = std::max(0.01f, editorDefaults.scaleSnapIncrementM);
        mAngleSnap = editorDefaults.angleSnapEnabled;
        mAngleSnapDegrees = std::max(1.0f, editorDefaults.angleSnapDegrees);
        mMapTool = MapEditorTool::Select;
        mHoverHandle = -1;
        mHoverHandleValid = false;
        mVertexTargetValid = false;
        mHasSourceVertex = false;
        mCursorStateNameValue = "default";
        mPrevFreecam = FREECAM_ENABLED;
        FREECAM_ENABLED = true;
        DebugVis::setMasterEnabled(true);
        DebugConfig::DEBUG_RENDER = true;
        THE_CAMERA.firstMouse = true;
        mPrevMouseLock = MouseLock::locked();
        MouseLock::set(nullptr, false);
        mimita::game::hostSetCursorMode(0);
        registry();
        notify("enabled map=" + mapId() + " objects=" +
               std::to_string(registry().current().entities.size()) + "/" +
               std::to_string(registry().current().blocks.size()) + "/" +
               std::to_string(registry().current().payload.route.size()));
        return true;
    }

    endDrag(false);
    if (dirty()) autosave();
    flushCollisionNow();
    removeChunkPreview();
    mActive = false;
    mLooking = false;
    mHoverValid = false;
    mHoverAxis = -1;
    FREECAM_ENABLED = mPrevFreecam;
    MouseLock::set(nullptr, mPrevMouseLock);
    mimita::game::hostSetCursorMode(0);
    THE_CAMERA.firstMouse = true;
    notify("disabled; unsaved changes remain in memory");
    return true;
}

void MapEditor::toggle()
{
    setActive(!mActive);
}

void MapEditor::setFreezeWorld(bool freeze)
{
    if (!freeze)
        flushCollisionNow();
    mFreezeWorld = freeze;
    notify(std::string("world ") + (freeze ? "frozen" : "unfrozen"));
}

bool MapEditor::dirty() const
{
    return MapConfigRegistry::instance().dirty();
}

std::string MapEditor::mapId() const
{
    return activeMapId();
}

bool MapEditor::isEditorObjectSelected(EditorObjectKind kind,
                                       const std::string& id) const
{
    EditorObjectRef ref;
    ref.kind = kind;
    ref.id = id;
    return isSelected(ref);
}

bool MapEditor::explorerSectionOpen(const std::string& key) const
{
    const auto it = mExplorerExpanded.find(key);
    return it == mExplorerExpanded.end() || it->second;
}

void MapEditor::setExplorerSectionOpen(const std::string& key, bool open)
{
    mExplorerExpanded[key] = open;
}

void MapEditor::notify(const std::string& message)
{
    mStatus = message;
    mLastMessageTime = glfwGetTime();
    Terminal::instance().addLog("[MAPEDIT] " + message);
}

void MapEditor::clearSelection()
{
    explorerSelection.clear();
    explorerAnchor.clear();
    mSelection.clear();
    mHoverValid = false;
    mHoverAxis = -1;
}

void MapEditor::selectOnly(const EditorObjectRef& ref)
{
    explorerSelection.clear();
    explorerAnchor.clear();
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: commit before changing the field owner.
    for (auto& entry : gActorFieldInputs) {
        if (!entry.second.focused) continue;
        entry.second.focused = false;
        commitActorFieldInput(entry.first);
    }
    mSelection.clear();
    mSelection.push_back(ref);
    if (autoRevealSelection()) {
        const auto& attachments = MapConfigRegistry::instance().attachments();
        std::string id = ref.id;
        std::string kind = kindName(ref.kind);
        for (int guard = 0; guard < 64 && kind == "attachment"; ++guard) {
            const MapAttachment* node = nullptr;
            for (const MapAttachment& a : attachments)
                if (a.id == id) { node = &a; break; }
            if (!node) break;
            id = node->parentId;
            kind = node->parentKind;
            if (kind == "attachment" || kind == "block" || kind == "authored_actor")
                mExpandedObjects[id] = true;
        }
        ++mExplorerExpandVersion;
        setExplorerSectionOpen("project", true);
        setExplorerSectionOpen("3D", true);
        sRevealSelectionPending = true;
    }
    if (ref.kind == EditorObjectKind::Actor)
        emitEditorInput("map-editor.actor.selected", "live actor selected",
                        {{"actor_id", ref.id}, {"read_only", true}});
    std::string chunkId;
    std::string itemId;
    if ((ref.kind == EditorObjectKind::ChunkPart ||
         ref.kind == EditorObjectKind::ChunkConnector) &&
        splitChunkRef(ref.id, chunkId, itemId))
        ensureChunkPreview(chunkId);
}

void MapEditor::toggleSelection(const EditorObjectRef& ref)
{
    const auto it = std::find(mSelection.begin(), mSelection.end(), ref);
    if (it == mSelection.end()) {
        mSelection.push_back(ref);
        std::string chunkId;
        std::string itemId;
        if ((ref.kind == EditorObjectKind::ChunkPart ||
             ref.kind == EditorObjectKind::ChunkConnector) &&
            splitChunkRef(ref.id, chunkId, itemId))
            ensureChunkPreview(chunkId);
    } else {
        mSelection.erase(it);
    }
}

bool MapEditor::isSelected(const EditorObjectRef& ref) const
{
    return std::find(mSelection.begin(), mSelection.end(), ref) != mSelection.end();
}

const MapEntity* MapEditor::entityFor(const EditorObjectRef& ref) const
{
    return ref.kind == EditorObjectKind::Entity
        ? MapConfigRegistry::instance().findEntity(ref.id) : nullptr;
}

const AuthoredBlock* MapEditor::blockFor(const EditorObjectRef& ref) const
{
    return ref.kind == EditorObjectKind::Block
        ? MapConfigRegistry::instance().findBlock(ref.id) : nullptr;
}

const MapAttachment* MapEditor::attachmentFor(const EditorObjectRef& ref) const
{
    if (ref.kind != EditorObjectKind::Attachment) return nullptr;
    for (const MapAttachment& attachment :
         MapConfigRegistry::instance().attachments())
        if (attachment.id == ref.id) return &attachment;
    return nullptr;
}

const AuthoredConstraint* MapEditor::ropeFor(const EditorObjectRef& ref) const
{
    return ref.kind == EditorObjectKind::Rope
        ? MapConfigRegistry::instance().findConstraint(ref.id) : nullptr;
}

static glm::mat4 attachmentLocalTransformMatrix(const MapAttachment& attachment)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), attachment.localPosition);
    m = glm::rotate(m, glm::radians(attachment.localRotation.x), glm::vec3(1, 0, 0));
    m = glm::rotate(m, glm::radians(attachment.localRotation.y), glm::vec3(0, 1, 0));
    m = glm::rotate(m, glm::radians(attachment.localRotation.z), glm::vec3(0, 0, 1));
    m = glm::scale(m, attachment.localScale);
    return m;
}

static glm::mat4 attachmentWorldTransformMatrix(const MapAttachment& start)
{
    const auto& attachments = MapConfigRegistry::instance().attachments();
    glm::mat4 world = attachmentLocalTransformMatrix(start);
    const MapAttachment* current = &start;
    int guard = 0;
    while (current && guard++ < 64) {
        if (current->parentKind == "block") {
            if (const AuthoredBlock* block =
                    MapConfigRegistry::instance().findBlock(current->parentId))
                world = glm::translate(glm::mat4(1.0f), block->position) * world;
            break;
        }
        if (current->parentKind == "authored_actor") {
            if (const AuthoredActor* actor =
                    MapConfigRegistry::instance().findAuthoredActor(current->parentId)) {
                glm::mat4 actorWorld = glm::translate(glm::mat4(1.0f), actor->position) *
                    glm::rotate(glm::mat4(1.0f), glm::radians(actor->yaw), glm::vec3(0, 0, 1));
                world = actorWorld * world;
            }
            break;
        }
        if (current->parentKind != "attachment") break;
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : attachments)
            if (candidate.id == current->parentId) { parent = &candidate; break; }
        if (!parent) break;
        world = attachmentLocalTransformMatrix(*parent) * world;
        current = parent;
    }
    return world;
}

static glm::vec3 attachmentWorldPosition(const MapAttachment& start)
{
    return glm::vec3(attachmentWorldTransformMatrix(start)[3]);
}

// R-MAP-EDITOR-ACTOR-01: resolve live actors by identity on every access.
// Never retain pointers across frames or serialize these references.
struct EditorActorView
{
    std::string id;
    std::string name;
    const Player* body = nullptr;
    bool local = false;
};

template<class Visitor>
static void visitEditorActors(Visitor visit)
{
    if (const auto* player = mimita::game::playerPtr())
        visit(EditorActorView{"player:local", player->username, player, true});
    if (const auto* context = mimita::game::mpContextPtr()) {
        for (const auto& entry : context->remotePlayers) {
            const Player& player = entry.second;
            visit(EditorActorView{"player:" + std::to_string(entry.first),
                                  player.username, &player, false});
        }
    }
    if (const auto* system = mimita::game::npcSystemPtr()) {
        for (const Npc& npc : system->all()) {
            visit(EditorActorView{"npc:" + std::to_string(npc.id) + ":" +
                                      std::to_string(npc.transformEpoch),
                                  npc.body.username, &npc.body, false});
        }
    }
}

static EditorActorView editorActorFor(const std::string& id)
{
    EditorActorView result;
    visitEditorActors([&](const EditorActorView& actor) {
        if (actor.id == id) result = actor;
    });
    return result;
}

static bool containsLiveActor(const std::vector<EditorObjectRef>& selection)
{
    return std::any_of(selection.begin(), selection.end(), [](const auto& ref) {
        return ref.kind == EditorObjectKind::Actor;
    });
}

bool MapEditor::editorObjectRefAvailable(const EditorObjectRef& ref) const
{
    if (ref.id.empty()) return false;
    const MapConfigRegistry& registry = MapConfigRegistry::instance();
    const MapObjectiveConfig& config = registry.current();
    switch (ref.kind) {
    case EditorObjectKind::Entity:
        return registry.findEntity(ref.id) != nullptr;
    case EditorObjectKind::Block:
        return registry.findBlock(ref.id) != nullptr;
    case EditorObjectKind::Vehicle:
        return registry.findVehicle(ref.id) != nullptr;
    case EditorObjectKind::BombSite:
        return registry.findSite(ref.id) != nullptr;
    case EditorObjectKind::PayloadRoutePoint:
        return registry.findPayloadRoutePoint(ref.id) != nullptr;
    case EditorObjectKind::PayloadCartOrigin:
        return config.payload.hasCartOrigin;
    case EditorObjectKind::MapGLBObject:
        if (const auto* override = registry.findGLBObjectOverride(ref.id))
            if (override->deleted) return false;
        return mapObjectFor(ref) != nullptr;
    case EditorObjectKind::ChunkPart:
        return chunkPartFor(ref) != nullptr;
    case EditorObjectKind::ChunkConnector:
        return chunkConnectorFor(ref) != nullptr;
    case EditorObjectKind::ChunkSpawn:
        return chunkSpawnFor(ref) != nullptr;
    case EditorObjectKind::Chunk:
        return chunkFor(ref) != nullptr;
    case EditorObjectKind::GenerationZone:
        for (const GenerationZone& zone : config.generationZones)
            if (zone.id == ref.id) return true;
        return false;
    case EditorObjectKind::GoalVolume:
        return goalFor(ref) != nullptr;
    case EditorObjectKind::Attachment:
        return attachmentFor(ref) != nullptr;
    case EditorObjectKind::Rope:
        return ropeFor(ref) != nullptr;
    case EditorObjectKind::Actor: {
        bool found = false;
        visitEditorActors([&](const EditorActorView& actor) {
            if (actor.id == ref.id) found = true;
        });
        return found;
    }
    case EditorObjectKind::AuthoredActor:
        return registry.findAuthoredActor(ref.id) != nullptr;
    case EditorObjectKind::Folder: {
        const MapObjectGroup* group = registry.findObjectGroup(ref.id);
        return group != nullptr && group->type == "folder";
    }
    case EditorObjectKind::SpawnPoint:
        return spawnPointFor(ref) != nullptr;
    }
    return false;
}

bool MapEditor::moduleSetSelection(const std::vector<EditorObjectRef>& refs)
{
    if (refs.size() > 256) return false;
    for (const EditorObjectRef& ref : refs) {
        const int kind = static_cast<int>(ref.kind);
        if (kind < static_cast<int>(EditorObjectKind::Entity) ||
            kind > static_cast<int>(EditorObjectKind::SpawnPoint) ||
            ref.id.empty() || ref.id.size() >= 128)
            return false;
        if (!editorObjectRefAvailable(ref)) return false;
    }
    mSelection = refs;
    return true;
}

glm::vec3 MapEditor::objectPosition(const EditorObjectRef& ref) const
{
    if (ref.kind == EditorObjectKind::Actor) {
        const auto actor = editorActorFor(ref.id);
        return actor.body ? actor.body->pos : glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::AuthoredActor) {
        if (const AuthoredActor* actor =
                MapConfigRegistry::instance().findAuthoredActor(ref.id))
            return actor->position;
        return glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::Attachment) {
        const MapAttachment* attachment = attachmentFor(ref);
        return attachment ? attachmentWorldPosition(*attachment) : glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::Rope) {
        const AuthoredConstraint* constraint = ropeFor(ref);
        if (!constraint) return glm::vec3(0.0f);
        AuthoredEndpointFrame a, b;
        const MapConfigRegistry& registry = MapConfigRegistry::instance();
        if (registry.resolveAuthoredEndpoint(constraint->from, a) &&
            registry.resolveAuthoredEndpoint(constraint->to, b))
            return (a.worldPosition + b.worldPosition) * 0.5f;
        return glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::SpawnPoint) {
        const SpawnPoint* spawn = spawnPointFor(ref);
        return spawn ? spawn->position : glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::Folder)
        return glm::vec3(0.0f);
    return objectPositionLegacy(ref);
}

const MapVehicleSpawn* MapEditor::vehicleFor(const EditorObjectRef& ref) const
{
    return ref.kind == EditorObjectKind::Vehicle
        ? MapConfigRegistry::instance().findVehicle(ref.id) : nullptr;
}

static const ArenaGoalConfig* findArenaGoal(const MapObjectiveConfig& config,
                                            const std::string& id)
{
    for (const ArenaGoalConfig& goal : config.arena.goals)
        if (goal.id == id) return &goal;
    return nullptr;
}

static ArenaGoalConfig* findArenaGoalMutable(MapObjectiveConfig& config,
                                             const std::string& id)
{
    for (ArenaGoalConfig& goal : config.arena.goals)
        if (goal.id == id) return &goal;
    return nullptr;
}

const ArenaGoalConfig* MapEditor::goalFor(const EditorObjectRef& ref) const
{
    return ref.kind == EditorObjectKind::GoalVolume
        ? findArenaGoal(MapConfigRegistry::instance().current(), ref.id)
        : nullptr;
}

const PayloadRoutePoint* MapEditor::routeFor(const EditorObjectRef& ref) const
{
    return ref.kind == EditorObjectKind::PayloadRoutePoint
        ? MapConfigRegistry::instance().findPayloadRoutePoint(ref.id) : nullptr;
}

MapGLBObject* MapEditor::mapObjectFor(const EditorObjectRef& ref) const
{
    if (ref.kind != EditorObjectKind::MapGLBObject || !mimita::game::worldPtr())
        return nullptr;
    for (MapGLBObject& object : mimita::game::worldPtr()->render().mesh.objects)
        if (object.id == ref.id)
            return &object;
    return nullptr;
}

bool MapEditor::splitChunkRef(const std::string& id, std::string& chunkId,
                              std::string& itemId)
{
    const size_t separator = id.find('/');
    if (separator == std::string::npos || separator == 0 ||
        separator + 1 >= id.size())
        return false;
    chunkId = id.substr(0, separator);
    itemId = id.substr(separator + 1);
    return true;
}

AuthoredChunk* MapEditor::chunkFor(const EditorObjectRef& ref) const
{
    if (ref.kind != EditorObjectKind::ChunkPart &&
        ref.kind != EditorObjectKind::ChunkConnector &&
        ref.kind != EditorObjectKind::ChunkSpawn)
        return nullptr;
    std::string chunkId;
    std::string itemId;
    if (!splitChunkRef(ref.id, chunkId, itemId)) return nullptr;
    for (AuthoredChunk& chunk : MapConfigRegistry::instance().chunksMutable())
        if (chunk.id == chunkId) return &chunk;
    return nullptr;
}

ChunkPart* MapEditor::chunkPartFor(const EditorObjectRef& ref) const
{
    if (ref.kind != EditorObjectKind::ChunkPart) return nullptr;
    std::string chunkId;
    std::string partId;
    if (!splitChunkRef(ref.id, chunkId, partId)) return nullptr;
    AuthoredChunk* chunk = chunkFor(ref);
    if (!chunk) return nullptr;
    for (ChunkPart& part : chunk->parts)
        if (part.id == partId) return &part;
    return nullptr;
}

AuthoredChunkConnector* MapEditor::chunkConnectorFor(
    const EditorObjectRef& ref) const
{
    if (ref.kind != EditorObjectKind::ChunkConnector) return nullptr;
    std::string chunkId;
    std::string connectorId;
    if (!splitChunkRef(ref.id, chunkId, connectorId)) return nullptr;
    AuthoredChunk* chunk = chunkFor(ref);
    if (!chunk) return nullptr;
    for (AuthoredChunkConnector& connector : chunk->connectors)
        if (connector.id == connectorId) return &connector;
    return nullptr;
}

ChunkSpawnPoint* MapEditor::chunkSpawnFor(const EditorObjectRef& ref) const
{
    if (ref.kind != EditorObjectKind::ChunkSpawn) return nullptr;
    std::string chunkId;
    std::string spawnId;
    if (!splitChunkRef(ref.id, chunkId, spawnId)) return nullptr;
    AuthoredChunk* chunk = chunkFor(ref);
    if (!chunk) return nullptr;
    for (ChunkSpawnPoint& spawn : chunk->spawnPoints)
        if (spawn.id == spawnId) return &spawn;
    return nullptr;
}

bool MapEditor::ensureChunkPreview(const std::string& chunkId)
{
    const AuthoredChunk* found = nullptr;
    for (const AuthoredChunk& chunk : MapConfigRegistry::instance().chunks())
        if (chunk.id == chunkId) { found = &chunk; break; }
    if (!found) {
        std::string error;
        MimitaWorldGen::WorldGenMode profile;
        std::vector<AuthoredChunk> libraryChunks;
        if (MimitaWorldGen::WorldGenLibrary::instance().loadMode(
                mapId(), profile, &error) &&
            MimitaWorldGen::WorldGenLibrary::instance().loadChunksForMode(
                profile, libraryChunks, &error)) {
            for (const AuthoredChunk& chunk : libraryChunks)
                if (chunk.id == chunkId) { found = &chunk; break; }
            if (found) {
                mChunkPreviewChunk = *found;
                found = &mChunkPreviewChunk;
            }
        }
    } else {
        mChunkPreviewChunk = *found;
        found = &mChunkPreviewChunk;
    }
    if (!found)
        return false;
    if (!mChunkPreviewValid || mChunkPreviewChunkId != chunkId) {
        removeChunkPreview();
        mChunkPreviewChunkId = chunkId;
        const std::string mode = MapConfigRegistry::instance().current().worldMode;
        mChunkPreviewOrigin = (mode == "static" || mode == "mixed")
            ? found->origin
            : THE_CAMERA.pos + THE_CAMERA.front * 12.0f;
        mChunkPreviewValid = true;
        installChunkPreview();
    }
    return true;
}

void MapEditor::removeChunkPreview()
{
    if (mChunkPreviewKey == 0)
        return;
    StreamedWorldLayer::instance().removeChunk(mChunkPreviewKey);
    mChunkPreviewKey = 0;
    if (mimita::game::worldPtr())
        StreamedWorldLayer::instance().flushCollision(*mimita::game::worldPtr());
}

void MapEditor::installChunkPreview()
{
    const std::string mode = MapConfigRegistry::instance().current().worldMode;
    if (mode == "static" || mode == "mixed")
        return;
    if (!mChunkPreviewValid || !mimita::game::worldPtr())
        return;
    removeChunkPreview();
    {
        const AuthoredChunk& chunk = mChunkPreviewChunk;
        if (chunk.id != mChunkPreviewChunkId)
            return;
        uint64_t key = 1469598103934665603ull;
        for (unsigned char c : chunk.id) {
            key ^= c;
            key *= 1099511628211ull;
        }
        mChunkPreviewKey = key | (1ull << 63);
        const glm::mat4 transform =
            glm::translate(glm::mat4(1.0f), mChunkPreviewOrigin);
        StreamedWorldLayer::instance().addChunk(mChunkPreviewKey, chunk,
                                                transform);
        StreamedWorldLayer::instance().flushCollision(*mimita::game::worldPtr());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.chunk-preview.installed", chunk.id,
            "chunk preview mesh and collision installed in the editor world", 0,
            {{"chunk", chunk.id},
             {"key", mChunkPreviewKey},
             {"origin", {mChunkPreviewOrigin.x, mChunkPreviewOrigin.y,
                         mChunkPreviewOrigin.z}},
             {"parts", chunk.parts.size()}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
}

void MapEditor::refreshPreviewChunk()
{
    if (!mChunkPreviewValid) return;
    for (const AuthoredChunk& chunk : MapConfigRegistry::instance().chunks())
        if (chunk.id == mChunkPreviewChunkId) {
            StreamedWorldLayer::instance().refreshChunk(chunk);
            installChunkPreview();
            return;
        }
}

bool MapEditor::previewChunk(const std::string& chunkId)
{
    if (!ensureChunkPreview(chunkId)) {
        notify("chunk not found: " + chunkId);
        return false;
    }
    mChunkPreviewOrigin = THE_CAMERA.pos + THE_CAMERA.front * 12.0f;
    installChunkPreview();
    notify("previewing chunk " + chunkId);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.chunk-preview", chunkId,
        "chunk preview placed in the editor viewport", 0,
        {{"chunk", chunkId},
         {"origin", {mChunkPreviewOrigin.x, mChunkPreviewOrigin.y,
                     mChunkPreviewOrigin.z}}},
        __FILE__, __LINE__, __func__);
    return true;
}

glm::vec3 MapEditor::objectPositionLegacy(const EditorObjectRef& ref) const
{
    const auto chunkByRef = [&](const EditorObjectRef& r) -> const AuthoredChunk* {
        std::string chunkId;
        std::string itemId;
        if (r.kind == EditorObjectKind::Chunk) chunkId = r.id;
        else if (!splitChunkRef(r.id, chunkId, itemId)) return nullptr;
        for (const AuthoredChunk& chunk : MapConfigRegistry::instance().chunks())
            if (chunk.id == chunkId) return &chunk;
        return nullptr;
    };
    const auto staticMode = [] {
        const std::string& mode = MapConfigRegistry::instance().current().worldMode;
        return mode == "static" || mode == "mixed";
    };
    const auto rotateLocal = [](const glm::vec3& p, float yawRad) {
        const float c = std::cos(yawRad);
        const float s = std::sin(yawRad);
        return glm::vec3(p.x * c - p.y * s, p.x * s + p.y * c, p.z);
    };
    if (ref.kind == EditorObjectKind::Chunk) {
        const AuthoredChunk* chunk = chunkByRef(ref);
        return chunk ? chunk->origin : glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::ChunkPart) {
        if (const ChunkPart* part = chunkPartFor(ref)) {
            const AuthoredChunk* chunk = chunkByRef(ref);
            if (staticMode() && chunk)
                return chunk->origin + rotateLocal(part->position,
                                                   glm::radians(chunk->yaw));
            return mChunkPreviewOrigin + part->position;
        }
        return glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::ChunkConnector) {
        if (const AuthoredChunkConnector* connector = chunkConnectorFor(ref)) {
            const AuthoredChunk* chunk = chunkByRef(ref);
            if (staticMode() && chunk)
                return chunk->origin + rotateLocal(connector->position,
                                                   glm::radians(chunk->yaw));
            return mChunkPreviewOrigin + connector->position;
        }
        return glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::ChunkSpawn) {
        if (const ChunkSpawnPoint* spawn = chunkSpawnFor(ref)) {
            const AuthoredChunk* chunk = chunkByRef(ref);
            if (staticMode() && chunk)
                return chunk->origin + rotateLocal(spawn->position,
                                                   glm::radians(chunk->yaw));
            return mChunkPreviewOrigin + spawn->position;
        }
        return glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::GenerationZone) {
        for (const GenerationZone& zone :
             MapConfigRegistry::instance().current().generationZones)
            if (zone.id == ref.id)
                return zone.origin;
        return glm::vec3(0.0f);
    }
    if (ref.kind == EditorObjectKind::PayloadCartOrigin)
        return MapConfigRegistry::instance().payload().cartOrigin;
    if (const auto* goal = goalFor(ref)) return goal->center;
    if (ref.kind == EditorObjectKind::BombSite) {
        if (const BombSite* site = MapConfigRegistry::instance().findSite(ref.id))
            return site->position;
        return glm::vec3(0.0f);
    }
    if (const auto* object = mapObjectFor(ref)) return glm::vec3(object->transform[3]);
    if (const auto* entity = entityFor(ref)) return entity->position;
    if (const auto* block = blockFor(ref)) return block->position;
    if (const auto* vehicle = vehicleFor(ref)) return vehicle->position;
    if (const auto* route = routeFor(ref)) return route->position;
    return glm::vec3(0.0f);
}

void MapEditor::setObjectPosition(const EditorObjectRef& ref, const glm::vec3& position)
{
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z))
        return;
    if (ref.kind == EditorObjectKind::Actor) return;
    if (ref.kind == EditorObjectKind::AuthoredActor) {
        if (AuthoredActor* actor =
                MapConfigRegistry::instance().findAuthoredActorMutable(ref.id)) {
            actor->position = position;
            MapConfigRegistry::instance().markChanged();
        }
        return;
    }
    auto& reg = MapConfigRegistry::instance();
    const auto chunkByRef = [&](const EditorObjectRef& r) -> AuthoredChunk* {
        std::string chunkId;
        std::string itemId;
        if (r.kind == EditorObjectKind::Chunk) chunkId = r.id;
        else if (!splitChunkRef(r.id, chunkId, itemId)) return nullptr;
        for (AuthoredChunk& chunk : reg.chunksMutable())
            if (chunk.id == chunkId) return &chunk;
        return nullptr;
    };
    const auto staticMode = [&] {
        const std::string& mode = reg.current().worldMode;
        return mode == "static" || mode == "mixed";
    };
    const auto rotateLocal = [](const glm::vec3& p, float yawRad) {
        const float c = std::cos(yawRad);
        const float s = std::sin(yawRad);
        return glm::vec3(p.x * c - p.y * s, p.x * s + p.y * c, p.z);
    };
    if (ref.kind == EditorObjectKind::Attachment) {
        for (MapAttachment& attachment : reg.attachmentsMutable()) {
            if (attachment.id != ref.id) continue;
            const glm::mat4 parentWorld = attachmentWorldTransformMatrix(attachment) *
                glm::inverse(attachmentLocalTransformMatrix(attachment));
            attachment.localPosition = glm::vec3(glm::inverse(parentWorld) * glm::vec4(position, 1.0f));
            reg.markChanged();
            return;
        }
        return;
    }
    if (ref.kind == EditorObjectKind::Rope) return;
    if (ref.kind == EditorObjectKind::Chunk) {
        if (AuthoredChunk* chunk = chunkByRef(ref)) {
            chunk->origin = position;
            reg.markChanged();
            mChunkPreviewOrigin = position;
        }
        return;
    }
    if (ref.kind == EditorObjectKind::ChunkPart) {
        if (ChunkPart* part = chunkPartFor(ref)) {
            AuthoredChunk* chunk = chunkByRef(ref);
            if (staticMode() && chunk) {
                const glm::vec3 local = position - chunk->origin;
                const float yaw = -glm::radians(chunk->yaw);
                part->position = rotateLocal(local, yaw);
            } else {
                part->position = position - mChunkPreviewOrigin;
            }
            reg.markChanged();
            refreshPreviewChunk();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::ChunkConnector) {
        if (AuthoredChunkConnector* connector = chunkConnectorFor(ref)) {
            AuthoredChunk* chunk = chunkByRef(ref);
            if (staticMode() && chunk) {
                const glm::vec3 local = position - chunk->origin;
                connector->position = rotateLocal(local, -glm::radians(chunk->yaw));
            } else {
                connector->position = position - mChunkPreviewOrigin;
            }
            reg.markChanged();
            refreshPreviewChunk();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::ChunkSpawn) {
        if (ChunkSpawnPoint* spawn = chunkSpawnFor(ref)) {
            AuthoredChunk* chunk = chunkByRef(ref);
            if (staticMode() && chunk) {
                const glm::vec3 local = position - chunk->origin;
                spawn->position = rotateLocal(local, -glm::radians(chunk->yaw));
            } else {
                spawn->position = position - mChunkPreviewOrigin;
            }
            reg.markChanged();
            refreshPreviewChunk();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::GenerationZone) {
        for (GenerationZone& zone : reg.generationZonesMutable()) {
            if (zone.id != ref.id) continue;
            zone.origin = position;
            saveGenerationZoneProfile(reg.current().mapId, &position,
                                      nullptr, nullptr, nullptr);
            reg.markChanged();
            return;
        }
        return;
    }
    if (ref.kind == EditorObjectKind::PayloadCartOrigin) {
        auto& payload = reg.payloadMutable();
        payload.present = true;
        payload.hasCartOrigin = true;
        payload.cartOrigin = position;
        reg.markChanged();
        return;
    }
    if (ref.kind == EditorObjectKind::BombSite) {
        reg.setSitePosition(ref.id, position);
        return;
    }
    if (ref.kind == EditorObjectKind::GoalVolume) {
        if (ArenaGoalConfig* goal =
                findArenaGoalMutable(reg.currentMutable(), ref.id)) {
            goal->center = position;
            reg.currentMutable().arena.present = true;
            reg.markChanged();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::MapGLBObject) {
        MapGLBObject* object = mapObjectFor(ref);
        if (!object || !mimita::game::worldPtr()) return;
        const glm::vec3 oldPosition(object->transform[3]);
        const glm::vec3 delta = position - oldPosition;
        if (glm::dot(delta, delta) <= 1e-10f) return;
        const size_t last = std::min(object->vertexFirst + object->vertexCount,
                                     mimita::game::worldPtr()->render().mesh.verts.size());
        for (size_t i = object->vertexFirst; i < last; ++i)
            mimita::game::worldPtr()->render().mesh.verts[i].pos += delta;
        object->transform[3] += glm::vec4(delta, 0.0f);
        object->boundsMin += delta;
        object->boundsMax += delta;
        reg.setGLBObjectOverride(object->id, object->name, position);
        mGeometryDirty = true;
        return;
    }
    if (ref.kind == EditorObjectKind::Entity) {
        if (auto* entity = reg.findEntityMutable(ref.id)) {
            entity->position = position;
            reg.markChanged();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::Block) {
        if (auto* block = reg.findBlockMutable(ref.id)) {
            const glm::vec3 delta = position - block->position;
            block->position = position;
            for (const MapAttachment& attachment : reg.attachments()) {
                if (!attachment.anchored ||
                    attachment.parentId != ref.id ||
                    attachment.childKind != "block")
                    continue;
                if (auto* child = reg.findBlockMutable(attachment.childId))
                    child->position += delta;
            }
            reg.markChanged();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::Vehicle) {
        if (auto* vehicle = reg.findVehicleMutable(ref.id)) {
            vehicle->position = position;
            reg.markChanged();
        }
        return;
    }
    if (ref.kind == EditorObjectKind::PayloadRoutePoint) {
        if (auto* route = reg.findPayloadRoutePointMutable(ref.id)) {
            route->position = position;
            reg.markChanged();
        }
    }
}

void MapEditor::syncGLBOverridesFromWorld()
{
    if (!mimita::game::worldPtr()) return;
    auto& reg = MapConfigRegistry::instance();
    for (const MapGLBObject& object : mimita::game::worldPtr()->render().mesh.objects) {
        const glm::vec3 current(object.transform[3]);
        if (glm::length(current - object.basePosition) <= 0.0001f)
            reg.removeGLBObjectOverride(object.id);
        else
            reg.setGLBObjectOverride(object.id, object.name, current);
    }
}

void MapEditor::applyGLBOverridesToWorld()
{
    if (!mimita::game::worldPtr()) return;
    bool changed = false;
    AABB oldBounds;
    oldBounds.min = glm::vec3(std::numeric_limits<float>::max());
    oldBounds.max = glm::vec3(std::numeric_limits<float>::lowest());
    for (const MapGLBObject& object : mimita::game::worldPtr()->render().mesh.objects) {
        glm::vec3 target = object.basePosition;
        for (const MapGLBObjectOverride& override :
             MapConfigRegistry::instance().glbObjects()) {
            if (override.id == object.id) {
                target = override.position;
                break;
            }
        }
        if (glm::length(target - glm::vec3(object.transform[3])) <= 0.0001f)
            continue;
        changed = true;
        oldBounds.min = glm::min(oldBounds.min, object.boundsMin);
        oldBounds.max = glm::max(oldBounds.max, object.boundsMax);
    }
    if (!changed) return;
    applyGLBObjectOverrides(*mimita::game::worldPtr(), MapConfigRegistry::instance().glbObjects());
    AABB newBounds;
    newBounds.min = glm::vec3(std::numeric_limits<float>::max());
    newBounds.max = glm::vec3(std::numeric_limits<float>::lowest());
    for (const MapGLBObject& object : mimita::game::worldPtr()->render().mesh.objects) {
        newBounds.min = glm::min(newBounds.min, object.boundsMin);
        newBounds.max = glm::max(newBounds.max, object.boundsMax);
    }
    const bool collisionUpdated =
        updateCollisionForMovedObject(*mimita::game::worldPtr(), oldBounds, newBounds);
    mGeometryDirty = false;
    mCollisionDirty = !collisionUpdated;
}
glm::vec3 MapEditor::selectionCenter() const
{
    if (mSelection.empty()) return glm::vec3(0.0f);
    glm::vec3 center(0.0f);
    for (const auto& ref : mSelection) center += objectPosition(ref);
    return center / (float)mSelection.size();
}

bool MapEditor::selectionHasBlocksOrRoutes() const
{
    for (const auto& ref : mSelection) {
        if (ref.kind == EditorObjectKind::Block ||
            ref.kind == EditorObjectKind::PayloadRoutePoint ||
            ref.kind == EditorObjectKind::PayloadCartOrigin ||
            ref.kind == EditorObjectKind::MapGLBObject)
            return true;
    }
    return false;
}

bool MapEditor::selectionHasBlocks() const
{
    return std::any_of(mSelection.begin(), mSelection.end(),
        [](const EditorObjectRef& ref) { return ref.kind == EditorObjectKind::Block; });
}

bool MapEditor::selectionHasGLBObjects() const
{
    return std::any_of(mSelection.begin(), mSelection.end(),
        [](const EditorObjectRef& ref) { return ref.kind == EditorObjectKind::MapGLBObject; });
}
bool MapEditor::rayFromCursor(glm::vec3& origin, glm::vec3& direction) const
{
    if (!gRenderer) return false;
    const float w = screenWidth();
    const float h = screenHeight();
    if (w <= 1.0f || h <= 1.0f) return false;

    const glm::vec2 screenCursor = cursorScreen(nullptr, mMouseX, mMouseY);
    const float mx = screenCursor.x;
    const float my = screenCursor.y;
    const float ndcX = (2.0f * mx / w) - 1.0f;
    const float ndcY = 1.0f - (2.0f * my / h);

    const glm::mat4 view = THE_CAMERA.getView();
    const glm::mat4 proj = THE_CAMERA.getProj(w, h);
    const glm::mat4 inv = glm::inverse(proj * view);
    glm::vec4 nearPoint = inv * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 farPoint = inv * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
    if (std::abs(nearPoint.w) < 1e-6f || std::abs(farPoint.w) < 1e-6f)
        return false;
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;

    origin = glm::vec3(nearPoint);
    direction = glm::normalize(glm::vec3(farPoint - nearPoint));
    return std::isfinite(direction.x) && std::isfinite(direction.y) && std::isfinite(direction.z);
}

bool MapEditor::rayAABB(glm::vec3 origin, glm::vec3 direction, const glm::vec3& mn,
                        const glm::vec3& mx, float& distance) const
{
    float tmin = 0.0f;
    float tmax = std::numeric_limits<float>::max();
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < 1e-8f) {
            if (origin[axis] < mn[axis] || origin[axis] > mx[axis]) return false;
            continue;
        }
        const float inv = 1.0f / direction[axis];
        float t1 = (mn[axis] - origin[axis]) * inv;
        float t2 = (mx[axis] - origin[axis]) * inv;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    distance = tmin;
    return tmax >= 0.0f;
}

bool MapEditor::raySphere(glm::vec3 origin, glm::vec3 direction, const glm::vec3& center,
                          float radius, float& distance) const
{
    const glm::vec3 oc = origin - center;
    const float b = glm::dot(oc, direction);
    const float c = glm::dot(oc, oc) - radius * radius;
    const float disc = b * b - c;
    if (disc < 0.0f) return false;
    const float root = std::sqrt(disc);
    float t = -b - root;
    if (t < 0.0f) t = -b + root;
    if (t < 0.0f) return false;
    distance = t;
    return true;
}

bool MapEditor::rayOBB(glm::vec3 origin, glm::vec3 direction, const glm::vec3& center,
                       const glm::vec3& size, const glm::vec3& rotationEuler,
                       float& distance) const
{
    AuthoredBlock block;
    block.position = center;
    block.size = glm::vec3(1.0f);
    block.rotationEuler = rotationEuler;
    const glm::mat4 transform = blockTransform(block);
    const glm::mat4 inv = glm::inverse(transform);
    const glm::vec3 localOrigin = glm::vec3(inv * glm::vec4(origin, 1.0f));
    const glm::vec3 localDirection = glm::normalize(glm::mat3(inv) * direction);
    const glm::vec3 half = size * 0.5f;
    return rayAABB(localOrigin, localDirection, -half, half, distance);
}

static float gPickMinDistance = 0.0f;
static const std::vector<EditorObjectRef>* gPickExcludedRefs = nullptr;

static bool isPickExcluded(EditorObjectKind kind, const std::string& id)
{
    if (!gPickExcludedRefs) return false;
    for (const EditorObjectRef& ref : *gPickExcludedRefs)
        if (ref.kind == kind && ref.id == id) return true;
    return false;
}

bool MapEditor::pickAtCursor(EditorObjectRef& out, float& outDistance) const
{
    glm::vec3 origin{0.0f};
    glm::vec3 direction{0.0f};
    if (!rayFromCursor(origin, direction)) return false;
    return pickAtRay(origin, direction, out, outDistance);
}

bool MapEditor::pickAtRay(glm::vec3 origin, glm::vec3 direction,
                          EditorObjectRef& out, float& outDistance) const
{
    float best = std::numeric_limits<float>::max();
    EditorObjectRef bestRef;
    bool found = false;
    const auto pickable = [&](EditorObjectKind kind, const std::string& id,
                              float distance) {
        return distance >= gPickMinDistance &&
               distance < best && !isPickExcluded(kind, id);
    };

    visitEditorActors([&](const EditorActorView& actor) {
        float distance = 0.0f;
        if (raySphere(origin, direction, actor.body->pos + glm::vec3(0, 0, 0.8f),
                      0.65f, distance) &&
            pickable(EditorObjectKind::Actor, actor.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::Actor, actor.id};
            found = true;
        }
    });
    const auto& config = MapConfigRegistry::instance().current();
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: use the same posed bounds drawn in the viewport.
    for (const AuthoredActor& actor : config.authoredActors) {
        if (!actor.enabled) continue;
        bool limbHit = false;
        float limbDistance = std::numeric_limits<float>::max();
        std::string limbId;
        for (const ActorLimbPickBounds& limb : sActorLimbPickBounds) {
            if (limb.actorId != actor.id || isPickExcluded(EditorObjectKind::Attachment, limb.attachmentId))
                continue;
            const glm::mat4 inv = glm::inverse(limb.world);
            const glm::vec3 localOrigin = glm::vec3(inv * glm::vec4(origin, 1.0f));
            const glm::vec3 localDirection = glm::vec3(inv * glm::vec4(direction, 0.0f));
            float distance = 0.0f;
            if (rayAABB(localOrigin, localDirection, limb.min, limb.max, distance) &&
                distance < limbDistance && pickable(EditorObjectKind::Attachment, limb.attachmentId, distance)) {
                limbHit = true;
                limbDistance = distance;
                limbId = limb.attachmentId;
            }
        }
        if (limbHit) {
            best = limbDistance;
            bestRef = {EditorObjectKind::Attachment, limbId};
            found = true;
        } else {
            float distance = 0.0f;
            if (rayOBB(origin, direction, actor.position + glm::vec3(0, 0, 0.9f),
                       glm::vec3(0.9f, 0.9f, 1.8f), glm::vec3(0, 0, actor.yaw), distance) &&
                pickable(EditorObjectKind::AuthoredActor, actor.id, distance)) {
                best = distance;
                bestRef = {EditorObjectKind::AuthoredActor, actor.id};
                found = true;
            }
        }
    }
    for (const auto& entity : config.entities) {
        if (!entity.enabled) continue;
        const bool box = entity.size.x > 1.001f || entity.size.y > 1.001f ||
                         entity.size.z > 1.001f;
        float distance = 0.0f;
        bool hit = false;
        if (box) {
            const glm::vec3 half = entity.size * 0.5f;
            hit = rayAABB(origin, direction, entity.position - half,
                          entity.position + half, distance);
        } else {
            hit = raySphere(origin, direction, entity.position,
                            std::max(0.45f, entity.radius), distance);
        }
        if (hit && pickable(EditorObjectKind::Entity, entity.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::Entity, entity.id};
            found = true;
        }
    }
    for (const BombSite& site : config.bombSites) {
        if (!site.hasPosition) continue;
        float distance = 0.0f;
        bool hit = false;
        if (std::abs(direction.z) > 1e-5f) {
            distance = (site.position.z - origin.z) / direction.z;
            if (distance >= 0.0f) {
                const glm::vec3 point = origin + direction * distance;
                const glm::vec2 offset(point.x - site.position.x,
                                       point.y - site.position.y);
                hit = glm::dot(offset, offset) <= site.radius * site.radius;
            }
        }
        if (!hit)
            hit = raySphere(origin, direction, site.position, 0.7f, distance);
        if (hit && pickable(EditorObjectKind::BombSite, site.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::BombSite, site.id};
            found = true;
        }
    }
    for (const auto& block : config.blocks) {
        if (!block.enabled || !block.visible) continue;
        // Broad phase: the block OBB matches the rendered extent. Final hit
        // uses the shared render/collision shape triangles so cones, spheres,
        // cylinders, wedges, profiles and boolean holes pick accurately.
        float broadDistance = 0.0f;
        if (!rayOBB(origin, direction, block.position, block.size,
                    block.rotationEuler, broadDistance))
            continue;
        std::vector<CollisionTriangle> shapeTriangles;
        if (!buildAuthoredBlockWorldTriangles(block, shapeTriangles))
            continue;
        float distance = std::numeric_limits<float>::max();
        bool shapeHit = false;
        for (const CollisionTriangle& tri : shapeTriangles) {
            float triDistance = 0.0f;
            if (rayTriangle(origin, direction, tri, triDistance) &&
                triDistance < distance) {
                distance = triDistance;
                shapeHit = true;
            }
        }
        if (shapeHit && pickable(EditorObjectKind::Block, block.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::Block, block.id};
            found = true;
        }
    }
    for (const auto& goal : config.arena.goals) {
        float distance = 0.0f;
        if (rayAABB(origin, direction, goal.center - goal.halfExtents,
                    goal.center + goal.halfExtents, distance) &&
            pickable(EditorObjectKind::GoalVolume, goal.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::GoalVolume, goal.id};
            found = true;
        }
    }
    for (const auto& vehicle : config.vehicles) {
        if (!vehicle.enabled) continue;
        const VehicleSpec* spec =
            VehicleConfigRegistry::instance().find(vehicle.templateId);
        const glm::vec3 half = spec ? spec->halfExtents : glm::vec3(2.5f, 1.5f, 0.5f);
        float distance = 0.0f;
        if (rayOBB(origin, direction, vehicle.position, half * 2.0f,
                   glm::vec3(0.0f, 0.0f, glm::degrees(vehicle.yaw)), distance) &&
            pickable(EditorObjectKind::Vehicle, vehicle.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::Vehicle, vehicle.id};
            found = true;
        }
    }
    for (const auto& route : config.payload.route) {
        float distance = 0.0f;
        if (raySphere(origin, direction, route.position,
                      std::max(0.35f, route.radius), distance) &&
            pickable(EditorObjectKind::PayloadRoutePoint, route.id, distance)) {
            best = distance;
            bestRef = {EditorObjectKind::PayloadRoutePoint, route.id};
            found = true;
        }
    }
    if (config.payload.hasCartOrigin) {
        float distance = 0.0f;
        if (raySphere(origin, direction, config.payload.cartOrigin, 0.7f, distance) &&
            pickable(EditorObjectKind::PayloadCartOrigin, "cart_origin", distance)) {
            best = distance;
            bestRef = {EditorObjectKind::PayloadCartOrigin, "cart_origin"};
            found = true;
        }
    }
    if (mimita::game::worldPtr()) {
        for (const auto& object : mimita::game::worldPtr()->render().mesh.objects) {
            const MapGLBObjectOverride* override =
                MapConfigRegistry::instance().findGLBObjectOverride(object.id);
            if (object.hidden || (override && (override->deleted || !override->visible)))
                continue;
            float distance = 0.0f;
            if (rayAABB(origin, direction, object.boundsMin, object.boundsMax,
                        distance) &&
                pickable(EditorObjectKind::MapGLBObject, object.id, distance)) {
                best = distance;
                bestRef = {EditorObjectKind::MapGLBObject, object.id};
                found = true;
            }
        }
    }
    if (mChunkPreviewValid) {
        for (const auto& chunk : config.chunks) {
            if (chunk.id != mChunkPreviewChunkId) continue;
            for (const auto& part : chunk.parts) {
                if (!part.visible) continue;
                float distance = 0.0f;
                if (rayOBB(origin, direction,
                           mChunkPreviewOrigin + part.position, part.size,
                           part.rotationEuler, distance) &&
                    pickable(EditorObjectKind::ChunkPart,
                             chunk.id + "/" + part.id, distance)) {
                    best = distance;
                    bestRef = {EditorObjectKind::ChunkPart,
                               chunk.id + "/" + part.id};
                    found = true;
                }
            }
            for (const auto& connector : chunk.connectors) {
                float distance = 0.0f;
                if (raySphere(origin, direction,
                              mChunkPreviewOrigin + connector.position, 0.4f,
                              distance) &&
                    pickable(EditorObjectKind::ChunkConnector,
                             chunk.id + "/" + connector.id, distance)) {
                    best = distance;
                    bestRef = {EditorObjectKind::ChunkConnector,
                               chunk.id + "/" + connector.id};
                    found = true;
                }
            }
            for (const auto& spawn : chunk.spawnPoints) {
                if (!spawn.enabled) continue;
                float distance = 0.0f;
                if (raySphere(origin, direction,
                              mChunkPreviewOrigin + spawn.position,
                              std::max(0.4f, spawn.radius), distance) &&
                    pickable(EditorObjectKind::ChunkSpawn,
                             chunk.id + "/" + spawn.id, distance)) {
                    best = distance;
                    bestRef = {EditorObjectKind::ChunkSpawn,
                               chunk.id + "/" + spawn.id};
                    found = true;
                }
            }
        }
    }
    if (!found) return false;
    out = bestRef;
    outDistance = best;
    return true;
}

bool MapEditor::pickAllAtCursor(std::vector<EditorObjectRef>& outRefs,
                                std::vector<float>& outDistances) const
{
    outRefs.clear();
    outDistances.clear();
    const float savedMin = gPickMinDistance;
    const std::vector<EditorObjectRef>* savedExcluded = gPickExcludedRefs;
    gPickMinDistance = 0.0f;
    gPickExcludedRefs = &outRefs;
    for (int i = 0; i < 16; ++i) {
        EditorObjectRef ref;
        float distance = 0.0f;
        if (!pickAtCursor(ref, distance))
            break;
        outRefs.push_back(ref);
        outDistances.push_back(distance);
    }
    gPickExcludedRefs = savedExcluded;
    gPickMinDistance = savedMin;
    return !outRefs.empty();
}

bool MapEditor::handleAtCursor(EditorObjectRef& out, int& axis) const
{
    if (mSelection.empty()) return false;
    const glm::vec3 center = selectionCenter();
    const glm::vec2 screenCursor = cursorScreen(nullptr, mMouseX, mMouseY);
    const float px = screenCursor.x;
    const float py = screenCursor.y;

    float cx = 0.0f, cy = 0.0f;
    if (!DebugVis::projectToScreen(THE_CAMERA, center, cx, cy)) return false;

    const glm::vec3 axes[3] = {
        {1, 0, 0}, {0, 1, 0}, {0, 0, 1}
    };
    const glm::vec4 colors[3] = {
        {1, 0.2f, 0.2f, 1}, {0.2f, 1, 0.2f, 1}, {0.3f, 0.5f, 1, 1}
    };
    (void)colors;

    const float handleLength = mapGizmoLength(center);
    const bool allowScale = mSelection.size() == 1 &&
        (blockFor(mSelection.front()) || chunkPartFor(mSelection.front()));
    if (ModuleHost::instance().mapEditorLoaded()) {
        mimita_map_editor::GizmoPickV1 input{};
        input.cursor[0] = px;
        input.cursor[1] = py;
        input.center[0] = cx;
        input.center[1] = cy;
        input.allowScale = allowScale ? 1 : 0;
        input.pickPixels = std::max(4.0f,
            EntityVisibility::mapGizmoScale().pickPx);
        bool projected = true;
        for (int i = 0; i < 3; ++i) {
            float ex = 0.0f, ey = 0.0f;
            if (!DebugVis::projectToScreenUnclamped(THE_CAMERA,
                    center + axes[i] * handleLength, ex, ey)) {
                projected = false;
                break;
            }
            input.axisEnd[i][0] = ex;
            input.axisEnd[i][1] = ey;
            float sx = cx, sy = cy;
            if (allowScale)
                DebugVis::projectToScreenUnclamped(THE_CAMERA,
                    center - axes[i] * handleLength, sx, sy);
            input.scaleEnd[i][0] = sx;
            input.scaleEnd[i][1] = sy;
        }
        if (projected) {
            int picked = -1;
            if (ModuleHost::instance().mapEditorPickGizmoAxis(&input, &picked)) {
                out = mSelection.front();
                axis = picked;
                return true;
            }
            return false;
        }
    }

    int bestAxis = -1;
    float bestDistance = EntityVisibility::mapGizmoScale().pickPx;
    for (int i = 0; i < 3; ++i) {
        float ex = 0.0f, ey = 0.0f;
        if (!DebugVis::projectToScreenUnclamped(THE_CAMERA, center + axes[i] * handleLength, ex, ey))
            continue;
        const float distance = pointSegmentDistance(px, py, cx, cy, ex, ey);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestAxis = i;
        }
        if (mSelection.size() == 1 &&
            (blockFor(mSelection.front()) || chunkPartFor(mSelection.front()))) {
            float sx = 0.0f, sy = 0.0f;
            if (DebugVis::projectToScreenUnclamped(THE_CAMERA,
                center - axes[i] * handleLength, sx, sy)) {
                const float scaleDistance = glm::length(glm::vec2(px - sx, py - sy));
                if (scaleDistance < bestDistance) {
                    bestDistance = scaleDistance;
                    bestAxis = i + 3;
                }
            }
        }
    }
    if (bestAxis < 0) return false;
    out = mSelection.front();
    axis = bestAxis;
    return true;
}

MapEditor::GizmoFrame MapEditor::mapGizmoFrame() const
{
    GizmoFrame frame;
    frame.pivot = selectionCenter();
    frame.axes[0] = {1, 0, 0};
    frame.axes[1] = {0, 1, 0};
    frame.axes[2] = {0, 0, 1};
    if (mSelection.size() == 1) {
        const EditorObjectRef& ref = mSelection.front();
        const AuthoredBlock* block = blockFor(ref);
        const ChunkPart* part = chunkPartFor(ref);
        const glm::vec3* rotation = block ? &block->rotationEuler
                                          : (part ? &part->rotationEuler : nullptr);
        if (rotation) {
            const glm::quat q = MimitaEditor::eulerXyzDegreesToQuat(*rotation);
            for (int i = 0; i < 3; ++i)
                frame.axes[i] = MimitaEditor::rotateVector(
                    q, glm::vec3(i == 0 ? 1.0f : 0.0f,
                                 i == 1 ? 1.0f : 0.0f,
                                 i == 2 ? 1.0f : 0.0f));
            frame.local = true;
        }
    }
    return frame;
}

float MapEditor::mapGizmoLength(const glm::vec3& pivot) const
{
    const float distance = glm::length(pivot - THE_CAMERA.pos);
    // Shared overlay scale policy: screen-constant pixels (clamped to a useful
    // world range) or an explicit world-space size. The same helper can drive
    // animation and visibility gizmos without three incompatible formulas.
    return editorGizmoScale() * EntityVisibility::gizmoWorldLength(
        EntityVisibility::mapGizmoScale(), distance, THE_CAMERA.fov,
        static_cast<float>(gRenderer ? gRenderer->sceneHeight : 1080));
}

bool MapEditor::mapGizmoHandleAtCursor(int& handle) const
{
    handle = -1;
    if (mSelection.empty() || mMapTool == MapEditorTool::Select) return false;
    const GizmoFrame frame = mapGizmoFrame();
    const float length = mapGizmoLength(frame.pivot);
    const glm::vec2 cursor = cursorScreen(nullptr, mMouseX, mMouseY);
    float cx = 0.0f, cy = 0.0f;
    if (!DebugVis::projectToScreen(THE_CAMERA, frame.pivot, cx, cy)) return false;

    float best = std::max(4.0f, EntityVisibility::mapGizmoScale().pickPx);
    int bestHandle = -1;
    if (mMapTool == MapEditorTool::Move) {
        for (int axis = 0; axis < 3; ++axis) {
            float ex = 0.0f, ey = 0.0f;
            if (!DebugVis::projectToScreenUnclamped(
                    THE_CAMERA, frame.pivot + frame.axes[axis] * length, ex, ey))
                continue;
            const float d = pointSegmentDistance(cursor.x, cursor.y, cx, cy, ex, ey);
            if (d < best) { best = d; bestHandle = axis; }
        }
    } else if (mMapTool == MapEditorTool::Scale) {
        for (int id = 0; id < 6; ++id) {
            const int axis = id % 3;
            const float sign = id < 3 ? 1.0f : -1.0f;
            float hx = 0.0f, hy = 0.0f;
            if (!DebugVis::projectToScreenUnclamped(
                    THE_CAMERA, frame.pivot + frame.axes[axis] * (length * sign),
                    hx, hy))
                continue;
            const float d = glm::length(cursor - glm::vec2(hx, hy));
            if (d < best) { best = d; bestHandle = id; }
        }
    } else if (mMapTool == MapEditorTool::Rotate) {
        constexpr int kSegments = 48;
        for (int axis = 0; axis < 3; ++axis) {
            const glm::vec3 n = frame.axes[axis];
            const glm::vec3 u = frame.axes[(axis + 1) % 3];
            const glm::vec3 v = frame.axes[(axis + 2) % 3];
            float px = 0.0f, py = 0.0f;
            bool havePrev = false;
            for (int s = 0; s <= kSegments; ++s) {
                const float a = (float)s / kSegments * 6.28318530718f;
                const glm::vec3 point = frame.pivot +
                    (u * std::cos(a) + v * std::sin(a)) * length;
                float x = 0.0f, y = 0.0f;
                const bool ok = DebugVis::projectToScreenUnclamped(
                    THE_CAMERA, point, x, y);
                if (ok && havePrev) {
                    const float d = pointSegmentDistance(cursor.x, cursor.y,
                                                         px, py, x, y);
                    if (d < best) { best = d; bestHandle = 6 + axis; }
                }
                havePrev = ok;
                px = x; py = y;
            }
        }
    }
    if (bestHandle >= 0) handle = bestHandle;
    return bestHandle >= 0;
}

bool MapEditor::rayEditorSurface(const glm::vec3& origin,
                                 const glm::vec3& direction,
                                 glm::vec3& hitPoint,
                                 glm::vec3& hitNormal,
                                 bool excludeSelected) const
{
    float best = std::numeric_limits<float>::max();
    bool found = false;
    for (const AuthoredBlock& block : MapConfigRegistry::instance().current().blocks) {
        if (!block.enabled || !block.visible ||
            (excludeSelected && isSelected({EditorObjectKind::Block, block.id})))
            continue;
        float t = 0.0f;
        if (!rayOBB(origin, direction, block.position, block.size,
                    block.rotationEuler, t) || t < 0.0f || t >= best) continue;
        const glm::mat4 transform = blockTransform(block);
        const glm::mat4 inv = glm::inverse(transform);
        const glm::vec3 local = glm::vec3(inv * glm::vec4(origin + direction * t, 1.0f));
        const glm::vec3 half = block.size * 0.5f;
        glm::vec3 localNormal(0.0f);
        int axis = 0;
        float bestFace = -1.0f;
        for (int i = 0; i < 3; ++i) {
            if (half[i] <= 1e-6f) continue;
            const float face = std::abs(local[i]) / half[i];
            if (face > bestFace) { bestFace = face; axis = i; }
        }
        localNormal[axis] = local[axis] >= 0.0f ? 1.0f : -1.0f;
        glm::vec3 worldNormal = glm::normalize(
            glm::mat3(glm::transpose(inv)) * localNormal);
        if (glm::dot(worldNormal, direction) > 0.0f) worldNormal = -worldNormal;
        best = t;
        hitPoint = origin + direction * t;
        hitNormal = worldNormal;
        found = true;
    }
    if (mimita::game::worldPtr()) {
        const auto& mesh = mimita::game::worldPtr()->collision().collisionMesh;
        const int limit = std::min((int)mesh.triangles.size(), 200000);
        for (int i = 0; i < limit; ++i) {
            const CollisionTriangle& tri = mesh.triangles[i];
            const glm::vec3 e1 = tri.b - tri.a;
            const glm::vec3 e2 = tri.c - tri.a;
            const glm::vec3 p = glm::cross(direction, e2);
            const float det = glm::dot(e1, p);
            if (std::abs(det) < 1e-7f) continue;
            const float invDet = 1.0f / det;
            const glm::vec3 tv = origin - tri.a;
            const float u = glm::dot(tv, p) * invDet;
            if (u < 0.0f || u > 1.0f) continue;
            const glm::vec3 q = glm::cross(tv, e1);
            const float v = glm::dot(direction, q) * invDet;
            if (v < 0.0f || u + v > 1.0f) continue;
            const float t = glm::dot(e2, q) * invDet;
            if (t < 0.0001f || t >= best) continue;
            best = t;
            hitPoint = origin + direction * t;
            hitNormal = glm::normalize(tri.normal);
            if (glm::dot(hitNormal, direction) > 0.0f) hitNormal = -hitNormal;
            found = true;
        }
    }
    return found;
}

bool MapEditor::findVertexSnap(const glm::vec3& sourceWorld,
                               const glm::vec2& cursorScreen,
                               glm::vec3& outTarget) const
{
    if (!mimita::game::worldPtr()) return false;
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    const float maxPixels = std::max(4.0f, cfg.vertexSnapPixels);
    float bestPixels = maxPixels;
    bool found = false;
    glm::vec3 bestTarget(0.0f);
    const auto consider = [&](const glm::vec3& vertex) {
        float sx = 0.0f, sy = 0.0f;
        if (!DebugVis::projectToScreen(THE_CAMERA, vertex, sx, sy)) return;
        const float d = glm::length(cursorScreen - glm::vec2(sx, sy));
        if (d <= bestPixels) {
            bestPixels = d;
            bestTarget = vertex;
            found = true;
        }
    };
    for (const AuthoredBlock& block : MapConfigRegistry::instance().current().blocks) {
        if (!block.enabled || !block.visible ||
            isSelected({EditorObjectKind::Block, block.id})) continue;
        const glm::quat q = MimitaEditor::eulerXyzDegreesToQuat(block.rotationEuler);
        for (int corner = 0; corner < 8; ++corner) {
            const glm::vec3 local((corner & 1 ? 1.0f : -1.0f) * block.size.x * 0.5f,
                                  (corner & 2 ? 1.0f : -1.0f) * block.size.y * 0.5f,
                                  (corner & 4 ? 1.0f : -1.0f) * block.size.z * 0.5f);
            consider(block.position + MimitaEditor::rotateVector(q, local));
        }
    }
    const float worldRadius = std::clamp(
        glm::length(sourceWorld - THE_CAMERA.pos) * 0.25f, 2.0f, 32.0f);
    AABB query;
    query.min = sourceWorld - glm::vec3(worldRadius);
    query.max = sourceWorld + glm::vec3(worldRadius);
    std::vector<int> candidates;
    appendChunkTrianglesForAABB(*mimita::game::worldPtr(), query, 0.0f,
                                candidates, "map-editor-gizmo-snap");
    const auto& triangles = mimita::game::worldPtr()->collision().collisionMesh.triangles;
    for (int index : candidates) {
        if (index < 0 || index >= (int)triangles.size()) continue;
        const CollisionTriangle& tri = triangles[index];
        consider(tri.a);
        consider(tri.b);
        consider(tri.c);
    }
    if (found) outTarget = bestTarget;
    return found;
}

void MapEditor::renderMapGizmo(Camera& camera, const GizmoFrame& frame,
                               float length)
{
    if (mSelection.empty() || mMapTool == MapEditorTool::Select) return;
    EntityVisibility::setActiveMapGizmo(true);
    // Bounded render observation: proves which handle family the viewport
    // actually submitted, not merely which tool flag is stored.
    {
        static int sLastTool = -1;
        static bool sLastAboveWorld = false;
        static std::string sLastSelection;
        std::string selectionKey;
        for (const EditorObjectRef& ref : mSelection) {
            selectionKey += std::to_string((int)ref.kind) + ":" + ref.id + ";";
        }
        const int tool = static_cast<int>(mMapTool);
        const bool aboveWorld = EntityVisibility::activeMapGizmoNoDepth();
        if (tool != sLastTool || selectionKey != sLastSelection ||
            aboveWorld != sLastAboveWorld) {
            sLastTool = tool;
            sLastAboveWorld = aboveWorld;
            sLastSelection = selectionKey;
            nlohmann::json handles = nlohmann::json::array();
            if (tool == 2) handles = {"x_move", "y_move", "z_move"};
            else if (tool == 3) handles = {"x_pos", "y_pos", "z_pos",
                                           "x_neg", "y_neg", "z_neg"};
            else if (tool == 4) handles = {"x_ring", "y_ring", "z_ring"};
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.gizmo.rendered", mapId(),
                "active map gizmo handle family submitted above world", 0,
                nlohmann::json{{"tool", mapToolName()},
                               {"handles", handles},
                               {"handle_count", handles.size()},
                               {"above_world", aboveWorld},
                               {"selection_count", mSelection.size()},
                               {"length_m", length}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    const int activeHandle = mDrag.mode != DragMode::None ? mDrag.gizmoHandle
                                                          : -1;
    const auto fadeGizmo = [&](glm::vec4 color) {
        return EntityVisibility::applyFade(
            EntityVisibility::Category::MapObjects, true,
            glm::length(frame.pivot - camera.pos), color);
    };
    const glm::vec4 colors[3] = {{1.0f, 0.22f, 0.22f, 1.0f},
                                 {0.25f, 1.0f, 0.32f, 1.0f},
                                 {0.32f, 0.52f, 1.0f, 1.0f}};
    const auto colorFor = [&](int handle) {
        if (handle == activeHandle) return fadeGizmo({1.0f, 1.0f, 1.0f, 1.0f});
        if (handle == mHoverHandle && mHoverHandleValid)
            return fadeGizmo({1.0f, 0.95f, 0.35f, 1.0f});
        return fadeGizmo(colors[handle % 3]);
    };
    DebugVis::drawOverlayFilledSphere(camera, frame.pivot,
        std::max(0.08f, length * 0.035f), fadeGizmo({1.0f, 0.9f, 0.25f, 1.0f}));
    if (mMapTool == MapEditorTool::Move) {
        for (int axis = 0; axis < 3; ++axis) {
            const glm::vec4 color = colorFor(axis);
            const glm::vec3 axisDir = frame.axes[axis];
            const glm::vec3 tip = frame.pivot + axisDir * length;
            DebugVis::drawOverlayFilledBeam(camera, frame.pivot, tip,
                std::max(0.025f, length * 0.022f), color);
            DebugVis::drawOverlayFilledSphere(camera, tip, length * 0.075f, color);
        }
    } else if (mMapTool == MapEditorTool::Scale) {
        for (int id = 0; id < 6; ++id) {
            const int axis = id % 3;
            const float sign = id < 3 ? 1.0f : -1.0f;
            const glm::vec3 point = frame.pivot + frame.axes[axis] * (length * sign);
            const glm::vec4 color = colorFor(id);
            DebugVis::drawOverlayFilledBeam(camera, frame.pivot,
                frame.pivot + frame.axes[axis] * (length * 0.78f * sign),
                std::max(0.02f, length * 0.018f),
                glm::vec4(color.r, color.g, color.b, 0.8f));
            // Positive handles are slightly larger than negative handles so
            // side direction is readable without relying on color alone.
            DebugVis::drawOverlayFilledSphere(camera, point,
                length * (id < 3 ? 0.085f : 0.068f), color);
        }
    } else if (mMapTool == MapEditorTool::Rotate) {
        constexpr int kSegments = 64;
        for (int axis = 0; axis < 3; ++axis) {
            const glm::vec3 u = frame.axes[(axis + 1) % 3];
            const glm::vec3 v = frame.axes[(axis + 2) % 3];
            const glm::vec4 color = colorFor(6 + axis);
            glm::vec3 prev = frame.pivot + u * length;
            for (int s = 1; s <= kSegments; ++s) {
                const float a = (float)s / kSegments * 6.28318530718f;
                const glm::vec3 next = frame.pivot +
                    (u * std::cos(a) + v * std::sin(a)) * length;
                drawEditorLine(camera, prev, next, color);
                prev = next;
            }
        }
    }
    EntityVisibility::setActiveMapGizmo(false);
}

void MapEditor::updateMapCursorState(GLFWwindow* window)
{
    UiCursorState next = UiCursorState::Default;
    const char* reason = "default";
    if (mDrag.mode != DragMode::None) {
        next = UiCursorState::Grabbing;
        reason = "gizmo-drag";
    } else if (mLooking) {
        next = UiCursorState::CameraNavigation;
        reason = "right-mouse-camera";
    } else if (wantsTextInput()) {
        next = UiCursorState::TextEditing;
        reason = "text-focus";
    } else if (mHoverHandleValid) {
        next = UiCursorState::HoverHandle;
        reason = "gizmo-hover";
    }
    UiInputOwnership::instance().setCursorState(next, reason);
    UiInputOwnership::instance().applyCursor(window);
    switch (next) {
    case UiCursorState::HoverHandle: mCursorStateNameValue = "hover_handle"; break;
    case UiCursorState::Grabbing: mCursorStateNameValue = "grabbing"; break;
    case UiCursorState::TextEditing: mCursorStateNameValue = "text_editing"; break;
    case UiCursorState::CameraNavigation: mCursorStateNameValue = "camera_navigation"; break;
    default: mCursorStateNameValue = "default"; break;
    }
}

glm::vec3 MapEditor::nearestWorldVertex(const glm::vec3& nearPoint, float maxDistance) const
{
    if (!mimita::game::worldPtr()) return nearPoint;
    AABB query;
    query.min = nearPoint - glm::vec3(maxDistance);
    query.max = nearPoint + glm::vec3(maxDistance);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(*mimita::game::worldPtr(), query, 0.0f, candidates, "map-editor-snap");
    float best = maxDistance;
    glm::vec3 bestVertex = nearPoint;
    for (int index : candidates) {
        if (index < 0 || index >= (int)mimita::game::worldPtr()->collision().collisionMesh.triangles.size()) continue;
        const CollisionTriangle& tri = mimita::game::worldPtr()->collision().collisionMesh.triangles[index];
        const glm::vec3 verts[3] = {tri.a, tri.b, tri.c};
        for (const glm::vec3& vertex : verts) {
            const float distance = glm::length(vertex - nearPoint);
            if (distance >= gPickMinDistance && distance < best) {
                best = distance;
                bestVertex = vertex;
            }
        }
    }
    return bestVertex;
}

static bool mapEditorShiftInvertsSnap()
{
    return InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
           InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT);
}

static bool mapEditorEffectiveSnap(bool configured)
{
    return mapEditorShiftInvertsSnap() ? !configured : configured;
}

glm::vec3 MapEditor::applySnap(const glm::vec3& position)
{
    mSnapTargetValid = false;
    if (mapEditorEffectiveSnap(mVertexSnap)) {
        const glm::vec3 vertex = nearestWorldVertex(position, kVertexSnapRadius);
        if (glm::length(vertex - position) < kVertexSnapRadius) {
            mSnapTarget = vertex;
            mSnapTargetValid = true;
            return vertex;
        }
    }
    const bool ctrl =
        InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
        InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
    if (mapEditorEffectiveSnap(mGridSnap) || ctrl) {
        const float grid = std::max(0.01f, mSnapGrid);
        const glm::vec3 snapped = glm::round(position / grid) * grid;
        mSnapTarget = snapped;
        mSnapTargetValid = true;
        return snapped;
    }
    return position;
}

bool MapEditor::beginGizmoDrag(int handle, const glm::vec2& cursor,
                               bool alternate)
{
    if (mSelection.empty() || containsLiveActor(mSelection)) return false;
    mDrag = DragState{};
    mDrag.gizmoHandle = handle;
    mDrag.primary = mSelection.front();
    mDrag.refs = mSelection;
    mDrag.startMouse = cursor;
    mDrag.uniformScale = alternate;
    mDrag.symmetricScale =
        InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
        InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
    const GizmoFrame frame = mapGizmoFrame();
    mDrag.gizmoPivot = frame.pivot;
    mDrag.feedbackLocal = frame.local;
    mDrag.startCenter = frame.pivot;
    for (int i = 0; i < 3; ++i) mDrag.gizmoAxes[i] = frame.axes[i];
    mVertexTargetValid = false;
    mDrag.vertexTargetValid = false;

    if (handle == -2) {
        mDrag.mode = DragMode::Surface;
        mDrag.gizmoHandle = -1;
    } else if (mMapTool == MapEditorTool::Move) {
        mDrag.gizmoHandle = std::clamp(handle, 0, 2);
        mDrag.mode = handle == 0 ? DragMode::AxisX :
                     handle == 1 ? DragMode::AxisY : DragMode::AxisZ;
        mDrag.gizmoAxis = frame.axes[mDrag.gizmoHandle];
    } else if (mMapTool == MapEditorTool::Scale) {
        const int id = std::clamp(handle, 0, 5);
        const int axis = id % 3;
        mDrag.axisSign = id < 3 ? 1 : -1;
        mDrag.gizmoAxis = frame.axes[axis];
        mDrag.mode = id < 3
            ? (axis == 0 ? DragMode::ScaleX :
               axis == 1 ? DragMode::ScaleY : DragMode::ScaleZ)
            : (axis == 0 ? DragMode::ScaleNegX :
               axis == 1 ? DragMode::ScaleNegY : DragMode::ScaleNegZ);
        if (mDrag.uniformScale) mDrag.mode = DragMode::ScaleUniform;
    } else if (mMapTool == MapEditorTool::Rotate) {
        const int id = std::clamp(handle, 6, 8);
        const int axis = id - 6;
        mDrag.gizmoHandle = id;
        mDrag.gizmoAxis = frame.axes[axis];
        mDrag.mode = axis == 0 ? DragMode::RotateX :
                     axis == 1 ? DragMode::RotateY : DragMode::RotateZ;
    } else {
        return false;
    }

    for (const EditorObjectRef& ref : mDrag.refs) {
        mDrag.originalPositions.push_back(objectPosition(ref));
        glm::vec3 size(1.0f);
        glm::vec3 rotation(0.0f);
        if (const AuthoredBlock* block = blockFor(ref)) {
            size = block->size; rotation = block->rotationEuler;
        } else if (const MapAttachment* child = attachmentFor(ref)) {
            size = child->localScale; rotation = child->localRotation;
        } else if (ref.kind == EditorObjectKind::AuthoredActor) {
            if (const AuthoredActor* actor = MapConfigRegistry::instance().findAuthoredActor(ref.id))
                rotation.z = actor->yaw;
        } else if (const ChunkPart* part = chunkPartFor(ref)) {
            size = part->size; rotation = part->rotationEuler;
        } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
            size = goal->halfExtents;
        }
        mDrag.originalSizes.push_back(size);
        mDrag.originalRotations.push_back(rotation);
        mDrag.originalQuats.push_back(
            MimitaEditor::eulerXyzDegreesToQuat(rotation));
    }
    if (mDrag.primary.kind == EditorObjectKind::MapGLBObject)
        syncGLBOverridesFromWorld();

    // Pick the manipulated object's source corner nearest the cursor. Vertex
    // snap aligns this corner to a target vertex of any other object/world.
    if ((mDrag.primary.kind == EditorObjectKind::Block ||
         mDrag.primary.kind == EditorObjectKind::ChunkPart) &&
        !mDrag.originalSizes.empty()) {
        const glm::vec3 origin = mDrag.originalPositions.front();
        const glm::vec3 size = mDrag.originalSizes.front();
        const glm::quat q = mDrag.originalQuats.front();
        float best = std::numeric_limits<float>::max();
        glm::vec3 bestCorner(0.0f);
        for (int corner = 0; corner < 8; ++corner) {
            const glm::vec3 local((corner & 1 ? 1.0f : -1.0f) * size.x * 0.5f,
                                  (corner & 2 ? 1.0f : -1.0f) * size.y * 0.5f,
                                  (corner & 4 ? 1.0f : -1.0f) * size.z * 0.5f);
            const glm::vec3 world = origin + MimitaEditor::rotateVector(q, local);
            float sx = 0.0f, sy = 0.0f;
            const float d = DebugVis::projectToScreen(THE_CAMERA, world, sx, sy)
                ? glm::length(cursor - glm::vec2(sx, sy))
                : 1e9f;
            if (d < best) { best = d; bestCorner = world; }
        }
        mDrag.sourceVertexOffset = bestCorner - origin;
        mDrag.hasSourceVertex = true;
        mHasSourceVertex = true;
        mSourceVertex = bestCorner;
    }

    glm::vec3 rayOrigin(0.0f), rayDir(0.0f);
    const bool haveRay = rayFromCursor(rayOrigin, rayDir);
    if (mDrag.mode == DragMode::Surface) {
        glm::vec3 point(0.0f), normal(0.0f, 0.0f, 1.0f);
        if (haveRay && mSurfaceSnap &&
            rayEditorSurface(rayOrigin, rayDir, point, normal)) {
            mDrag.hasSurfacePoint = true;
            mDrag.surfacePoint = point;
            mDrag.surfaceNormal = normal;
            mDrag.surfaceGrabOffset = mDrag.gizmoPivot - point;
        } else if (haveRay) {
            // Empty-space fallback: camera-facing plane through the pivot.
            glm::vec3 normal = glm::normalize(-THE_CAMERA.front);
            float t = 0.0f;
            if (MimitaEditor::rayPlane(rayOrigin, rayDir, mDrag.gizmoPivot,
                                       normal, t) && t > 0.0f) {
                mDrag.hasSurfacePoint = true;
                mDrag.surfacePoint = rayOrigin + rayDir * t;
                mDrag.surfaceNormal = normal;
                mDrag.surfaceGrabOffset = mDrag.gizmoPivot - mDrag.surfacePoint;
            }
        }
    } else if (haveRay &&
               (mDrag.mode == DragMode::AxisX || mDrag.mode == DragMode::AxisY ||
                mDrag.mode == DragMode::AxisZ || mDrag.mode == DragMode::ScaleX ||
                mDrag.mode == DragMode::ScaleY || mDrag.mode == DragMode::ScaleZ ||
                mDrag.mode == DragMode::ScaleNegX ||
                mDrag.mode == DragMode::ScaleNegY ||
                mDrag.mode == DragMode::ScaleNegZ ||
                mDrag.mode == DragMode::ScaleUniform)) {
        mDrag.startAxisParam = MimitaEditor::closestAxisParameter(
            rayOrigin, rayDir, mDrag.gizmoPivot, mDrag.gizmoAxis);
        mDrag.hasAxisParam = true;
    } else if (mDrag.mode == DragMode::RotateX ||
               mDrag.mode == DragMode::RotateY ||
               mDrag.mode == DragMode::RotateZ) {
        float cx = 0.0f, cy = 0.0f;
        if (DebugVis::projectToScreen(THE_CAMERA, mDrag.gizmoPivot, cx, cy)) {
            mDrag.rotateCenterScreen = {cx, cy};
            mDrag.rotateLastAngle = MimitaEditor::screenAngle({cx, cy}, cursor);
            mDrag.rotateAccumulated = 0.0f;
            mDrag.rotationScreenSign = glm::dot(mDrag.gizmoAxis, THE_CAMERA.front) >= 0.0f ? 1.0f : -1.0f;
        }
    }

    mDrag.pendingUndo = MapConfigRegistry::instance().snapshotAuthored();
    mDrag.hasPendingUndo = true;
    mDrag.moved = false;
    UiInputOwnership::instance().beginPointerCapture("map-editor.gizmo");
    UiInputOwnership::instance().setCursorState(UiCursorState::Grabbing,
                                                "gizmo-drag-start");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.gizmo.drag.started", mDrag.primary.id,
        "viewport gizmo manipulation started", 0,
        nlohmann::json{{"map_id", mapId()}, {"tool", mapToolName()},
                       {"handle", handle}, {"selection_count", mSelection.size()},
                       {"pivot", {mDrag.gizmoPivot.x, mDrag.gizmoPivot.y,
                                  mDrag.gizmoPivot.z}},
                       {"uniform", mDrag.uniformScale},
                       {"symmetric", mDrag.symmetricScale}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

void MapEditor::updateGizmoDrag(const glm::vec2& cursor)
{
    if (mDrag.mode == DragMode::None) return;
    const auto applyDelta = [&](glm::vec3 delta) {
        bool vertexSnapped = false;
        if (mDrag.hasSourceVertex && mapEditorEffectiveSnap(mVertexSnap)) {
            const glm::vec3 tentativeSource = mDrag.originalPositions.front() +
                delta + mDrag.sourceVertexOffset;
            const glm::vec3 tentativeSourceWorld = tentativeSource;
            glm::vec3 candidate(0.0f);
            if (findVertexSnap(tentativeSourceWorld, cursor, candidate)) {
                const MapEditorConfigData& cfg =
                    MapEditorConfig::instance().data();
                float candidateDist = std::numeric_limits<float>::max();
                float currentDist = std::numeric_limits<float>::max();
                float sx = 0.0f, sy = 0.0f;
                if (DebugVis::projectToScreen(THE_CAMERA, candidate, sx, sy))
                    candidateDist = glm::length(cursor - glm::vec2(sx, sy));
                bool keepCurrent = false;
                if (mDrag.vertexTargetValid) {
                    if (DebugVis::projectToScreen(
                            THE_CAMERA, mDrag.vertexTarget, sx, sy)) {
                        currentDist = glm::length(cursor - glm::vec2(sx, sy));
                        keepCurrent = currentDist <= cfg.vertexSnapReleasePixels &&
                            candidateDist + cfg.vertexSnapHysteresisPixels >=
                                currentDist;
                    }
                }
                if (!keepCurrent) {
                    mDrag.vertexTarget = candidate;
                    mDrag.vertexTargetValid = true;
                }
                delta += mDrag.vertexTarget - tentativeSourceWorld;
                vertexSnapped = true;
                mVertexTarget = mDrag.vertexTarget;
                mVertexTargetValid = true;
            } else if (mDrag.vertexTargetValid) {
                const MapEditorConfigData& cfg =
                    MapEditorConfig::instance().data();
                float sx = 0.0f, sy = 0.0f;
                float currentDist = std::numeric_limits<float>::max();
                if (DebugVis::projectToScreen(
                        THE_CAMERA, mDrag.vertexTarget, sx, sy))
                    currentDist = glm::length(cursor - glm::vec2(sx, sy));
                if (currentDist <= cfg.vertexSnapReleasePixels) {
                    delta += mDrag.vertexTarget - tentativeSourceWorld;
                    vertexSnapped = true;
                    mVertexTarget = mDrag.vertexTarget;
                    mVertexTargetValid = true;
                } else {
                    mDrag.vertexTargetValid = false;
                    mVertexTargetValid = false;
                }
            } else {
                mVertexTargetValid = false;
            }
        }
        if (mapEditorEffectiveSnap(mGridSnap) && !vertexSnapped) {
            const glm::vec3 target = mDrag.gizmoPivot + delta;
            const float g = std::max(0.001f, mSnapGrid);
            const glm::vec3 snapped = glm::round(target / g) * g;
            delta += snapped - target;
        }
        mDrag.feedbackDelta = delta;
        mDrag.moved = true;
        for (size_t i = 0; i < mDrag.refs.size() &&
                           i < mDrag.originalPositions.size(); ++i) {
            setObjectPosition(mDrag.refs[i], mDrag.originalPositions[i] + delta);
        }
        mSourceVertex = mDrag.originalPositions.front() + delta +
                        mDrag.sourceVertexOffset;
    };

    glm::vec3 rayOrigin(0.0f), rayDir(0.0f);
    const bool haveRay = rayFromCursor(rayOrigin, rayDir);

    if (mDrag.mode == DragMode::AxisX || mDrag.mode == DragMode::AxisY ||
        mDrag.mode == DragMode::AxisZ) {
        if (!haveRay || !mDrag.hasAxisParam) return;
        const float param = MimitaEditor::closestAxisParameter(
            rayOrigin, rayDir, mDrag.gizmoPivot, mDrag.gizmoAxis);
        glm::vec3 delta = mDrag.gizmoAxis * (param - mDrag.startAxisParam);
        applyDelta(delta);
    } else if (mDrag.mode == DragMode::Surface) {
        if (!mDrag.hasSurfacePoint || !haveRay) return;
        glm::vec3 point(0.0f), normal(0.0f);
        bool hit = false;
        if (mapEditorEffectiveSnap(mSurfaceSnap) &&
            rayEditorSurface(rayOrigin, rayDir, point, normal)) {
            hit = true;
        } else {
            float t = 0.0f;
            if (MimitaEditor::rayPlane(rayOrigin, rayDir, mDrag.surfacePoint,
                                       mDrag.surfaceNormal, t) && t > 0.0f) {
                point = rayOrigin + rayDir * t;
                hit = true;
            }
        }
        if (!hit) return;
        glm::vec3 delta = (point + mDrag.surfaceGrabOffset) - mDrag.gizmoPivot;
        applyDelta(delta);
    } else if (mDrag.mode == DragMode::ScaleX ||
               mDrag.mode == DragMode::ScaleY ||
               mDrag.mode == DragMode::ScaleZ ||
               mDrag.mode == DragMode::ScaleNegX ||
               mDrag.mode == DragMode::ScaleNegY ||
               mDrag.mode == DragMode::ScaleNegZ ||
               mDrag.mode == DragMode::ScaleUniform) {
        if (!haveRay || !mDrag.hasAxisParam) return;
        const int axis = mDrag.gizmoHandle % 3;
        const float param = MimitaEditor::closestAxisParameter(
            rayOrigin, rayDir, mDrag.gizmoPivot, mDrag.gizmoAxis);
        const float d = param - mDrag.startAxisParam;
        if (mDrag.mode == DragMode::ScaleUniform) {
            const float original = std::max(0.05f, mDrag.originalSizes.front()[axis]);
            float newAxisSize = std::max(0.05f, original + mDrag.axisSign * d);
            if (mapEditorEffectiveSnap(mScaleSnap)) {
                newAxisSize = std::max(0.05f, MimitaEditor::snapScalar(
                    newAxisSize, mScaleSnapGrid));
            }
            const float factor = std::clamp(newAxisSize / original, 0.01f, 1000.0f);
            mDrag.feedbackDelta = mDrag.originalSizes.front() * (factor - 1.0f);
            for (size_t i = 0; i < mDrag.refs.size(); ++i) {
                const EditorObjectRef& ref = mDrag.refs[i];
                const glm::vec3 position = mDrag.gizmoPivot +
                    (mDrag.originalPositions[i] - mDrag.gizmoPivot) * factor;
                setObjectPosition(ref, position);
                glm::vec3 size = mDrag.originalSizes[i] * factor;
                size = glm::max(glm::vec3(0.05f), size);
                if (ref.kind == EditorObjectKind::Block) {
                    if (auto* block = MapConfigRegistry::instance().findBlockMutable(ref.id))
                        block->size = size;
                } else if (ref.kind == EditorObjectKind::Attachment) {
                    setObjectScale(ref, size);
                } else if (ChunkPart* part = chunkPartFor(ref)) {
                    part->size = size;
                    refreshPreviewChunk();
                } else if (ref.kind == EditorObjectKind::GoalVolume) {
                    if (ArenaGoalConfig* goal = findArenaGoalMutable(
                            MapConfigRegistry::instance().currentMutable(), ref.id))
                        goal->halfExtents = glm::max(glm::vec3(0.05f), size);
                }
            }
        } else {
            for (size_t i = 0; i < mDrag.refs.size(); ++i) {
                const EditorObjectRef& ref = mDrag.refs[i];
                glm::vec3 size = mDrag.originalSizes[i];
                float sizeDelta = 0.0f;
                float centerShift = 0.0f;
                if (mDrag.symmetricScale) {
                    MimitaEditor::symmetricScaleDelta(d, mDrag.axisSign, sizeDelta);
                    centerShift = 0.0f;
                } else {
                    MimitaEditor::oneSidedScaleDelta(d, mDrag.axisSign,
                                                     sizeDelta, centerShift);
                }
                float newSize = std::max(0.05f, size[axis] + sizeDelta);
                if (mapEditorEffectiveSnap(mScaleSnap))
                    newSize = std::max(0.05f, MimitaEditor::snapScalar(
                        newSize, mScaleSnapGrid));
                const float actualDelta = newSize - size[axis];
                if (i == 0) {
                    mDrag.feedbackDelta = glm::vec3(0.0f);
                    mDrag.feedbackDelta[axis] = actualDelta;
                }
                size[axis] = newSize;
                if (!mDrag.symmetricScale)
                    centerShift = mDrag.axisSign * actualDelta * 0.5f;
                const glm::vec3 position = mDrag.originalPositions[i] +
                    mDrag.gizmoAxis * centerShift;
                setObjectPosition(ref, position);
                if (ref.kind == EditorObjectKind::Block) {
                    if (auto* block = MapConfigRegistry::instance().findBlockMutable(ref.id))
                        block->size = size;
                } else if (ref.kind == EditorObjectKind::Attachment) {
                    setObjectScale(ref, size);
                } else if (ChunkPart* part = chunkPartFor(ref)) {
                    part->size = size;
                    refreshPreviewChunk();
                } else if (ref.kind == EditorObjectKind::GoalVolume) {
                    if (ArenaGoalConfig* goal = findArenaGoalMutable(
                            MapConfigRegistry::instance().currentMutable(), ref.id))
                        goal->halfExtents = glm::max(glm::vec3(0.05f), size);
                }
            }
        }
        mDrag.moved = true;
    } else if (mDrag.mode == DragMode::RotateX ||
               mDrag.mode == DragMode::RotateY ||
               mDrag.mode == DragMode::RotateZ) {
        const float current = MimitaEditor::screenAngle(
            mDrag.rotateCenterScreen, cursor);
        mDrag.rotateAccumulated += mDrag.rotationScreenSign *
            MimitaEditor::wrapAngleRadians(current - mDrag.rotateLastAngle);
        mDrag.rotateLastAngle = current;
        float degrees = glm::degrees(mDrag.rotateAccumulated);
        if (mapEditorEffectiveSnap(mAngleSnap))
            degrees = MimitaEditor::snapScalar(degrees, mAngleSnapDegrees);
        mDrag.lastRotationDegrees = degrees;
        {
            float normalized = std::fmod(degrees, 360.0f);
            if (normalized < 0.0f) normalized += 360.0f;
            char feedback[64];
            std::snprintf(feedback, sizeof(feedback), "rotate %.1f deg",
                          normalized);
            mStatus = feedback;
        }
        const glm::quat dq = glm::angleAxis(
            glm::radians(degrees), glm::normalize(mDrag.gizmoAxis));
        for (size_t i = 0; i < mDrag.refs.size(); ++i) {
            const EditorObjectRef& ref = mDrag.refs[i];
            const glm::vec3 position = mDrag.gizmoPivot +
                MimitaEditor::rotateVector(dq,
                    mDrag.originalPositions[i] - mDrag.gizmoPivot);
            setObjectPosition(ref, position);
            const glm::quat q = dq * mDrag.originalQuats[i];
            if (ref.kind == EditorObjectKind::Block) {
                if (auto* block = MapConfigRegistry::instance().findBlockMutable(ref.id))
                    block->rotationEuler = MimitaEditor::quatToEulerXyzDegrees(q);
            } else if (ChunkPart* part = chunkPartFor(ref)) {
                part->rotationEuler = MimitaEditor::quatToEulerXyzDegrees(q);
                refreshPreviewChunk();
            } else if (ref.kind == EditorObjectKind::AuthoredActor) {
                if (std::abs(mDrag.gizmoAxis.z) > 0.9f)
                    setObjectRotation(ref, glm::vec3(0.0f, 0.0f, mDrag.originalRotations[i].z + degrees));
            } else if (ref.kind == EditorObjectKind::Attachment) {
                const MapAttachment* child = attachmentFor(ref);
                if (child) {
                    const glm::mat4 parent = attachmentWorldTransformMatrix(*child) *
                        glm::inverse(attachmentLocalTransformMatrix(*child));
                    const glm::mat3 basis(glm::normalize(glm::vec3(parent[0])),
                                          glm::normalize(glm::vec3(parent[1])),
                                          glm::normalize(glm::vec3(parent[2])));
                    const glm::quat parentQ = glm::quat_cast(basis);
                    const glm::quat localQ = glm::inverse(parentQ) * dq * parentQ * mDrag.originalQuats[i];
                    setObjectRotation(ref, MimitaEditor::quatToEulerXyzDegrees(localQ));
                }
            } else if (ref.kind == EditorObjectKind::Vehicle) {
                if (auto* vehicle = MapConfigRegistry::instance().findVehicleMutable(ref.id))
                    if (std::abs(mDrag.gizmoAxis.z) > 0.9f)
                        vehicle->yaw += glm::radians(degrees);
            } else if (ref.kind == EditorObjectKind::Entity) {
                if (auto* entity = MapConfigRegistry::instance().findEntityMutable(ref.id))
                    if (std::abs(mDrag.gizmoAxis.z) > 0.9f)
                        entity->yaw += degrees;
            }
        }
        mDrag.moved = true;
    }
    ++mDrag.previewUpdates;
    MapConfigRegistry::instance().markChanged();
}

void MapEditor::beginDrag(const EditorObjectRef& primary, DragMode mode,
                          const glm::vec3& startPoint)
{
    if (containsLiveActor(mSelection) || primary.kind == EditorObjectKind::Actor) return;
    mDrag = DragState{};
    mDrag.mode = mode;
    mDrag.primary = primary;
    mDrag.startPoint = startPoint;
    mDrag.startCenter = selectionCenter();
    mDrag.startMouse = cursorScreen(nullptr, mMouseX, mMouseY);
    mDrag.refs = mSelection;
    if (mDrag.refs.empty()) mDrag.refs.push_back(primary);
    for (const auto& ref : mDrag.refs) {
        mDrag.originalPositions.push_back(objectPosition(ref));
        if (const auto* block = blockFor(ref)) mDrag.originalSizes.push_back(block->size);
        else if (const auto* part = chunkPartFor(ref)) mDrag.originalSizes.push_back(part->size);
        else if (const auto* goal = goalFor(ref)) mDrag.originalSizes.push_back(goal->halfExtents);
        else mDrag.originalSizes.push_back(glm::vec3(0.0f));
        if (const auto* block = blockFor(ref))
            mDrag.originalRotations.push_back(block->rotationEuler);
        else
            mDrag.originalRotations.push_back(glm::vec3(0.0f));
    }
    if (primary.kind == EditorObjectKind::MapGLBObject)
        syncGLBOverridesFromWorld();
    mDrag.pendingUndo = MapConfigRegistry::instance().snapshotAuthored();
    mDrag.hasPendingUndo = true;
    mDrag.moved = false;
}

void MapEditor::updateDrag()
{
    if (mDrag.mode == DragMode::None) return;
    const glm::vec2 cursor = cursorScreen(nullptr, mMouseX, mMouseY);
    const glm::vec2 mouseDelta = cursor - mDrag.startMouse;
    const float viewDepth = std::max(0.1f,
        glm::dot(mDrag.startCenter - THE_CAMERA.pos, THE_CAMERA.front));
    const float halfFov = glm::radians(std::max(1.0f, THE_CAMERA.fov) * 0.5f);
    const float unitsPerPixel = 2.0f * viewDepth * std::tan(halfFov) /
        std::max(1.0f, screenHeight());

    glm::vec3 delta(0.0f);
    bool moduleHandled = false;
    if (ModuleHost::instance().mapEditorLoaded()) {
        mimita_map_editor::DragMathV1 input{};
        input.mode = mDrag.mode == DragMode::ObjectPlane
            ? 0 : static_cast<int>(mDrag.mode) - 1;
        input.mouseDelta[0] = mouseDelta.x;
        input.mouseDelta[1] = mouseDelta.y;
        input.cameraRight[0] = THE_CAMERA.right.x;
        input.cameraRight[1] = THE_CAMERA.right.y;
        input.cameraRight[2] = THE_CAMERA.right.z;
        input.cameraUp[0] = THE_CAMERA.up.x;
        input.cameraUp[1] = THE_CAMERA.up.y;
        input.cameraUp[2] = THE_CAMERA.up.z;
        input.unitsPerPixel = unitsPerPixel;
        input.handleLength = mapGizmoLength(mDrag.startCenter);

        bool haveAxisScreen = mDrag.mode == DragMode::ObjectPlane;
        if (!haveAxisScreen) {
            const glm::vec3 axis =
                mDrag.mode == DragMode::AxisX || mDrag.mode == DragMode::ScaleX
                    ? glm::vec3(1, 0, 0)
                    : mDrag.mode == DragMode::AxisY ||
                              mDrag.mode == DragMode::ScaleY
                          ? glm::vec3(0, 1, 0)
                          : glm::vec3(0, 0, 1);
            float cx = 0.0f, cy = 0.0f, ex = 0.0f, ey = 0.0f;
            const float sign =
                mDrag.mode == DragMode::ScaleX ||
                        mDrag.mode == DragMode::ScaleY ||
                        mDrag.mode == DragMode::ScaleZ
                    ? -1.0f : 1.0f;
            if (DebugVis::projectToScreen(THE_CAMERA, mDrag.startCenter, cx, cy) &&
                DebugVis::projectToScreenUnclamped(THE_CAMERA,
                    mDrag.startCenter + axis * input.handleLength * sign, ex, ey)) {
                input.axisScreen[0] = ex - cx;
                input.axisScreen[1] = ey - cy;
                haveAxisScreen = true;
            }
        }
        if (haveAxisScreen) {
            float moduleDelta[3] = {0.0f, 0.0f, 0.0f};
            moduleHandled = ModuleHost::instance().mapEditorComputeDragDelta(
                &input, moduleDelta);
            if (moduleHandled)
                delta = glm::vec3(moduleDelta[0], moduleDelta[1], moduleDelta[2]);
        }
    }
    if (!moduleHandled) {
        if (mDrag.mode == DragMode::ObjectPlane) {
            delta = THE_CAMERA.right * (mouseDelta.x * unitsPerPixel) +
                    THE_CAMERA.up * (-mouseDelta.y * unitsPerPixel);
        } else {
            const glm::vec3 axis = mDrag.mode == DragMode::AxisX || mDrag.mode == DragMode::ScaleX ? glm::vec3(1, 0, 0) :
                                   mDrag.mode == DragMode::AxisY || mDrag.mode == DragMode::ScaleY ? glm::vec3(0, 1, 0) :
                                                                   glm::vec3(0, 0, 1);
            float cx = 0.0f, cy = 0.0f, ex = 0.0f, ey = 0.0f;
            const float handleLength = mapGizmoLength(mDrag.startCenter);
            if (DebugVis::projectToScreen(THE_CAMERA, mDrag.startCenter, cx, cy) &&
                DebugVis::projectToScreenUnclamped(THE_CAMERA,
                    mDrag.startCenter + axis * handleLength *
                        (mDrag.mode == DragMode::ScaleX || mDrag.mode == DragMode::ScaleY ||
                         mDrag.mode == DragMode::ScaleZ ? -1.0f : 1.0f), ex, ey)) {
                const glm::vec2 axisScreen(ex - cx, ey - cy);
                const float axisScreenLength = glm::length(axisScreen);
                if (axisScreenLength > 1.0f) {
                    const float alongPixels = glm::dot(mouseDelta, axisScreen / axisScreenLength);
                    delta = axis * (alongPixels * handleLength / axisScreenLength);
                }
            }
        }
    }

    const bool scaling = mDrag.mode == DragMode::ScaleX ||
        mDrag.mode == DragMode::ScaleY || mDrag.mode == DragMode::ScaleZ;
    if (scaling) {
        const int axis = mDrag.mode == DragMode::ScaleX ? 0 :
            mDrag.mode == DragMode::ScaleY ? 1 : 2;
        if (std::abs(delta[axis]) > 0.0005f) mDrag.moved = true;
        for (size_t i = 0; i < mDrag.refs.size(); ++i) {
            glm::vec3 size = mDrag.originalSizes[i];
            size[axis] = std::max(0.05f, size[axis] + delta[axis] * 2.0f);
            const EditorObjectRef& ref = mDrag.refs[i];
            if (ref.kind == EditorObjectKind::Block) {
                if (auto* block = MapConfigRegistry::instance().findBlockMutable(ref.id))
                    block->size = size;
            } else if (ChunkPart* part = chunkPartFor(ref)) {
                part->size = size;
                refreshPreviewChunk();
            } else if (ref.kind == EditorObjectKind::GoalVolume) {
                MapConfigRegistry& registry = MapConfigRegistry::instance();
                if (ArenaGoalConfig* goal =
                        findArenaGoalMutable(registry.currentMutable(), ref.id))
                    goal->halfExtents = glm::max(glm::vec3(0.05f), size);
            }
        }
        MapConfigRegistry::instance().markChanged();
        return;
    }

    glm::vec3 targetCenter = mDrag.startCenter + delta;
    targetCenter = applySnap(targetCenter);
    delta = targetCenter - mDrag.startCenter;
    if (glm::length(delta) > 0.0005f) mDrag.moved = true;

    for (size_t i = 0; i < mDrag.refs.size(); ++i) {
        const EditorObjectRef& ref = mDrag.refs[i];
        const glm::vec3 original = i < mDrag.originalPositions.size()
            ? mDrag.originalPositions[i] : objectPosition(ref);
        setObjectPosition(ref, original + delta);
    }
    MapConfigRegistry::instance().markChanged();
}

void MapEditor::endDrag(bool commit)
{
    if (mDrag.mode == DragMode::None) return;
    const bool moved = mDrag.moved;
    static uint64_t sGestureCounter = 0;
    const uint64_t gestureId = ++sGestureCounter;
    const std::string gestureKind = mDrag.primary.kind == EditorObjectKind::Block
        ? "block" : mDrag.primary.kind == EditorObjectKind::ChunkPart
            ? "chunk_part" : kindName(mDrag.primary.kind);
    const std::string gestureMode = mDrag.mode == DragMode::Surface
        ? "surface_select" :
        (mDrag.mode == DragMode::RotateX || mDrag.mode == DragMode::RotateY ||
         mDrag.mode == DragMode::RotateZ) ? "rotate" :
        (mDrag.mode == DragMode::ScaleX || mDrag.mode == DragMode::ScaleY ||
         mDrag.mode == DragMode::ScaleZ || mDrag.mode == DragMode::ScaleNegX ||
         mDrag.mode == DragMode::ScaleNegY || mDrag.mode == DragMode::ScaleNegZ ||
         mDrag.mode == DragMode::ScaleUniform) ? "scale" : "move";
    const glm::vec3 gestureFrom = mDrag.originalPositions.empty()
        ? glm::vec3(0.0f) : mDrag.originalPositions.front();
    const glm::vec3 gestureTo = objectPosition(mDrag.primary);
    const int previewUpdates = mDrag.previewUpdates;
    if (commit && moved && (mDrag.mode == DragMode::AxisX ||
        mDrag.mode == DragMode::AxisY || mDrag.mode == DragMode::AxisZ)) {
        float px = 0.0f, py = 0.0f, ex = 0.0f, ey = 0.0f;
        const glm::vec2 endCursor = cursorScreen(nullptr, mMouseX, mMouseY);
        const bool projected = DebugVis::projectToScreenUnclamped(
            THE_CAMERA, mDrag.gizmoPivot, px, py) &&
            DebugVis::projectToScreenUnclamped(THE_CAMERA,
                mDrag.gizmoPivot + mDrag.gizmoAxis, ex, ey);
        const float pointerAlong = glm::dot(endCursor - mDrag.startMouse,
                                             glm::vec2(ex - px, ey - py));
        const float appliedAlong = glm::dot(gestureTo - gestureFrom, mDrag.gizmoAxis);
        if (projected && std::abs(pointerAlong) > 1e-4f && std::abs(appliedAlong) > 1e-4f) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.gizmo.direction.checked", mDrag.primary.id,
                "signed pointer direction compared with applied transform", 0,
                {{"rule", "R-MAP-EDITOR-GIZMO-01"}, {"gesture_id", gestureId},
                 {"axis", mDrag.gizmoHandle % 3}, {"local", mDrag.feedbackLocal},
                 {"pointer_start", {mDrag.startMouse.x, mDrag.startMouse.y}},
                 {"pointer_end", {endCursor.x, endCursor.y}},
                 {"axis_world", {mDrag.gizmoAxis.x, mDrag.gizmoAxis.y, mDrag.gizmoAxis.z}},
                 {"pointer_along", pointerAlong}, {"applied_m", appliedAlong},
                 {"direction", pointerAlong > 0.0f ? "toward" : "away"},
                 {"direction_matches", pointerAlong * appliedAlong > 0.0f}},
                __FILE__, __LINE__, __func__);
        }
    }
    if (commit && moved && mDrag.primary.kind == EditorObjectKind::BombSite) {
        const glm::vec3 finalPosition = objectPosition(mDrag.primary);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.bombsite-drag.committed", mDrag.primary.id,
            "bomb site moved through viewport drag", 0,
            {{"site", mDrag.primary.id},
             {"from", {mDrag.originalPositions.front().x,
                         mDrag.originalPositions.front().y,
                         mDrag.originalPositions.front().z}},
             {"to", {finalPosition.x, finalPosition.y, finalPosition.z}}},
            __FILE__, __LINE__, __func__);
    }
    if (commit && moved && mDrag.primary.kind == EditorObjectKind::GoalVolume &&
        !mDrag.originalPositions.empty()) {
        const glm::vec3 finalPosition = objectPosition(mDrag.primary);
        const ArenaGoalConfig* goal = goalFor(mDrag.primary);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.transform.committed", mDrag.primary.id,
            "goal volume moved through viewport transform", 0,
            {{"map_id", mapId()}, {"kind", "goal_volume"},
             {"goal_id", mDrag.primary.id},
             {"field", "center"},
             {"before", {mDrag.originalPositions.front().x,
                         mDrag.originalPositions.front().y,
                         mDrag.originalPositions.front().z}},
             {"after", {finalPosition.x, finalPosition.y, finalPosition.z}},
             {"team", goal ? goal->team : std::string{}},
             {"half_extents", goal ? std::vector<float>{goal->halfExtents.x,
                                                       goal->halfExtents.y,
                                                       goal->halfExtents.z}
                                   : std::vector<float>{}},
             {"facing", goal ? std::vector<float>{goal->facing.x,
                                                   goal->facing.y,
                                                   goal->facing.z}
                              : std::vector<float>{}},
             {"enabled", goal ? goal->enabled : false},
             {"revision", MapConfigRegistry::instance().revision()},
             {"result", "applied"}},
            __FILE__, __LINE__, __func__);
    }
    if (commit && moved && mDrag.hasPendingUndo) {
        mUndo.push_back(std::move(mDrag.pendingUndo));
        mUndoLabels.push_back("transform " + describeSelection());
        if (mUndo.size() > kMaxHistory) {
            mUndo.erase(mUndo.begin());
            mUndoLabels.erase(mUndoLabels.begin());
        }
        mRedo.clear();
        mRedoLabels.clear();
    } else if (!commit && mDrag.hasPendingUndo) {
        MapConfigRegistry::instance().restoreAuthored(mDrag.pendingUndo);
        if (selectionHasGLBObjects())
            applyGLBOverridesToWorld();
        if (selectionHasBlocks()) {
            rebuildAuthoredRenderGeometry();
            mCollisionDirty = true;
        }
        refreshPreviewChunk();
    }

    if (commit && moved) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.transform.committed", mDrag.primary.id,
            "viewport transform committed as one durable undoable edit", 0,
            nlohmann::json{
                {"map_id", mapId()}, {"project_id", currentWorldProjectId()},
                {"gesture_id", gestureId},
                {"kind", gestureKind}, {"id", mDrag.primary.id},
                {"transform_mode", gestureMode},
                {"from_transform", {gestureFrom.x, gestureFrom.y, gestureFrom.z}},
                {"to_transform", {gestureTo.x, gestureTo.y, gestureTo.z}},
                {"selection_count", mSelection.size()},
                {"preview_updates", previewUpdates},
                {"revision", MapConfigRegistry::instance().revision()},
                {"result", "applied"}},
            __FILE__, __LINE__, __FUNCTION__);
    } else if (!commit) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.transform.cancelled", mDrag.primary.id,
            "viewport transform cancelled and previous authored state restored", 0,
            nlohmann::json{
                {"map_id", mapId()}, {"gesture_id", gestureId},
                {"kind", gestureKind}, {"id", mDrag.primary.id},
                {"transform_mode", gestureMode},
                {"preview_updates", previewUpdates},
                {"restored", true},
                {"revision", MapConfigRegistry::instance().revision()}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    AABB movedOldBounds;
    AABB movedNewBounds;
    bool movedGLB = false;
    movedOldBounds.min = movedNewBounds.min = glm::vec3(std::numeric_limits<float>::max());
    movedOldBounds.max = movedNewBounds.max = glm::vec3(std::numeric_limits<float>::lowest());
    if (moved && commit && mimita::game::worldPtr()) {
        for (size_t i = 0; i < mDrag.refs.size() && i < mDrag.originalPositions.size(); ++i) {
            const EditorObjectRef& ref = mDrag.refs[i];
            if (ref.kind != EditorObjectKind::MapGLBObject) continue;
            const MapGLBObject* object = mapObjectFor(ref);
            if (!object) continue;
            const glm::vec3 delta = glm::vec3(object->transform[3]) - mDrag.originalPositions[i];
            movedOldBounds.min = glm::min(movedOldBounds.min, object->boundsMin - delta);
            movedOldBounds.max = glm::max(movedOldBounds.max, object->boundsMax - delta);
            movedNewBounds.min = glm::min(movedNewBounds.min, object->boundsMin);
            movedNewBounds.max = glm::max(movedNewBounds.max, object->boundsMax);
            movedGLB = true;
        }
    }

    const bool hadChunkPart = std::any_of(
        mDrag.refs.begin(), mDrag.refs.end(),
        [](const EditorObjectRef& ref) {
            return ref.kind == EditorObjectKind::ChunkPart;
        });
    mDrag = DragState{};
    mVertexTargetValid = false;
    mHasSourceVertex = false;
    mHoverHandle = -1;
    mHoverHandleValid = false;
    UiInputOwnership::instance().endPointerCapture("map-editor.gizmo");
    if (moved && commit) {
        if (movedGLB)
            updateCollisionForMovedObject(*mimita::game::worldPtr(), movedOldBounds, movedNewBounds);
        if (selectionHasBlocks()) {
            rebuildAuthoredRenderGeometry();
            mCollisionDirty = true;
        }
        if (hadChunkPart) refreshPreviewChunk();
        mLastEditTime = glfwGetTime();
        notify("transformed " + std::to_string(mSelection.size()) + " object(s)");
    }
}

void MapEditor::pushUndo(const std::string& label)
{
    mLastEditTime = glfwGetTime();
    mUndo.push_back(MapConfigRegistry::instance().snapshotAuthored());
    mUndoLabels.push_back(label);
    if (mUndo.size() > kMaxHistory) {
        mUndo.erase(mUndo.begin());
        mUndoLabels.erase(mUndoLabels.begin());
    }
    mRedo.clear();
    mRedoLabels.clear();
}

void MapEditor::undo()
{
    if (mUndo.empty()) {
        notify("undo: no history");
        return;
    }
    if (mBooleanPreviewValid)
    {
        mBooleanPreviewValid = false;
        mBooleanPreviewOperation.clear();
        mBooleanPreviewBaseId.clear();
        mBooleanPreviewOperandId.clear();
        mBooleanPreviewBlock = AuthoredBlock{};
    }
    const std::string label = mUndoLabels.back();
    mRedo.push_back(MapConfigRegistry::instance().snapshotAuthored());
    mRedoLabels.push_back(label);
    MapConfigRegistry::instance().restoreAuthored(mUndo.back());
    mUndo.pop_back();
    mUndoLabels.pop_back();
    if (label.rfind("edit generation", 0) == 0)
        syncGenerationZoneProfile(MapConfigRegistry::instance().current());
    pruneSelectionAfterHistory();
    applyGLBOverridesToWorld();
    if (!MapConfigRegistry::instance().blocks().empty()) {
        rebuildAuthoredRenderGeometry();
        mCollisionDirty = true;
    }
    mLastEditTime = glfwGetTime();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.undo.applied", label, "editor undo transaction applied", 0,
        {{"map_id", mapId()}, {"label", label},
         {"revision", MapConfigRegistry::instance().revision()},
         {"selection_count", mSelection.size()},
         {"history_remaining", mUndo.size()}},
        __FILE__, __LINE__, __func__);
    notify("undo: " + label);
}

void MapEditor::pruneSelectionAfterHistory()
{
    mSelection.erase(std::remove_if(mSelection.begin(), mSelection.end(),
        [&](const EditorObjectRef& ref) {
            return !editorObjectRefAvailable(ref);
        }), mSelection.end());
    if (mSelection.empty()) mPropertyOwnerValid = false;
}

void MapEditor::redo()
{
    if (mRedo.empty()) {
        notify("redo: no history");
        return;
    }
    if (mBooleanPreviewValid)
    {
        mBooleanPreviewValid = false;
        mBooleanPreviewOperation.clear();
        mBooleanPreviewBaseId.clear();
        mBooleanPreviewOperandId.clear();
        mBooleanPreviewBlock = AuthoredBlock{};
    }
    const std::string label = mRedoLabels.back();
    mUndo.push_back(MapConfigRegistry::instance().snapshotAuthored());
    mUndoLabels.push_back(label);
    MapConfigRegistry::instance().restoreAuthored(mRedo.back());
    mRedo.pop_back();
    mRedoLabels.pop_back();
    if (label.rfind("edit generation", 0) == 0)
        syncGenerationZoneProfile(MapConfigRegistry::instance().current());
    pruneSelectionAfterHistory();
    applyGLBOverridesToWorld();
    if (!MapConfigRegistry::instance().blocks().empty()) {
        rebuildAuthoredRenderGeometry();
        mCollisionDirty = true;
    }
    mLastEditTime = glfwGetTime();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.redo.applied", label, "editor redo transaction applied", 0,
        {{"map_id", mapId()}, {"label", label},
         {"revision", MapConfigRegistry::instance().revision()},
         {"selection_count", mSelection.size()},
         {"history_remaining", mRedo.size()}},
        __FILE__, __LINE__, __func__);
    notify("redo: " + label);
}

std::string MapEditor::kindName(EditorObjectKind kind)
{
    switch (kind) {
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

std::string MapEditor::describeRef(const EditorObjectRef& ref) const
{
    return kindName(ref.kind) + " " + ref.id;
}

std::string MapEditor::describeSelection() const
{
    if (mSelection.empty()) return "nothing";
    if (mSelection.size() == 1) return describeRef(mSelection.front());
    std::string out = std::to_string(mSelection.size()) + " objects: ";
    for (size_t i = 0; i < mSelection.size(); ++i) {
        if (i > 0) out += ", ";
        out += describeRef(mSelection[i]);
    }
    return out;
}

EditorObjectKind MapEditor::objectKindFromName(const std::string& kind)
{
    if (kind == "block") return EditorObjectKind::Block;
    if (kind == "entity") return EditorObjectKind::Entity;
    if (kind == "vehicle") return EditorObjectKind::Vehicle;
    if (kind == "bombsite") return EditorObjectKind::BombSite;
    if (kind == "route") return EditorObjectKind::PayloadRoutePoint;
    if (kind == "cart") return EditorObjectKind::PayloadCartOrigin;
    if (kind == "glb") return EditorObjectKind::MapGLBObject;
    if (kind == "chunk_part") return EditorObjectKind::ChunkPart;
    if (kind == "chunk_connector") return EditorObjectKind::ChunkConnector;
    if (kind == "chunk_spawn") return EditorObjectKind::ChunkSpawn;
    if (kind == "chunk") return EditorObjectKind::Chunk;
    if (kind == "zone") return EditorObjectKind::GenerationZone;
    if (kind == "attachment") return EditorObjectKind::Attachment;
    if (kind == "rope") return EditorObjectKind::Rope;
    if (kind == "folder") return EditorObjectKind::Folder;
    if (kind == "spawnpoint" || kind == "spawn_point" || kind == "spawn")
        return EditorObjectKind::SpawnPoint;
    if (kind == "actor") return EditorObjectKind::Actor;
    if (kind == "authored_actor" || kind == "authoredactor")
        return EditorObjectKind::AuthoredActor;
    return EditorObjectKind::GoalVolume;
}

const MapObjectGroup* MapEditor::modelContaining(const EditorObjectRef& ref) const
{
    const std::string kind = kindName(ref.kind);
    for (const auto& group : MapConfigRegistry::instance().objectGroups()) {
        if (group.type != "model") continue;
        for (const auto& member : group.members) {
            if (member.kind == kind && member.id == ref.id)
                return &group;
        }
    }
    return nullptr;
}

std::vector<EditorObjectRef> MapEditor::modelMembers(const MapObjectGroup& group) const
{
    std::vector<EditorObjectRef> out;
    out.reserve(group.members.size());
    for (const auto& member : group.members) {
        EditorObjectRef ref{objectKindFromName(member.kind), member.id};
        if (std::find(out.begin(), out.end(), ref) == out.end())
            out.push_back(ref);
    }
    return out;
}

void MapEditor::selectModelMembers(const MapObjectGroup& group, bool additive)
{
    const std::vector<EditorObjectRef> members = modelMembers(group);
    if (!additive) mSelection.clear();
    for (const EditorObjectRef& ref : members) {
        if (!isSelected(ref)) mSelection.push_back(ref);
        std::string chunkId;
        std::string itemId;
        if ((ref.kind == EditorObjectKind::ChunkPart ||
             ref.kind == EditorObjectKind::ChunkConnector) &&
            splitChunkRef(ref.id, chunkId, itemId))
            ensureChunkPreview(chunkId);
    }
    mHoverValid = false;
    mHoverAxis = -1;
    if (members.size() > 1) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.group.selected", group.id,
            "model member click expanded selection to the whole model", 0,
            nlohmann::json{{"map_id", mapId()}, {"group_id", group.id},
                           {"group_type", group.type},
                           {"primary_kind", group.primaryKind},
                           {"primary_id", group.primaryId},
                           {"member_count", members.size()},
                           {"selection_count", mSelection.size()},
                           {"additive", additive}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

std::string MapEditor::groupSelection(const std::string& type,
                                      const std::string& name)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> uniqueSelection;
    for (const EditorObjectRef& ref : mSelection)
        if (std::find(uniqueSelection.begin(), uniqueSelection.end(), ref) ==
            uniqueSelection.end())
            uniqueSelection.push_back(ref);
    const bool folderGroup = type == "folder";
    if (!folderGroup && uniqueSelection.size() < 2) {
        notify("select at least two objects to group");
        return {};
    }
    std::vector<MapGroupMember> members;
    members.reserve(uniqueSelection.size());
    for (const EditorObjectRef& ref : uniqueSelection)
        members.push_back({kindName(ref.kind), ref.id});
    pushUndo(folderGroup ? "create folder" : "group model");
    const std::string primaryKind = uniqueSelection.empty()
        ? std::string() : kindName(uniqueSelection.front().kind);
    const std::string primaryId = uniqueSelection.empty()
        ? std::string() : uniqueSelection.front().id;
    const std::string groupId = registry.createObjectGroup(
        type, members, primaryKind, primaryId, name);
    if (groupId.empty()) {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        notify("group failed: could not allocate a unique model id");
        return {};
    }
    mRedo.clear();
    mRedoLabels.clear();
    const MapObjectGroup* group = registry.findObjectGroup(groupId);
    if (group && group->type == "folder" && group->members.empty())
        selectOnly({EditorObjectKind::Folder, groupId});
    else if (group)
        selectModelMembers(*group, false);
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.group.created", groupId,
        "selected objects grouped into a durable model", 0,
        nlohmann::json{{"map_id", mapId()}, {"group_id", groupId},
                       {"group_type", group ? group->type : type},
                       {"primary_kind", primaryKind},
                       {"primary_id", primaryId},
                       {"member_count", members.size()},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("created " + (type == "folder" ? std::string("folder ") :
                         std::string("model ")) + groupId);
    return groupId;
}

bool MapEditor::setPrimaryPart(const std::string& memberId)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    MapObjectGroup* target = nullptr;
    for (MapObjectGroup& group : registry.objectGroupsMutable()) {
        if (group.type != "model") continue;
        bool containsMember = false;
        for (const auto& member : group.members)
            if (member.id == memberId) { containsMember = true; break; }
        if (!containsMember) continue;
        bool groupSelected = !mSelection.empty();
        for (const EditorObjectRef& selected : mSelection) {
            bool inGroup = false;
            for (const auto& member : group.members)
                if (member.kind == kindName(selected.kind) &&
                    member.id == selected.id) { inGroup = true; break; }
            if (!inGroup) { groupSelected = false; break; }
        }
        if (groupSelected || !target) target = &group;
        if (groupSelected) break;
    }
    if (!target) {
        notify("no model contains member " + memberId);
        return false;
    }
    for (const auto& member : target->members) {
        if (member.id != memberId) continue;
        pushUndo("set primary part");
        target->primaryKind = member.kind;
        target->primaryId = member.id;
        registry.markChanged();
        mRedo.clear();
        mRedoLabels.clear();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.group.primary.set", target->id,
            "model primary part selected", 0,
            nlohmann::json{{"map_id", mapId()}, {"group_id", target->id},
                           {"primary_kind", target->primaryKind},
                           {"primary_id", target->primaryId},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        notify("PrimaryPart " + memberId + " model=" + target->id);
        return true;
    }
    return false;
}

void MapEditor::selectModelById(const std::string& groupId)
{
    const MapObjectGroup* group =
        MapConfigRegistry::instance().findObjectGroup(groupId);
    if (!group) {
        notify("model not found: " + groupId);
        return;
    }
    selectModelMembers(*group, false);
    notify("selected " + (group->type == "folder" ? std::string("folder ") :
                          std::string("model ")) + groupId);
}

glm::vec3 MapEditor::editorPlacementPosition(float fallbackDistance,
                                             const glm::vec3& halfExtent,
                                             bool* hitSurface,
                                             glm::vec3* hitNormal,
                                             glm::vec3* hitPoint)
{
    const glm::vec3 origin = THE_CAMERA.pos;
    const float frontLength = glm::length(THE_CAMERA.front);
    const glm::vec3 direction = frontLength > 1e-6f
        ? THE_CAMERA.front / frontLength
        : glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 point = origin + direction * std::max(0.0f, fallbackDistance);
    glm::vec3 normal(0.0f, 0.0f, 1.0f);
    bool hit = rayEditorSurface(origin, direction, point, normal, false);
    if (hit) {
        const glm::vec3 extent = glm::abs(halfExtent);
        const float support = std::abs(normal.x) * extent.x +
                              std::abs(normal.y) * extent.y +
                              std::abs(normal.z) * extent.z;
        point += normal * support;
    }
    if (hitSurface) *hitSurface = hit;
    if (hitNormal) *hitNormal = normal;
    if (hitPoint) *hitPoint = point;
    return point;
}

std::string MapEditor::objectName(const EditorObjectRef& ref) const
{
    if (ref.kind == EditorObjectKind::Actor) return editorActorFor(ref.id).name;
    if (ref.kind == EditorObjectKind::AuthoredActor) {
        if (const AuthoredActor* actor =
                MapConfigRegistry::instance().findAuthoredActor(ref.id))
            return actor->name;
        return {};
    }
    if (ref.kind == EditorObjectKind::Folder) {
        if (const MapObjectGroup* group =
                MapConfigRegistry::instance().findObjectGroup(ref.id);
            group && group->type == "folder")
            return group->name;
        return {};
    }
    if (ref.kind == EditorObjectKind::SpawnPoint) {
        if (const SpawnPoint* spawn = spawnPointFor(ref)) return spawn->tag;
        return {};
    }
    if (const auto* entity = entityFor(ref)) return entity->name;
    if (const auto* block = blockFor(ref)) return block->name;
    if (const auto* vehicle = vehicleFor(ref)) return vehicle->name;
    if (const auto* goal = goalFor(ref))
        return "goal " + goal->team + " " + goal->id;
    if (const auto* route = routeFor(ref)) return route->name;
    if (ref.kind == EditorObjectKind::BombSite) {
        if (const BombSite* site = MapConfigRegistry::instance().findSite(ref.id))
            return site->name;
    }
    if (const auto* part = chunkPartFor(ref)) return part->name;
    if (const auto* connector = chunkConnectorFor(ref)) return connector->name;
    if (const auto* spawn = chunkSpawnFor(ref)) return spawn->name;
    if (const auto* object = mapObjectFor(ref)) return object->name;
    return {};
}

bool MapEditor::setSelectedName(const std::string& name)
{
    if (mSelection.empty()) {
        notify("rename: select an object first");
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> uniqueSelection;
    for (const EditorObjectRef& ref : mSelection)
        if (std::find(uniqueSelection.begin(), uniqueSelection.end(), ref) ==
            uniqueSelection.end())
            uniqueSelection.push_back(ref);
    auto nameSupported = [&](const EditorObjectRef& ref) {
        if (ref.kind == EditorObjectKind::Entity ||
            ref.kind == EditorObjectKind::AuthoredActor ||
            ref.kind == EditorObjectKind::Block ||
            ref.kind == EditorObjectKind::Vehicle ||
            ref.kind == EditorObjectKind::PayloadRoutePoint ||
            ref.kind == EditorObjectKind::BombSite ||
            ref.kind == EditorObjectKind::ChunkPart ||
            ref.kind == EditorObjectKind::ChunkConnector ||
            ref.kind == EditorObjectKind::ChunkSpawn ||
            ref.kind == EditorObjectKind::MapGLBObject ||
            ref.kind == EditorObjectKind::Rope ||
            ref.kind == EditorObjectKind::Attachment ||
            ref.kind == EditorObjectKind::Folder)
            return true;
        return false;
    };
    bool wouldChange = false;
    bool hasSupported = false;
    for (const EditorObjectRef& ref : uniqueSelection) {
        if (!nameSupported(ref) || !editorObjectRefAvailable(ref)) continue;
        hasSupported = true;
        if (objectName(ref) != name) wouldChange = true;
    }
    if (!hasSupported) {
        notify("rename: this object type has no editable name");
        return false;
    }
    if (!wouldChange) return true;
    pushUndo("rename selection");
    std::vector<EditorObjectRef> changed;
    for (const EditorObjectRef& ref : uniqueSelection) {
        if (!nameSupported(ref) || !editorObjectRefAvailable(ref)) continue;
        const std::string oldName = objectName(ref);
        if (oldName == name) continue;
        std::string error;
        if (applyNameToRef(ref, name, error)) changed.push_back(ref);
    }
    if (changed.empty()) {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        notify("rename: no compatible selected objects changed");
        return false;
    }
    registry.markChanged();
    if (dirty()) autosave();
    const EditorObjectRef primary = changed.front();
    mPropertyName.value = name;
    uiTextInputResetHistory(mPropertyName);
    mPropertyName.cursorPos = (int)mPropertyName.value.size();
    mPropertyName.selectionStart = -1;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.rename.selection", primary.id,
        "display name applied to compatible selection", 0,
        {{"kind", kindName(primary.kind)}, {"id", primary.id},
         {"new_name", name}, {"applied_count", changed.size()},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    notify("renamed " + std::to_string(changed.size()) + " object(s) to \"" + name + "\"");
    return true;
}

void MapEditor::beginRenameSelection()
{
    if (mSelection.empty()) {
        notify("rename: select an object first");
        return;
    }
    const EditorObjectRef ref = mSelection.front();
    mPropertyName.value = objectName(ref);
    uiTextInputResetHistory(mPropertyName);
    mPropertyName.cursorPos = (int)mPropertyName.value.size();
    mPropertyName.selectionStart = 0;
    mPropertyName.focused = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.rename.begin", ref.id, "F2 started object rename", 0,
        {{"kind", kindName(ref.kind)}, {"id", ref.id},
         {"name", mPropertyName.value}},
        __FILE__, __LINE__, __func__);
    notify("rename " + ref.id + " and press Enter");
}

void MapEditor::copySelection()
{
    if (containsLiveActor(mSelection)) {
        notify("live actors are read-only");
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    if (mSelection.empty()) {
        emitEditorOperation("map-editor.copy.completed", mapId(),
                            "copy skipped because selection is empty", started,
                            {{"success", false}, {"selection_count", 0},
                             {"clipboard_count", 0}});
        notify("copied nothing: selection is empty");
        return;
    }
    mClipboard.clear();
    for (const auto& ref : mSelection) {
        ClipboardItem item;
        item.kind = ref.kind;
        item.id = ref.id;
        if (const auto* entity = entityFor(ref)) {
            item.entity = *entity;
            item.hasEntity = true;
        } else if (const auto* block = blockFor(ref)) {
            item.block = *block;
            item.hasBlock = true;
        } else if (const auto* vehicle = vehicleFor(ref)) {
            item.vehicle = *vehicle;
            item.hasVehicle = true;
        } else if (const auto* route = routeFor(ref)) {
            item.route = *route;
            item.hasRoute = true;
        } else if (const auto* goal = goalFor(ref)) {
            item.goal = *goal;
            item.hasGoal = true;
        } else if (ref.kind == EditorObjectKind::PayloadCartOrigin) {
            item.cartOrigin = MapConfigRegistry::instance().payload().cartOrigin;
            item.cartYaw = MapConfigRegistry::instance().payload().cartYaw;
        }
        mClipboard.push_back(std::move(item));
    }
    emitEditorOperation("map-editor.copy.completed", mapId(),
                        "selected editor objects copied", started,
                        {{"success", true}, {"selection_count", mSelection.size()},
                         {"clipboard_count", mClipboard.size()}});
    notify("copied " + describeSelection());
}

// R-MAP-EDITOR-DELETE-03 / R-MAP-EDITOR-SPAWN-02: one manifest owner
// for inherited spawn edits and deletion.
template <typename SpawnId>
static MapSpawnManifestEntry* ensureEditorSpawnEntry(
    MapConfigRegistry& reg, const World* world, const SpawnPoint* spawn,
    const std::string& id, const SpawnId& makeId)
{
    if (!reg.hasCompleteSpawnManifest()) {
        std::vector<MapSpawnManifestEntry> merged =
            reg.spawnManifestEntries();
        if (world) {
            for (size_t i = 0; i < world->spawnPoints.size(); ++i) {
                const SpawnPoint& point = world->spawnPoints[i];
                const std::string id = makeId(i);
                const std::string sourceId = point.stableId.empty()
                    ? id : point.stableId;
                if (reg.findSpawnManifestEntry(sourceId, id))
                    continue;
                MapSpawnManifestEntry entry;
                entry.id = id;
                entry.sourceNodeId = sourceId;
                entry.sourceNodeIndex = point.nodeIndex;
                entry.source = "map_glb";
                entry.enabled = true;
                entry.position = point.position;
                entry.yaw = glm::degrees(glm::eulerAngles(point.rotation).z);
                entry.tag = point.tag;
                merged.push_back(std::move(entry));
            }
        }
        reg.spawnManifestMutable() = std::move(merged);
        reg.currentMutable().spawnManifestComplete = true;
    }
    MapSpawnManifestEntry* entry =
        reg.findSpawnManifestEntryMutable(spawn->stableId, id);
    if (!entry) {
        MapSpawnManifestEntry created;
        created.id = id;
        created.sourceNodeId = spawn->stableId.empty()
            ? id : spawn->stableId;
        created.sourceNodeIndex = spawn->nodeIndex;
        created.position = spawn->position;
        created.yaw = glm::degrees(glm::eulerAngles(spawn->rotation).z);
        created.tag = spawn->tag;
        reg.spawnManifestMutable().push_back(created);
        entry = &reg.spawnManifestMutable().back();
    }
    return entry;
}

void MapEditor::deleteSelection()
{
    if (mBooleanPreviewValid)
    {
        mBooleanPreviewValid = false;
        mBooleanPreviewOperation.clear();
        mBooleanPreviewBaseId.clear();
        mBooleanPreviewOperandId.clear();
        mBooleanPreviewBlock = AuthoredBlock{};
    }
    const size_t liveActors = std::count_if(mSelection.begin(), mSelection.end(),
        [](const EditorObjectRef& ref) { return ref.kind == EditorObjectKind::Actor; });
    if (liveActors && liveActors == mSelection.size()) {
        notify("live actors are read-only");
        return;
    }
    if (mSelection.empty()) {
        notify("deleted nothing: selection is empty");
        return;
    }
    pushUndo("delete " + describeSelection());

    struct DeletedRef {
        std::string kind;
        std::string id;
        std::string chunkId;
        size_t partCount = 0;
        size_t connectorCount = 0;
        size_t spawnCount = 0;
    };
    std::vector<DeletedRef> deleted;
    for (const auto& ref : mSelection) {
        // Runtime actors are not authored objects and must survive deletion.
        if (ref.kind == EditorObjectKind::Actor) continue;
        if (ref.kind == EditorObjectKind::Folder) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            const MapObjectGroup* folder = registry.findObjectGroup(ref.id);
            if (!folder || folder->type != "folder") continue;
            const std::string parentFolder = folder->parentFolderId;
            const size_t memberCount = folder->members.size();
            size_t reparentedFolders = 0;
            for (MapObjectGroup& group : registry.objectGroupsMutable()) {
                if (group.type != "folder" || group.id == ref.id) continue;
                if (group.parentFolderId == ref.id) {
                    group.parentFolderId = parentFolder;
                    ++reparentedFolders;
                }
            }
            if (registry.deleteObjectGroup(ref.id)) {
                mExpandedFolders.erase(ref.id);
                ++mExplorerExpandVersion;
                deleted.push_back({"folder", ref.id, "", memberCount,
                                   reparentedFolders, 0});
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.folder.deleted", ref.id,
                    "deleted folder released members and reparented child folders", 0,
                    {{"map_id", mapId()}, {"folder_id", ref.id},
                     {"parent_folder_id", parentFolder},
                     {"released_members", memberCount},
                     {"reparented_folders", reparentedFolders},
                     {"revision", registry.revision()}},
                    __FILE__, __LINE__, __func__);
            }
            continue;
        }
        if (ref.kind == EditorObjectKind::Entity) {
            MapConfigRegistry::instance().deleteEntity(ref.id);
            deleted.push_back({"entity", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::Attachment) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            std::vector<std::string> removeIds{ref.id};
            for (std::size_t i = 0; i < removeIds.size(); ++i) {
                for (const MapAttachment& attachment : registry.attachments())
                    if (attachment.parentKind == "attachment" &&
                        attachment.parentId == removeIds[i] &&
                        std::find(removeIds.begin(), removeIds.end(), attachment.id) ==
                            removeIds.end())
                        removeIds.push_back(attachment.id);
            }
            const size_t before = registry.attachments().size();
            auto& attachments = registry.attachmentsMutable();
            attachments.erase(std::remove_if(attachments.begin(), attachments.end(),
                [&](const MapAttachment& attachment) {
                    return std::find(removeIds.begin(), removeIds.end(),
                                     attachment.id) != removeIds.end();
                }), attachments.end());
            if (attachments.size() != before) {
                registry.markChanged();
                for (const std::string& id : removeIds)
                    deleted.push_back({"attachment", id, "", 0, 0, 0});
                registry.pruneObjectGroupMembers("attachment", ref.id);
            }
        } else if (ref.kind == EditorObjectKind::AuthoredActor) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            std::vector<std::string> removeAttachmentIds;
            for (const MapAttachment& attachment : registry.attachments()) {
                if (attachment.parentKind == "authored_actor" &&
                    attachment.parentId == ref.id)
                    removeAttachmentIds.push_back(attachment.id);
            }
            for (std::size_t i = 0; i < removeAttachmentIds.size(); ++i) {
                for (const MapAttachment& attachment : registry.attachments())
                    if (attachment.parentKind == "attachment" &&
                        attachment.parentId == removeAttachmentIds[i] &&
                        std::find(removeAttachmentIds.begin(),
                                  removeAttachmentIds.end(), attachment.id) ==
                            removeAttachmentIds.end())
                        removeAttachmentIds.push_back(attachment.id);
            }
            if (!removeAttachmentIds.empty()) {
                auto& attachments = registry.attachmentsMutable();
                attachments.erase(std::remove_if(attachments.begin(), attachments.end(),
                    [&](const MapAttachment& attachment) {
                        return std::find(removeAttachmentIds.begin(),
                                         removeAttachmentIds.end(),
                                         attachment.id) != removeAttachmentIds.end();
                    }), attachments.end());
            }
            if (registry.deleteAuthoredActor(ref.id)) {
                deleted.push_back({"authored_actor", ref.id, "", 0, 0, 0});
                for (const std::string& id : removeAttachmentIds) {
                    deleted.push_back({"attachment", id, "", 0, 0, 0});
                    registry.pruneObjectGroupMembers("attachment", id);
                }
            }
        } else if (ref.kind == EditorObjectKind::Rope) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            const AuthoredConstraint* existing =
                registry.findConstraint(ref.id);
            const std::string deletedKind =
                existing ? existing->kind : std::string("constraint");
            if (registry.deleteConstraint(ref.id)) {
                deleted.push_back({deletedKind, ref.id, "", 0, 0, 0});
                registry.pruneObjectGroupMembers("rope", ref.id);
                registry.pruneObjectGroupMembers(deletedKind, ref.id);
            }
        } else if (ref.kind == EditorObjectKind::Block) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            std::vector<std::string> removeAttachmentIds;
            for (const MapAttachment& attachment : registry.attachments())
                if (attachment.parentKind == "block" &&
                    attachment.parentId == ref.id)
                    removeAttachmentIds.push_back(attachment.id);
            for (std::size_t i = 0; i < removeAttachmentIds.size(); ++i) {
                for (const MapAttachment& attachment : registry.attachments())
                    if (attachment.parentKind == "attachment" &&
                        attachment.parentId == removeAttachmentIds[i] &&
                        std::find(removeAttachmentIds.begin(),
                                  removeAttachmentIds.end(), attachment.id) ==
                            removeAttachmentIds.end())
                        removeAttachmentIds.push_back(attachment.id);
            }
            if (!removeAttachmentIds.empty()) {
                auto& attachments = registry.attachmentsMutable();
                attachments.erase(std::remove_if(attachments.begin(), attachments.end(),
                    [&](const MapAttachment& attachment) {
                        return std::find(removeAttachmentIds.begin(),
                                         removeAttachmentIds.end(),
                                         attachment.id) != removeAttachmentIds.end();
                    }), attachments.end());
                auto& constraints = registry.constraintsMutable();
                constraints.erase(std::remove_if(
                    constraints.begin(), constraints.end(),
                    [&](const AuthoredConstraint& constraint) {
                        return std::find(removeAttachmentIds.begin(),
                                         removeAttachmentIds.end(),
                                         constraint.from) !=
                                   removeAttachmentIds.end() ||
                               std::find(removeAttachmentIds.begin(),
                                         removeAttachmentIds.end(),
                                         constraint.to) !=
                                   removeAttachmentIds.end();
                    }), constraints.end());
                for (const std::string& id : removeAttachmentIds) {
                    registry.pruneObjectGroupMembers("attachment", id);
                    deleted.push_back({"attachment", id, "", 0, 0, 0});
                }
            }
            registry.deleteBlock(ref.id);
            deleted.push_back({"block", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::SpawnPoint) {
            const SpawnPoint* spawn = spawnPointFor(ref);
            if (!spawn) continue;
            MapConfigRegistry& reg = MapConfigRegistry::instance();
            MapSpawnManifestEntry* entry = ensureEditorSpawnEntry(
                reg, mimita::game::worldPtr(), spawn, ref.id,
                [this](size_t i) { return spawnPointId(i); });
            auto& entries = reg.spawnManifestMutable();
            const size_t index = static_cast<size_t>(entry - entries.data());
            entries.erase(entries.begin() + index);
            reg.markChanged();
            deleted.push_back({"spawnpoint", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::MapGLBObject) {
            MapGLBObject* object = mapObjectFor(ref);
            if (!object) continue;
            MapConfigRegistry& reg = MapConfigRegistry::instance();
            MapGLBObjectOverride* override =
                reg.findGLBObjectOverrideMutable(ref.id);
            if (!override) {
                MapGLBObjectOverride created;
                created.id = ref.id;
                created.name = object->name;
                created.position = glm::vec3(object->transform[3]);
                reg.glbObjectsMutable().push_back(created);
                override = &reg.glbObjectsMutable().back();
            }
            override->deleted = true;
            override->visible = false;
            override->collision = false;
            object->hidden = true;
            reg.markChanged();
            deleted.push_back({"glb", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::Vehicle) {
            MapConfigRegistry::instance().deleteVehicle(ref.id);
            deleted.push_back({"vehicle", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::PayloadRoutePoint) {
            MapConfigRegistry::instance().deletePayloadRoutePoint(ref.id);
            deleted.push_back({"route", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::BombSite) {
            MapConfigRegistry::instance().deleteBombSite(ref.id);
            deleted.push_back({"bombsite", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::GoalVolume) {
            auto& registry = MapConfigRegistry::instance();
            auto& goals = registry.currentMutable().arena.goals;
            const auto it = std::remove_if(
                goals.begin(), goals.end(),
                [&](const ArenaGoalConfig& goal) { return goal.id == ref.id; });
            if (it != goals.end()) {
                goals.erase(it, goals.end());
                registry.markChanged();
                deleted.push_back({"goal_volume", ref.id, "", 0, 0, 0});
            }
        } else if (ref.kind == EditorObjectKind::PayloadCartOrigin) {
            auto& payload = MapConfigRegistry::instance().payloadMutable();
            payload.hasCartOrigin = false;
            MapConfigRegistry::instance().markChanged();
            deleted.push_back({"cart_origin", ref.id, "", 0, 0, 0});
        } else if (ref.kind == EditorObjectKind::Chunk) {
            for (const AuthoredChunk& chunk : MapConfigRegistry::instance().chunks()) {
                if (chunk.id != ref.id) continue;
                deleted.push_back({"chunk", ref.id, ref.id, chunk.parts.size(),
                                   chunk.connectors.size(), chunk.spawnPoints.size()});
                break;
            }
            MapConfigRegistry::instance().deleteChunk(ref.id);
        } else if (ref.kind == EditorObjectKind::ChunkPart ||
                   ref.kind == EditorObjectKind::ChunkConnector ||
                   ref.kind == EditorObjectKind::ChunkSpawn) {
            std::string chunkId;
            std::string itemId;
            if (!splitChunkRef(ref.id, chunkId, itemId)) continue;
            for (const AuthoredChunk& chunk : MapConfigRegistry::instance().chunks()) {
                if (chunk.id == chunkId) {
                    deleted.push_back({
                        ref.kind == EditorObjectKind::ChunkPart ? "chunk_part" :
                        ref.kind == EditorObjectKind::ChunkConnector ? "chunk_connector" :
                        "chunk_spawn",
                        ref.id, chunkId, chunk.parts.size(),
                        chunk.connectors.size(), chunk.spawnPoints.size()});
                    break;
                }
            }
            for (AuthoredChunk& chunk :
                 MapConfigRegistry::instance().chunksMutable()) {
                if (chunk.id != chunkId) continue;
                if (ref.kind == EditorObjectKind::ChunkSpawn) {
                    chunk.spawnPoints.erase(
                        std::remove_if(chunk.spawnPoints.begin(),
                                       chunk.spawnPoints.end(),
                                       [&](const ChunkSpawnPoint& spawn) {
                                           return spawn.id == itemId;
                                       }),
                        chunk.spawnPoints.end());
                } else if (ref.kind == EditorObjectKind::ChunkPart) {
                    chunk.parts.erase(
                        std::remove_if(chunk.parts.begin(), chunk.parts.end(),
                                       [&](const ChunkPart& part) {
                                           return part.id == itemId;
                                       }),
                        chunk.parts.end());
                } else {
                    chunk.connectors.erase(
                        std::remove_if(chunk.connectors.begin(),
                                       chunk.connectors.end(),
                                       [&](const AuthoredChunkConnector& connector) {
                                           return connector.id == itemId;
                                       }),
                        chunk.connectors.end());
                }
                MapConfigRegistry::instance().markChanged();
                break;
            }
        }
        MapConfigRegistry::instance().pruneObjectGroupMembers(
            kindName(ref.kind), ref.id);
    }
    clearSelection();
    removeChunkPreview();
    rebuildGeometry();
    if (dirty()) autosave();
    logEditorScene(currentWorldProjectId(), mapId(), "delete");
    for (const DeletedRef& item : deleted) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.object.deleted", item.id,
            "selected authored object deleted from the map document", 0,
            {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
             {"kind", item.kind}, {"id", item.id},
             {"chunk_id", item.chunkId},
             {"part_count", item.partCount},
             {"connector_count", item.connectorCount},
             {"spawn_count", item.spawnCount},
             {"revision", MapConfigRegistry::instance().revision()},
             {"saved_revision", MapConfigRegistry::instance().savedRevision()},
             {"result", "applied"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    notify("deleted " + std::to_string(deleted.size()) + " object(s)" +
        (liveActors ? "; skipped " + std::to_string(liveActors) + " live actor(s)" : ""));
    if (liveActors)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.delete.skipped", mapId(), "live actors remain read-only", 0,
            {{"map_id", mapId()}, {"skipped_live_actors", liveActors},
             {"deleted_count", deleted.size()}}, __FILE__, __LINE__, __func__);
}

void MapEditor::cutSelection()
{
    if (mSelection.empty()) {
        notify("cut nothing: selection is empty");
        return;
    }
    copySelection();
    deleteSelection();
}

void MapEditor::pasteClipboard()
{
    const auto started = std::chrono::steady_clock::now();
    if (mClipboard.empty()) {
        emitEditorOperation("map-editor.paste.completed", mapId(),
                            "paste rejected because clipboard is empty", started,
                            {{"success", false}, {"clipboard_count", 0},
                             {"pasted_count", 0}});
        notify("paste failed: clipboard is empty");
        return;
    }
    pushUndo("paste " + std::to_string(mClipboard.size()) + " object(s)");
    std::vector<EditorObjectRef> pasted;
    bool addedBlock = false;
    const glm::vec3 offset(1.0f, 0.0f, 0.0f);
    for (const auto& item : mClipboard) {
        if (item.hasEntity) {
            MapEntity entity = item.entity;
            entity.id.clear();
            entity.position += offset;
            const std::string id = MapConfigRegistry::instance().createEntity(
                entity.type, entity.position);
            if (id.empty()) continue;
            MapEntity* created = MapConfigRegistry::instance().findEntityMutable(id);
            if (created) {
                const std::string keptId = created->id;
                *created = entity;
                created->id = keptId;
            }
            pasted.push_back({EditorObjectKind::Entity, id});
        } else if (item.hasBlock) {
            AuthoredBlock block = item.block;
            block.position += offset;
            const std::string id = MapConfigRegistry::instance().createBlock(
                block.position, block.size);
            if (id.empty()) continue;
            AuthoredBlock* created = MapConfigRegistry::instance().findBlockMutable(id);
            if (created) {
                const std::string keptId = created->id;
                *created = block;
                created->id = keptId;
            }
            pasted.push_back({EditorObjectKind::Block, id});
            addedBlock = true;
        } else if (item.hasVehicle) {
            MapVehicleSpawn vehicle = item.vehicle;
            vehicle.position += offset;
            const std::string id = MapConfigRegistry::instance().createVehicle(
                vehicle.templateId, vehicle.position, vehicle.yaw);
            if (id.empty()) continue;
            MapVehicleSpawn* created =
                MapConfigRegistry::instance().findVehicleMutable(id);
            if (created) {
                const std::string keptId = created->id;
                *created = vehicle;
                created->id = keptId;
            }
            pasted.push_back({EditorObjectKind::Vehicle, id});
        } else if (item.hasGoal) {
            MapConfigRegistry& registry = MapConfigRegistry::instance();
            ArenaGoalConfig goal = item.goal;
            goal.center += offset;
            std::string baseId = goal.id.empty() ? std::string("goal")
                                                 : goal.id;
            std::string id = baseId;
            int suffix = 2;
            while (findArenaGoal(registry.current(), id))
                id = baseId + "_" + std::to_string(suffix++);
            goal.id = id;
            registry.currentMutable().arena.present = true;
            registry.currentMutable().arena.goals.push_back(goal);
            registry.markChanged();
            pasted.push_back({EditorObjectKind::GoalVolume, id});
        } else if (item.hasRoute) {
            PayloadRoutePoint route = item.route;
            route.position += offset;
            const std::string id = MapConfigRegistry::instance().createPayloadRoutePoint(
                route.position);
            if (id.empty()) continue;
            PayloadRoutePoint* created =
                MapConfigRegistry::instance().findPayloadRoutePointMutable(id);
            if (created) {
                const std::string keptId = created->id;
                *created = route;
                created->id = keptId;
            }
            pasted.push_back({EditorObjectKind::PayloadRoutePoint, id});
        } else if (item.kind == EditorObjectKind::PayloadCartOrigin) {
            auto& payload = MapConfigRegistry::instance().payloadMutable();
            payload.present = true;
            payload.hasCartOrigin = true;
            payload.cartOrigin = item.cartOrigin + offset;
            payload.cartYaw = item.cartYaw;
            MapConfigRegistry::instance().markChanged();
            pasted.push_back({EditorObjectKind::PayloadCartOrigin, "cart_origin"});
        }
    }
    MapConfigRegistry::instance().renumberPayloadRoute();
    mSelection = pasted;
    rebuildGeometry();
    emitEditorOperation("map-editor.paste.completed", mapId(),
                        "clipboard objects pasted and geometry rebuild requested", started,
                        {{"success", !pasted.empty()},
                         {"clipboard_count", mClipboard.size()},
                         {"pasted_count", pasted.size()},
                         {"selection_count", mSelection.size()},
                         {"geometry_rebuilt", true}});
    std::string message = "pasted " + std::to_string(pasted.size()) + " objects: ";
    for (size_t i = 0; i < pasted.size(); ++i) {
        if (i > 0) message += ", ";
        message += pasted[i].id;
    }
    notify(message);
}

void MapEditor::duplicateSelection()
{
    if (containsLiveActor(mSelection)) {
        notify("live actors are read-only");
        return;
    }
    if (mSelection.empty()) {
        notify("duplicate failed: selection is empty");
        return;
    }
    const auto savedClipboard = mClipboard;
    const auto savedSelection = mSelection;
    copySelection();
    mSelection = savedSelection;
    pasteClipboard();
    mClipboard = savedClipboard;
}

// R-MAP-EDITOR-OBJECT-01: percent-encoded canonical locator segments.
static std::string encodePathSegment(const std::string& value)
{
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve(value.size());
    for (unsigned char c : value) {
        const bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (safe) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 15]);
        }
    }
    return out;
}

static bool decodePathSegment(const std::string& value, std::string& out)
{
    out.clear();
    out.reserve(value.size());
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '%') { out.push_back(value[i]); continue; }
        if (i + 2 >= value.size()) return false;
        const int hi = hex(value[i + 1]);
        const int lo = hex(value[i + 2]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<char>((hi << 4) | lo));
        i += 2;
    }
    return true;
}

static std::string sanitizedObjectIdStem(const std::string& tag)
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

std::string MapEditor::spawnPointId(size_t index) const
{
    const World* world = mimita::game::worldPtr();
    if (!world || index >= world->spawnPoints.size()) return {};
    const std::string tag = world->spawnPoints[index].tag;
    const std::string stem = sanitizedObjectIdStem(tag);
    const std::string base = "spawn_glb_" +
        (stem.empty() ? std::to_string(index) : stem);
    int duplicate = 0;
    for (size_t i = 0; i < index; ++i) {
        const std::string otherStem = sanitizedObjectIdStem(world->spawnPoints[i].tag);
        const std::string candidate = "spawn_glb_" +
            (otherStem.empty() ? std::to_string(i) : otherStem);
        if (candidate == base) ++duplicate;
    }
    return duplicate == 0 ? base : base + "_" + std::to_string(duplicate + 1);
}

const SpawnPoint* MapEditor::spawnPointFor(const EditorObjectRef& ref,
                                           size_t* outIndex) const
{
    if (ref.kind != EditorObjectKind::SpawnPoint) return nullptr;
    const World* world = mimita::game::worldPtr();
    if (!world) return nullptr;
    for (size_t i = 0; i < world->spawnPoints.size(); ++i) {
        if (spawnPointId(i) != ref.id) continue;
        const SpawnPoint& spawn = world->spawnPoints[i];
        const auto& registry = MapConfigRegistry::instance();
        if (registry.hasCompleteSpawnManifest() &&
            !registry.findSpawnManifestEntry(spawn.stableId, ref.id))
            return nullptr;
        if (outIndex) *outIndex = i;
        return &spawn;
    }
    return nullptr;
}

bool MapEditor::folderContains(const MapObjectGroup& folder,
                               const EditorObjectRef& ref) const
{
    if (folder.type != "folder") return false;
    const std::string kind = kindName(ref.kind);
    for (const MapGroupMember& member : folder.members)
        if (member.kind == kind && member.id == ref.id) return true;
    return false;
}

const MapObjectGroup* MapEditor::folderContaining(
    const EditorObjectRef& ref) const
{
    if (ref.kind == EditorObjectKind::Folder) return nullptr;
    for (const MapObjectGroup& group : MapConfigRegistry::instance().objectGroups())
        if (folderContains(group, ref)) return &group;
    return nullptr;
}

std::string MapEditor::folderIdForMember(const EditorObjectRef& ref) const
{
    const MapObjectGroup* folder = folderContaining(ref);
    return folder ? folder->id : std::string();
}

bool MapEditor::folderWouldCycle(const std::string& folderId,
                                 const std::string& newParentId) const
{
    if (newParentId.empty()) return false;
    if (folderId == newParentId) return true;
    std::string cursor = newParentId;
    for (int guard = 0; guard < 256 && !cursor.empty(); ++guard) {
        if (cursor == folderId) return true;
        const MapObjectGroup* group =
            MapConfigRegistry::instance().findObjectGroup(cursor);
        if (!group || group->type != "folder") return false;
        cursor = group->parentFolderId;
    }
    return cursor == folderId;
}

void MapEditor::setFolderExpanded(const std::string& folderId, bool expanded)
{
    mExpandedFolders[folderId] = expanded;
    ++mExplorerExpandVersion;
}

bool MapEditor::folderExpanded(const std::string& folderId) const
{
    const auto it = mExpandedFolders.find(folderId);
    if (it != mExpandedFolders.end()) return it->second;
    return true;
}

std::string MapEditor::objectPath(const EditorObjectRef& ref) const
{
    const MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::vector<std::string> folders;
    auto appendFolderChain = [&](std::string folderId) {
        for (int guard = 0; guard < 256 && !folderId.empty(); ++guard) {
            const MapObjectGroup* group = registry.findObjectGroup(folderId);
            if (!group || group->type != "folder") break;
            folders.push_back(group->id);
            folderId = group->parentFolderId;
        }
        std::reverse(folders.begin(), folders.end());
    };
    if (ref.kind == EditorObjectKind::Folder) {
        appendFolderChain(ref.id);
    } else if (const MapObjectGroup* folder = folderContaining(ref)) {
        appendFolderChain(folder->id);
    }
    std::string path = "world";
    for (const std::string& folderId : folders)
        path += "/folder:" + encodePathSegment(folderId);
    if (ref.kind == EditorObjectKind::Folder) return path;
    path += "/" + encodePathSegment(kindName(ref.kind)) + ":" +
        encodePathSegment(ref.id);
    return path;
}

bool MapEditor::resolveObjectPath(const std::string& rawInput,
                                  EditorObjectRef& out,
                                  std::string& error) const
{
    std::string input = rawInput;
    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.front())))
        input.erase(input.begin());
    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.back())))
        input.pop_back();
    if (input.empty()) { error = "empty_path"; return false; }
    const MapConfigRegistry& registry = MapConfigRegistry::instance();

    auto resolveTyped = [&](const std::string& kindText,
                            const std::string& idText,
                            const std::string& expectedFolder,
                            EditorObjectRef& resolved,
                            std::string& resolveError) -> bool {
        EditorObjectRef candidate{objectKindFromName(kindText), idText};
        if (candidate.kind == EditorObjectKind::Folder) {
            const MapObjectGroup* folder = registry.findObjectGroup(idText);
            if (!folder || folder->type != "folder") {
                resolveError = "folder_not_found";
                return false;
            }
            if (folder->parentFolderId != expectedFolder) {
                resolveError = "folder_parent_mismatch";
                return false;
            }
            resolved = candidate;
            return true;
        }
        if (!editorObjectRefAvailable(candidate)) {
            resolveError = "object_not_found";
            return false;
        }
        if (!expectedFolder.empty() || !input.empty()) {
            const std::string actualFolder = folderIdForMember(candidate);
            if (actualFolder != expectedFolder) {
                // The object exists but not at the requested organizational
                // path. Keep the explicit rejection rather than guessing.
                resolveError = "path_not_found";
                return false;
            }
        }
        resolved = candidate;
        return true;
    };

    if (input.rfind("world/", 0) == 0 || input == "world") {
        if (input == "world") { error = "path_missing_object"; return false; }
        std::vector<std::string> segments;
        size_t start = 6;
        while (start <= input.size()) {
            const size_t slash = input.find('/', start);
            segments.push_back(input.substr(start, slash == std::string::npos
                ? std::string::npos : slash - start));
            if (slash == std::string::npos) break;
            start = slash + 1;
        }
        if (segments.empty()) { error = "path_missing_object"; return false; }
        std::string parentFolder;
        for (size_t i = 0; i + 1 < segments.size(); ++i) {
            if (segments[i].rfind("folder:", 0) != 0) {
                error = "invalid_folder_segment";
                return false;
            }
            std::string folderId;
            if (!decodePathSegment(segments[i].substr(7), folderId)) {
                error = "invalid_percent_encoding";
                return false;
            }
            const MapObjectGroup* folder = registry.findObjectGroup(folderId);
            if (!folder || folder->type != "folder") {
                error = "folder_not_found";
                return false;
            }
            if (folder->parentFolderId != parentFolder) {
                error = "folder_parent_mismatch";
                return false;
            }
            parentFolder = folderId;
        }
        const std::string& finalSegment = segments.back();
        const size_t colon = finalSegment.find(':');
        if (colon == std::string::npos) {
            const std::string& kindText = finalSegment;
            std::string folderId;
            if (!decodePathSegment(kindText.rfind("folder:", 0) == 0
                                       ? kindText.substr(7) : kindText,
                                   folderId)) {
                error = "invalid_percent_encoding";
                return false;
            }
            return resolveTyped("folder", folderId, parentFolder, out, error);
        }
        std::string kindText, idText;
        if (!decodePathSegment(finalSegment.substr(0, colon), kindText) ||
            !decodePathSegment(finalSegment.substr(colon + 1), idText)) {
            error = "invalid_percent_encoding";
            return false;
        }
        if (kindText == "folder") {
            return resolveTyped("folder", idText, parentFolder, out, error);
        }
        return resolveTyped(kindText, idText, parentFolder, out, error);
    }

    // Legacy Copy Path form: <mapId>/<kind>/<rawId>.
    const std::string legacyPrefix = mapId() + "/";
    if (input.rfind(legacyPrefix, 0) == 0) {
        const std::string rest = input.substr(legacyPrefix.size());
        const size_t slash = rest.find('/');
        if (slash != std::string::npos) {
            const std::string kindText = rest.substr(0, slash);
            const std::string idText = rest.substr(slash + 1);
            if (!idText.empty() && idText.find('/') == std::string::npos &&
                kindText != "folder") {
                EditorObjectRef candidate{objectKindFromName(kindText), idText};
                if (editorObjectRefAvailable(candidate)) {
                    out = candidate;
                    return true;
                }
            }
        }
    }

    // Legacy typed "kind:id" accepted when unambiguous.
    const size_t colon = input.find(':');
    if (colon != std::string::npos && input.find('/') == std::string::npos) {
        std::string kindText, idText;
        if (decodePathSegment(input.substr(0, colon), kindText) &&
            decodePathSegment(input.substr(colon + 1), idText)) {
            EditorObjectRef candidate{objectKindFromName(kindText), idText};
            if (editorObjectRefAvailable(candidate)) {
                out = candidate;
                return true;
            }
        }
    }

    // Raw stable ID or folder ID; duplicate IDs across kinds reject explicitly.
    // Search authoritative stores directly so Explorer search/collapse state
    // can never hide an addressable object from path resolution.
    std::vector<EditorObjectRef> matches;
    auto addMatch = [&](EditorObjectKind kind, const std::string& id) {
        if (id != input) return;
        const EditorObjectRef candidate{kind, id};
        if (!editorObjectRefAvailable(candidate)) return;
        if (std::find(matches.begin(), matches.end(), candidate) == matches.end())
            matches.push_back(candidate);
    };
    const MapObjectiveConfig& config = registry.current();
    if (config.payload.hasCartOrigin) addMatch(EditorObjectKind::PayloadCartOrigin, "cart_origin");
    for (const BombSite& site : config.bombSites) addMatch(EditorObjectKind::BombSite, site.id);
    for (const ArenaGoalConfig& goal : config.arena.goals) addMatch(EditorObjectKind::GoalVolume, goal.id);
    for (const PayloadRoutePoint& route : config.payload.route)
        addMatch(EditorObjectKind::PayloadRoutePoint, route.id);
    for (const MapEntity& entity : config.entities) addMatch(EditorObjectKind::Entity, entity.id);
    for (const AuthoredActor& actor : config.authoredActors)
        addMatch(EditorObjectKind::AuthoredActor, actor.id);
    for (const AuthoredBlock& block : config.blocks) addMatch(EditorObjectKind::Block, block.id);
    for (const MapVehicleSpawn& vehicle : config.vehicles)
        addMatch(EditorObjectKind::Vehicle, vehicle.id);
    for (const MapAttachment& attachment : config.attachments)
        addMatch(EditorObjectKind::Attachment, attachment.id);
    for (const AuthoredConstraint& constraint : config.constraints)
        addMatch(EditorObjectKind::Rope, constraint.id);
    for (const GenerationZone& zone : config.generationZones)
        addMatch(EditorObjectKind::GenerationZone, zone.id);
    for (const AuthoredChunk& chunk : config.chunks) {
        addMatch(EditorObjectKind::Chunk, chunk.id);
        for (const ChunkPart& part : chunk.parts)
            addMatch(EditorObjectKind::ChunkPart, chunk.id + "/" + part.id);
        for (const AuthoredChunkConnector& connector : chunk.connectors)
            addMatch(EditorObjectKind::ChunkConnector, chunk.id + "/" + connector.id);
        for (const ChunkSpawnPoint& spawn : chunk.spawnPoints)
            addMatch(EditorObjectKind::ChunkSpawn, chunk.id + "/" + spawn.id);
    }
    if (const World* world = mimita::game::worldPtr()) {
        for (const MapGLBObject& object : world->render().mesh.objects)
            addMatch(EditorObjectKind::MapGLBObject, object.id);
        for (size_t i = 0; i < world->spawnPoints.size(); ++i)
            addMatch(EditorObjectKind::SpawnPoint, spawnPointId(i));
    }
    visitEditorActors([&](const EditorActorView& actor) {
        addMatch(EditorObjectKind::Actor, actor.id);
    });
    for (const MapObjectGroup& group : config.objectGroups)
        if (group.type == "folder")
            addMatch(EditorObjectKind::Folder, group.id);
    if (matches.empty()) { error = "object_not_found"; return false; }
    if (matches.size() > 1) {
        // Prefer the canonical folder path if the raw id names a folder only.
        error = "ambiguous_id";
        return false;
    }
    out = matches.front();
    return true;
}

bool MapEditor::copyObjectPath(const EditorObjectRef& ref)
{
    if (!editorObjectRefAvailable(ref)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.object.path_copy_failed", ref.id,
            "object path not copied because object is unavailable", 0,
            {{"map_id", mapId()}, {"kind", kindName(ref.kind)}, {"id", ref.id},
             {"reason", "object_not_found"}},
            __FILE__, __LINE__, __func__);
        notify("copy path failed: object not found");
        return false;
    }
    const std::string path = objectPath(ref);
    if (!mimita::game::hostClipboardSet(path)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.object.path_copy_failed", ref.id,
            "object path clipboard write failed", 0,
            {{"map_id", mapId()}, {"path", path}, {"kind", kindName(ref.kind)},
             {"id", ref.id}, {"reason", "clipboard_failed"}},
            __FILE__, __LINE__, __func__);
        notify("copy path failed");
        return false;
    }
    notify("copied " + path);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object.path_copied", ref.id,
        "canonical object path copied", 0,
        {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
         {"path", path}, {"kind", kindName(ref.kind)}, {"id", ref.id},
         {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool MapEditor::inspectObject(const std::string& pathOrId,
                              std::string& report) const
{
    EditorObjectRef ref;
    std::string error;
    if (!resolveObjectPath(pathOrId, ref, error)) {
        report = "inspect rejected: " + error + " (" + pathOrId + ")";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.object.inspected", pathOrId,
            "object inspect rejected", 0,
            {{"map_id", mapId()}, {"input", pathOrId}, {"ok", false},
             {"reason", error}, {"report", report}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    const MapConfigRegistry& registry = MapConfigRegistry::instance();
    const glm::vec3 pos = objectPosition(ref);
    std::string source = "map_json";
    std::string state;
    std::string properties;
    char buffer[512];
    const auto fmtPos = [&]() {
        std::snprintf(buffer, sizeof(buffer), "pos=(%.3f,%.3f,%.3f)",
                      pos.x, pos.y, pos.z);
        return std::string(buffer);
    };
    switch (ref.kind) {
    case EditorObjectKind::Entity:
        if (const MapEntity* entity = entityFor(ref)) {
            state = std::string("enabled=") + (entity->enabled ? "1" : "0") +
                " visible=" + (entity->visible ? "1" : "0");
            properties = "type=" + entity->type + " tag=" + entity->tag;
        }
        break;
    case EditorObjectKind::Block:
        if (const AuthoredBlock* block = blockFor(ref)) {
            state = std::string("enabled=") + (block->enabled ? "1" : "0") +
                " visible=" + (block->visible ? "1" : "0") +
                " collision=" + (block->collision ? "1" : "0") +
                " anchored=" + (block->anchored ? "1" : "0");
            std::snprintf(buffer, sizeof(buffer),
                          "shape=%s size=(%.2f,%.2f,%.2f)",
                          block->shape.c_str(), block->size.x, block->size.y,
                          block->size.z);
            properties = buffer;
        }
        break;
    case EditorObjectKind::Vehicle:
        if (const MapVehicleSpawn* vehicle = vehicleFor(ref)) {
            state = std::string("enabled=") + (vehicle->enabled ? "1" : "0");
            properties = "template=" + vehicle->templateId;
        }
        break;
    case EditorObjectKind::BombSite:
        if (const BombSite* site = registry.findSite(ref.id)) {
            state = std::string("visible_debug=") + (site->visibleDebug ? "1" : "0");
            properties = "radius=" + std::to_string(site->radius);
        }
        break;
    case EditorObjectKind::PayloadRoutePoint:
        if (const PayloadRoutePoint* route = routeFor(ref)) {
            state = std::string("enabled=") + (route->enabled ? "1" : "0") +
                " checkpoint=" + (route->checkpoint ? "1" : "0") +
                " final=" + (route->final ? "1" : "0");
            properties = "radius=" + std::to_string(route->radius) +
                " order=" + std::to_string(route->order);
        }
        break;
    case EditorObjectKind::PayloadCartOrigin:
        state = "present=1";
        properties = "yaw=" + std::to_string(registry.payload().cartYaw);
        break;
    case EditorObjectKind::MapGLBObject:
        if (const MapGLBObject* object = mapObjectFor(ref)) {
            const MapGLBObjectOverride* override =
                registry.findGLBObjectOverride(ref.id);
            const bool deleted = override && override->deleted;
            const bool visible = override ? override->visible : !object->hidden;
            const bool collision = override ? override->collision : true;
            state = std::string("visible=") + (visible ? "1" : "0") +
                " collision=" + (collision ? "1" : "0") +
                " deleted=" + (deleted ? "1" : "0") +
                " hidden=" + (object->hidden ? "1" : "0");
            properties = "name=" + object->name + " node=" +
                std::to_string(object->nodeIndex) + " verts=" +
                std::to_string(object->vertexCount);
            source = "glb";
        }
        break;
    case EditorObjectKind::SpawnPoint:
        if (const SpawnPoint* spawn = spawnPointFor(ref)) {
            const MapSpawnManifestEntry* manifestEntry =
                registry.findSpawnManifestEntry(spawn->stableId, ref.id);
            const bool spawnEnabled = !manifestEntry ||
                (manifestEntry->enabled && !manifestEntry->orphaned);
            state = std::string("inherited=1 enabled=") +
                (spawnEnabled ? "1" : "0") +
                " arena=" + std::to_string(spawn->arenaIndex);
            properties = "tag=" + spawn->tag +
                (spawn->stableId.empty() ? "" : " source_node=" + spawn->stableId);
            source = manifestEntry ? "map_glb_manifest" : "glb_spawn";
        }
        break;
    case EditorObjectKind::Folder: {
        const MapObjectGroup* folder = registry.findObjectGroup(ref.id);
        if (folder) {
            state = "organizational=1 parent_folder=" + folder->parentFolderId;
            properties = "members=" + std::to_string(folder->members.size()) +
                " name=" + folder->name;
            source = "map_json_organization";
        }
        break;
    }
    case EditorObjectKind::Attachment:
        if (const MapAttachment* attachment = attachmentFor(ref)) {
            state = std::string("anchored=") + (attachment->anchored ? "1" : "0");
            properties = "type=" + attachment->type + " parent=" +
                attachment->parentKind + ":" + attachment->parentId;
        }
        break;
    case EditorObjectKind::Rope:
        if (const AuthoredConstraint* constraint = ropeFor(ref)) {
            state = std::string("enabled=") +
                (constraint->enabled ? "1" : "0");
            properties = "type=" + constraint->kind +
                " from=" + constraint->from + " to=" + constraint->to +
                " length=" + std::to_string(constraint->length) +
                " rest_length=" + std::to_string(constraint->restLength);
        }
        break;
    default:
        state = "present=1";
        break;
    }
    const std::string name = objectName(ref);
    std::ostringstream out;
    out << "id=" << ref.id << " kind=" << kindName(ref.kind)
        << " path=" << objectPath(ref)
        << (name.empty() ? "" : " name=" + name)
        << " source=" << source << " " << fmtPos()
        << (state.empty() ? "" : " state=" + state)
        << (properties.empty() ? "" : " properties=" + properties);
    report = out.str();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object.inspected", ref.id,
        "object inspected by canonical path/id", 0,
        {{"map_id", mapId()}, {"input", pathOrId},
         {"ok", true}, {"path", objectPath(ref)},
         {"kind", kindName(ref.kind)}, {"id", ref.id},
         {"source", source}, {"state", state}, {"report", report}},
        __FILE__, __LINE__, __func__);
    return true;
}

std::string MapEditor::createFolder(const std::string& requestedName,
                                    const std::string& parentFolderId,
                                    std::string* outError)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::string name = requestedName;
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front())))
        name.erase(name.begin());
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back())))
        name.pop_back();
    if (name.empty()) name = "Folder";
    if (!parentFolderId.empty()) {
        const MapObjectGroup* parent = registry.findObjectGroup(parentFolderId);
        if (!parent || parent->type != "folder") {
            if (outError) *outError = "parent_not_folder";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.folder.parent_rejected", parentFolderId,
                "folder creation rejected because parent is not a folder", 0,
                {{"map_id", mapId()}, {"parent_folder_id", parentFolderId},
                 {"reason", "parent_not_folder"}},
                __FILE__, __LINE__, __func__);
            return {};
        }
    }
    pushUndo("create folder");
    const std::string id = registry.createObjectGroup(
        "folder", {}, "", "", name, parentFolderId);
    if (id.empty()) {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        if (outError) *outError = "folder_create_failed";
        return {};
    }
    if (!parentFolderId.empty()) {
        mExpandedFolders[parentFolderId] = true;
        ++mExplorerExpandVersion;
    }
    const EditorObjectRef ref{EditorObjectKind::Folder, id};
    selectOnly(ref);
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.folder.created", id, "organizational folder created", 0,
        {{"map_id", mapId()}, {"folder_id", id}, {"name", name},
         {"parent_folder_id", parentFolderId},
         {"path", objectPath(ref)}, {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    notify("created folder " + id);
    return id;
}

bool MapEditor::moveFolder(const std::string& folderId,
                           const std::string& parentFolderId,
                           std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    MapObjectGroup* folder = registry.findObjectGroupMutable(folderId);
    if (!folder || folder->type != "folder") {
        error = "folder_not_found";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.folder.parent_rejected", folderId,
            "folder move rejected", 0,
            {{"map_id", mapId()}, {"folder_id", folderId},
             {"parent_folder_id", parentFolderId}, {"reason", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    if (!parentFolderId.empty()) {
        const MapObjectGroup* parent = registry.findObjectGroup(parentFolderId);
        if (!parent || parent->type != "folder") {
            error = "parent_not_folder";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.folder.parent_rejected", folderId,
                "folder move rejected", 0,
                {{"map_id", mapId()}, {"folder_id", folderId},
                 {"parent_folder_id", parentFolderId}, {"reason", error}},
                __FILE__, __LINE__, __func__);
            return false;
        }
    }
    if (folderWouldCycle(folderId, parentFolderId)) {
        error = "parent_cycle";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.folder.parent_rejected", folderId,
            "folder move rejected to prevent a cycle", 0,
            {{"map_id", mapId()}, {"folder_id", folderId},
             {"parent_folder_id", parentFolderId}, {"reason", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    if (folder->parentFolderId == parentFolderId) {
        error.clear();
        return true;
    }
    const std::string oldParent = folder->parentFolderId;
    pushUndo("move folder " + folderId);
    folder = registry.findObjectGroupMutable(folderId);
    if (!folder) { error = "folder_not_found"; return false; }
    folder->parentFolderId = parentFolderId;
    registry.markChanged();
    if (!parentFolderId.empty()) {
        mExpandedFolders[parentFolderId] = true;
        ++mExplorerExpandVersion;
    }
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.folder.parent_changed", folderId,
        "organizational folder moved without changing world transforms", 0,
        {{"map_id", mapId()}, {"folder_id", folderId},
         {"old_parent_folder_id", oldParent},
         {"parent_folder_id", parentFolderId},
         {"path", objectPath({EditorObjectKind::Folder, folderId})},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.folder.moved", folderId,
        "organizational folder reparented", 0,
        {{"map_id", mapId()}, {"folder_id", folderId},
         {"old_parent_folder_id", oldParent},
         {"parent_folder_id", parentFolderId},
         {"path", objectPath({EditorObjectKind::Folder, folderId})},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool MapEditor::moveObjectToFolder(const EditorObjectRef& ref,
                                   const std::string& folderId,
                                   std::string& error)
{
    if (ref.kind == EditorObjectKind::Folder)
        return moveFolder(ref.id, folderId, error);
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    if (!editorObjectRefAvailable(ref)) {
        error = "object_not_found";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.folder.parent_rejected", ref.id,
            "object folder membership rejected", 0,
            {{"map_id", mapId()}, {"kind", kindName(ref.kind)}, {"id", ref.id},
             {"folder_id", folderId}, {"reason", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    if (!folderId.empty()) {
        const MapObjectGroup* folder = registry.findObjectGroup(folderId);
        if (!folder || folder->type != "folder") {
            error = "target_not_folder";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.folder.parent_rejected", ref.id,
                "object folder membership rejected", 0,
                {{"map_id", mapId()}, {"kind", kindName(ref.kind)}, {"id", ref.id},
                 {"folder_id", folderId}, {"reason", error}},
                __FILE__, __LINE__, __func__);
            return false;
        }
    }
    const std::string kind = kindName(ref.kind);
    const std::string oldFolder = folderIdForMember(ref);
    if (oldFolder == folderId) { error.clear(); return true; }
    pushUndo("move to folder " + ref.id);
    bool changed = false;
    for (MapObjectGroup& group : registry.objectGroupsMutable()) {
        if (group.type != "folder") continue;
        const size_t before = group.members.size();
        group.members.erase(std::remove_if(group.members.begin(), group.members.end(),
            [&](const MapGroupMember& member) {
                return member.kind == kind && member.id == ref.id;
            }), group.members.end());
        if (group.members.size() != before) changed = true;
    }
    if (!folderId.empty()) {
        if (MapObjectGroup* target = registry.findObjectGroupMutable(folderId)) {
            target->members.push_back({kind, ref.id});
            changed = true;
        }
    }
    if (!changed) {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        error.clear();
        return true;
    }
    registry.markChanged();
    if (!folderId.empty()) {
        mExpandedFolders[folderId] = true;
        ++mExplorerExpandVersion;
    }
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object.folder_moved", ref.id,
        "object organizational folder membership changed; world transform preserved",
        0,
        {{"map_id", mapId()}, {"kind", kind}, {"id", ref.id},
         {"old_folder_id", oldFolder}, {"folder_id", folderId},
         {"path", objectPath(ref)}, {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.folder.moved", ref.id,
        "organizational folder membership moved", 0,
        {{"map_id", mapId()}, {"kind", kind}, {"id", ref.id},
         {"old_folder_id", oldFolder}, {"folder_id", folderId},
         {"path", objectPath(ref)}, {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool MapEditor::moveObjectToFolder(const std::string& pathOrId,
                                   const std::string& folderId,
                                   std::string& error)
{
    EditorObjectRef ref;
    if (!resolveObjectPath(pathOrId, ref, error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.folder.parent_rejected", pathOrId,
            "object path did not resolve for folder move", 0,
            {{"map_id", mapId()}, {"ref", pathOrId},
             {"folder_id", folderId}, {"reason", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    return moveObjectToFolder(ref, folderId, error);
}

bool MapEditor::deleteFolder(const std::string& folderId, std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const MapObjectGroup* folder = registry.findObjectGroup(folderId);
    if (!folder || folder->type != "folder") {
        error = "folder_not_found";
        return false;
    }
    const std::string parent = folder->parentFolderId;
    const size_t releasedMembers = folder->members.size();    pushUndo("delete folder " + folderId);
    size_t reparented = 0;
    for (MapObjectGroup& group : registry.objectGroupsMutable()) {
        if (group.type != "folder" || group.id == folderId) continue;
        if (group.parentFolderId == folderId) {
            group.parentFolderId = parent;
            ++reparented;
        }
    }
    const bool removed = registry.deleteObjectGroup(folderId);
    if (removed) {
        mExpandedFolders.erase(folderId);
        ++mExplorerExpandVersion;
        mSelection.erase(std::remove_if(mSelection.begin(), mSelection.end(),
            [&](const EditorObjectRef& ref) {
                return ref.kind == EditorObjectKind::Folder && ref.id == folderId;
            }), mSelection.end());
        if (dirty()) autosave();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.folder.deleted", folderId,
            "organizational folder deleted without deleting contained objects", 0,
            {{"map_id", mapId()}, {"folder_id", folderId},
             {"parent_folder_id", parent},
             {"reparented_folders", reparented},
             {"released_members", releasedMembers},
             {"revision", registry.revision()}},
            __FILE__, __LINE__, __func__);
        notify("deleted folder " + folderId);
    } else {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        error = "folder_delete_failed";
    }
    return removed;
}

bool MapEditor::renameObject(const std::string& pathOrId,
                             const std::string& name,
                             std::string& error)
{
    EditorObjectRef ref;
    if (!resolveObjectPath(pathOrId, ref, error)) return false;
    if (objectName(ref) == name) { error.clear(); return true; }
    pushUndo("rename " + ref.id);
    const bool ok = applyNameToRef(ref, name, error);
    if (!ok) {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        return false;
    }
    if (dirty()) autosave();
    return true;
}

bool MapEditor::applyNameToRef(const EditorObjectRef& ref,
                               const std::string& name,
                               std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const std::string oldName = objectName(ref);
    bool changed = false;
    auto updateName = [&](std::string& field) {
        if (field == name) return;
        field = name;
        changed = true;
    };
    if (ref.kind == EditorObjectKind::Folder) {
        MapObjectGroup* folder = registry.findObjectGroupMutable(ref.id);
        if (!folder || folder->type != "folder") { error = "object_not_found"; return false; }
        updateName(folder->name);
    } else if (ref.kind == EditorObjectKind::Entity) {
        MapEntity* entity = registry.findEntityMutable(ref.id);
        if (!entity) { error = "object_not_found"; return false; }
        updateName(entity->name);
    } else if (ref.kind == EditorObjectKind::AuthoredActor) {
        AuthoredActor* actor = registry.findAuthoredActorMutable(ref.id);
        if (!actor) { error = "object_not_found"; return false; }
        updateName(actor->name);
    } else if (ref.kind == EditorObjectKind::Block) {
        AuthoredBlock* block = registry.findBlockMutable(ref.id);
        if (!block) { error = "object_not_found"; return false; }
        updateName(block->name);
    } else if (ref.kind == EditorObjectKind::Vehicle) {
        MapVehicleSpawn* vehicle = registry.findVehicleMutable(ref.id);
        if (!vehicle) { error = "object_not_found"; return false; }
        updateName(vehicle->name);
    } else if (ref.kind == EditorObjectKind::PayloadRoutePoint) {
        PayloadRoutePoint* route = registry.findPayloadRoutePointMutable(ref.id);
        if (!route) { error = "object_not_found"; return false; }
        updateName(route->name);
    } else if (ref.kind == EditorObjectKind::BombSite) {
        bool found = false;
        for (BombSite& candidate : registry.bombSitesMutable()) {
            if (candidate.id != ref.id) continue;
            updateName(candidate.name);
            found = true;
            break;
        }
        if (!found) { error = "object_not_found"; return false; }
    } else if (ChunkPart* part = ref.kind == EditorObjectKind::ChunkPart
                                    ? chunkPartFor(ref) : nullptr) {
        updateName(part->name);
    } else if (AuthoredChunkConnector* connector =
                   ref.kind == EditorObjectKind::ChunkConnector
                       ? chunkConnectorFor(ref) : nullptr) {
        updateName(connector->name);
    } else if (ChunkSpawnPoint* spawn = ref.kind == EditorObjectKind::ChunkSpawn
                                           ? chunkSpawnFor(ref) : nullptr) {
        updateName(spawn->name);
    } else if (ref.kind == EditorObjectKind::MapGLBObject) {
        if (MapGLBObject* object = mapObjectFor(ref)) {
            const bool objectNameChanged = object->name != name;
            MapGLBObjectOverride* existing =
                registry.findGLBObjectOverrideMutable(ref.id);
            const bool overrideNameChanged =
                existing && existing->name != name;
            bool created = false;
            if (objectNameChanged) object->name = name;
            if (existing) {
                if (overrideNameChanged) existing->name = name;
            } else if (objectNameChanged || name.empty()) {
                MapGLBObjectOverride createdOverride;
                createdOverride.id = ref.id;
                createdOverride.name = name;
                createdOverride.position = glm::vec3(object->transform[3]);
                registry.glbObjectsMutable().push_back(createdOverride);
                created = true;
            }
            changed = objectNameChanged || overrideNameChanged || created;
        } else {
            error = "object_not_found";
            return false;
        }
    } else if (ref.kind == EditorObjectKind::Rope) {
        for (AuthoredConstraint& constraint : registry.constraintsMutable())
            if (constraint.id == ref.id) { updateName(constraint.name); break; }
    } else if (ref.kind == EditorObjectKind::Attachment) {
        for (MapAttachment& attachment : registry.attachmentsMutable())
            if (attachment.id == ref.id) { updateName(attachment.name); break; }
    } else {
        error = "rename_not_supported";
        return false;
    }
    if (!changed) { error.clear(); return true; }
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.rename.apply", ref.id, "object display name changed", 0,
        {{"kind", kindName(ref.kind)}, {"id", ref.id},
         {"old_name", oldName}, {"new_name", name},
         {"path", objectPath(ref)},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool MapEditor::finishOutlinerDrag(const glm::vec2& cursor)
{
    if (!mOutlinerDragPending || !mOutlinerDragging) return false;
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    const float panelX = screenWidth() - cfg.outlinerWidth;
    const float panelTop = cfg.outlinerTop;
    const float panelBottom = screenHeight() - cfg.outlinerBottomPadding;
    std::string error;
    bool ok = false;
    std::string dropTarget = "root";
    if (cursor.x < panelX || cursor.x > screenWidth() ||
        cursor.y < panelTop || cursor.y > panelBottom) {
        error = "outside_outliner";
    } else {
        const int row = outlinerRowAt(cursor.x, cursor.y);
        if (row >= 0) {
            std::vector<EditorObjectRef> objects;
            collectEditorObjects(objects);
            if (row < (int)objects.size()) {
                const EditorObjectRef& target = objects[(size_t)row];
                if (target.kind == EditorObjectKind::Folder) {
                    dropTarget = target.id;
                    ok = moveObjectToFolder(mOutlinerDragRef, target.id, error);
                } else {
                    error = "drop_target_not_folder";
                }
            } else {
                error = "drop_target_missing";
            }
        } else {
            // Dropping on empty Explorer space removes organizational folder
            // membership; the object returns to the world root.
            dropTarget = "root";
            ok = moveObjectToFolder(mOutlinerDragRef, "", error);
        }
    }
    if (!ok) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.folder.parent_rejected", mOutlinerDragRef.id,
            "outliner drag/drop folder organization rejected", 0,
            {{"map_id", mapId()}, {"kind", kindName(mOutlinerDragRef.kind)},
             {"id", mOutlinerDragRef.id}, {"drop_target", dropTarget},
             {"reason", error}, {"cursor", {cursor.x, cursor.y}}},
            __FILE__, __LINE__, __func__);
        notify("folder move rejected: " + error);
    } else {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.outliner.folder_drop", mOutlinerDragRef.id,
            "outliner drag/drop changed organizational folder membership", 0,
            {{"map_id", mapId()}, {"kind", kindName(mOutlinerDragRef.kind)},
             {"id", mOutlinerDragRef.id}, {"drop_target", dropTarget},
             {"cursor", {cursor.x, cursor.y}}},
            __FILE__, __LINE__, __func__);
        notify("moved " + mOutlinerDragRef.id + " to " +
               (dropTarget == "root" ? std::string("world root") : dropTarget));
    }
    return ok;
}

void MapEditor::buildEditorObjectsUncached(std::vector<EditorObjectRef>& out) const
{
    out.clear();
    const auto& config = MapConfigRegistry::instance().current();
    std::string filter = mOutlinerFilter;
    std::transform(filter.begin(), filter.end(), filter.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    auto matches = [&](const std::string& text) {
        if (filter.empty()) return true;
        std::string haystack = text;
        std::transform(haystack.begin(), haystack.end(), haystack.begin(),
            [](unsigned char c) { return (char)std::tolower(c); });
        return haystack.find(filter) != std::string::npos;
    };

    std::vector<EditorObjectRef> flat;
    auto append = [&](EditorObjectKind kind, const std::string& id) {
        flat.push_back({kind, id, 0});
    };
    if (const auto& payload = config.payload; payload.hasCartOrigin &&
        matches("cart_origin cart"))
        append(EditorObjectKind::PayloadCartOrigin, "cart_origin");
    for (const auto& site : config.bombSites) {
        if (matches(site.id + " " + site.name + " bombsite site"))
            append(EditorObjectKind::BombSite, site.id);
    }
    for (const auto& goal : config.arena.goals) {
        if (matches(goal.id + " " + goal.team +
                    " goal goal_volume goalvolume"))
            append(EditorObjectKind::GoalVolume, goal.id);
    }
    for (const auto& route : config.payload.route) {
        if (matches(route.id + " " + route.name + " route"))
            append(EditorObjectKind::PayloadRoutePoint, route.id);
    }
    if (mimita::game::worldPtr()) {
        for (const auto& object : mimita::game::worldPtr()->render().mesh.objects) {
            const MapGLBObjectOverride* override =
                MapConfigRegistry::instance().findGLBObjectOverride(object.id);
            const bool deleted = override && override->deleted;
            if (deleted) continue;
            const bool hidden = (override && !override->visible) || object.hidden;
            const std::string state = std::string(deleted ? " deleted" : "") +
                (hidden ? " hidden" : "") + (deleted ? " disabled" : "");
            if (matches(object.id + " " + object.name + state + " glb"))
                append(EditorObjectKind::MapGLBObject, object.id);
        }
    }
    visitEditorActors([&](const EditorActorView& actor) {
        if (matches(actor.id + " " + actor.name + " actor"))
            append(EditorObjectKind::Actor, actor.id);
    });
    for (const auto& entity : config.entities) {
        const std::string state =
            std::string(entity.enabled ? "" : " disabled") +
            (entity.visible ? "" : " hidden") +
            (entity.type == "spawnpoint" ? " spawn spawnpoint source=map_json" : "");
        if (matches(entity.id + " " + entity.name + " " + entity.type + " " +
                    entity.tag + state + " entity"))
            append(EditorObjectKind::Entity, entity.id);
    }
    // Inherited GLB spawn points are world data outside the authored entity
    // list; expose them unless the same map-local point is already authored.
    if (const World* world = mimita::game::worldPtr()) {
        for (size_t i = 0; i < world->spawnPoints.size(); ++i) {
            const SpawnPoint& spawn = world->spawnPoints[i];
            bool duplicateAuthored = false;
            for (const MapEntity& entity : config.entities) {
                if (entity.type != "spawnpoint") continue;
                const bool sameTag = !spawn.tag.empty() &&
                    (entity.tag == spawn.tag || entity.name == spawn.tag ||
                     entity.id == spawn.tag);
                const bool samePosition =
                    glm::length(entity.position - spawn.position) <= 0.05f;
                if (sameTag || samePosition) { duplicateAuthored = true; break; }
            }
            if (duplicateAuthored) continue;
            const std::string id = spawnPointId(i);
            const MapSpawnManifestEntry* manifestEntry =
                MapConfigRegistry::instance().findSpawnManifestEntry(
                    spawn.stableId, id);
            if (MapConfigRegistry::instance().hasCompleteSpawnManifest() &&
                !manifestEntry) continue;
            const bool spawnEnabled = !manifestEntry ||
                (manifestEntry->enabled && !manifestEntry->orphaned);
            const std::string haystack = id + " " + spawn.tag +
                " spawn spawnpoint glb inherited " +
                (spawnEnabled ? "enabled" : "disabled") +
                (manifestEntry ? " source=map_glb_manifest" : " source=glb_spawn") +
                " arena=" + std::to_string(spawn.arenaIndex);
            if (matches(haystack)) append(EditorObjectKind::SpawnPoint, id);
        }
    }
    const auto& attachments = config.attachments;
    auto appendChildren = [&](auto&& self, const std::string& parentKind,
                              const std::string& parentId) -> void {
        for (const MapAttachment& attachment : attachments) {
            if (attachment.parentKind != parentKind ||
                attachment.parentId != parentId)
                continue;
            const std::string haystack = attachment.id + " " + attachment.name +
                " " + attachment.type + " " + attachment.value + " attachment child";
            if (!matches(haystack)) continue;
            append(EditorObjectKind::Attachment, attachment.id);
            const auto expanded = mExpandedObjects.find(attachment.id);
            if (expanded != mExpandedObjects.end() ? expanded->second : !filter.empty())
                self(self, "attachment", attachment.id);
        }
    };
    for (const AuthoredActor& actor : config.authoredActors) {
        if (!matches(actor.id + " " + actor.name + " " + actor.presetId +
                     " " + actor.behaviorProfile + " authored actor")) continue;
        append(EditorObjectKind::AuthoredActor, actor.id);
        const auto expanded = mExpandedObjects.find(actor.id);
        if (expanded != mExpandedObjects.end() ? expanded->second : !filter.empty())
            appendChildren(appendChildren, "authored_actor", actor.id);
    }
    for (const auto& block : config.blocks) {
        const std::string state = std::string(block.enabled ? "" : " disabled") +
            (block.visible ? "" : " hidden") +
            (block.collision ? "" : " no_collision") +
            (block.anchored ? "" : " dynamic");
        if (!matches(block.id + " " + block.name + state + " block"))
            continue;
        append(EditorObjectKind::Block, block.id);
        const auto expanded = mExpandedObjects.find(block.id);
        const bool isExpanded = expanded != mExpandedObjects.end()
            ? expanded->second : !filter.empty();
        if (isExpanded) appendChildren(appendChildren, "block", block.id);
    }
    for (const MapAttachment& attachment : attachments) {
        if (attachment.parentKind == "block" || attachment.parentKind == "attachment" ||
            attachment.parentKind == "authored_actor")
            continue;
        if (matches(attachment.id + " " + attachment.name + " " +
                    attachment.type + " " + attachment.value + " attachment"))
            append(EditorObjectKind::Attachment, attachment.id);
    }
    for (const AuthoredConstraint& constraint : config.constraints) {
        const std::string state = constraint.enabled ? "" : " disabled hidden";
        if (matches(constraint.id + " " + constraint.name + " " +
                    constraint.kind + " " + constraint.from + " " +
                    constraint.to + state + " constraint rope"))
            append(EditorObjectKind::Rope, constraint.id);
    }
    for (const auto& vehicle : config.vehicles) {
        const std::string state = vehicle.enabled ? "" : " disabled hidden";
        if (matches(vehicle.id + " " + vehicle.name + " " + vehicle.templateId +
                    state + " vehicle car"))
            append(EditorObjectKind::Vehicle, vehicle.id);
    }
    for (const auto& zone : config.generationZones) {
        const std::string state = zone.enabled ? "" : " disabled hidden";
        if (matches(zone.id + " " + zone.name + " " + zone.modeId + " " +
                    zone.generatorVersion + state + " zone"))
            append(EditorObjectKind::GenerationZone, zone.id);
    }
    for (const auto& chunk : config.chunks) {
        const std::string chunkState = chunk.enabled ? "" : " disabled hidden";
        if (matches(chunk.id + " " + chunk.name + chunkState + " chunk root"))
            append(EditorObjectKind::Chunk, chunk.id);
        for (const auto& part : chunk.parts) {
            const std::string id = chunk.id + "/" + part.id;
            const std::string state = part.visible ? "" : " hidden";
            if (matches(id + " " + part.name + " " + part.kind + " " +
                        part.material + state + (part.collision ? "" : " no_collision") +
                        " chunk part primitive"))
                append(EditorObjectKind::ChunkPart, id);
        }
        for (const auto& connector : chunk.connectors) {
            const std::string id = chunk.id + "/" + connector.id;
            if (matches(id + " " + connector.name + " " + connector.side + " " +
                        connector.role + " " + connector.orientation +
                        " chunk connector"))
                append(EditorObjectKind::ChunkConnector, id);
        }
        for (const auto& spawn : chunk.spawnPoints) {
            const std::string id = chunk.id + "/" + spawn.id;
            const std::string state = spawn.enabled ? "" : " disabled hidden";
            if (matches(id + " " + spawn.name + " " + spawn.allowedActors +
                        state + " chunk spawn spawnpoint"))
                append(EditorObjectKind::ChunkSpawn, id);
        }
    }

    // Organizational folders are rows in the same Explorer. Membership is
    // independent from MapAttachment physical parenting and changes no
    // world transform.
    std::unordered_map<std::string, std::vector<const MapObjectGroup*>> childFolders;
    std::vector<const MapObjectGroup*> rootFolders;
    for (const MapObjectGroup& group : config.objectGroups) {
        if (group.type != "folder") continue;
        const MapObjectGroup* parent = group.parentFolderId.empty()
            ? nullptr : MapConfigRegistry::instance().findObjectGroup(group.parentFolderId);
        if (parent && parent->type == "folder" && parent->id != group.id)
            childFolders[parent->id].push_back(&group);
        else
            rootFolders.push_back(&group);
    }
    std::unordered_map<std::string, std::string> memberFolder;
    for (const MapObjectGroup& group : config.objectGroups) {
        if (group.type != "folder") continue;
        for (const MapGroupMember& member : group.members) {
            const std::string key = member.kind + "\x1f" + member.id;
            if (memberFolder.find(key) == memberFolder.end())
                memberFolder[key] = group.id;
        }
    }
    auto emitObject = [&](const EditorObjectRef& ref, int indent) {
        EditorObjectRef row = ref;
        row.indent = indent;
        out.push_back(row);
    };
    std::vector<EditorObjectRef> rootObjects;
    for (const EditorObjectRef& ref : flat) {
        const std::string key = kindName(ref.kind) + "\x1f" + ref.id;
        if (memberFolder.find(key) == memberFolder.end())
            rootObjects.push_back(ref);
    }
    std::unordered_set<const MapObjectGroup*> emitting;
    // Flatten folders recursively; when a filter is active keep ancestors of
    // matching descendants and expand matching branches.
    auto emitFolderRows = [&](auto&& self, const MapObjectGroup* folder,
                              int depth) -> bool {
        if (!folder || !emitting.insert(folder).second) return false;
        const std::string hay = folder->id + " " + folder->name + " folder";
        const bool selfMatch = matches(hay);
        const bool expanded = !filter.empty() || folderExpanded(folder->id);
        std::vector<EditorObjectRef> childRows;
        if (expanded) {
            if (auto it = childFolders.find(folder->id); it != childFolders.end()) {
                for (const MapObjectGroup* child : it->second) {
                    const size_t outBefore = out.size();
                    self(self, child, depth + 1);
                    if (out.size() > outBefore)
                        childRows.insert(childRows.end(), out.begin() + outBefore,
                                         out.end());
                    out.resize(outBefore);
                }
            }
            for (const EditorObjectRef& ref : flat) {
                if (ref.kind == EditorObjectKind::Folder) continue;
                const std::string key = kindName(ref.kind) + "\x1f" + ref.id;
                auto it = memberFolder.find(key);
                if (it == memberFolder.end() || it->second != folder->id) continue;
                EditorObjectRef row = ref;
                row.indent = depth + 1;
                childRows.push_back(row);
            }
        }
        emitting.erase(folder);
        if (!selfMatch && childRows.empty()) return false;
        EditorObjectRef folderRow{EditorObjectKind::Folder, folder->id, depth};
        out.push_back(folderRow);
        if (expanded)
            out.insert(out.end(), childRows.begin(), childRows.end());
        return true;
    };
    for (const MapObjectGroup* folder : rootFolders)
        emitFolderRows(emitFolderRows, folder, 0);
    for (const EditorObjectRef& ref : rootObjects)
        emitObject(ref, 0);
}

void MapEditor::collectEditorObjects(std::vector<EditorObjectRef>& out) const
{
    const auto started = std::chrono::steady_clock::now();
    const MapConfigRegistry& registry = MapConfigRegistry::instance();
    const World* world = mimita::game::worldPtr();
    const size_t spawnCount = world ? world->spawnPoints.size() : 0;
    const uint64_t worldStamp = world
        ? (world->render().renderRevision ^ (static_cast<uint64_t>(world->render().mesh.objects.size()) << 32))
        : 0;
    const bool hit = mExplorerCacheValid &&
        mExplorerCacheFilter == mOutlinerFilter &&
        mExplorerCacheRevision == registry.revision() &&
        mExplorerCacheExpandVersion == mExplorerExpandVersion &&
        mExplorerCacheSpawnCount == spawnCount &&
        mExplorerCacheWorldStamp == worldStamp;
    if (hit) {
        out = mExplorerCache;
        ++mExplorerCacheHits;
    } else {
        buildEditorObjectsUncached(out);
        mExplorerCache = out;
        mExplorerCacheFilter = mOutlinerFilter;
        mExplorerCacheRevision = registry.revision();
        mExplorerCacheExpandVersion = mExplorerExpandVersion;
        mExplorerCacheSpawnCount = spawnCount;
        mExplorerCacheWorldStamp = worldStamp;
        mExplorerCacheValid = true;
        ++mExplorerCacheMisses;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - started).count();
    const double now = std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const double elapsedMs = static_cast<double>(elapsed) / 1000.0;
    mExplorerEnumerateLogDurationSumMs += elapsedMs;
    mExplorerEnumerateLogMaxObjects = std::max(
        mExplorerEnumerateLogMaxObjects, out.size());
    if (now - mLastExplorerEnumerateLog >= 2.0) {
        const uint64_t totalSamples = mExplorerCacheHits + mExplorerCacheMisses;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.explorer.enumerate", mapId(),
            "cached Object Explorer enumeration timing window", 0,
            {{"map_id", mapId()}, {"cache_hit", hit},
             {"duration_us", elapsed}, {"object_count", out.size()},
             {"cache_hits", mExplorerCacheHits},
             {"cache_misses", mExplorerCacheMisses},
             {"revision", registry.revision()},
             {"spawn_count", spawnCount},
             {"filter_active", !mOutlinerFilter.empty()},
             {"window_seconds", 2.0},
             {"window_sample_count", totalSamples},
             {"window_max_objects", mExplorerEnumerateLogMaxObjects},
             {"last_call_ms", elapsedMs}},
            __FILE__, __LINE__, __func__);
        mLastExplorerEnumerateLog = now;
        mExplorerEnumerateLogDurationSumMs = 0.0;
        mExplorerEnumerateLogMaxObjects = 0;
    }
}

int MapEditor::outlinerRowAt(double screenX, double screenY) const
{
    const glm::vec2 cursor((float)screenX, (float)screenY);
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    const float x = screenWidth() - cfg.outlinerWidth;
    const float y = cfg.outlinerTop;
    const float panelHeight = screenHeight() - y - cfg.outlinerBottomPadding;
    const float listY = y + kOutlinerHeaderHeight;
    const float listH = std::max(40.0f,
        panelHeight - kOutlinerHeaderHeight - cfg.propertiesHeight - kOutlinerListGap);
    if (cursor.x < x + 4.0f || cursor.x > x + cfg.outlinerWidth - 12.0f ||
        cursor.y < listY || cursor.y > listY + listH)
        return -1;
    std::vector<EditorObjectRef> objects;
    collectEditorObjects(objects);
    const int row = (int)std::floor(
        (cursor.y - listY + mOutlinerScroll.scrollY) / cfg.rowHeight);
    bool showWorld;
    const auto projectRows = projectExplorerRows(showWorld);
    const int objectRow = row - (int)projectRows.size();
    return showWorld && objectRow >= 0 && objectRow < (int)objects.size() ? objectRow : -1;
}

bool MapEditor::wantsTextInput() const
{
    if ((mActive || mPlaytest.valid) && LuauCodeEditor::wantsTextInput()) return true;
    if (!mActive) return false;
    if (UiInputOwnership::instance().textInputActive()) return true;
    if (GuiTextFocus::instance().focused()) return true;
    if (LuauAppUi::textInputFocused()) return true;
    if (mOutlinerSearchFocused) return true;
    if (mAddObjectSearchFocused || mAddObjectSearch.focused) return true;
    if (mPropertyName.focused) return true;
    for (const UITextInputState& field : mPropertyPosition)
        if (field.focused) return true;
    for (const UITextInputState& field : mPropertySize)
        if (field.focused) return true;
    for (const UITextInputState& field : mPropertyRotation)
        if (field.focused) return true;
    for (const UITextInputState& field : mPropertyScale)
        if (field.focused) return true;
    if (mPropertyMaterial.focused) return true;
    for (const UITextInputState& field : mPropertyUvScale)
        if (field.focused) return true;
    return false;
}

void MapEditor::syncChunkPropertyFields()
{
    if (!mSelection.empty()) {
        const EditorObjectRef& ref = mSelection.front();
        const bool ownerChanged =
            !mPropertyOwnerValid || !(mPropertyOwner == ref);
        if (ownerChanged) {
            mPropertyMaterial.focused = false;
            uiTextInputResetHistory(mPropertyMaterial);
            for (UITextInputState& field : mPropertyUvScale) {
                field.focused = false;
                uiTextInputResetHistory(field);
            }
        }
    }
    if (mSelection.empty() ||
        (mSelection.front().kind != EditorObjectKind::ChunkPart &&
         mSelection.front().kind != EditorObjectKind::Block)) {
        mPropertyMaterial.focused = false;
        for (UITextInputState& field : mPropertyUvScale) field.focused = false;
        return;
    }
    const EditorObjectRef ref = mSelection.front();
    std::string material;
    glm::vec2 uv(1.0f);
    if (ref.kind == EditorObjectKind::Block) {
        const AuthoredBlock* block = blockFor(ref);
        if (!block) return;
        material = block->material;
        uv = block->uvScale;
    } else {
        const ChunkPart* part = chunkPartFor(ref);
        if (!part) return;
        material = part->material;
        uv = part->uvScale;
    }
    bool anyFocused = mPropertyMaterial.focused;
    for (const UITextInputState& field : mPropertyUvScale)
        anyFocused = anyFocused || field.focused;
    if (anyFocused) return;
    if (mPropertyMaterial.value != material) {
        mPropertyMaterial.value = material;
        uiTextInputResetHistory(mPropertyMaterial);
        mPropertyMaterial.cursorPos = (int)mPropertyMaterial.value.size();
        mPropertyMaterial.selectionStart = -1;
    }
    char value[32];
    std::snprintf(value, sizeof(value), "%.3f", uv.x);
    if (mPropertyUvScale[0].value != value) {
        mPropertyUvScale[0].value = value;
        uiTextInputResetHistory(mPropertyUvScale[0]);
        mPropertyUvScale[0].cursorPos = (int)mPropertyUvScale[0].value.size();
        mPropertyUvScale[0].selectionStart = -1;
    }
    std::snprintf(value, sizeof(value), "%.3f", uv.y);
    if (mPropertyUvScale[1].value != value) {
        mPropertyUvScale[1].value = value;
        uiTextInputResetHistory(mPropertyUvScale[1]);
        mPropertyUvScale[1].cursorPos = (int)mPropertyUvScale[1].value.size();
        mPropertyUvScale[1].selectionStart = -1;
    }
}

void MapEditor::applyChunkMaterial()
{
    setSelectedChunkPartMaterial(mPropertyMaterial.value);
}

void MapEditor::applyChunkUvScale()
{
    float u = 1.0f;
    float v = 1.0f;
    try {
        u = std::stof(mPropertyUvScale[0].value);
        v = std::stof(mPropertyUvScale[1].value);
    } catch (const std::exception&) {
        notify("invalid uv scale");
        return;
    }
    setSelectedChunkPartUvScale(u, v);
}

bool MapEditor::setSelectedChunkPartMaterial(const std::string& material)
{
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> changed;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind == EditorObjectKind::Block) {
            AuthoredBlock* block = reg.findBlockMutable(ref.id);
            if (!block) continue;
            bool hasOverride = false;
            for (const auto& face : block->faceMaterials) hasOverride |= !face.empty();
            if (block->material == material && !hasOverride) continue;
            if (changed.empty()) pushUndo("apply selection material");
            block->material = material;
            for (auto& face : block->faceMaterials) face.clear();
        } else if (ref.kind == EditorObjectKind::ChunkPart) {
            ChunkPart* part = chunkPartFor(ref);
            if (!part || !chunkFor(ref)) continue;
            bool hasOverride = false;
            for (const auto& face : part->faceMaterials) hasOverride |= !face.empty();
            if (part->material == material && !hasOverride) continue;
            if (changed.empty()) pushUndo("apply selection material");
            part->material = material;
            for (auto& face : part->faceMaterials) face.clear();
            std::string chunkId, partId;
            splitChunkRef(ref.id, chunkId, partId);
            StreamedWorldLayer::instance().updateMaterial(chunkId, partId, -1, material);
        } else {
            continue;
        }
        changed.push_back(ref);
    }
    if (changed.empty()) {
        if (mSelection.empty()) notify("select a block or chunk part first");
        return false;
    }
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    const auto renderRevision = mimita::game::worldPtr()
        ? mimita::game::worldPtr()->render().renderRevision : 0;
    for (const EditorObjectRef& ref : changed) {
        nlohmann::json fields = {
            {"project_id", currentWorldProjectId()}, {"map_id", mapId()},
            {"id", ref.id}, {"material", material},
            {"render_revision", renderRevision}, {"revision", reg.revision()},
            {"result", "applied"}
        };
        if (ref.kind == EditorObjectKind::Block) {
            const AuthoredBlock* block = reg.findBlock(ref.id);
            if (!block) continue;
            fields.update({{"kind", "block"}, {"chunk_id", ""},
                {"material_preset", block->materialPreset},
                {"color_rgba", {block->color.r, block->color.g, block->color.b, block->color.a}},
                {"opacity", block->opacity}, {"collision", block->collision},
                {"anchored", block->anchored}, {"shape", block->shape},
                {"size_m", {block->size.x, block->size.y, block->size.z}}});
        } else {
            const ChunkPart* part = chunkPartFor(ref);
            if (!part) continue;
            std::string chunkId, partId;
            splitChunkRef(ref.id, chunkId, partId);
            fields.update({{"kind", "chunk_part"}, {"chunk_id", chunkId},
                {"material_preset", part->materialPreset},
                {"color_rgba", {part->color.r, part->color.g, part->color.b, part->color.a}},
                {"opacity", part->opacity}, {"collision", part->collision},
                {"anchored", part->anchored}, {"shape", part->kind},
                {"size_m", {part->size.x, part->size.y, part->size.z}}});
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.surface.applied", ref.id, "selection material applied", 0,
            fields, __FILE__, __LINE__, __func__);
    }
    notify("material applied to " + std::to_string(changed.size()) + " object(s)");
    return true;
}

bool MapEditor::setSelectedCollision(bool enabled)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> changed;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind == EditorObjectKind::Block) {
            AuthoredBlock* block = reg.findBlockMutable(ref.id);
            if (!block || block->collision == enabled) continue;
            if (changed.empty()) pushUndo("set selection collision");
            block->collision = enabled;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::ChunkPart) {
            ChunkPart* part = chunkPartFor(ref);
            if (!part || part->collision == enabled) continue;
            if (changed.empty()) pushUndo("set selection collision");
            part->collision = enabled;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::MapGLBObject) {
            MapGLBObject* object = mapObjectFor(ref);
            if (!object) continue;
            MapGLBObjectOverride* override =
                reg.findGLBObjectOverrideMutable(ref.id);
            const bool current = override ? override->collision : true;
            if (current == enabled) continue;
            if (changed.empty()) pushUndo("set selection collision");
            if (!override) {
                MapGLBObjectOverride created;
                created.id = ref.id;
                created.name = object->name;
                created.position = glm::vec3(object->transform[3]);
                reg.glbObjectsMutable().push_back(created);
                override = &reg.glbObjectsMutable().back();
            }
            override->collision = enabled;
            changed.push_back(ref);
        }
    }
    if (changed.empty()) return false;
    reg.markChanged();
    rebuildGeometry();
    if (dirty()) autosave();
    const uint64_t renderRevision = mimita::game::worldPtr()
        ? mimita::game::worldPtr()->render().renderRevision : 0;
    for (const EditorObjectRef& ref : changed) {
        std::string chunkId;
        std::string itemId;
        if (ref.kind == EditorObjectKind::ChunkPart)
            splitChunkRef(ref.id, chunkId, itemId);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.surface.applied", ref.id,
            "surface collision flag applied", 0,
            {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
             {"kind", kindName(ref.kind)}, {"id", ref.id}, {"chunk_id", chunkId},
             {"collision", enabled}, {"applied_count", changed.size()},
             {"render_revision", renderRevision},
             {"revision", reg.revision()}, {"result", "applied"}},
            __FILE__, __LINE__, __func__);
    }
    notify(std::string("collision ") + (enabled ? "enabled" : "disabled") +
           " on " + std::to_string(changed.size()) + " object(s)");
    return true;
}

bool MapEditor::setSelectedAnchored(bool anchored)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> changed;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind == EditorObjectKind::Block) {
            AuthoredBlock* block = reg.findBlockMutable(ref.id);
            if (!block || block->anchored == anchored) continue;
            if (changed.empty()) pushUndo("set selection anchored");
            block->anchored = anchored;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::ChunkPart) {
            ChunkPart* part = chunkPartFor(ref);
            if (!part || part->anchored == anchored) continue;
            if (changed.empty()) pushUndo("set selection anchored");
            part->anchored = anchored;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::Attachment) {
            MapAttachment* attachment = nullptr;
            for (MapAttachment& candidate : reg.attachmentsMutable())
                if (candidate.id == ref.id) { attachment = &candidate; break; }
            if (!attachment || attachment->anchored == anchored) continue;
            if (changed.empty()) pushUndo("set selection anchored");
            attachment->anchored = anchored;
            changed.push_back(ref);
        }
    }
    if (changed.empty()) return false;
    reg.markChanged();
    if (dirty()) autosave();
    for (const EditorObjectRef& ref : changed)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.surface.applied", ref.id,
            "surface anchored flag applied", 0,
            {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
             {"kind", kindName(ref.kind)}, {"id", ref.id}, {"anchored", anchored},
             {"applied_count", changed.size()},
             {"revision", reg.revision()}, {"result", "applied"}},
            __FILE__, __LINE__, __func__);
    notify(std::string("anchored ") + (anchored ? "1" : "0") + " on " +
           std::to_string(changed.size()) + " object(s)");
    return true;
}

// R-MAP-EDITOR-SPAWN-01: enabled is authored per object.
bool MapEditor::setSelectedEnabled(bool enabled)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> changed;
    for (const EditorObjectRef& ref : mSelection) {
        bool* value = nullptr;
        if (ref.kind == EditorObjectKind::Entity) {
            if (MapEntity* entity = reg.findEntityMutable(ref.id))
                value = &entity->enabled;
        } else if (ref.kind == EditorObjectKind::Block) {
            if (AuthoredBlock* block = reg.findBlockMutable(ref.id))
                value = &block->enabled;
        } else if (ref.kind == EditorObjectKind::Vehicle) {
            if (MapVehicleSpawn* vehicle = reg.findVehicleMutable(ref.id))
                value = &vehicle->enabled;
        } else if (ref.kind == EditorObjectKind::GenerationZone) {
            for (GenerationZone& zone : reg.generationZonesMutable())
                if (zone.id == ref.id) { value = &zone.enabled; break; }
        } else if (ref.kind == EditorObjectKind::ChunkSpawn) {
            if (ChunkSpawnPoint* spawn = chunkSpawnFor(ref))
                value = &spawn->enabled;
        } else if (ref.kind == EditorObjectKind::Chunk) {
            for (AuthoredChunk& chunk : reg.chunksMutable())
                if (chunk.id == ref.id) { value = &chunk.enabled; break; }
        } else if (ref.kind == EditorObjectKind::AuthoredActor) {
            if (AuthoredActor* actor = reg.findAuthoredActorMutable(ref.id))
                value = &actor->enabled;
        } else if (ref.kind == EditorObjectKind::Rope) {
            for (AuthoredConstraint& constraint : reg.constraintsMutable())
                if (constraint.id == ref.id) {
                    value = &constraint.enabled; break;
                }
        } else if (ref.kind == EditorObjectKind::GoalVolume) {
            if (ArenaGoalConfig* goal = findArenaGoalMutable(reg.currentMutable(), ref.id))
                value = &goal->enabled;
        } else if (ref.kind == EditorObjectKind::PayloadRoutePoint) {
            if (PayloadRoutePoint* route = reg.findPayloadRoutePointMutable(ref.id))
                value = &route->enabled;
        }
        if (ref.kind == EditorObjectKind::SpawnPoint) {
            const SpawnPoint* spawn = spawnPointFor(ref);
            if (!spawn) continue;
            const MapSpawnManifestEntry* existing =
                reg.findSpawnManifestEntry(spawn->stableId, ref.id);
            const bool current = !existing ||
                (existing->enabled && !existing->orphaned);
            if (current == enabled) continue;
            if (changed.empty()) pushUndo("set selection enabled");
            MapSpawnManifestEntry* entry = ensureEditorSpawnEntry(
                reg, mimita::game::worldPtr(), spawn, ref.id,
                [this](size_t i) { return spawnPointId(i); });
            entry->enabled = enabled;
            entry->orphaned = false;
            changed.push_back(ref);
            continue;
        }
        if (!value || *value == enabled) continue;
        if (changed.empty()) pushUndo("set selection enabled");
        *value = enabled;
        changed.push_back(ref);
    }
    if (changed.empty()) return false;
    reg.markChanged();
    rebuildGeometry();
    if (dirty()) autosave();
    for (const EditorObjectRef& ref : changed)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.object.enabled", ref.id, "authored object enabled state applied", 0,
            {{"map_id", mapId()}, {"kind", kindName(ref.kind)}, {"id", ref.id},
             {"enabled", enabled}, {"applied_count", changed.size()},
             {"revision", reg.revision()}},
            __FILE__, __LINE__, __func__);
    notify(std::to_string(changed.size()) + (enabled ? " object(s) enabled" : " object(s) disabled"));
    return true;
}

bool MapEditor::setSelectedVisible(bool visible)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> changed;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind == EditorObjectKind::Block) {
            AuthoredBlock* block = reg.findBlockMutable(ref.id);
            if (!block || block->visible == visible) continue;
            if (changed.empty()) pushUndo("set selection visibility");
            block->visible = visible;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::ChunkPart) {
            ChunkPart* part = chunkPartFor(ref);
            if (!part || part->visible == visible) continue;
            if (changed.empty()) pushUndo("set selection visibility");
            part->visible = visible;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::Chunk) {
            for (AuthoredChunk& chunk : reg.chunksMutable()) {
                if (chunk.id != ref.id || chunk.visible == visible) continue;
                if (changed.empty()) pushUndo("set selection visibility");
                chunk.visible = visible;
                changed.push_back(ref);
                break;
            }
        } else if (ref.kind == EditorObjectKind::Entity) {
            MapEntity* entity = reg.findEntityMutable(ref.id);
            if (!entity || entity->visible == visible) continue;
            if (changed.empty()) pushUndo("set selection visibility");
            entity->visible = visible;
            changed.push_back(ref);
        } else if (ref.kind == EditorObjectKind::MapGLBObject) {
            MapGLBObject* object = mapObjectFor(ref);
            if (!object) continue;
            MapGLBObjectOverride* override =
                reg.findGLBObjectOverrideMutable(ref.id);
            const bool current = override ? override->visible : !object->hidden;
            if (current == visible) continue;
            if (changed.empty()) pushUndo("set selection visibility");
            if (!override) {
                MapGLBObjectOverride created;
                created.id = ref.id;
                created.name = object->name;
                created.position = glm::vec3(object->transform[3]);
                reg.glbObjectsMutable().push_back(created);
                override = &reg.glbObjectsMutable().back();
            }
            override->visible = visible;
            object->hidden = !visible;
            changed.push_back(ref);
        }
    }
    if (changed.empty()) {
        notify("visibility is not editable for this object");
        return false;
    }
    reg.markChanged();
    rebuildGeometry();
    if (dirty()) autosave();
    logEditorScene(currentWorldProjectId(), mapId(), "visibility");
    for (const EditorObjectRef& ref : changed)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.chunk.visibility.applied", ref.id,
            "authored object visibility applied", 0,
            {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
             {"kind", kindName(ref.kind)}, {"id", ref.id}, {"visible", visible},
             {"applied_count", changed.size()},
             {"revision", reg.revision()}, {"result", "applied"}},
            __FILE__, __LINE__, __func__);
    notify(std::string("visible ") + (visible ? "1" : "0") + " on " +
           std::to_string(changed.size()) + " object(s)");
    return true;
}

bool MapEditor::setSelectedBlockShape(const std::string& shape)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    const EditorObjectRef ref = mSelection.front();
    AuthoredBlock* block = ref.kind == EditorObjectKind::Block
                               ? reg.findBlockMutable(ref.id)
                               : nullptr;
    if (!block) return false;
    const std::string next = shape.empty() ? std::string{"box"} : shape;
    if (block->shape == "boolean" || next == "boolean") {
        notify("boolean parts keep their expression; use Boolean to create a new part");
        return false;
    }
    if (block->shape == next) return true;
    const bool wasLadder = block->shape == "ladder";
    pushUndo("block shape");
    block->shape = next;
    if (next == "ladder") {
        block->anchored = true;
        block->collision = false;
    } else if (wasLadder) {
        block->collision = true;
    }
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    mCollisionDirty = true;
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.block.shape", ref.id, "block shape set", 0,
        {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
         {"block_id", ref.id}, {"shape", block->shape}});
    return true;
}

bool MapEditor::setSelectedBlockProfile(const std::vector<glm::vec2>& points)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    const EditorObjectRef ref = mSelection.front();
    AuthoredBlock* block = ref.kind == EditorObjectKind::Block
                               ? reg.findBlockMutable(ref.id)
                               : nullptr;
    if (!block) return false;
    if (block->profile == points) return true;
    pushUndo("block profile");
    block->profile = points;
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    mCollisionDirty = true;
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.block.profile", ref.id, "block profile set", 0,
        {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
         {"block_id", ref.id}, {"points", points.size()}});
    return true;
}

bool MapEditor::setSelectedBlockShapeParam(const std::string& name, float value)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    const EditorObjectRef ref = mSelection.front();
    AuthoredBlock* block = ref.kind == EditorObjectKind::Block
                               ? reg.findBlockMutable(ref.id)
                               : nullptr;
    if (!block) return false;
    if (name == "arc") { if (block->arcDegrees == value) return true; pushUndo("block arc"); block->arcDegrees = value; }
    else if (name == "segments") { const int next = static_cast<int>(value); if (block->segments == next) return true; pushUndo("block segments"); block->segments = next; }
    else if (name == "convex") { if (block->convex == (value > 0.5f)) return true; pushUndo("block convex"); block->convex = value > 0.5f; }
    else if (name == "axis") { const int next = static_cast<int>(value); if (block->profileAxis == next) return true; pushUndo("block profile axis"); block->profileAxis = next; }
    else if (name == "radius_top") { if (block->radiusTop == value) return true; pushUndo("block radius top"); block->radiusTop = value; }
    else if (name == "flip") { if (block->profileFlip == (value > 0.5f)) return true; pushUndo("block profile flip"); block->profileFlip = value > 0.5f; }
    else return false;
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    mCollisionDirty = true;
    if (dirty()) autosave();
    return true;
}

bool MapEditor::booleanPreview(const std::string& operation,
                               const std::string& baseId,
                               const std::string& operandId,
                               std::string& error)
{
    error.clear();
    const auto started = std::chrono::steady_clock::now();
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const AuthoredBlock* base = registry.findBlock(baseId);
    const AuthoredBlock* operand = registry.findBlock(operandId);
    auto reject = [&](const std::string& reason) {
        error = reason;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.boolean.rejected", baseId, "boolean preview rejected", 0,
            nlohmann::json{{"map_id", mapId()}, {"operation", operation},
                           {"base_id", baseId}, {"operand_id", operandId},
                           {"stage", "preview"}, {"reason", reason},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    };
    if (operation != "subtract" && operation != "union")
        return reject("unknown_operation");
    if (baseId.empty() || operandId.empty() || baseId == operandId)
        return reject("invalid_operands");
    if (!base || !operand)
        return reject("operand_not_found");
    if (!base->enabled || !base->visible || !operand->enabled || !operand->visible)
        return reject("operand_disabled_or_hidden");
    if (base->shape != "box" && base->shape != "sphere" &&
        base->shape != "boolean")
        return reject("unsupported_base_shape");
    if (operand->shape != "box" && operand->shape != "sphere" &&
        operand->shape != "boolean")
        return reject("unsupported_operand_shape");

    AuthoredBlock result;
    MapBooleanStats stats;
    if (!mapBooleanBuildPart(*base, *operand, operation, result, &stats, error))
        return reject(error.empty() ? "boolean_failed" : error);
    result.id = baseId + "__boolean_preview";
    mBooleanPreviewValid = true;
    mBooleanPreviewOperation = operation;
    mBooleanPreviewBaseId = baseId;
    mBooleanPreviewOperandId = operandId;
    mBooleanPreviewBlock = result;
    mBooleanPreviewTriangles = stats.outputTriangles;
    mBooleanPreviewVolume = stats.volume;
    mBooleanPreviewMeshHash = stats.meshHash;
    mBooleanPreviewElapsedMs = stats.elapsedMs;
    rebuildAuthoredRenderGeometry();
    const double elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.boolean.previewed", baseId, "boolean preview generated", 0,
        nlohmann::json{{"map_id", mapId()}, {"operation", operation},
                       {"base_id", baseId}, {"operand_id", operandId},
                       {"result_triangles", stats.outputTriangles},
                       {"volume", stats.volume}, {"node_count", stats.nodeCount},
                       {"depth", stats.depth}, {"mesh_hash", stats.meshHash},
                       {"duration_ms", elapsed}, {"collision_changed", false},
                       {"revision", registry.revision()}, {"result", "previewed"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("preview " + operation + " " + baseId + " - " + operandId +
           " (" + std::to_string(stats.outputTriangles) + " tris)");
    return true;
}

bool MapEditor::booleanApply(std::string& appliedId, std::string& error)
{
    error.clear();
    appliedId.clear();
    if (!mBooleanPreviewValid)
    {
        error = "no_boolean_preview";
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const std::string operation = mBooleanPreviewOperation;
    const std::string baseId = mBooleanPreviewBaseId;
    const std::string operandId = mBooleanPreviewOperandId;
    const AuthoredBlock* base = registry.findBlock(baseId);
    const AuthoredBlock* operand = registry.findBlock(operandId);
    auto reject = [&](const std::string& reason) {
        error = reason;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.boolean.rejected", baseId, "boolean apply rejected", 0,
            nlohmann::json{{"map_id", mapId()}, {"operation", operation},
                           {"base_id", baseId}, {"operand_id", operandId},
                           {"stage", "apply"}, {"reason", reason},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    };
    if (!base || !operand) return reject("operand_missing");
    if (!base->enabled || !base->visible || !operand->enabled || !operand->visible)
        return reject("operand_disabled_or_hidden");
    for (const AuthoredConstraint& constraint : registry.constraints())
        if (constraint.from == baseId || constraint.to == baseId ||
            constraint.from == operandId || constraint.to == operandId)
            return reject("operand_referenced_by_constraint");
    for (const MapAttachment& attachment : registry.attachments())
        if (attachment.parentKind == "block" &&
            (attachment.parentId == baseId || attachment.parentId == operandId))
            return reject("operand_referenced_by_attachment");
    for (const MapObjectGroup& group : registry.objectGroups())
        for (const MapGroupMember& member : group.members)
            if (member.kind == "block" &&
                (member.id == baseId || member.id == operandId))
                return reject("operand_in_group");

    AuthoredBlock result;
    MapBooleanStats stats;
    if (!mapBooleanBuildPart(*base, *operand, operation, result, &stats, error))
        return reject(error.empty() ? "boolean_failed" : error);
    std::string newId = registry.uniqueId("boolean");
    while (registry.findBlock(newId) != nullptr)
        newId = registry.uniqueId("boolean");
    result.id = newId;
    result.name = result.name.empty() ? ("Boolean " + operation) : result.name;
    pushUndo("boolean " + operation + " " + baseId + " " + operandId);
    auto& blocks = registry.blocksMutable();
    blocks.erase(std::remove_if(blocks.begin(), blocks.end(),
        [&](const AuthoredBlock& block) {
            return block.id == baseId || block.id == operandId;
        }), blocks.end());
    blocks.push_back(result);
    registry.markChanged();
    mBooleanPreviewValid = false;
    mBooleanPreviewOperation.clear();
    mBooleanPreviewBaseId.clear();
    mBooleanPreviewOperandId.clear();
    mBooleanPreviewBlock = AuthoredBlock{};
    selectOnly({EditorObjectKind::Block, newId});
    rebuildGeometry();
    if (dirty()) autosave();
    appliedId = newId;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.boolean.applied", newId, "boolean custom part applied", 0,
        nlohmann::json{{"map_id", mapId()}, {"new_part_id", newId},
                       {"operation", operation}, {"base_id", baseId},
                       {"operand_id", operandId},
                       {"result_triangles", stats.outputTriangles},
                       {"volume", stats.volume}, {"node_count", stats.nodeCount},
                       {"depth", stats.depth}, {"mesh_hash", stats.meshHash},
                       {"duration_ms", stats.elapsedMs},
                       {"revision", registry.revision()}, {"result", "applied"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("applied Boolean -> " + newId);
    return true;
}

bool MapEditor::booleanCancel()
{
    if (!mBooleanPreviewValid)
        return false;
    const std::string baseId = mBooleanPreviewBaseId;
    const std::string operandId = mBooleanPreviewOperandId;
    const std::string operation = mBooleanPreviewOperation;
    mBooleanPreviewValid = false;
    mBooleanPreviewOperation.clear();
    mBooleanPreviewBaseId.clear();
    mBooleanPreviewOperandId.clear();
    mBooleanPreviewBlock = AuthoredBlock{};
    rebuildAuthoredRenderGeometry();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.boolean.cancelled", baseId, "boolean preview cancelled", 0,
        nlohmann::json{{"map_id", mapId()}, {"operation", operation},
                       {"base_id", baseId}, {"operand_id", operandId},
                       {"revision", MapConfigRegistry::instance().revision()},
                       {"result", "cancelled"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("boolean preview cancelled");
    return true;
}

bool MapEditor::setSelectedSurfaceColor(const glm::vec4& color)
{
    if (mSelection.empty()) return false;
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<std::string> applied;
    for (const EditorObjectRef& ref : mSelection) {
        if (AuthoredBlock* block = reg.findBlockMutable(ref.id);
            block && ref.kind == EditorObjectKind::Block) {
            if (block->color == color) continue;
            if (applied.empty()) pushUndo("apply selection color");
            block->color = color;
            applied.push_back(ref.id);
        } else if (ChunkPart* part = chunkPartFor(ref)) {
            if (part->color == color) continue;
            if (applied.empty()) pushUndo("apply selection color");
            part->color = color;
            applied.push_back(ref.id);
        }
    }
    if (applied.empty()) return false;
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.surface.applied", applied.front(),
        "surface color applied to compatible selection", 0,
        {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
         {"kind", kindName(mSelection.front().kind)},
         {"id", applied.front()}, {"applied_count", applied.size()},
         {"color_rgba", {color.r, color.g, color.b, color.a}},
         {"revision", reg.revision()}, {"result", "applied"}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool MapEditor::setSelectedOpacity(float opacity)
{
    if (mSelection.empty()) return false;
    opacity = std::clamp(opacity, 0.0f, 1.0f);
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<std::string> applied;
    for (const EditorObjectRef& ref : mSelection) {
        if (AuthoredBlock* block = reg.findBlockMutable(ref.id);
            block && ref.kind == EditorObjectKind::Block) {
            if (block->opacity == opacity) continue;
            if (applied.empty()) pushUndo("apply selection opacity");
            block->opacity = opacity;
            applied.push_back(ref.id);
        } else if (ChunkPart* part = chunkPartFor(ref)) {
            if (part->opacity == opacity) continue;
            if (applied.empty()) pushUndo("apply selection opacity");
            part->opacity = opacity;
            applied.push_back(ref.id);
        }
    }
    if (applied.empty()) return false;
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    if (dirty()) autosave();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.surface.applied", applied.front(),
        "surface opacity applied to compatible selection", 0,
        {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
         {"kind", kindName(mSelection.front().kind)},
         {"id", applied.front()}, {"applied_count", applied.size()},
         {"opacity", opacity},
         {"revision", reg.revision()}, {"result", "applied"}},
        __FILE__, __LINE__, __func__);
    return true;
}

// R-MAP-EDITOR-TEXTURE-01 / R-COLLECTION-SORT-01
static bool sMaterialPickerDescending = false;

void MapEditor::openMaterialPicker()
{
    namespace fs = std::filesystem;
    struct TextureEntry {
        std::string label;
        std::string path;
    };
    std::vector<TextureEntry> entries;
    auto addTexture = [&](const fs::path& path, const std::string& prefix) {
        std::string ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        if (ext != ".png" && ext != ".jpg" && ext != ".jpeg") return;
        entries.push_back({prefix + path.stem().string(), path.generic_string()});
    };
    std::error_code ec;
    for (const auto& dir : {"assets/textures", "assets/textureshq"}) {
        if (!fs::exists(dir, ec)) continue;
        const std::string prefix = std::string(dir) == "assets/textureshq" ? "[hq] " : "";
        for (fs::directory_iterator it(dir, ec), end; it != end && !ec; it.increment(ec))
            if (it->is_regular_file(ec)) addTexture(it->path(), prefix);
        ec.clear();
    }
    mimita::util::sortBy(entries.begin(), entries.end(),
        [](const TextureEntry& entry) { return entry.label; },
        sMaterialPickerDescending ? mimita::util::SortDirection::Descending
                                  : mimita::util::SortDirection::Ascending);
    mMaterialPickerLabels.clear();
    mMaterialPickerValues.clear();
    for (const auto& entry : entries) {
        mMaterialPickerLabels.push_back(entry.label);
        mMaterialPickerValues.push_back(entry.path);
    }
    mMaterialPickerPage = 0;
    mMaterialPickerOpen = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.texture-picker.sorted", "",
        "texture picker ordered by name", 0,
        {{"descending", sMaterialPickerDescending}, {"count", entries.size()}},
        __FILE__, __LINE__, __func__);
}

bool MapEditor::applyMaterialPicker(const std::string& value)
{
    mMaterialPickerOpen = false;
    return setSelectedChunkPartMaterial(value);
}

bool MapEditor::setSelectedChunkPartUvScale(float u, float v)
{
    if (!std::isfinite(u) || !std::isfinite(v)) return false;
    const glm::vec2 scale(std::max(0.001f, u), std::max(0.001f, v));
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    std::vector<EditorObjectRef> changed;
    std::vector<const AuthoredChunk*> changedChunks;
    for (const EditorObjectRef& ref : mSelection) {
        glm::vec2* uv = nullptr;
        glm::vec2* faces = nullptr;
        if (ref.kind == EditorObjectKind::Block) {
            if (AuthoredBlock* block = reg.findBlockMutable(ref.id)) {
                uv = &block->uvScale;
                faces = block->faceUvScale;
            }
        } else if (ref.kind == EditorObjectKind::ChunkPart && chunkFor(ref)) {
            if (ChunkPart* part = chunkPartFor(ref)) {
                uv = &part->uvScale;
                faces = part->faceUvScale;
            }
        }
        if (!uv) continue;
        bool hasOverrides = false;
        for (int face = 0; face < 6; ++face)
            hasOverrides |= faces[face].x > 0.0f || faces[face].y > 0.0f;
        if (uv->x == scale.x && uv->y == scale.y && !hasOverrides) continue;
        if (changed.empty()) pushUndo("apply selection UV scale");
        *uv = scale;
        for (int face = 0; face < 6; ++face) faces[face] = glm::vec2(0.0f);
        if (ref.kind == EditorObjectKind::ChunkPart) {
            const AuthoredChunk* chunk = chunkFor(ref);
            if (std::find(changedChunks.begin(), changedChunks.end(), chunk) == changedChunks.end())
                changedChunks.push_back(chunk);
        }
        changed.push_back(ref);
    }
    if (changed.empty()) return false;
    reg.markChanged();
    rebuildAuthoredRenderGeometry();
    for (const AuthoredChunk* chunk : changedChunks) {
        StreamedWorldLayer::instance().refreshChunk(*chunk, false);
        if (mChunkPreviewValid && chunk->id == mChunkPreviewChunkId)
            installChunkPreview();
    }
    for (const EditorObjectRef& ref : changed) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.surface.applied", ref.id,
            "selection UV scale applied", 0,
            {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
             {"id", ref.id}, {"kind", kindName(ref.kind)},
             {"u", scale.x}, {"v", scale.y}, {"revision", reg.revision()},
             {"result", "applied"}},
            __FILE__, __LINE__, __func__);
    }
    notify("uv scale applied to " + std::to_string(changed.size()) + " object(s)");
    return true;
}

bool MapEditor::setSelectedSize(const glm::vec3& size)
{
    if (mSelection.size() != 1 || !std::isfinite(size.x) ||
        !std::isfinite(size.y) || !std::isfinite(size.z) ||
        glm::any(glm::lessThanEqual(size, glm::vec3(0.01f)))) {
        notify("select one block or chunk part and use positive dimensions");
        return false;
    }
    const EditorObjectRef ref = mSelection.front();
    if (ChunkPart* part = chunkPartFor(ref)) {
        pushUndo("resize chunk part");
        part->size = size;
        MapConfigRegistry::instance().markChanged();
        refreshPreviewChunk();
    } else if (ref.kind == EditorObjectKind::Block) {
        AuthoredBlock* block = MapConfigRegistry::instance().findBlockMutable(ref.id);
        if (!block) return false;
        if (block->shape == "boolean") {
            notify("boolean part dimensions follow its source expression");
            return false;
        }
        pushUndo("resize block");
        block->size = size;
        MapConfigRegistry::instance().markChanged();
        rebuildGeometry();
    } else {
        notify("select a block or chunk part to resize");
        return false;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object-resized", ref.id, "editor dimensions changed", 0,
        {{"object", ref.id}, {"size", {size.x, size.y, size.z}}},
        __FILE__, __LINE__, __func__);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.entity.transform.applied", ref.id,
        "editor scale applied", 0,
        {{"kind", kindName(ref.kind)}, {"id", ref.id},
         {"field", "scale"}, {"after", {size.x, size.y, size.z}},
         {"source", "field"}},
        __FILE__, __LINE__, __func__);
    notify("resized " + ref.id);
    return true;
}

bool MapEditor::setSelectedRotation(const glm::vec3& rotation)
{
    if (mSelection.empty()) {
        notify("select an object first");
        return false;
    }
    if (!setObjectRotation(mSelection.front(), rotation)) {
        notify("rotation is not editable for this object");
        return false;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.entity.transform.applied", mSelection.front().id,
        "editor rotation applied", 0,
        {{"kind", kindName(mSelection.front().kind)},
         {"id", mSelection.front().id}, {"field", "rotation"},
         {"after", {rotation.x, rotation.y, rotation.z}},
         {"source", "field"}},
        __FILE__, __LINE__, __func__);
    notify("rotation applied");
    return true;
}

bool MapEditor::setSelectedScale(const glm::vec3& scale)
{
    if (mSelection.empty()) {
        notify("select an object first");
        return false;
    }
    if (!setObjectScale(mSelection.front(), scale)) {
        notify("scale is not editable for this object");
        return false;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.entity.transform.applied", mSelection.front().id,
        "editor scale applied", 0,
        {{"kind", kindName(mSelection.front().kind)},
         {"id", mSelection.front().id}, {"field", "scale"},
         {"after", {scale.x, scale.y, scale.z}}, {"source", "field"}},
        __FILE__, __LINE__, __func__);
    notify("scale applied");
    return true;
}

bool MapEditor::setObjectRotation(const EditorObjectRef& ref,
                                  const glm::vec3& rotation)
{
    if (!std::isfinite(rotation.x) || !std::isfinite(rotation.y) ||
        !std::isfinite(rotation.z))
        return false;
    auto& reg = MapConfigRegistry::instance();
    if (AuthoredBlock* block = reg.findBlockMutable(ref.id);
        block && ref.kind == EditorObjectKind::Block) {
        block->rotationEuler = rotation;
    } else if (ref.kind == EditorObjectKind::Attachment) {
        for (MapAttachment& attachment : reg.attachmentsMutable())
            if (attachment.id == ref.id) {
                attachment.localRotation = rotation;
                reg.markChanged();
                return true;
            }
        return false;
    } else if (ChunkPart* part = chunkPartFor(ref)) {
        part->rotationEuler = rotation;
        refreshPreviewChunk();
    } else if (ref.kind == EditorObjectKind::Chunk) {
        for (AuthoredChunk& chunk : reg.chunksMutable()) {
            if (chunk.id != ref.id) continue;
            chunk.yaw = rotation.z;
            break;
        }
    } else if (MapEntity* entity = reg.findEntityMutable(ref.id);
               entity && ref.kind == EditorObjectKind::Entity) {
        entity->yaw = rotation.z;
    } else if (MapVehicleSpawn* vehicle = reg.findVehicleMutable(ref.id);
               vehicle && ref.kind == EditorObjectKind::Vehicle) {
        vehicle->yaw = rotation.z;
    } else if (AuthoredActor* actor = reg.findAuthoredActorMutable(ref.id);
               actor && ref.kind == EditorObjectKind::AuthoredActor) {
        actor->yaw = rotation.z;
    } else if (ArenaGoalConfig* goal =
                   findArenaGoalMutable(reg.currentMutable(), ref.id);
               goal && ref.kind == EditorObjectKind::GoalVolume) {
        const float yaw = glm::radians(rotation.z);
        goal->facing = glm::vec3(std::cos(yaw), std::sin(yaw), 0.0f);
        reg.currentMutable().arena.present = true;
        reg.markChanged();
        return true;
    } else if (ref.kind == EditorObjectKind::PayloadCartOrigin) {
        reg.payloadMutable().cartYaw = rotation.z;
    } else {
        return false;
    }
    reg.markChanged();
    return true;
}

bool MapEditor::setObjectScale(const EditorObjectRef& ref,
                               const glm::vec3& scale)
{
    if (!std::isfinite(scale.x) || !std::isfinite(scale.y) ||
        !std::isfinite(scale.z) ||
        glm::any(glm::lessThanEqual(scale, glm::vec3(0.01f))))
        return false;
    auto& reg = MapConfigRegistry::instance();
    if (AuthoredBlock* block = reg.findBlockMutable(ref.id);
        block && ref.kind == EditorObjectKind::Block) {
        block->size = scale;
    } else if (ref.kind == EditorObjectKind::Attachment) {
        for (MapAttachment& attachment : reg.attachmentsMutable())
            if (attachment.id == ref.id) {
                attachment.localScale = scale;
                reg.markChanged();
                return true;
            }
        return false;
    } else if (ChunkPart* part = chunkPartFor(ref)) {
        part->size = scale;
        refreshPreviewChunk();
    } else if (MapEntity* entity = reg.findEntityMutable(ref.id);
               entity && ref.kind == EditorObjectKind::Entity) {
        entity->size = scale;
    } else if (AuthoredChunkConnector* connector = chunkConnectorFor(ref)) {
        connector->radius = std::max(0.01f, scale.x);
    } else if (ChunkSpawnPoint* spawn = chunkSpawnFor(ref)) {
        spawn->radius = std::max(0.01f, scale.x);
    } else if (ref.kind == EditorObjectKind::BombSite) {
        reg.setSiteRadius(ref.id, std::max(0.01f, scale.x));
        return true;
    } else if (ArenaGoalConfig* goal =
                   findArenaGoalMutable(reg.currentMutable(), ref.id);
               goal && ref.kind == EditorObjectKind::GoalVolume) {
        goal->halfExtents = glm::max(glm::vec3(0.05f), scale);
        reg.currentMutable().arena.present = true;
        reg.markChanged();
        return true;
    } else {
        return false;
    }
    reg.markChanged();
    return true;
}

bool MapEditor::setSelectedChunkConnectorField(const std::string& field,
                                               const std::string& value)
{
    if (mSelection.empty()) return false;
    AuthoredChunkConnector* connector = chunkConnectorFor(mSelection.front());
    if (!connector) {
        notify("select a chunk connector first");
        return false;
    }
    if (field == "side") connector->side = value;
    else if (field == "role") connector->role = value;
    else if (field == "orientation") connector->orientation = value;
    else if (field == "tag") {
        if (std::find(connector->tags.begin(), connector->tags.end(), value) ==
            connector->tags.end())
            connector->tags.push_back(value);
    } else {
        notify("connector field expects side, role, orientation, or tag");
        return false;
    }
    MapConfigRegistry::instance().markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.chunk-connector-edit", connector->id,
        "chunk connector edited in the map editor", 0,
        {{"connector", connector->id}, {"field", field}, {"value", value}},
        __FILE__, __LINE__, __func__);
    notify("connector " + field + " set");
    return true;
}

bool MapEditor::setGenerationZoneOrigin(const std::string& zoneId,
                                       const glm::vec3& origin)
{
    if (!std::isfinite(origin.x) || !std::isfinite(origin.y) ||
        !std::isfinite(origin.z)) {
        notify("generation origin must use finite meter values");
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    GenerationZone* zone = nullptr;
    for (GenerationZone& candidate : registry.generationZonesMutable())
        if (candidate.id == zoneId) { zone = &candidate; break; }
    if (!zone) return false;
    if (glm::length(zone->origin - origin) <= 0.0001f) return true;
    pushUndo("edit generation zone origin");
    zone->origin = origin;
    const bool profileSaved = saveGenerationZoneProfile(
        registry.current().mapId, &origin, nullptr, nullptr, nullptr);
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.generation-zone.origin.apply", zoneId,
        "generation zone origin updated in meters", 0,
        {{"zone", zoneId}, {"map", registry.current().mapId},
         {"origin_m", {origin.x, origin.y, origin.z}},
         {"profile_saved", profileSaved}},
        __FILE__, __LINE__, __func__);
    notify(profileSaved ? "generation origin saved" :
                          "origin changed; worldgen profile could not be saved");
    return true;
}

bool MapEditor::setGenerationZoneCellSize(const std::string& zoneId,
                                          const glm::vec3& cellSize)
{
    if (!std::isfinite(cellSize.x) || !std::isfinite(cellSize.y) ||
        !std::isfinite(cellSize.z) ||
        glm::any(glm::lessThanEqual(cellSize, glm::vec3(0.01f)))) {
        notify("cell dimensions must be greater than 0.01 m");
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    GenerationZone* zone = nullptr;
    for (GenerationZone& candidate : registry.generationZonesMutable())
        if (candidate.id == zoneId) { zone = &candidate; break; }
    if (!zone) return false;

    const glm::vec3 before = zone->cellSize;
    if (glm::length(before - cellSize) <= 0.0001f) return true;
    pushUndo("edit generation cell size");
    zone->cellSize = cellSize;
    const bool profileSaved = saveGenerationZoneProfile(
        registry.current().mapId, nullptr, &cellSize, nullptr, nullptr);
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.generation-zone.cell-size.apply", zoneId,
        "generation cell size updated in meters", 0,
        {{"zone", zoneId}, {"map", registry.current().mapId},
         {"before_m", {before.x, before.y, before.z}},
         {"after_m", {cellSize.x, cellSize.y, cellSize.z}},
         {"profile_saved", profileSaved}},
        __FILE__, __LINE__, __func__);
    notify(profileSaved ? "generation cell size saved" :
                          "cell size changed; worldgen profile could not be saved");
    return true;
}

bool MapEditor::setGenerationZoneStreamRadius(const std::string& zoneId,
                                              const glm::ivec3& radius)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    GenerationZone* zone = nullptr;
    for (GenerationZone& candidate : registry.generationZonesMutable())
        if (candidate.id == zoneId) { zone = &candidate; break; }
    if (!zone) return false;
    const int radiusLimit = zone->spacingMode == "connector" ? 10000 : 16;
    if (glm::any(glm::lessThan(radius, glm::ivec3(0))) ||
        glm::any(glm::greaterThan(radius, glm::ivec3(radiusLimit)))) {
        notify("generation radius is outside the supported 0.." +
               std::to_string(radiusLimit) + " range");
        return false;
    }
    if (zone->streamRadius == radius) return true;

    const glm::ivec3 before = zone->streamRadius;
    const char* radiusUnits = zone->spacingMode == "connector" ? "m" : "cells";
    pushUndo("edit generation radius");
    zone->streamRadius = radius;
    const bool profileSaved = saveGenerationZoneProfile(
        registry.current().mapId, nullptr, nullptr, &radius, nullptr);
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.generation-zone.radius.apply", zoneId,
        "generation stream radius updated", 0,
        {{"zone", zoneId}, {"map", registry.current().mapId},
         {"units", radiusUnits},
         {"before", {before.x, before.y, before.z}},
         {"after", {radius.x, radius.y, radius.z}},
         {"profile_saved", profileSaved}},
        __FILE__, __LINE__, __func__);
    notify(profileSaved ? "generation radius saved" :
                          "radius changed; worldgen profile could not be saved");
    return true;
}

bool MapEditor::setGenerationZoneRepeatAxes(const std::string& zoneId,
                                           const glm::ivec3& repeatAxes)
{
    for (int axis = 0; axis < 3; ++axis)
        if (repeatAxes[axis] != 0 && repeatAxes[axis] != 1) return false;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    GenerationZone* zone = nullptr;
    for (GenerationZone& candidate : registry.generationZonesMutable())
        if (candidate.id == zoneId) { zone = &candidate; break; }
    if (!zone) return false;
    if (zone->repeatAxes == repeatAxes) return true;

    const glm::ivec3 before = zone->repeatAxes;
    pushUndo("edit generation repeat axes");
    zone->repeatAxes = repeatAxes;
    const bool profileSaved = saveGenerationZoneProfile(
        registry.current().mapId, nullptr, nullptr, nullptr, &repeatAxes);
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.generation-zone.repeat-axes.apply", zoneId,
        "generation repeat axes updated", 0,
        {{"zone", zoneId}, {"map", registry.current().mapId},
         {"before", {before.x, before.y, before.z}},
         {"after", {repeatAxes.x, repeatAxes.y, repeatAxes.z}},
         {"profile_saved", profileSaved}},
        __FILE__, __LINE__, __func__);
    notify(profileSaved ? "generation axes saved" :
                          "axes changed; worldgen profile could not be saved");
    return true;
}

bool MapEditor::handleChar(unsigned int codepoint)
{
    if ((mActive || mPlaytest.valid) && LuauCodeEditor::isOpen())
        return LuauCodeEditor::handleChar(codepoint);
    if (!mActive) return false;
    if (mContextMenuOpen && mAddObjectMenuOpen && mAddObjectSearchFocused) {
        UITextInputOptions options;
        options.maxLength = 64;
        options.submitOnEnter = false;
        uiTextInputHandleChar(mAddObjectSearch, codepoint, options);
        return true;
    }
    if (mOutlinerSearchFocused) {
        UITextInputOptions options;
        options.maxLength = 80;
        options.placeholder = "search objects";
        options.submitOnEnter = false;
        if (!uiTextInputHandleChar(mOutlinerSearch, codepoint, options)) return true;
        mOutlinerFilter = mOutlinerSearch.value;
        mOutlinerScroll.scrollY = 0.0f;
        return true;
    }
    if (mPropertyName.focused) {
        UITextInputOptions options;
        options.maxLength = 64;
        options.submitOnEnter = false;
        uiTextInputHandleChar(mPropertyName, codepoint, options);
        return true;
    }
    for (UITextInputState& field : mPropertyPosition) {
        if (!field.focused) continue;
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleChar(field, codepoint, options);
        return true;
    }
    for (UITextInputState& field : mPropertySize) {
        if (!field.focused) continue;
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleChar(field, codepoint, options);
        return true;
    }
    for (UITextInputState& field : mPropertyRotation) {
        if (!field.focused) continue;
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleChar(field, codepoint, options);
        return true;
    }
    for (UITextInputState& field : mPropertyScale) {
        if (!field.focused) continue;
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleChar(field, codepoint, options);
        return true;
    }
    if (mPropertyMaterial.focused) {
        UITextInputOptions options;
        options.maxLength = 64;
        options.submitOnEnter = false;
        uiTextInputHandleChar(mPropertyMaterial, codepoint, options);
        return true;
    }
    for (UITextInputState& field : mPropertyUvScale) {
        if (!field.focused) continue;
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleChar(field, codepoint, options);
        return true;
    }
    for (auto& entry : gActorFieldInputs) {
        if (!entry.second.focused) continue;
        UITextInputOptions options;
        options.maxLength = 512;
        options.submitOnEnter = false;
        if (!uiTextInputHandleChar(entry.second, codepoint, options))
            return true;
        gActorFieldValues[entry.first] = entry.second.value;
        return true;
    }
    return false;
}

bool MapEditor::handleTextKey(int key, int mods, int action)
{
    if ((mActive || mPlaytest.valid) && LuauCodeEditor::isOpen())
        return LuauCodeEditor::handleKey(key, mods, action);
    if (!mActive) return false;
    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    const bool positionFocused = std::any_of(
        std::begin(mPropertyPosition), std::end(mPropertyPosition),
        [](const UITextInputState& field) { return field.focused; });
    const bool sizeFocused = std::any_of(
        std::begin(mPropertySize), std::end(mPropertySize),
        [](const UITextInputState& field) { return field.focused; });
    const bool rotationFocused = std::any_of(
        std::begin(mPropertyRotation), std::end(mPropertyRotation),
        [](const UITextInputState& field) { return field.focused; });
    const bool scaleFocused = std::any_of(
        std::begin(mPropertyScale), std::end(mPropertyScale),
        [](const UITextInputState& field) { return field.focused; });
    if (action == GLFW_PRESS && (mOutlinerSearchFocused || mPropertyName.focused ||
        positionFocused || sizeFocused || rotationFocused || scaleFocused)) {
        const char* keyText = glfwGetKeyName(key, glfwGetKeyScancode(key));
        const std::string keyName = keyText ? keyText : std::to_string(key);
        emitEditorInput("map-editor.input.key-press",
                        "map editor text-field key press received (typed text is not recorded)",
                        {{"key_name", keyName}, {"key_code", key}, {"mods", mods},
                         {"text_field_focused", true},
                         {"selection_count", mSelection.size()}});
        recordCrashBreadcrumb("map-editor-input", "text-field key=%s code=%d mods=%d",
                              keyName.c_str(), key, mods);
    }
    // Saving remains an editor command even when a properties/search field has focus.
    if (ctrl && key == GLFW_KEY_S) return false;
    if (mContextMenuOpen && mAddObjectMenuOpen && mAddObjectSearchFocused) {
        UITextInputOptions options;
        options.maxLength = 64;
        options.submitOnEnter = false;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
            mAddObjectMenuOpen = false;
            mContextMenuOpen = false;
            mAddObjectSearchFocused = false;
            mAddObjectSearch.focused = false;
            mAddObjectScroll.scrollY = 0.0f;
            return true;
        }
        uiTextInputHandleKey(nullptr, mAddObjectSearch, key, action, mods, options);
        return true;
    }
    if (mOutlinerSearchFocused) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            mOutlinerSearchFocused = false;
            mOutlinerSearch.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 80;
        options.placeholder = "search objects";
        uiTextInputHandleKey(nullptr, mOutlinerSearch, key, action, mods, options);
        mOutlinerFilter = mOutlinerSearch.value;
        mOutlinerScroll.scrollY = 0.0f;
        return true;
    }
    if (mPropertyName.focused) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            mPropertyName.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 64;
        options.submitOnEnter = false;
        uiTextInputHandleKey(nullptr, mPropertyName, key, action,
                             mods, options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            mPropertyName.focused = false;
            setSelectedName(mPropertyName.value);
        }
        return true;
    }
    for (UITextInputState& field : mPropertyPosition) {
        if (!field.focused) continue;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            field.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleKey(nullptr, field, key, action, mods, options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            for (UITextInputState& other : mPropertyPosition) other.focused = false;
            applyPropertyPosition();
        }
        return true;
    }
    for (UITextInputState& field : mPropertySize) {
        if (!field.focused) continue;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            field.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleKey(nullptr, field, key, action, mods, options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) && action == GLFW_PRESS) {
            for (UITextInputState& other : mPropertySize) other.focused = false;
            applyPropertySize();
        }
        return true;
    }
    for (UITextInputState& field : mPropertyRotation) {
        if (!field.focused) continue;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            field.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleKey(nullptr, field, key, action, mods,
                             options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            for (UITextInputState& other : mPropertyRotation) other.focused = false;
            applyPropertyRotation();
        }
        return true;
    }
    for (UITextInputState& field : mPropertyScale) {
        if (!field.focused) continue;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            field.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleKey(nullptr, field, key, action, mods,
                             options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            for (UITextInputState& other : mPropertyScale) other.focused = false;
            applyPropertyScale();
        }
        return true;
    }
    if (mPropertyMaterial.focused) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            mPropertyMaterial.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 64;
        options.submitOnEnter = false;
        uiTextInputHandleKey(nullptr, mPropertyMaterial, key,
                             action, mods, options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            mPropertyMaterial.focused = false;
            applyChunkMaterial();
        }
        return true;
    }
    for (UITextInputState& field : mPropertyUvScale) {
        if (!field.focused) continue;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            field.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 24;
        options.submitOnEnter = false;
        options.characterFilter = isNumberChar;
        uiTextInputHandleKey(nullptr, field, key, action, mods,
                             options);
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            for (UITextInputState& other : mPropertyUvScale) other.focused = false;
            applyChunkUvScale();
        }
        return true;
    }
    for (auto& entry : gActorFieldInputs) {
        UITextInputState& field = entry.second;
        if (!field.focused) continue;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ctrl) {
            field.focused = false;
            return true;
        }
        UITextInputOptions options;
        options.maxLength = 512;
        options.submitOnEnter = false;
        uiTextInputHandleKey(nullptr, field, key, action, mods, options);
        gActorFieldValues[entry.first] = field.value;
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) &&
            action == GLFW_PRESS) {
            field.focused = false;
            commitActorFieldInput(entry.first);
        }
        return true;
    }
    return false;
}

void MapEditor::commitActorFieldInput(const std::string& id)
{
    const std::string key = id.find("actorfield:") == 0
        ? id.substr(11) : id;
    auto valueOf = [&](const std::string& fieldId) {
        auto it = gActorFieldInputs.find("actorfield:" + fieldId);
        return it == gActorFieldInputs.end() ? std::string() : it->second.value;
    };
    if (key.rfind("root:", 0) == 0) {
        setSelectedAuthoredActorField(key.substr(5), valueOf(key));
    } else if (key.rfind("child:", 0) == 0) {
        setSelectedActorChildField(key.substr(6), valueOf(key));
    } else if (key.rfind("transform:", 0) == 0) {
        auto parseFloat = [](const std::string& text, float& out) {
            if (text.empty()) return false;
            char* end = nullptr;
            errno = 0;
            const float parsed = std::strtof(text.c_str(), &end);
            if (errno != 0 || !end || *end != '\0' || !std::isfinite(parsed))
                return false;
            out = parsed;
            return true;
        };
        glm::vec3 pos(0.0f), rot(0.0f), scale(1.0f);
        const bool ok = parseFloat(valueOf("transform:px"), pos.x) &&
            parseFloat(valueOf("transform:py"), pos.y) &&
            parseFloat(valueOf("transform:pz"), pos.z) &&
            parseFloat(valueOf("transform:rx"), rot.x) &&
            parseFloat(valueOf("transform:ry"), rot.y) &&
            parseFloat(valueOf("transform:rz"), rot.z) &&
            parseFloat(valueOf("transform:sx"), scale.x) &&
            parseFloat(valueOf("transform:sy"), scale.y) &&
            parseFloat(valueOf("transform:sz"), scale.z);
        if (!ok) {
            notify("invalid transform value");
            return;
        }
        if (mSelection.empty() ||
            mSelection.front().kind != EditorObjectKind::Attachment) return;
        std::string error;
        if (!setAuthoredChildTransform(mSelection.front().id, pos, rot, scale,
                                       error)) {
            notify("transform rejected: " + error);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map-editor.actor.field.rejected", mSelection.front().id,
                "actor child transform rejected without mutation", 0,
                {{"field", "transform"}, {"reason", error},
                 {"revision", MapConfigRegistry::instance().revision()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
}

void MapEditor::syncPropertyPositionFields()
{
    if (mSelection.empty()) {
        if (mPropertyOwnerValid) {
            mPropertyOwnerValid = false;
            mPropertyName.focused = false;
            uiTextInputResetHistory(mPropertyName);
            for (UITextInputState& field : mPropertyPosition) {
                field.focused = false;
                uiTextInputResetHistory(field);
            }
            for (UITextInputState& field : mPropertySize) {
                field.focused = false;
                uiTextInputResetHistory(field);
            }
            for (UITextInputState& field : mPropertyRotation) {
                field.focused = false;
                uiTextInputResetHistory(field);
            }
            for (UITextInputState& field : mPropertyScale) {
                field.focused = false;
                uiTextInputResetHistory(field);
            }
            mPropertyMaterial.focused = false;
            for (UITextInputState& field : mPropertyUvScale) field.focused = false;
        }
        return;
    }
    const EditorObjectRef& ref = mSelection.front();
    const bool ownerChanged = !mPropertyOwnerValid || !(mPropertyOwner == ref);
    if (ownerChanged) {
        mPropertyOwner = ref;
        mPropertyOwnerValid = true;
        mPropertyName.focused = false;
        uiTextInputResetHistory(mPropertyName);
        for (UITextInputState& field : mPropertyPosition) {
            field.focused = false;
            uiTextInputResetHistory(field);
        }
        for (UITextInputState& field : mPropertySize) {
            field.focused = false;
            uiTextInputResetHistory(field);
        }
        for (UITextInputState& field : mPropertyRotation) {
            field.focused = false;
            uiTextInputResetHistory(field);
        }
        for (UITextInputState& field : mPropertyScale) {
            field.focused = false;
            uiTextInputResetHistory(field);
        }
    }
    if (!ownerChanged) {
        bool anyFocused = false;
        for (const UITextInputState& field : mPropertyPosition)
            anyFocused = anyFocused || field.focused;
        if (anyFocused) return;
    }
    const glm::vec3 position = objectPosition(ref);
    for (int i = 0; i < 3; ++i) {
        UITextInputState& field = mPropertyPosition[i];
        if (field.focused) continue;
        char value[32];
        std::snprintf(value, sizeof(value), "%.3f", position[i]);
        if (field.value != value) {
            field.value = value;
            uiTextInputResetHistory(field);
            field.cursorPos = (int)field.value.size();
            field.selectionStart = -1;
        }
    }
    syncPropertyTransformFields();
}

void MapEditor::syncPropertyTransformFields()
{
    if (mSelection.empty()) return;
    const EditorObjectRef& ref = mSelection.front();
    glm::vec3 rotation(0.0f);
    glm::vec3 scale(1.0f);
    bool haveRotation = false;
    bool haveScale = false;
    if (const AuthoredBlock* block = blockFor(ref)) {
        rotation = block->rotationEuler;
        scale = block->size;
        haveRotation = true;
        haveScale = true;
    } else if (const ChunkPart* part = chunkPartFor(ref)) {
        rotation = part->rotationEuler;
        scale = part->size;
        haveRotation = true;
        haveScale = true;
    } else if (ref.kind == EditorObjectKind::Chunk) {
        for (const AuthoredChunk& chunk : MapConfigRegistry::instance().chunks()) {
            if (chunk.id != ref.id) continue;
            rotation.z = chunk.yaw;
            haveRotation = true;
            break;
        }
    } else if (const MapEntity* entity = entityFor(ref)) {
        rotation.z = entity->yaw;
        scale = entity->size;
        haveRotation = true;
        haveScale = true;
    } else if (const MapVehicleSpawn* vehicle = vehicleFor(ref)) {
        rotation.z = vehicle->yaw;
        haveRotation = true;
    } else if (const AuthoredActor* actor =
                   MapConfigRegistry::instance().findAuthoredActor(ref.id);
               actor && ref.kind == EditorObjectKind::AuthoredActor) {
        rotation.z = actor->yaw;
        haveRotation = true;
    } else if (const PayloadRoutePoint* route = routeFor(ref)) {
        scale = glm::vec3(std::max(0.01f, route->radius));
        haveScale = true;
    } else if (ref.kind == EditorObjectKind::BombSite) {
        if (const BombSite* site = MapConfigRegistry::instance().findSite(ref.id)) {
            scale = glm::vec3(std::max(0.01f, site->radius));
            haveScale = true;
        }
    } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
        scale = glm::max(glm::vec3(0.05f), goal->halfExtents);
        rotation.z = glm::degrees(std::atan2(goal->facing.y, goal->facing.x));
        haveScale = true;
        haveRotation = true;
    } else if (const AuthoredChunkConnector* connector = chunkConnectorFor(ref)) {
        scale = glm::vec3(std::max(0.01f, connector->radius));
        haveScale = true;
    } else if (const ChunkSpawnPoint* spawn = chunkSpawnFor(ref)) {
        scale = glm::vec3(std::max(0.01f, spawn->radius));
        haveScale = true;
    } else if (ref.kind == EditorObjectKind::PayloadCartOrigin) {
        rotation.z = MapConfigRegistry::instance().payload().cartYaw;
        haveRotation = true;
    } else if (const MapGLBObject* object = mapObjectFor(ref)) {
        const glm::mat3 basis(object->transform);
        scale = glm::vec3(glm::length(basis[0]), glm::length(basis[1]),
                          glm::length(basis[2]));
        glm::mat3 rotationBasis = basis;
        for (int i = 0; i < 3; ++i)
            if (scale[i] > 1e-5f) rotationBasis[i] /= scale[i];
        rotation = glm::degrees(glm::eulerAngles(glm::quat_cast(rotationBasis)));
        haveRotation = true;
        haveScale = true;
    } else if (ref.kind == EditorObjectKind::GenerationZone) {
        for (const GenerationZone& zone :
             MapConfigRegistry::instance().generationZones()) {
            if (zone.id != ref.id) continue;
            rotation = zone.cellSize;
            scale = glm::vec3(zone.streamRadius);
            haveRotation = true;
            haveScale = true;
            break;
        }
    }
    if (!mPropertyName.focused) {
        const std::string name = objectName(ref);
        if (mPropertyName.value != name) {
            mPropertyName.value = name;
            uiTextInputResetHistory(mPropertyName);
            mPropertyName.cursorPos = (int)name.size();
            mPropertyName.selectionStart = -1;
        }
    }
    for (int i = 0; i < 3; ++i) {
        char value[32];
        if (!mPropertyRotation[i].focused) {
            std::snprintf(value, sizeof(value), "%.2f", rotation[i]);
            if (haveRotation && mPropertyRotation[i].value != value) {
                mPropertyRotation[i].value = value;
                uiTextInputResetHistory(mPropertyRotation[i]);
                mPropertyRotation[i].cursorPos = (int)mPropertyRotation[i].value.size();
                mPropertyRotation[i].selectionStart = -1;
            }
        }
        if (!mPropertyScale[i].focused) {
            if (ref.kind == EditorObjectKind::GenerationZone)
                std::snprintf(value, sizeof(value), "%.0f", scale[i]);
            else
                std::snprintf(value, sizeof(value), "%.3f", scale[i]);
            if (haveScale && mPropertyScale[i].value != value) {
                mPropertyScale[i].value = value;
                uiTextInputResetHistory(mPropertyScale[i]);
                mPropertyScale[i].cursorPos = (int)mPropertyScale[i].value.size();
                mPropertyScale[i].selectionStart = -1;
            }
        }
    }
}

void MapEditor::applyPropertyRotation()
{
    if (mSelection.empty()) return;
    glm::vec3 rotation(0.0f);
    try {
        for (int i = 0; i < 3; ++i)
            if (!mPropertyRotation[i].value.empty())
                rotation[i] = std::stof(mPropertyRotation[i].value);
    } catch (const std::exception&) {
        notify("invalid rotation value");
        return;
    }
    if (mSelection.front().kind == EditorObjectKind::GenerationZone) {
        setGenerationZoneCellSize(mSelection.front().id, rotation);
        syncPropertyPositionFields();
        return;
    }
    if (setSelectedRotation(rotation))
        notify("rotation applied");
    else
        notify("rotation is not editable for this object");
    syncPropertyPositionFields();
}

void MapEditor::applyPropertyScale()
{
    if (mSelection.empty()) return;
    glm::vec3 scale(1.0f);
    try {
        for (int i = 0; i < 3; ++i)
            if (!mPropertyScale[i].value.empty())
                scale[i] = std::stof(mPropertyScale[i].value);
    } catch (const std::exception&) {
        notify("invalid scale value");
        return;
    }
    if (mSelection.front().kind == EditorObjectKind::GenerationZone) {
        glm::ivec3 radius;
        for (int i = 0; i < 3; ++i) {
            if (scale[i] < 0.0f || scale[i] > 10000.0f) {
                notify("generation radius must be 0..10000 m");
                return;
            }
            radius[i] = static_cast<int>(std::lround(scale[i]));
        }
        setGenerationZoneStreamRadius(mSelection.front().id, radius);
        syncPropertyPositionFields();
        return;
    }
    if (setSelectedScale(scale))
        notify("scale applied");
    else
        notify("scale is not editable for this object");
    syncPropertyPositionFields();
}

void MapEditor::applyPropertyPosition()
{
    if (mSelection.empty() || !mPropertyOwnerValid ||
        !(mPropertyOwner == mSelection.front())) {
        notify("position edit has no owner");
        return;
    }
    glm::vec3 position = objectPosition(mSelection.front());
    for (int i = 0; i < 3; ++i) {
        const std::string& text = mPropertyPosition[i].value;
        if (text.empty()) continue;
        try {
            position[i] = std::stof(text);
        } catch (const std::exception&) {
            notify("invalid position value");
            return;
        }
    }
    if (mSelection.front().kind == EditorObjectKind::GenerationZone) {
        setGenerationZoneOrigin(mSelection.front().id, position);
        syncPropertyPositionFields();
        return;
    }
    setSelectedPosition(position);
    syncPropertyPositionFields();
}

void MapEditor::applyPropertySize()
{
    if (mSelection.size() != 1 || !mPropertyOwnerValid ||
        !(mPropertyOwner == mSelection.front())) return;
    const EditorObjectRef& ref = mSelection.front();
    const AuthoredBlock* block = blockFor(ref);
    const ChunkPart* part = chunkPartFor(ref);
    if (!block && !part) return;
    glm::vec3 size = block ? block->size : part->size;
    try {
        for (int i = 0; i < 3; ++i)
            if (!mPropertySize[i].value.empty()) size[i] = std::stof(mPropertySize[i].value);
    } catch (const std::exception&) {
        notify("invalid size value");
        return;
    }
    setSelectedSize(size);
    syncPropertyPositionFields();
}

namespace {

bool splitPropertyChunkRef(const std::string& targetId, std::string& chunkId,
                           std::string& partId)
{
    const std::size_t slash = targetId.find('/');
    if (slash == std::string::npos || slash == 0 ||
        slash + 1 >= targetId.size())
        return false;
    chunkId = targetId.substr(0, slash);
    partId = targetId.substr(slash + 1);
    return true;
}

bool readAttachmentOpacityValue(const MapAttachment& attachment, float& out)
{
    out = 1.0f;
    if (attachment.value.empty() || attachment.value.front() != '{')
        return true;
    const nlohmann::json spec = nlohmann::json::parse(
        attachment.value, nullptr, false);
    if (spec.is_discarded() || !spec.is_object()) return false;
    if (spec.contains("opacity") && spec["opacity"].is_number())
        out = std::clamp(spec["opacity"].get<float>(), 0.0f, 1.0f);
    return true;
}

bool writeAttachmentOpacityValue(MapAttachment& attachment, float opacity)
{
    nlohmann::json spec = nlohmann::json::object();
    if (!attachment.value.empty() && attachment.value.front() == '{') {
        nlohmann::json parsed = nlohmann::json::parse(
            attachment.value, nullptr, false);
        if (!parsed.is_discarded() && parsed.is_object())
            spec = std::move(parsed);
        else
            spec["text"] = attachment.value;
    } else if (!attachment.value.empty()) {
        spec["text"] = attachment.value;
    }
    spec["opacity"] = std::clamp(opacity, 0.0f, 1.0f);
    attachment.value = spec.dump();
    return true;
}

bool applyPropertyValueToMapObject(MapConfigRegistry& registry,
                                   const std::string& targetId,
                                   const std::string& property,
                                   const nlohmann::json& value)
{
    const auto vec3 = [&](glm::vec3& out) -> bool {
        if (!value.is_array() || value.size() < 3) return false;
        if (!value[0].is_number() || !value[1].is_number() ||
            !value[2].is_number()) return false;
        out = glm::vec3(value[0].get<float>(), value[1].get<float>(),
                        value[2].get<float>());
        return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
    };
    const auto scalar = [&](float& out) -> bool {
        if (!value.is_number()) return false;
        out = value.get<float>();
        return std::isfinite(out);
    };
    if (AuthoredBlock* block = registry.findBlockMutable(targetId)) {
        if (property == "position") return vec3(block->position);
        if (property == "rotation") return vec3(block->rotationEuler);
        if (property == "scale") {
            glm::vec3 v(1.0f);
            if (!vec3(v)) return false;
            block->size = glm::max(glm::vec3(0.01f), v);
            return true;
        }
        if (property == "opacity") {
            float v = 1.0f;
            if (!scalar(v)) return false;
            block->opacity = std::clamp(v, 0.0f, 1.0f);
            return true;
        }
        return false;
    }
    if (MapEntity* entity = registry.findEntityMutable(targetId)) {
        if (property == "position") return vec3(entity->position);
        if (property == "rotation") {
            glm::vec3 v(0.0f);
            if (!vec3(v)) return false;
            entity->yaw = v.z;
            return true;
        }
        if (property == "scale") {
            glm::vec3 v(1.0f);
            if (!vec3(v)) return false;
            entity->size = glm::max(glm::vec3(0.01f), v);
            return true;
        }
        return false;
    }
    if (AuthoredActor* actor = registry.findAuthoredActorMutable(targetId)) {
        if (property == "position") return vec3(actor->position);
        if (property == "rotation") {
            glm::vec3 v(0.0f);
            if (!vec3(v)) return false;
            actor->yaw = v.z;
            return true;
        }
        return false;
    }
    std::string chunkId, partId;
    if (splitPropertyChunkRef(targetId, chunkId, partId)) {
        for (AuthoredChunk& chunk : registry.chunksMutable()) {
            if (chunk.id != chunkId) continue;
            for (ChunkPart& part : chunk.parts) {
                if (part.id != partId) continue;
                if (property == "position") return vec3(part.position);
                if (property == "rotation") return vec3(part.rotationEuler);
                if (property == "scale") {
                    glm::vec3 v(1.0f);
                    if (!vec3(v)) return false;
                    part.size = glm::max(glm::vec3(0.01f), v);
                    return true;
                }
                if (property == "opacity") {
                    float v = 1.0f;
                    if (!scalar(v)) return false;
                    part.opacity = std::clamp(v, 0.0f, 1.0f);
                    return true;
                }
                return false;
            }
        }
    }
    if (MapGLBObjectOverride* object =
            registry.findGLBObjectOverrideMutable(targetId)) {
        if (property == "position") return vec3(object->position);
        if (property == "rotation") return vec3(object->rotation);
        if (property == "scale") {
            glm::vec3 v(1.0f);
            if (!vec3(v)) return false;
            object->scale = glm::max(glm::vec3(0.01f), v);
            return true;
        }
        return false;
    }
    for (MapAttachment& attachment : registry.attachmentsMutable()) {
        if (attachment.id != targetId) continue;
        if (property == "position") return vec3(attachment.localPosition);
        if (property == "rotation") return vec3(attachment.localRotation);
        if (property == "scale") {
            glm::vec3 v(1.0f);
            if (!vec3(v)) return false;
            attachment.localScale = glm::max(glm::vec3(0.01f), v);
            return true;
        }
        if (property == "opacity") {
            float v = 1.0f;
            if (!scalar(v)) return false;
            return writeAttachmentOpacityValue(attachment, v);
        }
        return false;
    }
    if (MapVehicleSpawn* vehicle = registry.findVehicleMutable(targetId)) {
        if (property == "position") return vec3(vehicle->position);
        if (property == "rotation") {
            glm::vec3 v(0.0f);
            if (!vec3(v)) return false;
            vehicle->yaw = glm::radians(v.z);
            return true;
        }
        return false;
    }
    return false;
}

bool readPropertyValueFromMapObject(MapConfigRegistry& registry,
                                    const std::string& targetId,
                                    const std::string& property,
                                    nlohmann::json& out)
{
    const auto setVec3 = [&](const glm::vec3& v) {
        out = nlohmann::json::array({v.x, v.y, v.z});
        return true;
    };
    if (const AuthoredBlock* block = registry.findBlock(targetId)) {
        if (property == "position") return setVec3(block->position);
        if (property == "rotation") return setVec3(block->rotationEuler);
        if (property == "scale") return setVec3(block->size);
        if (property == "opacity") { out = block->opacity; return true; }
        return false;
    }
    if (const MapEntity* entity = registry.findEntity(targetId)) {
        if (property == "position") return setVec3(entity->position);
        if (property == "rotation") return setVec3({0.0f, 0.0f, entity->yaw});
        if (property == "scale") return setVec3(entity->size);
        return false;
    }
    if (const AuthoredActor* actor = registry.findAuthoredActor(targetId)) {
        if (property == "position") return setVec3(actor->position);
        if (property == "rotation")
            return setVec3({0.0f, 0.0f, actor->yaw});
        return false;
    }
    std::string chunkId, partId;
    if (splitPropertyChunkRef(targetId, chunkId, partId)) {
        for (const AuthoredChunk& chunk : registry.chunks()) {
            if (chunk.id != chunkId) continue;
            for (const ChunkPart& part : chunk.parts) {
                if (part.id != partId) continue;
                if (property == "position") return setVec3(part.position);
                if (property == "rotation") return setVec3(part.rotationEuler);
                if (property == "scale") return setVec3(part.size);
                if (property == "opacity") { out = part.opacity; return true; }
                return false;
            }
        }
    }
    if (const MapGLBObjectOverride* object =
            registry.findGLBObjectOverride(targetId)) {
        if (property == "position") return setVec3(object->position);
        if (property == "rotation") return setVec3(object->rotation);
        if (property == "scale") return setVec3(object->scale);
        return false;
    }
    for (const MapAttachment& attachment : registry.attachments()) {
        if (attachment.id != targetId) continue;
        if (property == "position") return setVec3(attachment.localPosition);
        if (property == "rotation") return setVec3(attachment.localRotation);
        if (property == "scale") return setVec3(attachment.localScale);
        if (property == "opacity") {
            float opacity = 1.0f;
            if (!readAttachmentOpacityValue(attachment, opacity)) return false;
            out = opacity;
            return true;
        }
        return false;
    }
    if (const MapVehicleSpawn* vehicle = registry.findVehicle(targetId)) {
        if (property == "position") return setVec3(vehicle->position);
        if (property == "rotation")
            return setVec3({0.0f, 0.0f, glm::degrees(vehicle->yaw)});
        return false;
    }
    return false;
}

struct AuthoredPropertyBaseEntry {
    std::string targetId;
    std::string property;
    nlohmann::json value;
};

std::unordered_map<std::string, AuthoredPropertyBaseEntry> gPropertyAuthoredBase;
std::unordered_map<std::string, nlohmann::json> gPropertyLastApplied;
bool gPropertySerializationSuspended = false;

std::string propertyBaseKey(const std::string& targetId,
                            const std::string& property)
{
    return targetId + "\x1f" + property;
}

bool applyPropertyAnimationTracks(bool captureAuthored, bool markDirty,
                                  bool forceApply = false)
{
    if (gPropertySerializationSuspended) return false;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    static std::string lastOverlayMapId;
    if (lastOverlayMapId != registry.mapId()) {
        gPropertyAuthoredBase.clear();
        gPropertyLastApplied.clear();
        lastOverlayMapId = registry.mapId();
    }
    const auto& attachments = registry.attachments();
    const long long tick = static_cast<long long>(
        PhysicalEntitySystem::instance().simulationTick());
    const std::int64_t timeUs = tick * 1000000LL / 60LL;
    static std::unordered_map<std::string, std::uint64_t> lastEmitMs;
    const std::uint64_t now = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    bool changed = false;
    bool geometryChanged = false;
    bool collisionChanged = false;
    std::string collisionTarget;
    std::string collisionProperty;
    nlohmann::json collisionValue = nullptr;
    std::unordered_set<std::string> activeKeys;
    for (const MapAttachment& attachment : attachments) {
        if (attachment.type != "PropertyTrack" || attachment.value.empty())
            continue;
        MimitaCreative::PropertyTrack track;
        std::string error;
        nlohmann::json parsed = nlohmann::json::parse(
            attachment.value, nullptr, false);
        if (parsed.is_discarded() ||
            !MimitaCreative::PropertyTrack::fromJson(parsed, track, &error)) {
            static std::string lastReject;
            if (lastReject != attachment.id) {
                lastReject = attachment.id;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Errors,
                    "map-editor.property.rejected", attachment.id,
                    "property track JSON rejected", 0,
                    nlohmann::json{{"attachment_id", attachment.id},
                                   {"error", error}});
            }
            continue;
        }
        nlohmann::json evaluated;
        if (!MimitaCreative::evaluatePropertyTrack(track, timeUs, evaluated,
                                                   nullptr, &error))
            continue;
        const std::string baseKey = propertyBaseKey(track.target_id,
                                                    track.property);
        activeKeys.insert(baseKey);
        if (captureAuthored && gPropertyAuthoredBase.find(baseKey) ==
                gPropertyAuthoredBase.end()) {
            nlohmann::json authored;
            if (readPropertyValueFromMapObject(registry, track.target_id,
                                               track.property, authored)) {
                gPropertyAuthoredBase[baseKey] = {
                    track.target_id, track.property, authored};
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.authored.captured", track.target_id,
                    "authored base value separated from animated preview", 0,
                    nlohmann::json{{"attachment_id", attachment.id},
                                   {"target_id", track.target_id},
                                   {"property", track.property},
                                   {"authored_value", authored}});
            }
        }
        auto last = gPropertyLastApplied.find(attachment.id);
        const bool sameAsLast = !forceApply && last != gPropertyLastApplied.end() &&
                                last->second == evaluated;
        if (sameAsLast) continue;
        if (!applyPropertyValueToMapObject(registry, track.target_id,
                                           track.property, evaluated))
            continue;
        gPropertyLastApplied[attachment.id] = evaluated;
        changed = true;
        geometryChanged = true;
        if (track.property == "position" || track.property == "rotation" ||
            track.property == "scale") {
            collisionChanged = true;
            collisionTarget = track.target_id;
            collisionProperty = track.property;
            collisionValue = evaluated;
        }
        if (captureAuthored && now - lastEmitMs[attachment.id] >= 250) {
            lastEmitMs[attachment.id] = now;
            const auto base = gPropertyAuthoredBase.find(baseKey);
            nlohmann::json authored = base != gPropertyAuthoredBase.end()
                ? base->second.value : nlohmann::json();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.property.applied", track.target_id,
                "general property track evaluated on runtime overlay", 0,
                nlohmann::json{{"attachment_id", attachment.id},
                               {"target_id", track.target_id},
                               {"property", track.property},
                               {"time_us", timeUs},
                               {"value", evaluated},
                               {"authored_value", authored},
                               {"overlay", true},
                               {"value_hash", track.canonicalHash()}});
        }
    }
    // Tracks removed while the editor was open release their authored values.
    for (auto it = gPropertyAuthoredBase.begin();
         it != gPropertyAuthoredBase.end();) {
        if (activeKeys.find(it->first) == activeKeys.end()) {
            applyPropertyValueToMapObject(registry, it->second.targetId,
                                          it->second.property, it->second.value);
            geometryChanged = true;
            if (it->second.property == "position" ||
                it->second.property == "rotation" ||
                it->second.property == "scale") {
                collisionChanged = true;
                collisionTarget = it->second.targetId;
                collisionProperty = it->second.property;
                collisionValue = it->second.value;
            }
            it = gPropertyAuthoredBase.erase(it);
        } else {
            ++it;
        }
    }
    if (geometryChanged) {
        if (collisionChanged) {
            // Live transform parity: property-driven geometry and collision are
            // rebuilt in the same fixed tick before later gameplay queries run.
            MapEditor::instance().rebuildGeometry();
            static std::uint64_t lastCollisionSyncEmitMs = 0;
            if (now - lastCollisionSyncEmitMs >= 200) {
                lastCollisionSyncEmitMs = now;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.property.collision.synced", collisionTarget,
                    "property track live geometry and collision rebuilt together",
                    static_cast<std::uint32_t>(tick),
                    nlohmann::json{
                        {"target_id", collisionTarget},
                        {"property", collisionProperty},
                        {"value", collisionValue},
                        {"tick", tick},
                        {"render_revision", mimita::game::worldPtr()
                            ? mimita::game::worldPtr()->render().renderRevision : 0},
                        {"collision_triangles", mimita::game::worldPtr()
                            ? mimita::game::worldPtr()->collision().collisionMesh.triangles.size() : 0},
                        {"synchronous", true}});
            }
        } else {
            MapEditor::instance().rebuildAuthoredRenderGeometry();
        }
    }
    if (changed && markDirty)
        registry.markChanged();
    return changed;
}

void applyPropertyAnimationTracks()
{
    applyPropertyAnimationTracks(true, true, false);
}

}  // namespace

namespace MapEditorPropertyOverlay {

void prepareSerialization()
{
    if (gPropertySerializationSuspended) return;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    int restored = 0;
    for (const auto& entry : gPropertyAuthoredBase) {
        if (applyPropertyValueToMapObject(registry, entry.second.targetId,
                                          entry.second.property,
                                          entry.second.value))
            ++restored;
    }
    gPropertySerializationSuspended = true;
    if (restored > 0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.property.serialized_authored",
            registry.mapId(),
            "map serialization restored authored property values instead of animated preview",
            0,
            nlohmann::json{{"restored_values", restored},
                           {"overlay_values", gPropertyAuthoredBase.size()},
                           {"serialization_suspended", true}});
    }
}

void finishSerialization()
{
    if (!gPropertySerializationSuspended) return;
    gPropertySerializationSuspended = false;
    gPropertyLastApplied.clear();
    applyPropertyAnimationTracks(false, false, true);
}

std::string serializeAuthoredMapJson(bool pretty)
{
    prepareSerialization();
    std::string json;
    try {
        json = MapConfigRegistry::instance().toJsonString(pretty);
    } catch (...) {
        finishSerialization();
        throw;
    }
    finishSerialization();
    return json;
}

void resetOverlay()
{
    gPropertyAuthoredBase.clear();
    gPropertyLastApplied.clear();
    gPropertySerializationSuspended = false;
}

}  // namespace MapEditorPropertyOverlay

void MapEditor::tick(float dt)
{
    // General property animation runs even during play so authored property
    // tracks drive the live scene; map editor authoring continues to share the
    // same map-config owner.
    applyPropertyAnimationTracks();
    if (!mActive) return;
    // Slice 9 animation transport clock: deterministic editor-owned tick
    // preview; gameplay authority stays untouched.
    if (mAnimationOpen && mAnimationPlaying && !mAnimationClip.empty() &&
        animationTargetPlayer() != nullptr) {
        if (!mAnimationEdit)
            mAnimationEdit = std::make_unique<AnimationEditState>();
        AnimationEditState& animState = *mAnimationEdit;
        const int duration = std::max(1, animationClipDurationTicks(mAnimationClip));
        if (!animState.transportPaused && std::fabs(animState.transportSpeed) >= 0.01f)
        {
            float next = mAnimationScrubTick + dt * 60.0f * animState.transportSpeed;
            if (mAnimationLoop) {
                next = std::fmod(next, static_cast<float>(duration));
                if (next < 0.0f) next += static_cast<float>(duration);
            } else {
                if (next >= static_cast<float>(duration - 1)) {
                    next = static_cast<float>(duration - 1);
                    mAnimationPlaying = false;
                } else if (next < 0.0f) {
                    next = 0.0f;
                    mAnimationPlaying = false;
                }
            }
            mAnimationScrubTick = next;
            const int tick = std::clamp(static_cast<int>(std::floor(next)), 0,
                                        std::max(0, duration - 1));
            animationTargetPlayer()->playOneShotAtTick(mAnimationClip, tick);
            static long long sLastTransportLogMs = 0;
            const long long nowMs = std::chrono::duration_cast<
                std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            if (nowMs - sLastTransportLogMs >= 250) {
                sLastTransportLogMs = nowMs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.editor.transport",
                    animationTargetPlayer()->username,
                    "animation editor transport advanced", 0,
                    nlohmann::json{{"actor", animationTargetPlayer()->username},
                                   {"clip", mAnimationClip},
                                   {"mode", "play"},
                                   {"tick", tick},
                                   {"duration_ticks", duration},
                                   {"speed", animState.transportSpeed},
                                   {"paused", false},
                                   {"loop", mAnimationLoop}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    mSelection.erase(std::remove_if(mSelection.begin(), mSelection.end(),
        [](const EditorObjectRef& ref) {
            return ref.kind == EditorObjectKind::Actor && !editorActorFor(ref.id).body;
        }), mSelection.end());
    const double now = glfwGetTime();
    if (mLastEditTime <= 0.0) mLastEditTime = now;
    const int delayMs = MapEditorConfig::instance().data().autosaveDelayMs;
    if (delayMs <= 0) return;
    if (mDrag.mode != DragMode::None || mOutlinerSearchFocused) return;
    if (!MapConfigRegistry::instance().dirty()) return;
    if (now - mLastEditTime < (double)delayMs / 1000.0) return;
    if (now - mLastAutosaveAttempt < (double)delayMs / 1000.0) return;
    autosave();
}

bool MapEditor::autosave()
{
    if (!MapConfigRegistry::instance().dirty()) return true;
    mLastAutosaveAttempt = glfwGetTime();
    const auto started = std::chrono::steady_clock::now();
    MapEditorPropertyOverlay::prepareSerialization();
    const bool ok = MapConfigRegistry::instance().save(false);
    MapEditorPropertyOverlay::finishSerialization();
    const double ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    if (ok) {
        mStatus = "autosaved " + MapConfigRegistry::instance().configPath();
        mLastMessageTime = glfwGetTime();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.autosaved", MapConfigRegistry::instance().mapId(),
            "debounced autosave wrote map JSON", 0,
            {{"map", MapConfigRegistry::instance().mapId()},
             {"path", MapConfigRegistry::instance().configPath()},
             {"duration_ms", ms},
             {"revision", MapConfigRegistry::instance().revision()},
             {"saved_revision", MapConfigRegistry::instance().savedRevision()},
             {"dirty_after_save", MapConfigRegistry::instance().dirty()},
             {"entity_count", MapConfigRegistry::instance().current().entities.size()},
             {"block_count", MapConfigRegistry::instance().current().blocks.size()},
             {"route_count", MapConfigRegistry::instance().current().payload.route.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    } else {
        notify("autosave failed: " + MapConfigRegistry::instance().configPath());
    }
    return ok;
}

void MapEditor::flushCollisionNow()
{
    if (!mCollisionDirty || !mimita::game::worldPtr()) return;
    rebuildGeometry();
    notify("collision rebuilt");
}

float MapEditor::cameraSpeedMultiplier() const
{
    return mCameraSpeedMultiplier > 0.0f
        ? mCameraSpeedMultiplier
        : MapEditorConfig::instance().data().cameraSpeedMultiplier;
}

void MapEditor::setCameraSpeedMultiplier(float multiplier)
{
    mCameraSpeedMultiplier = std::clamp(multiplier, 0.01f, 1000.0f);
}

bool MapEditor::setViewPreset(const std::string& preset)
{
    std::string lower;
    for (char c : preset)
        lower.push_back(static_cast<char>(std::tolower(
            static_cast<unsigned char>(c))));
    float yaw = THE_CAMERA.yaw;
    float pitch = THE_CAMERA.pitch;
    if (lower == "front") { yaw = -90.0f; pitch = 0.0f; }
    else if (lower == "back") { yaw = 90.0f; pitch = 0.0f; }
    else if (lower == "right") { yaw = 0.0f; pitch = 0.0f; }
    else if (lower == "left") { yaw = 180.0f; pitch = 0.0f; }
    else if (lower == "top") { yaw = -90.0f; pitch = -89.0f; }
    else if (lower == "bottom") { yaw = -90.0f; pitch = 89.0f; }
    else if (lower == "iso" || lower == "isometric") { yaw = -45.0f; pitch = 25.0f; }
    else return false;
    THE_CAMERA.yaw = yaw;
    THE_CAMERA.pitch = pitch;
    THE_CAMERA.firstMouse = true;
    THE_CAMERA.updateVectors();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.view.changed", mapId(),
        "editor camera aligned to view preset", 0,
        nlohmann::json{{"preset", lower}, {"yaw", THE_CAMERA.yaw},
                       {"pitch", THE_CAMERA.pitch},
                       {"front", {THE_CAMERA.front.x, THE_CAMERA.front.y,
                                  THE_CAMERA.front.z}},
                       {"projection", cameraOrthographicEnabled()
                                            ? "orthographic" : "perspective"},
                       {"orthographic", cameraOrthographicEnabled()},
                       {"ortho_half_height_m", cameraOrthographicHalfHeight()},
                       {"grid_visible", mGridVisible}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("view " + lower);
    return true;
}

void MapEditor::handleScroll(double yOffset)
{
    if (!mActive || yOffset == 0.0) return;
    if (wantsTextInput()) return;
    const bool rightDown = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (rightDown) {
        const float before = cameraSpeedMultiplier();
        const float factor = std::pow(1.15f, static_cast<float>(yOffset));
        setCameraSpeedMultiplier(before * factor);
        const float after = cameraSpeedMultiplier();
        notify("camera speed " + std::to_string(after).substr(0, 5));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.camera.speed", mapId(),
            "RMB + wheel adjusted editor camera movement speed", 0,
            nlohmann::json{{"wheel_delta", yOffset}, {"before", before},
                           {"after", after}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    glm::vec3 rayOrigin(0.0f), rayDir(0.0f);
    if (!rayFromCursor(rayOrigin, rayDir)) return;
    glm::vec3 pivot = selectionCenter();
    float pivotT = glm::dot(pivot - rayOrigin, rayDir);
    glm::vec3 hitPoint(0.0f), hitNormal(0.0f);
    if (rayEditorSurface(rayOrigin, rayDir, hitPoint, hitNormal)) {
        pivot = hitPoint;
    } else if (!mSelection.empty() && pivotT > 0.05f) {
        pivot = rayOrigin + rayDir * pivotT;
    } else {
        pivot = rayOrigin + rayDir * 10.0f;
    }
    const float factor = std::clamp(
        std::pow(0.85f, static_cast<float>(yOffset)), 0.1f, 10.0f);
    const glm::vec3 before = THE_CAMERA.pos;
    THE_CAMERA.pos = pivot + (THE_CAMERA.pos - pivot) * factor;
    THE_CAMERA.firstMouse = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.camera.zoom", mapId(),
        "wheel zoom moved editor camera toward cursor pivot", 0,
        nlohmann::json{{"wheel_delta", yOffset}, {"factor", factor},
                       {"pivot", {pivot.x, pivot.y, pivot.z}},
                       {"before", {before.x, before.y, before.z}},
                       {"after", {THE_CAMERA.pos.x, THE_CAMERA.pos.y,
                                  THE_CAMERA.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

void MapEditor::setMapTool(int mode)
{
    const int clamped = std::clamp(mode, 1, 4);
    const MapEditorTool next = static_cast<MapEditorTool>(clamped);
    if (mMapTool == next) return;
    // Switching modes never commits or cancels a gesture; it only changes the
    // handles shown for the next gesture.
    mMapTool = next;
    mHoverHandle = -1;
    mHoverHandleValid = false;
    mHoverAxis = -1;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.gizmo.tool", mapId(), "map editor active tool changed", 0,
        nlohmann::json{{"tool", mapToolName()}, {"key", clamped},
                       {"selection_count", mSelection.size()},
                       {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(std::string("tool ") + mapToolName());
}

const char* MapEditor::mapToolName() const
{
    switch (mMapTool) {
    case MapEditorTool::Move: return "move";
    case MapEditorTool::Scale: return "scale";
    case MapEditorTool::Rotate: return "rotate";
    default: return "select";
    }
}

std::string MapEditor::mapToolState() const
{
    const GizmoFrame frame = mapGizmoFrame();
    const float gizmoLength = mapGizmoLength(frame.pivot);
    nlohmann::json pivotScreen = nlohmann::json::array();
    float psx = 0.0f, psy = 0.0f;
    const bool hasPivotScreen =
        !mSelection.empty() &&
        DebugVis::projectToScreen(THE_CAMERA, frame.pivot, psx, psy);
    if (hasPivotScreen) pivotScreen = {psx, psy};
    nlohmann::json handles = nlohmann::json::array();
    nlohmann::json rings = nlohmann::json::object();
    if (!mSelection.empty()) {
        if (mMapTool == MapEditorTool::Move) {
            for (int axis = 0; axis < 3; ++axis) {
                float x = 0.0f, y = 0.0f;
                if (DebugVis::projectToScreenUnclamped(THE_CAMERA,
                        frame.pivot + frame.axes[axis] * gizmoLength, x, y))
                    handles.push_back({{"handle", axis}, {"x", x}, {"y", y}});
            }
        } else if (mMapTool == MapEditorTool::Scale) {
            for (int id = 0; id < 6; ++id) {
                const int axis = id % 3;
                const float sign = id < 3 ? 1.0f : -1.0f;
                float x = 0.0f, y = 0.0f;
                if (DebugVis::projectToScreenUnclamped(THE_CAMERA,
                        frame.pivot + frame.axes[axis] * (gizmoLength * sign), x, y))
                    handles.push_back({{"handle", id}, {"x", x}, {"y", y}});
            }
        } else if (mMapTool == MapEditorTool::Rotate) {
            for (int axis = 0; axis < 3; ++axis) {
                const glm::vec3 u = frame.axes[(axis + 1) % 3];
                const glm::vec3 v = frame.axes[(axis + 2) % 3];
                nlohmann::json pts = nlohmann::json::array();
                for (int step = 0; step < 8; ++step) {
                    const float a = (float)step / 8.0f * 6.28318530718f;
                    float x = 0.0f, y = 0.0f;
                    if (DebugVis::projectToScreenUnclamped(THE_CAMERA,
                            frame.pivot + (u * std::cos(a) + v * std::sin(a)) *
                                gizmoLength, x, y))
                        pts.push_back({{"step", step}, {"x", x}, {"y", y}});
                }
                rings[std::to_string(6 + axis)] = pts;
            }
        }
    }
    glm::vec3 selectedSize(0.0f), selectedRotation(0.0f);
    std::string selectedId;
    std::string selectedMaterial;
    if (!mSelection.empty()) {
        const EditorObjectRef& ref = mSelection.front();
        selectedId = ref.id;
        if (const AuthoredBlock* block = blockFor(ref)) {
            selectedSize = block->size; selectedRotation = block->rotationEuler;
            selectedMaterial = block->material;
        } else if (const ChunkPart* part = chunkPartFor(ref)) {
            selectedSize = part->size; selectedRotation = part->rotationEuler;
            selectedMaterial = part->material;
        } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
            selectedSize = goal->halfExtents;
        }
    }
    nlohmann::json state = {
        {"tool", mapToolName()}, {"key", static_cast<int>(mMapTool)},
        {"selection_count", mSelection.size()},
        {"selected_id", selectedId},
        {"selected_position", {frame.pivot.x, frame.pivot.y, frame.pivot.z}},
        {"selected_size", {selectedSize.x, selectedSize.y, selectedSize.z}},
        {"selected_rotation", {selectedRotation.x, selectedRotation.y,
                              selectedRotation.z}},
        {"selected_material", selectedMaterial},
        {"pivot", {frame.pivot.x, frame.pivot.y, frame.pivot.z}},
        {"pivot_screen", pivotScreen}, {"has_pivot_screen", hasPivotScreen},
        {"gizmo_length_m", gizmoLength}, {"handles", handles},
        {"ring_points", rings},
        {"local_axes", frame.local},
        {"grid_snap", mGridSnap}, {"grid_increment_m", mSnapGrid},
        {"surface_snap", mSurfaceSnap}, {"vertex_snap", mVertexSnap},
        {"scale_snap", mScaleSnap}, {"scale_increment_m", mScaleSnapGrid},
        {"angle_snap", mAngleSnap}, {"angle_increment_deg", mAngleSnapDegrees},
        {"grid_visible", mGridVisible},
        {"dragging", mDrag.mode != DragMode::None},
        {"hover_handle", mHoverHandleValid ? mHoverHandle : -1},
        {"preview_updates", mDrag.previewUpdates},
        {"undo_depth", mUndo.size()}, {"redo_depth", mRedo.size()},
        {"revision", MapConfigRegistry::instance().revision()},
        {"vertex_target_valid", mVertexTargetValid},
        {"vertex_target", {mVertexTarget.x, mVertexTarget.y, mVertexTarget.z}},
        {"cursor", mCursorStateName()},
        {"ui_owner", mLastUiOwner}
    };
    return state.dump();
}

void MapEditor::setSurfaceSnapEnabled(bool enabled)
{
    mSurfaceSnap = enabled;
    notify(std::string("surface snap ") + (enabled ? "on" : "off"));
}

void MapEditor::setVertexSnapEnabled(bool enabled)
{
    mVertexSnap = enabled;
    if (!enabled) { mVertexTargetValid = false; mHasSourceVertex = false; }
    notify(std::string("vertex snap ") + (enabled ? "on" : "off"));
}

void MapEditor::setScaleSnapEnabled(bool enabled)
{
    mScaleSnap = enabled;
    notify(std::string("scale snap ") + (enabled ? "on" : "off"));
}

void MapEditor::setAngleSnapEnabled(bool enabled)
{
    mAngleSnap = enabled;
    notify(std::string("angle snap ") + (enabled ? "on" : "off"));
}

void MapEditor::setScaleSnapIncrement(float meters)
{
    mScaleSnapGrid = std::clamp(meters, 0.01f, 100.0f);
    notify("scale snap increment=" + std::to_string(mScaleSnapGrid) + "m");
}

void MapEditor::setAngleSnapDegrees(float degrees)
{
    mAngleSnapDegrees = std::clamp(degrees, 1.0f, 90.0f);
    notify("angle snap increment=" + std::to_string(mAngleSnapDegrees) + "deg");
}

void MapEditor::setSnapEnabled(bool enabled)
{
    mGridSnap = enabled;
    const double increment = std::round((double)mSnapGrid * 1000.0) / 1000.0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.snap.applied", mapId(), "editor snap state applied", 0,
        {{"enabled", enabled}, {"increment_m", increment},
         {"grid_visible", mGridVisible}, {"source", "panel"},
         {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(std::string("snap ") + (enabled ? "on" : "off") +
           " increment=" + std::to_string(mSnapGrid) + "m");
}

void MapEditor::setSnapIncrement(float meters)
{
    mSnapGrid = std::clamp(meters, 0.001f, 100.0f);
    const double increment = std::round((double)mSnapGrid * 1000.0) / 1000.0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.snap.applied", mapId(), "editor snap increment applied", 0,
        {{"enabled", mGridSnap}, {"increment_m", increment},
         {"grid_visible", mGridVisible}, {"source", "panel"},
         {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("snap increment=" + std::to_string(mSnapGrid) + "m");
}

void MapEditor::setGridVisible(bool visible)
{
    mGridVisible = visible;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.grid.applied", mapId(), "editor world grid visibility applied", 0,
        {{"enabled", visible},
         {"spacing_m", std::round((double)mSnapGrid * 1000.0) / 1000.0},
         {"extent_m", MapEditorConfig::instance().data().gridExtentM},
         {"major_every", MapEditorConfig::instance().data().gridMajorEvery},
         {"render_revision", mimita::game::worldPtr()
             ? mimita::game::worldPtr()->render().renderRevision : 0},
         {"result", "applied"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(std::string("grid ") + (visible ? "on" : "off"));
}

bool MapEditor::setMapMode(const std::string& mode)
{
    if (mode != "static" && mode != "procedural" && mode != "mixed") {
        notify("mode expects static, procedural, or mixed");
        return false;
    }
    MapConfigRegistry& reg = MapConfigRegistry::instance();
    MapObjectiveConfig& config = reg.currentMutable();
    config.worldMode = mode;
    config.generateWholeWorld = mode != "static";
    if (mode != "static" && config.generationZones.empty()) {
        GenerationZone zone;
        zone.id = "generated_world";
        zone.name = "Generated World";
        zone.modeId = "connected_world";
        zone.seed = 20261119;
        zone.boundsMin = glm::vec3(-5000.0f, -5000.0f, -2.0f);
        zone.boundsMax = glm::vec3(5000.0f, 5000.0f, 8.0f);
        zone.cellSize = glm::vec3(10.0f);
        zone.chunkSizeVec = glm::vec3(10.0f, 10.0f, 8.0f);
        zone.streamRadius = glm::ivec3(60, 60, 0);
        zone.repeatAxes = glm::ivec3(1, 1, 0);
        zone.spacingMode = "center";
        zone.enabled = true;
        config.generationZones.push_back(std::move(zone));
    }
    reg.markChanged();
    rebuildGeometry();
    if (dirty()) autosave();
    logEditorScene(currentWorldProjectId(), mapId(), "mode");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.project.mode.applied", mapId(),
        "map world mode applied", 0,
        {{"project_id", currentWorldProjectId()}, {"map_id", mapId()},
         {"mode", mode}, {"generate_whole_world", config.generateWholeWorld},
         {"zone_count", config.generationZones.size()},
         {"revision", reg.revision()}, {"result", "applied"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("world mode=" + mode);
    return true;
}

std::string MapEditor::mapMode() const
{
    const std::string& mode = MapConfigRegistry::instance().current().worldMode;
    if (mode == "static" || mode == "procedural" || mode == "mixed")
        return mode;
    return MapConfigRegistry::instance().current().generateWholeWorld
        ? "procedural" : "static";
}

Player* MapEditor::animationTargetPlayer() const
{
    if (mAnimationTargetPreview) {
        Player* preview = avatarEditorPreviewPlayer();
        if (!sRigPicker.targetActor.empty()) {
            const AuthoredActor* actor = MapConfigRegistry::instance()
                .findAuthoredActor(sRigPicker.targetActor);
            return actor && preview && preview->modelLoaded &&
                preview->avatarName() == placedRigAvatar(*actor)
                ? preview : nullptr;
        }
        if (preview) return preview;
        return nullptr;
    }
    return mimita::game::playerPtr();
}

bool MapEditor::setAnimationTargetPreview(bool preview)
{
    std::string actorId;
    if (preview && mSelection.size() == 1 &&
        mSelection.front().kind == EditorObjectKind::AuthoredActor)
        actorId = mSelection.front().id;
    if (mAnimationTargetPreview == preview && sRigPicker.targetActor == actorId)
        return true;
    if (mAnimationOpen && animationTargetPlayer())
        stopAnimationClip();
    mAnimationTargetPreview = preview;
    sRigPicker.targetActor = actorId;
    sRigPicker.targetReady = false;
    if (mAnimationOpen)
        refreshAnimationDraft();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.target", preview ? "avatar_preview" : "local_player",
        "animation editor target selected", 0,
        {{"target", preview ? "avatar_preview" : "local_player"}});
    notify(preview ? "anim target: avatar preview" : "anim target: local player");
    return true;
}

bool MapEditor::setAnimationOpen(bool open)
{
    const bool hasPlayer = animationTargetPlayer() != nullptr;
    if (open && !hasPlayer && sRigPicker.targetActor.empty()) {
        notify("animation editor needs a player or placed rig");
        return false;
    }
    if (mAnimationOpen == open)
        return true;

    mAnimationOpen = open;
    if (open) {
        mAnimationScroll.scrollY = 0.0f;
        if (mAnimationClip.empty()) {
            const std::vector<std::string> ids = animationClipIds();
            if (!ids.empty()) mAnimationClip = ids.front();
        }
        refreshAnimationDraft();
    } else {
        stopAnimationClip();
        sRigPicker.targetReady = false;
        AnimationOverrideRegistry::instance().setPreview(nullptr);
        AnimationProceduralConfig::instance().setPreview(nullptr);
        if (mAnimationEdit) {
            mAnimationEdit->loaded = false;
            mAnimationEdit->procLoaded = false;
        }
    }

    const std::string actor = hasPlayer ? animationTargetPlayer()->username : std::string();
    const std::string avatar = hasPlayer ? animationTargetPlayer()->avatarName() : std::string();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        open ? "anim.editor.opened" : "anim.editor.closed", actor,
        open ? "animation editor opened" : "animation editor closed", 0,
        {{"open", open}, {"actor", actor}, {"avatar", avatar},
         {"clip", mAnimationClip},
         {"target", mAnimationTargetPreview ? "avatar_preview" : "local_player"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(open ? "animation editor open" : "animation editor closed");
    return true;
}

bool MapEditor::setEnvironmentOpen(bool open)
{
    if (mEnvironmentOpen == open)
        return true;
    if (open && mAnimationOpen)
        setAnimationOpen(false);
    mEnvironmentOpen = open;
    if (open) {
        mEnvironmentScroll.scrollY = 0.0f;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        open ? "env.editor.opened" : "env.editor.closed", mapId(),
        open ? "map environment panel opened" : "map environment panel closed",
        0,
        {{"map", mapId()},
         {"authored", MapConfigRegistry::instance().environment().present},
         {"remote_snapshot", MapConfigRegistry::instance().remoteSnapshot()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(open ? "environment panel open" : "environment panel closed");
    return true;
}

namespace {

// The edit event is emitted after the caller has written the new value, so its
// fields are the post-change state rather than the state before the mutation.
std::string sPendingEnvironmentEventField;
double sLastEnvironmentEventTime = 0.0;

void flushEnvironmentEditEvent()
{
    if (sPendingEnvironmentEventField.empty()) return;
    const double now = glfwGetTime();
    if (now - sLastEnvironmentEventTime < 0.35) return;
    sLastEnvironmentEventTime = now;
    const MapEnvironmentConfig& env = MapConfigRegistry::instance().environment();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "env.edit.applied", MapEditor::instance().mapId(),
        "map editor changed an authored environment field", 0,
        nlohmann::json{{"map", MapEditor::instance().mapId()},
                       {"project_id", currentWorldProjectId()},
                       {"field", sPendingEnvironmentEventField},
                       {"revision", MapConfigRegistry::instance().revision()},
                       {"environment_hash", mapEnvironmentHash(env)},
                       {"skybox_enabled", env.skyboxEnabled},
                       {"skybox_folder", env.skyboxFolder},
                       {"fog_enabled", env.fogEnabled},
                       {"fog_color", {env.fogColor.r, env.fogColor.g,
                                      env.fogColor.b}},
                       {"fog_start_m", env.fogStartM},
                       {"fog_end_m", env.fogEndM},
                       {"fog_density", env.fogDensity},
                       {"fog_density_mode", env.fogDensityMode},
                       {"rain_enabled", env.rainEnabled},
                       {"ambient_color", {env.ambientColor.r, env.ambientColor.g,
                                          env.ambientColor.b}},
                       {"ambient_intensity", env.ambientIntensity},
                       {"daynight_enabled", env.dayNightEnabled},
                       {"start_hour", env.startHour},
                       {"cycle_seconds", env.cycleSeconds},
                       {"day_intensity", env.dayIntensity},
                       {"night_intensity", env.nightIntensity}},
        __FILE__, __LINE__, __FUNCTION__);
    sPendingEnvironmentEventField.clear();
}

} // namespace

void MapEditor::beginEnvironmentEdit(const std::string& field)
{
    const double now = glfwGetTime();
    // Coalesce a slider drag into one undo entry and one journal sample.
    if (mLastEnvironmentField != field || now - mLastEnvironmentUndoTime > 0.75) {
        pushUndo("environment " + field);
        mLastEnvironmentUndoTime = now;
        mLastEnvironmentField = field;
    }
    MapEnvironmentConfig& env = MapConfigRegistry::instance().environmentMutable();
    env.present = true;
    mLastEditTime = now;
    MapConfigRegistry::instance().markChanged();
    sPendingEnvironmentEventField = field;
}


namespace {

bool parseEnvironmentBool(const std::string& value, bool& out)
{
    std::string v = value;
    std::transform(v.begin(), v.end(), v.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    if (v == "1" || v == "true" || v == "on" || v == "yes") { out = true; return true; }
    if (v == "0" || v == "false" || v == "off" || v == "no") { out = false; return true; }
    return false;
}

bool parseEnvironmentFloat(const std::string& value, float& out)
{
    try {
        std::size_t used = 0;
        const float parsed = std::stof(value, &used);
        if (used != value.size() || !std::isfinite(parsed)) return false;
        out = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

bool MapEditor::environmentSetField(const std::string& field,
                                    const std::vector<std::string>& values,
                                    std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    if (registry.remoteSnapshot()) {
        error = "environment is server-authoritative; local edit rejected";
        return false;
    }
    static const char* kKnownFields[] = {
        "skybox_enabled", "skybox_folder", "fog_enabled", "fog_color",
        "skybox_rotation_speed", "skybox_rainbow_speed",
        "skybox_scale_x", "skybox_scale_y", "skybox_offset_x", "skybox_offset_y",
        "rain_intensity", "rain_speed", "rain_wind_x", "rain_wind_y", "rain_streak_length",
        "fog_start", "fog_end", "fog_density", "fog_density_mode",
        "rain_enabled", "ambient_color", "ambient_intensity",
        "daynight_enabled", "start_hour", "cycle_seconds", "day_intensity",
        "night_intensity"};
    if (std::find(std::begin(kKnownFields), std::end(kKnownFields), field) ==
        std::end(kKnownFields)) {
        error = "unknown environment field: " + field;
        return false;
    }
    MapEnvironmentConfig& env = registry.environmentMutable();
    const bool needsThree = field == "fog_color" || field == "ambient_color";
    if (values.empty() || (needsThree && values.size() < 3)) {
        error = "missing value for " + field;
        return false;
    }
    bool b = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (field == "skybox_enabled" || field == "fog_enabled" ||
        field == "rain_enabled" || field == "daynight_enabled" ||
        field == "fog_density_mode") {
        if (!parseEnvironmentBool(values[0], b)) {
            error = "expected on/off for " + field;
            return false;
        }
        beginEnvironmentEdit(field);
        if (field == "skybox_enabled") env.skyboxEnabled = b;
        else if (field == "fog_enabled") env.fogEnabled = b;
        else if (field == "rain_enabled") env.rainEnabled = b;
        else if (field == "daynight_enabled") env.dayNightEnabled = b;
        else env.fogDensityMode = b;
    } else if (field == "skybox_folder") {
        beginEnvironmentEdit(field);
        env.skyboxFolder = values[0];
    } else if (needsThree) {
        if (!parseEnvironmentFloat(values[0], x) ||
            !parseEnvironmentFloat(values[1], y) ||
            !parseEnvironmentFloat(values[2], z)) {
            error = "expected three numbers for " + field;
            return false;
        }
        beginEnvironmentEdit(field);
        if (field == "fog_color") env.fogColor = glm::vec3(x, y, z);
        else env.ambientColor = glm::vec3(x, y, z);
    } else {
        if (!parseEnvironmentFloat(values[0], x)) {
            error = "expected a number for " + field;
            return false;
        }
        beginEnvironmentEdit(field);
        if (field == "fog_start") env.fogStartM = x;
        else if (field == "skybox_rotation_speed") env.skyboxRotationSpeed = x;
        else if (field == "skybox_rainbow_speed") env.skyboxRainbowSpeed = x;
        else if (field == "skybox_scale_x") env.skyboxScaleX = x;
        else if (field == "skybox_scale_y") env.skyboxScaleY = x;
        else if (field == "skybox_offset_x") env.skyboxOffsetX = x;
        else if (field == "skybox_offset_y") env.skyboxOffsetY = x;
        else if (field == "rain_intensity") env.rainIntensity = x;
        else if (field == "rain_speed") env.rainSpeed = x;
        else if (field == "rain_wind_x") env.rainWindX = x;
        else if (field == "rain_wind_y") env.rainWindY = x;
        else if (field == "rain_streak_length") env.rainStreakLength = x;
        else if (field == "fog_end") env.fogEndM = x;
        else if (field == "fog_density") env.fogDensity = x;
        else if (field == "ambient_intensity") env.ambientIntensity = x;
        else if (field == "start_hour") env.startHour = x;
        else if (field == "cycle_seconds") env.cycleSeconds = x;
        else if (field == "day_intensity") env.dayIntensity = x;
        else if (field == "night_intensity") env.nightIntensity = x;
        else {
            error = "unknown environment field: " + field;
            return false;
        }
    }
    clampMapEnvironment(env);
    flushEnvironmentEditEvent();
    notify("environment " + field + " updated");
    return true;
}

bool MapEditor::environmentReset(std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    if (registry.remoteSnapshot()) {
        error = "environment is server-authoritative; local reset rejected";
        return false;
    }
    pushUndo("environment reset");
    registry.environmentMutable() = MapEnvironmentConfig{};
    mLastEditTime = glfwGetTime();
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "env.edit.applied", mapId(),
        "map editor reset the authored environment to shipped defaults", 0,
        nlohmann::json{{"map", mapId()},
                       {"project_id", currentWorldProjectId()},
                       {"field", "reset"},
                       {"revision", registry.revision()},
                       {"authored", false}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("environment reset to defaults");
    return true;
}

void MapEditor::renderEnvironmentPanel(GLFWwindow* window, const UIRect& screenRect)
{
    const UIRect rect = GuiCoordinateSystem::instance().screenToDesign(screenRect);
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    MapEnvironmentConfig& env = registry.environmentMutable();
    const bool readOnly = registry.remoteSnapshot();

    const float contentH = 1280.0f;
    const glm::vec4 panel{0.03f, 0.05f, 0.08f, 0.94f};
    const glm::vec4 text{0.92f, 0.95f, 1.0f, 1.0f};
    const glm::vec4 dim{0.62f, 0.70f, 0.82f, 1.0f};
    const glm::vec4 accent{0.18f, 0.38f, 0.55f, 0.95f};
    const glm::vec4 active{0.22f, 0.52f, 0.34f, 0.95f};
    const glm::vec4 warn{0.85f, 0.55f, 0.20f, 1.0f};
    const glm::vec4 outline{0.30f, 0.62f, 0.82f, 0.75f};

    uiDrawRect(screenRect, panel, "map-editor-environment-panel");
    uiDrawRectOutline(screenRect, outline, "map-editor-environment-panel-outline");
    flushEnvironmentEditEvent();
    uiBeginScrollArea(window, rect, contentH, mEnvironmentScroll);

    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    auto envText = [&](const char* text, float x, float y, float scale,
                       glm::vec4 color, float shear = 0.0f) {
        uiDrawText(text, cs.designToScreenX(x), cs.designToScreenY(y),
                   scale, color, shear);
    };
    const float x = rect.x + 12.0f;
    const float w = rect.w - 34.0f;
    float y = rect.y + 10.0f;
    char line[512];

    std::snprintf(line, sizeof(line), "ENVIRONMENT  %s  [%s]",
                  mapId().c_str(), env.present ? "authored" : "shipped default");
    envText(line, x, y, 0.32f, text);
    y += 24.0f;
    if (readOnly) {
        envText("read-only: server owns this session's environment",
                   x, y, 0.23f, warn);
        y += 22.0f;
    } else {
        envText("edits preview live and save with the map/project",
                   x, y, 0.22f, dim);
        y += 22.0f;
    }

    auto section = [&](const char* name) {
        envText(name, x, y, 0.26f, text);
        y += 22.0f;
    };
    auto boolRow = [&](const char* label, const char* field, bool& value) {
        bool v = value;
        if (uiCheckbox(window, label, {x, y, 52.0f, 26.0f}, &v) &&
            !readOnly) {
            beginEnvironmentEdit(field);
            value = v;
        }
        y += 32.0f;
    };
    auto floatRow = [&](const char* label, const char* field, float& value,
                        float lo, float hi, float step) {
        std::snprintf(line, sizeof(line), "%s: %.3f", label, value);
        envText(line, x, y + 4.0f, 0.21f, dim);
        char minusId[96], plusId[96];
        std::snprintf(minusId, sizeof(minusId), "map-editor-env-%s-minus", field);
        std::snprintf(plusId, sizeof(plusId), "map-editor-env-%s-plus", field);
        if (uiButton(window, "-", {x + w - 70.0f, y, 30.0f, 24.0f}, accent,
                     minusId, nullptr, nullptr, nullptr, nullptr, 0.22f).clicked &&
            !readOnly) {
            beginEnvironmentEdit(field);
            value = std::max(lo, value - step);
            clampMapEnvironment(env);
            flushEnvironmentEditEvent();
        }
        if (uiButton(window, "+", {x + w - 36.0f, y, 30.0f, 24.0f}, accent,
                     plusId, nullptr, nullptr, nullptr, nullptr, 0.22f).clicked &&
            !readOnly) {
            beginEnvironmentEdit(field);
            value = std::min(hi, value + step);
            clampMapEnvironment(env);
            flushEnvironmentEditEvent();
        }
        y += 30.0f;
    };
    auto colorRow = [&](const char* label, const char* prefix,
                        glm::vec3& color) {
        std::string rLabel = std::string(label) + " R";
        std::string gLabel = std::string(label) + " G";
        std::string bLabel = std::string(label) + " B";
        std::string rField = std::string(prefix) + "_r";
        std::string gField = std::string(prefix) + "_g";
        std::string bField = std::string(prefix) + "_b";
        floatRow(rLabel.c_str(), rField.c_str(), color.r, 0.0f, 1.0f, 0.05f);
        floatRow(gLabel.c_str(), gField.c_str(), color.g, 0.0f, 1.0f, 0.05f);
        floatRow(bLabel.c_str(), bField.c_str(), color.b, 0.0f, 1.0f, 0.05f);
    };

    section("SKYBOX");
    boolRow("enabled", "skybox_enabled", env.skyboxEnabled);
    std::snprintf(line, sizeof(line), "folder: %s",
                  env.skyboxFolder.empty() ? "shipped"
                                           : env.skyboxFolder.c_str());
    envText(line, x, y, 0.22f, dim);
    y += 22.0f;
    const float halfW = (w - 8.0f) * 0.5f;
    if (uiButton(window, "Cycle folder", {x, y, halfW, 26.0f}, accent,
                 "map-editor-env-folder-cycle", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked && !readOnly) {
        std::vector<std::string> folders;
        std::error_code ec;
        const std::filesystem::path root("assets/skybox");
        if (std::filesystem::is_directory(root, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
                if (entry.is_directory(ec))
                    folders.push_back(entry.path().filename().string());
            }
        }
        std::sort(folders.begin(), folders.end());
        if (!folders.empty()) {
            auto it = std::find(folders.begin(), folders.end(), env.skyboxFolder);
            const std::size_t next = (it == folders.end())
                ? 0 : ((std::size_t)(it - folders.begin()) + 1) % folders.size();
            beginEnvironmentEdit("skybox_folder");
            env.skyboxFolder = folders[next];
        }
    }
    if (uiButton(window, "Shipped", {x + halfW + 8.0f, y, halfW, 26.0f},
                 accent, "map-editor-env-folder-shipped", nullptr, nullptr,
                 nullptr, nullptr, 0.22f).clicked && !readOnly) {
        beginEnvironmentEdit("skybox_folder");
        env.skyboxFolder.clear();
    }
    y += 36.0f;

    // These controls use the same validation and edit service as env_set.
    auto commandRow = [&](const char* label, const char* field, float value, float step) {
        std::snprintf(line, sizeof(line), "%s: %.2f", label, value);
        envText(line, x, y + 4.0f, 0.21f, dim);
        for (int direction : {-1, 1}) {
            const float bx = x + w - (direction < 0 ? 70.0f : 36.0f);
            if (uiButton(window, direction < 0 ? "-" : "+", {bx, y, 30.0f, 24.0f}, accent,
                         nullptr, nullptr, nullptr, nullptr, nullptr, 0.22f).clicked && !readOnly) {
                std::string error;
                environmentSetField(field, {std::to_string(value + direction * step)}, error);
                if (!error.empty()) notify(error);
            }
        }
        y += 30.0f;
    };
    commandRow("rotation speed (deg/s)", "skybox_rotation_speed",
               env.skyboxRotationSpeed, 0.1f);
    commandRow("rainbow speed (cycles/s)", "skybox_rainbow_speed",
               env.skyboxRainbowSpeed, 0.01f);
    commandRow("stretch X", "skybox_scale_x", env.skyboxScaleX, 0.1f);
    commandRow("stretch Y", "skybox_scale_y", env.skyboxScaleY, 0.1f);
    commandRow("UV offset X", "skybox_offset_x", env.skyboxOffsetX, 0.1f);
    commandRow("UV offset Y", "skybox_offset_y", env.skyboxOffsetY, 0.1f);

    section("FOG");
    boolRow("fog enabled", "fog_enabled", env.fogEnabled);
    boolRow("use density (not distance)", "fog_density_mode",
            env.fogDensityMode);
    colorRow("fog color", "fog_color", env.fogColor);
    floatRow("fog start (m)", "fog_start", env.fogStartM, 0.0f, 2000.0f, 10.0f);
    floatRow("fog end (m)", "fog_end", env.fogEndM, 0.0f, 5000.0f, 10.0f);
    floatRow("fog density", "fog_density", env.fogDensity, 0.0f, 0.1f, 0.002f);
    envText(env.fogDensityMode || env.fogEndM <= env.fogStartM
                   ? "shader path: exponential density"
                   : "shader path: distance smoothstep",
               x, y, 0.20f, dim);
    y += 26.0f;

    section("RAIN");
    boolRow("rain enabled (presentation)", "rain_enabled", env.rainEnabled);
    commandRow("intensity", "rain_intensity", env.rainIntensity, 0.1f);
    commandRow("speed", "rain_speed", env.rainSpeed, 0.1f);
    commandRow("wind X", "rain_wind_x", env.rainWindX, 1.0f);
    commandRow("wind Y", "rain_wind_y", env.rainWindY, 1.0f);
    commandRow("streak length", "rain_streak_length", env.rainStreakLength, 0.1f);

    section("AMBIENT LIGHT");
    colorRow("ambient color", "ambient_color", env.ambientColor);
    floatRow("ambient intensity", "ambient_intensity", env.ambientIntensity,
             0.0f, 3.0f, 0.1f);

    section("DAY / NIGHT CYCLE");
    boolRow("cycle enabled", "daynight_enabled", env.dayNightEnabled);
    floatRow("start hour", "start_hour", env.startHour, 0.0f, 24.0f, 1.0f);
    floatRow("cycle seconds", "cycle_seconds", env.cycleSeconds, 10.0f, 900.0f, 10.0f);
    floatRow("day ambient", "day_intensity", env.dayIntensity, 0.0f, 3.0f, 0.1f);
    floatRow("night ambient", "night_intensity", env.nightIntensity, 0.0f, 3.0f, 0.1f);
    {
        const auto& resolved =
            mimita::game::render::EnvironmentRuntime::instance().resolved();
        const int hour = (int)resolved.timeOfDay;
        const int minute = (int)((resolved.timeOfDay - hour) * 60.0f);
        std::snprintf(line, sizeof(line),
                      "now %02d:%02d  tick %llu  clock %s",
                      hour, minute,
                      (unsigned long long)resolved.worldTick,
                      resolved.sessionClock ? "server" : "local");
        envText(line, x, y, 0.22f, dim);
        y += 26.0f;
    }

    if (!readOnly) {
        const float bw = (w - 12.0f) / 3.0f;
        if (uiButton(window, "Save", {x, y, bw, 30.0f}, active,
                     "map-editor-env-save", nullptr, nullptr, nullptr, nullptr,
                     0.26f).clicked) {
            save();
        }
        if (uiButton(window, "Reload", {x + bw + 6.0f, y, bw, 30.0f}, accent,
                     "map-editor-env-reload", nullptr, nullptr, nullptr,
                     nullptr, 0.26f).clicked) {
            reload();
        }
        if (uiButton(window, "Reset Env", {x + (bw + 6.0f) * 2.0f, y, bw, 30.0f},
                     accent, "map-editor-env-reset", nullptr, nullptr, nullptr,
                     nullptr, 0.26f).clicked) {
            std::string error;
            environmentReset(error);
            if (!error.empty()) notify(error);
        }
        y += 38.0f;
    }
    if (uiButton(window, "Close", {x, y, 90.0f, 28.0f}, accent,
                 "map-editor-env-close", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        setEnvironmentOpen(false);
        uiEndScrollArea(rect, contentH, mEnvironmentScroll);
        return;
    }

    uiEndScrollArea(rect, contentH, mEnvironmentScroll);
}

bool MapEditor::animationPlay(const std::string& clip, bool loop)
{
    if (animationTargetPlayer() == nullptr) {
        notify("animation play needs a local player");
        return false;
    }
    if (clip.empty())
        return false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportPaused = false;
    playAnimationClip(clip, loop);
    return true;
}

bool MapEditor::animationStop()
{
    if (animationTargetPlayer() == nullptr)
        return false;
    stopAnimationClip();
    return true;
}

bool MapEditor::animationScrub(int tick)
{
    if (animationTargetPlayer() == nullptr || mAnimationClip.empty())
        return false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportPaused = true;
    scrubAnimationClip(tick);
    return true;
}

bool MapEditor::animationPause()
{
    if (animationTargetPlayer() == nullptr || mAnimationClip.empty())
        return false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportPaused = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.transport", animationTargetPlayer()->username,
        "animation editor transport paused", 0,
        nlohmann::json{{"actor", animationTargetPlayer()->username},
                       {"clip", mAnimationClip},
                       {"mode", "pause"},
                       {"tick", editingAnimationTick()},
                       {"duration_ticks", animationClipDurationTicks(mAnimationClip)},
                       {"speed", mAnimationEdit->transportSpeed},
                       {"paused", true},
                       {"loop", mAnimationLoop}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool MapEditor::animationResume()
{
    if (animationTargetPlayer() == nullptr || mAnimationClip.empty())
        return false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportPaused = false;
    mAnimationPlaying = true;
    animationTargetPlayer()->playOneShotAtTick(mAnimationClip,
                                               editingAnimationTick());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.transport", animationTargetPlayer()->username,
        "animation editor transport resumed", 0,
        nlohmann::json{{"actor", animationTargetPlayer()->username},
                       {"clip", mAnimationClip},
                       {"mode", "resume"},
                       {"tick", editingAnimationTick()},
                       {"duration_ticks", animationClipDurationTicks(mAnimationClip)},
                       {"speed", mAnimationEdit->transportSpeed},
                       {"paused", false},
                       {"loop", mAnimationLoop}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool MapEditor::animationSetSpeed(float speed)
{
    if (!std::isfinite(speed))
        return false;
    const float clamped = std::clamp(speed, -8.0f, 8.0f);
    if (std::fabs(clamped) < 0.01f)
        return false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportSpeed = clamped;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.transport", animationTargetPlayer()
            ? animationTargetPlayer()->username : std::string("map-editor"),
        "animation editor transport speed changed", 0,
        nlohmann::json{{"actor", animationTargetPlayer()
            ? animationTargetPlayer()->username : std::string()},
                       {"clip", mAnimationClip},
                       {"mode", "speed"},
                       {"tick", editingAnimationTick()},
                       {"speed", clamped},
                       {"paused", mAnimationEdit->transportPaused}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool MapEditor::animationStep(int ticks)
{
    if (animationTargetPlayer() == nullptr || mAnimationClip.empty())
        return false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportPaused = true;
    const int duration = animationClipDurationTicks(mAnimationClip);
    const int target = std::clamp(static_cast<int>(std::lround(mAnimationScrubTick)) + ticks,
                                  0, std::max(0, duration - 1));
    scrubAnimationClip(target);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.transport", animationTargetPlayer()->username,
        "animation editor transport stepped", 0,
        nlohmann::json{{"actor", animationTargetPlayer()->username},
                       {"clip", mAnimationClip},
                       {"mode", "step"},
                       {"tick", target},
                       {"delta", ticks},
                       {"duration_ticks", duration},
                       {"speed", mAnimationEdit->transportSpeed},
                       {"paused", true}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool MapEditor::animationToggleAutoKey()
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->autoKey = !mAnimationEdit->autoKey;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.auto_key", animationTargetPlayer()
            ? animationTargetPlayer()->username : std::string("map-editor"),
        "animation editor auto-key toggled", 0,
        nlohmann::json{{"enabled", mAnimationEdit->autoKey},
                       {"actor", animationTargetPlayer()
                            ? animationTargetPlayer()->username : std::string()},
                       {"clip", mAnimationClip},
                       {"tick", editingAnimationTick()}},
        __FILE__, __LINE__, __FUNCTION__);
    return mAnimationEdit->autoKey;
}

bool MapEditor::animationAutoKey() const
{
    return !mAnimationEdit || mAnimationEdit->autoKey;
}

bool MapEditor::animationPaused() const
{
    return mAnimationEdit && mAnimationEdit->transportPaused;
}

float MapEditor::animationTransportSpeed() const
{
    return mAnimationEdit ? mAnimationEdit->transportSpeed : 1.0f;
}

// R-ANIM-EDITOR-TIMELINE-01: named markers and per-key selection on the clip
// timeline. Markers are labels only and never change gameplay phase timing.
bool MapEditor::animationAddMarker(const std::string& name, int tick)
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    if (name.empty() || name.size() > 48 || mAnimationClip.empty())
        return false;
    for (char c : name)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-')
            return false;
    AnimationEditState& state = *mAnimationEdit;
    for (const AnimTimelineMarker& marker : state.draft.markers)
        if (marker.name == name) return false;
    const int duration = animationClipDurationTicks(mAnimationClip);
    const int at = std::clamp(tick < 0 ? editingAnimationTick() : tick,
                              0, std::max(0, duration - 1));
    pushAnimationUndo();
    state.draft.markers.push_back({name, at});
    std::stable_sort(state.draft.markers.begin(), state.draft.markers.end(),
        [](const AnimTimelineMarker& a, const AnimTimelineMarker& b) {
            return a.tick < b.tick;
        });
    state.selectedMarker = name;
    state.dirty = true;
    state.status = "marker " + name + " @ " + std::to_string(at);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.marker.added",
        animationTargetPlayer() ? animationTargetPlayer()->username
                                : std::string("map-editor"),
        "timeline marker added", 0,
        nlohmann::json{{"clip", mAnimationClip}, {"name", name},
                       {"tick", at}, {"count", state.draft.markers.size()},
                       {"dirty", state.dirty}});
    notify(state.status);
    return true;
}

bool MapEditor::animationDeleteMarker(const std::string& name)
{
    if (!mAnimationEdit) return false;
    AnimationEditState& state = *mAnimationEdit;
    auto it = std::find_if(state.draft.markers.begin(),
                           state.draft.markers.end(),
        [&](const AnimTimelineMarker& m) { return m.name == name; });
    if (it == state.draft.markers.end()) return false;
    pushAnimationUndo();
    const int tick = it->tick;
    state.draft.markers.erase(it);
    if (state.selectedMarker == name) state.selectedMarker.clear();
    state.dirty = true;
    state.status = "deleted marker " + name;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.marker.deleted",
        animationTargetPlayer() ? animationTargetPlayer()->username
                                : std::string("map-editor"),
        "timeline marker deleted", 0,
        nlohmann::json{{"clip", mAnimationClip}, {"name", name},
                       {"tick", tick}, {"count", state.draft.markers.size()}});
    notify(state.status);
    return true;
}

bool MapEditor::animationRenameMarker(const std::string& oldName,
                                      const std::string& newName)
{
    if (!mAnimationEdit || oldName.empty() || newName.empty() ||
        newName.size() > 48) return false;
    for (char c : newName)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-')
            return false;
    AnimationEditState& state = *mAnimationEdit;
    for (const AnimTimelineMarker& marker : state.draft.markers)
        if (marker.name == newName) return false;
    for (AnimTimelineMarker& marker : state.draft.markers) {
        if (marker.name != oldName) continue;
        pushAnimationUndo();
        marker.name = newName;
        if (state.selectedMarker == oldName) state.selectedMarker = newName;
        state.dirty = true;
        state.status = "renamed marker " + oldName + " -> " + newName;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "anim.editor.marker.renamed",
            animationTargetPlayer() ? animationTargetPlayer()->username
                                    : std::string("map-editor"),
            "timeline marker renamed", 0,
            nlohmann::json{{"clip", mAnimationClip}, {"from", oldName},
                           {"name", newName}, {"tick", marker.tick}});
        notify(state.status);
        return true;
    }
    return false;
}

bool MapEditor::animationMoveMarker(const std::string& name, int tick)
{
    if (!mAnimationEdit) return false;
    AnimationEditState& state = *mAnimationEdit;
    for (AnimTimelineMarker& marker : state.draft.markers) {
        if (marker.name != name) continue;
        const int duration = animationClipDurationTicks(mAnimationClip);
        const int at = std::clamp(tick, 0, std::max(0, duration - 1));
        if (at == marker.tick) return true;
        pushAnimationUndo();
        const int from = marker.tick;
        marker.tick = at;
        std::stable_sort(state.draft.markers.begin(),
                         state.draft.markers.end(),
            [](const AnimTimelineMarker& a, const AnimTimelineMarker& b) {
                return a.tick < b.tick;
            });
        state.selectedMarker = name;
        state.dirty = true;
        state.status = "marker " + name + " @ " + std::to_string(at);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "anim.editor.marker.moved",
            animationTargetPlayer() ? animationTargetPlayer()->username
                                    : std::string("map-editor"),
            "timeline marker retimed", 0,
            nlohmann::json{{"clip", mAnimationClip}, {"name", name},
                           {"from_tick", from}, {"tick", at},
                           {"source_tick_preserved", true}});
        notify(state.status);
        return true;
    }
    return false;
}

bool MapEditor::animationSelectKey(int tick)
{
    if (!mAnimationEdit || editingAnimationClip() == nullptr) return false;
    const int duration = animationClipDurationTicks(mAnimationClip);
    const int at = std::clamp(tick, 0, std::max(0, duration - 1));
    const std::string part = editingAnimationPart();
    bool exists = false;
    auto it = mAnimationEdit->draft.tracks.find(part);
    if (it != mAnimationEdit->draft.tracks.end()) {
        for (const auto* keys : {&it->second.rotation, &it->second.translation,
                                 &it->second.scale})
            for (const AnimOverrideKey& key : *keys)
                if (key.tick == at) exists = true;
    }
    mAnimationEdit->selectedKeyTick = exists ? at : -1;
    mAnimationScrubTick = static_cast<float>(at);
    scrubAnimationClip(at);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.key.selected",
        animationTargetPlayer() ? animationTargetPlayer()->username
                                : std::string("map-editor"),
        "timeline key selected", 0,
        nlohmann::json{{"clip", mAnimationClip}, {"part", part},
                       {"tick", at}, {"exists", exists}});
    return exists;
}

bool MapEditor::animationDeleteKey(int tick)
{
    if (!mAnimationEdit || editingAnimationClip() == nullptr) return false;
    if (tick >= 0 && !animationSelectKey(tick)) return false;
    const int at = mAnimationEdit->selectedKeyTick >= 0
        ? mAnimationEdit->selectedKeyTick : editingAnimationTick();
    const std::string part = editingAnimationPart();
    const auto it = mAnimationEdit->draft.tracks.find(part);
    if (it == mAnimationEdit->draft.tracks.end()) return false;
    bool exists = false;
    for (const auto* keys : {&it->second.rotation, &it->second.translation,
                             &it->second.scale})
        for (const AnimOverrideKey& key : *keys)
            if (key.tick == at) exists = true;
    if (!exists) return false;
    deleteAnimationKey();
    return true;
}

bool MapEditor::animationMoveKey(int fromTick, int toTick)
{
    if (!mAnimationEdit || editingAnimationClip() == nullptr) return false;
    const std::string part = editingAnimationPart();
    auto it = mAnimationEdit->draft.tracks.find(part);
    if (it == mAnimationEdit->draft.tracks.end()) return false;
    const int duration = animationClipDurationTicks(mAnimationClip);
    const int target = std::clamp(toTick, 0, std::max(0, duration - 1));
    bool moved = false;
    auto moveChannel = [&](std::vector<AnimOverrideKey>& keys) {
        auto old = std::find_if(keys.begin(), keys.end(),
            [fromTick](const AnimOverrideKey& key) { return key.tick == fromTick; });
        if (old == keys.end()) return;
        AnimOverrideKey key = *old;
        key.tick = target;
        keys.erase(old);
        auto existing = std::find_if(keys.begin(), keys.end(),
            [target](const AnimOverrideKey& k) { return k.tick == target; });
        if (existing != keys.end()) *existing = key;
        else keys.push_back(key);
        std::stable_sort(keys.begin(), keys.end(),
            [](const AnimOverrideKey& a, const AnimOverrideKey& b) {
                return a.tick < b.tick;
            });
        moved = true;
    };
    if (fromTick == target) return true;
    // Check existence before snapshotting undo.
    const AnimOverrideTrack& track = it->second;
    bool exists = false;
    for (const auto* keys : {&track.rotation, &track.translation, &track.scale})
        for (const AnimOverrideKey& key : *keys)
            if (key.tick == fromTick) exists = true;
    if (!exists) return false;
    pushAnimationUndo();
    auto& trackMut = mAnimationEdit->draft.tracks[part];
    moveChannel(trackMut.rotation);
    moveChannel(trackMut.translation);
    moveChannel(trackMut.scale);
    mAnimationEdit->selectedKeyTick = target;
    mAnimationScrubTick = static_cast<float>(target);
    scrubAnimationClip(target);
    mAnimationEdit->dirty = true;
    mAnimationEdit->status = "moved key " + part + " " + std::to_string(fromTick) +
        " -> " + std::to_string(target);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.key.moved",
        animationTargetPlayer() ? animationTargetPlayer()->username
                                : std::string("map-editor"),
        "animation key retimed by command", 0,
        nlohmann::json{{"clip", mAnimationClip}, {"part", part},
                       {"from_tick", fromTick}, {"tick", target},
                       {"channels", 3}, {"source", "command"}});
    notify(mAnimationEdit->status);
    return true;
}

bool MapEditor::animationSetKeyInterp(const std::string& interpName,
                                      int tick)
{
    if (!mAnimationEdit || editingAnimationClip() == nullptr) return false;
    static const char* names[] = {
        "linear", "smooth", "ease_in", "ease_out", "ease_in_out", "step"};
    int value = -1;
    for (int i = 0; i < 6; ++i)
        if (interpName == names[i]) value = i;
    if (value < 0) {
        try { value = std::stoi(interpName); } catch (...) { return false; }
        if (value < 0 || value > 5) return false;
    }
    const int at = tick >= 0 ? tick
        : (mAnimationEdit->selectedKeyTick >= 0
               ? mAnimationEdit->selectedKeyTick
               : editingAnimationTick());
    const std::string part = editingAnimationPart();
    auto it = mAnimationEdit->draft.tracks.find(part);
    bool updated = false;
    if (it != mAnimationEdit->draft.tracks.end()) {
        for (const auto* keys : {&it->second.rotation, &it->second.translation,
                                 &it->second.scale})
            for (const AnimOverrideKey& key : *keys)
                if (key.tick == at) updated = true;
        if (updated) {
            pushAnimationUndo();
            for (auto* keys : {&it->second.rotation, &it->second.translation,
                               &it->second.scale})
                for (AnimOverrideKey& key : *keys)
                    if (key.tick == at) key.interp = value;
            mAnimationEdit->dirty = true;
            mAnimationEdit->selectedKeyTick = at;
            mAnimationEdit->status = std::string("interp ") + names[value] +
                " @ " + std::to_string(at);
        }
    }
    mAnimationEdit->newKeyInterp = value;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.key.interp",
        animationTargetPlayer() ? animationTargetPlayer()->username
                                : std::string("map-editor"),
        "animation key interpolation set", 0,
        nlohmann::json{{"actor", animationTargetPlayer()
                           ? animationTargetPlayer()->username : std::string()},
                       {"clip", mAnimationClip}, {"part", part},
                       {"tick", at}, {"interp", value},
                       {"interp_name", names[value]},
                       {"key_updated", updated}});
    return updated || it == mAnimationEdit->draft.tracks.end();
}

bool MapEditor::animationSelectPart(const std::string& part)
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    const std::vector<std::string> names = animationPartNames();
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i] == part) {
            mAnimationEdit->partIndex = (int)i;
            return true;
        }
    }
    return false;
}

bool MapEditor::animationNextPart(int direction)
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    const std::vector<std::string> names = animationPartNames();
    if (names.empty())
        return false;
    const int count = (int)names.size();
    const int step = direction >= 0 ? 1 : -1;
    mAnimationEdit->partIndex =
        ((mAnimationEdit->partIndex + step) % count + count) % count;
    return true;
}

bool MapEditor::animationKeyPart()
{
    if (editingAnimationClip() == nullptr)
        return false;
    keyAnimationPart();
    return true;
}

bool MapEditor::animationDenseKeys()
{
    if (!mAnimationEdit || editingAnimationClip() == nullptr)
        return false;
    const int duration = animationClipDurationTicks(mAnimationClip);
    if (duration <= 0)
        return false;
    pushAnimationUndo();
    const float savedScrub = mAnimationScrubTick;
    for (int tick = 0; tick < duration; ++tick) {
        mAnimationScrubTick = static_cast<float>(tick);
        ensureAnimationKeyAtTick();
    }
    mAnimationScrubTick = savedScrub;
    mAnimationEdit->dirty = true;
    const std::string part = editingAnimationPart();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.keys.dense", animationTargetPlayer()->username,
        "dense per-tick keys baked for the selected part", 0,
        {{"actor", animationTargetPlayer()->username},
         {"avatar", animationTargetPlayer()->avatarName()},
         {"clip", mAnimationClip}, {"part", part},
         {"ticks", duration}});
    notify("dense keys " + part + " (" + std::to_string(duration) + " ticks)");
    return true;
}

bool MapEditor::attackEditorSelect(const std::string& id)
{
    Player* target = animationTargetPlayer();
    if (target == nullptr || id.empty())
        return false;
    MimitaAttack::Definition def;
    def.avatar = target->avatarName();
    def.id = id;
    std::string error;
    bool found = false;
    MimitaAttack::Definition loaded;
    if (MimitaAttack::load(def.avatar, id, loaded, &error)) {
        def = loaded;
        found = true;
    }
    mAttackDraft = def;
    mAttackLoaded = true;
    mAttackStatus = found ? "attack " + id : "new attack " + id;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "attack.editor.selected", id,
        "attack timeline draft selected", 0,
        {{"avatar", def.avatar}, {"attack", id}, {"found", found},
         {"error", error}});
    notify(mAttackStatus);
    return true;
}

bool MapEditor::attackSetPhase(const std::string& phase, int ticks)
{
    if (!mAttackLoaded)
        return false;
    const int value = std::clamp(ticks, 0, 999);
    if (phase == "windup") mAttackDraft.phases.windup = value;
    else if (phase == "active") mAttackDraft.phases.active = std::max(1, value);
    else if (phase == "recovery") mAttackDraft.phases.recovery = value;
    else if (phase == "return") mAttackDraft.phases.returnTicks = value;
    else return false;
    // Keep sphere windows inside the (possibly shorter) active phase.
    for (MimitaAttack::SphereTrack& s : mAttackDraft.spheres) {
        s.activeStart = std::clamp(s.activeStart, 0,
                                   std::max(0, mAttackDraft.phases.active - 1));
        if (s.activeEnd >= 0)
            s.activeEnd = std::clamp(s.activeEnd, s.activeStart + 1,
                                     mAttackDraft.phases.active);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "attack.phase.edited", mAttackDraft.id,
        "attack phase ticks edited", 0,
        {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
         {"phase", phase}, {"ticks", value},
         {"total_ticks", mAttackDraft.phases.total()}});
    return true;
}

bool MapEditor::attackAddSphere(const std::string& id)
{
    if (!mAttackLoaded || id.empty() || mAttackDraft.spheres.size() >= 32)
        return false;
    for (const MimitaAttack::SphereTrack& s : mAttackDraft.spheres)
        if (s.id == id) return false;
    MimitaAttack::SphereTrack track;
    track.id = id;
    track.radius = 0.35f;
    track.center = glm::vec3(0.0f, 0.0f, 1.0f);
    track.activeStart = 0;
    track.activeEnd = -1;
    mAttackDraft.spheres.push_back(track);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "attack.sphere.edited", mAttackDraft.id,
        "attack sphere added", 0,
        {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
         {"sphere", id}, {"field", "add"}});
    return true;
}

bool MapEditor::attackRemoveSphere(const std::string& id)
{
    if (!mAttackLoaded)
        return false;
    const auto before = mAttackDraft.spheres.size();
    mAttackDraft.spheres.erase(
        std::remove_if(mAttackDraft.spheres.begin(), mAttackDraft.spheres.end(),
                       [&](const MimitaAttack::SphereTrack& s) {
                           return s.id == id;
                       }),
        mAttackDraft.spheres.end());
    if (mAttackDraft.spheres.size() == before)
        return false;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "attack.sphere.edited", mAttackDraft.id,
        "attack sphere removed", 0,
        {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
         {"sphere", id}, {"field", "remove"}});
    return true;
}

bool MapEditor::attackSetSphereCenter(const std::string& id,
                                      const glm::vec3& center)
{
    if (!mAttackLoaded)
        return false;
    for (MimitaAttack::SphereTrack& s : mAttackDraft.spheres) {
        if (s.id != id) continue;
        s.center = glm::clamp(center, glm::vec3(-16.0f), glm::vec3(16.0f));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "attack.sphere.edited", mAttackDraft.id,
            "attack sphere centre edited", 0,
            {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
             {"sphere", id}, {"field", "center"},
             {"center", {s.center.x, s.center.y, s.center.z}}});
        return true;
    }
    return false;
}

bool MapEditor::attackSetSphereRadius(const std::string& id, float radius)
{
    if (!mAttackLoaded)
        return false;
    for (MimitaAttack::SphereTrack& s : mAttackDraft.spheres) {
        if (s.id != id) continue;
        s.radius = std::clamp(radius, 0.05f, 10.0f);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "attack.sphere.edited", mAttackDraft.id,
            "attack sphere radius edited", 0,
            {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
             {"sphere", id}, {"field", "radius"}, {"radius", s.radius}});
        return true;
    }
    return false;
}

bool MapEditor::attackSetSphereWindow(const std::string& id, int start, int end)
{
    if (!mAttackLoaded)
        return false;
    for (MimitaAttack::SphereTrack& s : mAttackDraft.spheres) {
        if (s.id != id) continue;
        s.activeStart = std::clamp(start, 0,
                                   std::max(0, mAttackDraft.phases.active - 1));
        s.activeEnd = end < 0 ? -1 : std::clamp(end, s.activeStart + 1,
                                                mAttackDraft.phases.active);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "attack.sphere.edited", mAttackDraft.id,
            "attack sphere active window edited", 0,
            {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
             {"sphere", id}, {"field", "window"},
             {"active_start", s.activeStart}, {"active_end", s.activeEnd}});
        return true;
    }
    return false;
}

bool MapEditor::attackSave()
{
    if (!mAttackLoaded)
        return false;
    std::string path;
    std::string error;
    if (!MimitaAttack::save(mAttackDraft, &path, &error)) {
        mAttackStatus = "attack save failed: " + error;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Errors,
            "attack.save.rejected", mAttackDraft.id,
            "attack timeline save rejected", 0,
            {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
             {"error", error}});
        notify(mAttackStatus);
        return false;
    }
    const std::string hash = MimitaWorldProject::sha256File(path);
    mAttackStatus = "saved " + path;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "attack.saved", mAttackDraft.id, "attack timeline saved", 0,
        {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
         {"path", path}, {"content_hash", hash},
         {"windup", mAttackDraft.phases.windup},
         {"active", mAttackDraft.phases.active},
         {"recovery", mAttackDraft.phases.recovery},
         {"return", mAttackDraft.phases.returnTicks},
         {"total_ticks", mAttackDraft.phases.total()},
         {"spheres", mAttackDraft.spheres.size()}});
    notify(mAttackStatus);
    return true;
}

bool MapEditor::attackReload()
{
    if (!mAttackLoaded)
        return false;
    MimitaAttack::Definition loaded;
    std::string error;
    if (!MimitaAttack::load(mAttackDraft.avatar, mAttackDraft.id, loaded,
                            &error)) {
        mAttackStatus = "attack reload failed: " + error;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Errors,
            "attack.reload.rejected", mAttackDraft.id,
            "attack timeline reload rejected", 0,
            {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
             {"error", error}});
        notify(mAttackStatus);
        return false;
    }
    mAttackDraft = loaded;
    mAttackStatus = "reloaded " + mAttackDraft.id;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "attack.reloaded", mAttackDraft.id, "attack timeline reloaded", 0,
        {{"avatar", mAttackDraft.avatar}, {"attack", mAttackDraft.id},
         {"total_ticks", mAttackDraft.phases.total()},
         {"spheres", mAttackDraft.spheres.size()}});
    notify(mAttackStatus);
    return true;
}

bool MapEditor::animationNudge(const std::string& channel,
                               const std::string& axisValue, float delta)
{
    if (editingAnimationClip() == nullptr)
        return false;
    int channelIndex = -1;
    if (channel == "rotation" || channel == "rot") channelIndex = 0;
    else if (channel == "translation" || channel == "pos" || channel == "move")
        channelIndex = 1;
    else if (channel == "scale" || channel == "scl") channelIndex = 2;
    int axis = -1;
    if (axisValue == "x" || axisValue == "0") axis = 0;
    else if (axisValue == "y" || axisValue == "1") axis = 1;
    else if (axisValue == "z" || axisValue == "2") axis = 2;
    if (channelIndex < 0 || axis < 0)
        return false;
    nudgeAnimationChannel(channelIndex, axis, delta);
    return true;
}

bool MapEditor::animationSave()
{
    return saveAnimationOverride();
}

bool MapEditor::animationReload()
{
    return reloadAnimationOverride();
}

bool MapEditor::animationUndo()
{
    if (!mAnimationEdit || mAnimationEdit->undo.empty())
        return false;
    undoAnimationEdit();
    return true;
}

bool MapEditor::animationRedo()
{
    if (!mAnimationEdit || mAnimationEdit->redo.empty())
        return false;
    redoAnimationEdit();
    return true;
}

std::string MapEditor::animationPart() const
{
    return editingAnimationPart();
}

// ── M2 editable clip state ────────────────────────────────────────
const AnimClip* MapEditor::editingAnimationClip() const
{
    if (animationTargetPlayer() == nullptr || mAnimationClip.empty() ||
        animationTargetPlayer()->avatarName().empty())
        return nullptr;
    if (mAnimationEdit && mAnimationEdit->standalone &&
        mAnimationEdit->standaloneClipId == mAnimationClip)
        return &mAnimationEdit->standaloneClip;
    const AvatarAnimationSet* set =
        AvatarAnimationRegistry::instance().getAnimationSet(
            animationTargetPlayer()->avatarName());
    if (set == nullptr)
        return nullptr;
    const auto it = set->clips.find(mAnimationClip);
    return it == set->clips.end() ? nullptr : &it->second;
}

std::vector<std::string> MapEditor::animationPartNames() const
{
    std::vector<std::string> names;
    if (animationTargetPlayer() != nullptr) {
        const auto append = [&](const std::vector<PhysicalBodyPart>& parts) {
            for (const PhysicalBodyPart& part : parts) {
                if (part.name.empty()) continue;
                if (std::find(names.begin(), names.end(), part.name) == names.end())
                    names.push_back(part.name);
            }
        };
        append(animationTargetPlayer()->geometry().physicalBody.parts);
        append(animationTargetPlayer()->geometry().physicalBody.extraParts);
        // R-ANIM-EDITOR-TARGET-01: arbitrary skeleton/rig nodes are selectable
        // targets, not only the physical avatar parts.
        for (const TransformNode& node : animationTargetPlayer()->geometry().nodes) {
            if (node.name.empty()) continue;
            const std::string base = playerBodyPartBaseName(node.name);
            if (!base.empty() &&
                std::find(names.begin(), names.end(), base) == names.end())
                names.push_back(base);
        }
    }
    if (names.empty())
        names = {"torso", "head", "leftArm", "rightArm", "leftLeg", "rightLeg"};
    return names;
}

std::string MapEditor::editingAnimationPart() const
{
    if (!mAnimationEdit)
        return std::string();
    const std::vector<std::string> names = animationPartNames();
    if (names.empty())
        return std::string();
    const int index = ((mAnimationEdit->partIndex % (int)names.size()) +
                       (int)names.size()) % (int)names.size();
    return names[(std::size_t)index];
}

int MapEditor::editingAnimationTick() const
{
    const int duration = animationClipDurationTicks(mAnimationClip);
    const int tick = (int)std::lround(mAnimationScrubTick);
    return std::clamp(tick, 0, std::max(0, duration - 1));
}

void MapEditor::refreshAnimationDraft()
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    AnimationEditState& state = *mAnimationEdit;
    state.undo.clear();
    state.redo.clear();
    state.dirty = false;
    state.draft = AnimationClipOverride{};
    state.draft.avatar = animationTargetPlayer() ? animationTargetPlayer()->avatarName()
                                                  : std::string();
    state.draft.clip = mAnimationClip;
    state.draft.baseClipSha256.clear();
    state.standalone = false;
    state.standaloneClipId.clear();
    state.standaloneClip = AnimClip{};

    AnimationOverrideRegistry& registry = AnimationOverrideRegistry::instance();
    registry.setPreview(nullptr);
    if (!state.draft.avatar.empty() && !mAnimationClip.empty()) {
        AnimClip standalone;
        if (registry.standaloneFor(state.draft.avatar, mAnimationClip,
                                   standalone)) {
            state.standalone = true;
            state.standaloneClipId = mAnimationClip;
            state.standaloneClip = standalone;
            if (const AnimationClipOverride* file =
                    registry.activeFor(state.draft.avatar, mAnimationClip)) {
                state.draft = *file;
                state.draft.avatar = animationTargetPlayer()->avatarName();
                state.draft.clip = mAnimationClip;
            } else {
                state.draft.standalone = true;
                state.draft.durationTicks = standalone.durationTicks;
                state.draft.loop = standalone.loop;
            }
            registry.setPreview(&state.draft);
            state.loaded = true;
            state.status.clear();
            return;
        }
    }
    const AnimClip* clip = editingAnimationClip();
    if (clip != nullptr && !state.draft.avatar.empty()) {
        state.draft.baseClipSha256 = AnimationOverrideRegistry::baseClipHash(*clip);
        registry.invalidate(state.draft.avatar, state.draft.clip);
        if (const AnimationClipOverride* file =
                registry.activeFor(state.draft.avatar, state.draft.clip)) {
            state.draft = *file;
            state.draft.avatar = animationTargetPlayer()->avatarName();
            state.draft.clip = mAnimationClip;
        }
        registry.setPreview(&state.draft);
    }
    state.loaded = true;
    state.status.clear();
}

void MapEditor::pushAnimationUndo()
{
    if (!mAnimationEdit)
        return;
    AnimationEditState& state = *mAnimationEdit;
    state.undo.push_back(state.draft);
    if (state.undo.size() > 64)
        state.undo.erase(state.undo.begin());
    state.redo.clear();
}

bool MapEditor::ensureAnimationKeyAtTick()
{
    const AnimClip* clip = editingAnimationClip();
    if (!mAnimationEdit || clip == nullptr)
        return false;
    const std::string part = editingAnimationPart();
    if (part.empty())
        return false;
    const int tick = editingAnimationTick();
    AnimationEditState& state = *mAnimationEdit;
    AnimOverrideTrack& track = state.draft.tracks[part];

    auto hasTick = [](const std::vector<AnimOverrideKey>& keys, int at) {
        for (const AnimOverrideKey& key : keys)
            if (key.tick == at) return true;
        return false;
    };

    // First edit of a part seeds its channels from the base clip so the rest
    // of the authored motion is preserved and the override is deterministic.
    if (track.empty() && !clip->keyframes.empty()) {
        for (const AnimKeyframe& keyframe : clip->keyframes) {
            AnimSampling::Sample sample;
            if (!AnimSampling::samplePart(*clip, part, (float)keyframe.tick, sample))
                continue;
            const int interp = static_cast<int>(keyframe.interp);
            if (!hasTick(track.rotation, keyframe.tick)) {
                AnimOverrideKey key;
                key.tick = keyframe.tick;
                key.interp = interp;
                key.rotation = sample.rotation;
                track.rotation.push_back(key);
            }
            if (!hasTick(track.translation, keyframe.tick)) {
                AnimOverrideKey key;
                key.tick = keyframe.tick;
                key.interp = interp;
                key.translation = sample.translation;
                track.translation.push_back(key);
            }
            if (!hasTick(track.scale, keyframe.tick)) {
                AnimOverrideKey key;
                key.tick = keyframe.tick;
                key.interp = interp;
                key.scale = sample.scale;
                track.scale.push_back(key);
            }
        }
    }

    AnimSampling::Sample base;
    AnimationOverrideRegistry::captureBasePart(*clip, part, (float)tick, base);
    auto addIfMissing = [&](std::vector<AnimOverrideKey>& keys,
                            const glm::quat& rotation,
                            const glm::vec3& translation,
                            const glm::vec3& scale) {
        if (hasTick(keys, tick))
            return;
        AnimOverrideKey key;
        key.tick = tick;
        key.interp = state.newKeyInterp;
        key.rotation = rotation;
        key.translation = translation;
        key.scale = scale;
        keys.push_back(key);
    };
    addIfMissing(track.rotation, base.rotation, base.translation, base.scale);
    addIfMissing(track.translation, base.rotation, base.translation, base.scale);
    addIfMissing(track.scale, base.rotation, base.translation, base.scale);
    for (auto* keys : {&track.rotation, &track.translation, &track.scale})
        std::stable_sort(keys->begin(), keys->end(),
            [](const AnimOverrideKey& a, const AnimOverrideKey& b) {
                return a.tick < b.tick;
            });
    return true;
}

void MapEditor::keyAnimationPart()
{
    if (!mAnimationEdit || editingAnimationClip() == nullptr)
        return;
    pushAnimationUndo();
    ensureAnimationKeyAtTick();
    AnimationEditState& state = *mAnimationEdit;
    state.selectedKeyTick = editingAnimationTick();
    state.dirty = true;
    state.status = "key " + editingAnimationPart() + " @ " +
        std::to_string(editingAnimationTick());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.key.added", animationTargetPlayer()->username,
        "animation keyframe added or refreshed", 0,
        {{"actor", animationTargetPlayer()->username}, {"avatar", animationTargetPlayer()->avatarName()},
         {"clip", mAnimationClip}, {"part", editingAnimationPart()},
         {"tick", editingAnimationTick()}, {"dirty", state.dirty}});
    notify(state.status);
}

void MapEditor::deleteAnimationKey()
{
    if (!mAnimationEdit || animationTargetPlayer() == nullptr)
        return;
    const std::string part = editingAnimationPart();
    const int tick = mAnimationEdit->selectedKeyTick >= 0
        ? mAnimationEdit->selectedKeyTick : editingAnimationTick();
    auto it = mAnimationEdit->draft.tracks.find(part);
    if (it == mAnimationEdit->draft.tracks.end())
        return;
    bool exists = false;
    for (const auto* keys : {&it->second.rotation, &it->second.translation,
                             &it->second.scale})
        for (const AnimOverrideKey& key : *keys)
            if (key.tick == tick) exists = true;
    if (!exists) return;
    pushAnimationUndo();
    auto removeTick = [tick](std::vector<AnimOverrideKey>& keys) {
        keys.erase(std::remove_if(keys.begin(), keys.end(),
            [tick](const AnimOverrideKey& key) { return key.tick == tick; }),
            keys.end());
    };
    removeTick(it->second.rotation);
    removeTick(it->second.translation);
    removeTick(it->second.scale);
    if (it->second.empty())
        mAnimationEdit->draft.tracks.erase(it);
    mAnimationEdit->selectedKeyTick = -1;
    mAnimationEdit->dirty = true;
    mAnimationEdit->status = "deleted key " + part + " @ " + std::to_string(tick);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.key.deleted", animationTargetPlayer()->username,
        "animation keyframe deleted", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"part", part}, {"tick", tick}});
    notify(mAnimationEdit->status);
}

void MapEditor::nudgeAnimationChannel(int channel, int axis, float delta)
{
    if (!mAnimationEdit || channel < 0 || channel > 2 || axis < 0 || axis > 2)
        return;
    if (editingAnimationClip() == nullptr)
        return;
    const std::string part = editingAnimationPart();
    if (!mAnimationEdit->autoKey) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "anim.editor.key.rejected", animationTargetPlayer()
                ? animationTargetPlayer()->username : std::string("map-editor"),
            "nudge rejected while auto-key is off", 0,
            nlohmann::json{{"reason", "auto_key_off"},
                           {"clip", mAnimationClip},
                           {"part", part},
                           {"tick", editingAnimationTick()}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    pushAnimationUndo();
    ensureAnimationKeyAtTick();
    const int tick = editingAnimationTick();
    auto it = mAnimationEdit->draft.tracks.find(part);
    if (it == mAnimationEdit->draft.tracks.end())
        return;
    AnimOverrideTrack& track = it->second;
    std::vector<AnimOverrideKey>* keys = channel == 0 ? &track.rotation
        : channel == 1 ? &track.translation : &track.scale;
    for (AnimOverrideKey& key : *keys) {
        if (key.tick != tick)
            continue;
        if (channel == 0) {
            glm::vec3 euler = AnimRotation::eulerXyzDegreesFromQuat(key.rotation);
            euler[axis] += delta;
            key.rotation = AnimRotation::eulerXyzDegreesToQuat(euler);
        } else if (channel == 1) {
            key.translation[axis] += delta;
        } else {
            key.scale[axis] = std::max(0.01f, key.scale[axis] + delta);
        }
        break;
    }
    mAnimationEdit->dirty = true;
    mAnimationEdit->status = std::string(channel == 0 ? "rot " :
        channel == 1 ? "pos " : "scl ") + "xyz"[axis] + " " +
        (delta >= 0.0f ? "+" : "") + std::to_string(delta) + " @ " +
        std::to_string(tick);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.part.selected", animationTargetPlayer()->username,
        "animation part channel edited", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"part", part}, {"tick", tick},
         {"channel", channel == 0 ? "rotation" : channel == 1 ? "translation"
                                                             : "scale"},
         {"axis", axis}, {"delta", delta}, {"dirty", mAnimationEdit->dirty}});
}

void MapEditor::cycleAnimationInterp()
{
    if (!mAnimationEdit)
        return;
    mAnimationEdit->newKeyInterp =
        (mAnimationEdit->newKeyInterp + 1) %
        (static_cast<int>(AnimInterp::Step) + 1);
    const std::string part = editingAnimationPart();
    const int tick = mAnimationEdit->selectedKeyTick >= 0
        ? mAnimationEdit->selectedKeyTick : editingAnimationTick();
    auto it = mAnimationEdit->draft.tracks.find(part);
    bool keyUpdated = false;
    if (it != mAnimationEdit->draft.tracks.end()) {
        pushAnimationUndo();
        for (auto* keys : {&it->second.rotation, &it->second.translation,
                           &it->second.scale}) {
            for (AnimOverrideKey& key : *keys)
                if (key.tick == tick) {
                    key.interp = mAnimationEdit->newKeyInterp;
                    keyUpdated = true;
                }
        }
        mAnimationEdit->dirty = keyUpdated;
    }
    static const char* interpNames[] = {
        "linear", "smooth", "ease_in", "ease_out", "ease_in_out", "step"};
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.key.interp",
        animationTargetPlayer() ? animationTargetPlayer()->username
                                : std::string("map-editor"),
        "animation key interpolation cycled", 0,
        nlohmann::json{{"actor", animationTargetPlayer()
                           ? animationTargetPlayer()->username : std::string()},
                       {"clip", mAnimationClip}, {"part", part},
                       {"tick", tick},
                       {"interp", mAnimationEdit->newKeyInterp},
                       {"interp_name",
                        interpNames[std::clamp(mAnimationEdit->newKeyInterp, 0, 5)]},
                       {"key_updated", keyUpdated}},
        __FILE__, __LINE__, __FUNCTION__);
}

void MapEditor::cycleAnimationPart()
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    const std::vector<std::string> names = animationPartNames();
    if (names.empty())
        return;
    mAnimationEdit->partIndex =
        (mAnimationEdit->partIndex + 1) % (int)names.size();
}

void MapEditor::undoAnimationEdit()
{
    if (!mAnimationEdit || mAnimationEdit->undo.empty() ||
        animationTargetPlayer() == nullptr)
        return;
    AnimationEditState& state = *mAnimationEdit;
    state.redo.push_back(state.draft);
    state.draft = state.undo.back();
    state.undo.pop_back();
    state.dirty = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.undo", animationTargetPlayer()->username,
        "animation override edit undone", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"part", editingAnimationPart()}, {"undo_depth", state.undo.size()}});
}

void MapEditor::redoAnimationEdit()
{
    if (!mAnimationEdit || mAnimationEdit->redo.empty() ||
        animationTargetPlayer() == nullptr)
        return;
    AnimationEditState& state = *mAnimationEdit;
    state.undo.push_back(state.draft);
    state.draft = state.redo.back();
    state.redo.pop_back();
    state.dirty = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.redo", animationTargetPlayer()->username,
        "animation override edit redone", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"part", editingAnimationPart()}, {"redo_depth", state.redo.size()}});
}

bool MapEditor::saveAnimationOverride()
{
    const AnimClip* clip = editingAnimationClip();
    if (!mAnimationEdit || clip == nullptr || mAnimationClip.empty())
        return false;
    AnimationEditState& state = *mAnimationEdit;
    state.draft.avatar = animationTargetPlayer()->avatarName();
    state.draft.clip = mAnimationClip;
    if (state.standalone) {
        state.draft.standalone = true;
        state.draft.durationTicks =
            std::clamp(state.standaloneClip.durationTicks, 1, 600);
        state.draft.loop = state.standaloneClip.loop;
        state.draft.baseClipSha256.clear();
    } else {
        state.draft.standalone = false;
        state.draft.baseClipSha256 =
            AnimationOverrideRegistry::baseClipHash(*clip);
    }
    std::string error;
    if (!AnimationOverrideRegistry::instance().save(state.draft, &error)) {
        state.status = "save failed: " + error;
        notify(state.status);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Errors,
            "anim.editor.save.rejected", animationTargetPlayer()->username,
            "animation override save failed", 0,
            {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
             {"error", error}});
        return false;
    }
    AnimationOverrideRegistry::instance().setPreview(&state.draft);
    AvatarAnimationRegistry::instance().invalidate(state.draft.avatar);
    if (Player* target = animationTargetPlayer())
        target->animationSet =
            AvatarAnimationRegistry::instance().getAnimationSet(
                target->avatarName());
    state.dirty = false;
    const std::string path = AnimationOverrideRegistry::pathFor(
        state.draft.avatar, state.draft.clip);
    std::string contentHash = MimitaWorldProject::sha256File(path);
    state.status = "saved " + path;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.override.saved", animationTargetPlayer()->username,
        "animation clip override saved", 0,
        {{"actor", animationTargetPlayer()->username}, {"avatar", state.draft.avatar},
         {"clip", state.draft.clip}, {"path", path},
         {"base_clip_sha256", state.draft.baseClipSha256},
         {"standalone", state.draft.standalone},
         {"duration_ticks", state.draft.durationTicks},
         {"loop", state.draft.loop},
         {"content_hash", contentHash},
         {"target", mAnimationTargetPreview ? "avatar_preview" : "local_player"},
         {"parts", state.draft.tracks.size()}});
    notify(state.status);
    return true;
}

bool MapEditor::reloadAnimationOverride()
{
    if (animationTargetPlayer() == nullptr || !mAnimationEdit ||
        mAnimationClip.empty())
        return false;
    const std::string avatar = animationTargetPlayer()->avatarName();
    AnimationOverrideRegistry& registry = AnimationOverrideRegistry::instance();
    registry.setPreview(nullptr);
    registry.invalidate(avatar, mAnimationClip);
    AvatarAnimationRegistry::instance().invalidate(avatar);
    animationTargetPlayer()->animationSet =
        AvatarAnimationRegistry::instance().getAnimationSet(avatar);
    refreshAnimationDraft();
    AnimationEditState& state = *mAnimationEdit;
    const bool found = !state.draft.empty() || state.standalone;
    state.status = found
        ? (state.standalone ? "reloaded standalone clip" : "reloaded override")
        : "no override file; draft reset to base";
    const int duration = animationClipDurationTicks(mAnimationClip);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.reloaded", animationTargetPlayer()->username,
        "animation clip override reloaded", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"found", found}, {"standalone", state.standalone},
         {"duration_ticks", duration}, {"loop", state.standaloneClip.loop},
         {"path", AnimationOverrideRegistry::pathFor(avatar, mAnimationClip)}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(state.status);
    return found;
}

bool MapEditor::animationNewClip(const std::string& clip, int durationTicks,
                                 bool loop)
{
    auto reject = [&](const std::string& reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Errors,
            "anim.editor.clip.rejected", animationTargetPlayer()
                ? animationTargetPlayer()->username : std::string("map-editor"),
            "standalone animation clip creation rejected", 0,
            nlohmann::json{{"clip", clip}, {"reason", reason},
                           {"duration_ticks", durationTicks},
                           {"loop", loop}},
            __FILE__, __LINE__, __FUNCTION__);
        notify("new clip rejected: " + reason);
        return false;
    };
    if (animationTargetPlayer() == nullptr)
        return reject("no_animation_target");
    if (clip.empty() || clip.size() > 64)
        return reject("invalid_clip_id");
    for (unsigned char c : clip)
        if (!std::isalnum(c) && c != '_' && c != '-' && c != '.')
            return reject("invalid_clip_id");
    if (durationTicks < 1 || durationTicks > 600)
        return reject("duration_out_of_range_1_600");
    const std::string avatar = animationTargetPlayer()->avatarName();
    if (avatar.empty())
        return reject("target_has_no_avatar");
    const std::vector<std::string> existing = animationClipIds();
    if (std::find(existing.begin(), existing.end(), clip) != existing.end())
        return reject("clip_already_exists");

    AnimationClipOverride draft;
    draft.avatar = avatar;
    draft.clip = clip;
    draft.standalone = true;
    draft.durationTicks = durationTicks;
    draft.loop = loop;
    draft.tickRate = 60;
    draft.baseClipSha256.clear();
    // Seed only the physical/render parts, not every skeleton node, so a new
    // clip stays compact while arbitrary rig nodes remain keyable on demand.
    const auto seedParts = [&](const std::vector<PhysicalBodyPart>& parts) {
        for (const PhysicalBodyPart& part : parts) {
            if (part.name.empty()) continue;
            if (draft.tracks.find(part.name) != draft.tracks.end()) continue;
            AnimOverrideKey key;
            key.tick = 0;
            key.interp = static_cast<int>(AnimInterp::Linear);
            key.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
            key.translation = glm::vec3(0.0f);
            key.scale = glm::vec3(1.0f);
            AnimOverrideTrack& track = draft.tracks[part.name];
            track.rotation.push_back(key);
            track.translation.push_back(key);
            track.scale.push_back(key);
        }
    };
    if (animationTargetPlayer() != nullptr) {
        seedParts(animationTargetPlayer()->geometry().physicalBody.parts);
        seedParts(animationTargetPlayer()->geometry().physicalBody.extraParts);
    }
    if (draft.tracks.empty()) {
        for (const char* part : {"torso", "head", "leftArm", "rightArm",
                                 "leftLeg", "rightLeg"}) {
            AnimOverrideKey key;
            key.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
            AnimOverrideTrack& track = draft.tracks[part];
            track.rotation.push_back(key);
            track.translation.push_back(key);
            track.scale.push_back(key);
        }
    }
    std::string error;
    if (!AnimationOverrideRegistry::instance().save(draft, &error))
        return reject("save_failed: " + error);

    AvatarAnimationRegistry::instance().invalidate(avatar);
    animationTargetPlayer()->animationSet =
        AvatarAnimationRegistry::instance().getAnimationSet(avatar);
    mAnimationClip = clip;
    mAnimationLoop = loop;
    mAnimationScrubTick = 0.0f;
    mAnimationPlaying = false;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    refreshAnimationDraft();
    const std::string path =
        AnimationOverrideRegistry::pathFor(avatar, clip);
    const std::string contentHash = MimitaWorldProject::sha256File(path);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.clip.created", animationTargetPlayer()->username,
        "standalone authored animation clip created", 0,
        nlohmann::json{{"actor", animationTargetPlayer()->username},
                       {"avatar", avatar}, {"clip", clip}, {"path", path},
                       {"duration_ticks", durationTicks}, {"loop", loop},
                       {"parts", draft.tracks.size()},
                       {"standalone", true}, {"content_hash", contentHash},
                       {"target", mAnimationTargetPreview ? "avatar_preview"
                                                          : "local_player"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("new clip " + clip + " " + std::to_string(durationTicks) + " ticks");
    return true;
}

bool MapEditor::animationAssignClip(const std::string& clipArg)
{
    const std::string clip = clipArg.empty() ? mAnimationClip : clipArg;
    auto reject = [&](const EditorObjectRef* actorRef, const char* reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Errors,
            "anim.editor.clip.assign_rejected",
            actorRef ? actorRef->id : std::string("map-editor"),
            "animation clip assignment rejected", 0,
            nlohmann::json{{"clip", clip}, {"reason", reason},
                           {"actor_id", actorRef ? actorRef->id
                                                 : std::string()}},
            __FILE__, __LINE__, __FUNCTION__);
        notify(std::string("assign rejected: ") + reason);
        return false;
    };
    if (clip.empty()) return reject(nullptr, "no_clip");
    if (mSelection.empty() ||
        mSelection.front().kind != EditorObjectKind::AuthoredActor)
        return reject(nullptr, "select_an_authored_actor");
    const EditorObjectRef ref = mSelection.front();
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    AuthoredActor* actor = registry.findAuthoredActorMutable(ref.id);
    if (!actor) return reject(&ref, "actor_missing");
    if (actor->presetId.empty()) return reject(&ref, "actor_has_no_preset");
    NpcPreset* preset = nullptr;
    for (NpcPreset& candidate : registry.npcPresetsMutable()) {
        if (candidate.id != actor->presetId) continue;
        preset = &candidate;
        break;
    }
    if (!preset) return reject(&ref, "preset_missing");
    std::string actorAvatar = actor->avatar;
    if (actorAvatar.empty()) actorAvatar = preset->appearance;
    if (actorAvatar.empty()) actorAvatar = animationTargetPlayer()
        ? animationTargetPlayer()->avatarName() : std::string();
    bool clipAvailable = false;
    if (!actorAvatar.empty()) {
        AnimClip standalone;
        if (AnimationOverrideRegistry::instance().standaloneFor(
                actorAvatar, clip, standalone))
            clipAvailable = true;
        else {
            const AvatarAnimationSet* set =
                AvatarAnimationRegistry::instance().getAnimationSet(actorAvatar);
            clipAvailable = set && set->clips.find(clip) != set->clips.end();
        }
    }
    if (!clipAvailable) return reject(&ref, "clip_unavailable_for_actor_avatar");
    const std::string before = preset->animation;
    if (before != clip) {
        pushUndo("assign animation " + clip);
        preset->animation = clip;
        preset->revision = std::max(1, preset->revision) + 1;
        registry.markChanged();
        MimitaNpcTemplate::upsertTemplate(*preset);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.clip.assigned", actor->id,
        "animation clip assigned to authored actor preset", 0,
        nlohmann::json{{"actor_id", actor->id},
                       {"preset_id", preset->id},
                       {"preset_revision", preset->revision},
                       {"clip", clip}, {"before", before}, {"after", clip},
                       {"avatar", actorAvatar},
                       {"revision", registry.revision()},
                       {"map", mapId()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("assigned " + clip + " to " + preset->id);
    return true;
}

static const PhysicalBodyPart* animationPartByName(Player* player,
                                                   const std::string& name)
{
    if (player == nullptr || name.empty())
        return nullptr;
    for (const PhysicalBodyPart& part : player->geometry().physicalBody.parts)
        if (part.name == name)
            return &part;
    for (const PhysicalBodyPart& part : player->geometry().physicalBody.extraParts)
        if (part.name == name)
            return &part;
    return nullptr;
}

// Closest distance between a ray and a segment; `axisParam` is the distance
// along the segment from `a` to the closest point.
static float raySegmentDistance(const glm::vec3& rayOrigin,
                               const glm::vec3& rayDir,
                               const glm::vec3& a, const glm::vec3& b,
                               float& axisParam)
{
    const glm::vec3 v = b - a;
    const float len = glm::length(v);
    if (len < 1e-6f) {
        axisParam = 0.0f;
        return glm::length(rayOrigin - a);
    }
    const glm::vec3 u = rayDir;
    const glm::vec3 w0 = rayOrigin - a;
    const float A = glm::dot(u, u);
    const float B = glm::dot(u, v);
    const float C = glm::dot(v, v);
    const float D = glm::dot(u, w0);
    const float E = glm::dot(v, w0);
    const float denom = A * C - B * B;
    float s = 0.0f;
    float t = 0.0f;
    if (std::fabs(denom) > 1e-7f) {
        s = (B * E - C * D) / denom;
        t = (A * E - B * D) / denom;
    } else {
        t = (C > 1e-7f) ? E / C : 0.0f;
    }
    t = glm::clamp(t, 0.0f, 1.0f);
    s = std::max(0.0f, glm::dot(u, a + v * t - rayOrigin) /
                           std::max(1e-7f, A));
    axisParam = t * len;
    return glm::length((rayOrigin + u * s) - (a + v * t));
}

int MapEditor::animationGizmoAxisAtCursor() const
{
    if (!mAnimationOpen || !mAnimationEdit ||
        mGizmoMode == GizmoMode::Select)
        return -1;
    const PhysicalBodyPart* part =
        animationPartByName(animationTargetPlayer(), editingAnimationPart());
    if (part == nullptr)
        return -1;
    glm::vec3 rayOrigin(0.0f);
    glm::vec3 rayDir(0.0f);
    if (!rayFromCursor(rayOrigin, rayDir))
        return -1;
    rayDir = glm::normalize(rayDir);
    const glm::vec3 origin = glm::vec3(part->worldTransform[3]);
    const glm::mat3 rotation(part->worldTransform);
    const EntityVisibility::GizmoScaleSettings& gizmoScale =
        EntityVisibility::mapGizmoScale();
    const float handleLength = EntityVisibility::gizmoWorldLength(
        gizmoScale, glm::length(origin - THE_CAMERA.pos), THE_CAMERA.fov,
        static_cast<float>(gRenderer ? gRenderer->sceneHeight : 1080));
    const float depth = std::max(0.1f,
        glm::length(origin - THE_CAMERA.pos));
    const float worldPerPixel = 2.0f * depth *
        std::tan(glm::radians(std::max(1.0f, THE_CAMERA.fov)) * 0.5f) /
        std::max(1.0f, (float)(gRenderer ? gRenderer->sceneHeight : 1080));
    const float pickRadius = std::max(0.02f,
        std::max(4.0f, gizmoScale.pickPx) * worldPerPixel);
    int bestAxis = -1;
    float bestDistance = pickRadius;
    for (int axis = 0; axis < 3; ++axis) {
        glm::vec3 direction = rotation[axis];
        const float len = glm::length(direction);
        if (len < 1e-5f)
            continue;
        direction /= len;
        float param = 0.0f;
        const float distance = raySegmentDistance(
            rayOrigin, rayDir, origin, origin + direction * handleLength,
            param);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestAxis = axis;
        }
    }
    return bestAxis;
}

bool MapEditor::beginAnimationGizmo()
{
    if (!mAnimationOpen || !mAnimationEdit ||
        mGizmoMode == GizmoMode::Select)
        return false;
    const int axis = animationGizmoAxisAtCursor();
    if (axis < 0)
        return false;
    const std::string partName = editingAnimationPart();
    const PhysicalBodyPart* part =
        animationPartByName(animationTargetPlayer(), partName);
    if (part == nullptr || editingAnimationClip() == nullptr)
        return false;

    AnimationEditState& state = *mAnimationEdit;
    if (!state.autoKey) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "anim.editor.key.rejected",
            animationTargetPlayer() ? animationTargetPlayer()->username
                                    : std::string("map-editor"),
            "viewport gizmo rejected while auto-key is off", 0,
            nlohmann::json{{"reason", "auto_key_off"},
                           {"clip", mAnimationClip},
                           {"part", partName},
                           {"tick", editingAnimationTick()},
                           {"mode", static_cast<int>(mGizmoMode)}},
            __FILE__, __LINE__, __FUNCTION__);
        notify("auto-key off: press Key to create a frame");
        return false;
    }
    const int tick = editingAnimationTick();
    pushAnimationUndo();
    ensureAnimationKeyAtTick();
    AnimOverrideTrack& track = state.draft.tracks[partName];
    state.gizmoStartEuler = glm::vec3(0.0f);
    state.gizmoStartTranslation = glm::vec3(0.0f);
    state.gizmoStartScale = glm::vec3(1.0f);
    for (const AnimOverrideKey& key : track.rotation)
        if (key.tick == tick)
            state.gizmoStartEuler =
                AnimRotation::eulerXyzDegreesFromQuat(key.rotation);
    for (const AnimOverrideKey& key : track.translation)
        if (key.tick == tick)
            state.gizmoStartTranslation = key.translation;
    for (const AnimOverrideKey& key : track.scale)
        if (key.tick == tick)
            state.gizmoStartScale = key.scale;

    const glm::mat3 rotation(part->worldTransform);
    glm::vec3 axisWorld = rotation[axis];
    const float axisLength = glm::length(axisWorld);
    if (axisLength < 1e-5f) {
        if (!state.undo.empty())
            state.undo.pop_back();
        return false;
    }
    state.gizmoAxisWorld = axisWorld / axisLength;
    state.gizmoStartCursor = cursorScreen(nullptr, mMouseX, mMouseY);

    glm::vec3 rayOrigin(0.0f);
    glm::vec3 rayDir(0.0f);
    if (!rayFromCursor(rayOrigin, rayDir)) {
        if (!state.undo.empty())
            state.undo.pop_back();
        return false;
    }
    const glm::vec3 origin = glm::vec3(part->worldTransform[3]);
    float param = 0.0f;
    raySegmentDistance(rayOrigin, glm::normalize(rayDir), origin,
                       origin + state.gizmoAxisWorld, param);
    state.gizmoStartPoint = origin + state.gizmoAxisWorld * param;

    state.gizmoAxis = axis;
    state.gizmoDragging = true;
    state.gizmoMoved = false;
    return true;
}

void MapEditor::updateAnimationGizmo()
{
    if (!mAnimationEdit || !mAnimationEdit->gizmoDragging)
        return;
    AnimationEditState& state = *mAnimationEdit;
    const std::string partName = editingAnimationPart();
    const PhysicalBodyPart* part =
        animationPartByName(animationTargetPlayer(), partName);
    const AnimClip* clip = editingAnimationClip();
    if (part == nullptr || clip == nullptr) {
        endAnimationGizmo(false);
        return;
    }
    const int tick = editingAnimationTick();
    auto trackIt = state.draft.tracks.find(partName);
    if (trackIt == state.draft.tracks.end())
        return;
    AnimOverrideTrack& track = trackIt->second;

    auto keyAt = [tick](std::vector<AnimOverrideKey>& keys) -> AnimOverrideKey* {
        for (AnimOverrideKey& key : keys)
            if (key.tick == tick)
                return &key;
        return nullptr;
    };

    if (mGizmoMode == GizmoMode::Move) {
        glm::vec3 rayOrigin(0.0f);
        glm::vec3 rayDir(0.0f);
        if (!rayFromCursor(rayOrigin, rayDir))
            return;
        const glm::vec3 origin = glm::vec3(part->worldTransform[3]);
        float param = 0.0f;
        raySegmentDistance(rayOrigin, glm::normalize(rayDir), origin,
                           origin + state.gizmoAxisWorld, param);
        const glm::vec3 now = origin + state.gizmoAxisWorld * param;
        const glm::vec3 worldDelta = now - state.gizmoStartPoint;
        const glm::mat3 rotation(part->worldTransform);
        glm::vec3 localDelta = worldDelta;
        const float determinant = glm::determinant(rotation);
        if (std::fabs(determinant) > 1e-8f)
            localDelta = glm::inverse(rotation) * worldDelta;
        AnimOverrideKey* key = keyAt(track.translation);
        if (key == nullptr)
            return;
        key->translation = state.gizmoStartTranslation + localDelta;
        state.gizmoMoved = true;
    } else if (mGizmoMode == GizmoMode::Scale) {
        const glm::vec2 cursor = cursorScreen(nullptr, mMouseX, mMouseY);
        const float delta = (state.gizmoStartCursor.y - cursor.y) * 0.01f;
        AnimOverrideKey* key = keyAt(track.scale);
        if (key == nullptr)
            return;
        key->scale = state.gizmoStartScale;
        key->scale[state.gizmoAxis] =
            std::max(0.01f, key->scale[state.gizmoAxis] + delta);
        state.gizmoMoved = true;
    } else if (mGizmoMode == GizmoMode::Rotate) {
        const glm::vec2 cursor = cursorScreen(nullptr, mMouseX, mMouseY);
        const float deltaDegrees =
            (cursor.x - state.gizmoStartCursor.x) * 0.5f;
        AnimOverrideKey* key = keyAt(track.rotation);
        if (key == nullptr)
            return;
        glm::vec3 euler = state.gizmoStartEuler;
        euler[state.gizmoAxis] += deltaDegrees;
        key->rotation = AnimRotation::eulerXyzDegreesToQuat(euler);
        state.gizmoMoved = true;
    }

    if (state.gizmoMoved)
        state.dirty = true;
}

void MapEditor::endAnimationGizmo(bool commit)
{
    if (!mAnimationEdit || !mAnimationEdit->gizmoDragging)
        return;
    AnimationEditState& state = *mAnimationEdit;
    if (!commit) {
        if (!state.undo.empty()) {
            state.draft = state.undo.back();
            state.undo.pop_back();
        }
    } else if (!state.gizmoMoved) {
        if (!state.undo.empty())
            state.undo.pop_back();
    } else {
        state.dirty = true;
        state.status = std::string(mGizmoMode == GizmoMode::Move ? "moved " :
            mGizmoMode == GizmoMode::Scale ? "scaled " : "rotated ") +
            editingAnimationPart() + " @ " + std::to_string(editingAnimationTick());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "anim.editor.mode", animationTargetPlayer()->username,
            "animation part gizmo gesture committed", 0,
            {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
             {"part", editingAnimationPart()},
             {"tick", editingAnimationTick()},
             {"mode", mGizmoMode == GizmoMode::Move ? "move" :
                      mGizmoMode == GizmoMode::Scale ? "scale" : "rotate"},
             {"axis", state.gizmoAxis}, {"dirty", state.dirty}});
        notify(state.status);
    }
    state.gizmoDragging = false;
    state.gizmoAxis = -1;
    state.gizmoMoved = false;
}

static void drawEditorDesignText(const char* text, float x, float y, float scale,
                                 glm::vec4 color)
{
    auto& cs = GuiCoordinateSystem::instance();
    uiDrawText(text, cs.designToScreenX(x), cs.designToScreenY(y), scale, color);
}

void MapEditor::renderAnimationEditSection(GLFWwindow* window, float x,
                                           float& y, float w)
{
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    AnimationEditState& state = *mAnimationEdit;
    const bool hasClip = editingAnimationClip() != nullptr;
    if (!state.loaded && hasClip)
        refreshAnimationDraft();

    const glm::vec4 text{0.92f, 0.95f, 1.0f, 1.0f};
    const glm::vec4 dim{0.62f, 0.70f, 0.82f, 1.0f};
    const glm::vec4 accent{0.18f, 0.38f, 0.55f, 0.95f};
    const glm::vec4 active{0.22f, 0.52f, 0.34f, 0.95f};
    char line[512];

    y += 4.0f;
    drawEditorDesignText("EDIT CLIP", x, y, 0.25f, text);
    y += 22.0f;
    const std::string part = editingAnimationPart();
    const int tick = editingAnimationTick();
    std::snprintf(line, sizeof(line), "part %s   tick %d   %s",
                  part.empty() ? "-" : part.c_str(), tick,
                  state.dirty ? "UNSAVED" : "saved");
    drawEditorDesignText(line, x, y, 0.23f, state.dirty ? glm::vec4{1.0f, 0.78f, 0.35f, 1.0f}
                                             : dim);
    y += 26.0f;

    // Slice 10 timeline ruler: one row showing key ticks and the playhead for
    // the selected part, bounded to the current clip duration.
    {
        const int duration = std::max(1, animationClipDurationTicks(mAnimationClip));
        GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
        const UIRect bar = cs.designToScreen({x, y, w, 24.0f});
        uiDrawRect(bar, {0.07f, 0.09f, 0.13f, 0.96f}, "anim-timeline-ruler");
        uiDrawRectOutline(bar, {0.30f, 0.48f, 0.62f, 0.85f},
                          "anim-timeline-ruler-outline");
        std::vector<int> keyTicks;
        auto addTicks = [&](const std::vector<AnimOverrideKey>& keys) {
            for (const AnimOverrideKey& key : keys)
                if (std::find(keyTicks.begin(), keyTicks.end(), key.tick) ==
                    keyTicks.end())
                    keyTicks.push_back(key.tick);
        };
        if (state.draft.tracks.find(part) != state.draft.tracks.end()) {
            const AnimOverrideTrack& track = state.draft.tracks.at(part);
            addTicks(track.rotation);
            addTicks(track.translation);
            addTicks(track.scale);
        }
        std::sort(keyTicks.begin(), keyTicks.end());
        const float span = std::max(1.0f, static_cast<float>(duration - 1));
        for (int keyTick : keyTicks) {
            const float kx = x + std::clamp(static_cast<float>(keyTick) / span,
                                            0.0f, 1.0f) * (w - 6.0f);
            const UIRect marker = cs.designToScreen({kx, y + 3.0f, 5.0f, 18.0f});
            const bool isSelected = state.selectedKeyTick == keyTick;
            uiDrawRect(marker, isSelected
                           ? glm::vec4{0.35f, 1.0f, 0.55f, 1.0f}
                           : (keyTick == tick
                                  ? glm::vec4{1.0f, 0.85f, 0.25f, 1.0f}
                                  : glm::vec4{0.35f, 0.70f, 1.0f, 0.95f}),
                       "anim-timeline-key");
        }
        for (const AnimTimelineMarker& marker : state.draft.markers) {
            const float mx = x + std::clamp(
                static_cast<float>(marker.tick) / span, 0.0f, 1.0f) * (w - 2.0f);
            uiDrawRect(cs.designToScreen({mx, y, 2.0f, 7.0f}),
                       marker.name == state.selectedMarker
                           ? glm::vec4{1.0f, 0.45f, 0.95f, 1.0f}
                           : glm::vec4{1.0f, 0.62f, 0.18f, 1.0f},
                       "anim-timeline-marker");
            drawEditorDesignText(marker.name.c_str(), mx + 2.0f, y + 15.0f,
                                 0.12f, {1.0f, 0.78f, 0.45f, 0.95f});
        }
        const float px = x + std::clamp(static_cast<float>(tick) / span,
                                        0.0f, 1.0f) * (w - 2.0f);
        uiDrawRect(cs.designToScreen({px, y, 2.0f, 24.0f}),
                   {1.0f, 1.0f, 1.0f, 1.0f}, "anim-timeline-playhead");
        std::snprintf(line, sizeof(line), "0 .. %d   tick %d",
                      std::max(0, duration - 1), tick);
        drawEditorDesignText(line, x + 4.0f, y + 6.0f, 0.17f,
                             {0.75f, 0.82f, 0.92f, 1.0f});

        // R-ANIM-EDITOR-TIMELINE-01: direct playhead scrub and key drag.
        UiInputOwnership::instance().registerRegion(
            "map-editor-anim-timeline", bar);
        double rawX = 0.0, rawY = 0.0;
        InputRouter::cursorPos(window, &rawX, &rawY);
        double cursorX = rawX, cursorY = rawY;
        cs.cursorWindowToScreen(rawX, rawY, cursorX, cursorY);
        const float curX = static_cast<float>(cursorX);
        const float curY = static_cast<float>(cursorY);
        const bool inBar = curX >= bar.x && curX <= bar.x + bar.w &&
                           curY >= bar.y && curY <= bar.y + bar.h;
        const bool leftDown = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
        static bool sTimelineLeftWasDown = false;
        const bool pressEdge = leftDown && !sTimelineLeftWasDown;
        const int maxTick = std::max(0, duration - 1);
        auto tickAtCursor = [&]() {
            const float u = std::clamp((curX - bar.x) /
                                       std::max(1.0f, bar.w), 0.0f, 1.0f);
            return std::clamp(static_cast<int>(
                std::lround(u * static_cast<float>(maxTick))), 0, maxTick);
        };
        auto markerScreenX = [&](int keyTick) {
            const float kx = x + std::clamp(static_cast<float>(keyTick) / span,
                                            0.0f, 1.0f) * (w - 6.0f);
            return cs.designToScreenX(kx + 2.5f);
        };
        if (pressEdge && inBar) {
            int nearestKey = -1;
            float bestDistance = 9.0f;
            for (int keyTick : keyTicks) {
                const float distance = std::fabs(curX - markerScreenX(keyTick));
                if (distance <= bestDistance) {
                    bestDistance = distance;
                    nearestKey = keyTick;
                }
            }
            int nearestMarker = -1;
            float bestMarker = 7.0f;
            for (const AnimTimelineMarker& marker : state.draft.markers) {
                const float mx = cs.designToScreenX(x + std::clamp(
                    static_cast<float>(marker.tick) / span, 0.0f, 1.0f) *
                    (w - 2.0f));
                const float distance = std::fabs(curX - mx);
                if (distance <= bestMarker) {
                    bestMarker = distance;
                    nearestMarker = marker.tick;
                }
                if (distance <= bestMarker) state.selectedMarker = marker.name;
            }
            state.transportPaused = true;
            mAnimationPlaying = false;
            if (nearestMarker >= 0 && (nearestKey < 0 || bestMarker < bestDistance)) {
                state.timelineDraggingKey = false;
                state.timelineScrubbing = true;
                state.selectedKeyTick = -1;
                mAnimationScrubTick = static_cast<float>(nearestMarker);
                scrubAnimationClip(nearestMarker);
            } else if (nearestKey >= 0) {
                state.selectedKeyTick = nearestKey;
                state.timelineDraggingKey = true;
                state.timelineKeyModified = false;
                state.timelineDragKeyTick = nearestKey;
                state.timelineDragStartTick = nearestKey;
                state.timelineScrubbing = false;
                mAnimationScrubTick = static_cast<float>(nearestKey);
                scrubAnimationClip(nearestKey);
            } else {
                state.selectedKeyTick = -1;
                state.timelineScrubbing = true;
                state.timelineDraggingKey = false;
                const int newTick = tickAtCursor();
                mAnimationScrubTick = static_cast<float>(newTick);
                scrubAnimationClip(newTick);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.editor.timeline.scrub",
                    animationTargetPlayer() ? animationTargetPlayer()->username
                                            : std::string("map-editor"),
                    "timeline playhead clicked", 0,
                    nlohmann::json{{"clip", mAnimationClip},
                                   {"part", part},
                                   {"tick", newTick},
                                   {"duration_ticks", duration},
                                   {"phase", "press"},
                                   {"source", "timeline"}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        if (state.timelineDraggingKey && leftDown) {
            const int target = tickAtCursor();
            if (target != state.timelineDragKeyTick) {
                if (!state.timelineKeyModified) {
                    pushAnimationUndo();
                    state.timelineKeyModified = true;
                }
                const int oldTick = state.timelineDragKeyTick;
                auto trackIt = state.draft.tracks.find(part);
                if (trackIt != state.draft.tracks.end()) {
                    auto moveChannel = [&](std::vector<AnimOverrideKey>& keys) {
                        auto old = std::find_if(keys.begin(), keys.end(),
                            [oldTick](const AnimOverrideKey& key) {
                                return key.tick == oldTick;
                            });
                        if (old == keys.end()) return;
                        AnimOverrideKey moved = *old;
                        moved.tick = target;
                        keys.erase(old);
                        auto existing = std::find_if(keys.begin(), keys.end(),
                            [target](const AnimOverrideKey& key) {
                                return key.tick == target;
                            });
                        if (existing != keys.end()) *existing = moved;
                        else keys.push_back(moved);
                        std::stable_sort(keys.begin(), keys.end(),
                            [](const AnimOverrideKey& a,
                               const AnimOverrideKey& b) {
                                return a.tick < b.tick;
                            });
                    };
                    moveChannel(trackIt->second.rotation);
                    moveChannel(trackIt->second.translation);
                    moveChannel(trackIt->second.scale);
                    state.timelineDragKeyTick = target;
                    state.dirty = true;
                    state.status = "drag key " + part + " @ " +
                                   std::to_string(target);
                    mAnimationScrubTick = static_cast<float>(target);
                    scrubAnimationClip(target);
                }
            }
        }
        if (state.timelineScrubbing && leftDown) {
            const int newTick = tickAtCursor();
            if (newTick != static_cast<int>(
                               std::lround(mAnimationScrubTick))) {
                mAnimationScrubTick = static_cast<float>(newTick);
                scrubAnimationClip(newTick);
            }
        }
        if (!leftDown &&
            (state.timelineDraggingKey || state.timelineScrubbing)) {
            const std::string actor = animationTargetPlayer()
                ? animationTargetPlayer()->username : std::string("map-editor");
            if (state.timelineDraggingKey && state.timelineKeyModified) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.editor.key.moved", actor,
                    "timeline key marker dragged", 0,
                    nlohmann::json{{"actor", actor}, {"clip", mAnimationClip},
                                   {"part", part},
                                   {"from_tick", state.timelineDragStartTick},
                                   {"tick", state.timelineDragKeyTick},
                                   {"channels", 3}, {"dirty", state.dirty},
                                   {"source", "timeline"}},
                    __FILE__, __LINE__, __FUNCTION__);
                notify(state.status);
            } else if (state.timelineScrubbing) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.editor.timeline.scrub", actor,
                    "timeline playhead drag completed", 0,
                    nlohmann::json{{"actor", actor}, {"clip", mAnimationClip},
                                   {"part", part},
                                   {"tick", static_cast<int>(
                                       std::lround(mAnimationScrubTick))},
                                   {"duration_ticks", duration},
                                   {"phase", "release"},
                                   {"source", "timeline"}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            state.timelineDraggingKey = false;
            state.timelineScrubbing = false;
            state.timelineKeyModified = false;
            state.timelineDragKeyTick = -1;
            state.timelineDragStartTick = -1;
        }
        sTimelineLeftWasDown = leftDown;
        y += 32.0f;

        // Animation curve/keyframe editor: one sampled channel curve for the
        // selected part, bounded to the clip duration, with clickable channel
        // and axis controls. Uses the same draft sampler as the live preview.
        {
            GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
            struct CurveChannel {
                const char* key;
                const char* label;
            };
            static const CurveChannel channels[3] = {
                {"rot", "ROT"}, {"move", "POS"}, {"scl", "SCL"}};
            static const char* axes[3] = {"X", "Y", "Z"};
            for (int c = 0; c < 3; ++c) {
                char id[48];
                std::snprintf(id, sizeof(id), "map-editor-anim-curve-%s",
                              channels[c].key);
                const bool selected = AnimationCurveUi::channel() == c;
                if (uiButton(window, channels[c].label,
                             {x + c * ((w * 0.5f) / 3.0f), y, (w * 0.5f) / 3.0f - 3.0f, 22.0f},
                             selected ? active : accent, id, nullptr, nullptr,
                             nullptr, nullptr, 0.18f).clicked) {
                    AnimationCurveUi::channel() = c;
                }
            }
            for (int a = 0; a < 3; ++a) {
                char id[48];
                std::snprintf(id, sizeof(id), "map-editor-anim-curve-%s", axes[a]);
                const bool selected = AnimationCurveUi::axis() == a;
                if (uiButton(window, axes[a],
                             {x + w * 0.5f + 3.0f + a * ((w * 0.5f) / 3.0f), y,
                              (w * 0.5f) / 3.0f - 3.0f, 22.0f},
                             selected ? active : accent, id, nullptr, nullptr,
                             nullptr, nullptr, 0.18f).clicked) {
                    AnimationCurveUi::axis() = a;
                }
            }
            y += 28.0f;
            const float curveH = 64.0f;
            const UIRect curveScreen = cs.designToScreen({x, y, w, curveH});
            uiDrawRect(curveScreen, {0.045f, 0.06f, 0.09f, 0.96f},
                       "anim-curve-strip");
            uiDrawRectOutline(curveScreen, {0.26f, 0.43f, 0.60f, 0.85f},
                              "anim-curve-strip-outline");
            uiDrawRect(cs.designToScreen({x, y + curveH * 0.5f, w, 1.0f}),
                       {0.22f, 0.32f, 0.44f, 0.7f}, "anim-curve-midline");

            const int curveChannel = std::clamp(AnimationCurveUi::channel(), 0, 2);
            const AnimClip* curveClip = editingAnimationClip();
            const int curveAxis = std::clamp(AnimationCurveUi::axis(), 0, 2);
            const int curveDuration = std::max(1, duration);
            const int sampleCount = 48;
            std::vector<float> samples(static_cast<size_t>(sampleCount + 1), 0.0f);
            std::vector<int> keyTickSamples;
            std::vector<AnimOverrideKey> curveKeys;
            const AnimOverrideTrack* partTrack =
                state.draft.tracks.find(part) != state.draft.tracks.end()
                    ? &state.draft.tracks.at(part) : nullptr;
            if (partTrack) {
                const auto& channelKeys = curveChannel == 0
                    ? partTrack->rotation
                    : (curveChannel == 1 ? partTrack->translation
                                         : partTrack->scale);
                for (const AnimOverrideKey& key : channelKeys) {
                    if (std::find(keyTickSamples.begin(), keyTickSamples.end(),
                                  key.tick) == keyTickSamples.end())
                        keyTickSamples.push_back(key.tick);
                    curveKeys.push_back(key);
                }
            }
            float sampleMin = 1.0e30f, sampleMax = -1.0e30f;
            for (int s = 0; s <= sampleCount; ++s) {
                const float u = static_cast<float>(s) /
                                static_cast<float>(sampleCount);
                const int sampleTick = std::clamp(
                    static_cast<int>(std::lround(
                        u * static_cast<float>(std::max(0, curveDuration - 1)))),
                    0, std::max(0, curveDuration - 1));
                AnimSampling::Sample curveBase;
                if (curveClip != nullptr && !part.empty())
                    AnimationOverrideRegistry::captureBasePart(
                        *curveClip, part, static_cast<float>(sampleTick), curveBase);
                AnimSampling::OverlayResult curveValue;
                curveValue.translation = curveBase.translation;
                curveValue.rotation =
                    AnimRotation::eulerXyzDegreesFromQuat(curveBase.rotation);
                curveValue.scale = curveBase.scale;
                AnimationOverrideRegistry::applyToPart(
                    state.draft, part, static_cast<float>(sampleTick),
                    curveClip ? curveClip->durationTicks : 60,
                    curveClip ? curveClip->loop : true, curveValue);
                const float channelValue =
                    curveChannel == 0
                        ? curveValue.rotation[curveAxis]
                        : (curveChannel == 1
                               ? curveValue.translation[curveAxis]
                               : curveValue.scale[curveAxis]);
                samples[static_cast<size_t>(s)] = channelValue;
                sampleMin = std::min(sampleMin, channelValue);
                sampleMax = std::max(sampleMax, channelValue);
            }
            if (sampleMax - sampleMin < 1.0e-4f) {
                sampleMin -= 1.0f;
                sampleMax += 1.0f;
            } else {
                const float pad = (sampleMax - sampleMin) * 0.12f;
                sampleMin -= pad;
                sampleMax += pad;
            }
            const float innerX = x + 6.0f;
            const float innerW = w - 12.0f;
            const float innerTop = y + 4.0f;
            const float innerH = curveH - 8.0f;
            auto samplePoint = [&](int s) {
                const float u = static_cast<float>(s) /
                                static_cast<float>(sampleCount);
                const float v = (samples[static_cast<size_t>(s)] - sampleMin) /
                                (sampleMax - sampleMin);
                return glm::vec2(innerX + u * innerW,
                                 innerTop + (1.0f - v) * innerH);
            };
            for (int s = 1; s <= sampleCount; ++s) {
                const glm::vec2 a = samplePoint(s - 1);
                const glm::vec2 b = samplePoint(s);
                // Overlapping short vertical spans make a continuous polyline
                // at every framebuffer scale (uiDrawRect has no line primitive).
                constexpr int substeps = 6;
                for (int k = 1; k <= substeps; ++k) {
                    const float t = static_cast<float>(k) /
                                    static_cast<float>(substeps);
                    const glm::vec2 prev = glm::mix(a, b, (k - 1.0f) / substeps);
                    const glm::vec2 cur = glm::mix(a, b, t);
                    const float minY = std::min(prev.y, cur.y);
                    const float maxY = std::max(prev.y, cur.y);
                    uiDrawRect(cs.designToScreen({cur.x - 1.5f, minY, 3.0f,
                                                  std::max(3.0f, maxY - minY)}),
                               {0.30f, 0.92f, 0.72f, 0.96f}, "anim-curve-line");
                }
            }
            for (int keyTick : keyTickSamples) {
                const float u = static_cast<float>(keyTick) /
                                static_cast<float>(std::max(1, curveDuration - 1));
                const float keyX = innerX + std::clamp(u, 0.0f, 1.0f) * innerW;
                uiDrawRect(cs.designToScreen({keyX - 2.5f, y + 2.0f, 5.0f, 5.0f}),
                           keyTick == tick
                               ? glm::vec4{1.0f, 0.86f, 0.25f, 1.0f}
                               : glm::vec4{0.42f, 0.70f, 1.0f, 1.0f},
                           "anim-curve-key");
            }
            const float playU = static_cast<float>(tick) /
                                static_cast<float>(std::max(1, curveDuration - 1));
            const float playX = innerX + std::clamp(playU, 0.0f, 1.0f) * innerW;
            uiDrawRect(cs.designToScreen({playX, y, 2.0f, curveH}),
                       {1.0f, 1.0f, 1.0f, 0.95f}, "anim-curve-playhead");
            std::snprintf(line, sizeof(line), "curve %s %s  %.2f..%.2f  keys %zu",
                          channels[curveChannel].label, axes[curveAxis],
                          sampleMin, sampleMax, curveKeys.size());
            drawEditorDesignText(line, x + 8.0f, y + 4.0f, 0.17f,
                                 {0.86f, 0.92f, 1.0f, 1.0f});
            UiInputOwnership::instance().registerRegion(
                "map-editor-anim-curve-strip", curveScreen);
            y += curveH + 8.0f;
        }

        // R-ANIM-EDITOR-TIMELINE-01: marker add/delete buttons at the playhead.
        const float markerButtonW = (w - 6.0f) / 2.0f;
        if (uiButton(window, "Marker +", {x, y, markerButtonW, 24.0f}, accent,
                     "map-editor-anim-marker-add", nullptr, nullptr, nullptr,
                     nullptr, 0.20f).clicked) {
            int suffix = 1;
            char candidate[32];
            for (;;) {
                std::snprintf(candidate, sizeof(candidate), "marker_%d", suffix++);
                bool exists = false;
                for (const AnimTimelineMarker& m : state.draft.markers)
                    if (m.name == candidate) exists = true;
                if (!exists) break;
            }
            animationAddMarker(candidate, editingAnimationTick());
        }
        if (uiButton(window, "Marker -", {x + markerButtonW + 6.0f, y,
                                          markerButtonW, 24.0f}, accent,
                     "map-editor-anim-marker-delete", nullptr, nullptr, nullptr,
                     nullptr, 0.20f).clicked) {
            if (!state.selectedMarker.empty())
                animationDeleteMarker(state.selectedMarker);
        }
        y += 32.0f;
    }

    const float bw = (w - 18.0f) / 4.0f;
    if (uiButton(window, "< part", {x, y, bw, 28.0f}, accent,
                 "map-editor-anim-part-prev", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        state.partIndex = (state.partIndex + (int)animationPartNames().size() - 1) %
            (int)animationPartNames().size();
    }
    if (uiButton(window, "part >", {x + bw + 6.0f, y, bw, 28.0f}, accent,
                 "map-editor-anim-part-next", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        cycleAnimationPart();
    }
    static const char* interpNames[] = {
        "linear", "smooth", "ease in", "ease out", "in/out", "step"};
    std::snprintf(line, sizeof(line), "interp %s",
                  interpNames[std::clamp(state.newKeyInterp, 0, 5)]);
    if (uiButton(window, line, {x + (bw + 6.0f) * 2.0f, y, bw * 2.0f + 6.0f, 28.0f},
                 accent, "map-editor-anim-interp", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        cycleAnimationInterp();
    }
    y += 36.0f;

    if (uiButton(window, "Key", {x, y, bw, 28.0f}, active,
                 "map-editor-anim-key", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        keyAnimationPart();
    }
    if (uiButton(window, "Delete key", {x + bw + 6.0f, y, bw, 28.0f}, accent,
                 "map-editor-anim-key-delete", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        deleteAnimationKey();
    }
    if (uiButton(window, "Undo", {x + (bw + 6.0f) * 2.0f, y, bw, 28.0f}, accent,
                 "map-editor-anim-undo", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        undoAnimationEdit();
    }
    if (uiButton(window, "Redo", {x + (bw + 6.0f) * 3.0f, y, bw, 28.0f}, accent,
                 "map-editor-anim-redo", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        redoAnimationEdit();
    }
    y += 36.0f;
    if (uiButton(window, "Dense keys (one per tick)",
                 {x, y, w, 26.0f}, accent, "map-editor-anim-dense",
                 nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
        animationDenseKeys();
    }
    y += 34.0f;
    const float halfW = (w - 6.0f) / 2.0f;
    if (uiButton(window, "Save override", {x, y, halfW, 28.0f}, active,
                 "map-editor-anim-save", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        saveAnimationOverride();
    }
    if (uiButton(window, "Reload", {x + halfW + 6.0f, y, halfW, 28.0f}, accent,
                 "map-editor-anim-reload", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        reloadAnimationOverride();
    }
    y += 36.0f;

    // Current value display: base sample plus any override channels.
    AnimSampling::Sample base;
    const AnimClip* clip = editingAnimationClip();
    if (clip != nullptr && !part.empty())
        AnimationOverrideRegistry::captureBasePart(*clip, part, (float)tick, base);
    AnimSampling::OverlayResult value;
    value.translation = base.translation;
    value.rotation = AnimRotation::eulerXyzDegreesFromQuat(base.rotation);
    value.scale = base.scale;
    AnimationOverrideRegistry::applyToPart(
        state.draft, part, (float)tick,
        clip ? clip->durationTicks : 60, clip ? clip->loop : true, value);
    std::snprintf(line, sizeof(line),
                  "rot %.1f %.1f %.1f   pos %.2f %.2f %.2f   scl %.2f %.2f %.2f",
                  value.rotation.x, value.rotation.y, value.rotation.z,
                  value.translation.x, value.translation.y, value.translation.z,
                  value.scale.x, value.scale.y, value.scale.z);
    drawEditorDesignText(line, x, y, 0.21f, dim);
    y += 22.0f;

    // Per-axis nudge rows: rotation is degrees, translation metres, scale units.
    struct NudgeRow {
        const char* label;
        int channel;
        float step;
        const char* idPrefix;
    };
    const NudgeRow rows[3] = {
        {"rotate", 0, 2.0f, "r"},
        {"move", 1, 0.01f, "t"},
        {"scale", 2, 0.05f, "s"},
    };
    for (const NudgeRow& row : rows) {        std::snprintf(line, sizeof(line), "%s", row.label);
        drawEditorDesignText(line, x, y, 0.20f, dim);
        float bx = x + 56.0f;
        const float usable = w - 56.0f;
        const float nbw = (usable - 10.0f) / 6.0f;
        for (int axis = 0; axis < 3; ++axis) {
            char id[48];
            std::snprintf(id, sizeof(id), "map-editor-anim-nudge-%s%d-",
                          row.idPrefix, axis);
            char label[16];
            std::snprintf(label, sizeof(label), "%c -", "XYZ"[axis]);
            if (uiButton(window, label, {bx, y, nbw, 24.0f}, accent, id,
                         nullptr, nullptr, nullptr, nullptr, 0.18f).clicked) {
                nudgeAnimationChannel(row.channel, axis, -row.step);
            }
            std::snprintf(id, sizeof(id), "map-editor-anim-nudge-%s%d+",
                          row.idPrefix, axis);
            std::snprintf(label, sizeof(label), "%c +", "XYZ"[axis]);
            if (uiButton(window, label, {bx + nbw + 2.0f, y, nbw, 24.0f},
                         accent, id, nullptr, nullptr, nullptr, nullptr,
                         0.18f).clicked) {
                nudgeAnimationChannel(row.channel, axis, row.step);
            }
            bx += nbw * 2.0f + 2.0f;
        }
        y += 28.0f;
    }

    if (!state.status.empty())
        drawEditorDesignText(state.status.c_str(), x, y, 0.20f, text);
    y += 24.0f;

    renderProceduralSection(window, x, y, w);
}

void MapEditor::renderProceduralSection(GLFWwindow* window, float x,
                                        float& y, float w)
{
    if (!mAnimationEdit)
        return;
    AnimationEditState& state = *mAnimationEdit;
    const glm::vec4 text{0.92f, 0.95f, 1.0f, 1.0f};
    const glm::vec4 dim{0.62f, 0.70f, 0.82f, 1.0f};
    const glm::vec4 accent{0.18f, 0.38f, 0.55f, 0.95f};
    const glm::vec4 active{0.22f, 0.52f, 0.34f, 0.95f};
    char line[256];

    y += 10.0f;
    drawEditorDesignText("PROCEDURAL / IK", x, y, 0.25f, text);
    if (uiButton(window, state.procOpen ? "Hide" : "Open",
                 {x + w - 74.0f, y - 3.0f, 74.0f, 24.0f}, accent,
                 "map-editor-proc-toggle", nullptr, nullptr, nullptr, nullptr,
                 0.22f).clicked) {
        state.procOpen = !state.procOpen;
    }
    y += 28.0f;
    if (!state.procOpen)
        return;
    if (animationTargetPlayer() == nullptr) {
        drawEditorDesignText("needs a local player", x, y, 0.22f, dim);
        y += 24.0f;
        return;
    }

    AnimationProceduralConfig& config = AnimationProceduralConfig::instance();
    const std::string avatar = animationTargetPlayer()->avatarName();
    if (!state.procLoaded || state.procDraft.avatar != avatar) {
        config.setPreview(nullptr);
        state.procDraft = config.forAvatar(avatar);
        state.procDraft.avatar = avatar;
        config.setPreview(&state.procDraft);
        state.procLoaded = true;
        state.procDirty = false;
    }
    state.procDraft.avatar = avatar;
    auto markDirty = [&]() {
        state.procDirty = true;
        config.setPreview(&state.procDraft);
    };
    auto checkbox = [&](const char* label, bool* value) {
        const bool before = *value;
        uiCheckbox(window, label, {x, y, w * 0.5f, 24.0f}, value);
        if (before != *value)
            markDirty();
        y += 26.0f;
    };
    auto slider = [&](const char* label, float* value, float lo, float hi) {
        if (uiSlider(window, label, {x, y, w, 20.0f}, value, lo, hi))
            markDirty();
        y += 26.0f;
    };

    std::snprintf(line, sizeof(line), "profile %s   %s",
                  avatar.c_str(), state.procDirty ? "UNSAVED" : "saved");
    drawEditorDesignText(line, x, y, 0.21f, state.procDirty
        ? glm::vec4{1.0f, 0.78f, 0.35f, 1.0f} : dim);
    y += 24.0f;

    drawEditorDesignText("feet", x, y, 0.22f, text);
    y += 22.0f;
    checkbox("foot IK", &state.procDraft.footIk.enabled);
    slider("forward bias m", &state.procDraft.footIk.forwardBiasM, 0.0f, 0.3f);
    slider("max behind m", &state.procDraft.footIk.maxBehindM, 0.0f, 0.15f);
    slider("hip limit deg", &state.procDraft.footIk.maxHipAngleDeg, 0.0f, 85.0f);
    slider("response s", &state.procDraft.footIk.responseSeconds, 0.0f, 0.5f);
    slider("ground offset m", &state.procDraft.footIk.groundOffsetM,
           -0.05f, 0.2f);

    drawEditorDesignText("aim", x, y, 0.22f, text);
    y += 22.0f;
    checkbox("aim layer", &state.procDraft.aim.enabled);
    slider("arm weight", &state.procDraft.aim.armWeight, 0.0f, 1.0f);
    slider("head weight", &state.procDraft.aim.headWeight, 0.0f, 1.0f);
    slider("torso yaw", &state.procDraft.aim.torsoYawWeight, 0.0f, 1.0f);
    slider("torso pitch", &state.procDraft.aim.torsoPitchWeight, 0.0f, 1.0f);
    slider("head pitch limit", &state.procDraft.aim.headPitchLimitDeg,
           0.0f, 90.0f);

    drawEditorDesignText("weapon clearance", x, y, 0.22f, text);
    y += 22.0f;
    checkbox("clearance", &state.procDraft.clearance.enabled);
    slider("min clearance m",
           &state.procDraft.clearance.minMuzzleClearanceM, 0.0f, 1.0f);

    drawEditorDesignText("walk gait", x, y, 0.22f, text);
    y += 22.0f;
    checkbox("gait", &state.procDraft.gait.enabled);
    slider("gait weight", &state.procDraft.gait.weight, 0.0f, 1.0f);
    slider("stride m", &state.procDraft.gait.strideLengthM, 0.2f, 2.5f);
    slider("lead m", &state.procDraft.gait.leadM, 0.0f, 0.5f);
    slider("lead frac", &state.procDraft.gait.leadFraction, 0.0f, 0.6f);
    slider("idle lead frac", &state.procDraft.gait.idleLeadFraction, 0.0f, 0.6f);
    slider("reach frac", &state.procDraft.gait.maxReachFraction, 0.35f, 0.8f);
    slider("swing fraction", &state.procDraft.gait.swingFraction, 0.1f, 0.9f);
    slider("lift m", &state.procDraft.gait.liftM, 0.0f, 0.5f);

    // ── Weapon pose (M4) ───────────────────────────────────────────────
    drawEditorDesignText("weapon pose", x, y, 0.22f, text);
    y += 22.0f;
    WeaponPoseCatalog& WeaponPoseCatalog = WeaponPoseCatalog::instance();
    if (!state.weaponPoseLoaded || state.weaponPoseId.empty()) {
        const std::string equipped = animationTargetPlayer()->equippedWeaponId;
        state.weaponPoseId = equipped.empty() ? "revolver" : equipped;
        const WeaponPoseDef* pose =
            WeaponPoseCatalog.forWeapon(state.weaponPoseId);
        state.weaponPoseDraft = pose != nullptr ? *pose : WeaponPoseDef{};
        state.weaponPoseDraft.present = true;
        state.weaponPoseDraft.weapon = state.weaponPoseId;
        WeaponPoseCatalog.setPreview(&state.weaponPoseDraft);
        state.weaponPoseLoaded = true;
    }
    auto poseSlider = [&](const char* label, float* value, float lo,
                          float hi) {
        if (uiSlider(window, label, {x, y, w, 20.0f}, value, lo, hi))
            WeaponPoseCatalog.setPreview(&state.weaponPoseDraft);
        y += 26.0f;
    };
    poseSlider("w offset x", &state.weaponPoseDraft.offset.x, -1.0f, 1.0f);
    poseSlider("w offset y", &state.weaponPoseDraft.offset.y, -1.0f, 1.0f);
    poseSlider("w offset z", &state.weaponPoseDraft.offset.z, -1.0f, 1.0f);
    poseSlider("w rot x", &state.weaponPoseDraft.rotationDegrees.x, -180.0f,
               180.0f);
    poseSlider("w rot y", &state.weaponPoseDraft.rotationDegrees.y, -180.0f,
               180.0f);
    poseSlider("w rot z", &state.weaponPoseDraft.rotationDegrees.z, -180.0f,
               180.0f);
    poseSlider("w scale x", &state.weaponPoseDraft.scale.x, 0.05f, 3.0f);
    poseSlider("w scale y", &state.weaponPoseDraft.scale.y, 0.05f, 3.0f);
    poseSlider("w scale z", &state.weaponPoseDraft.scale.z, 0.05f, 3.0f);
    // ── Per-phase attachment (windup/active/recovery/return) ──────────
    drawEditorDesignText("phase attachment", x, y, 0.22f, text);
    y += 22.0f;
    {
        static const char* phaseNames[4] = {
            "windup", "active", "recovery", "return"};
        const float phaseW = (w - 18.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            char phaseButtonId[48];
            std::snprintf(phaseButtonId, sizeof(phaseButtonId),
                          "map-editor-weapon-phase-%d", i);
            if (uiButton(window, phaseNames[i],
                         {x + i * (phaseW + 6.0f), y, phaseW, 26.0f},
                         state.weaponPosePhase == i ? active : accent,
                         phaseButtonId, nullptr, nullptr, nullptr, nullptr,
                         0.22f).clicked) {
                state.weaponPosePhase = i;
            }
        }
        y += 32.0f;
    }
    {
        WeaponPoseTrack* track = nullptr;
        switch (state.weaponPosePhase) {
        case 1: track = &state.weaponPoseDraft.active; break;
        case 2: track = &state.weaponPoseDraft.recovery; break;
        case 3: track = &state.weaponPoseDraft.returnPose; break;
        default: track = &state.weaponPoseDraft.windup; break;
        }
        if (track != nullptr) {
            track->enabled = true;
            poseSlider("phase offset x", &track->offset.x, -1.0f, 1.0f);
            poseSlider("phase offset y", &track->offset.y, -1.0f, 1.0f);
            poseSlider("phase offset z", &track->offset.z, -1.0f, 1.0f);
            poseSlider("phase rot x", &track->rotationDegrees.x, -180.0f,
                       180.0f);
            poseSlider("phase rot y", &track->rotationDegrees.y, -180.0f,
                       180.0f);
            poseSlider("phase rot z", &track->rotationDegrees.z, -180.0f,
                       180.0f);
            poseSlider("phase scale x", &track->scale.x, 0.05f, 3.0f);
            poseSlider("phase scale y", &track->scale.y, 0.05f, 3.0f);
            poseSlider("phase scale z", &track->scale.z, 0.05f, 3.0f);
        }
    }
    {
        const float halfPoseW = (w - 6.0f) / 2.0f;
        if (uiButton(window, "Save pose", {x, y, halfPoseW, 26.0f}, accent,
                     "map-editor-weapon-pose-save", nullptr, nullptr, nullptr,
                     nullptr, 0.22f).clicked) {
            std::string error;
            if (WeaponPoseCatalog.save(state.weaponPoseDraft, &error)) {
                state.status = "weapon pose saved";
            } else {
                state.status = "weapon pose save failed: " + error;
            }
            notify(state.status);
        }
        if (uiButton(window, "Reload pose",
                     {x + halfPoseW + 6.0f, y, halfPoseW, 26.0f}, accent,
                     "map-editor-weapon-pose-reload", nullptr, nullptr, nullptr,
                     nullptr, 0.22f).clicked) {
            WeaponPoseCatalog.invalidate(state.weaponPoseId);
            const WeaponPoseDef* pose =
                WeaponPoseCatalog.forWeapon(state.weaponPoseId);
            if (pose != nullptr)
                state.weaponPoseDraft = *pose;
            WeaponPoseCatalog.setPreview(&state.weaponPoseDraft);
            state.status = "weapon pose reloaded";
            notify(state.status);
        }
        y += 34.0f;
    }

    // ── Attack timeline (phases + active spheres) ─────────────────────
    if (attackEditorActive()) {
        drawEditorDesignText("attack timeline", x, y, 0.22f, text);
        y += 22.0f;
        std::snprintf(line, sizeof(line), "%s  %s", attackId().c_str(),
                      attackStatus().c_str());
        drawEditorDesignText(line, x, y, 0.21f, dim);
        y += 24.0f;
        auto phaseSlider = [&](const char* label, const char* phase,
                               int value) {
            float v = (float)value;
            if (uiSlider(window, label, {x, y, w, 20.0f}, &v, 0.0f, 60.0f)) {
                attackSetPhase(phase, (int)std::lround(v));
            }
            y += 24.0f;
        };
        phaseSlider("windup ticks", "windup", attackDraft().phases.windup);
        phaseSlider("active ticks", "active", attackDraft().phases.active);
        phaseSlider("recovery ticks", "recovery", attackDraft().phases.recovery);
        phaseSlider("return ticks", "return", attackDraft().phases.returnTicks);

        const auto& spheres = attackDraft().spheres;
        if (spheres.empty()) {
            drawEditorDesignText("no sphere tracks (use attack_sphere_add)",
                       x, y, 0.21f, dim);
            y += 24.0f;
        } else {
            if (mAnimationEdit->attackSphereIndex < 0 ||
                mAnimationEdit->attackSphereIndex >= (int)spheres.size())
                mAnimationEdit->attackSphereIndex = 0;
            const int shown = std::min<int>((int)spheres.size(), 6);
            const float sw = (w - 6.0f * (shown - 1)) / (float)shown;
            for (int i = 0; i < shown; ++i) {
                char id[48];
                std::snprintf(id, sizeof(id), "map-editor-attack-sphere-%d", i);
                if (uiButton(window, spheres[(size_t)i].id.c_str(),
                             {x + i * (sw + 6.0f), y, sw, 24.0f},
                             mAnimationEdit->attackSphereIndex == i ? active
                                                                    : accent,
                             id, nullptr, nullptr, nullptr, nullptr, 0.21f)
                        .clicked) {
                    mAnimationEdit->attackSphereIndex = i;
                }
            }
            y += 32.0f;
            const MimitaAttack::SphereTrack& s =
                spheres[(size_t)mAnimationEdit->attackSphereIndex];
            glm::vec3 center = s.center;
            if (uiSlider(window, "centre x", {x, y, w, 20.0f}, &center.x,
                         -4.0f, 4.0f))
                attackSetSphereCenter(s.id, center);
            y += 24.0f;
            if (uiSlider(window, "centre y", {x, y, w, 20.0f}, &center.y,
                         -4.0f, 4.0f))
                attackSetSphereCenter(s.id, center);
            y += 24.0f;
            if (uiSlider(window, "centre z", {x, y, w, 20.0f}, &center.z,
                         -1.0f, 6.0f))
                attackSetSphereCenter(s.id, center);
            y += 24.0f;
            float radius = s.radius;
            if (uiSlider(window, "radius m", {x, y, w, 20.0f}, &radius,
                         0.05f, 4.0f))
                attackSetSphereRadius(s.id, radius);
            y += 24.0f;
            float aStart = (float)s.activeStart;
            if (uiSlider(window, "active start", {x, y, w, 20.0f}, &aStart,
                         0.0f, (float)std::max(1, attackDraft().phases.active)))
                attackSetSphereWindow(s.id, (int)std::lround(aStart),
                                      s.activeEnd);
            y += 24.0f;
            float aEnd = (float)(s.activeEnd < 0
                                     ? attackDraft().phases.active
                                     : s.activeEnd);
            if (uiSlider(window, "active end", {x, y, w, 20.0f}, &aEnd,
                         0.0f, (float)attackDraft().phases.active))
                attackSetSphereWindow(s.id, s.activeStart,
                                      (int)std::lround(aEnd));
            y += 28.0f;
        }
        const float halfAttack = (w - 6.0f) / 2.0f;
        if (uiButton(window, "Save attack", {x, y, halfAttack, 26.0f}, active,
                     "map-editor-attack-save", nullptr, nullptr, nullptr,
                     nullptr, 0.22f).clicked) {
            attackSave();
        }
        if (uiButton(window, "Reload attack",
                     {x + halfAttack + 6.0f, y, halfAttack, 26.0f}, accent,
                     "map-editor-attack-reload", nullptr, nullptr, nullptr,
                     nullptr, 0.22f).clicked) {
            attackReload();
        }
        y += 34.0f;
    }

    if (uiButton(window, "Unfreeze preview",
                 {x, y, w, 28.0f}, accent, "map-editor-anim-unfreeze",
                 nullptr, nullptr, nullptr, nullptr, 0.23f).clicked) {
        setFreezeWorld(false);
        state.status = "world unfrozen for live preview";
        notify(state.status);
    }
    y += 36.0f;

    const float halfW = (w - 6.0f) / 2.0f;
    if (uiButton(window, "Save proc", {x, y, halfW, 28.0f}, active,
                 "map-editor-proc-save", nullptr, nullptr, nullptr, nullptr,
                 0.23f).clicked) {
        std::string error;
        if (config.save(state.procDraft, &error)) {
            state.procDirty = false;
            config.setPreview(&state.procDraft);
            state.status = "saved " +
                AnimationProceduralConfig::pathFor(avatar);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "editor.proc.save", animationTargetPlayer()->username,
                "procedural/IK profile saved", 0,
                {{"actor", animationTargetPlayer()->username}, {"avatar", avatar},
                 {"path", AnimationProceduralConfig::pathFor(avatar)}});
        } else {
            state.status = "proc save failed: " + error;
        }
        notify(state.status);
    }
    if (uiButton(window, "Reload proc", {x + halfW + 6.0f, y, halfW, 28.0f},
                 accent, "map-editor-proc-reload", nullptr, nullptr, nullptr,
                 nullptr, 0.23f).clicked) {
        config.setPreview(nullptr);
        config.invalidate(avatar);
        state.procDraft = config.forAvatar(avatar);
        state.procDraft.avatar = avatar;
        config.setPreview(&state.procDraft);
        state.procDirty = false;
        state.status = "reloaded procedural profile";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "editor.proc.reload", animationTargetPlayer()->username,
            "procedural/IK profile reloaded", 0,
            {{"actor", animationTargetPlayer()->username}, {"avatar", avatar},
             {"path", AnimationProceduralConfig::pathFor(avatar)}});
        notify(state.status);
    }
    y += 36.0f;
}

void MapEditor::setEditorGizmoMode(int mode)
{    const int clamped = std::clamp(mode, 1, 4);
    mGizmoMode = static_cast<GizmoMode>(clamped);
    const char* name = clamped == 2 ? "move" : clamped == 3 ? "scale" :
                       clamped == 4 ? "rotate" : "select";
    const bool hasPlayer = animationTargetPlayer() != nullptr;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "editor.gizmo", hasPlayer ? animationTargetPlayer()->username : std::string(),
        "editor gizmo mode changed", 0,
        {{"mode", name}, {"key", clamped}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(std::string("gizmo ") + name);
}

std::vector<std::string> MapEditor::animationClipIds() const
{
    std::vector<std::string> ids;
    if (animationTargetPlayer() == nullptr) return ids;
    const std::string avatar = animationTargetPlayer()->avatarName();
    if (avatar.empty()) return ids;
    const AvatarAnimationSet* set =
        AvatarAnimationRegistry::instance().getAnimationSet(avatar);
    if (set != nullptr)
        for (const auto& entry : set->clips) ids.push_back(entry.first);
    for (const std::string& path :
         AnimationOverrideRegistry::listStandaloneClipFiles(avatar)) {
        AnimClip ignored;
        std::string clipId;
        if (AnimationOverrideRegistry::loadStandaloneClipFile(
                path, ignored, &clipId) && !clipId.empty())
            ids.push_back(clipId);
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

int MapEditor::animationClipDurationTicks(const std::string& clip) const
{
    if (animationTargetPlayer() == nullptr || clip.empty()) return 0;
    const std::string avatar = animationTargetPlayer()->avatarName();
    if (avatar.empty()) return 0;
    const AvatarAnimationSet* set =
        AvatarAnimationRegistry::instance().getAnimationSet(avatar);
    if (set != nullptr) {
        const auto it = set->clips.find(clip);
        if (it != set->clips.end())
            return std::max(1, it->second.durationTicks);
    }
    AnimClip standalone;
    if (AnimationOverrideRegistry::instance().standaloneFor(
            avatar, clip, standalone))
        return std::max(1, standalone.durationTicks);
    return 0;
}

void MapEditor::playAnimationClip(const std::string& clip, bool loop)
{
    if (animationTargetPlayer() == nullptr || clip.empty()) return;
    if (!mAnimationEdit)
        mAnimationEdit = std::make_unique<AnimationEditState>();
    mAnimationEdit->transportPaused = false;
    const bool clipChanged = clip != mAnimationClip;
    mAnimationClip = clip;
    mAnimationLoop = loop;
    mAnimationPlaying = true;
    mAnimationScrubTick = 0.0f;
    animationTargetPlayer()->playOneShot(clip, loop);
    if (mAnimationOpen && clipChanged)
        refreshAnimationDraft();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.preview.started", animationTargetPlayer()->username,
        "animation editor play", 0,
        {{"actor", animationTargetPlayer()->username}, {"avatar", animationTargetPlayer()->avatarName()},
         {"clip", clip}, {"loop", loop},
         {"speed", mAnimationEdit->transportSpeed},
         {"paused", false},
         {"duration_ticks", animationClipDurationTicks(clip)}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("anim play " + clip + (loop ? " loop" : " once"));
}

void MapEditor::stopAnimationClip()
{
    if (animationTargetPlayer() == nullptr) {
        mAnimationPlaying = false;
        return;
    }
    const bool wasPlaying = mAnimationPlaying;
    animationTargetPlayer()->clearOneShot();
    mAnimationPlaying = false;
    if (mAnimationEdit)
        mAnimationEdit->transportPaused = true;
    if (!wasPlaying) return;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.preview.stopped", animationTargetPlayer()->username,
        "animation editor stop", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"tick", editingAnimationTick()},
         {"duration_ticks", animationClipDurationTicks(mAnimationClip)}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("anim stop");
}

void MapEditor::scrubAnimationClip(int tick)
{
    if (animationTargetPlayer() == nullptr || mAnimationClip.empty()) return;
    const int duration = animationClipDurationTicks(mAnimationClip);
    const int clamped = std::clamp(tick, 0, std::max(0, duration - 1));
    mAnimationScrubTick = static_cast<float>(clamped);
    animationTargetPlayer()->playOneShotAtTick(mAnimationClip, clamped);

    static std::int64_t lastScrubLogMs = 0;
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - lastScrubLogMs < 120) return;
    lastScrubLogMs = now;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "anim.editor.scrubbed", animationTargetPlayer()->username,
        "animation editor scrub", 0,
        {{"actor", animationTargetPlayer()->username}, {"clip", mAnimationClip},
         {"part", editingAnimationPart()},
         {"tick", clamped}, {"duration_ticks", duration}});
}

void MapEditor::renderAnimationPanel(GLFWwindow* window, const UIRect& screenRect)
{
    const UIRect rect = GuiCoordinateSystem::instance().screenToDesign(screenRect);
    const std::vector<std::string> ids = animationClipIds();
    const float headerH = 78.0f;
    const float rowH = 30.0f;
    const float transportH = 178.0f;
    const auto parts = animationPartNames();
    constexpr std::size_t clipsPerPage = 3;
    const float editH = 1010.0f + ((parts.size() + 1) / 2) * 26.0f;
    const float contentH = headerH + (clipsPerPage + 1) * rowH +
                           editH + transportH;
    const glm::vec4 panel{0.03f, 0.05f, 0.08f, 0.94f};
    const glm::vec4 text{0.92f, 0.95f, 1.0f, 1.0f};
    const glm::vec4 dim{0.62f, 0.70f, 0.82f, 1.0f};
    const glm::vec4 accent{0.18f, 0.38f, 0.55f, 0.95f};
    const glm::vec4 active{0.22f, 0.52f, 0.34f, 0.95f};
    const glm::vec4 outline{0.30f, 0.62f, 0.82f, 0.75f};

    uiDrawRect(screenRect, panel, "map-editor-animation-panel");
    uiDrawRectOutline(screenRect, outline, "map-editor-animation-panel-outline");
    uiBeginScrollArea(window, rect, contentH, mAnimationScroll);

    const float x = rect.x + 12.0f;
    const float w = rect.w - 28.0f;
    float y = rect.y + 10.0f;
    const auto drawLabel = [](const char* label, float x, float y, float scale,
                              glm::vec4 color) {
        auto& cs = GuiCoordinateSystem::instance();
        uiDrawText(label, cs.designToScreenX(x), cs.designToScreenY(y), scale, color);
    };
    char line[512];
    const bool hasPlayer = animationTargetPlayer() != nullptr;
    std::snprintf(line, sizeof(line), "ANIMATION  %s  [%s]",
                  hasPlayer ? animationTargetPlayer()->username.c_str() : "-",
                  hasPlayer ? animationTargetPlayer()->avatarName().c_str() : "-");
    drawLabel(line, x, y, 0.32f, text);
    y += 24.0f;
    drawLabel("target:", x, y, 0.23f, dim);
    if (uiButton(window,
                 mAnimationTargetPreview ? "avatar preview" : "local player",
                 {x + 64.0f, y - 2.0f, 180.0f, 22.0f},
                 mAnimationTargetPreview ? active : accent,
                 "map-editor-anim-target", nullptr, nullptr, nullptr, nullptr,
                 0.22f).clicked) {
        setAnimationTargetPreview(!mAnimationTargetPreview);
    }
    if (uiButton(window, "Spawn Actor",
                 {x + 252.0f, y - 2.0f, 124.0f, 22.0f},
                 {0.18f, 0.38f, 0.55f, 0.98f}, "map-editor-anim-spawn-actor",
                 nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
        sRigPicker.open = true;
        sRigPicker.avatar.clear();
        sRigPicker.preset.clear();
        for (const NpcPreset& preset : MapConfigRegistry::instance().npcPresets())
            if (preset.enabled) { sRigPicker.preset = preset.id; break; }
        sRigPicker.scroll.scrollY = 0.0f;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.spawn.picker.opened", "map-editor",
            "Spawn Actor picker opened from animation editor", 0, {},
            __FILE__, __LINE__, __FUNCTION__);
    }
    y += 26.0f;
    if (uiButton(window, "New clip", {x, y, 110, 24},
                 accent, "map-editor-anim-new-clip", nullptr, nullptr,
                 nullptr, nullptr, 0.22f).clicked && hasPlayer) {
        int suffix = 1;
        std::string name;
        do { name = "rig_clip_" + std::to_string(suffix++); }
        while (std::find(ids.begin(), ids.end(), name) != ids.end());
        animationNewClip(name, 60, true);
    }
    y += 28.0f;
    std::snprintf(line, sizeof(line), "clip: %s   ticks: %d",
                  mAnimationClip.empty() ? "-" : mAnimationClip.c_str(),
                  animationClipDurationTicks(mAnimationClip));
    drawLabel(line, x, y, 0.24f, dim);
    y += 26.0f;

    const std::size_t pages = std::max<std::size_t>(1,
        (ids.size() + clipsPerPage - 1) / clipsPerPage);
    if (sRigPicker.lastClip != mAnimationClip) {
        sRigPicker.lastClip = mAnimationClip;
        const auto it = std::find(ids.begin(), ids.end(), mAnimationClip);
        if (it != ids.end()) sRigPicker.clipPage =
            static_cast<std::size_t>(it - ids.begin()) / clipsPerPage;
    }
    sRigPicker.clipPage = std::min(sRigPicker.clipPage, pages - 1);
    if (ids.empty()) {
        drawLabel("no clips for this avatar", x, y, 0.24f, dim);
        y += rowH;
    } else {
        const std::size_t first = sRigPicker.clipPage * clipsPerPage;
        for (std::size_t i = first; i < std::min(ids.size(), first + clipsPerPage); ++i) {
            const bool selected = ids[i] == mAnimationClip;
            std::snprintf(line, sizeof(line), "%zu  %s", i + 1, ids[i].c_str());
            const std::string id = "map-editor-anim-clip-" + std::to_string(i);
            if (uiButton(window, line, {x, y, w, 26.0f},
                         selected ? active : accent, id.c_str(),
                         nullptr, nullptr, nullptr, nullptr, 0.24f).clicked)
                playAnimationClip(ids[i], mAnimationLoop);
            y += rowH;
        }
    }
    if (pages > 1) {
        if (uiButton(window, "< Clips", {x, y, 90, 24}, accent,
                     "anim-clips-prev", nullptr, nullptr, nullptr, nullptr, 0.22f).clicked &&
            sRigPicker.clipPage > 0) --sRigPicker.clipPage;
        std::snprintf(line, sizeof(line), "%zu / %zu", sRigPicker.clipPage + 1, pages);
        drawLabel(line, x + 100, y + 4, 0.22f, dim);
        if (uiButton(window, "Clips >", {x + w - 90, y, 90, 24}, accent,
                     "anim-clips-next", nullptr, nullptr, nullptr, nullptr, 0.22f).clicked &&
            sRigPicker.clipPage + 1 < pages) ++sRigPicker.clipPage;
        y += rowH;
    }

    y += 6.0f;
    drawLabel("LIMBS / RIG NODES", x, y, 0.24f, dim);
    y += 22.0f;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::string id = "map-editor-anim-part-" + std::to_string(i);
        const float partWidth = (w - 4.0f) * 0.5f;
        if (uiButton(window, parts[i].c_str(),
                     {x + (i % 2) * (partWidth + 4), y, partWidth, 24},
                     editingAnimationPart() == parts[i] ? active : accent,
                     id.c_str(), nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
            animationSelectPart(parts[i]);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.editor.rig.part.selected", sRigPicker.targetActor,
                "animation part selected from list", 0,
                {{"actor_id", sRigPicker.targetActor}, {"part", parts[i]},
                 {"source", "list"}}, __FILE__, __LINE__, __FUNCTION__);
        }
        if (i % 2 == 1 || i + 1 == parts.size()) y += 26.0f;
    }
    renderAnimationEditSection(window, x, y, w);
    y += 6.0f;
    const float bw = (w - 12.0f) / 3.0f;
    const bool transportRunning = mAnimationPlaying && !animationPaused();
    const char* playPauseLabel = transportRunning ? "Pause" :
        (mAnimationClip.empty() ? "Play" : "Resume");
    if (uiButton(window, playPauseLabel,
                 {x, y, bw, 30.0f}, accent, "map-editor-anim-play",
                 nullptr, nullptr, nullptr, nullptr, 0.26f).clicked) {
        if (mAnimationClip.empty() && !ids.empty()) mAnimationClip = ids.front();
        if (transportRunning) animationPause();
        else if (!mAnimationClip.empty() && animationPaused()) animationResume();
        else playAnimationClip(mAnimationClip, mAnimationLoop);
    }
    if (uiButton(window, "Stop", {x + bw + 6.0f, y, bw, 30.0f}, accent,
                 "map-editor-anim-stop", nullptr, nullptr, nullptr, nullptr,
                 0.26f).clicked) {
        stopAnimationClip();
    }
    if (uiButton(window, "Close", {x + (bw + 6.0f) * 2.0f, y, bw, 30.0f},
                 accent, "map-editor-anim-close", nullptr, nullptr, nullptr,
                 nullptr, 0.26f).clicked) {
        setAnimationOpen(false);
        uiEndScrollArea(rect, contentH, mAnimationScroll);
        return;
    }
    y += 38.0f;

    // Slice 9/10 transport speed and auto-key controls (play/pause is the
    // single Play/Pause button above).
    const float tw = (w - 6.0f) / 2.0f;
    if (uiButton(window, animationTransportSpeed() < 0.0f ? "Speed <<" : "Speed <",
                 {x, y, tw, 28.0f}, accent,
                 "map-editor-anim-speed-down", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        animationSetSpeed(animationTransportSpeed() - (animationTransportSpeed() < 0.0f ? -0.25f : 0.25f));
    }
    if (uiButton(window, animationTransportSpeed() < 0.0f ? "Speed >>" : "Speed >",
                 {x + tw + 6.0f, y, tw, 28.0f}, accent,
                 "map-editor-anim-speed-up", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        animationSetSpeed(animationTransportSpeed() + 0.25f);
    }
    y += 34.0f;
    if (uiButton(window, animationAutoKey() ? "Auto Key ON" : "Auto Key OFF",
                 {x, y, w * 0.5f - 3.0f, 26.0f},
                 animationAutoKey() ? active : accent,
                 "map-editor-anim-autokey", nullptr, nullptr, nullptr,
                 nullptr, 0.22f).clicked) {
        animationToggleAutoKey();
    }
    if (uiButton(window, "Step -5", {x + w * 0.5f + 3.0f, y, w * 0.25f - 3.0f, 26.0f},
                 accent, "map-editor-anim-step-back5", nullptr, nullptr, nullptr,
                 nullptr, 0.20f).clicked) {
        animationStep(-5);
    }
    if (uiButton(window, "Step +5", {x + w * 0.75f + 3.0f, y, w * 0.25f - 3.0f, 26.0f},
                 accent, "map-editor-anim-step-forward5", nullptr, nullptr, nullptr,
                 nullptr, 0.20f).clicked) {
        animationStep(5);
    }
    y += 32.0f;
    if (uiCheckbox(window, "Loop", {x, y, 110.0f, 28.0f}, &mAnimationLoop)) {
        /* loop flag consumed by transport */
    }
    if (uiButton(window, "-1 tick", {x + 120.0f, y, 90.0f, 28.0f}, accent,
                 "map-editor-anim-step-back", nullptr, nullptr, nullptr, nullptr,
                 0.24f).clicked) {
        scrubAnimationClip(static_cast<int>(mAnimationScrubTick) - 1);
    }
    if (uiButton(window, "+1 tick", {x + 216.0f, y, 90.0f, 28.0f}, accent,
                 "map-editor-anim-step-forward", nullptr, nullptr, nullptr,
                 nullptr, 0.24f).clicked) {
        scrubAnimationClip(static_cast<int>(mAnimationScrubTick) + 1);
    }
    y += 38.0f;

    const int duration = animationClipDurationTicks(mAnimationClip);
    const float maxTick = static_cast<float>(std::max(1, duration - 1));
    if (uiSlider(window, "scrub", {x, y, w, 22.0f}, &mAnimationScrubTick,
                 0.0f, maxTick)) {
        scrubAnimationClip(static_cast<int>(mAnimationScrubTick));
    }
    y += 34.0f;

    const char* gizmoLabels[4] = {"1 Select", "2 Move", "3 Scale", "4 Rotate"};
    const float gw = (w - 18.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        const bool on = static_cast<int>(mGizmoMode) == i + 1;
        char gizmoButtonId[40];
        std::snprintf(gizmoButtonId, sizeof(gizmoButtonId),
                      "map-editor-anim-gizmo-%d", i + 1);
        if (uiButton(window, gizmoLabels[i],
                     {x + i * (gw + 6.0f), y, gw, 30.0f},
                     on ? active : accent, gizmoButtonId,
                     nullptr, nullptr, nullptr, nullptr, 0.23f).clicked) {
            setEditorGizmoMode(i + 1);
        }
    }
    y += 38.0f;
    drawLabel("1 select  2 move  3 scale  4 rotate   Space play/stop",
               x, y, 0.22f, dim);

    uiEndScrollArea(rect, contentH, mAnimationScroll);
}

void MapEditor::updateInput(GLFWwindow* window, float dt)
{
    (void)dt;
    (void)window;
    if (!mActive) {
        if (mLooking) {
            mLooking = false;
            InputRouter::setPointerLock(false);
            mimita::game::hostSetCursorMode(0);
        }
        return;
    }

    if (LuauCodeEditor::isOpen()) {
        if (mLooking) {
            mLooking = false;
            InputRouter::setPointerLock(false);
            mimita::game::hostSetCursorMode(0);
            THE_CAMERA.firstMouse = true;
        }
        return;
    }

    const bool blocked = Terminal::instance().isOpen() || PauseMenu::isOpen() || isChatOpen();
    if (blocked) {
        if (mLooking) {
            mLooking = false;
            InputRouter::setPointerLock(false);
            mimita::game::hostSetCursorMode(0);
            THE_CAMERA.firstMouse = true;
        }
        return;
    }

    // Sample the shared router so physical, host-forwarded and agent-injected
    // pointers all drive the editor through the same coordinates.
    InputRouter::cursorPos(window, &mMouseX, &mMouseY);
    static GLFWwindow* sampledWindow = nullptr;
    static int lastLeft = GLFW_RELEASE;
    static int lastRight = GLFW_RELEASE;
    // Button state must come from the shared InputRouter owner as well: raw
    // GLFW button state misses host-forwarded/agent input and made Select-tool
    // clicks and surface drags invisible while gizmo handle drags worked.
    const int left = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT)
                         ? GLFW_PRESS : GLFW_RELEASE;
    const int right = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT)
                          ? GLFW_PRESS : GLFW_RELEASE;
    if (sampledWindow != window) {
        sampledWindow = window;
        lastLeft = left;
        lastRight = right;
    } else {
        const auto recordButton = [&](const char* button, int previous, int current) {
            if (previous == current) return;
            const char* action = current == GLFW_PRESS ? "press" : "release";
            const int mods =
                (InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
                 InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL) ? GLFW_MOD_CONTROL : 0) |
                (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
                 InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT) ? GLFW_MOD_SHIFT : 0) |
                (InputRouter::keyDown(GLFW_KEY_LEFT_ALT) ||
                 InputRouter::keyDown(GLFW_KEY_RIGHT_ALT) ? GLFW_MOD_ALT : 0);
            emitEditorInput("map-editor.input.mouse-button",
                            "map editor mouse button state changed",
                            {{"button", button}, {"action", action}, {"mods", mods},
                             {"raw_cursor", {mMouseX, mMouseY}},
                             {"selection_count", mSelection.size()},
                             {"drag_active", mDrag.mode != DragMode::None}});
            recordCrashBreadcrumb("map-editor-input",
                "mouse=%s action=%s mods=%d cursor=(%.1f,%.1f)", button,
                action, mods, mMouseX, mMouseY);
        };
        recordButton("left", lastLeft, left);
        recordButton("right", lastRight, right);
        lastLeft = left;
        lastRight = right;
    }

    int windowW = 0, windowH = 0, framebufferW = 0, framebufferH = 0;
    mimita::game::hostWindowSize(windowW, windowH);
    mimita::game::hostFramebufferSize(framebufferW, framebufferH);
    glm::vec2 screenCursor = cursorScreen(window, mMouseX, mMouseY);
    if (ModuleHost::instance().mapEditorLoaded()) {
        mimita_map_editor::EditorInputV1 input{};
        input.rawCursor[0] = (float)mMouseX;
        input.rawCursor[1] = (float)mMouseY;
        input.windowSize[0] = windowW;
        input.windowSize[1] = windowH;
        input.framebufferSize[0] = framebufferW;
        input.framebufferSize[1] = framebufferH;
        input.sceneSize[0] = (int)screenWidth();
        input.sceneSize[1] = (int)screenHeight();
        input.uiSize[0] = (int)uiScreenW();
        input.uiSize[1] = (int)uiScreenH();
        input.stretchedWholeFrame =
            gRenderer && videoStretchesWholeFrame() ? 1 : 0;
        if (ModuleHost::instance().mapEditorMapCursor(&input)) {
            screenCursor = glm::vec2(input.mappedCursor[0],
                                     input.mappedCursor[1]);
        }
    }
    {
        static double lastCursorMapLog = -1.0;
        const double now = glfwGetTime();
        if (lastCursorMapLog < 0.0 || now - lastCursorMapLog >= 1.0) {
            lastCursorMapLog = now;
            float gizmoX = 0.0f, gizmoY = 0.0f;
            bool hasGizmo = false;
            nlohmann::json axisScreens = nlohmann::json::array();
            if (!mSelection.empty()) {
                const glm::vec3 center = selectionCenter();
                hasGizmo = DebugVis::projectToScreen(
                    THE_CAMERA, center, gizmoX, gizmoY);
                const glm::vec3 axes[3] = {
                    {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
                const float handleLength = mapGizmoLength(center);
                for (int i = 0; i < 3; ++i) {
                    float ex = 0.0f, ey = 0.0f;
                    const bool ok = DebugVis::projectToScreenUnclamped(
                        THE_CAMERA,
                        center + axes[i] * handleLength, ex, ey);
                    axisScreens.push_back(
                        {{"axis", i}, {"ok", ok}, {"x", ex}, {"y", ey}});
                }
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.cursor.map", mapId(),
                "editor cursor mapping between window and scene coordinates", 0,
                nlohmann::json{
                    {"raw_window_cursor", {mMouseX, mMouseY}},
                    {"mapped_scene_cursor", {screenCursor.x, screenCursor.y}},
                    {"window_size", {windowW, windowH}},
                    {"framebuffer_size", {framebufferW, framebufferH}},
                    {"scene_size", {gRenderer ? gRenderer->sceneWidth : 0,
                                    gRenderer ? gRenderer->sceneHeight : 0}},
                    {"ui_size", {uiScreenW(), uiScreenH()}},
                    {"stretched_whole_frame",
                     gRenderer ? videoStretchesWholeFrame() : false},
                    {"has_gizmo", hasGizmo},
                    {"gizmo_center_screen", {gizmoX, gizmoY}},
                    {"gizmo_axis_screens", axisScreens},
                    {"selection_count", mSelection.size()},
                    {"mode", "editor_input"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    const std::string uiOwner =
        UiInputOwnership::instance().pointerOwner(window);
    mLastUiOwner = uiOwner;
    const std::string captureOwner =
        UiInputOwnership::instance().pointerCaptureOwner();
    const bool pointerCapturedByGizmo = captureOwner == "map-editor.gizmo";
    const bool pointerOverUi = !uiOwner.empty();
    if (sRigPicker.open) {
        mLeftPrev = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
        mRightPrev = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
        return;
    }
    const bool manipulateActive = mDrag.mode != DragMode::None ||
                                  pointerCapturedByGizmo;

    // Add Object submenu opens after 15 consecutive client ticks hovering the
    // arrow row; leaving resets the timer. Click/keyboard opens immediately.
    if (mContextMenuOpen && !mAddObjectMenuOpen) {
        const UIRect ctx = contextMenuScreenRect(
            mContextMenuPos, screenWidth(), screenHeight());
        const float mx = ctx.x;
        const float my = ctx.y;
        const bool overAdd = screenCursor.x >= mx + 5.0f &&
            screenCursor.x <= mx + ctx.w - 5.0f &&
            screenCursor.y >= my + 5.0f &&
            screenCursor.y <= my + 33.0f;
        if (overAdd) {
            ++mAddObjectHoverTicks;
            if (!mAddObjectHoverActive) {
                mAddObjectHoverActive = true;
                mAddObjectHoverTicks = 1;
            }
            if (mAddObjectHoverTicks >= 15) {
                mAddObjectMenuOpen = true;
                mAddObjectSearchFocused = true;
                mAddObjectScroll.scrollY = 0.0f;
                mAddObjectSearch.value.clear();
                mAddObjectLastQuery.clear();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.add_object.opened", mContextMenuTarget.id,
                    "Add Object submenu opened after 15 hover ticks", 0,
                    nlohmann::json{{"target_id", mContextMenuTarget.id},
                                   {"cause", "hover"},
                                   {"hover_ticks", mAddObjectHoverTicks}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        } else {
            mAddObjectHoverTicks = 0;
            mAddObjectHoverActive = false;
        }
    } else if (!mContextMenuOpen) {
        mAddObjectHoverTicks = 0;
        mAddObjectHoverActive = false;
        mAddObjectMenuOpen = false;
        mAddObjectSearchFocused = false;
    }

    const bool rightDown = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (rightDown && !mRightPrev) {
        const int projectRow = projectExplorerRowAt(screenCursor.x, screenCursor.y, mOutlinerScroll.scrollY);
        if (projectRow >= 0 && !pointerCapturedByGizmo) {
            bool showWorld;
            const auto rows = projectExplorerRows(showWorld);
            explorerMenu = rows[(size_t)projectRow].kind == ProjectRowKind::Service;
            explorerMenuPos = glm::vec2(
                std::clamp(screenCursor.x, 0.0f, std::max(0.0f, screenWidth() - 150.0f)),
                std::clamp(screenCursor.y, 0.0f, std::max(0.0f, screenHeight() - 32.0f)));
            mRightPrev = rightDown;
            return;
        }
        explorerMenu = false;
        const int row = outlinerRowAt(screenCursor.x, screenCursor.y);
        if (row >= 0 && !pointerCapturedByGizmo) {
            std::vector<EditorObjectRef> objects;
            collectEditorObjects(objects);
            if (row < (int)objects.size()) {
                selectOnly(objects[(size_t)row]);
                openContextMenu(objects[(size_t)row]);
                mRightPrev = rightDown;
                return;
            }
        }
        // R-MAP-EDITOR-OBJECT-01: right-click on empty Object Explorer space
        // opens the world-root Add Object menu instead of camera navigation.
        if (!pointerCapturedByGizmo) {
            const MapEditorConfigData& ecfg = MapEditorConfig::instance().data();
            const float panelX = screenWidth() - ecfg.outlinerWidth;
            const float panelTop = ecfg.outlinerTop;
            const float panelBottom = screenHeight() - ecfg.outlinerBottomPadding;
            if (screenCursor.x >= panelX && screenCursor.x <= screenWidth() &&
                screenCursor.y >= panelTop && screenCursor.y <= panelBottom) {
                openWorldContextMenu();
                mRightPrev = rightDown;
                return;
            }
        }
        // GUI owns pointer presses. Right-mouse camera navigation may start
        // over the viewport, or continue during an active left manipulation,
        // but never starts underneath a window/panel.
        if (pointerOverUi && !mLooking && !pointerCapturedByGizmo) {
            mRightPrev = rightDown;
            mLeftPrev = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
            updateMapCursorState(window);
            return;
        }
        mContextMenuOpen = false;
        if (!mLooking) {
            mLooking = true;
            InputRouter::setPointerLock(true);
            mimita::game::hostSetCursorMode(2);
            THE_CAMERA.firstMouse = true;
        }
    } else if (!rightDown && mRightPrev) {
        mLooking = false;
        InputRouter::setPointerLock(false);
        mimita::game::hostSetCursorMode(0);
        THE_CAMERA.firstMouse = true;
    }
    if (!mLooking && !manipulateActive && mimita::game::hostCursorMode() != 0)
        mimita::game::hostSetCursorMode(0);
    mRightPrev = rightDown;

    const bool leftDown = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
    if (leftDown) {
        if (mOutlinerDragPending && !mOutlinerDragging &&
            glm::length(screenCursor - mOutlinerDragStart) >= 6.0f) {
            mOutlinerDragging = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.outliner.drag_started", mOutlinerDragRef.id,
                "outliner row drag started", 0,
                {{"map_id", mapId()}, {"kind", kindName(mOutlinerDragRef.kind)},
                 {"id", mOutlinerDragRef.id},
                 {"cursor", {screenCursor.x, screenCursor.y}}},
                __FILE__, __LINE__, __func__);
        }
    } else if (mOutlinerDragPending) {
        if (mOutlinerDragging) finishOutlinerDrag(screenCursor);
        mOutlinerDragPending = false;
        mOutlinerDragging = false;
    }

    // An active manipulation owns the pointer until release or cancel. It
    // continues while right-mouse camera navigation moves the view.
    if (manipulateActive) {
        if (!leftDown) {
            endDrag(true);
            mLeftPrev = false;
        } else {
            updateGizmoDrag(cursorScreen(nullptr, mMouseX, mMouseY));
            mLeftPrev = true;
        }
        updateMapCursorState(window);
        return;
    }

    if (mAnimationOpen && mAnimationEdit && mAnimationEdit->gizmoDragging) {
        if (!leftDown) {
            endAnimationGizmo(true);
            mLeftPrev = false;
        } else {
            updateAnimationGizmo();
            mLeftPrev = true;
        }
        return;
    }
    if (leftDown && !mLeftPrev && mAnimationOpen) {
        const glm::vec2 animCursor =
            cursorScreen(nullptr, mMouseX, mMouseY);
        const float panelBottom = (float)screenHeight();
        const bool overAnimationPanel =
            animCursor.x >= 16.0f && animCursor.x <= 496.0f &&
            animCursor.y >= 204.0f && animCursor.y <= panelBottom;
        if (!overAnimationPanel && beginAnimationGizmo()) {
            mLeftPrev = leftDown;
            return;
        }
    }
    if (leftDown && !mLeftPrev) {
        if (mContextMenuOpen) {
            const float viewW = screenWidth();
            const float viewH = screenHeight();
            const UIRect ctxRect = contextMenuScreenRect(
                mContextMenuPos, viewW, viewH);
            const UIRect subRect = addObjectMenuScreenRect(
                mContextMenuPos, viewW, viewH);
            const bool inside = screenPointInRect(ctxRect, screenCursor) ||
                (mAddObjectMenuOpen && screenPointInRect(subRect, screenCursor));
            if (!inside) {
                const std::string targetId = mContextMenuTarget.id;
                mContextMenuOpen = false;
                mContextMenuRoot = false;
                mAddObjectMenuOpen = false;
                mAddObjectSearchFocused = false;
                mAddObjectSearch.focused = false;
                mAddObjectScroll.scrollY = 0.0f;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.context_menu.dismissed", targetId,
                    "context popup closed on outside click", 0,
                    nlohmann::json{{"target_id", targetId},
                                   {"cause", "outside_click"},
                                   {"cursor", {screenCursor.x, screenCursor.y}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            // Popup owns the press; UI buttons consume it during render.
            // World picking must not act through an open popup.
            mLeftPrev = leftDown;
            updateMapCursorState(window);
            return;
        }
        if (explorerMenu && !(screenCursor.x >= explorerMenuPos.x &&
            screenCursor.x <= explorerMenuPos.x + 150 &&
            screenCursor.y >= explorerMenuPos.y && screenCursor.y <= explorerMenuPos.y + 32))
            explorerMenu = false;
        const int projectRow = projectExplorerRowAt(screenCursor.x, screenCursor.y, mOutlinerScroll.scrollY);
        if (projectRow >= 0 && !explorerMenu) {
            bool showWorld;
            const auto rows = projectExplorerRows(showWorld);
            const auto& item = rows[(size_t)projectRow];
            const double now = glfwGetTime();
            const bool ctrl = InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
                              InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
            const bool shift = InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
                               InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT);
            const float rowLeft = screenWidth() - MapEditorConfig::instance().data().outlinerWidth + 12.0f;
            if (item.expandable && screenCursor.x < rowLeft + item.depth * 14.0f + 26.0f) {
                setExplorerSectionOpen(item.key, !explorerIsOpen(item.key));
            } else {
                auto previous = explorerSelection;
                const std::string anchor = explorerAnchor;
                clearSelection();
                const std::string id = projectRowIdentity(item);
                if (shift && !anchor.empty()) {
                    int anchorRow = -1;
                    for (size_t i = 0; i < rows.size(); ++i)
                        if (projectRowIdentity(rows[i]) == anchor) anchorRow = (int)i;
                    if (anchorRow >= 0) {
                        const int lo = std::min(anchorRow, projectRow);
                        const int hi = std::max(anchorRow, projectRow);
                        explorerSelection.assign(rows.begin() + lo, rows.begin() + hi + 1);
                        explorerAnchor = anchor;
                    }
                }
                if (explorerSelection.empty()) {
                    if (ctrl) {
                        explorerSelection = std::move(previous);
                        auto it = std::find_if(explorerSelection.begin(), explorerSelection.end(),
                            [&](const ProjectRow& row) { return projectRowIdentity(row) == id; });
                        if (it == explorerSelection.end()) explorerSelection.push_back(item);
                        else explorerSelection.erase(it);
                    } else explorerSelection.push_back(item);
                    explorerAnchor = id;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.explorer.selection", item.key, "project explorer selection changed", 0,
                    {{"kind", (int)item.kind}, {"key", item.key}, {"selected", projectRowSelected(item)},
                     {"count", explorerSelection.size()}}, __FILE__, __LINE__, __FUNCTION__);
                if (item.kind == ProjectRowKind::Script) {
                    if (explorerLastScript == item.key && now - explorerLastClick < 0.4)
                        openWorldProjectScript(explorerProjectId(), item.key);
                    explorerLastScript = item.key;
                    explorerLastClick = now;
                } else explorerLastScript.clear();
            }
            mLeftPrev = leftDown;
            return;
        }
        const int row = outlinerRowAt(screenCursor.x, screenCursor.y);
        if (row >= 0) {
            std::vector<EditorObjectRef> objects;
            collectEditorObjects(objects);
            const int index = row;
            if (index >= 0 && index < (int)objects.size()) {
                const bool ctrl = InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
                                  InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
                const bool shift = InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
                                   InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT);
                const bool alt = InputRouter::keyDown(GLFW_KEY_LEFT_ALT) ||
                                 InputRouter::keyDown(GLFW_KEY_RIGHT_ALT);
                explorerSelection.clear();
                explorerAnchor.clear();
                const EditorObjectRef clicked = objects[(size_t)index];
                if (clicked.kind == EditorObjectKind::Attachment) {
                    const MapAttachment* child = attachmentFor(clicked);
                    const double now = glfwGetTime();
                    if (child && child->type == "Script" &&
                        attachmentLastClickedId == clicked.id &&
                        now - attachmentLastClick < 0.4) {
                        openWorldProjectAttachmentScript(clicked.id);
                        attachmentLastClickedId.clear();
                        mLeftPrev = leftDown;
                        return;
                    }
                    attachmentLastClickedId = child && child->type == "Script"
                        ? clicked.id : std::string();
                    attachmentLastClick = now;
                }
                const float panelX = screenWidth() -
                    MapEditorConfig::instance().data().outlinerWidth;
                // Share the drawn row indent calculation with the arrow hit
                // zone so project rows and nested children stay clickable.
                auto clickedArrowHit = [&](const EditorObjectRef& ref) {
                    int depth = 0;
                    if (ref.kind == EditorObjectKind::Attachment) {
                        std::string parentId = ref.id;
                        std::string parentKind = "attachment";
                        int guard = 0;
                        while (parentKind == "attachment" && guard++ < 64) {
                            const MapAttachment* node = nullptr;
                            for (const MapAttachment& candidate :
                                 MapConfigRegistry::instance().attachments())
                                if (candidate.id == parentId) {
                                    node = &candidate;
                                    break;
                                }
                            if (!node) break;
                            parentId = node->parentId;
                            parentKind = node->parentKind;
                            ++depth;
                        }
                    }
                    const float rowX = panelX + 12.0f +
                        (!currentWorldProjectId().empty() ? 28.0f : 0.0f) +
                        (ref.indent + depth) * 16.0f;
                    return screenCursor.x >= rowX - 2.0f &&
                           screenCursor.x <= rowX + 42.0f;
                };
                if (clicked.kind == EditorObjectKind::Folder &&
                    clickedArrowHit(clicked)) {
                    setFolderExpanded(clicked.id, !folderExpanded(clicked.id));
                    mLeftPrev = left;
                    return;
                }
                if (clicked.kind == EditorObjectKind::Block ||
                    clicked.kind == EditorObjectKind::AuthoredActor ||
                    clicked.kind == EditorObjectKind::Attachment) {
                    bool hasChildren = false;
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments()) {
                        if (attachment.parentKind == kindName(clicked.kind) &&
                            attachment.parentId == clicked.id) {
                            hasChildren = true;
                            break;
                        }
                    }
                    if (hasChildren && clickedArrowHit(clicked)) {
                        const auto it = mExpandedObjects.find(clicked.id);
                        const bool wasExpanded = it != mExpandedObjects.end()
                            ? it->second : !mOutlinerFilter.empty();
                        mExpandedObjects[clicked.id] = !wasExpanded;
                        ++mExplorerExpandVersion;
                        mLeftPrev = left;
                        return;
                    }
                }
                mOutlinerDragPending = true;
                mOutlinerDragging = false;
                mOutlinerDragRef = clicked;
                mOutlinerDragStart = screenCursor;
                const MapObjectGroup* model =
                    (!alt && !shift) ? modelContaining(clicked) : nullptr;
                if (shift) {
                    int anchorIndex = -1;
                    for (size_t i = 0; i < objects.size(); ++i)
                        if (objects[i] == mOutlinerAnchor) { anchorIndex = (int)i; break; }
                    if (anchorIndex >= 0) {
                        const int lo = std::min(anchorIndex, index);
                        const int hi = std::max(anchorIndex, index);
                        mSelection.assign(objects.begin() + lo, objects.begin() + hi + 1);
                    } else {
                        selectOnly(clicked);
                        mOutlinerAnchor = clicked;
                    }
                } else if (ctrl) {
                    if (model) {
                        const std::vector<EditorObjectRef> members = modelMembers(*model);
                        const bool allSelected = std::all_of(members.begin(), members.end(),
                            [&](const EditorObjectRef& ref) { return isSelected(ref); });
                        if (allSelected) {
                            for (const EditorObjectRef& ref : members) {
                                auto it = std::find(mSelection.begin(), mSelection.end(), ref);
                                if (it != mSelection.end()) mSelection.erase(it);
                            }
                        } else {
                            selectModelMembers(*model, true);
                        }
                    } else {
                        toggleSelection(clicked);
                    }
                    mOutlinerAnchor = clicked;
                } else if (model) {
                    selectModelMembers(*model, false);
                    mOutlinerAnchor = clicked;
                } else {
                    selectOnly(clicked);
                    mOutlinerAnchor = clicked;
                }
                notify("selected " + std::to_string(mSelection.size()) + " object(s)" +
                       (model ? " (model " + model->id + ")" : std::string()));
            }
            mLeftPrev = left;
            return;
        }
    }
    // Shared GUI ownership is authoritative. If the pointer is over any
    // registered native/Lua window, panel, picker or scrolled region, the
    // viewport receives no click, drag, box-select or camera press.
    if (leftDown && !mLeftPrev && pointerOverUi) {
        mLeftPrev = left;
        mHoverHandleValid = false;
        updateMapCursorState(window);
        return;
    }
    // Pick the nearest visible rig part in the shared preview's local bounds.
    // The animation gizmo has already had first chance to capture this press.
    if (leftDown && !mLeftPrev && !pointerOverUi && mAnimationOpen &&
        !sRigPicker.targetActor.empty()) {
        Player* target = animationTargetPlayer();
        glm::vec3 origin, direction;
        if (target && rayFromCursor(origin, direction)) {
            float nearest = std::numeric_limits<float>::max();
            std::string selected;
            const auto testParts = [&](const std::vector<PhysicalBodyPart>& parts) {
                for (const PhysicalBodyPart& part : parts) {
                    if (part.name.empty()) continue;
                    const glm::vec3 lo = part.collider.localMin;
                    const glm::vec3 hi = part.collider.localMax;
                    if (glm::any(glm::lessThanEqual(hi, lo))) continue;
                    const glm::mat4 inverse = glm::inverse(part.worldTransform);
                    const glm::vec3 o = glm::vec3(inverse * glm::vec4(origin, 1));
                    const glm::vec3 d = glm::vec3(inverse * glm::vec4(direction, 0));
                    float enter = 0.0f, leave = nearest;
                    for (int axis = 0; axis < 3 && enter <= leave; ++axis) {
                        if (std::abs(d[axis]) < 0.000001f) {
                            if (o[axis] < lo[axis] || o[axis] > hi[axis])
                                leave = -1.0f;
                            continue;
                        }
                        float a = (lo[axis] - o[axis]) / d[axis];
                        float b = (hi[axis] - o[axis]) / d[axis];
                        if (a > b) std::swap(a, b);
                        enter = std::max(enter, a);
                        leave = std::min(leave, b);
                    }
                    if (enter <= leave && enter < nearest) {
                        nearest = enter;
                        selected = playerBodyPartBaseName(part.name);
                    }
                }
            };
            testParts(target->geometry().physicalBody.parts);
            testParts(target->geometry().physicalBody.extraParts);
            if (!selected.empty() && animationSelectPart(selected)) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.editor.rig.part.selected", sRigPicker.targetActor,
                    "animation part selected in viewport", 0,
                    {{"actor_id", sRigPicker.targetActor}, {"part", selected},
                     {"source", "viewport"}}, __FILE__, __LINE__, __FUNCTION__);
                mLeftPrev = true;
                return;
            }
        }
    }
    const glm::vec2 cursorNow = screenCursor;
    const bool shiftNow = InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
                          InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT);
    const bool ctrlNow = InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
                         InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
    const bool altNow = InputRouter::keyDown(GLFW_KEY_LEFT_ALT) ||
                        InputRouter::keyDown(GLFW_KEY_RIGHT_ALT);

    // Picking a transform handle starts manipulation even while right-mouse
    // camera navigation owns the mouse look.
    if (leftDown && !mLeftPrev && mMapTool != MapEditorTool::Select) {
        int mapHandle = -1;
        if (mapGizmoHandleAtCursor(mapHandle)) {
            if (beginGizmoDrag(mapHandle, screenCursor, altNow))
                updateGizmoDrag(screenCursor);
            mClick.active = false;
            mLeftPrev = left;
            return;
        }
    }
    if (mLooking) {
        // Left mouse during camera navigation may manipulate a gizmo handle,
        // but never performs selection or box-select through the locked cursor.
        // Publish the camera-navigation cursor state on every looking frame;
        // this early return previously skipped updateMapCursorState().
        updateMapCursorState(window);
        mLeftPrev = left;
        return;
    }
    if (left && !mLeftPrev && mDrag.mode == DragMode::None) {
        EditorObjectRef handleRef = mSelection.empty()
            ? EditorObjectRef{} : mSelection.front();
        int axis = -1;
        const bool handleHit = mMapTool != MapEditorTool::Select &&
            mapGizmoHandleAtCursor(axis);
        EditorObjectRef hit;
        float distance = 0.0f;
        const bool objectHit = pickAtCursor(hit, distance);
        const bool differentObject =
            objectHit && (mSelection.empty() || !isSelected(hit));

        int action = 0;
        if (ModuleHost::instance().mapEditorLoaded()) {
            mimita_map_editor::EditorClickV1 click{};
            click.cursor[0] = cursorNow.x;
            click.cursor[1] = cursorNow.y;
            click.objectHit = objectHit ? 1 : 0;
            click.objectKind = objectHit ? static_cast<int>(hit.kind) : -1;
            if (objectHit)
                std::snprintf(click.objectId, sizeof(click.objectId), "%s",
                              hit.id.c_str());
            click.objectDistance = objectHit ? distance : -1.0f;
            click.differentObject = differentObject ? 1 : 0;
            click.handleHit = handleHit ? 1 : 0;
            click.handleAxis = axis;
            click.selectionCount = (int)mSelection.size();
            click.shift = shiftNow ? 1 : 0;
            click.ctrl = ctrlNow ? 1 : 0;
            if (ModuleHost::instance().mapEditorResolveClick(&click))
                action = click.action;
        }
        if (action == 0) {
            if (handleHit) action = 3;
            else if (objectHit && (differentObject || shiftNow))
                action = shiftNow ? 2 : 1;
            else if (objectHit) action = 4;
            else action = 5;
        }

        // R-MAP-EDITOR-SELECTION-01: repeated clicks on the same cursor point
        // cycle through overlapping objects from nearest to farthest.
        static glm::vec2 sCycleCursor{-9999.0f, -9999.0f};
        static std::string sCycleId;
        static int sCycleIndex = 0;
        bool cycledCandidate = false;
        const bool sameCycleCursor = !sCycleId.empty() &&
            glm::length(cursorNow - sCycleCursor) <= 4.0f;
        const bool repeatedCycleClick = objectHit && sameCycleCursor &&
            action != 3 && !shiftNow && !altNow;
        if (objectHit && (action == 4 || repeatedCycleClick)) {
            const bool samePick = hit.id == sCycleId && sameCycleCursor;
            std::vector<EditorObjectRef> candidates;
            std::vector<float> candidateDistances;
            if (pickAllAtCursor(candidates, candidateDistances) &&
                candidates.size() > 1) {
                if (samePick || repeatedCycleClick) {
                    sCycleIndex = (sCycleIndex + 1) % (int)candidates.size();
                } else {
                    sCycleIndex = 0;
                    for (int i = 0; i < (int)candidates.size(); ++i)
                        if (candidates[(size_t)i].id == hit.id) {
                            sCycleIndex = i;
                            break;
                        }
                }
                hit = candidates[(size_t)sCycleIndex];
                distance = candidateDistances[(size_t)sCycleIndex];
                cycledCandidate = repeatedCycleClick;
            }
            sCycleId = hit.id;
            sCycleCursor = cursorNow;
        } else if (objectHit) {
            sCycleId = hit.id;
            sCycleCursor = cursorNow;
            std::vector<EditorObjectRef> candidates;
            std::vector<float> candidateDistances;
            sCycleIndex = 0;
            if (pickAllAtCursor(candidates, candidateDistances))
                for (int i = 0; i < (int)candidates.size(); ++i)
                    if (candidates[(size_t)i].id == hit.id) {
                        sCycleIndex = i;
                        break;
                    }
        }

        const char* chosenAction = "box_select";
        if (action == 3) {
            if (mMapTool != MapEditorTool::Select && axis >= 0) {
                if (beginGizmoDrag(axis, cursorNow, altNow))
                    updateGizmoDrag(cursorNow);
            }
            mClick.active = false;
            chosenAction = "begin_handle_drag";
        } else if (action == 1 || action == 2 || action == 4) {
            const MapObjectGroup* model = altNow ? nullptr : modelContaining(hit);
            if (altNow) {
                selectOnly(hit);
                chosenAction = "select_child";
            } else if (action == 2) {
                if (model) {
                    const std::vector<EditorObjectRef> members = modelMembers(*model);
                    const bool allSelected = std::all_of(members.begin(), members.end(),
                        [&](const EditorObjectRef& ref) { return isSelected(ref); });
                    if (allSelected) {
                        for (const EditorObjectRef& ref : members) {
                            auto it = std::find(mSelection.begin(), mSelection.end(), ref);
                            if (it != mSelection.end()) mSelection.erase(it);
                        }
                    } else {
                        selectModelMembers(*model, true);
                    }
                } else {
                    toggleSelection(hit);
                }
                chosenAction = model ? "toggle_model" : "toggle_object";
            } else if (model) {
                selectModelMembers(*model, false);
                chosenAction = "select_model";
            } else if (cycledCandidate) {
                selectOnly(hit);
                chosenAction = "cycle_object";
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.pick.cycled", hit.id,
                    "repeated click cycled to overlapping object", 0,
                    nlohmann::json{{"kind", kindName(hit.kind)},
                                   {"id", hit.id},
                                   {"distance", distance},
                                   {"selection_count", mSelection.size()},
                                   {"cursor", {cursorNow.x, cursorNow.y}}});
            } else if (!isSelected(hit)) {
                selectOnly(hit);
                chosenAction = "select_object";
            } else {
                chosenAction = "select_object";
            }
            mClick.active = true;
            mClick.ref = hit;
            mClick.pressScreen = cursorNow;
            mClick.shift = shiftNow;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.pick", hit.id, "viewport object picked", 0,
                {{"kind", kindName(hit.kind)}, {"id", hit.id},
                 {"distance", distance},
                 {"alt", altNow},
                 {"model_id", model ? model->id : std::string()},
                 {"selection_count", mSelection.size()},
                 {"cursor", {cursorNow.x, cursorNow.y}}},
                __FILE__, __LINE__, __func__);
        } else {
            if (!shiftNow && !ctrlNow) clearSelection();
            mClick.active = false;
            mBoxSelecting = true;
            mBoxStartScreen = cursorNow;
            mBoxEndScreen = cursorNow;
            chosenAction = "box_select";
        }

        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.handle.pick", handleHit ? handleRef.id :
                (objectHit ? hit.id : "none"),
            "editor click resolved with module action", 0,
            nlohmann::json{
                {"cursor", {cursorNow.x, cursorNow.y}},
                {"object", objectHit ? hit.id : std::string()},
                {"object_kind", objectHit ? kindName(hit.kind) : std::string()},
                {"object_distance", objectHit ? distance : -1.0f},
                {"different_object", differentObject},
                {"handle_hit", handleHit},
                {"handle_axis", axis},
                {"hover_axis", mHoverAxis},
                {"module_action", action},
                {"selection_count", mSelection.size()},
                {"chosen_action", chosenAction}},
            __FILE__, __LINE__, __func__);
    } else if (left && mClick.active && mDrag.mode == DragMode::None) {
        if (glm::length(cursorNow - mClick.pressScreen) >= 4.0f &&
            !mSelection.empty() && mMapTool == MapEditorTool::Select) {
            // Selection-tool drag: grab the selected object on the surface
            // under the cursor, keeping the press offset stable.
            if (beginGizmoDrag(-2, mClick.pressScreen, altNow))
                updateGizmoDrag(cursorNow);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.click.action", mClick.ref.id,
                "click exceeded drag threshold; surface transform started", 0,
                {{"kind", kindName(mClick.ref.kind)}, {"id", mClick.ref.id},
                 {"delta_pixels", glm::length(cursorNow - mClick.pressScreen)}},
                __FILE__, __LINE__, __func__);
            mClick.active = false;
        }
    } else if (left && mBoxSelecting) {
        mBoxEndScreen = cursorNow;
        updateBoxSelection();
    }
    if (!left && mLeftPrev) {
        if (mAnimationEdit && mAnimationEdit->gizmoDragging) {
            endAnimationGizmo(true);
        } else if (mBoxSelecting) {
            finishBoxSelection();
        }
        mClick.active = false;
    }

    if (!left && mDrag.mode == DragMode::None) {
        if (pointerOverUi || mLooking) {
            mHoverValid = false;
            mHoverHandleValid = false;
            mHoverHandle = -1;
            mHoverAxis = -1;
        } else {
            EditorObjectRef hit;
            float distance = 0.0f;
            mHoverValid = pickAtCursor(hit, distance);
            if (mHoverValid) mHover = hit;
            int nextHandle = -1;
            const bool nextHandleValid = mMapTool != MapEditorTool::Select &&
                mapGizmoHandleAtCursor(nextHandle);
            const int previousHandle = mHoverHandleValid ? mHoverHandle : -1;
            const int reportedHandle = nextHandleValid ? nextHandle : -1;
            if (reportedHandle != previousHandle) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.gizmo.hover", mSelection.empty()
                        ? std::string() : mSelection.front().id,
                    "editor gizmo hover handle changed", 0,
                    nlohmann::json{{"cursor", {screenCursor.x, screenCursor.y}},
                                   {"tool", mapToolName()},
                                   {"handle", reportedHandle},
                                   {"previous_handle", previousHandle},
                                   {"selection_count", mSelection.size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            mHoverHandleValid = nextHandleValid;
            mHoverHandle = nextHandleValid ? nextHandle : -1;
            mHoverAxis = nextHandleValid ? nextHandle : -1;
        }
    }
    updateMapCursorState(window);
    mLeftPrev = left;
}

void MapEditor::updateBoxSelection()
{
    const float minX = std::min(mBoxStartScreen.x, mBoxEndScreen.x);
    const float maxX = std::max(mBoxStartScreen.x, mBoxEndScreen.x);
    const float minY = std::min(mBoxStartScreen.y, mBoxEndScreen.y);
    const float maxY = std::max(mBoxStartScreen.y, mBoxEndScreen.y);
    std::vector<EditorObjectRef> objects;
    collectEditorObjects(objects);
    mSelection.clear();
    for (const EditorObjectRef& ref : objects) {
        if (ref.kind == EditorObjectKind::Folder) continue;
        const glm::vec3 center = objectPosition(ref);
        glm::vec3 half(0.5f);
        if (const AuthoredBlock* block = blockFor(ref)) {
            half = block->size * 0.5f;
        } else if (const ChunkPart* part = chunkPartFor(ref)) {
            half = part->size * 0.5f;
        } else if (const MapGLBObject* object = mapObjectFor(ref)) {
            half = glm::max((object->boundsMax - object->boundsMin) * 0.5f,
                            glm::vec3(0.1f));
            const glm::vec3 glbCenter = (object->boundsMax + object->boundsMin) * 0.5f;
            float boxMinX = std::numeric_limits<float>::max();
            float boxMaxX = std::numeric_limits<float>::lowest();
            float boxMinY = std::numeric_limits<float>::max();
            float boxMaxY = std::numeric_limits<float>::lowest();
            bool anyProjected = false;
            for (int i = 0; i < 8; ++i) {
                const glm::vec3 corner = glbCenter + glm::vec3(
                    (i & 1) ? half.x : -half.x,
                    (i & 2) ? half.y : -half.y,
                    (i & 4) ? half.z : -half.z);
                float sx = 0.0f, sy = 0.0f;
                if (!DebugVis::projectToScreen(THE_CAMERA, corner, sx, sy)) continue;
                anyProjected = true;
                boxMinX = std::min(boxMinX, sx); boxMaxX = std::max(boxMaxX, sx);
                boxMinY = std::min(boxMinY, sy); boxMaxY = std::max(boxMaxY, sy);
            }
            if (anyProjected && boxMaxX >= minX && boxMinX <= maxX &&
                boxMaxY >= minY && boxMinY <= maxY)
                mSelection.push_back(ref);
            continue;
        } else if (const MapEntity* entity = entityFor(ref)) {
            half = glm::max(entity->size * 0.5f, glm::vec3(std::max(0.45f, entity->radius)));
        } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
            half = glm::max(goal->halfExtents, glm::vec3(0.1f));
        } else if (const MapVehicleSpawn* vehicle = vehicleFor(ref)) {
            half = glm::vec3(2.5f, 1.5f, 0.75f);
        }
        float boxMinX = std::numeric_limits<float>::max();
        float boxMaxX = std::numeric_limits<float>::lowest();
        float boxMinY = std::numeric_limits<float>::max();
        float boxMaxY = std::numeric_limits<float>::lowest();
        bool anyProjected = false;
        glm::quat rotation(1.0f, 0.0f, 0.0f, 0.0f);
        if (const AuthoredBlock* block = blockFor(ref))
            rotation = MimitaEditor::eulerXyzDegreesToQuat(block->rotationEuler);
        else if (const ChunkPart* part = chunkPartFor(ref))
            rotation = MimitaEditor::eulerXyzDegreesToQuat(part->rotationEuler);
        for (int i = 0; i < 8; ++i) {
            const glm::vec3 local((i & 1) ? half.x : -half.x,
                                  (i & 2) ? half.y : -half.y,
                                  (i & 4) ? half.z : -half.z);
            const glm::vec3 corner = center + MimitaEditor::rotateVector(rotation, local);
            float sx = 0.0f, sy = 0.0f;
            if (!DebugVis::projectToScreen(THE_CAMERA, corner, sx, sy)) continue;
            anyProjected = true;
            boxMinX = std::min(boxMinX, sx); boxMaxX = std::max(boxMaxX, sx);
            boxMinY = std::min(boxMinY, sy); boxMaxY = std::max(boxMaxY, sy);
        }
        if (!anyProjected) continue;
        if (boxMaxX >= minX && boxMinX <= maxX &&
            boxMaxY >= minY && boxMinY <= maxY)
            mSelection.push_back(ref);
    }
}
void MapEditor::finishBoxSelection()
{
    updateBoxSelection();
    mBoxSelecting = false;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.box_select", mapId(), "viewport box selection completed", 0,
        {{"start", {mBoxStartScreen.x, mBoxStartScreen.y}},
         {"end", {mBoxEndScreen.x, mBoxEndScreen.y}},
         {"selected_count", mSelection.size()},
         {"selected_ids", nlohmann::json::array()}},
        __FILE__, __LINE__, __func__);
    notify("box selected " + std::to_string(mSelection.size()) + " object(s)");
}

void MapEditor::selectAllEdit()
{
    mSelection.clear();
    for (const auto& entity : MapConfigRegistry::instance().current().entities)
        if (entity.enabled) mSelection.push_back({EditorObjectKind::Entity, entity.id});
    for (const auto& block : MapConfigRegistry::instance().current().blocks)
        if (block.enabled) mSelection.push_back({EditorObjectKind::Block, block.id});
    for (const auto& site : MapConfigRegistry::instance().current().bombSites)
        mSelection.push_back({EditorObjectKind::BombSite, site.id});
    for (const auto& goal : MapConfigRegistry::instance().current().arena.goals)
        if (goal.enabled) mSelection.push_back({EditorObjectKind::GoalVolume, goal.id});
    for (const auto& route : MapConfigRegistry::instance().current().payload.route)
        mSelection.push_back({EditorObjectKind::PayloadRoutePoint, route.id});
    if (mimita::game::worldPtr())
        for (const auto& object : mimita::game::worldPtr()->render().mesh.objects)
            mSelection.push_back({EditorObjectKind::MapGLBObject, object.id});
    for (const auto& chunk : MapConfigRegistry::instance().current().chunks)
        if (chunk.enabled)
            mSelection.push_back({EditorObjectKind::Chunk, chunk.id});
    for (const auto& zone :
         MapConfigRegistry::instance().current().generationZones)
        if (zone.enabled)
            mSelection.push_back({EditorObjectKind::GenerationZone, zone.id});
    notify("selected " + std::to_string(mSelection.size()) + " objects");
}

bool MapEditor::handleKey(int key, int mods, int action)
{
    if (!mActive || action != GLFW_PRESS) return false;
    const char* keyText = glfwGetKeyName(key, glfwGetKeyScancode(key));
    const std::string keyName = keyText ? keyText : std::to_string(key);
    emitEditorInput("map-editor.input.key-press",
                    "map editor key press received (typed text is not recorded)",
                    {{"key_name", keyName}, {"key_code", key}, {"mods", mods},
                     {"selection_count", mSelection.size()},
                     {"clipboard_count", mClipboard.size()},
                     {"text_field_focused", mOutlinerSearchFocused ||
                         mPropertyName.focused}});
    recordCrashBreadcrumb("map-editor-input", "key=%s code=%d mods=%d",
                          keyName.c_str(), key, mods);
    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    const bool shift = (mods & GLFW_MOD_SHIFT) != 0;

    if (mAnimationOpen && !wantsTextInput()) {
        if (key >= GLFW_KEY_1 && key <= GLFW_KEY_4) {
            setEditorGizmoMode(key - GLFW_KEY_0);
            return true;
        }
        if (key == GLFW_KEY_SPACE) {
            if (mAnimationPlaying) {
                stopAnimationClip();
            } else {
                if (mAnimationClip.empty()) {
                    const std::vector<std::string> ids = animationClipIds();
                    if (!ids.empty()) mAnimationClip = ids.front();
                }
                playAnimationClip(mAnimationClip, mAnimationLoop);
            }
            return true;
        }
        if (key == GLFW_KEY_TAB) {
            if (shift && mAnimationEdit) {
                mAnimationEdit->partIndex = (mAnimationEdit->partIndex +
                    (int)animationPartNames().size() - 1) %
                    (int)animationPartNames().size();
            } else {
                cycleAnimationPart();
            }
            return true;
        }
        if (key == GLFW_KEY_ESCAPE) {
            if (mAnimationEdit && mAnimationEdit->gizmoDragging) {
                endAnimationGizmo(false);
                return true;
            }
            setAnimationOpen(false);
            return true;
        }
    }

    // A focused text field owns all unhandled keys. Editor shortcuts, tool
    // digits and camera/navigation keys must not fire from typed characters.
    if (wantsTextInput()) return false;

    if (!mAnimationOpen &&
        key >= GLFW_KEY_1 && key <= GLFW_KEY_4) {
        setMapTool(key - GLFW_KEY_0);
        return true;
    }
    if (key == GLFW_KEY_ESCAPE &&
        mDrag.mode != DragMode::None) {
        handleEscape();
        return true;
    }

    if (ctrl && key == GLFW_KEY_S) { save(); return true; }
    if (ctrl && key == GLFW_KEY_C) { copySelection(); return true; }
    if (ctrl && key == GLFW_KEY_V) { pasteClipboard(); return true; }
    if (ctrl && key == GLFW_KEY_X) { cutSelection(); return true; }
    if (ctrl && key == GLFW_KEY_D) { duplicateSelection(); return true; }
    if (ctrl && key == GLFW_KEY_Z) { shift ? redo() : undo(); return true; }
    if (ctrl && key == GLFW_KEY_Y) { redo(); return true; }
    if (ctrl && key == GLFW_KEY_A) { selectAllEdit(); return true; }
    if (ctrl && key == GLFW_KEY_G) { groupSelection("model"); return true; }
    if (key == GLFW_KEY_F2) { beginRenameSelection(); return true; }
    if (key == GLFW_KEY_DELETE || key == GLFW_KEY_X) { deleteSelection(); return true; }
    if (key == GLFW_KEY_V && !ctrl) {
        setVertexSnapEnabled(!mVertexSnap);
        return true;
    }
    if (key == GLFW_KEY_B && !ctrl) {
        setSurfaceSnapEnabled(!mSurfaceSnap);
        return true;
    }
    if (key == GLFW_KEY_G && !ctrl) {
        if (shift) setGridVisible(!mGridVisible);
        else setSnapEnabled(!mGridSnap);
        return true;
    }
    if (key == GLFW_KEY_LEFT_BRACKET || key == GLFW_KEY_RIGHT_BRACKET) {
        setSnapIncrement(key == GLFW_KEY_LEFT_BRACKET
            ? mSnapGrid / 10.0f : mSnapGrid * 10.0f);
        return true;
    }
    if (key == GLFW_KEY_F && !ctrl) {
        focusSelection();
        return true;
    }
    if (key == GLFW_KEY_ESCAPE) { handleEscape(); return true; }
    if (key == GLFW_KEY_PAGE_UP) {
        mOutlinerScroll.scrollY = std::max(0.0f,
            mOutlinerScroll.scrollY - (float)MapEditorConfig::instance().data().rowHeight * 10.0f);
        return true;
    }
    if (key == GLFW_KEY_PAGE_DOWN) {
        mOutlinerScroll.scrollY +=
            (float)MapEditorConfig::instance().data().rowHeight * 10.0f;
        return true;
    }
    return false;
}

void MapEditor::focusSelection()
{
    if (mSelection.empty()) return;
    const glm::vec3 center = selectionCenter();
    float radius = 0.5f;
    for (const EditorObjectRef& ref : mSelection) {
        const glm::vec3 position = objectPosition(ref);
        float objectRadius = 0.5f;
        if (ref.kind == EditorObjectKind::MapGLBObject) {
            if (const MapGLBObject* object = mapObjectFor(ref)) {
                const glm::vec3 extent = (object->boundsMax - object->boundsMin) * 0.5f;
                objectRadius = std::max({extent.x, extent.y, extent.z, 0.25f});
            }
        } else if (const AuthoredBlock* block = blockFor(ref)) {
            objectRadius = glm::length(block->size) * 0.5f;
        } else if (const ChunkPart* part = chunkPartFor(ref)) {
            objectRadius = glm::length(part->size) * 0.5f;
        } else if (const MapEntity* entity = entityFor(ref)) {
            objectRadius = std::max({entity->size.x, entity->size.y,
                                     entity->size.z, entity->radius, 0.5f});
        } else if (ref.kind == EditorObjectKind::BombSite) {
            if (const BombSite* site = MapConfigRegistry::instance().findSite(ref.id))
                objectRadius = std::max(site->radius, 0.5f);
        } else if (ref.kind == EditorObjectKind::AuthoredActor) {
            // Frame the full centered actor body (primitive or avatar) rather
            // than a 0.5 m point, so preview and viewport picking can see it.
            objectRadius = 2.0f;
        } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
            objectRadius = glm::length(goal->halfExtents) * 0.5f;
        } else if (const PayloadRoutePoint* route = routeFor(ref)) {
            objectRadius = std::max(route->radius, 0.5f);
        }
        radius = std::max(radius, glm::length(position - center) + objectRadius);
    }
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    const float halfFov = glm::radians(std::max(1.0f, THE_CAMERA.fov) * 0.5f);
    const float distance = std::max(cfg.focusMinDistance,
        radius / std::max(0.01f, std::tan(halfFov)) * cfg.focusPadding);
    THE_CAMERA.pos = center - THE_CAMERA.front * distance;
    THE_CAMERA.firstMouse = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.camera.focus", mapId(), "camera framed selection bounds", 0,
        nlohmann::json{{"selection_count", mSelection.size()},
                       {"center", {center.x, center.y, center.z}},
                       {"radius_m", radius}, {"distance_m", distance},
                       {"camera_pos", {THE_CAMERA.pos.x, THE_CAMERA.pos.y,
                                       THE_CAMERA.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("framed " + describeSelection());
}
void MapEditor::handleEscape()
{
    // One Escape edge can arrive through both the host/agent key dispatch and
    // the frame-level input poll. Handle it once per frame (or adjacent frame
    // ordering) so cancelling a drag does not immediately clear the selection.
    const std::uint64_t escapeFrame = InputRouter::frameId();
    if (mEscapeHandledFrame != 0 && escapeFrame >= mEscapeHandledFrame &&
        escapeFrame - mEscapeHandledFrame <= 1) {
        return;
    }
    mEscapeHandledFrame = escapeFrame;
    if (mContextMenuOpen) {
        mContextMenuOpen = false;
        mContextMenuRoot = false;
        mAddObjectMenuOpen = false;
        mAddObjectSearchFocused = false;
        mAddObjectSearch.focused = false;
        mAddObjectScroll.scrollY = 0.0f;
        return;
    }
    if (mDrag.mode != DragMode::None) {
        endDrag(false);
        notify("drag cancelled");
        return;
    }
    if (!mSelection.empty()) {
        clearSelection();
        notify("selection cleared");
        return;
    }
    setActive(false);
}

bool MapEditor::save(bool writeBackup)
{
    const auto started = std::chrono::steady_clock::now();
    MapEditorPropertyOverlay::prepareSerialization();
    const bool ok = MapConfigRegistry::instance().save(writeBackup);
    MapEditorPropertyOverlay::finishSerialization();
    if (ok) {
        const std::string projectId = currentWorldProjectId();
        if (!projectId.empty()) {
            std::string version;
            std::string error;
            if (!MimitaWorldProject::WorldProjectStore::instance().saveVersion(
                    projectId, "local",
                    MapEditorPropertyOverlay::serializeAuthoredMapJson(), "",
                    &version, &error)) {
                notify("saved working map but version failed: " + error);
            } else {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "world-project.version-saved", projectId,
                    "explicit editor save created an immutable project version", 0,
                    {{"project_id", projectId}, {"map_id", mapId()},
                     {"version", version}, {"author", "local"},
                     {"revision", MapConfigRegistry::instance().revision()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        const std::string validation = validatePayloadRoute();
        notify(validation.empty()
            ? "saved " + MapConfigRegistry::instance().configPath()
            : "saved " + MapConfigRegistry::instance().configPath() + "\n" + validation);
        if (!validation.empty()) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-payload-route.validated", MapConfigRegistry::instance().mapId(),
                "map editor save validation", 0,
                {{"map", MapConfigRegistry::instance().mapId()},
                 {"report", validation}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    } else {
        notify("save failed: " + MapConfigRegistry::instance().configPath());
    }
    emitEditorOperation("map-editor.save.completed", mapId(),
                        ok ? "map configuration saved" : "map configuration save failed",
                        started,
                        {{"success", ok}, {"write_backup", writeBackup},
                         {"revision", MapConfigRegistry::instance().revision()},
                         {"path", MapConfigRegistry::instance().configPath()}});
    return ok;
}

bool MapEditor::reload()
{
    const auto started = std::chrono::steady_clock::now();
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const std::string projectId = currentWorldProjectId();
    const bool ok = projectId.empty()
        ? registry.load(mapId())
        : registry.loadFromFile(projectId, currentWorldProjectMapPath());
    if (ok) {
        MapEditorPropertyOverlay::resetOverlay();
        mBooleanPreviewValid = false;
        mBooleanPreviewOperation.clear();
        mBooleanPreviewBaseId.clear();
        mBooleanPreviewOperandId.clear();
        mBooleanPreviewBlock = AuthoredBlock{};
        mUndo.clear();
        mRedo.clear();
        mUndoLabels.clear();
        mRedoLabels.clear();
        mSelection.clear();
        rebuildGeometry();
        notify("reloaded " + mapId());
    } else {
        notify("reload failed; previous map state retained");
    }
    emitEditorOperation("map-editor.reload.result", mapId(),
                        ok ? "map JSON reloaded" :
                             "map JSON reload failed; previous state retained",
                        started,
                        {{"success", ok},
                         {"revision", MapConfigRegistry::instance().revision()},
                         {"path", MapConfigRegistry::instance().configPath()},
                         {"geometry_rebuilt", ok}});
    return ok;
}

// Creation-owned mode JSON beside the working map owns the Play Test mode id.
static std::string creationModeIdForWorkingMap(const std::string& workingMapPath,
                                               const std::string& fallback)
{
    if (workingMapPath.empty()) return fallback;
    std::error_code ec;
    const std::filesystem::path modePath =
        std::filesystem::path(workingMapPath).parent_path() / "mode.json";
    if (!std::filesystem::is_regular_file(modePath, ec)) return fallback;
    std::ifstream modeFile(modePath);
    if (!modeFile.is_open()) return fallback;
    try {
        nlohmann::json modeJson;
        modeFile >> modeJson;
        const std::string id = modeJson.value("id", std::string());
        return id.empty() ? fallback : id;
    } catch (const std::exception&) {
        return fallback;
    }
}

bool MapEditor::playTest(bool publicHost)
{
    if (!mActive) {
        notify("enter the map editor before Play Test");
        return false;
    }
    if (mPlaytest.valid) {
        notify("play test already active");
        return false;
    }
    const std::string projectId = currentWorldProjectId();
    if (projectId.empty()) {
        notify("open a creator project before Play Test");
        return false;
    }
    if (!save()) {
        notify("play test blocked: project save failed");
        return false;
    }
    const std::string working = currentWorldProjectMapPath();
    const std::string base = currentWorldProjectBaseMapPath().empty()
        ? std::string("assets/maps/arena1.glb")
        : currentWorldProjectBaseMapPath();
    const uint64_t revision = MapConfigRegistry::instance().savedRevision();

    mPlaytest.valid = true;
    mPlaytest.projectId = projectId;
    mPlaytest.workingPath = working;
    mPlaytest.baseMapPath = base;
    mPlaytest.selection = mSelection;
    mPlaytest.cameraPos = THE_CAMERA.pos;
    mPlaytest.cameraFront = THE_CAMERA.front;
    mPlaytest.cameraUp = THE_CAMERA.up;
    mPlaytest.cameraYaw = THE_CAMERA.yaw;
    mPlaytest.cameraPitch = THE_CAMERA.pitch;

    // R-EDITOR-AGENT-03: dynamic authored bodies own unanchored blocks during
    // Play Test; remove their static preview copy from render and collision.
    MimitaEditor::authoredPhysicsPreviewActive() = true;
    rebuildGeometry();
    setActive(false);
    setFreezeWorld(false);

    MimitaNet::ServerLaunchSettings settings;
    // R-CREATION-HOST-01: public hosting uses the existing room registration policy.
    settings.startLocalServer = !publicHost;
    settings.serverName = projectId;
    settings.hostPlayerName = THE_PLAYER.username;
    settings.autoMapRotation = false;
    settings.mapName = projectId;
    settings.resolvedMapPath = base;
    settings.gameMode = creationModeIdForWorkingMap(working, "sandbox");
    settings.startupNpcsEnabled = false;
    settings.startupNpcCount = 0;
    // R-NPC-TEMPLATE-UPDATE-01: snapshot the authored NPC templates for the
    // listen-server simulation before the background server thread starts.
    MimitaNpcTemplate::syncFromRegistry(
        MapConfigRegistry::instance().current().npcPresets);

    bool started = false;
    uint16_t playtestPort = MimitaNet::DEFAULT_PORT;
    MimitaNet::ListenServerState* listen = getListenServerState();
    if (listen) {
        mPlaytest.startedServer = !listen->active;
        const uint16_t candidates[] = {MimitaNet::DEFAULT_PORT, 24567, 24568};
        for (uint16_t port : candidates) {
            playtestPort = port;
            started = MimitaNet::startListenServer(
                *listen, playtestPort, "", "", &settings);
            if (started)
                break;
            // A failed attempt can leave a bound socket; clear it before the
            // next candidate port.
            MimitaNet::stopListenServer(*listen);
        }
        if (started) {
            const std::string name = THE_PLAYER.username.empty()
                ? std::string("creator") : THE_PLAYER.username;
            started = MimitaNet::mpInit(
                MP_CONTEXT,
                "127.0.0.1:" + std::to_string(playtestPort), name);
            if (started && listen && !listen->serverCode.empty()) {
                // Creation-host sessions start the listen server in this
                // process; mirror the room code into the shared HUD context
                // just like the dedicated-server room-code handoff.
                MP_CONTEXT.currentRoomCode = listen->serverCode;
                MP_CONTEXT.serverName = settings.serverName;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.room-code.hud-source-updated", listen->serverCode,
                    "creation host room code became available to the gameplay HUD", 0,
                    {{"room_code", listen->serverCode},
                     {"public_host", publicHost},
                     {"source", "creation_host"}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    if (!started) {
        if (mPlaytest.startedServer && listen)
            MimitaNet::stopListenServer(*listen);
        mPlaytest = PlaytestSnapshot{};
        MimitaEditor::authoredPhysicsPreviewActive() = false;
        rebuildGeometry();
        setActive(true);
        setFreezeWorld(true);
        notify("play test failed to start the local authoritative server");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-editor.playtest.failed", projectId,
            "local authoritative server could not start", 0,
            {{"project_id", projectId}, {"map_id", projectId},
             {"working_path", working}, {"revision", revision}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.playtest.started", projectId,
        "creator play test started on the saved project revision", 0,
        {{"project_id", projectId}, {"map_id", projectId},
         {"project_revision", revision}, {"working_path", working},
         {"base_map_path", base}, {"mode_id", settings.gameMode},
         {"playtest_port", playtestPort}, {"public_host", publicHost},
         {"room_code", listen ? listen->serverCode : std::string()},
         {"run_id", StructuredLogger::instance().runId()},
         {"pid", static_cast<long long>(_getpid())},
         {"editor_active", false}, {"gameplay_active", true}},
        __FILE__, __LINE__, __FUNCTION__);
    if (publicHost && listen) {
        const std::string message = "Public server started. Room code: " + listen->serverCode;
        Terminal::instance().addLog("[CREATION HOST] " + message);
        notify(message);
    } else {
        notify("play test started project=" + projectId);
    }
    return true;
}

bool MapEditor::returnFromPlayTest(bool reactivateEditor)
{
    if (!mPlaytest.valid) {
        notify("no active play test");
        return false;
    }
    const std::string projectId = mPlaytest.projectId;
    const std::string working = mPlaytest.workingPath;
    const std::string base = mPlaytest.baseMapPath;
    const std::vector<EditorObjectRef> selection = mPlaytest.selection;
    const glm::vec3 cameraPos = mPlaytest.cameraPos;
    const float cameraYaw = mPlaytest.cameraYaw;
    const float cameraPitch = mPlaytest.cameraPitch;

    // Clear authored simulation ownership before tearing the listen server
    // down; otherwise a server tick between reset and stop can respawn the
    // unanchored bodies after editor.runtime.reset and leave a transient body.
    MimitaEditor::authoredPhysicsPreviewActive() = false;
    MimitaNet::mpShutdown(MP_CONTEXT);
    if (MimitaNet::ListenServerState* listen = getListenServerState())
        MimitaNet::stopListenServer(*listen);
    MP_CONTEXT.currentRoomCode.clear();
    MP_CONTEXT.serverName.clear();

    const bool configOk = MapConfigRegistry::instance().loadFromFile(
        projectId, working);
    const bool worldOk = configOk &&
        loadWorldFromGLB(THE_WORLD, base.c_str(), projectId);
    if (worldOk) {
        WORLD_LOADED = true;
        ACTIVE_MAP_PATH = "assets/maps/" + projectId + ".glb";
        THE_NPC_SYSTEM.destroyAll();
        THE_PLAYER.reset();
        if (!THE_WORLD.spawnPoints.empty())
            THE_PLAYER.pos = THE_PLAYER.respawnPosition =
                THE_WORLD.spawnPoints.front().position;
        THE_PLAYER.vel = glm::vec3(0.0f);
    }
    mPlaytest = PlaytestSnapshot{};
    if (worldOk) rebuildGeometry();

    mSelection = selection;
    THE_CAMERA.pos = cameraPos;
    THE_CAMERA.yaw = cameraYaw;
    THE_CAMERA.pitch = cameraPitch;
    THE_CAMERA.updateVectors();
    THE_CAMERA.firstMouse = true;

    const bool editorActive = reactivateEditor && setActive(true);
    if (editorActive) setFreezeWorld(true);
    const bool ok = worldOk && (!reactivateEditor || editorActive);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World,
        ok ? StructuredLevel::Important : StructuredLevel::Errors,
        "map-editor.returned", projectId,
        ok
            ? (reactivateEditor
                ? "returned from play test to the saved project revision"
                : "play test ended while leaving the creator session")
            : "play test return could not restore the project editor", 0,
        {{"project_id", projectId}, {"map_id", projectId},
         {"working_path", working},
         {"mode_id", creationModeIdForWorkingMap(working, "sandbox")},
         {"run_id", StructuredLogger::instance().runId()},
         {"pid", static_cast<long long>(_getpid())},
         {"world_restored", worldOk},
         {"editor_active", editorActive}, {"selection_count", mSelection.size()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(ok
        ? (reactivateEditor
            ? "returned to editor project=" + projectId
            : "left creator play test project=" + projectId)
        : "return failed; project files retained");
    return ok;
}

void MapEditor::rebuildGeometry()
{
    if (!mimita::game::worldPtr()) return;
    const auto started = std::chrono::steady_clock::now();
    AuthoredGeometryOptions options;
    options.rebuildCollision = true;
    options.staticFaceRemoval = true;
    applyAuthoredMapGeometry(*mimita::game::worldPtr(), mapId(), options);
    const auto& config = MapConfigRegistry::instance().current();
    emitEditorOperation("map-editor.geometry-rebuild.completed", mapId(),
                        "authored map render and collision geometry rebuilt", started,
                        {{"success", true}, {"block_count", config.blocks.size()},
                         {"entity_count", config.entities.size()},
                         {"route_count", config.payload.route.size()},
                         {"chunk_count", config.chunks.size()}});
    mGeometryDirty = false;
    mCollisionDirty = false;
}

void MapEditor::rebuildAuthoredRenderGeometry()
{
    if (!mimita::game::worldPtr()) return;
    AuthoredGeometryOptions options;
    options.rebuildCollision = false;
    options.staticFaceRemoval = false;
    if (mBooleanPreviewValid)
    {
        options.previewBlock = &mBooleanPreviewBlock;
        options.previewReplaceA = mBooleanPreviewBaseId;
        options.previewReplaceB = mBooleanPreviewOperandId;
    }
    applyAuthoredMapGeometry(*mimita::game::worldPtr(), mapId(), options);
    mGeometryDirty = false;
}

std::string MapEditor::addEntity(const std::string& type, const std::string& id)
{
    pushUndo("add entity");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    const std::string created = MapConfigRegistry::instance().createEntity(type, position, id);
    if (created.empty()) {
        notify("add entity failed: id exists or is invalid");
        return {};
    }
    selectOnly({EditorObjectKind::Entity, created});
    notify("added entity " + created);
    return created;
}

std::string MapEditor::addBlock(const std::string& id,
                               const std::string& shape)
{
    const auto started = std::chrono::steady_clock::now();
    pushUndo("add block");
    bool surfaceHit = false;
    glm::vec3 hitNormal(0.0f, 0.0f, 1.0f);
    glm::vec3 snapPoint(0.0f);
    const glm::vec3 blockSize(2.0f);
    const glm::vec3 position = editorPlacementPosition(
        10.0f, blockSize * 0.5f, &surfaceHit, &hitNormal, &snapPoint);
    const std::string created = MapConfigRegistry::instance().createBlock(
        position, blockSize, id, shape);
    if (created.empty()) {
        notify("add block failed: id exists or is invalid");
        return {};
    }
    selectOnly({EditorObjectKind::Block, created});
    rebuildGeometry();
    emitEditorOperation("map-editor.placement.applied", mapId(),
        surfaceHit ? "part placed on surface hit"
                   : "part placed 10m forward on no-hit fallback",
        started,
        {{"block_id", created}, {"surface_hit", surfaceHit},
         {"fallback_distance_m", 10.0f},
         {"camera_pos", {THE_CAMERA.pos.x, THE_CAMERA.pos.y, THE_CAMERA.pos.z}},
         {"ray_front", {THE_CAMERA.front.x, THE_CAMERA.front.y, THE_CAMERA.front.z}},
         {"hit_point", {snapPoint.x, snapPoint.y, snapPoint.z}},
         {"hit_normal", {hitNormal.x, hitNormal.y, hitNormal.z}},
         {"position", {position.x, position.y, position.z}},
         {"size", {blockSize.x, blockSize.y, blockSize.z}}});
    logEditorScene(currentWorldProjectId(), mapId(), "add-block");
    notify("added block " + created + (surfaceHit ? " on surface" : " 10m forward"));
    return created;
}

std::string MapEditor::createAuthoredBlock(
    const std::string& id, const std::string& shape,
    const glm::vec3& position, const glm::vec3& size,
    bool anchored, float density, const std::string& name,
    const glm::vec4& color, std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    if (id.empty()) {
        error = "block id is required";
        return {};
    }
    if (registry.findBlock(id)) {
        error = "block id already exists";
        return {};
    }
    const std::string normalizedShape = shape.empty() ? "box" : shape;
    if (normalizedShape != "box" && normalizedShape != "sphere" &&
        normalizedShape != "wedge" && normalizedShape != "cylinder" &&
        normalizedShape != "cone" && normalizedShape != "ladder") {
        error = "unsupported shape";
        return {};
    }
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z) || !std::isfinite(size.x) ||
        !std::isfinite(size.y) || !std::isfinite(size.z) ||
        size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f) {
        error = "position and size must be finite; size must be positive";
        return {};
    }
    if (!std::isfinite(density) || density <= 0.0f) {
        error = "density must be a finite positive value";
        return {};
    }
    const auto started = std::chrono::steady_clock::now();
    pushUndo("create " + normalizedShape + " " + id);
    const std::string created = registry.createBlock(
        position, size, id, normalizedShape);
    if (created.empty()) {
        error = "registry rejected block id";
        return {};
    }
    if (AuthoredBlock* block = registry.findBlockMutable(created)) {
        block->anchored = anchored;
        block->density = density;
        block->name = name;
        block->color = color;
        // R-LADDER-01: a ladder is an authored climb volume, not solid world
        // collision. It is always anchored and rendered as a marker volume.
        block->anchored = normalizedShape == "ladder" ? true : anchored;
        block->collision = normalizedShape != "ladder";
        block->enabled = true;
        block->visible = true;
        registry.markChanged();
    }
    selectOnly({EditorObjectKind::Block, created});
    rebuildGeometry();
    const bool effectiveAnchored = normalizedShape == "ladder" ? true : anchored;
    emitEditorOperation("map-editor.block.created", mapId(),
        "authored block created through shared editor owner", started,
        {{"block_id", created}, {"shape", normalizedShape},
         {"position", {position.x, position.y, position.z}},
         {"size", {size.x, size.y, size.z}},
         {"anchored", effectiveAnchored}, {"density", density},
         {"name", name}, {"revision", registry.revision()}});
    notify("created " + normalizedShape + " " + created);
    return created;
}

static bool attachmentRopeHasBlockEndpoint(const MapConfigRegistry& registry,
                                           const std::string& id)
{
    if (registry.findBlock(id)) return true;
    const MapAttachment* current = nullptr;
    for (const MapAttachment& attachment : registry.attachments())
        if (attachment.id == id) { current = &attachment; break; }
    int guard = 0;
    while (current && guard++ < 64) {
        if (current->parentKind == "block")
            return registry.findBlock(current->parentId) != nullptr;
        if (current->parentKind != "attachment") return false;
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : registry.attachments())
            if (candidate.id == current->parentId) { parent = &candidate; break; }
        current = parent;
    }
    return false;
}

std::string MapEditor::createAuthoredConstraint(
    const AuthoredConstraint& requested, std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const std::string kind = requested.kind.empty() ? "point" : requested.kind;
    const auto reject = [&](const std::string& reason,
                            const std::string& detail) {
        error = detail;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-editor.constraint.rejected", requested.id,
            detail, 0,
            nlohmann::json{{"map", mapId()}, {"constraint_id", requested.id},
                           {"constraint_type", kind},
                           {"from", requested.from}, {"to", requested.to},
                           {"reason", reason},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        if (kind == "rope") {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map-editor.rope.rejected", requested.id, detail, 0,
                nlohmann::json{{"map", mapId()}, {"rope_id", requested.id},
                               {"from", requested.from}, {"to", requested.to},
                               {"reason", reason}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return std::string();
    };
    static const char* kKinds[] = {"rope", "point", "rod", "spring",
                                   "hinge", "motor", "weld"};
    if (std::find(std::begin(kKinds), std::end(kKinds), kind) ==
        std::end(kKinds))
        return reject("unsupported_constraint_type",
                      "unsupported constraint type: " + kind);
    if (requested.id.empty() || registry.findConstraint(requested.id))
        return reject("constraint_id_required",
                      "constraint id is required and must be unique");
    if (requested.from.empty() || requested.to.empty() ||
        requested.from == requested.to)
        return reject("invalid_constraint_endpoints",
                      "constraint endpoints must be two distinct object ids");

    AuthoredEndpointFrame fromFrame, toFrame;
    if (!registry.resolveAuthoredEndpoint(requested.from, fromFrame) ||
        !registry.resolveAuthoredEndpoint(requested.to, toFrame))
        return reject("constraint_endpoint_not_found",
                      "constraint endpoint does not resolve to an authored block");
    if (fromFrame.blockId == toFrame.blockId)
        return reject("self_endpoint",
                      "constraint endpoints must belong to two distinct blocks");
    const auto blockDynamic = [&](const std::string& blockId) {
        const AuthoredBlock* block = registry.findBlock(blockId);
        return block && block->enabled && !block->anchored && block->collision;
    };
    if (!blockDynamic(fromFrame.blockId) && !blockDynamic(toFrame.blockId))
        return reject("no_dynamic_endpoint",
                      "constraint requires at least one dynamic endpoint");
    if (registry.constraintEndpointCycle(requested.from, requested.to))
        return reject("constraint_cycle",
                      "constraint would form a closed constraint loop");

    const float finiteAxis = glm::length(requested.axis);
    if (kind == "rope" &&
        (!std::isfinite(requested.length) || requested.length <= 0.0f))
        return reject("invalid_constraint_param",
                      "rope length must be a finite positive number of metres");
    if ((kind == "rod" || kind == "spring") &&
        (!std::isfinite(requested.restLength) || requested.restLength < 0.0f))
        return reject("invalid_constraint_param",
                      "rest length must be a finite non-negative number of metres");
    if (kind == "spring" &&
        (!std::isfinite(requested.stiffness) || requested.stiffness <= 0.0f ||
         !std::isfinite(requested.damping) || requested.damping < 0.0f ||
         !std::isfinite(requested.maxForce) || requested.maxForce < 0.0f ||
         !std::isfinite(requested.breakForce) || requested.breakForce < 0.0f))
        return reject("invalid_constraint_param",
                      "spring requires positive stiffness and finite non-negative damping/force limits");
    if ((kind == "hinge" || kind == "motor") &&
        (!std::isfinite(finiteAxis) || finiteAxis <= 1.0e-5f))
        return reject("invalid_constraint_param",
                      "hinge/motor axis must be a finite non-zero vector");
    if (kind == "motor" &&
        (!std::isfinite(requested.motorSpeed) ||
         !std::isfinite(requested.motorMaxForce) ||
         requested.motorMaxForce <= 0.0f))
        return reject("invalid_constraint_param",
                      "motor requires finite speed and positive maximum force");

    AuthoredConstraint stored = requested;
    stored.kind = kind;
    if (stored.name.empty())
        stored.name = kind == "rope" ? "Rope"
                     : kind == "point" ? "Point"
                     : kind == "rod" ? "Rod"
                     : kind == "spring" ? "Spring"
                     : kind == "hinge" ? "Hinge"
                     : kind == "motor" ? "Motor"
                     : "Weld";
    pushUndo("connect " + kind + " " + stored.id);
    const std::string created = registry.createConstraint(stored);
    if (created.empty()) {
        mUndo.pop_back();
        mUndoLabels.pop_back();
        return reject("constraint_registry_rejected",
                      "constraint registry rejected the request");
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.constraint.created", created,
        "authored constraint created through shared editor owner", 0,
        nlohmann::json{{"map", mapId()}, {"constraint_id", created},
                       {"constraint_type", kind},
                       {"from", stored.from}, {"to", stored.to},
                       {"length_m", stored.length},
                       {"rest_length_m", stored.restLength},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    if (kind == "rope") {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.rope.created", created,
            "authored rope created through shared editor owner", 0,
            nlohmann::json{{"map", mapId()}, {"rope_id", created},
                           {"from", stored.from}, {"to", stored.to},
                           {"length_m", stored.length},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    notify("created " + kind + " " + created);
    return created;
}

bool MapEditor::updateAuthoredConstraint(const AuthoredConstraint& requested,
                                         std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const AuthoredConstraint* existing = registry.findConstraint(requested.id);
    if (!existing) { error = "constraint_not_found"; return false; }
    AuthoredConstraint updated = requested;
    updated.id = existing->id;
    updated.kind = existing->kind;
    const std::string& kind = updated.kind;
    const auto reject = [&](const std::string& reason,
                            const std::string& detail) {
        error = detail;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-editor.constraint.rejected", updated.id, detail, 0,
            nlohmann::json{{"map", mapId()},
                           {"constraint_id", updated.id},
                           {"constraint_type", kind},
                           {"from", updated.from}, {"to", updated.to},
                           {"reason", reason},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        if (kind == "rope") {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map-editor.rope.rejected", updated.id, detail, 0,
                nlohmann::json{{"map", mapId()}, {"rope_id", updated.id},
                               {"from", updated.from}, {"to", updated.to},
                               {"reason", reason}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return false;
    };
    if (updated.from.empty() || updated.to.empty() ||
        updated.from == updated.to)
        return reject("invalid_constraint_endpoints",
                      "constraint endpoints must be two distinct object ids");
    AuthoredEndpointFrame fromFrame, toFrame;
    if (!registry.resolveAuthoredEndpoint(updated.from, fromFrame) ||
        !registry.resolveAuthoredEndpoint(updated.to, toFrame))
        return reject("constraint_endpoint_not_found",
                      "constraint endpoint does not resolve to an authored block");
    if (fromFrame.blockId == toFrame.blockId)
        return reject("self_endpoint",
                      "constraint endpoints must belong to two distinct blocks");
    const auto blockDynamic = [&](const std::string& blockId) {
        const AuthoredBlock* block = registry.findBlock(blockId);
        return block && block->enabled && !block->anchored && block->collision;
    };
    if (!blockDynamic(fromFrame.blockId) && !blockDynamic(toFrame.blockId))
        return reject("no_dynamic_endpoint",
                      "constraint requires at least one dynamic endpoint");
    if (registry.constraintEndpointCycle(updated.from, updated.to, updated.id))
        return reject("constraint_cycle",
                      "constraint would form a closed constraint loop");
    const float axisLength = glm::length(updated.axis);
    if (kind == "rope" &&
        (!std::isfinite(updated.length) || updated.length <= 0.0f))
        return reject("invalid_constraint_param",
                      "rope length must be a finite positive number of metres");
    if ((kind == "rod" || kind == "spring") &&
        (!std::isfinite(updated.restLength) || updated.restLength < 0.0f))
        return reject("invalid_constraint_param",
                      "rest length must be a finite non-negative number of metres");
    if (kind == "spring" &&
        (!std::isfinite(updated.stiffness) || updated.stiffness <= 0.0f ||
         !std::isfinite(updated.damping) || updated.damping < 0.0f ||
         !std::isfinite(updated.maxForce) || updated.maxForce < 0.0f ||
         !std::isfinite(updated.breakForce) || updated.breakForce < 0.0f))
        return reject("invalid_constraint_param",
                      "spring requires positive stiffness and finite non-negative damping/force limits");
    if ((kind == "hinge" || kind == "motor") &&
        (!std::isfinite(axisLength) || axisLength <= 1.0e-5f))
        return reject("invalid_constraint_param",
                      "hinge/motor axis must be a finite non-zero vector");
    if (kind == "motor" &&
        (!std::isfinite(updated.motorSpeed) ||
         !std::isfinite(updated.motorMaxForce) ||
         updated.motorMaxForce <= 0.0f))
        return reject("invalid_constraint_param",
                      "motor requires finite speed and positive maximum force");
    pushUndo("edit " + kind + " " + updated.id);
    AuthoredConstraint* target = registry.findConstraintMutable(updated.id);
    if (!target) { error = "constraint_not_found"; return false; }
    *target = updated;
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.constraint.updated", updated.id,
        "authored constraint properties updated", 0,
        nlohmann::json{{"map", mapId()}, {"constraint_id", updated.id},
                       {"constraint_type", kind},
                       {"from", updated.from}, {"to", updated.to},
                       {"enabled", updated.enabled},
                       {"length_m", updated.length},
                       {"rest_length_m", updated.restLength},
                       {"stiffness", updated.stiffness},
                       {"damping", updated.damping},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    if (kind == "rope") {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.rope.updated", updated.id,
            "rope endpoints and length updated", 0,
            nlohmann::json{{"map", mapId()}, {"rope_id", updated.id},
                           {"from", updated.from}, {"to", updated.to},
                           {"length_m", updated.length},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    notify("updated " + kind + " " + updated.id);
    return true;
}

bool MapEditor::deleteAuthoredConstraint(const std::string& id,
                                         std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const AuthoredConstraint* existing = registry.findConstraint(id);
    if (!existing) { error = "constraint_not_found"; return false; }
    const std::string kind = existing->kind;
    pushUndo("delete " + kind + " " + id);
    if (!registry.deleteConstraint(id)) {
        mUndo.pop_back();
        mUndoLabels.pop_back();
        error = "constraint_delete_rejected";
        return false;
    }
    registry.pruneObjectGroupMembers("rope", id);
    registry.pruneObjectGroupMembers(kind, id);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.constraint.removed", id,
        "authored constraint removed through shared editor owner", 0,
        nlohmann::json{{"map", mapId()}, {"constraint_id", id},
                       {"constraint_type", kind},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("removed " + kind + " " + id);
    return true;
}

std::string MapEditor::addPlayerSpawn(const std::string& tag)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    pushUndo("add player spawn");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    const std::string created = registry.createEntity("spawnpoint", position);
    if (created.empty()) {
        notify("add player spawn failed");
        return {};
    }
    if (MapEntity* entity = registry.findEntityMutable(created)) {
        entity->tag = tag.empty() ? std::string("player_spawn") : tag;
        entity->radius = std::max(1.0f, entity->radius);
        registry.markChanged();
    }
    selectOnly({EditorObjectKind::Entity, created});
    notify("added player spawn " + created);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.player-spawn.applied", created,
        "player spawn entity authored through the map editor", 0,
        {{"map", mapId()}, {"entity_id", created},
         {"entity_type", "spawnpoint"},
         {"tag", tag.empty() ? std::string("player_spawn") : tag},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return created;
}

std::string MapEditor::addMonsterVolume(const std::string& monsterPool)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    pushUndo("add monster volume");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 10.0f;
    const std::string created = registry.createEntity("monster_zone", position);
    if (created.empty()) {
        notify("add monster volume failed");
        return {};
    }
    const std::string pool = monsterPool.empty() ? "default" : monsterPool;
    if (MapEntity* entity = registry.findEntityMutable(created)) {
        entity->monsterPool = pool;
        entity->spawnCount = 3;
        entity->activationRadius = 12.0f;
        entity->oneShot = true;
        registry.markChanged();
    }
    selectOnly({EditorObjectKind::Entity, created});
    notify("added monster volume " + created + " pool=" + pool);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.spawn-volume.applied", created,
        "monster spawn volume authored through the map editor", 0,
        {{"map", mapId()}, {"entity_id", created},
         {"monster_pool", pool}, {"spawn_count", 3},
         {"activation_radius", 12.0f},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return created;
}

static const char* const kActorLimbRoles[] = {
    "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"};
static const char* const kWeaponPartRoles[] = {
    "grip", "blade", "hilt", "effectPart"};

static bool isCanonicalLimbRole(const std::string& role)
{
    for (const char* candidate : kActorLimbRoles)
        if (role == candidate) return true;
    return false;
}

static bool isWeaponPartRole(const std::string& role)
{
    for (const char* candidate : kWeaponPartRoles)
        if (role == candidate) return true;
    return false;
}

static bool actorModelType(const std::string& type)
{
    return type == "ActorPart" || type == "ActorLimb" || type == "ActorObject" ||
        type == "InventoryEntry" || type == "WeaponModel" ||
        type == "WeaponPart";
}

static bool attachmentInsideAuthoredActor(const MapAttachment& attachment,
                                          const MapConfigRegistry& registry)
{
    std::string parentKind = attachment.parentKind;
    std::string parentId = attachment.parentId;
    int guard = 0;
    while (parentKind == "attachment" && guard++ < 64) {
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : registry.attachments())
            if (candidate.id == parentId) { parent = &candidate; break; }
        if (!parent) return false;
        parentKind = parent->parentKind;
        parentId = parent->parentId;
    }
    return parentKind == "authored_actor" &&
        registry.findAuthoredActor(parentId) != nullptr;
}

static bool parseStrictInt(const std::string& value, int& out)
{
    if (value.empty()) return false;
    char* end = nullptr;
    errno = 0;
    long parsed = std::strtol(value.c_str(), &end, 10);
    if (errno != 0 || !end || *end != '\0' || parsed < -2147483647L ||
        parsed > 2147483647L)
        return false;
    out = static_cast<int>(parsed);
    return true;
}

static bool materialNameExists(const std::string& name)
{
    if (name.empty()) return true;
    static std::vector<std::string> cachedNames;
    static std::filesystem::file_time_type cachedWrite{};
    std::error_code ec;
    const auto write = std::filesystem::last_write_time("config/materials.json", ec);
    if (cachedNames.empty() || ec || write != cachedWrite) {
        cachedNames.clear();
        cachedWrite = write;
        std::ifstream file("config/materials.json");
        nlohmann::json doc = nlohmann::json::parse(file, nullptr, false);
        if (!doc.is_discarded() && doc.contains("materials") &&
            doc["materials"].is_object()) {
            for (auto it = doc["materials"].begin();
                 it != doc["materials"].end(); ++it)
                cachedNames.push_back(it.key());
        }
    }
    return std::find(cachedNames.begin(), cachedNames.end(), name) !=
        cachedNames.end();
}

static std::string normalizeChildType(const std::string& raw);

static std::string uniqueActorChildId(const MapConfigRegistry& registry,
                                      const std::string& actorId, const std::string& suffix)
{
    const auto used = [&](const std::string& id) {
        if (registry.findAuthoredActor(id)) return true;
        for (const MapAttachment& child : registry.attachments())
            if (child.id == id) return true;
        return false;
    };
    const std::string base = actorId + "_" + suffix;
    std::string id = base;
    for (int n = 1; used(id); ++n) id = base + "_" + std::to_string(n);
    return id;
}

// R-MAP-EDITOR-AUTHORED-ACTOR-01: upgrade older placed actors through the same
// R-MAP-EDITOR-AUTHORED-ACTOR-01: legacy six-limb placeholder migration now
// upgrades to real GLB-bound ActorPart records; no placeholder limbs are
// created for new actors.
int MapEditor::bindActorModelParts(const std::string& actorId, bool autoBind)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::string targetActorId = actorId;
    if (targetActorId.empty() && !mSelection.empty()) {
        if (mSelection.front().kind == EditorObjectKind::AuthoredActor) {
            targetActorId = mSelection.front().id;
        } else if (mSelection.front().kind == EditorObjectKind::Attachment) {
            std::string cursorId = mSelection.front().id;
            for (int guard = 0; guard < 64 && !cursorId.empty(); ++guard) {
                const MapAttachment* current = nullptr;
                for (const MapAttachment& candidate : registry.attachments())
                    if (candidate.id == cursorId) { current = &candidate; break; }
                if (!current) break;
                if (current->parentKind == "authored_actor") {
                    targetActorId = current->parentId;
                    break;
                }
                if (current->parentKind != "attachment") break;
                cursorId = current->parentId;
            }
        }
    }
    if (targetActorId.empty()) {
        if (!autoBind) notify("select an authored actor first");
        return 0;
    }
    AuthoredActor* actor = registry.findAuthoredActorMutable(targetActorId);
    if (!actor) {
        if (!autoBind) notify("actor not found: " + targetActorId);
        return 0;
    }
    Player* body = avatarEditorPreviewPlayer();
    if (!body || !body->modelLoaded) {
        if (!autoBind) notify("actor model not loaded yet");
        return 0;
    }
    std::string avatar = actor->avatar;
    if (avatar.empty()) {
        for (const NpcPreset& preset : registry.npcPresets())
            if (preset.id == actor->presetId) { avatar = preset.appearance; break; }
    }
    if (avatar.empty()) avatar = AvatarSystem::instance().currentName();
    if (!avatar.empty() && body->avatarName() != avatar) {
        const bool applied = AvatarSystem::instance().applyAvatarToPlayer(
            *body, avatar);
        if (!applied || !body->modelLoaded || body->avatarName() != avatar) {
            if (!autoBind) notify("load the actor avatar before binding parts");
            return 0;
        }
    }
    struct CatalogPart {
        int nodeIndex = -1;
        int parentNode = -1;
        int depth = 0;
        std::string sourceName;
        std::string baseName;
        std::string displayName;
        std::string role;
        std::string nodePath;
        glm::vec3 boundsMin{0.0f};
        glm::vec3 boundsMax{0.0f};
        glm::vec3 centerLocal{0.0f};
        glm::mat4 restWorld{1.0f};
    };
    std::unordered_map<int, std::pair<glm::vec3, glm::vec3>> nodeBounds;
    auto addBounds = [&](const PhysicalBodyPart& part, const std::vector<Mesh>& meshes,
                         std::size_t index) {
        if (part.nodeIndex < 0) return;
        glm::vec3 mn = part.collider.localMin;
        glm::vec3 mx = part.collider.localMax;
        bool valid = mx.x > mn.x && mx.y > mn.y && mx.z > mn.z;
        if (!valid && index < meshes.size() && !meshes[index].verts.empty()) {
            mn = glm::vec3(std::numeric_limits<float>::max());
            mx = glm::vec3(std::numeric_limits<float>::lowest());
            for (const auto& v : meshes[index].verts) {
                mn = glm::min(mn, v.pos);
                mx = glm::max(mx, v.pos);
            }
            valid = mx.x > mn.x && mx.y > mn.y && mx.z > mn.z;
        }
        if (valid)
            nodeBounds[part.nodeIndex] = {mn, mx};
    };
    for (std::size_t i = 0; i < body->geometry().physicalBody.parts.size(); ++i)
        addBounds(body->geometry().physicalBody.parts[i], body->geometry().physicalBody.partMeshes, i);
    for (std::size_t i = 0; i < body->geometry().physicalBody.extraParts.size(); ++i)
        addBounds(body->geometry().physicalBody.extraParts[i], body->geometry().physicalBody.extraPartMeshes, i);

    const int nodeCount = static_cast<int>(body->geometry().nodes.size());
    std::unordered_map<int, int> depthByNode;
    std::function<int(int, int)> nodeDepth = [&](int node, int guard) -> int {
        if (node < 0 || node >= nodeCount || guard > 128) return 0;
        auto it = depthByNode.find(node);
        if (it != depthByNode.end()) return it->second;
        const int parent = body->geometry().nodes[node].parent;
        const int d = parent >= 0 ? nodeDepth(parent, guard + 1) + 1 : 0;
        depthByNode[node] = d;
        return d;
    };
    std::unordered_map<std::string, int> baseTotals;
    struct RawNode {
        int nodeIndex = -1;
        std::string sourceName;
        std::string baseName;
    };
    std::vector<RawNode> rawNodes;
    for (const auto& entry : nodeBounds) {
        const int i = entry.first;
        if (i < 0 || i >= nodeCount) continue;
        std::string source = body->geometry().nodes[i].name;
        std::string base = playerBodyPartBaseName(source);
        if (base.empty()) base = "part_" + std::to_string(i);
        rawNodes.push_back({i, source, base});
        ++baseTotals[base];
    }
    std::sort(rawNodes.begin(), rawNodes.end(),
              [](const RawNode& a, const RawNode& b) { return a.nodeIndex < b.nodeIndex; });
    std::unordered_map<std::string, int> baseSeen;
    std::vector<CatalogPart> catalog;
    for (const RawNode& raw : rawNodes) {
        const int occurrence = ++baseSeen[raw.baseName];
        std::string display = raw.baseName;
        if (baseTotals[raw.baseName] > 1)
            display = raw.baseName + "_" + std::to_string(occurrence);
        CatalogPart part;
        part.nodeIndex = raw.nodeIndex;
        part.sourceName = raw.sourceName;
        part.baseName = raw.baseName;
        part.displayName = display;
        part.role = isCanonicalLimbRole(raw.baseName) && occurrence == 1
            ? raw.baseName : std::string();
        part.depth = nodeDepth(raw.nodeIndex, 0);
        part.restWorld = actorNodeRestWorld(*body, raw.nodeIndex);
        const auto bounds = nodeBounds[raw.nodeIndex];
        part.boundsMin = bounds.first;
        part.boundsMax = bounds.second;
        part.centerLocal = (part.boundsMin + part.boundsMax) * 0.5f;
        std::string path = raw.baseName;
        int cursor = body->geometry().nodes[raw.nodeIndex].parent;
        int guard = 0;
        while (cursor >= 0 && cursor < nodeCount && guard++ < 64) {
            const std::string pname = playerBodyPartBaseName(body->geometry().nodes[cursor].name);
            path = (pname.empty() ? body->geometry().nodes[cursor].name : pname) + "/" + path;
            cursor = body->geometry().nodes[cursor].parent;
        }
        part.nodePath = path;
        catalog.push_back(std::move(part));
    }
    std::unordered_map<int, int> nodeToCatalog;
    for (int i = 0; i < static_cast<int>(catalog.size()); ++i)
        nodeToCatalog[catalog[i].nodeIndex] = i;
    for (CatalogPart& part : catalog) {
        int cursor = body->geometry().nodes[part.nodeIndex].parent;
        int guard = 0;
        while (cursor >= 0 && cursor < nodeCount && guard++ < 64) {
            if (nodeToCatalog.count(cursor)) {
                part.parentNode = cursor;
                break;
            }
            cursor = body->geometry().nodes[cursor].parent;
        }
    }
    std::sort(catalog.begin(), catalog.end(),
              [](const CatalogPart& a, const CatalogPart& b) {
                  if (a.depth != b.depth) return a.depth < b.depth;
                  return a.nodeIndex < b.nodeIndex;
              });

    // Existing bound source nodes are left alone (idempotent binding).
    std::unordered_map<int, std::string> existingBoundByNode;
    std::unordered_set<int> alreadyBound;
    for (const MapAttachment& attachment : registry.attachments()) {
        if (!actorPartType(attachment.type)) continue;
        nlohmann::json doc = attachment.value.empty() ? nlohmann::json::object()
            : nlohmann::json::parse(attachment.value, nullptr, false);
        if (!doc.is_object()) continue;
        if (!doc.contains("source_node_index") ||
            !doc["source_node_index"].is_number_integer())
            continue;
        std::string parentKind = attachment.parentKind;
        std::string parentId = attachment.parentId;
        bool belongs = false;
        int guard = 0;
        while (parentKind == "attachment" && guard++ < 64) {
            const MapAttachment* parent = nullptr;
            for (const MapAttachment& candidate : registry.attachments())
                if (candidate.id == parentId) { parent = &candidate; break; }
            if (!parent) break;
            parentKind = parent->parentKind;
            parentId = parent->parentId;
        }
        if (parentKind == "authored_actor" && parentId == targetActorId)
            belongs = true;
        if (belongs) {
            const int nodeIndex = doc["source_node_index"].get<int>();
            alreadyBound.insert(nodeIndex);
            existingBoundByNode.emplace(nodeIndex, attachment.id);
        }
    }
    // Reused legacy ActorLimb IDs by role/base name (only unbound records),
    // including legacy placeholders nested under ActorObject/part parents.
    auto attachmentDescendsFromTarget = [&](const MapAttachment& attachment) {
        std::string parentKind = attachment.parentKind;
        std::string parentId = attachment.parentId;
        int guard = 0;
        while (guard++ < 64) {
            if (parentKind == "authored_actor")
                return parentId == targetActorId;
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
    std::unordered_map<std::string, std::string> legacyIds;
    for (const MapAttachment& attachment : registry.attachments()) {
        if (attachment.type != "ActorLimb" ||
            actorPartIsBound(attachment)) continue;
        if (!attachmentDescendsFromTarget(attachment)) continue;
        nlohmann::json doc = attachment.value.empty() ? nlohmann::json::object()
            : nlohmann::json::parse(attachment.value, nullptr, false);
        if (!doc.is_object()) continue;
        const std::string role = doc.value("role", attachment.name);
        if (role.empty()) continue;
        if (legacyIds.find(role) == legacyIds.end())
            legacyIds[role] = attachment.id;
    }

    std::string actorObjectId;
    for (const MapAttachment& child : registry.attachments())
        if (child.parentKind == "authored_actor" && child.parentId == targetActorId &&
            child.type == "ActorObject") { actorObjectId = child.id; break; }

    bool anyChanges = false;
    bool undoPushed = false;
    auto ensureBindUndo = [&]() {
        if (!undoPushed) {
            pushUndo("bind actor parts");
            undoPushed = true;
        }
    };
    if (actorObjectId.empty()) {
        ensureBindUndo();
        MapAttachment child;
        child.id = uniqueActorChildId(registry, targetActorId, "ActorObject");
        child.name = "ActorObject";
        child.type = "ActorObject";
        child.parentKind = "authored_actor";
        child.parentId = targetActorId;
        child.value = nlohmann::json{{"health", {{"maxhp", nullptr}, {"starting_hp", nullptr},
            {"heal_delay_ticks", 0}, {"heal_amount", 0}, {"heal_interval_ticks", 0}}}}.dump();
        registry.attachmentsMutable().push_back(std::move(child));
        actorObjectId = registry.attachments().back().id;
        anyChanges = true;
    }
    int boundCount = 0;
    int legacyUpgraded = 0;
    std::unordered_map<int, std::string> nodePartIds = existingBoundByNode;
    nlohmann::json boundNames = nlohmann::json::array();
    for (const CatalogPart& part : catalog) {
        if (alreadyBound.count(part.nodeIndex)) {
            continue;
        }
        const int parentNode = part.parentNode;
        const std::string parentPartId = parentNode >= 0 &&
            nodePartIds.count(parentNode) ? nodePartIds[parentNode] : std::string();
        const std::string parentKind = parentPartId.empty() ? "authored_actor" : "attachment";
        const std::string parentId = parentPartId.empty() ? targetActorId : parentPartId;
        const glm::mat4 parentWorld = parentNode >= 0
            ? actorNodeRestWorld(*body, parentNode) : glm::mat4(1.0f);
        const glm::mat4 rel = glm::inverse(parentWorld) * part.restWorld;
        const glm::vec3 pivotRel = glm::vec3(rel * glm::vec4(part.centerLocal, 1.0f));
        glm::vec3 restPos, restRot, restScale;
        actorPartDecomposeMatrix(rel, restPos, restRot, restScale);
        restPos = pivotRel;

        nlohmann::json oldDoc = nlohmann::json::object();
        std::string reuseId;
        auto legacyIt = legacyIds.find(part.role.empty() ? part.displayName : part.role);
        if (legacyIt == legacyIds.end())
            legacyIt = legacyIds.find(part.displayName);
        if (legacyIt != legacyIds.end()) reuseId = legacyIt->second;
        if (!reuseId.empty()) {
            for (const MapAttachment& attachment : registry.attachments())
                if (attachment.id == reuseId) {
                    oldDoc = attachment.value.empty() ? nlohmann::json::object()
                        : nlohmann::json::parse(attachment.value, nullptr, false);
                    break;
                }
            if (!oldDoc.is_object()) oldDoc = nlohmann::json::object();
        }
        nlohmann::json doc = oldDoc.is_object() ? oldDoc : nlohmann::json::object();
        doc["part_name"] = part.displayName;
        if (!part.role.empty()) doc["role"] = part.role;
        else doc.erase("role");
        doc["visible"] = actorPartXmlBool(oldDoc, "visible", true);
        doc["material"] = oldDoc.value("material", std::string());
        doc["source_node"] = part.sourceName;
        doc["source_node_index"] = part.nodeIndex;
        doc["source_node_path"] = part.nodePath;
        doc["source_parent_node"] = part.parentNode;
        doc["source_direct_parent"] = body->geometry().nodes[part.nodeIndex].parent;
        doc["source_avatar"] = body->avatarName();
        doc["source_model"] = body->renderModelKey();
        doc["pivot_local"] = {part.centerLocal.x, part.centerLocal.y, part.centerLocal.z};
        doc["rest_position"] = {restPos.x, restPos.y, restPos.z};
        doc["rest_rotation"] = {restRot.x, restRot.y, restRot.z};
        doc["rest_scale"] = {restScale.x, restScale.y, restScale.z};
        doc["runtime_transform"] = {{"position", true}, {"rotation", true},
                                    {"scale", false}, {"collision", false},
                                    {"skinning", false}};
        if (reuseId.empty()) {
            ensureBindUndo();
            MapAttachment attachment;
            attachment.id = uniqueActorChildId(registry, targetActorId,
                [&]() {
                    std::string slug;
                    for (char c : part.displayName)
                        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_')
                            slug.push_back(c);
                    return slug.empty() ? std::string("part") : slug;
                }());
            attachment.name = part.displayName;
            attachment.type = "ActorPart";
            attachment.parentKind = parentKind;
            attachment.parentId = parentId;
            attachment.localPosition = restPos;
            attachment.localRotation = restRot;
            attachment.localScale = restScale;
            attachment.value = doc.dump();
            registry.attachmentsMutable().push_back(std::move(attachment));
            nodePartIds[part.nodeIndex] = registry.attachments().back().id;
            anyChanges = true;
        } else {
            ensureBindUndo();
            for (MapAttachment& attachment : registry.attachmentsMutable()) {
                if (attachment.id != reuseId) continue;
                attachment.name = part.displayName;
                attachment.type = "ActorPart";
                attachment.parentKind = parentKind;
                attachment.parentId = parentId;
                attachment.localPosition = restPos;
                attachment.localRotation = restRot;
                attachment.localScale = restScale;
                attachment.value = doc.dump();
                nodePartIds[part.nodeIndex] = attachment.id;
                break;
            }
            ++legacyUpgraded;
            anyChanges = true;
        }
        ++boundCount;
        boundNames.push_back({{"part_id", nodePartIds[part.nodeIndex]},
                              {"name", part.displayName},
                              {"role", part.role},
                              {"node_index", part.nodeIndex},
                              {"node_path", part.nodePath},
                              {"parent_node", part.parentNode},
                              {"nested", part.parentNode >= 0},
                              {"legacy_id_reused", !reuseId.empty()}});
    }
    // Mark leftover legacy placeholders that have no matching GLB geometry.
    for (const MapAttachment& check : registry.attachments()) {
        if (check.type != "ActorLimb" || actorPartIsBound(check)) continue;
        if (!attachmentDescendsFromTarget(check))
            continue;
        for (MapAttachment& attachment : registry.attachmentsMutable()) {
            if (attachment.id != check.id) continue;
            nlohmann::json doc = attachment.value.empty() ? nlohmann::json::object()
                : nlohmann::json::parse(attachment.value, nullptr, false);
            if (!doc.is_object()) doc = nlohmann::json::object();
            doc["legacy_unbound"] = true;
            doc["unavailable_reason"] = "no_matching_glb_geometry";
            ensureBindUndo();
            attachment.value = doc.dump();
            anyChanges = true;
            break;
        }
    }
    if (anyChanges) {
        registry.markChanged();
        int duplicateNameParts = 0;
        int nestedParts = 0;
        int maxPartDepth = 0;
        int sharedOriginParts = 0;
        for (std::size_t i = 0; i < catalog.size(); ++i) {
            const CatalogPart& part = catalog[i];
            if (baseTotals[part.baseName] > 1) ++duplicateNameParts;
            if (part.parentNode >= 0) ++nestedParts;
            maxPartDepth = std::max(maxPartDepth, part.depth);
            for (std::size_t j = 0; j < i; ++j) {
                const CatalogPart& other = catalog[j];
                if (part.parentNode != other.parentNode) continue;
                if (glm::all(glm::equal(part.boundsMin, other.boundsMin)) &&
                    glm::all(glm::equal(part.boundsMax, other.boundsMax)) &&
                    glm::all(glm::equal(part.restWorld[3], other.restWorld[3])))
                    ++sharedOriginParts;
            }
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.parts.bound", targetActorId,
            "actual GLB geometry bound to named actor parts", 0,
            nlohmann::json{{"map", mapId()}, {"actor_id", targetActorId},
                           {"avatar", body->avatarName()},
                           {"model_key", body->renderModelKey()},
                           {"catalog_nodes", catalog.size()},
                           {"new_or_upgraded", boundCount},
                           {"already_bound", alreadyBound.size()},
                           {"legacy_upgrades", legacyUpgraded},
                           {"legacy_id_reused", legacyUpgraded > 0},
                           {"nested_parts", nestedParts},
                           {"max_part_depth", maxPartDepth},
                           {"duplicate_name_parts", duplicateNameParts},
                           {"shared_origin_parts", sharedOriginParts},
                           {"parts", boundNames},
                           {"auto_bind", autoBind},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        if (!autoBind)
            notify("bound " + std::to_string(boundCount) + " actor parts");
    } else if (!autoBind) {
        notify("actor parts already bound");
    }
    return boundCount;
}

std::string MapEditor::spawnActorModel(const std::string& avatar,
                                       const std::string& presetId)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::string resolvedPreset = presetId;
    if (!resolvedPreset.empty()) {
        const NpcPreset* found = nullptr;
        for (const NpcPreset& preset : registry.npcPresets()) {
            if (preset.id == resolvedPreset) { found = &preset; break; }
        }
        if (!found) {
            notify("npc preset not found: " + resolvedPreset);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map-editor.actor.field.rejected", resolvedPreset,
                "actor spawn rejected unknown preset", 0,
                {{"field", "preset"}, {"value", resolvedPreset},
                 {"reason", "preset_not_found"},
                 {"revision", registry.revision()}},
                __FILE__, __LINE__, __FUNCTION__);
            return {};
        }
    } else {
        for (const NpcPreset& preset : registry.npcPresets()) {
            if (!preset.enabled) continue;
            resolvedPreset = preset.id;
            break;
        }
    }
    if (!avatar.empty()) {
        const std::vector<std::string> avatars =
            AvatarSystem::instance().listAvatars();
        if (std::find(avatars.begin(), avatars.end(), avatar) == avatars.end()) {
            notify("avatar not found: " + avatar);
            return {};
        }
    }
    pushUndo("add actor");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    const std::string created =
        registry.createAuthoredActor(resolvedPreset, position, 0.0f);
    if (created.empty()) {
        notify("add actor failed");
        return {};
    }
    if (!avatar.empty())
        registry.findAuthoredActorMutable(created)->avatar = avatar;
    // Author parts are never pre-created from the six humanoid role names.
    // Only the shared actor object is created here; real ActorPart records are
    // bound from the avatar GLB's mesh nodes when the model is loaded.
    std::string actorObjectId;
    {
        MapAttachment child;
        child.id = uniqueActorChildId(registry, created, "ActorObject");
        actorObjectId = child.id;
        child.name = "ActorObject";
        child.type = "ActorObject";
        child.parentKind = "authored_actor";
        child.parentId = created;
        child.value = nlohmann::json{{"health", {{"maxhp", nullptr}, {"starting_hp", nullptr},
            {"heal_delay_ticks", 0}, {"heal_amount", 0}, {"heal_interval_ticks", 0}}}}.dump();
        registry.attachmentsMutable().push_back(std::move(child));
    }
    const int limbCount = 0;
    const auto makeId = [&](const std::string& suffix) {
        return uniqueActorChildId(registry, created, suffix);
    };
    std::string defaultWeapon;
    for (const NpcPreset& preset : registry.npcPresets()) {
        if (preset.id != resolvedPreset || preset.roleId.empty()) continue;
        if (const MatchRoleDefinition* role =
                MatchRoleRegistry::instance().get(preset.roleId)) {
            defaultWeapon = role->startingWeapon;
        }
        break;
    }
    if (defaultWeapon.empty() ||
        !WeaponRegistry::instance().get(defaultWeapon))
        defaultWeapon = WeaponRegistry::instance().get("revolver")
            ? "revolver" : std::string();
    int inventoryCount = 0;
    if (!defaultWeapon.empty()) {
        MapAttachment entry;
        entry.id = makeId("inventory_1");
        entry.name = defaultWeapon;
        entry.type = "InventoryEntry";
        entry.parentKind = "attachment";
        entry.parentId = actorObjectId;
        int slot = 0;
        if (const WeaponDefinition* def =
                WeaponRegistry::instance().get(defaultWeapon))
            slot = def->slot;
        entry.value = nlohmann::json{{"weapon_id", defaultWeapon},
                                     {"count", 1}, {"slot", slot}}.dump();
        registry.attachmentsMutable().push_back(std::move(entry));
        inventoryCount = 1;
    }
    registry.markChanged();
    selectOnly({EditorObjectKind::AuthoredActor, created});
    notify("spawned actor " + created +
           (resolvedPreset.empty() ? "" : " preset=" + resolvedPreset) +
           (avatar.empty() ? "" : " avatar=" + avatar));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.authored.added", created,
        "authored actor model placed in front of editor camera", 0,
        nlohmann::json{{"map", mapId()}, {"actor_id", created},
                       {"preset_id", resolvedPreset}, {"avatar", avatar},
                       {"limb_count", limbCount},
                       {"actor_object_id", actorObjectId},
                       {"inventory_count", inventoryCount},
                       {"position", {position.x, position.y, position.z}},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.model.spawned", created,
        "authored actor model hierarchy created", 0,
        nlohmann::json{{"map", mapId()}, {"actor_id", created},
                       {"preset_id", resolvedPreset}, {"avatar", avatar},
                       {"limb_count", limbCount},
                       {"actor_object_id", actorObjectId},
                       {"inventory_count", inventoryCount},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return created;
}

std::string MapEditor::addAuthoredActor(const std::string& presetId)
{
    return spawnActorModel({}, presetId);
}

std::string MapEditor::spawnPrimitiveActorModel(const std::string& requestedId)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    pushUndo("add primitive actor");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    std::string resolvedPreset;
    for (const NpcPreset& preset : registry.npcPresets()) {
        if (!preset.enabled) continue;
        resolvedPreset = preset.id;
        break;
    }
    const std::string created = registry.createAuthoredActor(
        resolvedPreset, position, 0.0f, requestedId);
    if (created.empty()) {
        notify("actor id already exists or invalid: " + requestedId);
        return {};
    }
    AuthoredActor* createdActor = registry.findAuthoredActorMutable(created);
    if (!createdActor) return {};
    if (BehaviorProfileRegistry::instance().get("idle"))
        createdActor->behaviorProfile = "idle";

    std::string actorObjectId;
    {
        MapAttachment child;
        child.id = uniqueActorChildId(registry, created, "ActorObject");
        actorObjectId = child.id;
        child.name = "ActorObject";
        child.type = "ActorObject";
        child.parentKind = "authored_actor";
        child.parentId = created;
        child.value = nlohmann::json{
            {"health", {{"maxhp", nullptr}, {"starting_hp", nullptr},
                        {"heal_delay_ticks", 0}, {"heal_amount", 0},
                        {"heal_interval_ticks", 0}}}}.dump();
        registry.attachmentsMutable().push_back(std::move(child));
    }
    std::string defaultWeapon = WeaponRegistry::instance().get("revolver")
        ? "revolver" : std::string();
    if (!defaultWeapon.empty()) {
        MapAttachment entry;
        entry.id = uniqueActorChildId(registry, created, "inventory_1");
        entry.name = defaultWeapon;
        entry.type = "InventoryEntry";
        entry.parentKind = "attachment";
        entry.parentId = actorObjectId;
        int slot = 0;
        if (const WeaponDefinition* def =
                WeaponRegistry::instance().get(defaultWeapon))
            slot = def->slot;
        entry.value = nlohmann::json{{"weapon_id", defaultWeapon},
                                     {"count", 1}, {"slot", slot}}.dump();
        registry.attachmentsMutable().push_back(std::move(entry));
    }
    struct PrimitivePartSpec {
        const char* role;
        glm::vec3 joint;
        glm::vec3 size;
        glm::vec3 offset;
        glm::vec4 color;
    };
    // Z-up humanoid actor centred on the shared Player capsule origin (height
    // ~3.4 m, feet at z=-1.62, head top z=+1.70) so Play Test containment and
    // editor preview agree with the avatar skeleton convention. Joint =
    // attachment localPosition; offset = box centre from joint (limbs hang
    // from shoulder/hip so Luau rotation swings the rendered/colliding box).
    const PrimitivePartSpec specs[] = {
        {"torso", {0.0f, 0.0f, 0.40f}, {0.68f, 1.08f, 1.24f},
         {0.0f, 0.0f, 0.0f}, {0.20f, 0.45f, 0.90f, 1.0f}},
        {"head", {0.0f, 0.0f, 1.02f}, {0.68f, 0.68f, 0.68f},
         {0.0f, 0.0f, 0.34f}, {0.95f, 0.80f, 0.65f, 1.0f}},
        {"leftArm", {0.0f, 0.72f, 0.94f}, {0.36f, 0.36f, 1.16f},
         {0.0f, 0.0f, -0.58f}, {0.20f, 0.45f, 0.90f, 1.0f}},
        {"rightArm", {0.0f, -0.72f, 0.94f}, {0.36f, 0.36f, 1.16f},
         {0.0f, 0.0f, -0.58f}, {0.20f, 0.45f, 0.90f, 1.0f}},
        {"leftLeg", {0.0f, 0.32f, -0.14f}, {0.44f, 0.44f, 1.48f},
         {0.0f, 0.0f, -0.74f}, {0.15f, 0.20f, 0.35f, 1.0f}},
        {"rightLeg", {0.0f, -0.32f, -0.14f}, {0.44f, 0.44f, 1.48f},
         {0.0f, 0.0f, -0.74f}, {0.15f, 0.20f, 0.35f, 1.0f}},
    };
    nlohmann::json partSummaries = nlohmann::json::array();
    int partCount = 0;
    for (const PrimitivePartSpec& spec : specs) {
        MapAttachment part;
        part.id = uniqueActorChildId(registry, created, spec.role);
        part.name = spec.role;
        part.type = "ActorPart";
        part.parentKind = "authored_actor";
        part.parentId = created;
        part.localPosition = spec.joint;
        part.localRotation = glm::vec3(0.0f);
        part.localScale = glm::vec3(1.0f);
        part.value = nlohmann::json{
            {"primitive", true},
            {"shape", "box"},
            {"size", {spec.size.x, spec.size.y, spec.size.z}},
            {"offset", {spec.offset.x, spec.offset.y, spec.offset.z}},
            {"color", {spec.color.r, spec.color.g, spec.color.b, spec.color.a}},
            {"visible", true},
            {"collision", true},
            {"part_name", std::string(spec.role)},
            {"role", std::string(spec.role)}}.dump();
        const std::string partId = part.id;
        registry.attachmentsMutable().push_back(std::move(part));
        partSummaries.push_back({{"id", partId}, {"role", spec.role},
                                 {"size", {spec.size.x, spec.size.y,
                                           spec.size.z}},
                                 {"joint", {spec.joint.x, spec.joint.y,
                                            spec.joint.z}}});
        ++partCount;
    }
    registry.markChanged();
    selectOnly({EditorObjectKind::AuthoredActor, created});
    notify("spawned primitive actor " + created);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.primitive.spawned", created,
        "authored primitive-part actor hierarchy created", 0,
        nlohmann::json{{"map", mapId()}, {"actor_id", created},
                       {"preset_id", resolvedPreset},
                       {"actor_object_id", actorObjectId},
                       {"part_count", partCount},
                       {"parts", partSummaries},
                       {"position", {position.x, position.y, position.z}},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.model.spawned", created,
        "authored actor model hierarchy created", 0,
        nlohmann::json{{"map", mapId()}, {"actor_id", created},
                       {"preset_id", resolvedPreset}, {"avatar", ""},
                       {"limb_count", partCount}, {"primitive", true},
                       {"actor_object_id", actorObjectId},
                       {"inventory_count", defaultWeapon.empty() ? 0 : 1},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return created;
}

bool MapEditor::isActorModelSelection() const
{
    if (mSelection.size() != 1) return false;
    const EditorObjectRef& ref = mSelection.front();
    if (ref.kind != EditorObjectKind::Attachment) return false;
    const MapConfigRegistry& registry = MapConfigRegistry::instance();
    for (const MapAttachment& attachment : registry.attachments())
        if (attachment.id == ref.id)
            return actorModelType(attachment.type) ||
                (attachment.type == "Script" &&
                 attachmentInsideAuthoredActor(attachment, registry));
    return false;
}

bool MapEditor::setSelectedActorChildField(const std::string& field,
                                           const std::string& value)
{
    if (mSelection.empty() ||
        mSelection.front().kind != EditorObjectKind::Attachment) {
        notify("select an actor child object first");
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    MapAttachment* attachment = nullptr;
    for (MapAttachment& candidate : registry.attachmentsMutable())
        if (candidate.id == mSelection.front().id) { attachment = &candidate; break; }
    if (!attachment) return false;
    auto reject = [&](const std::string& reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-editor.actor.field.rejected", attachment->id,
            "actor model field rejected without mutation", 0,
            nlohmann::json{{"map", mapId()}, {"object_id", attachment->id},
                           {"object_type", attachment->type},
                           {"field", field}, {"value", value},
                           {"reason", reason},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        notify("actor field rejected: " + reason);
        return false;
    };
    if (attachment->type == "Script") {
        if (field != "source" && field != "script")
            return reject("unknown_field");
        if (value.empty() || value.size() > 64u * 1024u ||
            value.find('\0') != std::string::npos)
            return reject("invalid_source");
        const std::string beforeValue = attachment->value;
        if (beforeValue == value) return true;
        pushUndo("edit script source");
        attachment->value = value;
        registry.markChanged();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.model.field.changed", attachment->id,
            "actor model child field changed", 0,
            nlohmann::json{{"map", mapId()}, {"object_id", attachment->id},
                           {"object_type", attachment->type},
                           {"field", field}, {"before", beforeValue},
                           {"after", value},
                           {"source_bytes", value.size()},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        notify("Script source updated (" + std::to_string(value.size()) + " bytes)");
        return true;
    }
    if (!actorModelType(attachment->type)) return false;
    if (attachment->type == "ActorPart" || attachment->type == "ActorLimb" ||
        attachment->type == "WeaponPart" || attachment->type == "WeaponModel" ||
        attachment->type == "InventoryEntry") {
        // Handled through JSON value mutation below.
    }
    nlohmann::json doc = attachment->value.empty()
        ? nlohmann::json::object()
        : nlohmann::json::parse(attachment->value, nullptr, false);
    if (doc.is_discarded() || !doc.is_object())
        doc = nlohmann::json::object();
    std::string beforeValue = attachment->value;
    glm::vec3 pendingPosDelta(0.0f);
    if (attachment->type == "ActorPart" || attachment->type == "ActorLimb") {
        if (field == "role") {
            if (!isCanonicalLimbRole(value)) return reject("invalid_limb_role");
            for (const MapAttachment& sibling : registry.attachments()) {
                if (sibling.id == attachment->id || !actorPartType(sibling.type)) continue;
                if (sibling.parentKind != attachment->parentKind ||
                    sibling.parentId != attachment->parentId) continue;
                nlohmann::json sd = nlohmann::json::parse(sibling.value, nullptr, false);
                if (!sd.is_discarded() && sd.is_object() &&
                    sd.value("role", std::string()) == value)
                    return reject("duplicate_limb_role");
            }
            doc["role"] = value;
        } else if (field == "name") {
            if (value.empty() || value.size() > 64 ||
                value.find_first_of(" \t\r\n") != std::string::npos)
                return reject("invalid_part_name");
            for (const MapAttachment& sibling : registry.attachments()) {
                if (sibling.id == attachment->id || !actorPartType(sibling.type)) continue;
                if (sibling.parentKind != attachment->parentKind ||
                    sibling.parentId != attachment->parentId) continue;
                if (sibling.name == value) return reject("duplicate_part_name");
            }
            doc["part_name"] = value;
        } else if (field == "material") {
            if (!materialNameExists(value)) return reject("unknown_material");
            doc["material"] = value;
        } else if (field == "visible") {
            const bool visible = value == "1" || value == "true" ||
                value == "on" || value == "visible";
            const bool off = value == "0" || value == "false" ||
                value == "off" || value == "hidden" || value.empty();
            if (!visible && !off) return reject("invalid_visible");
            doc["visible"] = visible;
        } else if (field == "shape" || field == "size_x" ||
                   field == "size_y" || field == "size_z" ||
                   field == "color_r" || field == "color_g" ||
                   field == "color_b" || field == "offset_x" ||
                   field == "offset_y" || field == "offset_z" ||
                   field == "collision") {
            const bool primitive = doc.value("primitive", false) ||
                (doc.contains("shape") && doc.contains("size"));
            if (!primitive) return reject("not_primitive_part");
            auto parseFloat = [&](float& out) {
                if (value.empty()) return false;
                char* end = nullptr;
                errno = 0;
                out = std::strtof(value.c_str(), &end);
                return errno == 0 && end && *end == '\0' &&
                       std::isfinite(out);
            };
            auto readVec = [&](const char* key, glm::vec3 fallback) {
                if (!doc.contains(key) || !doc[key].is_array() ||
                    doc[key].size() < 3)
                    return fallback;
                return glm::vec3(doc[key][0].get<float>(),
                                 doc[key][1].get<float>(),
                                 doc[key][2].get<float>());
            };
            if (field == "shape") {
                if (value != "box") return reject("unsupported_shape");
                doc["shape"] = value;
                doc["primitive"] = true;
            } else if (field.rfind("size_", 0) == 0) {
                glm::vec3 size = readVec("size", glm::vec3(0.25f));
                float parsed = 0.0f;
                if (!parseFloat(parsed) || parsed < 0.02f || parsed > 20.0f)
                    return reject("invalid_size");
                size[field == "size_x" ? 0 : (field == "size_y" ? 1 : 2)] =
                    parsed;
                doc["size"] = {size.x, size.y, size.z};
            } else if (field.rfind("color_", 0) == 0) {
                auto readColor = [&]() {
                    if (!doc.contains("color") || !doc["color"].is_array() ||
                        doc["color"].size() < 3)
                        return glm::vec4(1.0f);
                    return glm::vec4(doc["color"][0].get<float>(),
                                     doc["color"][1].get<float>(),
                                     doc["color"][2].get<float>(),
                                     doc["color"].size() >= 4
                                         ? doc["color"][3].get<float>() : 1.0f);
                };
                glm::vec4 color = readColor();
                float parsed = 0.0f;
                if (!parseFloat(parsed) || parsed < 0.0f || parsed > 1.0f)
                    return reject("invalid_color");
                const int axis = field == "color_r" ? 0
                    : (field == "color_g" ? 1 : 2);
                color[axis] = parsed;
                doc["color"] = {color.r, color.g, color.b, color.a};
            } else if (field.rfind("offset_", 0) == 0) {
                glm::vec3 offset = readVec("offset", glm::vec3(0.0f));
                float parsed = 0.0f;
                if (!parseFloat(parsed) || parsed < -20.0f || parsed > 20.0f)
                    return reject("invalid_offset");
                offset[field == "offset_x" ? 0
                    : (field == "offset_y" ? 1 : 2)] = parsed;
                doc["offset"] = {offset.x, offset.y, offset.z};
            } else {
                const bool on = value == "1" || value == "true" ||
                    value == "on";
                const bool off = value == "0" || value == "false" ||
                    value == "off";
                if (!on && !off) return reject("invalid_collision");
                doc["collision"] = on;
            }
        } else if (field == "pivot_x" || field == "pivot_y" || field == "pivot_z") {
            float parsed = 0.0f;
            try { parsed = std::stof(value); } catch (...) {
                return reject("invalid_pivot");
            }
            if (!std::isfinite(parsed)) return reject("invalid_pivot");
            glm::vec3 pivot(0.0f);
            if (doc.contains("pivot_local") && doc["pivot_local"].is_array() &&
                doc["pivot_local"].size() >= 3)
                pivot = glm::vec3(doc["pivot_local"][0].get<float>(),
                                  doc["pivot_local"][1].get<float>(),
                                  doc["pivot_local"][2].get<float>());
            const int axis = field == "pivot_x" ? 0 : (field == "pivot_y" ? 1 : 2);
            const glm::vec3 oldPivot = pivot;
            pivot[axis] = parsed;
            // Moving the pivot in mesh-local space shifts the authored pivot
            // position by the same vector in parent space so geometry stays put.
            const glm::mat4 rot = actorPartComposeMatrix(glm::vec3(0.0f),
                attachment->localRotation, attachment->localScale);
            pendingPosDelta = glm::vec3(rot * glm::vec4(pivot - oldPivot, 0.0f));
            doc["pivot_local"] = {pivot.x, pivot.y, pivot.z};
        } else {
            return reject("unknown_field");
        }
    } else if (attachment->type == "ActorObject") {
        if (field == "maxhp" || field == "starting_hp") {
            if (value.empty() || value == "inherit" || value == "null") {
                doc["health"][field] = nullptr;
            } else {
                int parsed = 0;
                if (!parseStrictInt(value, parsed) || parsed < 1)
                    return reject("invalid_" + field);
                doc["health"][field] = parsed;
            }
        } else if (field == "heal_delay_ticks" || field == "heal_amount" ||
                   field == "heal_interval_ticks") {
            int parsed = 0;
            if (!parseStrictInt(value, parsed) || parsed < 0)
                return reject("invalid_" + field);
            doc["health"][field] = parsed;
        } else {
            return reject("unknown_field");
        }
        MapAttachment tentative = *attachment;
        tentative.value = doc.dump();
        AuthoredActorHealthConfig cfg;
        std::string error;
        if (!parseAuthoredActorHealthConfig(tentative, cfg, error))
            return reject(error);
        const AuthoredActor* actor =
            registry.findAuthoredActor(attachment->parentId);
        if (!actor) return reject("actor_not_found");
        std::string roleId;
        for (const NpcPreset& preset : registry.npcPresets())
            if (preset.id == actor->presetId) { roleId = preset.roleId; break; }
        std::vector<MapAttachment> temp = registry.attachments();
        for (MapAttachment& entry : temp)
            if (entry.id == attachment->id) entry.value = tentative.value;
        int maxHp = 0, startHp = 0;
        if (!resolveAuthoredActorSpawnHealth(*actor, roleId, temp,
                                             maxHp, startHp, error))
            return reject(error);
    } else if (attachment->type == "InventoryEntry") {
        if (field == "weapon_id") {
            if (!WeaponRegistry::instance().get(value))
                return reject("unknown_weapon_id");
            doc["weapon_id"] = value;
        } else if (field == "count" || field == "slot") {
            int parsed = 0;
            if (!parseStrictInt(value, parsed))
                return reject("invalid_" + field);
            doc[field] = parsed;
        } else {
            return reject("unknown_field");
        }
        MapAttachment tentative = *attachment;
        tentative.value = doc.dump();
        AuthoredActorInventoryEntry entry;
        std::string error;
        if (!parseAuthoredActorInventoryEntry(tentative, entry, error))
            return reject(error);
        if (!WeaponRegistry::instance().get(entry.weaponId))
            return reject("unknown_weapon_id");
    } else if (attachment->type == "WeaponModel") {
        if (field == "weapon_id") {
            if (!WeaponRegistry::instance().get(value))
                return reject("unknown_weapon_id");
            doc["weapon_id"] = value;
        } else if (field == "model_path") {
            if (!value.empty()) {
                std::error_code ec;
                if (!std::filesystem::is_regular_file(value, ec))
                    return reject("model_path_not_found");
            }
            doc["model_path"] = value;
        } else {
            return reject("unknown_field");
        }
    } else if (attachment->type == "WeaponPart") {
        if (field != "role") return reject("unknown_field");
        if (!isWeaponPartRole(value)) return reject("invalid_weapon_part_role");
        for (const MapAttachment& sibling : registry.attachments()) {
            if (sibling.id == attachment->id ||
                sibling.type != "WeaponPart") continue;
            if (sibling.parentKind != attachment->parentKind ||
                sibling.parentId != attachment->parentId) continue;
            nlohmann::json sd = nlohmann::json::parse(sibling.value, nullptr, false);
            if (!sd.is_discarded() && sd.is_object() &&
                sd.value("role", std::string()) == value)
                return reject("duplicate_weapon_part_role");
        }
        doc["role"] = value;
    }
    const std::string afterValue = doc.dump();
    if (afterValue == beforeValue) return true;
    pushUndo("edit actor " + field);
    attachment->value = afterValue;
    if (field == "name") attachment->name = value;
    if (glm::any(glm::notEqual(pendingPosDelta, glm::vec3(0.0f))))
        attachment->localPosition -= pendingPosDelta;
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.model.field.changed", attachment->id,
        "actor model child field changed", 0,
        nlohmann::json{{"map", mapId()}, {"object_id", attachment->id},
                       {"object_type", attachment->type},
                       {"field", field}, {"before", beforeValue},
                       {"after", afterValue},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(attachment->type + " " + field + " = " + value);
    return true;
}

bool MapEditor::selectActorModelChild(const std::string& selector)
{
    if (selector.empty()) return false;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::string actorId;
    if (!mSelection.empty() &&
        mSelection.front().kind == EditorObjectKind::AuthoredActor) {
        actorId = mSelection.front().id;
    } else if (!mSelection.empty() &&
               mSelection.front().kind == EditorObjectKind::Attachment) {
        std::string cursorKind = "attachment";
        std::string cursorId = mSelection.front().id;
        int guard = 0;
        while (guard++ < 64) {
            const MapAttachment* current = nullptr;
            for (const MapAttachment& attachment : registry.attachments())
                if (attachment.id == cursorId) { current = &attachment; break; }
            if (!current) break;
            if (current->parentKind == "authored_actor") {
                actorId = current->parentId;
                break;
            }
            if (current->parentKind != "attachment") break;
            cursorKind = "attachment";
            cursorId = current->parentId;
        }
        (void)cursorKind;
    } else if (mSelection.empty() && selector != "actor") {
        // With no current selection, resolve the selector across authored
        // actors so terminal/GUI actions can re-enter a hierarchy after a
        // delete or project load.
        for (const MapAttachment& attachment : registry.attachments()) {
            nlohmann::json doc = attachment.value.empty()
                ? nlohmann::json::object()
                : nlohmann::json::parse(attachment.value, nullptr, false);
            const std::string role = doc.is_object()
                ? doc.value("role", std::string()) : std::string();
            const std::string partName = doc.is_object()
                ? doc.value("part_name", std::string()) : std::string();
            if (selector != attachment.id && selector != attachment.type &&
                selector != attachment.name && selector != role &&
                selector != partName)
                continue;
            std::string parentKind = attachment.parentKind;
            std::string parentId = attachment.parentId;
            int guard = 0;
            while (guard++ < 64) {
                if (parentKind == "authored_actor") {
                    actorId = parentId;
                    break;
                }
                if (parentKind != "attachment") break;
                const MapAttachment* parent = nullptr;
                for (const MapAttachment& candidate : registry.attachments())
                    if (candidate.id == parentId) { parent = &candidate; break; }
                if (!parent) break;
                parentKind = parent->parentKind;
                parentId = parent->parentId;
            }
            if (!actorId.empty()) break;
        }
    }
    if (actorId.empty() || !registry.findAuthoredActor(actorId)) return false;
    if (selector == "actor") {
        selectOnly({EditorObjectKind::AuthoredActor, actorId});
        return true;
    }
    // Collect direct children and their descendants under the actor.
    std::vector<const MapAttachment*> children;
    for (const MapAttachment& attachment : registry.attachments()) {
        if (attachment.parentKind == "authored_actor" &&
            attachment.parentId == actorId)
            children.push_back(&attachment);
    }
    for (std::size_t i = 0; i < children.size(); ++i) {
        const std::string childId = children[i]->id;
        for (const MapAttachment& attachment : registry.attachments()) {
            if (attachment.parentKind == "attachment" &&
                attachment.parentId == childId &&
                std::find(children.begin(), children.end(), &attachment) ==
                    children.end())
                children.push_back(&attachment);
        }
    }
    for (const MapAttachment* child : children) {
        nlohmann::json doc = child->value.empty()
            ? nlohmann::json::object()
            : nlohmann::json::parse(child->value, nullptr, false);
        std::string role;
        if (!doc.is_discarded() && doc.is_object())
            role = doc.value("role", std::string());
        if (selector == child->id || selector == child->type ||
            selector == child->name ||
            (!role.empty() && selector == role)) {
            selectOnly({EditorObjectKind::Attachment, child->id});
            return true;
        }
    }
    return false;
}

bool MapEditor::probeActorPartPick(const std::string& actorId,
                                   const std::string& partSelector)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const auto& attachments = registry.attachments();
    auto actorIdForAttachment = [&](const std::string& attachmentId) {
        std::string cursorId = attachmentId;
        for (int guard = 0; guard < 64 && !cursorId.empty(); ++guard) {
            const MapAttachment* current = nullptr;
            for (const MapAttachment& candidate : attachments)
                if (candidate.id == cursorId) { current = &candidate; break; }
            if (!current) return std::string();
            if (current->parentKind == "authored_actor") return current->parentId;
            if (current->parentKind != "attachment") return std::string();
            cursorId = current->parentId;
        }
        return std::string();
    };
    std::string targetActorId = actorId;
    std::string selectedAttachmentId;
    if (targetActorId.empty() && mSelection.size() == 1) {
        const EditorObjectRef& ref = mSelection.front();
        if (ref.kind == EditorObjectKind::AuthoredActor) {
            targetActorId = ref.id;
        } else if (ref.kind == EditorObjectKind::Attachment) {
            selectedAttachmentId = ref.id;
            targetActorId = actorIdForAttachment(selectedAttachmentId);
        }
    }
    const auto emitProbe = [&](const std::string& targetId,
                              const std::string& pickedKind,
                              const std::string& pickedId,
                              bool matched, float distance,
                              const std::string& reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.pick.probe", targetActorId,
            "viewport actor part pick identity probe", 0,
            nlohmann::json{{"actor_id", targetActorId},
                           {"expected_part_id", targetId},
                           {"selector", partSelector},
                           {"picked_kind", pickedKind},
                           {"picked_id", pickedId},
                           {"matched", matched},
                           {"distance", distance},
                           {"reason", reason},
                           {"pick_bounds", sActorLimbPickBounds.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    };
    if (targetActorId.empty() || !registry.findAuthoredActor(targetActorId)) {
        emitProbe({}, {}, {}, false, 0.0f, "no_actor");
        return false;
    }
    const MapAttachment* target = nullptr;
    for (const MapAttachment& attachment : attachments) {
        if (!actorPartType(attachment.type)) continue;
        if (actorIdForAttachment(attachment.id) != targetActorId) continue;
        if (!partSelector.empty()) {
            nlohmann::json doc = attachment.value.empty()
                ? nlohmann::json::object()
                : nlohmann::json::parse(attachment.value, nullptr, false);
            const std::string role = doc.is_object()
                ? doc.value("role", std::string()) : std::string();
            const std::string partName = doc.is_object()
                ? doc.value("part_name", std::string()) : std::string();
            if (partSelector != attachment.id &&
                partSelector != attachment.name &&
                partSelector != role && partSelector != partName)
                continue;
        } else if (!selectedAttachmentId.empty()) {
            if (attachment.id != selectedAttachmentId) continue;
        }
        target = &attachment;
        break;
    }
    if (!target) {
        emitProbe({}, {}, {}, false, 0.0f, "part_not_found");
        return false;
    }
    const ActorLimbPickBounds* bounds = nullptr;
    for (const ActorLimbPickBounds& candidate : sActorLimbPickBounds) {
        if (candidate.actorId != targetActorId ||
            candidate.attachmentId != target->id) continue;
        bounds = &candidate;
        break;
    }
    if (!bounds) {
        emitProbe(target->id, {}, {}, false, 0.0f, "no_pick_bounds");
        return false;
    }
    const glm::vec3 center = glm::vec3(
        bounds->world * glm::vec4((bounds->min + bounds->max) * 0.5f, 1.0f));
    const glm::vec3 origin = THE_CAMERA.pos;
    const glm::vec3 delta = center - origin;
    const float length = glm::length(delta);
    if (length <= 1e-5f) {
        emitProbe(target->id, {}, {}, false, 0.0f, "degenerate_ray");
        return false;
    }
    EditorObjectRef hit;
    float distance = 0.0f;
    const bool hitOk = pickAtRay(origin, delta / length, hit, distance);
    const bool matched = hitOk && hit.kind == EditorObjectKind::Attachment &&
        hit.id == target->id;
    if (matched) selectOnly(hit);
    emitProbe(target->id, hitOk ? kindName(hit.kind) : std::string(),
              hitOk ? hit.id : std::string(), matched, distance,
              matched ? "matched" : (hitOk ? "different_identity" : "miss"));
    return matched;
}

std::string MapEditor::addActorChildForSelected(const std::string& type)
{
    if (mSelection.empty()) return {};
    const EditorObjectRef parentRef = mSelection.front();
    const std::string normalized = normalizeChildType(type);
    if (parentRef.kind != EditorObjectKind::Attachment &&
        !(parentRef.kind == EditorObjectKind::AuthoredActor &&
          (normalized == "WeaponModel" || normalized == "ActorPart" ||
           normalized == "Script")))
        return {};
    std::string error;
    std::string parentType;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    for (const MapAttachment& attachment : registry.attachments())
        if (attachment.id == parentRef.id) { parentType = attachment.type; break; }
    if (parentType.empty() && parentRef.kind == EditorObjectKind::AuthoredActor)
        parentType = "AuthoredActor";
    if (parentType.empty()) return {};
    if (normalized == "InventoryEntry" && parentType == "ActorObject") {
        std::string weaponId = WeaponRegistry::instance().get("revolver")
            ? "revolver" : std::string();
        if (weaponId.empty()) {
            const auto ids = WeaponRegistry::instance().getAllIds();
            if (!ids.empty()) weaponId = ids.front();
        }
        if (weaponId.empty()) {
            notify("no weapon definitions available");
            return {};
        }
        const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
        const std::string value = nlohmann::json{
            {"weapon_id", weaponId}, {"count", 1},
            {"slot", def ? def->slot : 0}}.dump();
        const std::string created = createAuthoredChild(
            "attachment", parentRef.id, "InventoryEntry", {}, glm::vec3(0.0f),
            value, error);
        if (!created.empty()) selectOnly({EditorObjectKind::Attachment, created});
        return created;
    }
    if (normalized == "WeaponModel") {
        std::string weaponId = WeaponRegistry::instance().get("revolver")
            ? "revolver" : std::string();
        if (weaponId.empty()) {
            const auto ids = WeaponRegistry::instance().getAllIds();
            if (!ids.empty()) weaponId = ids.front();
        }
        if (weaponId.empty()) {
            notify("no weapon definitions available");
            return {};
        }
        const std::string value = nlohmann::json{
            {"weapon_id", weaponId}, {"model_path", ""}}.dump();
        const std::string created = createAuthoredChild(
            "authored_actor", parentRef.id, "WeaponModel", {}, glm::vec3(0.0f),
            value, error);
        if (!created.empty()) selectOnly({EditorObjectKind::Attachment, created});
        return created;
    }
    if (normalized == "WeaponPart") {
        std::string role;
        for (const char* candidate : kWeaponPartRoles) {
            bool exists = false;
            for (const MapAttachment& attachment : registry.attachments()) {
                if (attachment.type != "WeaponPart" ||
                    attachment.parentId != parentRef.id) continue;
                nlohmann::json doc = nlohmann::json::parse(
                    attachment.value, nullptr, false);
                if (!doc.is_discarded() && doc.is_object() &&
                    doc.value("role", std::string()) == candidate) {
                    exists = true;
                    break;
                }
            }
            if (!exists) { role = candidate; break; }
        }
        if (role.empty()) {
            notify("all weapon parts already exist");
            return {};
        }
        const std::string value = nlohmann::json{{"role", role}}.dump();
        const std::string created = createAuthoredChild(
            "attachment", parentRef.id, "WeaponPart", {}, glm::vec3(0.0f),
            value, error);
        if (!created.empty()) selectOnly({EditorObjectKind::Attachment, created});
        return created;
    }
    if (normalized == "ActorPart") {
        // Primitive-part authoring default: one editable box ActorPart under
        // the selected actor/part, unique node name.
        std::string partName = "part_1";
        for (int n = 1; n < 256; ++n) {
            partName = "part_" + std::to_string(n);
            bool taken = false;
            for (const MapAttachment& attachment : registry.attachments()) {
                if (!actorPartIsPrimitive(attachment)) continue;
                nlohmann::json doc = nlohmann::json::parse(
                    attachment.value, nullptr, false);
                if (!doc.is_discarded() && doc.is_object() &&
                    (doc.value("part_name", std::string()) == partName ||
                     doc.value("role", std::string()) == partName)) {
                    taken = true;
                    break;
                }
            }
            if (!taken) break;
        }
        const std::string value = nlohmann::json{
            {"primitive", true}, {"shape", "box"},
            {"size", {0.25, 0.25, 0.25}},
            {"offset", {0.0, 0.0, 0.0}},
            {"color", {0.8, 0.3, 0.3, 1.0}},
            {"visible", true}, {"collision", true},
            {"part_name", partName}}.dump();
        const std::string parentKind =
            parentRef.kind == EditorObjectKind::AuthoredActor
                ? "authored_actor" : "attachment";
        const std::string created = createAuthoredChild(
            parentKind, parentRef.id, "ActorPart", {}, glm::vec3(0.0f, 0.0f, 1.0f),
            value, error);
        if (!created.empty()) selectOnly({EditorObjectKind::Attachment, created});
        return created;
    }
    if (parentType == "AuthoredActor" || parentType == "WeaponModel" ||
        parentType == "ActorLimb" || parentType == "ActorPart" ||
        parentType == "ActorObject" || parentType == "WeaponPart") {
        std::string value;
        if (normalized == "Script") {
            value = "-- @bind world\n-- @capabilities log.info\n"
                    "mimita.log.info(\"actor model child script started\")\n";
        } else if (normalized == "CosmeticEffect") {
            value = nlohmann::json{{"enabled", true}, {"x", 0.0}, {"y", 0.0},
                                   {"z", 2.0}, {"radius", 10.0},
                                   {"lifetime", 1.0},
                                   {"preset", "spark_burst"}}.dump();
        }
        const std::string parentKind =
            parentRef.kind == EditorObjectKind::AuthoredActor
                ? "authored_actor" : "attachment";
        const std::string created = createAuthoredChild(
            parentKind, parentRef.id, normalized, {}, glm::vec3(0.0f),
            value, error);
        if (!created.empty()) {
            selectOnly({EditorObjectKind::Attachment, created});
            mExpandedObjects[parentRef.id] = true;
            if (normalized == "Script")
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.actor.script.added", parentRef.id,
                    "Luau script attached to authored actor hierarchy", 0,
                    nlohmann::json{{"map", mapId()},
                                   {"parent_kind", parentKind},
                                   {"parent_id", parentRef.id},
                                   {"script_id", created},
                                   {"source_bytes", value.size()},
                                   {"revision", registry.revision()}},
                    __FILE__, __LINE__, __FUNCTION__);
        }
        return created;
    }
    return {};
}

bool MapEditor::setSelectedAuthoredActorField(const std::string& field,
                                              const std::string& value)
{
    if (mSelection.empty() ||
        mSelection.front().kind != EditorObjectKind::AuthoredActor) {
        notify("select an authored actor first");
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const AuthoredActor* current =
        registry.findAuthoredActor(mSelection.front().id);
    if (!current) return false;
    AuthoredActor next = *current;
    std::string beforeValue;
    if (field == "preset") {
        if (!value.empty()) {
            bool found = false;
            for (const NpcPreset& preset : registry.npcPresets())
                if (preset.id == value) { found = true; break; }
            if (!found) {
                notify("npc preset not found: " + value);
                return false;
            }
        }
        beforeValue = current->presetId;
        next.presetId = value;
    } else if (field == "behavior") {
        if (!value.empty() && !BehaviorProfileRegistry::instance().get(value)) {
            notify("behavior profile not found: " + value);
            return false;
        }
        beforeValue = current->behaviorProfile;
        next.behaviorProfile = value;
    } else if (field == "avatar") {
        if (!value.empty()) {
            const std::vector<std::string> avatars =
                AvatarSystem::instance().listAvatars();
            if (std::find(avatars.begin(), avatars.end(), value) == avatars.end()) {
                notify("avatar not found: " + value);
                return false;
            }
        }
        beforeValue = current->avatar;
        next.avatar = value;
    } else if (field == "enabled") {
        beforeValue = current->enabled ? "1" : "0";
        next.enabled = value == "1" || value == "true" || value == "on";
    } else if (field == "player_character") {
        const bool on = value == "1" || value == "true" || value == "on";
        const bool off = value == "0" || value == "false" || value == "off";
        if (!on && !off) {
            notify("player_character expects 0 or 1");
            return false;
        }
        if (on) {
            for (const AuthoredActor& other : registry.authoredActors()) {
                if (other.id == current->id || !other.playerCharacter) continue;
                notify("another actor is already the playable character: " + other.id);
                return false;
            }
        }
        beforeValue = current->playerCharacter ? "1" : "0";
        next.playerCharacter = on;
    } else {
        notify("unknown actor field: " + field);
        return false;
    }
    const std::string afterValue = field == "preset" ? next.presetId :
        field == "behavior" ? next.behaviorProfile :
        field == "avatar" ? next.avatar :
        field == "player_character" ? (next.playerCharacter ? "1" : "0") :
        (next.enabled ? "1" : "0");
    if (beforeValue == afterValue) return true;
    pushUndo("edit actor " + field);
    *registry.findAuthoredActorMutable(mSelection.front().id) = next;
    registry.markChanged();
    const NpcPreset* preset = nullptr;
    if (!next.presetId.empty()) {
        for (const NpcPreset& candidate : registry.npcPresets()) {
            if (candidate.id != next.presetId) continue;
            preset = &candidate;
            break;
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.field.changed", mSelection.front().id,
        "authored actor inspector field changed", 0,
        nlohmann::json{{"map", mapId()}, {"actor_id", mSelection.front().id},
                       {"field", field}, {"before", beforeValue},
                       {"after", afterValue},
                       {"preset_id", next.presetId},
                       {"behavior_profile", next.behaviorProfile},
                       {"avatar", next.avatar},
                       {"preset_role", preset ? preset->roleId : std::string()},
                       {"preset_movement",
                        preset ? preset->movementProfile : std::string()},
                       {"preset_appearance",
                        preset ? preset->appearance : std::string()},
                       {"preset_animation",
                        preset ? preset->animation : std::string()},
                       {"enabled", next.enabled},
                       {"player_character", next.playerCharacter},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("actor " + field + " = " + afterValue);
    syncPropertyPositionFields();
    return true;
}

bool MapEditor::cycleSelectedAuthoredActorField(const std::string& field)
{
    if (mSelection.empty() ||
        mSelection.front().kind != EditorObjectKind::AuthoredActor) {
        notify("select an authored actor first");
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const AuthoredActor* actor =
        registry.findAuthoredActor(mSelection.front().id);
    if (!actor) return false;
    if (field == "enabled")
        return setSelectedAuthoredActorField(field, actor->enabled ? "0" : "1");
    std::vector<std::string> choices{""};
    std::string current;
    if (field == "preset") {
        for (const NpcPreset& preset : registry.npcPresets())
            if (preset.enabled) choices.push_back(preset.id);
        current = actor->presetId;
    } else if (field == "behavior") {
        for (const BehaviorProfileDefinition& profile :
             BehaviorProfileRegistry::instance().all())
            choices.push_back(profile.id);
        current = actor->behaviorProfile;
    } else if (field == "avatar") {
        std::vector<std::string> avatars = AvatarSystem::instance().listAvatars();
        std::sort(avatars.begin(), avatars.end());
        avatars.erase(std::unique(avatars.begin(), avatars.end()), avatars.end());
        for (const std::string& avatar : avatars)
            if (!avatar.empty()) choices.push_back(avatar);
        current = actor->avatar;
    } else {
        notify("unknown actor field: " + field);
        return false;
    }
    auto it = std::find(choices.begin(), choices.end(), current);
    if (it == choices.end() || std::next(it) == choices.end())
        return setSelectedAuthoredActorField(field, choices.front());
    return setSelectedAuthoredActorField(field, *std::next(it));
}

std::string MapEditor::addChunk(const std::string& id)
{
    return addChunkWithFootprint(id, glm::vec3(10.0f, 10.0f, 4.0f));
}

std::string MapEditor::addChunkWithFootprint(const std::string& id,
                                             const glm::vec3& footprint)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::string created = id;
    if (created.empty()) {
        size_t next = registry.chunks().size() + 1;
        do {
            created = "chunk" + std::to_string(next++);
        } while (std::any_of(registry.chunks().begin(), registry.chunks().end(),
                             [&](const AuthoredChunk& chunk) {
                                 return chunk.id == created;
                             }));
    }
    for (const AuthoredChunk& existing : registry.chunks())
        if (existing.id == created) {
            notify("chunk id already exists: " + created);
            return {};
        }

    const float width = std::max(0.5f, footprint.x);
    const float depth = std::max(0.5f, footprint.y);
    const float height = std::max(0.5f, footprint.z);
    const float halfW = width * 0.5f;
    const float halfD = depth * 0.5f;

    pushUndo("add chunk");
    AuthoredChunk chunk;
    chunk.id = created;
    chunk.boundsMin = {-halfW, -halfD, -0.5f};
    chunk.boundsMax = {halfW, halfD, height};
    ChunkPart floor;
    floor.id = "floor";
    floor.kind = "floor";
    floor.position = {0.0f, 0.0f, -0.25f};
    floor.size = {width, depth, 0.5f};
    chunk.parts.push_back(floor);
    for (const char* side : {"east", "west", "north", "south"}) {
        AuthoredChunkConnector connector;
        connector.id = std::string(side) + "_" + created;
        connector.side = side;
        connector.role = "bidirectional";
        connector.orientation = "doorway";
        connector.position =
            side == std::string("east") ? glm::vec3(halfW, 0, 0) :
            side == std::string("west") ? glm::vec3(-halfW, 0, 0) :
            side == std::string("north") ? glm::vec3(0, halfD, 0) :
                                           glm::vec3(0, -halfD, 0);
        chunk.connectors.push_back(connector);
    }
    registry.chunksMutable().push_back(std::move(chunk));
    registry.markChanged();
    previewChunk(created);
    selectOnly({EditorObjectKind::ChunkPart, created + "/floor"});
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.chunk.added", created, "chunk added through map editor", 0,
        {{"chunk", created}, {"parts", 1}, {"connectors", 4}, {"spawns", 0},
         {"footprint", {width, depth, height}}},
        __FILE__, __LINE__, __func__);
    logEditorScene(currentWorldProjectId(), mapId(), "add-chunk");
    notify("added chunk " + created);
    return created;
}

std::string MapEditor::addChunkPart(const std::string& kind)
{
    if (!mChunkPreviewValid) {
        notify("preview or select a chunk first");
        return {};
    }
    AuthoredChunk* chunk = nullptr;
    for (AuthoredChunk& candidate : MapConfigRegistry::instance().chunksMutable())
        if (candidate.id == mChunkPreviewChunkId) { chunk = &candidate; break; }
    if (!chunk) return {};
    std::string id;
    size_t next = chunk->parts.size() + 1;
    do {
        id = kind + std::to_string(next++);
    } while (std::any_of(chunk->parts.begin(), chunk->parts.end(),
                         [&](const ChunkPart& part) { return part.id == id; }));
    pushUndo("add chunk part");
    ChunkPart part;
    part.id = id;
    part.kind = kind;
    part.position = {0.0f, 0.0f, kind == "wall" ? 1.0f : 0.5f};
    part.size = kind == "wall" ? glm::vec3(2.0f, 0.25f, 2.0f)
                                 : glm::vec3(1.0f);
    chunk->parts.push_back(part);
    MapConfigRegistry::instance().markChanged();
    selectOnly({EditorObjectKind::ChunkPart, chunk->id + "/" + id});
    refreshPreviewChunk();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.chunk-part.added", chunk->id,
        "chunk part added through map editor", 0,
        {{"chunk", chunk->id}, {"part", id}, {"kind", kind},
         {"position", {part.position.x, part.position.y, part.position.z}},
         {"size", {part.size.x, part.size.y, part.size.z}}},
        __FILE__, __LINE__, __func__);
    notify("added " + id + " to " + chunk->id);
    return id;
}

bool MapEditor::addConnector(const std::string& side)
{
    if (!mChunkPreviewValid) {
        notify("preview or select a chunk first");
        return false;
    }
    AuthoredChunk* chunk = nullptr;
    for (AuthoredChunk& candidate : MapConfigRegistry::instance().chunksMutable())
        if (candidate.id == mChunkPreviewChunkId) { chunk = &candidate; break; }
    if (!chunk) return false;
    if (side != "east" && side != "west" && side != "north" && side != "south") {
        notify("connector side must be east, west, north, or south");
        return false;
    }
    pushUndo("add connector");
    AuthoredChunkConnector connector;
    size_t next = chunk->connectors.size() + 1;
    do {
        connector.id = side + std::to_string(next++);
    } while (std::any_of(chunk->connectors.begin(), chunk->connectors.end(),
                         [&](const AuthoredChunkConnector& existing) {
                             return existing.id == connector.id;
                         }));
    connector.side = side;
    connector.role = "bidirectional";
    connector.orientation = "doorway";
    connector.position = side == "east" ? glm::vec3(5, 0, 0) :
        side == "west" ? glm::vec3(-5, 0, 0) :
        side == "north" ? glm::vec3(0, 5, 0) : glm::vec3(0, -5, 0);
    chunk->connectors.push_back(connector);
    MapConfigRegistry::instance().markChanged();
    selectOnly({EditorObjectKind::ChunkConnector, chunk->id + "/" + connector.id});
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.connector.added", chunk->id,
        "chunk connector added through map editor", 0,
        {{"chunk", chunk->id}, {"connector", connector.id},
         {"side", connector.side}, {"role", connector.role},
         {"position", {connector.position.x, connector.position.y,
                       connector.position.z}},
         {"radius", connector.radius}},
        __FILE__, __LINE__, __func__);
    notify("added connector " + connector.id);
    return true;
}

std::string MapEditor::addChunkSpawn(const std::string& allowedActors)
{
    if (!mChunkPreviewValid) {
        notify("preview or select a chunk first");
        return {};
    }
    AuthoredChunk* chunk = nullptr;
    for (AuthoredChunk& candidate : MapConfigRegistry::instance().chunksMutable())
        if (candidate.id == mChunkPreviewChunkId) { chunk = &candidate; break; }
    if (!chunk) return {};
    std::string id;
    size_t next = chunk->spawnPoints.size() + 1;
    do {
        id = "spawn" + std::to_string(next++);
    } while (std::any_of(chunk->spawnPoints.begin(), chunk->spawnPoints.end(),
                         [&](const ChunkSpawnPoint& spawn) {
                             return spawn.id == id;
                         }));
    pushUndo("add chunk spawn");
    ChunkSpawnPoint spawn;
    spawn.id = id;
    spawn.position = glm::vec3(0.0f, 0.0f, 0.5f);
    spawn.radius = 0.5f;
    spawn.allowedActors =
        (allowedActors == "human" || allowedActors == "npc") ? allowedActors
                                                             : "any";
    chunk->spawnPoints.push_back(spawn);
    MapConfigRegistry::instance().markChanged();
    selectOnly({EditorObjectKind::ChunkSpawn, chunk->id + "/" + id});
    refreshPreviewChunk();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.chunk-spawn-added", chunk->id,
        "chunk spawn anchor added", 0,
        {{"chunk", chunk->id}, {"spawn", id},
         {"allowed_actors", spawn.allowedActors},
         {"position", {spawn.position.x, spawn.position.y, spawn.position.z}},
         {"radius", spawn.radius}},
        __FILE__, __LINE__, __func__);
    notify("added spawn " + id + " to " + chunk->id);
    return id;
}

void MapEditor::openContextMenu(const EditorObjectRef& target)
{
    mContextMenuTarget = target;
    mContextMenuRoot = false;
    mContextMenuOpen = true;
    mAddObjectMenuOpen = false;
    mAddObjectHoverTicks = 0;
    mAddObjectHoverActive = false;
    mAddObjectSearchFocused = false;
    mAddObjectScroll.scrollY = 0.0f;
    mContextMenuPos = cursorScreen(nullptr, mMouseX, mMouseY);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.context_menu", target.id, "object context menu opened", 0,
        {{"kind", kindName(target.kind)}, {"id", target.id},
         {"cursor", {mContextMenuPos.x, mContextMenuPos.y}}},
        __FILE__, __LINE__, __func__);
}

void MapEditor::openWorldContextMenu()
{
    mContextMenuTarget = {EditorObjectKind::Entity, ""};
    mContextMenuRoot = true;
    mContextMenuOpen = true;
    mAddObjectMenuOpen = false;
    mAddObjectHoverTicks = 0;
    mAddObjectHoverActive = false;
    mAddObjectSearchFocused = false;
    mAddObjectScroll.scrollY = 0.0f;
    mContextMenuPos = cursorScreen(nullptr, mMouseX, mMouseY);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.context_menu", "world", "world-root context menu opened", 0,
        {{"kind", "world"}, {"id", ""},
         {"cursor", {mContextMenuPos.x, mContextMenuPos.y}}},
        __FILE__, __LINE__, __func__);
}

static std::string normalizeChildType(const std::string& raw)
{
    std::string lower = raw;
    std::transform(lower.begin(), lower.end(), lower.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    if (lower == "propertytrack" || lower == "property_track") return "PropertyTrack";
    if (lower == "attachment") return "Attachment";
    if (lower == "rope") return "Rope";
    if (lower == "spring") return "Spring";
    if (lower == "rod") return "Rod";
    if (lower == "weld") return "Weld";
    if (lower == "motor") return "Motor";
    if (lower == "model") return "Model";
    if (lower == "tool") return "Tool";
    if (lower == "screengui" || lower == "screen_gui") return "ScreenGui";
    if (lower == "frame") return "Frame";
    if (lower == "label") return "Label";
    if (lower == "button") return "Button";
    if (lower == "cosmeticeffect" || lower == "cosmetic_effect" ||
        lower == "effect") return "CosmeticEffect";
    if (lower == "script") return "Script";
    if (lower == "tag") return "Tag";
    if (lower == "boolvalue" || lower == "bool") return "BoolValue";
    if (lower == "intvalue" || lower == "int") return "IntValue";
    if (lower == "stringvalue" || lower == "string") return "StringValue";
    if (lower == "actorlimb" || lower == "actor_limb" || lower == "limb") return "ActorLimb";
    if (lower == "actorpart" || lower == "actor_part") return "ActorPart";
    if (lower == "actorobject" || lower == "actor_object") return "ActorObject";
    if (lower == "inventoryentry" || lower == "inventory_entry" || lower == "inventory") return "InventoryEntry";
    if (lower == "weaponmodel" || lower == "weapon_model") return "WeaponModel";
    if (lower == "weaponpart" || lower == "weapon_part") return "WeaponPart";
    return {};
}

std::string MapEditor::createAuthoredChild(const std::string& parentKind,
                                           const std::string& parentId,
                                           const std::string& type,
                                           const std::string& requestedId,
                                           const glm::vec3& localPosition,
                                           const std::string& value,
                                           std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const std::string normalizedType = normalizeChildType(type);
    if (normalizedType.empty()) {
        error = "unsupported_child_type";
        return {};
    }
    if (parentId.empty() || parentKind.empty()) {
        error = "parent_required";
        return {};
    }
    bool parentFound = parentKind == "block" && registry.findBlock(parentId) != nullptr;
    if (!parentFound && registry.findEntity(parentId) != nullptr)
        parentFound = true;
    if (!parentFound && registry.findAuthoredActor(parentId) != nullptr)
        parentFound = true;
    if (!parentFound && registry.findVehicle(parentId) != nullptr)
        parentFound = true;
    if (!parentFound && registry.findGLBObjectOverride(parentId) != nullptr)
        parentFound = true;
    if (!parentFound && parentKind == "chunk_part") {
        const std::size_t slash = parentId.find('/');
        if (slash != std::string::npos) {
            const std::string chunkId = parentId.substr(0, slash);
            const std::string partId = parentId.substr(slash + 1);
            for (const AuthoredChunk& chunk : registry.chunks()) {
                if (chunk.id != chunkId) continue;
                for (const ChunkPart& part : chunk.parts)
                    if (part.id == partId) parentFound = true;
            }
        }
    }
    if (!parentFound)
        for (const MapAttachment& candidate : registry.attachments())
            if (candidate.id == parentId) { parentFound = true; break; }
    if (!parentFound) {
        error = "parent_not_found";
        return {};
    }
    std::string id = requestedId;
    const auto idExists = [&](const std::string& candidate) {
        if (candidate.empty() || registry.findBlock(candidate) ||
            registry.findConstraint(candidate) || registry.findEntity(candidate) ||
            registry.findVehicle(candidate) || registry.findObjectGroup(candidate) ||
            registry.findPayloadRoutePoint(candidate) ||
            registry.findSite(candidate) ||
            registry.findAuthoredActor(candidate))
            return true;
        for (const MapAttachment& attachment : registry.attachments())
            if (attachment.id == candidate) return true;
        return false;
    };
    if (id.empty()) {
        const std::string prefix = normalizedType == "Attachment"
            ? "attachment"
            : normalizedType == "ActorLimb" ? "limb"
            : normalizedType == "InventoryEntry" ? "inventory"
            : normalizedType == "WeaponPart" ? "weaponpart"
            : std::string("child");
        id = registry.uniqueId(prefix);
        while (idExists(id)) id = registry.uniqueId(prefix);
    } else if (idExists(id)) {
        error = "duplicate_id";
        return {};
    }
    if (!std::isfinite(localPosition.x) || !std::isfinite(localPosition.y) ||
        !std::isfinite(localPosition.z)) {
        error = "invalid_transform";
        return {};
    }
    pushUndo("add " + normalizedType + " " + id);
    MapAttachment attachment;
    attachment.id = id;
    attachment.name = normalizedType;
    attachment.type = normalizedType;
    attachment.parentKind = parentKind;
    attachment.parentId = parentId;
    attachment.localPosition = localPosition;
    attachment.localScale = glm::vec3(1.0f);
    attachment.value = value;
    if (normalizedType == "Script" && attachment.value.empty())
        attachment.value =
            "-- @bind world\n-- @capabilities log.info\n"
            "mimita.log.info(\"Script started\")\n";
    registry.attachmentsMutable().push_back(attachment);
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object.spawned", id,
        "authored child object created through shared editor owner", 0,
        nlohmann::json{{"map", mapId()}, {"id", id},
                       {"type", normalizedType},
                       {"parent_kind", parentKind}, {"parent_id", parentId},
                       {"local_position", {localPosition.x, localPosition.y,
                                           localPosition.z}},
                       {"value", value},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return id;
}

bool MapEditor::reparentAuthoredChild(const std::string& id,
                                      const std::string& parentKind,
                                      const std::string& parentId,
                                      std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    MapAttachment* child = nullptr;
    for (MapAttachment& attachment : registry.attachmentsMutable())
        if (attachment.id == id) { child = &attachment; break; }
    if (!child) { error = "child_not_found"; return false; }
    if (id == parentId) { error = "parent_cycle"; return false; }
    std::string cursorId = parentId;
    std::string cursorKind = parentKind;
    int guard = 0;
    while (cursorKind == "attachment" && guard++ < 128) {
        if (cursorId == id) { error = "parent_cycle"; return false; }
        const MapAttachment* cursor = nullptr;
        for (const MapAttachment& attachment : registry.attachments())
            if (attachment.id == cursorId) { cursor = &attachment; break; }
        if (!cursor) { error = "parent_not_found"; return false; }
        cursorId = cursor->parentId;
        cursorKind = cursor->parentKind;
    }
    bool parentExists = (parentKind == "block" &&
                         registry.findBlock(parentId) != nullptr) ||
                        (parentKind == "authored_actor" &&
                         registry.findAuthoredActor(parentId) != nullptr) ||
                        (parentKind == "entity" &&
                         registry.findEntity(parentId) != nullptr);
    if (!parentExists)
        for (const MapAttachment& attachment : registry.attachments())
            if (attachment.id == parentId) { parentExists = true; break; }
    if (!parentExists) { error = "parent_not_found"; return false; }
    // R-MAP-EDITOR-OBJECT-01: preserve the child's world position across a
    // parent change by rebasing localPosition against the new parent world.
    const glm::vec3 childWorld = attachmentWorldPosition(*child);
    glm::vec3 parentWorld(0.0f);
    if (parentKind == "block") {
        if (const AuthoredBlock* parent = registry.findBlock(parentId))
            parentWorld = parent->position;
    } else if (parentKind == "authored_actor") {
        if (const AuthoredActor* parent = registry.findAuthoredActor(parentId))
            parentWorld = parent->position;
    } else if (parentKind == "attachment") {
        for (const MapAttachment& candidate : registry.attachments())
            if (candidate.id == parentId) {
                parentWorld = attachmentWorldPosition(candidate);
                break;
            }
    }
    pushUndo("reparent " + id);
    child->parentKind = parentKind;
    child->parentId = parentId;
    child->localPosition = childWorld - parentWorld;
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object.reparented", id, "authored child reparented preserving world position",
        0,
        nlohmann::json{{"map", mapId()}, {"id", id},
                       {"old_world_position", {childWorld.x, childWorld.y, childWorld.z}},
                       {"parent_kind", parentKind}, {"parent_id", parentId},
                       {"local_position", {child->localPosition.x,
                                           child->localPosition.y,
                                           child->localPosition.z}},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool MapEditor::unparentAuthoredChild(const std::string& id, std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    for (MapAttachment& attachment : registry.attachmentsMutable()) {
        if (attachment.id != id) continue;
        const glm::vec3 world = attachmentWorldPosition(attachment);
        pushUndo("unparent " + id);
        attachment.parentKind = "world";
        attachment.parentId.clear();
        attachment.localPosition = world;
        registry.markChanged();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.object.reparented", id,
            "authored child unparented preserving world position", 0,
            nlohmann::json{{"map", mapId()}, {"id", id},
                           {"parent_kind", "world"}, {"parent_id", ""},
                           {"world_position", {world.x, world.y, world.z}},
                           {"local_position", {world.x, world.y, world.z}},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        return true;
    }
    error = "child_not_found";
    return false;
}

bool MapEditor::setAuthoredChildTransform(const std::string& id,
                                          const glm::vec3& localPosition,
                                          const glm::vec3& localRotation,
                                          const glm::vec3& localScale,
                                          std::string& error)
{
    if (!std::isfinite(localPosition.x) || !std::isfinite(localPosition.y) ||
        !std::isfinite(localPosition.z) || !std::isfinite(localRotation.x) ||
        !std::isfinite(localRotation.y) || !std::isfinite(localRotation.z) ||
        !std::isfinite(localScale.x) || !std::isfinite(localScale.y) ||
        !std::isfinite(localScale.z)) {
        error = "invalid_transform";
        return false;
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    for (MapAttachment& attachment : registry.attachmentsMutable()) {
        if (attachment.id != id) continue;
        if ((attachment.type == "ActorPart" ||
             attachment.type == "ActorLimb" || attachment.type == "WeaponPart") &&
            (localScale.x <= 0.0f || localScale.y <= 0.0f ||
             localScale.z <= 0.0f)) {
            error = "invalid_scale";
            return false;
        }
        pushUndo("transform " + id);
        attachment.localPosition = localPosition;
        attachment.localRotation = localRotation;
        attachment.localScale = localScale;
        registry.markChanged();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.transform.committed", id,
            "attachment point transform updated", 0,
            nlohmann::json{{"map_id", mapId()}, {"kind", "attachment"},
                           {"id", id},
                           {"to_transform", {localPosition.x, localPosition.y,
                                             localPosition.z}},
                           {"rotation", {localRotation.x, localRotation.y,
                                         localRotation.z}},
                           {"scale", {localScale.x, localScale.y, localScale.z}},
                           {"revision", registry.revision()},
                           {"result", "applied"}},
            __FILE__, __LINE__, __FUNCTION__);
        return true;
    }
    error = "attachment_not_found";
    return false;
}

bool MapEditor::setConstraintEndpoints(const std::string& id,
                                       const std::string& from,
                                       const std::string& to,
                                       std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    AuthoredConstraint* constraint = registry.findConstraintMutable(id);
    if (!constraint) { error = "constraint_not_found"; return false; }
    const std::string kind = constraint->kind;
    const auto reject = [&](const std::string& reason,
                            const std::string& detail) {
        error = detail;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-editor.constraint.rejected", id, detail, 0,
            nlohmann::json{{"map", mapId()}, {"constraint_id", id},
                           {"constraint_type", kind},
                           {"from", from}, {"to", to},
                           {"reason", reason},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        if (kind == "rope") {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map-editor.rope.rejected", id, detail, 0,
                nlohmann::json{{"map", mapId()}, {"rope_id", id},
                               {"from", from}, {"to", to},
                               {"reason", reason}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return false;
    };
    if (from.empty() || to.empty() || from == to)
        return reject("invalid_constraint_endpoints",
                      "constraint endpoints must be two distinct object ids");
    AuthoredEndpointFrame fromFrame, toFrame;
    if (!registry.resolveAuthoredEndpoint(from, fromFrame) ||
        !registry.resolveAuthoredEndpoint(to, toFrame))
        return reject("constraint_endpoint_not_found",
                      "constraint endpoint does not resolve to an authored block");
    if (fromFrame.blockId == toFrame.blockId)
        return reject("self_endpoint",
                      "constraint endpoints must belong to two distinct blocks");
    const auto blockDynamic = [&](const std::string& blockId) {
        const AuthoredBlock* block = registry.findBlock(blockId);
        return block && block->enabled && !block->anchored && block->collision;
    };
    if (!blockDynamic(fromFrame.blockId) && !blockDynamic(toFrame.blockId))
        return reject("no_dynamic_endpoint",
                      "constraint requires at least one dynamic endpoint");
    if (registry.constraintEndpointCycle(from, to, id))
        return reject("constraint_cycle",
                      "constraint would form a closed constraint loop");
    pushUndo("edit " + kind + " " + id);
    constraint = registry.findConstraintMutable(id);
    constraint->from = from;
    constraint->to = to;
    registry.markChanged();
    const nlohmann::json fields{
        {"map", mapId()}, {"constraint_id", id},
        {"constraint_type", kind}, {"from", from}, {"to", to},
        {"revision", registry.revision()}};
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.constraint.updated", id,
        "constraint endpoints updated", 0, fields,
        __FILE__, __LINE__, __FUNCTION__);
    if (kind == "rope") {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.rope.updated", id,
            "rope endpoints updated", 0,
            nlohmann::json{{"map", mapId()}, {"rope_id", id},
                           {"from", from}, {"to", to},
                           {"length_m", constraint->length},
                           {"revision", registry.revision()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return true;
}

bool MapEditor::setRopeEndpoints(const std::string& id, const std::string& from,
                                 const std::string& to, float length,
                                 std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const AuthoredConstraint* existing = registry.findConstraint(id);
    if (!existing || existing->kind != "rope") {
        error = "rope_not_found"; return false;
    }
    if (!std::isfinite(length) || length <= 0.0f || length > 100000.0f) {
        error = "invalid_rope_length"; return false;
    }
    if (!setConstraintEndpoints(id, from, to, error)) return false;
    AuthoredConstraint* rope = registry.findConstraintMutable(id);
    if (!rope) { error = "rope_not_found"; return false; }
    rope->length = length;
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.rope.updated", id,
        "rope endpoints and length updated", 0,
        nlohmann::json{{"map", mapId()}, {"rope_id", id},
                       {"from", from}, {"to", to},
                       {"length_m", length},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool MapEditor::setSimulationPaused(bool paused)
{
    mSimulationPaused = paused;
    MimitaEditor::setSimulationPaused(paused);
    if (!paused && !MimitaEditor::authoredPhysicsPreviewActive()) {
        // R-EDITOR-AGENT-03: Play replaces unanchored static preview blocks
        // with their dynamic physical-entity owners in the same editable world.
        MimitaEditor::authoredPhysicsPreviewActive() = true;
        rebuildGeometry();
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        paused ? "map-editor.simulation.paused"
               : "map-editor.simulation.playing", mapId(),
        paused ? "authoritative simulation paused at current tick"
               : "authoritative simulation resumed from paused state",
        0,
        nlohmann::json{{"map", mapId()}, {"paused", paused},
                       {"editor_active", mActive}},
        __FILE__, __LINE__, __FUNCTION__);
    notify(paused ? "simulation paused" : "simulation playing");
    return true;
}

bool MapEditor::simulationPaused() const
{
    return mSimulationPaused;
}

bool MapEditor::setBlockMaterialProperty(const std::string& id,
                                         const std::string& field,
                                         float value, std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    AuthoredBlock* block = nullptr;
    for (AuthoredBlock& candidate : registry.blocksMutable())
        if (candidate.id == id) { block = &candidate; break; }
    if (!block) { error = "block_not_found"; return false; }
    if (!std::isfinite(value)) { error = "invalid_material_value"; return false; }
    pushUndo("material " + field + " " + id);
    if (field == "density") {
        if (value <= 0.0f) { mUndo.pop_back(); mUndoLabels.pop_back(); error = "invalid_density"; return false; }
        block->density = value;
    } else if (field == "mass") {
        if (value <= 0.0f) { mUndo.pop_back(); mUndoLabels.pop_back(); error = "invalid_mass"; return false; }
        block->massOverride = value;
    } else if (field == "friction") {
        if (value < 0.0f || value > 4.0f) { mUndo.pop_back(); mUndoLabels.pop_back(); error = "invalid_friction"; return false; }
        block->friction = value;
    } else if (field == "restitution" || field == "bounciness") {
        if (value < 0.0f || value > 2.0f) { mUndo.pop_back(); mUndoLabels.pop_back(); error = "invalid_restitution"; return false; }
        block->restitution = value;
    } else {
        mUndo.pop_back(); mUndoLabels.pop_back();
        error = "unknown_material_property";
        return false;
    }
    registry.markChanged();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "material.assigned", id,
        "block material property changed", 0,
        nlohmann::json{{"target_kind", "block"}, {"target_id", id},
                       {"field", field}, {"value", value},
                       {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

std::string MapEditor::createAttachment()
{
    if (mSelection.empty()) {
        notify("attachment: select a parent object first");
        return {};
    }
    const EditorObjectRef parent = mSelection.front();
    std::string error;
    const std::string created = createAuthoredChild(
        kindName(parent.kind), parent.id, "Attachment", {},
        glm::vec3(0.0f, 0.0f, 1.0f), {}, error);
    if (created.empty()) {
        notify("attachment failed: " + error);
        return {};
    }
    mExpandedObjects[parent.id] = true;
    ++mExplorerExpandVersion;
    selectOnly({EditorObjectKind::Attachment, created});
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.attachment.added", created,
        "selectable attachment point added", 0,
        nlohmann::json{{"attachment", created}, {"parent_kind", kindName(parent.kind)},
                       {"parent_id", parent.id},
                       {"local_position", {0.0f, 0.0f, 1.0f}},
                       {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("added attachment " + created + " under " + parent.id);
    return created;
}
bool MapEditor::setAttachmentAnchored(bool anchored)
{
    if (mSelection.empty()) return false;
    const EditorObjectRef ref = mSelection.front();
    std::string blockId;
    if (ref.kind == EditorObjectKind::Block) blockId = ref.id;
    else if (ref.kind == EditorObjectKind::Attachment) {
        const MapAttachment* attachment = attachmentFor(ref);
        int guard = 0;
        while (attachment && attachment->parentKind == "attachment" && guard++ < 64) {
            const MapAttachment* parent = nullptr;
            for (const MapAttachment& candidate :
                 MapConfigRegistry::instance().attachments())
                if (candidate.id == attachment->parentId) { parent = &candidate; break; }
            attachment = parent;
        }
        if (attachment && attachment->parentKind == "block")
            blockId = attachment->parentId;
    }
    if (!blockId.empty()) {
        MapConfigRegistry& registry = MapConfigRegistry::instance();
        for (AuthoredBlock& block : registry.blocksMutable()) {
            if (block.id != blockId) continue;
            pushUndo(anchored ? "anchor " + blockId : "unanchor " + blockId);
            block.anchored = anchored;
            registry.markChanged();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.block.anchor", blockId,
                anchored ? "block anchored" : "block unanchored", 0,
                nlohmann::json{{"id", blockId}, {"anchored", anchored},
                               {"revision", registry.revision()}},
                __FILE__, __LINE__, __FUNCTION__);
            notify(anchored ? "anchored " + blockId : "unanchored " + blockId);
            return true;
        }
    }
    notify("no block for this attachment");
    return false;
}

bool MapEditor::removeAttachmentForSelection()
{
    if (mSelection.empty()) return false;
    const EditorObjectRef ref = mSelection.front();
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    std::vector<std::string> removeIds{ref.id};
    for (std::size_t i = 0; i < removeIds.size(); ++i) {
        for (const MapAttachment& attachment : registry.attachments())
            if (attachment.parentKind == "attachment" &&
                attachment.parentId == removeIds[i] &&
                std::find(removeIds.begin(), removeIds.end(), attachment.id) ==
                    removeIds.end())
                removeIds.push_back(attachment.id);
    }
    size_t removable = 0;
    for (const MapAttachment& attachment : registry.attachments())
        if (std::find(removeIds.begin(), removeIds.end(), attachment.id) !=
            removeIds.end())
            ++removable;
    if (removable == 0) return false;
    pushUndo("remove attachment " + ref.id);
    auto& attachments = registry.attachmentsMutable();
    const size_t before = attachments.size();
    attachments.erase(
        std::remove_if(attachments.begin(), attachments.end(),
                       [&](const MapAttachment& attachment) {
                           return attachment.parentId == ref.id ||
                                  attachment.childId == ref.id ||
                                  std::find(removeIds.begin(), removeIds.end(),
                                            attachment.id) != removeIds.end();
                       }),
        attachments.end());
    // Remove constraints that referenced any removed attachment endpoint.
    auto& constraints = registry.constraintsMutable();
    constraints.erase(std::remove_if(
        constraints.begin(), constraints.end(),
        [&](const AuthoredConstraint& constraint) {
            return std::find(removeIds.begin(), removeIds.end(),
                             constraint.from) != removeIds.end() ||
                   std::find(removeIds.begin(), removeIds.end(),
                             constraint.to) != removeIds.end();
        }), constraints.end());
    const bool changed = attachments.size() != before;
    if (changed) {
        registry.markChanged();
        for (const std::string& id : removeIds)
            registry.pruneObjectGroupMembers("attachment", id);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.attachment.removed", ref.id,
            "attachment removed through context menu", 0,
            {{"object", ref.id}, {"removed", before - attachments.size()},
             {"removed_ids", removeIds}},
            __FILE__, __LINE__, __func__);
        notify("removed attachment");
        rebuildGeometry();
    }
    return changed;
}

bool MapEditor::setSelectedAttachmentProperties(float mass, float density,
                                                float strength)
{
    if (mSelection.empty()) return false;
    const EditorObjectRef ref = mSelection.front();
    bool changed = false;
    for (MapAttachment& attachment :
         MapConfigRegistry::instance().attachmentsMutable()) {
        if (attachment.childId != ref.id &&
            attachment.parentId != ref.id)
            continue;
        attachment.mass = std::max(0.001f, mass);
        attachment.density = std::max(0.001f, density);
        attachment.materialStrength = std::max(0.001f, strength);
        changed = true;
    }
    if (changed) MapConfigRegistry::instance().markChanged();
    return changed;
}

std::string MapEditor::previewConnectionsReport() const
{
    std::string report;
    if (!mChunkPreviewValid)
        return "preview a chunk first";
    const AuthoredChunk* chunk = nullptr;
    for (const AuthoredChunk& candidate : MapConfigRegistry::instance().chunks())
        if (candidate.id == mChunkPreviewChunkId) { chunk = &candidate; break; }
    if (!chunk)
        return "chunk not found";

    report += "chunk " + chunk->id + " bounds min(" +
        std::to_string(chunk->boundsMin.x) + "," +
        std::to_string(chunk->boundsMin.y) + "," +
        std::to_string(chunk->boundsMin.z) + ") max(" +
        std::to_string(chunk->boundsMax.x) + "," +
        std::to_string(chunk->boundsMax.y) + "," +
        std::to_string(chunk->boundsMax.z) + ")\n";
    size_t missing = 0;
    for (const auto& connector : chunk->connectors) {
        std::string error;
        const auto matches = previewCompatibleConnectors(chunk->id,
            connector.id, &error);
        if (matches.empty()) {
            ++missing;
            report += chunk->id + "/" + connector.id +
                " missing: " + error + "\n";
            continue;
        }
        report += chunk->id + "/" + connector.id + " matches=" +
            std::to_string(matches.size());
        float transform[16] = {};
        char reason[128] = {};
        if (ModuleHost::instance().mapEditorEvaluateConnectorPair(
                chunk->id.c_str(), connector.id.c_str(),
                matches.front().chunkId.c_str(),
                matches.front().connectorId.c_str(), transform, reason,
                sizeof(reason))) {
            const float yaw = std::atan2(transform[1], transform[0]) *
                180.0f / 3.14159265358979323846f;
            report += " -> " + matches.front().chunkId + "/" +
                matches.front().connectorId + " pos(" +
                std::to_string(transform[12]) + "," +
                std::to_string(transform[13]) + "," +
                std::to_string(transform[14]) + ") yaw=" +
                std::to_string(yaw);
        } else if (reason[0]) {
            report += " incompatible: " + std::string(reason);
        }
        report += "\n";
    }
    report += "connections: " +
        std::to_string(chunk->connectors.size() - missing) +
        " compatible, " + std::to_string(missing) + " missing";
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.connection.preview", chunk->id,
        "chunk bounds and connector transforms previewed", 0,
        {{"chunk", chunk->id}, {"report", report},
         {"bounds_min", {chunk->boundsMin.x, chunk->boundsMin.y,
                         chunk->boundsMin.z}},
         {"bounds_max", {chunk->boundsMax.x, chunk->boundsMax.y,
                         chunk->boundsMax.z}},
         {"connectors", chunk->connectors.size()},
         {"missing", missing}},
        __FILE__, __LINE__, __func__);
    return report;
}

void MapEditor::previewConnections()
{
    const std::string report = previewConnectionsReport();
    Terminal::instance().addLog("[MAPEDIT] " + report);
    notify(report);
}

std::string MapEditor::addVehicle(const std::string& templateId,
                                  const std::string& id)
{
    if (!VehicleConfigRegistry::instance().find(templateId)) {
        notify("add vehicle failed: unknown template " + templateId);
        return {};
    }
    pushUndo("add vehicle");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    float yaw = 0.0f;
    if (glm::dot(THE_CAMERA.front, THE_CAMERA.front) > 1e-6f)
        yaw = std::atan2(THE_CAMERA.front.y, THE_CAMERA.front.x);
    const std::string created = MapConfigRegistry::instance().createVehicle(
        templateId, position, yaw, id);
    if (created.empty()) {
        notify("add vehicle failed: id exists or is invalid");
        return {};
    }
    selectOnly({EditorObjectKind::Vehicle, created});
    notify("added vehicle " + created + " template=" + templateId);
    return created;
}

bool MapEditor::spawnSelectedVehicle()
{
    if (mSelection.empty()) {
        notify("spawn_vehicle: select a vehicle first");
        return false;
    }
    const MapVehicleSpawn* vehicle = vehicleFor(mSelection.front());
    if (!vehicle) {
        notify("spawn_vehicle: selection is not a vehicle placement");
        return false;
    }
    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(vehicle->templateId);
    if (!spec) {
        notify("spawn_vehicle: unknown template " + vehicle->templateId);
        return false;
    }
    const glm::mat4 transform =
        glm::translate(glm::mat4(1.0f), vehicle->position) *
        glm::mat4_cast(glm::angleAxis(vehicle->yaw, glm::vec3(0.0f, 0.0f, 1.0f)));
    const uint32_t spawned =
        VehicleSystem::instance().spawn(vehicle->templateId, transform);
    if (spawned == 0) {
        notify("spawn_vehicle: spawn failed");
        return false;
    }
    notify("spawned vehicle " + std::to_string(spawned) + " from " +
           vehicle->id + " template=" + vehicle->templateId);
    return true;
}

bool MapEditor::editSelectedVehicleWheel(int wheelIndex,
                                         const std::string& field,
                                         const glm::vec3& hub)
{
    if (mSelection.empty()) {
        notify("vehicle_wheel: select a vehicle first");
        return false;
    }
    const MapVehicleSpawn* placement = vehicleFor(mSelection.front());
    if (!placement) {
        notify("vehicle_wheel: selection is not a vehicle placement");
        return false;
    }
    VehicleSpec* spec =
        VehicleConfigRegistry::instance().findMutable(placement->templateId);
    if (!spec) {
        notify("vehicle_wheel: unknown template " + placement->templateId);
        return false;
    }
    if (wheelIndex < 0 || wheelIndex >= static_cast<int>(spec->wheels.size())) {
        notify("vehicle_wheel: wheel index out of range");
        return false;
    }
    if (field != "hub") {
        notify("vehicle_wheel: expected hub <x> <y> <z>");
        return false;
    }
    spec->wheels[wheelIndex].hub = hub;
    std::string error;
    if (!VehicleConfigRegistry::instance().saveTemplate(spec->id, &error)) {
        notify("vehicle_wheel save failed: " + error);
        return false;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.vehicle-wheel", placement->id,
        "vehicle template wheel hub edited in the map editor", 0,
        {{"vehicle_id", placement->id},
         {"template", spec->id},
         {"wheel_index", wheelIndex},
         {"field", "hub"},
         {"hub", {hub.x, hub.y, hub.z}}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("wheel " + std::to_string(wheelIndex) + " hub set and saved");
    return true;
}

bool MapEditor::editSelectedVehicleWheel(int wheelIndex,
                                         const std::string& field,
                                         float value)
{
    if (mSelection.empty()) {
        notify("vehicle_wheel: select a vehicle first");
        return false;
    }
    const MapVehicleSpawn* placement = vehicleFor(mSelection.front());
    if (!placement) {
        notify("vehicle_wheel: selection is not a vehicle placement");
        return false;
    }
    VehicleSpec* spec =
        VehicleConfigRegistry::instance().findMutable(placement->templateId);
    if (!spec) {
        notify("vehicle_wheel: unknown template " + placement->templateId);
        return false;
    }
    if (wheelIndex < 0 || wheelIndex >= static_cast<int>(spec->wheels.size())) {
        notify("vehicle_wheel: wheel index out of range");
        return false;
    }
    if (!std::isfinite(value)) {
        notify("vehicle_wheel: value must be finite");
        return false;
    }
    if (field == "radius")
        spec->wheels[wheelIndex].radius = std::clamp(value, 0.05f, 2.0f);
    else if (field == "width")
        spec->wheels[wheelIndex].width = std::clamp(value, 0.02f, 1.5f);
    else {
        notify("vehicle_wheel: expected radius or width");
        return false;
    }
    std::string error;
    if (!VehicleConfigRegistry::instance().saveTemplate(spec->id, &error)) {
        notify("vehicle_wheel save failed: " + error);
        return false;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.vehicle-wheel", placement->id,
        "vehicle template wheel value edited in the map editor", 0,
        {{"vehicle_id", placement->id},
         {"template", spec->id},
         {"wheel_index", wheelIndex},
         {"field", field},
         {"value", field == "radius" ? spec->wheels[wheelIndex].radius
                                     : spec->wheels[wheelIndex].width}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("wheel " + std::to_string(wheelIndex) + " " + field +
           " set and saved");
    return true;
}

std::string MapEditor::addBombSite(const std::string& id, float radius)
{
    pushUndo("add bombsite");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    const std::string created = MapConfigRegistry::instance().createBombSite(
        position, radius, id);
    if (created.empty()) {
        notify("add bombsite failed: id exists or is invalid");
        return {};
    }
    selectOnly({EditorObjectKind::BombSite, created});
    notify("added bombsite " + created);
    return created;
}

void MapEditor::setSelectedBombSiteRadius(float radius)
{
    if (mSelection.empty()) {
        notify("set_radius: no bombsite selected");
        return;
    }
    std::vector<std::string> ids;
    for (const EditorObjectRef& ref : mSelection)
        if (ref.kind == EditorObjectKind::BombSite &&
            MapConfigRegistry::instance().findSite(ref.id))
            ids.push_back(ref.id);
    if (ids.empty()) {
        notify("set_radius: select a bombsite first");
        return;
    }
    pushUndo("bombsite radius");
    bool changed = false;
    for (const std::string& id : ids)
        if (MapConfigRegistry::instance().setSiteRadius(
                id, std::max(0.1f, radius)))
            changed = true;
    if (!changed) {
        if (!mUndo.empty()) mUndo.pop_back();
        if (!mUndoLabels.empty()) mUndoLabels.pop_back();
        notify("set_radius: no bombsite radius changed");
        return;
    }
    notify("bombsite radius=" + std::to_string(std::max(0.1f, radius)));
}

std::string MapEditor::addGoalVolume(const std::string& team,
                                     const std::string& id)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    pushUndo("add goal volume");
    ArenaGoalConfig goal;
    const std::string requested = id.empty()
        ? std::string("goal_") +
              std::to_string(registry.current().arena.goals.size() + 1)
        : id;
    std::string unique = requested;
    int suffix = 2;
    while (findArenaGoal(registry.current(), unique))
        unique = requested + "_" + std::to_string(suffix++);
    goal.id = unique;
    goal.team = team.empty() ? "blue" : team;
    goal.center = THE_CAMERA.pos + THE_CAMERA.front * 10.0f;
    goal.halfExtents = glm::vec3(1.5f, 4.0f, 2.0f);
    goal.facing = glm::normalize(glm::vec3(
        THE_CAMERA.front.x, THE_CAMERA.front.y, 0.0f));
    if (!std::isfinite(goal.facing.x) ||
        glm::length(goal.facing) < 0.01f)
        goal.facing = glm::vec3(1.0f, 0.0f, 0.0f);
    goal.enabled = true;
    registry.currentMutable().arena.present = true;
    registry.currentMutable().arena.goals.push_back(goal);
    registry.markChanged();
    selectOnly({EditorObjectKind::GoalVolume, unique});
    notify("added goal_volume " + unique);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.goal_volume.created", unique,
        "Vehicle Arena goal volume added through the map editor", 0,
        {{"map_id", mapId()}, {"goal_id", unique}, {"team", goal.team},
         {"center", {goal.center.x, goal.center.y, goal.center.z}},
         {"half_extents", {goal.halfExtents.x, goal.halfExtents.y,
                           goal.halfExtents.z}},
         {"facing", {goal.facing.x, goal.facing.y, goal.facing.z}},
         {"enabled", goal.enabled},
         {"revision", registry.revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    return unique;
}

bool MapEditor::setGoalField(const std::string& id, const std::string& field,
                             const std::vector<std::string>& values,
                             std::string& error)
{
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    ArenaGoalConfig* goal =
        findArenaGoalMutable(registry.currentMutable(), id);
    if (!goal) {
        error = "goal not found: " + id;
        return false;
    }
    const ArenaGoalConfig before = *goal;
    pushUndo("edit goal " + id);
    auto parseFloats = [&](int count, float* out) {
        if (static_cast<int>(values.size()) < count)
            return false;
        for (int i = 0; i < count; ++i) {
            try {
                out[i] = std::stof(values[i]);
            } catch (...) {
                return false;
            }
            if (!std::isfinite(out[i]))
                return false;
        }
        return true;
    };
    if (field == "team") {
        if (values.empty() || values[0].empty()) {
            error = "team expects blue or orange";
            return false;
        }
        goal->team = values[0];
    } else if (field == "enabled") {
        if (values.empty()) {
            error = "enabled expects 0 or 1";
            return false;
        }
        goal->enabled = values[0] != "0" && values[0] != "false" &&
                        values[0] != "off";
    } else if (field == "center" || field == "position") {
        float v[3] = {};
        if (!parseFloats(3, v)) {
            error = "center expects 3 finite numbers";
            return false;
        }
        goal->center = glm::vec3(v[0], v[1], v[2]);
    } else if (field == "halfExtents" || field == "half_extents" ||
               field == "size" || field == "dimensions") {
        float v[3] = {};
        if (!parseFloats(3, v) || v[0] <= 0.0f || v[1] <= 0.0f ||
            v[2] <= 0.0f) {
            error = "halfExtents expects 3 positive finite numbers";
            return false;
        }
        goal->halfExtents = glm::vec3(v[0], v[1], v[2]);
    } else if (field == "facing") {
        float v[3] = {};
        if (!parseFloats(3, v) ||
            glm::length(glm::vec3(v[0], v[1], v[2])) < 1e-4f) {
            error = "facing expects 3 finite numbers with non-zero length";
            return false;
        }
        goal->facing = glm::normalize(glm::vec3(v[0], v[1], v[2]));
    } else if (field == "yaw") {
        float v = 0.0f;
        if (!parseFloats(1, &v)) {
            error = "yaw expects one finite number";
            return false;
        }
        const float rad = glm::radians(v);
        goal->facing = glm::vec3(std::cos(rad), std::sin(rad), 0.0f);
    } else if (field == "id") {
        if (values.empty() || values[0].empty() ||
            findArenaGoal(registry.current(), values[0])) {
            error = "id expects a unique non-empty goal id";
            return false;
        }
        const std::string nextId = values[0];
        goal->id = nextId;
        for (EditorObjectRef& ref : mSelection)
            if (ref.kind == EditorObjectKind::GoalVolume && ref.id == id)
                ref.id = nextId;
    } else {
        error = "goal_field expects team, enabled, center, halfExtents, facing, yaw, or id";
        return false;
    }
    registry.currentMutable().arena.present = true;
    registry.markChanged();
    const ArenaGoalConfig after = *goal;
    const std::string effectiveId = after.id;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.transform.committed", effectiveId,
        "goal volume field edited through the map editor", 0,
        {{"map_id", mapId()}, {"kind", "goal_volume"}, {"goal_id", effectiveId},
         {"id", effectiveId}, {"field", field}, {"source", "goal_field"},
         {"before", {{"team", before.team},
                     {"center", {before.center.x, before.center.y,
                                 before.center.z}},
                     {"half_extents", {before.halfExtents.x,
                                       before.halfExtents.y,
                                       before.halfExtents.z}},
                     {"facing", {before.facing.x, before.facing.y,
                                 before.facing.z}},
                     {"enabled", before.enabled}}},
         {"after", {{"team", after.team},
                    {"center", {after.center.x, after.center.y,
                                after.center.z}},
                    {"half_extents", {after.halfExtents.x,
                                      after.halfExtents.y,
                                      after.halfExtents.z}},
                    {"facing", {after.facing.x, after.facing.y,
                                after.facing.z}},
                    {"enabled", after.enabled}}},
         {"revision", registry.revision()}, {"result", "applied"}},
        __FILE__, __LINE__, __FUNCTION__);
    notify("goal " + effectiveId + " " + field + " updated");
    return true;
}

std::string MapEditor::addRoutePoint(const std::string& id)
{
    pushUndo("add route point");
    const glm::vec3 position = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    const std::string created = MapConfigRegistry::instance().createPayloadRoutePoint(
        position, id);
    if (created.empty()) {
        notify("add route point failed: id exists or is invalid");
        return {};
    }
    selectOnly({EditorObjectKind::PayloadRoutePoint, created});
    rebuildGeometry();
    notify("added route point " + created);
    return created;
}

void MapEditor::addCartOrigin()
{
    pushUndo("add cart origin");
    auto& payload = MapConfigRegistry::instance().payloadMutable();
    payload.present = true;
    payload.hasCartOrigin = true;
    payload.cartOrigin = THE_CAMERA.pos + THE_CAMERA.front * 8.0f;
    MapConfigRegistry::instance().markChanged();
    selectOnly({EditorObjectKind::PayloadCartOrigin, "cart_origin"});
    notify("added cart origin");
}

bool MapEditor::setSelectedRouteCheckpoint(bool checkpoint)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<PayloadRoutePoint*> points;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        if (PayloadRoutePoint* point = reg.findPayloadRoutePointMutable(ref.id))
            points.push_back(point);
    }
    if (points.empty()) {
        notify("select a route point first");
        return false;
    }
    pushUndo("route checkpoint");
    for (PayloadRoutePoint* point : points)
        point->checkpoint = checkpoint;
    reg.markChanged();
    notify(std::string("route checkpoint=") + (checkpoint ? "1" : "0"));
    return true;
}

bool MapEditor::setSelectedRouteFinal(bool final)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<PayloadRoutePoint*> points;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        if (PayloadRoutePoint* point = reg.findPayloadRoutePointMutable(ref.id))
            points.push_back(point);
    }
    if (points.empty()) {
        notify("select a route point first");
        return false;
    }
    pushUndo("route final");
    if (final) {
        for (PayloadRoutePoint& point : reg.payloadMutable().route)
            point.final = false;
        // A route has exactly one final point. Multiple selected points still
        // resolve to the first selection so authoring cannot create two finals.
        points.front()->final = true;
    } else {
        for (PayloadRoutePoint* point : points)
            point->final = false;
    }
    reg.markChanged();
    notify(std::string("route final=") + (final ? "1" : "0"));
    return true;
}

bool MapEditor::setSelectedRouteEnabled(bool enabled)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<PayloadRoutePoint*> points;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        if (PayloadRoutePoint* point = reg.findPayloadRoutePointMutable(ref.id))
            points.push_back(point);
    }
    if (points.empty()) {
        notify("select a route point first");
        return false;
    }
    pushUndo("route enabled");
    for (PayloadRoutePoint* point : points)
        point->enabled = enabled;
    reg.markChanged();
    notify(std::string("route enabled=") + (enabled ? "1" : "0"));
    return true;
}

bool MapEditor::setSelectedRouteRadius(float radius)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<PayloadRoutePoint*> points;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        if (PayloadRoutePoint* point = reg.findPayloadRoutePointMutable(ref.id))
            points.push_back(point);
    }
    if (points.empty()) {
        notify("select a route point first");
        return false;
    }
    pushUndo("route radius");
    for (PayloadRoutePoint* point : points)
        point->radius = std::max(0.1f, radius);
    reg.markChanged();
    notify("route radius=" + std::to_string(std::max(0.1f, radius)));
    return true;
}

bool MapEditor::setSelectedRouteTimeBonus(float seconds)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<PayloadRoutePoint*> points;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        if (PayloadRoutePoint* point = reg.findPayloadRoutePointMutable(ref.id))
            points.push_back(point);
    }
    if (points.empty()) {
        notify("select a route point first");
        return false;
    }
    pushUndo("route time bonus");
    for (PayloadRoutePoint* point : points)
        point->timeBonusSeconds = std::max(0.0f, seconds);
    reg.markChanged();
    notify("route time_bonus_seconds=" + std::to_string(std::max(0.0f, seconds)));
    return true;
}

bool MapEditor::setSelectedRouteWaitTicks(int ticks)
{
    auto& reg = MapConfigRegistry::instance();
    std::vector<PayloadRoutePoint*> points;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        if (PayloadRoutePoint* point = reg.findPayloadRoutePointMutable(ref.id))
            points.push_back(point);
    }
    if (points.empty()) {
        notify("select a route point first");
        return false;
    }
    pushUndo("route wait");
    for (PayloadRoutePoint* point : points)
        point->waitTicks = std::max(0, ticks);
    reg.markChanged();
    notify("route waitTicks=" + std::to_string(std::max(0, ticks)));
    return true;
}

bool MapEditor::moveSelectedRoute(int direction)
{
    auto& reg = MapConfigRegistry::instance();
    PayloadRoutePoint* point = nullptr;
    for (const EditorObjectRef& ref : mSelection) {
        if (ref.kind != EditorObjectKind::PayloadRoutePoint) continue;
        point = reg.findPayloadRoutePointMutable(ref.id);
        if (point) break;
    }
    if (!point) {
        notify("select one route point first");
        return false;
    }
    auto& route = reg.payloadMutable().route;
    auto it = std::find_if(route.begin(), route.end(),
        [&](const PayloadRoutePoint& candidate) { return candidate.id == point->id; });
    if (it == route.end()) return false;
    const int index = (int)std::distance(route.begin(), it);
    const int target = std::clamp(index + (direction < 0 ? -1 : 1), 0,
                                  (int)route.size() - 1);
    if (target == index) {
        notify("route point is already at the edge");
        return false;
    }
    pushUndo("route order");
    std::swap(route[(size_t)index].order, route[(size_t)target].order);
    reg.renumberPayloadRoute();
    reg.markChanged();
    notify("route moved " + std::string(direction < 0 ? "up" : "down"));
    return true;
}

std::string MapEditor::validatePayloadRoute() const
{
    const PayloadConfig& payload = MapConfigRegistry::instance().payload();
    if (!payload.present && payload.route.empty() && !payload.hasCartOrigin)
        return {};
    std::vector<PayloadAuthoringIssue> issues;
    const bool valid = validatePayloadAuthoring(payload, issues);
    std::string report = valid ? "payload authoring valid" : "payload authoring invalid";
    for (const PayloadAuthoringIssue& issue : issues)
        report += "\n  " + issue.severity + " " + issue.code + ": " + issue.message;
    return report;
}

bool MapEditor::selectObject(const std::string& idOrPath)
{
    EditorObjectRef ref;
    std::string error;
    if (!resolveObjectPath(idOrPath, ref, error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.select-missing", idOrPath,
            "editor selection path/id rejected", 0,
            {{"input", idOrPath}, {"reason", error}, {"map_id", mapId()}},
            __FILE__, __LINE__, __func__);
        notify("select rejected: " + error + " (" + idOrPath + ")");
        return false;
    }
    if (ref.kind == EditorObjectKind::Folder) {
        const EditorObjectRef folderRef = ref;
        std::string folderId = ref.id;
        for (int guard = 0; guard < 256; ++guard) {
            const MapObjectGroup* group =
                MapConfigRegistry::instance().findObjectGroup(folderId);
            if (!group || group->type != "folder" || group->parentFolderId.empty())
                break;
            folderId = group->parentFolderId;
            mExpandedFolders[folderId] = true;
            ++mExplorerExpandVersion;
        }
        selectOnly(folderRef);
        notify("selected " + describeRef(folderRef));
        return true;
    }
    if (ref.kind == EditorObjectKind::Attachment) {
        std::string parentId = ref.id;
        for (int guard = 0; guard < 64; ++guard) {
            const MapAttachment* node = nullptr;
            for (const MapAttachment& attachment :
                 MapConfigRegistry::instance().attachments())
                if (attachment.id == parentId) { node = &attachment; break; }
            if (!node) break;
            mExpandedObjects[node->parentId] = true;
            ++mExplorerExpandVersion;
            parentId = node->parentId;
        }
    }
    for (const MapObjectGroup* folder = folderContaining(ref); folder;
         folder = nullptr) {
        std::string folderId = folder->id;
        for (int guard = 0; guard < 256 && !folderId.empty(); ++guard) {
            if (!folderExpanded(folderId)) setFolderExpanded(folderId, true);
            const MapObjectGroup* group =
                MapConfigRegistry::instance().findObjectGroup(folderId);
            if (!group || group->type != "folder") break;
            folderId = group->parentFolderId;
        }
    }
    if (ref.kind == EditorObjectKind::ChunkPart ||
        ref.kind == EditorObjectKind::ChunkConnector) {
        std::string chunkId;
        std::string itemId;
        if (splitChunkRef(ref.id, chunkId, itemId))
            ensureChunkPreview(chunkId);
    } else if (ref.kind == EditorObjectKind::Chunk) {
        ensureChunkPreview(ref.id);
    }
    selectOnly(ref);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.object.selected", ref.id, "editor object selected by path/id", 0,
        {{"map_id", mapId()}, {"input", idOrPath},
         {"path", objectPath(ref)}, {"kind", kindName(ref.kind)}, {"id", ref.id},
         {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __func__);
    notify("selected " + describeRef(ref));
    return true;
}

bool MapEditor::selectObjectChild(const std::string& id)
{
    return selectObject(id);
}

bool MapEditor::selectKind(const std::string& kind)
{
    std::string normalized = kind;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    if (normalized == "all") {
        selectAllEdit();
        return true;
    }
    EditorObjectKind want;
    if (normalized == "entity") want = EditorObjectKind::Entity;
    else if (normalized == "block") want = EditorObjectKind::Block;
    else if (normalized == "vehicle" || normalized == "car")
        want = EditorObjectKind::Vehicle;
    else if (normalized == "bombsite" || normalized == "site")
        want = EditorObjectKind::BombSite;
    else if (normalized == "route" || normalized == "payload")
        want = EditorObjectKind::PayloadRoutePoint;
    else if (normalized == "cart") want = EditorObjectKind::PayloadCartOrigin;
    else if (normalized == "glb") want = EditorObjectKind::MapGLBObject;
    else if (normalized == "chunk_part" || normalized == "part")
        want = EditorObjectKind::ChunkPart;
    else if (normalized == "chunk_connector" || normalized == "connector")
        want = EditorObjectKind::ChunkConnector;
    else if (normalized == "chunk_spawn" || normalized == "spawn")
        want = EditorObjectKind::ChunkSpawn;
    else if (normalized == "chunk") want = EditorObjectKind::Chunk;
    else if (normalized == "zone") want = EditorObjectKind::GenerationZone;
    else if (normalized == "goal" || normalized == "goal_volume" ||
             normalized == "goalvolume")
        want = EditorObjectKind::GoalVolume;
    else if (normalized == "folder") want = EditorObjectKind::Folder;
    else if (normalized == "spawnpoint" || normalized == "spawn_point")
        want = EditorObjectKind::SpawnPoint;
    else if (normalized == "attachment") want = EditorObjectKind::Attachment;
    else if (normalized == "rope") want = EditorObjectKind::Rope;
    else if (normalized == "authored_actor" || normalized == "authoredactor")
        want = EditorObjectKind::AuthoredActor;
    else {
        notify("select_kind expects entity, block, vehicle, bombsite, goal, route, cart, glb, part, connector, zone, folder, spawnpoint, attachment, rope, or all");
        return false;
    }
    std::vector<EditorObjectRef> objects;
    collectEditorObjects(objects);
    mSelection.clear();
    for (const EditorObjectRef& ref : objects)
        if (ref.kind == want) mSelection.push_back(ref);
    if (!mSelection.empty() &&
        (want == EditorObjectKind::ChunkPart ||
         want == EditorObjectKind::ChunkConnector ||
         want == EditorObjectKind::ChunkSpawn)) {
        std::string chunkId;
        std::string itemId;
        if (splitChunkRef(mSelection.front().id, chunkId, itemId))
            ensureChunkPreview(chunkId);
    }
    if (!mSelection.empty() && want == EditorObjectKind::Chunk)
        ensureChunkPreview(mSelection.front().id);
    if (mSelection.empty()) {
        notify("no " + kind + " objects to select");
        return false;
    }
    notify("selected " + std::to_string(mSelection.size()) + " " + kind + " object(s)");
    return true;
}

bool MapEditor::modulePrimarySelection(char* id, unsigned int idCapacity, int* kind,
                                       glm::vec3& position) const
{
    if (mSelection.empty())
        return false;
    const EditorObjectRef& primary = mSelection.front();
    if (id && idCapacity > 0) {
        std::strncpy(id, primary.id.c_str(), idCapacity - 1);
        id[idCapacity - 1] = '\0';
    }
    if (kind)
        *kind = static_cast<int>(primary.kind);
    position = objectPosition(primary);
    return true;
}

bool MapEditor::moduleSelectionAt(unsigned int index, int* kind, char* id,
                                  unsigned int idCapacity) const
{
    if (index >= mSelection.size())
        return false;
    const EditorObjectRef& ref = mSelection[index];
    if (id && idCapacity > 0) {
        std::strncpy(id, ref.id.c_str(), idCapacity - 1);
        id[idCapacity - 1] = '\0';
    }
    if (kind)
        *kind = static_cast<int>(ref.kind);
    return true;
}

bool MapEditor::moduleApplyPrimaryPosition(const glm::vec3& position)
{
    if (mSelection.empty())
        return false;
    const glm::vec3 delta = position - objectPosition(mSelection.front());
    if (glm::length(delta) <= 0.0001f)
        return true;
    nudgeSelection(delta);
    return true;
}

unsigned int MapEditor::moduleWorldObjectCount() const
{
    if (!mimita::game::worldPtr() || !WORLD_LOADED)
        return 0;
    return static_cast<unsigned int>(mimita::game::worldPtr()->render().mesh.objects.size());
}

bool MapEditor::moduleWorldObjectAt(unsigned int index,
                                    MapEditorWorldObjectView& out) const
{
    if (!mimita::game::worldPtr() || !WORLD_LOADED || index >= mimita::game::worldPtr()->render().mesh.objects.size())
        return false;
    const MapGLBObject& object = mimita::game::worldPtr()->render().mesh.objects[index];
    std::snprintf(out.id, sizeof(out.id), "%s", object.id.c_str());
    std::snprintf(out.name, sizeof(out.name), "%s", object.name.c_str());
    out.nodeIndex = object.nodeIndex;
    out.vertexCount = static_cast<unsigned int>(object.vertexCount);
    out.basePosition[0] = object.basePosition.x;
    out.basePosition[1] = object.basePosition.y;
    out.basePosition[2] = object.basePosition.z;
    out.boundsMin[0] = object.boundsMin.x;
    out.boundsMin[1] = object.boundsMin.y;
    out.boundsMin[2] = object.boundsMin.z;
    out.boundsMax[0] = object.boundsMax.x;
    out.boundsMax[1] = object.boundsMax.y;
    out.boundsMax[2] = object.boundsMax.z;
    return true;
}

bool MapEditor::moduleMapBounds(glm::vec3& outMin, glm::vec3& outMax) const
{
    if (!mimita::game::worldPtr() || !WORLD_LOADED)
        return false;
    outMin = mimita::game::worldPtr()->collision().collisionMesh.boundsMin;
    outMax = mimita::game::worldPtr()->collision().collisionMesh.boundsMax;
    return true;
}

bool MapEditor::setSelectedPosition(const glm::vec3& position)
{
    if (mSelection.empty()) {
        notify("select an object first");
        return false;
    }
    const EditorObjectRef& primary = mSelection.front();
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-editor.transform.rejected", primary.id,
            "position edit rejected: non-finite value", 0,
            nlohmann::json{{"map", mapId()},
                           {"kind", kindName(primary.kind)},
                           {"id", primary.id},
                           {"field", "position"},
                           {"reason", "non_finite_transform"},
                           {"active_revision", MapConfigRegistry::instance().revision()}},
            __FILE__, __LINE__, __FUNCTION__);
        notify("position must be finite");
        return false;
    }
    const glm::vec3 before = objectPosition(primary);
    const glm::vec3 delta = position - before;
    if (glm::length(delta) <= 0.0001f) return true;

    bool handledByModule = false;
    if (ModuleHost::instance().mapEditorLoaded()) {
        const float target[3] = {position.x, position.y, position.z};
        handledByModule = ModuleHost::instance().mapEditorSetSelectedPosition(target);
    }
    if (!handledByModule)
        nudgeSelection(delta);

    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.entity.transform.applied", primary.id,
        "property panel position edit applied", 0,
        nlohmann::json{{"map", mapId()},
                       {"object", primary.id},
                       {"kind", kindName(primary.kind)},
                       {"field", "position"},
                       {"before", {before.x, before.y, before.z}},
                       {"after", {position.x, position.y, position.z}},
                       {"source", "property_panel"},
                       {"handled_by_module", handledByModule},
                       {"snap_enabled", mGridSnap},
                       {"snap_increment_m", mSnapGrid},
                       {"render_revision", mimita::game::worldPtr()
                           ? mimita::game::worldPtr()->render().renderRevision : 0},
                       {"collision_triangles", mimita::game::worldPtr()
                           ? mimita::game::worldPtr()->collision().collisionMesh.triangles.size() : 0},
                       {"revision", MapConfigRegistry::instance().revision()}},
        __FILE__, __LINE__, __FUNCTION__);
    if (primary.kind == EditorObjectKind::GoalVolume) {
        const ArenaGoalConfig* goal = goalFor(primary);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.transform.committed", primary.id,
            "goal volume moved through property panel", 0,
            {{"map_id", mapId()}, {"kind", "goal_volume"},
             {"goal_id", primary.id}, {"field", "center"},
             {"before", {before.x, before.y, before.z}},
             {"after", {position.x, position.y, position.z}},
             {"team", goal ? goal->team : std::string{}},
             {"enabled", goal ? goal->enabled : false},
             {"source", "property_panel"},
             {"revision", MapConfigRegistry::instance().revision()},
             {"result", "applied"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    notify("position set to " + std::to_string(position.x) + " " +
        std::to_string(position.y) + " " + std::to_string(position.z));
    return true;
}

void MapEditor::nudgeSelection(const glm::vec3& delta)
{
    if (mSelection.empty() || !mimita::game::worldPtr()) {
        notify("select an object first");
        return;
    }
    pushUndo("nudge selection");
    AABB oldBounds;
    AABB newBounds;
    oldBounds.min = newBounds.min = glm::vec3(std::numeric_limits<float>::max());
    oldBounds.max = newBounds.max = glm::vec3(std::numeric_limits<float>::lowest());
    bool movedGLB = false;
    bool movedBlocks = false;
    for (const EditorObjectRef& ref : mSelection) {
        const glm::vec3 before = objectPosition(ref);
        if (ref.kind == EditorObjectKind::MapGLBObject) {
            const MapGLBObject* object = mapObjectFor(ref);
            if (!object) continue;
            oldBounds.min = glm::min(oldBounds.min, object->boundsMin);
            oldBounds.max = glm::max(oldBounds.max, object->boundsMax);
            movedGLB = true;
        }
        setObjectPosition(ref, before + delta);
        if (ref.kind == EditorObjectKind::MapGLBObject) {
            const MapGLBObject* object = mapObjectFor(ref);
            if (object) {
                newBounds.min = glm::min(newBounds.min, object->boundsMin);
                newBounds.max = glm::max(newBounds.max, object->boundsMax);
            }
        }
        if (ref.kind == EditorObjectKind::Block) movedBlocks = true;
    }
    if (movedGLB) {
        const bool collisionUpdated =
            updateCollisionForMovedObject(*mimita::game::worldPtr(), oldBounds, newBounds);
        mCollisionDirty = !collisionUpdated;
    }
    if (movedBlocks) {
        rebuildAuthoredRenderGeometry();
        mCollisionDirty = true;
    }
    mLastEditTime = glfwGetTime();
    notify("nudged selection");
}
bool MapEditor::cartOriginToRouteStart()
{
    auto& reg = MapConfigRegistry::instance();
    const PayloadConfig& payload = reg.payload();
    const PayloadRoutePoint* first = nullptr;
    for (const PayloadRoutePoint& point : payload.route) {
        if (!point.enabled) continue;
        first = &point;
        break;
    }
    if (!first || !payload.hasCartOrigin) {
        notify("needs a cart origin and an enabled route point");
        return false;
    }
    pushUndo("cart origin to route start");
    auto& mutablePayload = reg.payloadMutable();
    mutablePayload.cartOrigin = first->position;
    reg.markChanged();
    notify("cart origin moved to route start");
    return true;
}

bool MapEditor::routeStartToCartOrigin()
{
    auto& reg = MapConfigRegistry::instance();
    const PayloadConfig& payload = reg.payload();
    const PayloadRoutePoint* first = nullptr;
    for (const PayloadRoutePoint& point : payload.route) {
        if (!point.enabled) continue;
        first = &point;
        break;
    }
    if (!first || !payload.hasCartOrigin) {
        notify("needs a cart origin and an enabled route point");
        return false;
    }
    const glm::vec3 delta = payload.cartOrigin - first->position;
    if (glm::length(delta) <= 0.0001f) {
        notify("route start already matches the cart origin");
        return false;
    }
    pushUndo("route start to cart origin");
    auto& mutablePayload = reg.payloadMutable();
    for (PayloadRoutePoint& point : mutablePayload.route)
        point.position += delta;
    reg.markChanged();
    notify("route translated to the cart origin");
    return true;
}
void MapEditor::renderWorld(Camera& camera)
{
    sActorLimbPickBounds.clear();
    if (!mActive) return;
    EntityVisibility::setActiveDrawCategory(EntityVisibility::Category::MapObjects);

    // In-world animation preview actor: the avatar editor's preview player is
    // otherwise rendered only in the avatar-creator screen. While the animation
    // editor targets it, place it in front of the editor camera and render it
    // through the shared actor render path so the authored pose is visible.
    if (mAnimationOpen && mAnimationTargetPreview) {
        MenuAvatarPreview& preview = MenuAvatarPreview::instance();
        const AuthoredActor* placed = sRigPicker.targetActor.empty() ? nullptr :
            MapConfigRegistry::instance().findAuthoredActor(sRigPicker.targetActor);
        glm::vec3 facing = camera.front;
        if (placed) {
            const float yaw = glm::radians(placed->yaw);
            facing = glm::vec3(std::cos(yaw), std::sin(yaw), 0.0f);
            if (Player* body = avatarEditorPreviewPlayer()) body->yaw = placed->yaw;
        }
        preview.update(1.0f / 60.0f, facing);
        if (Player* actor = avatarEditorPreviewPlayer()) {
            const AuthoredActor* placed = sRigPicker.targetActor.empty() ? nullptr :
                MapConfigRegistry::instance().findAuthoredActor(sRigPicker.targetActor);
            const std::string avatar = placed ? placedRigAvatar(*placed) :
                (sRigPicker.targetActor.empty() ? AvatarSystem::instance().currentName()
                                                : std::string());
            static std::string lastAttemptAvatar;
            static double nextAttempt = 0.0;
            if (lastAttemptAvatar != avatar) {
                lastAttemptAvatar = avatar;
                nextAttempt = 0.0;
            }
            if (!avatar.empty() && actor->avatarName() != avatar &&
                glfwGetTime() >= nextAttempt) {
                if (AvatarSystem::instance().applyAvatarToPlayer(*actor, avatar))
                    actor->setAvatarName(avatar);
                nextAttempt = glfwGetTime() + 0.25;
            }
            if (placed && actor->modelLoaded && actor->avatarName() == avatar) {
                if (!sRigPicker.targetReady || sRigPicker.targetAvatar != avatar) {
                    sRigPicker.targetReady = true;
                    sRigPicker.targetAvatar = avatar;
                    const auto clips = animationClipIds();
                    if (std::find(clips.begin(), clips.end(), mAnimationClip) == clips.end())
                        mAnimationClip = clips.empty() ? std::string() : clips.front();
                    // A resident draft can survive a DLL swap. Keep its edits
                    // when it still belongs to the same avatar and clip.
                    if (!mAnimationEdit || !mAnimationEdit->loaded ||
                        mAnimationEdit->draft.avatar != avatar ||
                        mAnimationEdit->draft.clip != mAnimationClip)
                        refreshAnimationDraft();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Animation, StructuredLevel::Important,
                        "anim.editor.rig.target.ready", placed->id,
                        "placed rig ready for animation editing", 0,
                        {{"actor_id", placed->id}, {"avatar", avatar}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                actor->pos = placed->position;
                actor->yaw = placed->yaw;
                actor->username = placed->name.empty() ? placed->id : placed->name;
                renderNetworkPlayer(*actor, camera, 0, false, -1, -1);
            } else if (sRigPicker.targetActor.empty()) {
            glm::vec3 forward = camera.front;
            forward.z = 0.0f;
            if (glm::length(forward) > 0.001f)
                forward = glm::normalize(forward);
            glm::vec3 pos = camera.pos + forward * 4.0f;
            pos.z = camera.pos.z - 1.4f;
            actor->pos = pos;
            renderNetworkPlayer(*actor, camera, 0, false, -1, -1);
            }
            static std::uint64_t lastPreviewEventMs = 0;
            const std::uint64_t nowMs = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch())
                    .count());
            if (nowMs - lastPreviewEventMs >= 1000) {
                lastPreviewEventMs = nowMs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.editor.preview.actor", "avatar_preview",
                    "in-world animation preview actor rendered", 0,
                    {{"actor", actor->username}, {"avatar", actor->avatarName()},
                     {"position", {actor->pos.x, actor->pos.y, actor->pos.z}},
                     {"clip", mAnimationClip},
                     {"target", sRigPicker.targetActor.empty()
                         ? "avatar_preview" : sRigPicker.targetActor}});
            }
        }
    }

    // R-MAP-EDITOR-AUTHORED-ACTOR-01: preview placed actors independently of selection.
    if (!(mAnimationOpen && mAnimationTargetPreview)) {
        MapConfigRegistry& registry = MapConfigRegistry::instance();
        for (const AuthoredActor& placed : registry.authoredActors()) {
          const AuthoredActor* actor = &placed;
          if (actor->enabled) {
            const NpcPreset* preset = nullptr;
            if (!actor->presetId.empty()) {
                for (const NpcPreset& candidate : registry.npcPresets()) {
                    if (candidate.id != actor->presetId) continue;
                    preset = &candidate;
                    break;
                }
            }
            std::string avatar = actor->avatar;
            if (avatar.empty() && preset) avatar = preset->appearance;
            if (avatar.empty()) avatar = AvatarSystem::instance().currentName();
            // R-MAP-EDITOR-AUTHORED-ACTOR-01: the authored pose owns facing.
            const float yawRadians = glm::radians(actor->yaw);
            const glm::vec3 facing(std::cos(yawRadians), std::sin(yawRadians), 0.0f);
            if (Player* previewBody = avatarEditorPreviewPlayer())
                previewBody->yaw = actor->yaw;
            MenuAvatarPreview& preview = MenuAvatarPreview::instance();
            preview.update(1.0f / 60.0f, facing);
            if (ActorParts::actorHasPrimitiveParts(registry.attachments(),
                                                   actor->id)) {
                if (Player* body = avatarEditorPreviewPlayer()) {
                    const std::string sig = "primitive/" + actor->id + "/" +
                        std::to_string(registry.revision());
                    if (body->renderModelKey() != sig || !body->modelLoaded ||
                        !ActorParts::isPrimitiveRig(*body)) {
                        ActorParts::PrimitiveRigStats stats;
                        if (ActorParts::buildPrimitiveRig(
                                *body, *actor, registry.attachments(), sig,
                                &stats)) {
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::World,
                                StructuredLevel::Important,
                                "map-editor.actor.primitive.preview.built",
                                actor->id,
                                "primitive actor rig built for editor preview",
                                0,
                                nlohmann::json{{"actor_id", actor->id},
                                               {"parts", stats.parts},
                                               {"names", stats.names},
                                               {"revision", registry.revision()},
                                               {"source", "map_editor_preview"}},
                                __FILE__, __LINE__, __FUNCTION__);
                        }
                    }
                    body->pos = actor->position;
                    body->yaw = actor->yaw;
                    body->username = actor->name.empty()
                        ? actor->id : actor->name;
                    body->updateModelWorldTransforms();
                    const auto& primitiveAttachments = registry.attachments();
                    for (const PhysicalBodyPart& part :
                         body->geometry().physicalBody.parts) {
                        if (part.nodeIndex < 0) continue;
                        if (glm::any(glm::lessThanEqual(
                                part.collider.localMax,
                                part.collider.localMin)))
                            continue;
                        const MapAttachment* source = nullptr;
                        for (const MapAttachment& child :
                             primitiveAttachments) {
                            if (!actorPartIsPrimitive(child)) continue;
                            if (ActorParts::primitivePartNodeName(child) ==
                                part.name) { source = &child; break; }
                        }
                        if (!source) continue;
                        sActorLimbPickBounds.push_back(
                            {actor->id, source->id, part.worldTransform,
                             part.collider.localMin,
                             part.collider.localMax});
                    }
                    renderNetworkPlayer(*body, camera, 0, false, -1, -1);
                    static std::uint64_t lastPrimitivePreviewMs = 0;
                    const std::uint64_t nowPrimMs = static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now()
                                .time_since_epoch()).count());
                    if (nowPrimMs - lastPrimitivePreviewMs >= 1000) {
                        lastPrimitivePreviewMs = nowPrimMs;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World,
                            StructuredLevel::Important,
                            "map-editor.actor.preview.rendered", actor->id,
                            "primitive authored actor body rendered in world preview",
                            0,
                            nlohmann::json{{"actor_id", actor->id},
                                           {"preset_id", preset ? preset->id
                                               : actor->presetId},
                                           {"avatar", body->avatarName()},
                                           {"primitive", true},
                                           {"part_count",
                                            body->geometry().physicalBody.parts.size()},
                                           {"position",
                                            {actor->position.x,
                                             actor->position.y,
                                             actor->position.z}},
                                           {"yaw", actor->yaw},
                                           {"model_loaded", body->modelLoaded},
                                           {"source", "map_editor_preview"}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
                continue;
            }
            if (Player* body = avatarEditorPreviewPlayer()) {
                static std::unordered_map<std::string, double> nextAttempt;
                static std::unordered_map<std::string, bool> lastFailed;
                double& sPreviewNextAttempt = nextAttempt[avatar];
                bool& sPreviewLastFailed = lastFailed[avatar];
                bool avatarReady = !avatar.empty() &&
                    body->avatarName() == avatar;
                const double nowSec = glfwGetTime();
                if (!avatar.empty() && !avatarReady &&
                    nowSec >= sPreviewNextAttempt) {
                    if (AvatarSystem::instance().isAvatarLoadPending(avatar)) {
                        // Shared AvatarSystem loads new avatars asynchronously;
                        // poll at a bounded cadence instead of treating the
                        // first queued load as a failure.
                        sPreviewNextAttempt = nowSec + 0.25;
                    } else {
                        const bool applied = AvatarSystem::instance()
                            .applyAvatarToPlayer(*body, avatar);
                        if (applied) {
                            avatarReady = true;
                            sPreviewLastFailed = false;
                        } else if (AvatarSystem::instance()
                                       .isAvatarLoadPending(avatar)) {
                            sPreviewNextAttempt = nowSec + 0.25;
                            sPreviewLastFailed = false;
                        } else {
                            sPreviewLastFailed = true;
                            sPreviewNextAttempt = nowSec + 2.0;
                        }
                    }
                }
                if (avatarReady && body->modelLoaded &&
                    body->avatarName() == avatar) {
                    body->pos = actor->position;
                    body->yaw = actor->yaw;
                    body->username = actor->name.empty()
                        ? actor->id : actor->name;
                    // Bind real GLB mesh nodes to named ActorPart children once
                    // the shared preview player has loaded the avatar model.
                    bool hasBoundPart = false;
                    for (const MapAttachment& child : registry.attachments()) {
                        if (!actorPartType(child.type) || !actorPartIsBound(child)) continue;
                        std::string pk = child.parentKind;
                        std::string pid = child.parentId;
                        int guard = 0;
                        while (pk == "attachment" && guard++ < 64) {
                            const MapAttachment* parent = nullptr;
                            for (const MapAttachment& candidate : registry.attachments())
                                if (candidate.id == pid) { parent = &candidate; break; }
                            if (!parent) break;
                            pk = parent->parentKind;
                            pid = parent->parentId;
                        }
                        if (pk == "authored_actor" && pid == actor->id) {
                            hasBoundPart = true;
                            break;
                        }
                    }
                    if (!hasBoundPart) {
                        static std::unordered_set<std::string> sAutoBindAttempted;
                        if (sAutoBindAttempted.insert(actor->id).second)
                            bindActorModelParts(actor->id, true);
                    }
                    ActorParts::TransformStats limbStats;
                    const auto limbBackups = ActorParts::applyTransforms(
                        *body, *actor, registry.attachments(), true, limbStats);
                    body->updateModelWorldTransforms();
                    const auto& currentAttachments = registry.attachments();
                    for (const MapAttachment& child : currentAttachments) {
                        if (!actorPartType(child.type)) continue;
                        std::string pk = child.parentKind;
                        std::string pid = child.parentId;
                        int guard = 0;
                        while (pk == "attachment" && guard++ < 64) {
                            const MapAttachment* parent = nullptr;
                            for (const MapAttachment& candidate : currentAttachments)
                                if (candidate.id == pid) { parent = &candidate; break; }
                            if (!parent) break;
                            pk = parent->parentKind;
                            pid = parent->parentId;
                        }
                        if (pk != "authored_actor" || pid != actor->id) continue;
                        const auto doc = nlohmann::json::parse(child.value, nullptr, false);
                        if (!doc.is_object() || !actorPartXmlBool(doc, "visible", true)) continue;
                        const PhysicalBodyPart* boundPart = nullptr;
                        if (actorPartIsBound(child)) {
                            const int nodeIndex = doc.value("source_node_index", -1);
                            auto findNode = [&](const std::vector<PhysicalBodyPart>& list) {
                                for (const PhysicalBodyPart& p : list)
                                    if (p.nodeIndex == nodeIndex) return &p;
                                return static_cast<const PhysicalBodyPart*>(nullptr);
                            };
                            boundPart = findNode(body->geometry().physicalBody.parts);
                            if (!boundPart) boundPart = findNode(body->geometry().physicalBody.extraParts);
                        } else {
                            const std::string role = doc.value("role", child.name);
                            for (const PhysicalBodyPart& p : body->geometry().physicalBody.parts)
                                if (playerBodyPartBaseName(p.name) == role) {
                                    boundPart = &p; break;
                                }
                        }
                        if (!boundPart ||
                            glm::any(glm::lessThanEqual(boundPart->collider.localMax,
                                                        boundPart->collider.localMin)))
                            continue;
                        sActorLimbPickBounds.push_back({actor->id, child.id,
                            boundPart->worldTransform, boundPart->collider.localMin,
                            boundPart->collider.localMax});
                    }
                    renderNetworkPlayer(*body, camera, 0, false, -1, -1);
                    ActorParts::restoreTransforms(*body, limbBackups);
                    if (limbStats.applied > 0 || limbStats.missing > 0) {
                        static double lastLimbEvidence = 0.0;
                        const double nowSecLimb = glfwGetTime();
                        if (nowSecLimb - lastLimbEvidence >= 1.0) {
                            lastLimbEvidence = nowSecLimb;
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::World, StructuredLevel::Important,
                                "map-editor.actor.preview.limb.applied", actor->id,
                                "authored limb cosmetic overrides applied to editor preview",
                                0,
                                nlohmann::json{{"actor_id", actor->id},
                                               {"applied", limbStats.applied},
                                               {"missing", limbStats.missing},
                                               {"hidden", limbStats.hidden},
                                               {"source", "map_editor_preview"}},
                                __FILE__, __LINE__, __FUNCTION__);
                        }
                    }
                    static std::uint64_t lastAuthoredPreviewMs = 0;
                    const std::uint64_t nowMs = static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch())
                            .count());
                    if (nowMs - lastAuthoredPreviewMs >= 1000) {
                        lastAuthoredPreviewMs = nowMs;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Important,
                            "map-editor.actor.preview.rendered", actor->id,
                            "selected authored actor body rendered in world preview", 0,
                            nlohmann::json{
                                {"actor_id", actor->id},
                                {"preset_id", preset ? preset->id
                                                     : actor->presetId},
                                {"avatar", body->avatarName()},
                                {"cosmetic_count", body->getCosmetics().size()},
                                {"position", {actor->position.x,
                                              actor->position.y,
                                              actor->position.z}},
                                {"yaw", actor->yaw},
                                {"model_loaded", body->modelLoaded},
                                {"part_count", body->geometry().physicalBody.parts.size()},
                                {"animation", preset ? preset->animation
                                                     : std::string()},
                                {"source", "map_editor_preview"}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                } else if (!avatar.empty() && sPreviewLastFailed) {
                    static std::uint64_t lastFailedPreviewMs = 0;
                    const std::uint64_t nowMs = static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch())
                            .count());
                    if (nowMs - lastFailedPreviewMs >= 1000) {
                        lastFailedPreviewMs = nowMs;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Important,
                            "map-editor.actor.preview.failed", actor->id,
                            "authored actor preview avatar could not be applied", 0,
                            nlohmann::json{{"actor_id", actor->id},
                                           {"avatar", avatar},
                                           {"preset_id",
                                            preset ? preset->id
                                                   : actor->presetId},
                                           {"source", "map_editor_preview"}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
        }
    }

    }

    // Attack timeline preview: draw the active sphere tracks at the current
    // scrub tick on the preview actor (or the local actor). Presentation only;
    // no damage or server call.
    if (mAnimationOpen && mAttackLoaded) {
        glm::vec3 root(0.0f);
        float yaw = 0.0f;
        if (mAnimationTargetPreview) {
            if (Player* p = avatarEditorPreviewPlayer()) {
                root = p->pos;
                yaw = p->yaw;
            }
        } else if (Player* p = mimita::game::playerPtr()) {
            root = p->pos;
            yaw = p->yaw;
        }
        const MimitaAttack::PhaseTicks& phases = mAttackDraft.phases;
        const int tick = (int)std::lround(mAnimationScrubTick);
        const int activeTick = tick - phases.windup;
        const bool activePhase = activeTick >= 0 && activeTick < phases.active;
        const glm::vec4 color{1.0f, 0.25f, 0.2f, 0.85f};
        int drawn = 0;
        const float cy = std::cos(yaw);
        const float sy = std::sin(yaw);
        for (const MimitaAttack::SphereTrack& s : mAttackDraft.spheres) {
            if (!activePhase || !s.ActiveAt(activeTick, phases.active))
                continue;
            const glm::vec3 world = root + glm::vec3(
                s.center.x * cy - s.center.y * sy,
                s.center.x * sy + s.center.y * cy, s.center.z);
            DebugVis::drawDiagnosticWireSphere(camera, world, s.radius, color);
            ++drawn;
        }
        static std::uint64_t lastAttackPreviewMs = 0;
        const std::uint64_t nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
        if (nowMs - lastAttackPreviewMs >= 1000) {
            lastAttackPreviewMs = nowMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "attack.preview.sphere", mAttackDraft.id,
                "non-damaging attack sphere preview", 0,
                {{"avatar", mAttackDraft.avatar},
                 {"attack", mAttackDraft.id}, {"tick", tick},
                 {"active_phase", activePhase},
                 {"drawn_spheres", drawn},
                 {"spheres", mAttackDraft.spheres.size()}});
        }
    }

    // Hotness proof: map-editor render path identity, throttled to 1/s.
    {
        static std::uint64_t lastEditorPathMs = 0;
        static std::uint64_t editorPathFrames = 0;
        ++editorPathFrames;
        const std::uint64_t nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
        if (nowMs - lastEditorPathMs >= 1000) {
            lastEditorPathMs = nowMs;
#ifdef MIMITA_GAME_DLL
            const char* renderPath = "dll";
#else
            const char* renderPath = "legacy";
#endif
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "game.render.path", "map-editor",
                "map editor render path identity", 0,
                nlohmann::json{{"path", renderPath},
                               {"subpath", "map-editor"},
                               {"frames", editorPathFrames}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    auto& reg = MapConfigRegistry::instance();
    const auto& config = reg.current();
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    auto showLabel = [&](const EditorObjectRef& ref, bool hovered) {
        if (cfg.labelMode == "all") return true;
        if (cfg.labelMode == "off") return false;
        if (cfg.labelMode == "hovered") return hovered;
        return isSelected(ref) || hovered;
    };
    auto withAlpha = [](glm::vec4 color, float alpha) {
        color.a *= alpha;
        return color;
    };
    auto fadeMapOverlay = [&](bool selected, const glm::vec3& position,
                              glm::vec4 color) {
        return EntityVisibility::applyFade(
            EntityVisibility::Category::MapObjects, selected,
            glm::length(position - camera.pos), color);
    };

    // R-OVERLAY-VISIBILITY-01: large objects can surround the camera even
    // when their center is beyond the fade range. Sample their bounds.
    auto fadeMapBounds = [&](bool selected, const glm::vec3& center,
                             const glm::vec3& size, const glm::vec3& rotation,
                             glm::vec4 color) {
        const glm::quat q = MimitaEditor::eulerXyzDegreesToQuat(rotation);
        const glm::vec3 local = glm::conjugate(q) * (camera.pos - center);
        const glm::vec3 half = glm::abs(size) * 0.5f;
        const glm::vec3 nearest = glm::clamp(local, -half, half);
        return EntityVisibility::applyFade(EntityVisibility::Category::MapObjects,
            selected, glm::length(local - nearest), color);
    };

    if (mGridVisible) {
        const float spacing = std::max(0.001f,
            mSnapGrid > 0.0f ? mSnapGrid : cfg.gridSpacingM);
        const float extent = std::max(1.0f, cfg.gridExtentM);
        const int halfSteps = std::clamp((int)std::floor(extent / spacing), 1, 400);
        const float reach = (float)halfSteps * spacing;
        const float z = 0.0f;
        const glm::vec3 origin(0.0f, 0.0f, 0.0f);
        const glm::vec4 minor{0.35f, 0.55f, 0.7f, 0.16f};
        const glm::vec4 major{0.55f, 0.8f, 1.0f, 0.34f};
        const int majorEvery = std::max(1, cfg.gridMajorEvery);
        for (int i = -halfSteps; i <= halfSteps; ++i) {
            const float offset = (float)i * spacing;
            const glm::vec4 color = (i == 0) ? glm::vec4(0.9f, 0.92f, 1.0f, 0.6f)
                                   : (i % majorEvery == 0) ? major : minor;
            drawEditorLine(camera, {origin.x + offset, origin.y - reach, z},
                               {origin.x + offset, origin.y + reach, z}, color);
            drawEditorLine(camera, {origin.x - reach, origin.y + offset, z},
                               {origin.x + reach, origin.y + offset, z}, color);
        }
    }

    // R-MAP-EDITOR-OBJECT-01: attachment points are rendered as small green
    // spheres; ropes draw a line between their endpoint positions.
    for (const MapAttachment& attachment : config.attachments) {
        if (attachment.type != "Attachment") continue;
        const glm::vec3 point = attachmentWorldPosition(attachment);
        const bool selectedPoint = isSelected({EditorObjectKind::Attachment,
                                               attachment.id});
        const float markerRadius = selectedPoint
            ? 0.22f : std::clamp(0.12f * std::max(0.1f, attachment.localScale.x),
                                 0.08f, 0.5f);
        DebugVis::drawOverlayFilledSphere(
            camera, point, markerRadius,
            fadeMapOverlay(selectedPoint, point,
                selectedPoint ? glm::vec4(0.45f, 1.0f, 0.55f, 1.0f)
                              : glm::vec4(0.15f, 0.85f, 0.30f, 0.95f)));
    }
    for (const AuthoredConstraint& constraint : config.constraints) {
        AuthoredEndpointFrame fromFrame, toFrame;
        const MapConfigRegistry& registry = MapConfigRegistry::instance();
        if (!registry.resolveAuthoredEndpoint(constraint.from, fromFrame) ||
            !registry.resolveAuthoredEndpoint(constraint.to, toFrame))
            continue;
        const bool selected =
            isSelected({EditorObjectKind::Rope, constraint.id});
        const glm::vec4 color = selected
            ? glm::vec4(1.0f, 0.9f, 0.3f, 1.0f)
            : constraint.kind == "rope"
                ? glm::vec4(0.9f, 0.75f, 0.25f, 0.8f)
                : glm::vec4(0.35f, 0.85f, 1.0f, 0.8f);
        drawEditorLine(camera, fromFrame.worldPosition, toFrame.worldPosition,
                       fadeMapOverlay(selected, fromFrame.worldPosition, color));
        if (constraint.kind == "hinge" || constraint.kind == "motor") {
            const glm::vec3 axis = glm::length(constraint.axis) > 1e-4f
                ? glm::normalize(constraint.axis)
                : glm::vec3(0.0f, 1.0f, 0.0f);
            drawEditorLine(camera, fromFrame.worldPosition,
                           fromFrame.worldPosition + axis * 1.25f,
                           fadeMapOverlay(selected, fromFrame.worldPosition,
                                          glm::vec4(1.0f, 0.45f, 0.25f, 0.9f)));
        }
    }

    // Animation part-local gizmo handles. The selected part's three local axes
    // are drawn in world space; 2/3/4 drag them.
    if (mAnimationOpen && mAnimationEdit) {
        const PhysicalBodyPart* part =
            animationPartByName(animationTargetPlayer(), editingAnimationPart());
        if (part != nullptr) {
            const glm::vec3 origin = glm::vec3(part->worldTransform[3]);
            const glm::mat3 rotation(part->worldTransform);
            const float handleLength = EntityVisibility::gizmoWorldLength(
                EntityVisibility::mapGizmoScale(),
                glm::length(origin - THE_CAMERA.pos), THE_CAMERA.fov,
                static_cast<float>(gRenderer ? gRenderer->sceneHeight : 1080));
            const glm::vec4 axisColors[3] = {
                {1.0f, 0.28f, 0.28f, 0.95f},
                {0.30f, 1.0f, 0.36f, 0.95f},
                {0.38f, 0.50f, 1.0f, 0.95f}};
            for (int axis = 0; axis < 3; ++axis) {
                glm::vec3 direction = rotation[axis];
                const float len = glm::length(direction);
                if (len < 1e-5f)
                    continue;
                direction /= len;
                drawEditorLine(camera, origin,
                                   origin + direction * handleLength,
                                   axisColors[axis]);
            }
        }
    }

    const std::string mapMode = reg.current().worldMode;
    const bool showPlacedChunks = mapMode != "procedural";
    for (const AuthoredChunk& chunk : config.chunks) {
        if (!chunk.enabled || !chunk.visible) continue;
        const EditorObjectRef ref{EditorObjectKind::Chunk, chunk.id};
        const bool selected = isSelected(ref);
        if (!showPlacedChunks && !selected) continue;
        const glm::vec3 relCenter = (chunk.boundsMin + chunk.boundsMax) * 0.5f;
        const glm::vec3 half = glm::max(
            (chunk.boundsMax - chunk.boundsMin) * 0.5f, glm::vec3(0.5f));
        const glm::vec3 center = showPlacedChunks
            ? chunk.origin + relCenter : relCenter;
        const glm::vec4 color = selected ? glm::vec4(1.0f, 0.9f, 0.2f, 1.0f)
                                         : glm::vec4(0.35f, 0.75f, 1.0f, 0.8f);
        drawEditorWireBox(camera, center, half, color);
        if (chunk.parts.empty())
            DebugVis::drawDiagnosticWireSphere(camera, center, 0.5f, color);
    }

    for (const BombSite& site : config.bombSites) {
        if (!site.hasPosition) continue;
        const bool selected = isSelected({EditorObjectKind::BombSite, site.id});
        const glm::vec4 color = selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                                         : glm::vec4(1, 0.35f, 0.35f, 1);
        // The usable area is a horizontal circular zone. Draw a thin filled
        // disc plus an outline ring so its radius is readable from any angle.
        DebugVis::drawFilledCylinder(camera, site.position, glm::vec3(0, 0, 1),
            site.radius, 0.02f,
            glm::vec4(color.r, color.g, color.b,
                (selected ? 0.24f : 0.12f) * cfg.bombSiteAlpha));
        constexpr int kSegments = 48;
        glm::vec3 previous{0.0f};
        for (int i = 0; i <= kSegments; ++i) {
            const float angle = (float)i / (float)kSegments * 6.2831853f;
            const glm::vec3 point = site.position + glm::vec3(
                std::cos(angle) * site.radius, std::sin(angle) * site.radius, 0.0f);
            if (i > 0) drawEditorLine(camera, previous, point, color);
            previous = point;
        }
        drawEditorPointCross(camera, site.position, 0.5f, color);
        char label[128];
        std::snprintf(label, sizeof(label), "BOMB SITE %s r%.1f",
            site.id.c_str(), site.radius);
        if (showLabel({EditorObjectKind::BombSite, site.id}, false))
            DebugVis::drawDiagnosticWorldLabel(site.position + glm::vec3(0, 0, 0.8f),
                label, color);
    }

    {
        static std::unordered_map<std::string, std::string> sLastGoalOverlay;
        for (const ArenaGoalConfig& goal : config.arena.goals) {
            const EditorObjectRef ref{EditorObjectKind::GoalVolume, goal.id};
            const bool selected = isSelected(ref);
            const bool hovered = mHoverValid &&
                mHover.kind == EditorObjectKind::GoalVolume &&
                mHover.id == goal.id;
            const bool blue = goal.team == "blue";
            glm::vec4 color = blue ? glm::vec4(0.25f, 0.55f, 1.0f, 1.0f)
                                   : glm::vec4(1.0f, 0.5f, 0.15f, 1.0f);
            if (!goal.enabled) color = glm::vec4(0.5f, 0.5f, 0.5f, 0.8f);
            if (selected) color = glm::vec4(1.0f, 0.9f, 0.2f, 1.0f);
            else if (hovered) color = glm::vec4(0.4f, 1.0f, 1.0f, 1.0f);
            const glm::vec3 half = glm::max(glm::vec3(0.05f),
                                            goal.halfExtents);
            const glm::vec3 facing = glm::length(goal.facing) > 1e-4f
                ? glm::normalize(goal.facing) : glm::vec3(1.0f, 0.0f, 0.0f);
            // The scorer uses facing/lateral/up, so draw the same oriented
            // volume instead of an axis-aligned box that misleads rotated goals.
            const glm::vec3 lateral = glm::normalize(glm::vec3(
                -facing.y, facing.x, 0.0f));
            const glm::vec3 up(0.0f, 0.0f, 1.0f);
            glm::vec3 corners[8];
            for (int i = 0; i < 8; ++i)
            {
                const float sx = (i & 1) ? 1.0f : -1.0f;
                const float sy = (i & 2) ? 1.0f : -1.0f;
                const float sz = (i & 4) ? 1.0f : -1.0f;
                corners[i] = goal.center + facing * (sx * half.x) +
                    lateral * (sy * half.y) + up * (sz * half.z);
            }
            static const int kEdges[12][2] = {
                {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},
                {4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
            for (const auto& edge : kEdges)
                drawEditorLine(camera, corners[edge[0]],
                                   corners[edge[1]], color);
            drawEditorLine(camera, goal.center,
                               goal.center + facing * half.x, color);
            drawEditorPointCross(camera, goal.center, 0.35f, color);
            char label[192];
            std::snprintf(label, sizeof(label),
                          "GOAL %s team=%s ext=(%.2f %.2f %.2f) %s",
                          goal.id.c_str(), goal.team.c_str(),
                          goal.halfExtents.x, goal.halfExtents.y,
                          goal.halfExtents.z,
                          goal.enabled ? "ON" : "OFF");
            if (showLabel(ref, hovered))
                DebugVis::drawDiagnosticWorldLabel(
                    goal.center + glm::vec3(0, 0, half.z + 0.5f), label,
                    color);
            const std::string key = mapId() + ":" + goal.id;
            const std::string fingerprint = nlohmann::json{
                {"team", goal.team},
                {"center", {goal.center.x, goal.center.y, goal.center.z}},
                {"half_extents", {goal.halfExtents.x, goal.halfExtents.y,
                                  goal.halfExtents.z}},
                {"facing", {goal.facing.x, goal.facing.y, goal.facing.z}},
                {"enabled", goal.enabled}}.dump();
            if (sLastGoalOverlay[key] != fingerprint) {
                sLastGoalOverlay[key] = fingerprint;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.goal_volume.applied", goal.id,
                    "authored Vehicle Arena goal overlay matches the goal record",
                    0,
                    {{"map_id", mapId()}, {"goal_id", goal.id},
                     {"team", goal.team},
                     {"center", {goal.center.x, goal.center.y, goal.center.z}},
                     {"half_extents", {goal.halfExtents.x, goal.halfExtents.y,
                                       goal.halfExtents.z}},
                     {"facing", {goal.facing.x, goal.facing.y, goal.facing.z}},
                     {"enabled", goal.enabled},
                     {"revision", MapConfigRegistry::instance().revision()},
                     {"render_revision", mimita::game::worldPtr()
                         ? mimita::game::worldPtr()->render().renderRevision : 0},
                     {"result", "applied"}},
                    __FILE__, __LINE__, __func__);
            }
        }
    }

    if (config.payload.hasCartOrigin) {
        const bool selected = isSelected({EditorObjectKind::PayloadCartOrigin, "cart_origin"});
        DebugVis::drawDiagnosticWireSphere(camera, config.payload.cartOrigin, 0.65f,
            selected ? glm::vec4(1, 0.9f, 0.2f, 1) : glm::vec4(1, 0.55f, 0.1f, 1));
        if (showLabel({EditorObjectKind::PayloadCartOrigin, "cart_origin"}, false))
            DebugVis::drawDiagnosticWorldLabel(config.payload.cartOrigin + glm::vec3(0, 0, 1),
                "CART ORIGIN", selected ? glm::vec4(1, 0.9f, 0.2f, 1) : glm::vec4(1, 0.55f, 0.1f, 1));
    }

    if (!config.payload.route.empty()) {
        for (size_t i = 0; i < config.payload.route.size(); ++i) {
            const auto& point = config.payload.route[i];
            const bool selected = isSelected({EditorObjectKind::PayloadRoutePoint, point.id});
            const glm::vec4 color = selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                : (!point.enabled ? glm::vec4(0.45f, 0.45f, 0.45f, 1)
                : (point.final ? glm::vec4(1.0f, 0.25f, 0.2f, 1)
                : (point.checkpoint ? glm::vec4(1.0f, 0.85f, 0.25f, 1)
                                    : glm::vec4(1, 0.45f, 0.1f, 1))));
            DebugVis::drawDiagnosticWireSphere(camera, point.position,
                std::max(0.3f, point.radius * 0.25f), color);
            drawEditorPointCross(camera, point.position, 0.6f, color);
            char label[192];
            std::snprintf(label, sizeof(label),
                "ROUTE %d %s%s%s r%.1f w%d%s%.0fs",
                point.order, point.id.c_str(),
                point.enabled ? "" : " OFF",
                point.checkpoint ? " CP" : "",
                point.radius, point.waitTicks,
                point.final ? " FINAL" : "",
                point.timeBonusSeconds);
            if (showLabel({EditorObjectKind::PayloadRoutePoint, point.id}, false))
                DebugVis::drawDiagnosticWorldLabel(point.position + glm::vec3(0, 0, 0.7f), label, color);
            if (i + 1 < config.payload.route.size())
                drawEditorLine(camera, point.position,
                    config.payload.route[i + 1].position, color);
        }
    }

    if (mimita::game::worldPtr()) {
        for (const auto& object : mimita::game::worldPtr()->render().mesh.objects) {
            const MapGLBObjectOverride* override =
                MapConfigRegistry::instance().findGLBObjectOverride(object.id);
            if (override && override->deleted) continue;
            const bool selected = isSelected({EditorObjectKind::MapGLBObject, object.id});
            const bool hovered = mHoverValid && mHover.kind == EditorObjectKind::MapGLBObject &&
                                 mHover.id == object.id;
            const glm::vec3 center = (object.boundsMin + object.boundsMax) * 0.5f;
            const glm::vec3 half = glm::max(
                (object.boundsMax - object.boundsMin) * 0.5f, glm::vec3(0.05f));
            const glm::vec4 objectColor = fadeMapBounds(selected, center, half * 2.0f,
                glm::vec3(0.0f),
                selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                : hovered ? glm::vec4(0.4f, 1, 1, 1)
                          : withAlpha(glm::vec4(0.45f, 0.8f, 0.45f, 1),
                                      cfg.glbAlpha));
            drawEditorWireBox(camera, center, half, objectColor);
            DebugVis::drawDiagnosticWorldLabel(object.boundsMax + glm::vec3(0, 0, 0.3f),
                ("GLB " + object.name).c_str(), objectColor);
        }
    }

    for (const auto& block : config.blocks) {
        if (!block.enabled) continue;
        const bool selected = isSelected({EditorObjectKind::Block, block.id});
            const glm::vec4 color = fadeMapBounds(selected, block.position, block.size,
                block.rotationEuler,
                selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                : block.visible
                    ? withAlpha(glm::vec4(0.3f, 0.85f, 1, cfg.blockWireAlpha),
                                cfg.blockAlpha)
                    : glm::vec4(0.55f, 0.55f, 0.6f, 0.35f));
        drawOrientedBox(camera, block.position, block.size, block.rotationEuler, color);
        const std::string label = block.visible ? block.id
                                                : (block.id + " [hidden]");
        DebugVis::drawDiagnosticWorldLabel(block.position + glm::vec3(0, 0, block.size.z * 0.5f + 0.4f),
            label.c_str(), color);
    }

    for (const auto& vehicle : config.vehicles) {
        if (!vehicle.enabled) continue;
        const bool selected = isSelected({EditorObjectKind::Vehicle, vehicle.id});
        const bool hovered = mHoverValid && mHover.kind == EditorObjectKind::Vehicle &&
                             mHover.id == vehicle.id;
        const glm::vec4 color = fadeMapOverlay(selected, vehicle.position,
            selected ? glm::vec4(1, 0.9f, 0.2f, 1)
            : hovered ? glm::vec4(0.4f, 1, 1, 1)
                      : glm::vec4(0.9f, 0.55f, 0.2f, 1));
        const VehicleSpec* spec =
            VehicleConfigRegistry::instance().find(vehicle.templateId);
        const glm::vec3 half = spec ? spec->halfExtents : glm::vec3(2.5f, 1.5f, 0.5f);
        const glm::quat yawRotation =
            glm::angleAxis(vehicle.yaw, glm::vec3(0.0f, 0.0f, 1.0f));
        drawEditorWireBox(camera, vehicle.position, half, color);
        if (spec) {
            for (size_t i = 0; i < spec->wheels.size(); ++i) {
                const VehicleWheelSpec& wheel = spec->wheels[i];
                const glm::vec3 hub = vehicle.position + yawRotation * wheel.hub;
                const glm::vec3 axle = yawRotation * wheel.spinAxis;
                DebugVis::drawFilledCylinder(
                    camera, hub, axle, wheel.radius, wheel.width,
                    glm::vec4(0.75f, 0.78f, 0.82f, selected ? 0.9f : 0.55f));
                DebugVis::drawDiagnosticWireSphere(camera, hub,
                    std::max(0.08f, wheel.radius * 0.2f), color);
            }
        }
        if (showLabel({EditorObjectKind::Vehicle, vehicle.id}, hovered))
            DebugVis::drawDiagnosticWorldLabel(
                vehicle.position + glm::vec3(0, 0, half.z + 0.6f),
                (vehicle.id + " " + vehicle.templateId).c_str(), color);
    }

    for (const auto& entity : config.entities) {
        if (!entity.enabled) continue;
        const bool selected = isSelected({EditorObjectKind::Entity, entity.id});
        const bool hovered = mHoverValid && mHover.kind == EditorObjectKind::Entity &&
                             mHover.id == entity.id;
        glm::vec4 color = fadeMapOverlay(selected, entity.position,
            selected ? glm::vec4(1, 0.9f, 0.2f, 1)
            : hovered ? glm::vec4(0.4f, 1, 1, 1)
                      : withAlpha(glm::vec4(0.2f, 0.8f, 1, 1), cfg.entityAlpha));
        const glm::vec3 half = glm::max(entity.size * 0.5f, glm::vec3(0.25f));
        drawEditorWireBox(camera, entity.position, half, color);
        DebugVis::drawDiagnosticWorldLabel(entity.position + glm::vec3(0, 0, half.z + 0.4f),
            (entity.type + " " + entity.id).c_str(), color);
    }

    if (mChunkPreviewValid) {
        for (const auto& chunk : config.chunks) {
            if (chunk.id != mChunkPreviewChunkId) continue;
            for (const auto& part : chunk.parts) {
                const EditorObjectRef ref{EditorObjectKind::ChunkPart,
                                          chunk.id + "/" + part.id};
                const bool selected = isSelected(ref);
                const bool hovered = mHoverValid && mHover.kind == ref.kind &&
                                     mHover.id == ref.id;
                const glm::vec4 color = selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                    : hovered ? glm::vec4(0.4f, 1, 1, 1)
                              : withAlpha(glm::vec4(0.55f, 0.85f, 1.0f, 0.8f),
                                          cfg.chunkPartAlpha);
                drawOrientedBox(camera, mChunkPreviewOrigin + part.position,
                                part.size, part.rotationEuler, color);
                if (showLabel(ref, hovered))
                    DebugVis::drawDiagnosticWorldLabel(
                        mChunkPreviewOrigin + part.position +
                            glm::vec3(0, 0, part.size.z * 0.5f + 0.4f),
                        ("PART " + part.id + " " + part.kind).c_str(), color);
            }
            for (const auto& connector : chunk.connectors) {
                const EditorObjectRef ref{EditorObjectKind::ChunkConnector,
                                          chunk.id + "/" + connector.id};
                const bool selected = isSelected(ref);
                const bool hovered = mHoverValid && mHover.kind == ref.kind &&
                                     mHover.id == ref.id;
                const glm::vec4 color = selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                    : hovered ? glm::vec4(0.4f, 1, 1, 1)
                              : withAlpha(glm::vec4(1.0f, 0.55f, 0.2f, 1),
                                          cfg.connectorAlpha);
                const glm::vec3 center = mChunkPreviewOrigin + connector.position;
                glm::vec3 direction(1, 0, 0);
                if (connector.side == "west") direction = {-1, 0, 0};
                else if (connector.side == "north") direction = {0, 1, 0};
                else if (connector.side == "south") direction = {0, -1, 0};
                else if (connector.side == "up") direction = {0, 0, 1};
                else if (connector.side == "down") direction = {0, 0, -1};
                DebugVis::drawDiagnosticWireSphere(camera, center, 0.35f, color);
                drawEditorLine(camera, center, center + direction * 1.2f,
                                   color);
                if (showLabel(ref, hovered))
                    DebugVis::drawDiagnosticWorldLabel(
                        center + glm::vec3(0, 0, 0.5f),
                        ("CONNECTOR " + connector.id + " " + connector.side)
                            .c_str(),
                        color);
            }
            for (const auto& spawn : chunk.spawnPoints) {
                if (!spawn.enabled) continue;
                const EditorObjectRef ref{EditorObjectKind::ChunkSpawn,
                                          chunk.id + "/" + spawn.id};
                const bool selected = isSelected(ref);
                const bool hovered = mHoverValid && mHover.kind == ref.kind &&
                                     mHover.id == ref.id;
                const glm::vec4 color = selected ? glm::vec4(1, 0.9f, 0.2f, 1)
                    : hovered ? glm::vec4(0.4f, 1, 1, 1)
                              : withAlpha(glm::vec4(0.35f, 1.0f, 0.55f, 1),
                                          cfg.spawnAlpha);
                const glm::vec3 center = mChunkPreviewOrigin + spawn.position;
                DebugVis::drawDiagnosticWireSphere(camera, center, spawn.radius, color);
                drawEditorLine(camera, center,
                                   center + glm::vec3(0, 0, 1.2f), color);
                if (showLabel(ref, hovered))
                    DebugVis::drawDiagnosticWorldLabel(
                        center + glm::vec3(0, 0, spawn.radius + 0.4f),
                        ("SPAWN " + spawn.id + " " + spawn.allowedActors).c_str(),
                        color);
            }
        }
    }

    if (!mSelection.empty()) {
        const GizmoFrame frame = mapGizmoFrame();
        const float length = mapGizmoLength(frame.pivot);
        drawEditorPointCross(camera, frame.pivot, 0.3f,
                                 {1, 0.9f, 0.2f, 1});
        renderMapGizmo(camera, frame, length);
    }

    if (mSnapTargetValid)
        drawEditorPointCross(camera, mSnapTarget, 0.45f, {1, 1, 0.2f, 1});
    if (mVertexTargetValid || (mDrag.mode != DragMode::None &&
                               mDrag.vertexTargetValid)) {
        const glm::vec3 target = mDrag.mode != DragMode::None
            ? mDrag.vertexTarget : mVertexTarget;
        drawEditorPointCross(camera, target, 0.55f,
                                 {1.0f, 0.25f, 1.0f, 1.0f});
    }
    if (mHasSourceVertex || (mDrag.mode != DragMode::None &&
                             mDrag.hasSourceVertex)) {
        const glm::vec3 source = mDrag.mode != DragMode::None
            ? mDrag.originalPositions.front() +
                  (objectPosition(mDrag.primary) - mDrag.originalPositions.front()) +
                  mDrag.sourceVertexOffset
            : mSourceVertex;
        drawEditorPointCross(camera, source, 0.45f,
                                 {0.2f, 1.0f, 1.0f, 1.0f});
        if (mVertexTargetValid && mDrag.mode != DragMode::None)
            drawEditorLine(camera, source, mDrag.vertexTarget,
                               {1.0f, 0.25f, 1.0f, 0.9f});
    }
    // The normal debug pass runs before the editor and may be disabled.
    DebugVis::flushTris(camera);
    DebugVis::flushDiagnosticLines(camera);
    EntityVisibility::clearActiveDrawCategory();
}

void MapEditor::renderUI(GLFWwindow* window)
{
    if (!mActive) {
        if (mPlaytest.valid && LuauCodeEditor::isOpen())
            LuauCodeEditor::render(window, mapId());
        return;
    }
    const MapEditorConfigData& cfg = MapEditorConfig::instance().data();
    const float w = uiScreenW();
    const float h = uiScreenH();
    GuiLayout& layout =
        GuiLayoutManager::instance().getLayout("config/gui/map-editor.json");
    auto element = [&](const char* id) { return layout.get(id); };
    auto rectOf = [&](const char* id, const UIRect& fallback) {
        return layout.getRect(id, fallback);
    };
    auto bgOf = [&](const char* id, const glm::vec4& fallback) {
        const GuiElement* el = element(id);
        return el ? el->getBackgroundColorVec() : fallback;
    };
    auto textOf = [&](const char* id, const glm::vec4& fallback) {
        const GuiElement* el = element(id);
        return el ? el->getTextColorVec() : fallback;
    };
    auto outlineOf = [&](const char* id, const glm::vec4& fallback) {
        const GuiElement* el = element(id);
        return el && el->hasOutlineColor() ? el->getOutlineColorVec() : fallback;
    };
    auto fontOf = [&](const char* id, float fallback) {
        const GuiElement* el = element(id);
        return el && el->fontSize > 0.0f ? el->fontSize : fallback;
    };

    const glm::vec4 panel = bgOf("map-editor.panel", {0.04f, 0.05f, 0.08f, 0.82f});
    const glm::vec4 text = textOf("map-editor.title", {0.9f, 0.95f, 1.0f, 1.0f});
    const glm::vec4 dim = textOf("map-editor.summary", {0.65f, 0.72f, 0.82f, 1.0f});

    const UIRect panelRect = rectOf(
        "map-editor.panel", {16.0f, 16.0f, 700.0f, 104.0f});
    UiInputOwnership::instance().registerRegion("map.panel", panelRect);
    const UIRect toolbarRegion = rectOf(
        "map-editor.toolbar", {16.0f, 124.0f, 960.0f, 36.0f});
    UiInputOwnership::instance().registerRegion("map.toolbar", toolbarRegion);
    uiDrawRect(panelRect, panel, "map-editor-panel");
    char line[512];
    std::snprintf(line, sizeof(line), "MAP EDITOR  %s%s  freeze=%s%s",
        mapId().c_str(), dirty() ? " *" : "",
        mFreezeWorld ? "on" : "off",
        mCollisionDirty ? "  collision pending" : "");
    const UIRect titleRect = rectOf(
        "map-editor.title", {26.0f, 24.0f, 0.0f, 0.0f});
    uiDrawText(line, titleRect.x, titleRect.y,
        fontOf("map-editor.title", cfg.titleScale), text);
    std::snprintf(line, sizeof(line), "selected %zu  blocks=%zu  routes=%zu  entities=%zu  glb=%zu",
        mSelection.size(), MapConfigRegistry::instance().current().blocks.size(),
        MapConfigRegistry::instance().current().payload.route.size(),
        MapConfigRegistry::instance().current().entities.size(),
        mimita::game::worldPtr() ? mimita::game::worldPtr()->render().mesh.objects.size() : 0);
    const UIRect summaryRect = rectOf(
        "map-editor.summary", {26.0f, 52.0f, 0.0f, 0.0f});
    uiDrawText(line, summaryRect.x, summaryRect.y,
        fontOf("map-editor.summary", cfg.bodyScale), dim);
    const UIRect statusRect = rectOf(
        "map-editor.status", {26.0f, 78.0f, 0.0f, 0.0f});
    uiDrawText(mStatus.c_str(), statusRect.x, statusRect.y,
        fontOf("map-editor.status", cfg.bodyScale),
        textOf("map-editor.status", {0.55f, 1.0f, 0.7f, 1.0f}));

    // Show the applied gesture delta, including snapping, while the pointer is captured.
    if (mDrag.mode != DragMode::None && mDrag.moved) {
        const int axis = mDrag.gizmoHandle >= 0 ? mDrag.gizmoHandle % 3 : -1;
        const char* axisName = axis == 0 ? "X" : axis == 1 ? "Y" : "Z";
        const char* space = mDrag.feedbackLocal ? "local" : "global";
        char feedback[192]{};
        if (mDrag.mode == DragMode::RotateX || mDrag.mode == DragMode::RotateY ||
            mDrag.mode == DragMode::RotateZ) {
            std::snprintf(feedback, sizeof(feedback), "%+.2f deg about %s %s",
                mDrag.lastRotationDegrees, space, axisName);
        } else if (mDrag.mode == DragMode::Surface) {
            std::snprintf(feedback, sizeof(feedback), "global X %+.2f m  Y %+.2f m  Z %+.2f m",
                mDrag.feedbackDelta.x, mDrag.feedbackDelta.y, mDrag.feedbackDelta.z);
        } else if (mDrag.mode == DragMode::ScaleX || mDrag.mode == DragMode::ScaleY ||
                   mDrag.mode == DragMode::ScaleZ || mDrag.mode == DragMode::ScaleNegX ||
                   mDrag.mode == DragMode::ScaleNegY || mDrag.mode == DragMode::ScaleNegZ ||
                   mDrag.mode == DragMode::ScaleUniform) {
            if (mDrag.mode == DragMode::ScaleUniform)
                std::snprintf(feedback, sizeof(feedback), "scale size X %+.2f m  Y %+.2f m  Z %+.2f m",
                    mDrag.feedbackDelta.x, mDrag.feedbackDelta.y, mDrag.feedbackDelta.z);
            else
                std::snprintf(feedback, sizeof(feedback), "scale %+.2f m on %s %s",
                    mDrag.feedbackDelta[std::max(0, axis)], space, axisName);
        } else if (axis >= 0) {
            std::snprintf(feedback, sizeof(feedback), "%+.2f m along %s %s",
                glm::dot(mDrag.feedbackDelta, mDrag.gizmoAxis), space, axisName);
        }
        if (feedback[0]) {
            const float x = std::max(16.0f, w * 0.5f - 220.0f);
            const float y = std::max(170.0f, h - 86.0f);
            uiDrawRect({x, y, std::min(440.0f, w - x), 34.0f}, panel, "map-editor-transform-feedback");
            uiDrawText(feedback, x + 10.0f, y + 7.0f, cfg.bodyScale, text);
        }
    }

    const glm::vec4 actionColor = bgOf(
        "map-editor.toolbar-button", {0.16f, 0.25f, 0.34f, 0.94f});
    const float actionFont = fontOf("map-editor.toolbar-button", 0.28f);
    const char* actions[] = {"Add Block", "Add Chunk", "Add Connector",
                             "Add Spawn", "Add Player Spawn",
                             "Add Monster Volume", "Preview Connections",
                             "Delete", "Save", "Reload"};
    const char* actionIds[] = {"map-editor.add-block", "map-editor.add-chunk",
                               "map-editor.add-connector",
                               "map-editor.add-spawn",
                               "map-editor.add-player-spawn",
                               "map-editor.add-monster-volume",
                               "map-editor.preview-connections",
                               "map-editor.delete",
                               "map-editor.save", "map-editor.reload"};
    static bool layoutLogged = false;
    if (!layoutLogged && !layout.elementIds().empty()) {
        layoutLogged = true;
        nlohmann::json rects = nlohmann::json::array();
        for (const char* id : actionIds) {
            const UIRect r = layout.getRect(id, {0, 0, 0, 0});
            rects.push_back({{"id", id}, {"x", r.x}, {"y", r.y},
                             {"w", r.w}, {"h", r.h}});
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "map-editor.gui.layout", "config/gui/map-editor.json",
            "map editor toolbar layout loaded from JSON", 0,
            {{"path", "config/gui/map-editor.json"},
             {"elements", layout.elementIds().size()},
             {"toolbar", rects}},
            __FILE__, __LINE__, __func__);
    }
    for (int i = 0; i < 10; ++i) {
        const UIRect fallback{16.0f + i * 96.0f, 124.0f, 90.0f, 36.0f};
        const UIRect rect = layout.getRect(actionIds[i], fallback);
        if (uiButton(window, actions[i],
                     {rect.x, rect.y, rect.w, rect.h}, actionColor,
                     actions[i], nullptr, nullptr, nullptr, nullptr,
                     actionFont).clicked) {
            switch (i) {
            case 0: if (mChunkPreviewValid) addChunkPart(); else addBlock(); break;
            case 1: addChunk(); break;
            case 2: addConnector(); break;
            case 3: addChunkSpawn(); break;
            case 4: addPlayerSpawn(); break;
            case 5: addMonsterVolume(); break;
            case 6: previewConnections(); break;
            case 7: deleteEdit(); break;
            case 8: save(); break;
            case 9: reload(); break;
            }
        }
    }

    const UIRect playTestRect = layout.getRect(
        "map-editor.playtest", {1040.0f, 124.0f, 115.0f, 36.0f});
    if (uiButton(window, "Play Test",
                 {playTestRect.x, playTestRect.y, playTestRect.w, playTestRect.h},
                 {0.16f, 0.42f, 0.24f, 0.98f}, "mapeditor_playtest_button",
                 nullptr, nullptr, nullptr, nullptr, actionFont).clicked)
        playTest(false);

    if (uiButton(window, "Animation", {16.0f, 166.0f, 110.0f, 32.0f},
                 mAnimationOpen ? glm::vec4{0.22f, 0.52f, 0.34f, 0.95f}
                                : actionColor,
                 "map-editor.animation-toggle", nullptr, nullptr, nullptr,
                 nullptr, 0.26f).clicked) {
        setAnimationOpen(!mAnimationOpen);
    }
    if (uiButton(window, "Environment", {132.0f, 166.0f, 120.0f, 32.0f},
                 mEnvironmentOpen ? glm::vec4{0.22f, 0.52f, 0.34f, 0.95f}
                                  : actionColor,
                 "map-editor.environment-toggle", nullptr, nullptr, nullptr,
                 nullptr, 0.26f).clicked) {
        setEnvironmentOpen(!mEnvironmentOpen);
    }
    if (uiButton(window, "Editor settings", {610.0f, 166.0f, 140.0f, 32.0f},
                 actionColor, "map-editor.settings-toggle", nullptr, nullptr,
                 nullptr, nullptr, 0.26f).clicked)
        sEditorSettingsOpen = !sEditorSettingsOpen;
    if (sEditorSettingsOpen) {
        UiInputOwnership::instance().registerRegion("map.settings.panel", {610.0f, 204.0f, 280.0f, 154.0f}, 3);
        uiDrawRect({610.0f, 204.0f, 280.0f, 154.0f}, {0.05f, 0.07f, 0.10f, 0.97f}, "map-settings-bg");
        if (uiButton(window, autoRevealSelection() ? "Auto reveal: ON" : "Auto reveal: OFF",
                     {620.0f, 214.0f, 160.0f, 26.0f}, actionColor, "map-auto-reveal",
                     nullptr, nullptr, nullptr, nullptr, 0.24f).clicked) {
            sAutoRevealOverride = autoRevealSelection() ? 0 : 1;
            sRevealSelectionPending = false;
        }
        uiDrawText("Gizmo size", 620.0f, 253.0f, 0.26f, text);
        if (uiButton(window, "-", {620.0f, 278.0f, 34.0f, 26.0f}, actionColor,
                     "map-gizmo-smaller", nullptr, nullptr, nullptr, nullptr, 0.24f).clicked)
            sGizmoScaleOverride = std::clamp(editorGizmoScale() / 1.25f, 0.1f, 4.0f);
        if (uiButton(window, "+", {730.0f, 278.0f, 34.0f, 26.0f}, actionColor,
                     "map-gizmo-larger", nullptr, nullptr, nullptr, nullptr, 0.24f).clicked)
            sGizmoScaleOverride = std::clamp(editorGizmoScale() * 1.25f, 0.1f, 4.0f);
        char scaleText[24];
        std::snprintf(scaleText, sizeof(scaleText), "%.2fx", editorGizmoScale());
        uiDrawText(scaleText, 666.0f, 282.0f, 0.24f, text);
        if (uiButton(window, LuauCodeEditor::luaAutoReloadEnabled()
                         ? "Lua auto reload: ON" : "Lua auto reload: OFF",
                     {620.0f, 318.0f, 190.0f, 28.0f}, actionColor,
                     "map-lua-auto-reload", nullptr, nullptr, nullptr, nullptr, 0.24f).clicked)
            LuauCodeEditor::setLuaAutoReloadEnabled(
                !LuauCodeEditor::luaAutoReloadEnabled());
    }
    const char* toolNames[] = {"1 Select", "2 Move", "3 Scale", "4 Rotate"};
    for (int i = 0; i < 4; ++i) {
        const int toolKey = i + 1;
        if (uiButton(window, toolNames[i],
                     {260.0f + i * 86.0f, 166.0f, 80.0f, 32.0f},
                     static_cast<int>(mMapTool) == toolKey
                         ? glm::vec4{0.76f, 0.53f, 0.16f, 0.98f}
                         : actionColor,
                     ("map-editor-tool-" + std::to_string(toolKey)).c_str(),
                     nullptr, nullptr, nullptr, nullptr, 0.24f).clicked) {
            setMapTool(toolKey);
        }
    }
    if (mAnimationOpen) {
        const UIRect animRect{
            16.0f, 204.0f, 480.0f,
            std::max(260.0f, h - 224.0f)};
        UiInputOwnership::instance().registerRegion("map.animation.panel",
                                                    animRect, 3);
        renderAnimationPanel(window, animRect);
    }
    if (mEnvironmentOpen) {
        const UIRect envRect{
            16.0f, 204.0f, 480.0f,
            std::max(300.0f, h - 224.0f)};
        UiInputOwnership::instance().registerRegion("map.environment.panel",
                                                    envRect, 3);
        renderEnvironmentPanel(window, envRect);
    }

    std::vector<EditorObjectRef> objects;
    collectEditorObjects(objects);
    const float px = w - cfg.outlinerWidth;
    const float py = cfg.outlinerTop;
    const float pw = cfg.outlinerWidth;
    const float ph = h - py - cfg.outlinerBottomPadding;
    UiInputOwnership::instance().registerRegion("map.outliner",
                                                {px, py, pw, ph}, 1);
    uiDrawRect({px, py, pw, ph}, bgOf("map-editor.outliner", panel),
               "map-editor-outliner");
    std::snprintf(line, sizeof(line), "OBJECTS %zu %s", objects.size(),
                  mSimulationPaused ? "PAUSED" : "PLAYING");
    uiDrawText(line, px + 10.0f, py + 8.0f,
        fontOf("map-editor.outliner-title", cfg.bodyScale),
        textOf("map-editor.outliner-title", text));
    if (uiButton(window, "PLAY",
                 {px + pw - 142.0f, py + 6.0f, 60.0f, 22.0f},
                 {0.12f, 0.34f, 0.20f, 0.95f}, "mapeditor_play_button",
                 nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
        setSimulationPaused(false);
    }
    if (uiButton(window, "PAUSE",
                 {px + pw - 76.0f, py + 6.0f, 66.0f, 22.0f},
                 {0.36f, 0.24f, 0.12f, 0.95f}, "mapeditor_pause_button",
                 nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
        setSimulationPaused(true);
    }

    UIRect searchRect{px + 8.0f, py + 32.0f, pw - 20.0f, 26.0f};
    UITextInputOptions searchOptions;
    searchOptions.maxLength = 80;
    searchOptions.placeholder = "search id / name / kind";
    searchOptions.placeholderWhileFocused = true;
    searchOptions.submitOnEnter = false;
    mOutlinerSearchFocused = uiTextInputRenderScreen(
        window, "mapeditor_search", searchRect, mOutlinerSearch, searchOptions);
    mOutlinerSearch.focused = mOutlinerSearchFocused;
    mOutlinerFilter = mOutlinerSearch.value;

    syncPropertyPositionFields();
    syncChunkPropertyFields();

    const float listY = py + kOutlinerHeaderHeight;
    const float listH = std::max(40.0f,
        ph - kOutlinerHeaderHeight - cfg.propertiesHeight - kOutlinerListGap);
    const UIRect listRect{px + 4.0f, listY, pw - 8.0f, listH};
    const float scrollbarSpace = cfg.scrollbarWidth + cfg.scrollbarInset + 6.0f;
    bool showWorld;
    const auto projectRows = projectExplorerRows(showWorld);
    const int projectRowCount = (int)projectRows.size();
    const int totalRows = projectRowCount + (showWorld ? (int)objects.size() : 0);
    const float contentHeight = std::max(listH,
        (float)totalRows * cfg.rowHeight + 4.0f);
    if (sRevealSelectionPending && !mSelection.empty() && showWorld) {
        const auto it = std::find(objects.begin(), objects.end(), mSelection.front());
        if (it != objects.end()) {
            const float top = (projectRowCount + static_cast<int>(it - objects.begin())) * cfg.rowHeight;
            const float bottom = top + cfg.rowHeight;
            if (top < mOutlinerScroll.scrollY) mOutlinerScroll.scrollY = top;
            else if (bottom > mOutlinerScroll.scrollY + listH)
                mOutlinerScroll.scrollY = bottom - listH;
            sRevealSelectionPending = false;
        } else if (!mOutlinerFilter.empty()) {
            mOutlinerSearch.value.clear();
            mOutlinerFilter.clear();
        } else sRevealSelectionPending = false;
    }
    const double now = glfwGetTime();
    if (now - mLastLayoutLogTime >= 5.0 ||
        (int)objects.size() != mLastLayoutObjectCount) {
        mLastLayoutLogTime = now;
        mLastLayoutObjectCount = (int)objects.size();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.outliner_layout", mapId(),
            "screen-space outliner layout and visible object count", 0,
            {{"screen_w", w}, {"screen_h", h},
             {"panel_x", px}, {"panel_y", py}, {"panel_w", pw}, {"panel_h", ph},
             {"list_x", listRect.x}, {"list_y", listRect.y},
             {"list_w", listRect.w}, {"list_h", listRect.h},
             {"object_count", objects.size()},
             {"scroll_y", mOutlinerScroll.scrollY},
             {"scrollbar_width", cfg.scrollbarWidth},
             {"scrollbar_inset", cfg.scrollbarInset},
             {"properties_height", cfg.propertiesHeight}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    uiBeginScreenScrollArea(window, listRect, contentHeight, mOutlinerScroll,
        cfg.scrollbarWidth, cfg.scrollbarInset);
    const int firstRow = std::max(0, (int)(mOutlinerScroll.scrollY / cfg.rowHeight) - 1);
    const int visibleRows = (int)(listH / cfg.rowHeight) + 3;
    const glm::vec2 listCursor = cursorScreen(nullptr, mMouseX, mMouseY);
    int hoveredRow = -1;
    if (!explorerMenu && listCursor.x >= listRect.x && listCursor.x < listRect.x + listRect.w - scrollbarSpace &&
        listCursor.y >= listY && listCursor.y < listY + listH) {
        const int candidate = (int)std::floor((listCursor.y - listY + mOutlinerScroll.scrollY) / cfg.rowHeight);
        if (candidate >= 0 && candidate < totalRows) hoveredRow = candidate;
    }
    std::string hoverKey;
    if (hoveredRow >= 0 && hoveredRow < projectRowCount)
        hoverKey = projectRowIdentity(projectRows[(size_t)hoveredRow]);
    if (hoverKey != explorerHover) {
        explorerHover = hoverKey;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.explorer.hover", hoverKey, "project explorer hover changed", 0,
            {{"key", hoverKey}}, __FILE__, __LINE__, __FUNCTION__);
    }
    auto drawHoverBorder = [&](int row, float rowY) {
        if (row != hoveredRow) return;
        const UIRect r{px + 8.0f, rowY, listRect.w - scrollbarSpace - 8.0f, cfg.rowHeight - 2.0f};
        const glm::vec4 color = outlineOf("map-editor.row-hover", {0.55f, 0.80f, 1.0f, 1.0f});
        const float thickness = 2.0f;
        uiDrawRect({r.x, r.y, r.w, thickness}, color, "map-editor-hover-top");
        uiDrawRect({r.x, r.y + r.h - thickness, r.w, thickness}, color, "map-editor-hover-bottom");
        uiDrawRect({r.x, r.y + thickness, thickness, r.h - 2 * thickness}, color, "map-editor-hover-left");
        uiDrawRect({r.x + r.w - thickness, r.y + thickness, thickness, r.h - 2 * thickness}, color, "map-editor-hover-right");
    };
    for (int row = firstRow; row < firstRow + visibleRows; ++row) {
        if (row < 0 || row >= totalRows) break;
        const float rowY = listY + row * cfg.rowHeight - mOutlinerScroll.scrollY;
        if (row < projectRowCount) {
            const auto& item = projectRows[(size_t)row];
            if (projectRowSelected(item)) {
                const UIRect rect{px + 8.0f, rowY, listRect.w - scrollbarSpace - 8.0f, cfg.rowHeight - 2.0f};
                uiDrawRect(rect, bgOf("map-editor.row-selected", {0.24f, 0.42f, 0.68f, 0.9f}), "map-editor-row-selected");
                uiDrawRectOutline(rect, outlineOf("map-editor.row-selected", {0.65f, 0.85f, 1.0f, 1.0f}), "map-editor-row-selected-outline");
            }
            drawHoverBorder(row, rowY);
            const std::string prefix = item.expandable ? (explorerIsOpen(item.key) ? "[-] " : "[+] ") : "    ";
            const std::string label = prefix + item.label;
            uiDrawText(label.c_str(), px + 12.0f + item.depth * 14.0f,
                rowY + 5.0f, cfg.rowScale, text);
            continue;
        }
        const EditorObjectRef& ref = objects[(size_t)(row - projectRowCount)];
        const bool selected = isSelected(ref);
        if (selected) {
            uiDrawRect({px + 8.0f, rowY, listRect.w - scrollbarSpace - 8.0f,
                cfg.rowHeight - 2.0f},
                bgOf("map-editor.row-selected", {0.24f, 0.42f, 0.68f, 0.9f}),
                "map-editor-row-selected");
            uiDrawRectOutline({px + 8.0f, rowY, listRect.w - scrollbarSpace - 8.0f,
                cfg.rowHeight - 2.0f},
                outlineOf("map-editor.row-selected", {0.65f, 0.85f, 1.0f, 1.0f}),
                "map-editor-row-selected-outline");
        }
        drawHoverBorder(row, rowY);
        glm::vec4 color = selected ? glm::vec4(1, 0.95f, 0.55f, 1) : text;
        if (!selected) {
            switch (ref.kind) {
                case EditorObjectKind::MapGLBObject:
                    color = textOf("map-editor.row-glb", {0.55f, 0.9f, 0.6f, 1}); break;
                case EditorObjectKind::BombSite:
                    color = textOf("map-editor.row-bombsite", {1, 0.35f, 0.35f, 1}); break;
                case EditorObjectKind::GoalVolume:
                    color = textOf("map-editor.row-goal", {0.45f, 0.75f, 1.0f, 1}); break;
                case EditorObjectKind::PayloadRoutePoint:
                    color = textOf("map-editor.row-route", {1, 0.55f, 0.2f, 1}); break;
                case EditorObjectKind::PayloadCartOrigin:
                    color = textOf("map-editor.row-cart", {1, 0.75f, 0.2f, 1}); break;
                case EditorObjectKind::Block:
                    color = textOf("map-editor.row-block", {0.4f, 0.8f, 1, 1}); break;
                case EditorObjectKind::Vehicle:
                    color = textOf("map-editor.row-vehicle", {1, 0.65f, 0.25f, 1}); break;
                case EditorObjectKind::Entity:
                    color = textOf("map-editor.row-entity", {0.7f, 0.8f, 1, 1}); break;
                case EditorObjectKind::ChunkPart:
                    color = textOf("map-editor.row-chunk-part", {0.55f, 0.85f, 1, 1}); break;
                case EditorObjectKind::ChunkConnector:
                    color = textOf("map-editor.row-connector", {1.0f, 0.65f, 0.2f, 1}); break;
                case EditorObjectKind::ChunkSpawn:
                    color = textOf("map-editor.row-spawn", {0.35f, 1.0f, 0.55f, 1}); break;
                case EditorObjectKind::Chunk:
                    color = textOf("map-editor.row-chunk", {0.9f, 0.85f, 0.4f, 1}); break;
                case EditorObjectKind::GenerationZone:
                    color = textOf("map-editor.row-zone", {0.85f, 0.5f, 1.0f, 1}); break;
                case EditorObjectKind::Attachment:
                    color = textOf("map-editor.row-attachment", {0.35f, 1.0f, 0.45f, 1}); break;
                case EditorObjectKind::Rope:
                    color = textOf("map-editor.row-rope", {1.0f, 0.85f, 0.35f, 1}); break;
                case EditorObjectKind::Folder:
                    color = textOf("map-editor.row-folder", {1.0f, 0.82f, 0.35f, 1}); break;
                case EditorObjectKind::SpawnPoint:
                    color = textOf("map-editor.row-spawnpoint", {0.35f, 1.0f, 0.85f, 1}); break;
            }
        }
        std::string prefix;
        int depth = 0;
        if (ref.kind == EditorObjectKind::Folder) {
            prefix = folderExpanded(ref.id) ? "v " : "> ";
        }
        if (ref.kind == EditorObjectKind::Block || ref.kind == EditorObjectKind::AuthoredActor || ref.kind == EditorObjectKind::Attachment) {
            bool hasChildren = false;
            for (const MapAttachment& attachment :
                 MapConfigRegistry::instance().attachments()) {
                if (kindName(ref.kind) == attachment.parentKind &&
                    ref.id == attachment.parentId) { hasChildren = true; break; }
            }
            const auto it = mExpandedObjects.find(ref.id);
            const bool expanded = it != mExpandedObjects.end() ? it->second : false;
            if (hasChildren) prefix = expanded ? "v " : "> ";
            if (ref.kind == EditorObjectKind::Attachment) {
                std::string parentId = ref.id;
                std::string parentKind = "attachment";
                int guard = 0;
                while (parentKind == "attachment" && guard++ < 64) {
                    const MapAttachment* node = nullptr;
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments())
                        if (attachment.id == parentId) { node = &attachment; break; }
                    if (!node) break;
                    parentId = node->parentId;
                    parentKind = node->parentKind;
                    ++depth;
                }
            }
        }
        char rowText[320];
        if (ref.kind == EditorObjectKind::MapGLBObject) {
            const MapGLBObject* object = mapObjectFor(ref);
            std::snprintf(rowText, sizeof(rowText), "%s%s  %s",
                prefix.c_str(), ref.id.c_str(), object ? object->name.c_str() : "");
        } else if (ref.kind == EditorObjectKind::Folder) {
            const MapObjectGroup* folder =
                MapConfigRegistry::instance().findObjectGroup(ref.id);
            const std::string name = folder ? folder->name : ref.id;
            if (name.empty() || name == ref.id)
                std::snprintf(rowText, sizeof(rowText), "%sfolder  %s",
                    prefix.c_str(), ref.id.c_str());
            else
                std::snprintf(rowText, sizeof(rowText), "%sfolder  %s (%s)",
                    prefix.c_str(), name.c_str(), ref.id.c_str());
        } else {
            // R-MAP-EDITOR-OBJECT-01: child storage uses MapAttachment for
            // several authored types. Show the authored type in the explorer.
            const MapAttachment* child = attachmentFor(ref);
            const std::string displayKind = child && !child->type.empty()
                ? child->type : kindName(ref.kind);
            const std::string name = objectName(ref);
            if (name.empty() || name == ref.id) {
                std::snprintf(rowText, sizeof(rowText), "%s%s  %s",
                    prefix.c_str(), displayKind.c_str(), ref.id.c_str());
            } else {
                std::snprintf(rowText, sizeof(rowText), "%s%s  %s (%s)",
                    prefix.c_str(), displayKind.c_str(), name.c_str(), ref.id.c_str());
            }
        }
        std::string rowDisplay = rowText;
        switch (ref.kind) {
        case EditorObjectKind::Block: {
            const AuthoredBlock* block = blockFor(ref);
            if (block) {
                if (!block->enabled) rowDisplay += " [disabled]";
                if (!block->visible) rowDisplay += " [hidden]";
            }
            break;
        }
        case EditorObjectKind::Entity: {
            const MapEntity* entity = entityFor(ref);
            if (entity) {
                if (!entity->enabled) rowDisplay += " [disabled]";
                if (!entity->visible) rowDisplay += " [hidden]";
            }
            break;
        }
        case EditorObjectKind::Vehicle: {
            const MapVehicleSpawn* vehicle = vehicleFor(ref);
            if (vehicle && !vehicle->enabled) rowDisplay += " [disabled]";
            break;
        }
        case EditorObjectKind::GenerationZone:
            for (const GenerationZone& zone :
                 MapConfigRegistry::instance().generationZones())
                if (zone.id == ref.id && !zone.enabled) {
                    rowDisplay += " [disabled]";
                    break;
                }
            break;
        case EditorObjectKind::MapGLBObject: {
            const MapGLBObject* object = mapObjectFor(ref);
            const MapGLBObjectOverride* override =
                MapConfigRegistry::instance().findGLBObjectOverride(ref.id);
            if ((override && override->deleted) || (object && object->hidden))
                rowDisplay += override && override->deleted ? " [deleted]" : " [hidden]";
            break;
        }
        case EditorObjectKind::SpawnPoint: {
            const SpawnPoint* spawn = spawnPointFor(ref);
            const MapSpawnManifestEntry* manifestEntry = spawn
                ? MapConfigRegistry::instance().findSpawnManifestEntry(
                    spawn->stableId, ref.id)
                : nullptr;
            rowDisplay += " [glb spawn]";
            if (manifestEntry && (!manifestEntry->enabled || manifestEntry->orphaned))
                rowDisplay += " [disabled]";
            break;
        }
        default:
            break;
        }
        const float rowX = px + 12.0f + (projectRowCount ? 28.0f : 0.0f) +
            (ref.indent + depth) * 16.0f;
        char iconGlyph = 'o';
        glm::vec4 iconColor{0.32f, 0.36f, 0.42f, 0.95f};
        if (ref.kind == EditorObjectKind::AuthoredActor) {
            iconGlyph = 'A';
            iconColor = {0.20f, 0.58f, 0.36f, 0.95f};
        } else if (ref.kind == EditorObjectKind::Folder) {
            const MapObjectGroup* folder =
                MapConfigRegistry::instance().findObjectGroup(ref.id);
            const bool model = folder && folder->type == "model";
            iconGlyph = model ? 'M' : 'F';
            iconColor = model ? glm::vec4{0.22f, 0.42f, 0.68f, 0.95f}
                              : glm::vec4{0.38f, 0.38f, 0.42f, 0.95f};
        } else if (ref.kind == EditorObjectKind::Attachment) {
            const MapAttachment* child = attachmentFor(ref);
            const std::string type = child ? child->type : std::string();
            if (actorPartType(type)) {
                iconGlyph = 'P';
                iconColor = {0.72f, 0.46f, 0.20f, 0.95f};
            } else if (type == "ActorObject") {
                iconGlyph = 'O';
                iconColor = {0.24f, 0.56f, 0.62f, 0.95f};
            } else if (type == "WeaponModel") {
                iconGlyph = 'W';
                iconColor = {0.56f, 0.34f, 0.62f, 0.95f};
            } else if (type == "WeaponPart") {
                iconGlyph = 'p';
                iconColor = {0.50f, 0.38f, 0.68f, 0.95f};
            } else if (type == "Script") {
                iconGlyph = 'S';
                iconColor = {0.55f, 0.48f, 0.22f, 0.95f};
            } else if (type == "CosmeticEffect") {
                iconGlyph = 'E';
                iconColor = {0.64f, 0.30f, 0.44f, 0.95f};
            } else {
                iconGlyph = 'c';
                iconColor = {0.34f, 0.44f, 0.52f, 0.95f};
            }
        } else if (ref.kind == EditorObjectKind::MapGLBObject) {
            iconGlyph = 'G';
            iconColor = {0.22f, 0.46f, 0.66f, 0.95f};
        } else if (ref.kind == EditorObjectKind::Block) {
            iconGlyph = 'B';
            iconColor = {0.35f, 0.50f, 0.58f, 0.95f};
        } else if (ref.kind == EditorObjectKind::Entity) {
            iconGlyph = 'E';
            iconColor = {0.46f, 0.42f, 0.24f, 0.95f};
        }
        uiDrawRect({rowX, rowY + 4.0f, 16.0f, 16.0f}, iconColor, "outliner-icon");
        char glyphText[2] = {iconGlyph, '\0'};
        uiDrawText(glyphText, rowX + 4.5f, rowY + 5.0f, cfg.rowScale,
                   {0.96f, 0.97f, 1.0f, 1.0f});
        uiDrawText(rowDisplay.c_str(), rowX + 20.0f,
            rowY + 5.0f, cfg.rowScale, color);
    }
    uiEndScreenScrollArea(listRect, contentHeight, mOutlinerScroll,
        cfg.scrollbarWidth, cfg.scrollbarInset);
    if (explorerMenu && !MapEditor::instance().explorerProjectId().empty()) {
        const UIRect menuRect{explorerMenuPos.x, explorerMenuPos.y, 150.0f, 32.0f};
        UiInputOwnership::instance().registerRegion("map.project-explorer-menu", menuRect);
        if (uiButton(window, "Add Script", GuiCoordinateSystem::instance().screenToDesign(menuRect), glm::vec4(0.15f, 0.24f, 0.35f, 1),
            "map.project-explorer-add-script").clicked) {
            explorerMenu = false;
            createWorldProjectScript(MapEditor::instance().explorerProjectId());
            explorerNextRefresh = 0;
        }
    }

    const float propY = listY + listH + kOutlinerListGap;
    const float propH = std::max(0.0f, py + ph - propY);
    auto drawActorInspectorField = [&](float x, float y, float width,
                                      const std::string& key,
                                      const std::string& label,
                                      const std::string& value) -> float {
        UITextInputState& st = actorFieldInput("actorfield:" + key);
        if (!st.focused) st.value = value;
        uiDrawText(label.c_str(), x, y + 3.0f, cfg.rowScale, dim);
        UIRect field{x + 104.0f, y, std::max(40.0f, width - 108.0f), 22.0f};
        UITextInputOptions options;
        options.maxLength = 512;
        options.submitOnEnter = false;
        options.selectAllOnFocus = true;
        const bool wasFocused = st.focused;
        st.focused = uiTextInputRenderScreen(
            window, ("actorfield_" + key).c_str(), field, st, options);
        if (!wasFocused && st.focused) {
            // A clicked field owns text focus; commit and blur any sibling
            // actor field even when it renders later in the same frame.
            const std::string ownId = "actorfield:" + key;
            for (auto& entry : gActorFieldInputs) {
                if (entry.first == ownId || !entry.second.focused) continue;
                entry.second.focused = false;
                commitActorFieldInput(entry.first);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.actor.field.focused", key,
                "actor inspector field focused for editing", 0,
                nlohmann::json{{"map", mapId()}, {"field", key},
                               {"widget_id", "actorfield_" + key},
                               {"object_id", mSelection.empty()
                                    ? std::string() : mSelection.front().id},
                               {"revision", MapConfigRegistry::instance().revision()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (wasFocused && !st.focused)
            commitActorFieldInput("actorfield:" + key);
        return y + 26.0f;
    };
    uiDrawRect({px + 4.0f, propY, pw - 8.0f, propH},
        bgOf("map-editor.properties", {0.03f, 0.04f, 0.06f, 0.9f}),
        "map-editor-properties");
    if (!explorerSelection.empty()) {
        const ProjectRow& selected = explorerSelection.back();
        uiDrawText(("SELECTED  " + selected.label).c_str(), px + 10.0f, propY + 8.0f, cfg.rowScale, text);
        uiDrawText(("Project  " + explorerProjectId()).c_str(), px + 10.0f, propY + 32.0f, cfg.rowScale, dim);
        if (explorerSelection.size() > 1)
            uiDrawText((std::to_string(explorerSelection.size()) + " rows selected").c_str(),
                px + 10.0f, propY + 56.0f, cfg.rowScale, dim);
        if (selected.kind == ProjectRowKind::Script) {
            for (const auto& script : explorerScripts) {
                if (script.scriptId != selected.key) continue;
                uiDrawText(("Path  " + script.path).c_str(), px + 10.0f, propY + 56.0f, cfg.rowScale, dim);
                uiDrawText(("Context  " + script.context).c_str(), px + 10.0f, propY + 80.0f, cfg.rowScale, dim);
                if (uiButton(window, "Open Script", {px + 10.0f, propY + 108.0f, 110.0f, 22.0f},
                    {0.16f, 0.28f, 0.40f, 0.95f}, "mapeditor_open_project_script").clicked)
                    openWorldProjectScript(explorerProjectId(), selected.key);

                const bool reveal = uiButton(window, "Open in File Explorer",
                    {px + 10.0f, propY + 136.0f, 168.0f, 22.0f},
                    {0.16f, 0.28f, 0.40f, 0.95f}, "mapeditor_reveal_script_file").clicked;
                const bool copy = uiButton(window, "Copy Path",
                    {px + 10.0f, propY + 164.0f, 110.0f, 22.0f},
                    {0.16f, 0.28f, 0.40f, 0.95f}, "mapeditor_copy_script_file").clicked;
                if (reveal || copy) {
                    // R-EDITOR-SCRIPT-FILE-01: use the store's readable working file.
                    namespace fs = std::filesystem;
                    const std::string projectId = explorerProjectId();
                    const fs::path name = fs::path(script.path).filename();
                    std::error_code ec;
                    fs::path file;
                    std::string absolutePath;
                    bool ok = false;
                    std::string reason;
                    if (!MimitaWorldProject::WorldProjectStore::validProjectId(projectId)
                        || name.empty() || name.extension() != ".luau") {
                        reason = "invalid_script_path";
                    } else {
                        file = fs::absolute(fs::path(
                            MimitaWorldProject::WorldProjectStore::instance().root())
                            / projectId / "working" / "scripts" / name, ec);
                        const auto utf8 = file.u8string();
                        absolutePath.assign(utf8.begin(), utf8.end());
                        if (ec || !fs::is_regular_file(file, ec)) {
                            reason = "file_missing";
                        } else if (copy) {
                            ok = mimita::game::hostClipboardSet(absolutePath);
                            if (!ok) reason = "clipboard_failed";
                        } else {
                            ok = revealScriptFile(file);
                            if (!ok) reason = "explorer_failed";
                        }
                    }
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        ok ? (copy ? "code_editor.script_file.path_copied"
                                   : "code_editor.script_file.revealed")
                           : "code_editor.script_file.action_failed",
                        script.scriptId, ok ? "script file action completed" : reason, 0,
                        {{"world_id", projectId}, {"script_id", script.scriptId},
                         {"absolute_path", absolutePath}, {"reason", reason}},
                        __FILE__, __LINE__, __func__);
                    notify(ok ? (copy ? "Copied script path" : "Opened script in File Explorer")
                              : "Script file action failed: " + reason);
                }
                break;
            }
        }
    } else if (mSelection.empty()) {
        uiDrawText("select an object to edit properties", px + 10.0f, propY + 10.0f,
            cfg.rowScale, dim);
        uiDrawText("search filters the list; Ctrl+click multi-selects",
            px + 10.0f, propY + 32.0f, cfg.rowScale, dim);
    } else if (mSelection.front().kind == EditorObjectKind::AuthoredActor) {
        const EditorObjectRef& ref = mSelection.front();
        AuthoredActor* actor =
            MapConfigRegistry::instance().findAuthoredActorMutable(ref.id);
        if (!actor) {
            uiDrawText("Authored actor no longer available", px + 10.0f,
                       propY + 10.0f, cfg.rowScale, dim);
        } else {
            uiDrawText(("ACTOR MODEL  " + actor->id).c_str(), px + 10.0f,
                       propY + 8.0f, cfg.rowScale, text);
            if (uiButton(window, "Copy Path",
                         {px + pw - 104.0f, propY + 5.0f, 92.0f, 22.0f},
                         bgOf("map-editor.property-button",
                              {0.16f, 0.28f, 0.40f, 0.95f}),
                         "mapeditor_actor_copy_path", nullptr, nullptr, nullptr,
                         nullptr, 0.22f).clicked)
                copyObjectPath(ref);
            const UIRect scrollRect{px + 8.0f, propY + 34.0f, pw - 20.0f,
                                    std::max(20.0f, propH - 40.0f)};
            const float contentH = 250.0f;
            mActorInspectorScroll.scrollY = std::clamp(
                mActorInspectorScroll.scrollY, 0.0f,
                std::max(0.0f, contentH - scrollRect.h));
            uiBeginScreenScrollArea(window, scrollRect, contentH,
                                    mActorInspectorScroll);
            float y = scrollRect.y - mActorInspectorScroll.scrollY;
            const float fx = px + 12.0f;
            const float fw = pw - 28.0f;
            y = drawActorInspectorField(fx, y, fw, "root:preset", "preset",
                                        actor->presetId);
            y = drawActorInspectorField(fx, y, fw, "root:behavior", "behavior",
                                        actor->behaviorProfile);
            y = drawActorInspectorField(fx, y, fw, "root:avatar", "avatar",
                                        actor->avatar);
            if (uiButton(window, actor->enabled ? "Enabled: ON" : "Enabled: OFF",
                         {fx, y, 140.0f, 22.0f},
                         actor->enabled ? glm::vec4(0.17f, 0.38f, 0.24f, 0.95f)
                                        : glm::vec4(0.36f, 0.20f, 0.18f, 0.95f),
                         "mapeditor_actor_enabled_toggle", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked)
                cycleSelectedAuthoredActorField("enabled");
            if (uiButton(window,
                         actor->playerCharacter ? "Player Character: ON"
                                                : "Player Character: OFF",
                         {fx + 148.0f, y, 186.0f, 22.0f},
                         actor->playerCharacter
                             ? glm::vec4(0.18f, 0.34f, 0.55f, 0.95f)
                             : glm::vec4(0.24f, 0.24f, 0.30f, 0.95f),
                         "mapeditor_actor_player_character_toggle", nullptr,
                         nullptr, nullptr, nullptr, 0.22f).clicked)
                setSelectedAuthoredActorField("player_character",
                    actor->playerCharacter ? "0" : "1");
            bool missingRigChildren = false;
            bool hasBoundParts = false;
            {
                bool hasObject = false;
                for (const MapAttachment& child : MapConfigRegistry::instance().attachments()) {
                    if (!actorPartType(child.type)) continue;
                    std::string pk = child.parentKind;
                    std::string pid = child.parentId;
                    int guard = 0;
                    while (pk == "attachment" && guard++ < 64) {
                        const MapAttachment* parent = nullptr;
                        for (const MapAttachment& candidate : MapConfigRegistry::instance().attachments())
                            if (candidate.id == pid) { parent = &candidate; break; }
                        if (!parent) break;
                        pk = parent->parentKind;
                        pid = parent->parentId;
                    }
                    if (pk == "authored_actor" && pid == actor->id &&
                        actorPartIsBound(child))
                        hasBoundParts = true;
                }
                for (const MapAttachment& child : MapConfigRegistry::instance().attachments())
                    if (child.parentKind == "authored_actor" &&
                        child.parentId == actor->id && child.type == "ActorObject")
                        hasObject = true;
                missingRigChildren = !hasObject || !hasBoundParts;
            }
            if (missingRigChildren) {
                if (uiButton(window,
                             hasBoundParts ? "Bind Actor Parts" : "Bind / Convert Actor Parts",
                             {fx, y + 26.0f, 220.0f, 22.0f},
                             {0.18f, 0.38f, 0.55f, 1}, "mapeditor_actor_create_rig",
                             nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                    bindActorModelParts(actor->id, false);
                    mExpandedObjects[actor->id] = true;
                    ++mExplorerExpandVersion;
                }
                y += 26.0f;
            }
            if (uiButton(window, "Animate rig",
                         {fx + 148.0f, y, 140.0f, 22.0f},
                         {0.18f, 0.38f, 0.55f, 1}, "mapeditor_actor_animate",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                setAnimationTargetPreview(true);
                setAnimationOpen(true);
            }
            if (uiButton(window, "Add Weapon Model",
                         {fx, y + 26.0f, 180.0f, 22.0f},
                         {0.18f, 0.32f, 0.42f, 0.95f},
                         "mapeditor_actor_add_weapon_model", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked) {
                std::string error;
                const std::string weaponId = WeaponRegistry::instance().get("revolver")
                    ? "revolver" : (WeaponRegistry::instance().getAllIds().empty()
                        ? std::string() : WeaponRegistry::instance().getAllIds().front());
                if (!weaponId.empty()) {
                    const std::string created = createAuthoredChild(
                        "authored_actor", actor->id, "WeaponModel", {},
                        glm::vec3(0.0f),
                        nlohmann::json{{"weapon_id", weaponId},
                                       {"model_path", ""}}.dump(), error);
                    if (!created.empty())
                        selectOnly({EditorObjectKind::Attachment, created});
                }
            }
            if (uiButton(window, "Add Script",
                         GuiCoordinateSystem::instance().screenToDesign(
                             {fx + 190.0f, y + 26.0f, 120.0f, 22.0f}),
                         {0.18f, 0.38f, 0.30f, 0.95f},
                         "mapeditor_actor_add_script", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked)
                addActorChildForSelected("Script");
            uiEndScreenScrollArea(scrollRect, contentH, mActorInspectorScroll);
        }
    } else if (isActorModelSelection()) {
        const EditorObjectRef& ref = mSelection.front();
        MapAttachment* attachment = nullptr;
        for (MapAttachment& candidate :
             MapConfigRegistry::instance().attachmentsMutable())
            if (candidate.id == ref.id) { attachment = &candidate; break; }
        if (!attachment) {
            uiDrawText("Actor child no longer available", px + 10.0f,
                       propY + 10.0f, cfg.rowScale, dim);
        } else {
            nlohmann::json doc = attachment->value.empty()
                ? nlohmann::json::object()
                : nlohmann::json::parse(attachment->value, nullptr, false);
            if (doc.is_discarded() || !doc.is_object())
                doc = nlohmann::json::object();
            const std::string title = attachment->type + "  " +
                attachment->name + "  [" + attachment->id + "]";
            uiDrawText(title.c_str(), px + 10.0f, propY + 8.0f,
                       cfg.rowScale, text);
            if (uiButton(window, "Copy Path",
                         {px + pw - 104.0f, propY + 5.0f, 92.0f, 22.0f},
                         bgOf("map-editor.property-button",
                              {0.16f, 0.28f, 0.40f, 0.95f}),
                         "mapeditor_actor_child_copy_path", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked)
                copyObjectPath(ref);
            const UIRect scrollRect{px + 8.0f, propY + 34.0f, pw - 20.0f,
                                    std::max(20.0f, propH - 40.0f)};
            const float contentH = 860.0f;
            mActorInspectorScroll.scrollY = std::clamp(
                mActorInspectorScroll.scrollY, 0.0f,
                std::max(0.0f, contentH - scrollRect.h));
            uiBeginScreenScrollArea(window, scrollRect, contentH,
                                    mActorInspectorScroll);
            float y = scrollRect.y - mActorInspectorScroll.scrollY;
            const float fx = px + 12.0f;
            const float fw = pw - 28.0f;
            auto fmt = [](float value) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%.3f", value);
                return std::string(buf);
            };
            auto docIntString = [&](const char* key) {
                if (!doc.contains(key) || !doc[key].is_number_integer())
                    return std::string();
                return std::to_string(doc[key].get<int>());
            };
            if (attachment->type == "ActorPart" ||
                attachment->type == "ActorLimb" ||
                attachment->type == "WeaponPart") {
                if (attachment->type == "ActorPart") {
                    y = drawActorInspectorField(fx, y, fw, "child:name", "name",
                        doc.value("part_name", attachment->name));
                    y = drawActorInspectorField(fx, y, fw, "child:role", "role",
                        doc.value("role", std::string()));
                    const std::string src = doc.value("source_node_path",
                        doc.value("source_node", std::string("unbound")));
                    uiDrawText(("source: " + src).c_str(), fx, y, cfg.rowScale, dim);
                    y += 20.0f;
                    uiDrawText("runtime: position/rotation  preview: scale/other",
                               fx, y, cfg.rowScale, dim);
                    y += 22.0f;
                    const bool primitivePart =
                        doc.value("primitive", false) ||
                        (doc.contains("shape") && doc.contains("size"));
                    if (primitivePart) {
                        auto vecValue = [&](const char* key, int axis,
                                            float fallback) {
                            if (!doc.contains(key) || !doc[key].is_array() ||
                                doc[key].size() <= static_cast<size_t>(axis))
                                return fallback;
                            return doc[key][axis].get<float>();
                        };
                        y = drawActorInspectorField(fx, y, fw, "child:shape",
                            "shape", doc.value("shape", std::string("box")));
                        y = drawActorInspectorField(fx, y, fw, "child:size_x",
                            "size x", fmt(vecValue("size", 0, 0.25f)));
                        y = drawActorInspectorField(fx, y, fw, "child:size_y",
                            "size y", fmt(vecValue("size", 1, 0.25f)));
                        y = drawActorInspectorField(fx, y, fw, "child:size_z",
                            "size z", fmt(vecValue("size", 2, 0.25f)));
                        y = drawActorInspectorField(fx, y, fw, "child:color_r",
                            "color r", fmt(vecValue("color", 0, 0.8f)));
                        y = drawActorInspectorField(fx, y, fw, "child:color_g",
                            "color g", fmt(vecValue("color", 1, 0.3f)));
                        y = drawActorInspectorField(fx, y, fw, "child:color_b",
                            "color b", fmt(vecValue("color", 2, 0.3f)));
                        y = drawActorInspectorField(fx, y, fw, "child:offset_x",
                            "offset x", fmt(vecValue("offset", 0, 0.0f)));
                        y = drawActorInspectorField(fx, y, fw, "child:offset_y",
                            "offset y", fmt(vecValue("offset", 1, 0.0f)));
                        y = drawActorInspectorField(fx, y, fw, "child:offset_z",
                            "offset z", fmt(vecValue("offset", 2, 0.0f)));
                        const bool collide = doc.value("collision", true);
                        const UIRect collisionRect =
                            GuiCoordinateSystem::instance().screenToDesign(
                                {fx, y, 150.0f, 22.0f});
                        if (uiButton(window,
                                     collide ? "Collision: ON" : "Collision: OFF",
                                     collisionRect,
                                     collide ? glm::vec4(0.17f, 0.38f, 0.24f, 0.95f)
                                             : glm::vec4(0.36f, 0.20f, 0.18f, 0.95f),
                                     "mapeditor_actor_child_collision", nullptr,
                                     nullptr, nullptr, nullptr, 0.22f).clicked)
                            setSelectedActorChildField("collision",
                                                       collide ? "0" : "1");
                        y += 28.0f;
                    }
                    auto pivotValue = [&](int axis) {
                        if (!doc.contains("pivot_local") || !doc["pivot_local"].is_array() ||
                            doc["pivot_local"].size() <= static_cast<size_t>(axis))
                            return std::string("0");
                        char buf[32];
                        std::snprintf(buf, sizeof(buf), "%.3f",
                            doc["pivot_local"][axis].get<float>());
                        return std::string(buf);
                    };
                    y = drawActorInspectorField(fx, y, fw, "child:pivot_x", "pivot x", pivotValue(0));
                    y = drawActorInspectorField(fx, y, fw, "child:pivot_y", "pivot y", pivotValue(1));
                    y = drawActorInspectorField(fx, y, fw, "child:pivot_z", "pivot z", pivotValue(2));
                } else {
                    y = drawActorInspectorField(fx, y, fw, "child:role", "role",
                        doc.value("role", std::string()));
                }
                y = drawActorInspectorField(fx, y, fw, "transform:px", "pos x",
                    fmt(attachment->localPosition.x));
                y = drawActorInspectorField(fx, y, fw, "transform:py", "pos y",
                    fmt(attachment->localPosition.y));
                y = drawActorInspectorField(fx, y, fw, "transform:pz", "pos z",
                    fmt(attachment->localPosition.z));
                y = drawActorInspectorField(fx, y, fw, "transform:rx", "rot x",
                    fmt(attachment->localRotation.x));
                y = drawActorInspectorField(fx, y, fw, "transform:ry", "rot y",
                    fmt(attachment->localRotation.y));
                y = drawActorInspectorField(fx, y, fw, "transform:rz", "rot z",
                    fmt(attachment->localRotation.z));
                y = drawActorInspectorField(fx, y, fw, "transform:sx", "scale x",
                    fmt(attachment->localScale.x));
                y = drawActorInspectorField(fx, y, fw, "transform:sy", "scale y",
                    fmt(attachment->localScale.y));
                y = drawActorInspectorField(fx, y, fw, "transform:sz", "scale z",
                    fmt(attachment->localScale.z));
                if (attachment->type == "ActorPart" || attachment->type == "ActorLimb") {
                    y = drawActorInspectorField(fx, y, fw, "child:material",
                        "material", doc.value("material", std::string()));
                    const bool visible = doc.value("visible", true);
                    if (uiButton(window, visible ? "Visible: ON" : "Visible: OFF",
                                 {fx, y, 140.0f, 22.0f},
                                 visible ? glm::vec4(0.17f, 0.38f, 0.24f, 0.95f)
                                         : glm::vec4(0.36f, 0.20f, 0.18f, 0.95f),
                                 "mapeditor_actor_child_visible", nullptr,
                                 nullptr, nullptr, nullptr, 0.22f).clicked)
                        setSelectedActorChildField("visible", visible ? "0" : "1");
                    y += 26.0f;
                }
            } else if (attachment->type == "Script") {
                uiDrawText(("source bytes " + std::to_string(attachment->value.size())).c_str(),
                           fx, y, cfg.rowScale, dim);
                y += 20.0f;
                std::string preview = attachment->value.substr(0, 180);
                for (char& ch : preview)
                    if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
                uiDrawText(("preview  " + preview).c_str(), fx, y,
                           cfg.rowScale, dim);
                y += 24.0f;
                if (uiButton(window, "Open Script",
                             GuiCoordinateSystem::instance().screenToDesign(
                                 {fx, y, 140.0f, 22.0f}),
                             {0.18f, 0.34f, 0.52f, 0.95f},
                             "mapeditor_actor_script_open", nullptr, nullptr,
                             nullptr, nullptr, 0.22f).clicked) {
                    const bool ok = openWorldProjectAttachmentScript(attachment->id);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        ok ? "map-editor.actor.script.opened"
                           : "map-editor.actor.script.open_failed",
                        attachment->id,
                        ok ? "attached actor script opened in code editor"
                           : "attached actor script could not be opened", 0,
                        nlohmann::json{{"map", mapId()},
                                       {"script_id", attachment->id},
                                       {"source_bytes", attachment->value.size()}},
                        __FILE__, __LINE__, __FUNCTION__);
                    notify(ok ? "opened attached script"
                              : "could not open attached script");
                }
                y += 28.0f;
            } else if (attachment->type == "ActorObject") {
                const nlohmann::json health = doc.contains("health") &&
                    doc["health"].is_object() ? doc["health"] : nlohmann::json::object();
                auto healthInt = [&](const char* key, int fallback) {
                    if (!health.contains(key) || !health[key].is_number_integer())
                        return fallback;
                    return health[key].get<int>();
                };
                const bool hasMax = health.contains("maxhp") &&
                    health["maxhp"].is_number_integer();
                const bool hasStart = health.contains("starting_hp") &&
                    health["starting_hp"].is_number_integer();
                y = drawActorInspectorField(fx, y, fw, "child:maxhp", "maxhp",
                    hasMax ? std::to_string(health["maxhp"].get<int>()) : std::string());
                y = drawActorInspectorField(fx, y, fw, "child:starting_hp",
                    "starting_hp",
                    hasStart ? std::to_string(health["starting_hp"].get<int>()) : std::string());
                y = drawActorInspectorField(fx, y, fw, "child:heal_delay_ticks",
                    "heal_delay_ticks",
                    std::to_string(healthInt("heal_delay_ticks", 0)));
                y = drawActorInspectorField(fx, y, fw, "child:heal_amount",
                    "heal_amount", std::to_string(healthInt("heal_amount", 0)));
                y = drawActorInspectorField(fx, y, fw, "child:heal_interval_ticks",
                    "heal_interval_ticks",
                    std::to_string(healthInt("heal_interval_ticks", 0)));
                if (uiButton(window, "Add Inventory Entry",
                             {fx, y, 180.0f, 22.0f},
                             {0.18f, 0.32f, 0.42f, 0.95f},
                             "mapeditor_actor_add_inventory", nullptr, nullptr,
                             nullptr, nullptr, 0.22f).clicked)
                    addActorChildForSelected("InventoryEntry");
                y += 28.0f;
                uiDrawText("fields with empty value inherit preset/role health",
                           fx, y, cfg.rowScale, dim);
                y += 22.0f;
            } else if (attachment->type == "InventoryEntry") {
                y = drawActorInspectorField(fx, y, fw, "child:weapon_id",
                    "weapon_id", doc.value("weapon_id", std::string()));
                y = drawActorInspectorField(fx, y, fw, "child:count", "count",
                    docIntString("count"));
                y = drawActorInspectorField(fx, y, fw, "child:slot", "slot",
                    docIntString("slot"));
                uiDrawText("references an existing weapon definition",
                           fx, y, cfg.rowScale, dim);
                y += 22.0f;
            } else if (attachment->type == "WeaponModel") {
                y = drawActorInspectorField(fx, y, fw, "child:weapon_id",
                    "weapon_id", doc.value("weapon_id", std::string()));
                y = drawActorInspectorField(fx, y, fw, "child:model_path",
                    "model_path", doc.value("model_path", std::string()));
                if (uiButton(window, "Add Part",
                             {fx, y, 140.0f, 22.0f},
                             {0.18f, 0.32f, 0.42f, 0.95f},
                             "mapeditor_actor_add_weapon_part", nullptr,
                             nullptr, nullptr, nullptr, 0.22f).clicked)
                    addActorChildForSelected("WeaponPart");
                y += 28.0f;
                uiDrawText("grip / blade / hilt / effectPart children; Script and",
                           fx, y, cfg.rowScale, dim);
                y += 20.0f;
                uiDrawText("CosmeticEffect children use their existing owners",
                           fx, y, cfg.rowScale, dim);
                y += 22.0f;
            }
            uiEndScreenScrollArea(scrollRect, contentH, mActorInspectorScroll);
        }
    } else if (mSelection.front().kind == EditorObjectKind::Actor) {
        const EditorObjectRef& ref = mSelection.front();
        const EditorActorView actor = editorActorFor(ref.id);
        if (!actor.body) {
            uiDrawText("Actor no longer available", px + 10.0f, propY + 10.0f,
                       cfg.rowScale, dim);
        } else {
            uiDrawText(("ACTOR  " + actor.name).c_str(), px + 10.0f, propY + 8.0f,
                       cfg.rowScale, text);
            if (uiButton(window, "Copy Path",
                         {px + pw - 104.0f, propY + 5.0f, 92.0f, 22.0f},
                         bgOf("map-editor.property-button",
                              {0.16f, 0.28f, 0.40f, 0.95f}),
                         "mapeditor_actor_copy_path", nullptr, nullptr, nullptr,
                         nullptr, 0.22f).clicked) {
                copyObjectPath(ref);
            }
            uiDrawText(("HP " + std::to_string(actor.body->currentHp) + " / " +
                        std::to_string(actor.body->maxHp)).c_str(),
                       px + 10.0f, propY + 31.0f, cfg.rowScale, dim);
            // Expand one section at a time to keep the inspector within its panel.
            static int section = 0;
            static size_t inventoryPage = 0;
            const char* labels[] = {"Identity", "Health", "Limbs", "Inventory"};
            for (int i = 0; i < 4; ++i) {
                const std::string label = std::string(section == i + 1 ? "v " : "> ") + labels[i];
                const float width = (pw - 24.0f) / 4.0f;
                if (uiButton(window, label.c_str(),
                    GuiCoordinateSystem::instance().screenToDesign(
                        {px + 8.0f + i * width, propY + 55.0f, width - 3.0f, 24.0f}),
                    {0.16f, 0.24f, 0.32f, 0.95f}, ("actor_section_" + std::to_string(i)).c_str(),
                    nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                    section = section == i + 1 ? 0 : i + 1;
                    inventoryPage = 0;
                    emitEditorInput("map-editor.actor.inspected", "actor section changed",
                                    {{"actor_id", actor.id}, {"section", section}});
                }
            }
            float y = propY + 87.0f;
            auto row = [&](const std::string& value) {
                if (y + 20.0f <= propY + propH) {
                    uiDrawText(value.c_str(), px + 10.0f, y, cfg.rowScale, dim);
                    y += 22.0f;
                }
            };
            if (section == 1) {
                row("ID: " + actor.id);
                row("Avatar: " + actor.body->avatarName());
                row(actor.local ? "Local player" : "Live actor");
            } else if (section == 2) {
                row("Current HP: " + std::to_string(actor.body->currentHp));
                row("Maximum HP: " + std::to_string(actor.body->maxHp));
                row(actor.body->dead ? "State: dead" : "State: alive");
            } else if (section == 3) {
                for (int i = 0; i < kActorBodyPartCount; ++i) {
                    const auto part = static_cast<ActorBodyPart>(i);
                    row(std::string(actorBodyPartName(part)) + ": " +
                        std::to_string(static_cast<int>(actor.body->body->health(part))));
                }
            } else if (section == 4) {
                if (!actor.local || RpgProfileStore::instance().scopePath().empty()) {
                    row("Inventory unavailable for this actor");
                } else {
                    const auto profile = RpgProfileStore::instance().snapshot();
                    std::vector<std::pair<std::string, int64_t>> items(profile.items.begin(), profile.items.end());
                    std::sort(items.begin(), items.end());
                    row("Local RPG inventory");
                    if (items.empty()) row("Empty");
                    const size_t pages = std::max<size_t>(1, (items.size() + 3) / 4);
                    inventoryPage = std::min(inventoryPage, pages - 1);
                    for (size_t i = inventoryPage * 4; i < std::min(items.size(), inventoryPage * 4 + 4); ++i)
                        row(items[i].first + " x" + std::to_string(items[i].second));
                    if (pages > 1 && y + 24.0f <= propY + propH) {
                        if (uiButton(window, "Next page",
                            GuiCoordinateSystem::instance().screenToDesign({px + 10.0f, y, 100.0f, 22.0f}),
                            {0.16f, 0.24f, 0.32f, 0.95f}, "actor_inventory_next",
                            nullptr, nullptr, nullptr, nullptr, 0.22f).clicked)
                            inventoryPage = (inventoryPage + 1) % pages;
                    }
                }
            }
        }
    } else {
        const EditorObjectRef& ref = mSelection.front();
        std::snprintf(line, sizeof(line), "SELECTED  %s", describeRef(ref).c_str());
        uiDrawText(line, px + 10.0f, propY + 8.0f, cfg.rowScale, text);
        if (uiButton(window, "Copy Path",
                     {px + pw - 104.0f, propY + 5.0f, 92.0f, 22.0f},
                     bgOf("map-editor.property-button",
                          {0.16f, 0.28f, 0.40f, 0.95f}),
                     "mapeditor_object_copy_path", nullptr, nullptr, nullptr,
                     nullptr, 0.22f).clicked) {
            copyObjectPath(ref);
        }
        const MapAttachment* selectedAttachment = attachmentFor(ref);
        if (selectedAttachment && selectedAttachment->type == "Script" &&
            uiButton(window, "Explorer",
                     {px + pw - 296.0f, propY + 5.0f, 76.0f, 22.0f},
                     bgOf("map-editor.property-button", {0.16f, 0.28f, 0.40f, 0.95f}),
                     "mapeditor_script_reveal_source", nullptr, nullptr, nullptr,
                     nullptr, 0.22f).clicked) {
            std::string sourcePath;
            const bool ok = prepareWorldProjectAttachmentScript(ref.id, sourcePath)
                && revealScriptFile(std::filesystem::path(sourcePath));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                ok ? "code_editor.script_file.revealed" : "code_editor.script_file.action_failed",
                ref.id, ok ? "script file revealed" : "explorer_failed", 0,
                {{"script_id", "attach_" + ref.id}, {"absolute_path", sourcePath}},
                __FILE__, __LINE__, __func__);
            notify(ok ? "Opened script in File Explorer" : "Could not open script in File Explorer");
        }
        if (selectedAttachment && selectedAttachment->type == "Script" &&
            uiButton(window, "Copy Source",
                     {px + pw - 216.0f, propY + 5.0f, 106.0f, 22.0f},
                     bgOf("map-editor.property-button",
                          {0.18f, 0.34f, 0.26f, 0.95f}),
                     "mapeditor_script_copy_source_path", nullptr, nullptr,
                     nullptr, nullptr, 0.22f).clicked) {
            std::string sourcePath;
            if (prepareWorldProjectAttachmentScript(ref.id, sourcePath) &&
                mimita::game::hostClipboardSet(sourcePath)) {
                notify("copied source path " + sourcePath);
            } else {
                notify("copy source path failed");
            }
        }

        const float fieldW = std::max(54.0f, (pw - 88.0f) / 3.0f);
        const auto renderVec3Fields = [&](const char* label, const char* idPrefix,
                                          UITextInputState (&fields)[3],
                                          float rowY) {
            uiDrawText(label, px + 12.0f, rowY + 5.0f, cfg.rowScale, dim);
            for (int i = 0; i < 3; ++i) {
                char id[48];
                std::snprintf(id, sizeof(id), "%s_%d", idPrefix, i);
                UITextInputOptions options;
                options.maxLength = 24;
                options.submitOnEnter = false;
                options.characterFilter = isNumberChar;
                UIRect field{px + 46.0f + i * (fieldW + 4.0f), rowY,
                             fieldW, 26.0f};
                fields[i].focused = uiTextInputRenderScreen(
                    window, id, field, fields[i], options);
            }
        };
        uiDrawText("name", px + 12.0f, propY + 33.0f, cfg.rowScale, dim);
        {
            UITextInputOptions options;
            options.maxLength = 64;
            options.submitOnEnter = false;
            UIRect field{px + 56.0f, propY + 28.0f, pw - 70.0f, 24.0f};
            mPropertyName.focused = uiTextInputRenderScreen(
                window, "mapeditor_name", field, mPropertyName, options);
        }
        const bool generationZone =
            ref.kind == EditorObjectKind::GenerationZone;
        bool zoneRadiusIsMeters = false;
        if (generationZone)
            for (const GenerationZone& zone :
                 MapConfigRegistry::instance().generationZones())
                if (zone.id == ref.id) {
                    zoneRadiusIsMeters = zone.spacingMode == "connector";
                    break;
                }
        renderVec3Fields(generationZone ? "origin m" : "pos",
                         "mapeditor_pos", mPropertyPosition, propY + 56.0f);
        renderVec3Fields(generationZone ? "cell m" : "rot",
                         "mapeditor_rot", mPropertyRotation, propY + 84.0f);
        renderVec3Fields(generationZone
                             ? (zoneRadiusIsMeters ? "radius m" : "radius cells")
                             : "scale",
                         "mapeditor_scale", mPropertyScale, propY + 112.0f);

        glm::vec3 rotation(0.0f);
        glm::vec3 scale(1.0f);
        std::string details;
        if (const AuthoredActor* actor =
                MapConfigRegistry::instance().findAuthoredActor(ref.id);
            actor && ref.kind == EditorObjectKind::AuthoredActor) {
            rotation.z = actor->yaw;
            details = "preset=" + (actor->presetId.empty()
                                      ? std::string("default")
                                      : actor->presetId) +
                " behavior=" + (actor->behaviorProfile.empty()
                                    ? std::string("default")
                                    : actor->behaviorProfile) +
                " avatar=" + (actor->avatar.empty()
                                  ? std::string("preset/default")
                                  : actor->avatar) +
                " enabled=" + (actor->enabled ? "1" : "0");
        } else if (const AuthoredBlock* block = blockFor(ref)) {
            rotation = block->rotationEuler;
            scale = block->size;
            details = block->shape + " material=" +
                (block->material.empty() ? "default" : block->material) +
                " visible=" + (block->visible ? "1" : "0");
        } else if (const MapVehicleSpawn* vehicle = vehicleFor(ref)) {
            rotation.z = glm::degrees(vehicle->yaw);
            if (const VehicleSpec* spec =
                    VehicleConfigRegistry::instance().find(vehicle->templateId)) {
                scale = spec->halfExtents * 2.0f;
                details = "template=" + vehicle->templateId +
                    " wheels=" + std::to_string(spec->wheels.size()) +
                    " seats=" + std::to_string(spec->seats.size());
            } else {
                details = "MISSING template=" + vehicle->templateId;
            }
        } else if (const MapEntity* entity = entityFor(ref)) {
            rotation.z = entity->yaw;
            scale = entity->size;
            details = entity->type + " tag=" + entity->tag +
                " radius=" + std::to_string(entity->radius);
        } else if (ref.kind == EditorObjectKind::BombSite) {
            if (const BombSite* site = MapConfigRegistry::instance().findSite(ref.id)) {
                scale = glm::vec3(site->radius);
                details = "bombsite radius=" + std::to_string(site->radius) +
                    (site->visibleDebug ? " visible" : " hidden");
            }
        } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
            rotation.z = glm::degrees(std::atan2(goal->facing.y,
                                                 goal->facing.x));
            scale = glm::max(glm::vec3(0.05f), goal->halfExtents);
            details = "goal_volume team=" + goal->team +
                " enabled=" + (goal->enabled ? "1" : "0") +
                " facing=" + std::to_string(goal->facing.x) + "," +
                std::to_string(goal->facing.y) + "," +
                std::to_string(goal->facing.z);
        } else if (const PayloadRoutePoint* route = routeFor(ref)) {
            scale = glm::vec3(route->radius);
            details = "order=" + std::to_string(route->order) +
                (route->checkpoint ? " checkpoint" : "") +
                (route->final ? " final" : "") +
                " wait=" + std::to_string(route->waitTicks) +
                " bonus=" + std::to_string(route->timeBonusSeconds);
        } else if (ref.kind == EditorObjectKind::PayloadCartOrigin) {
            rotation.z = MapConfigRegistry::instance().payload().cartYaw;
            details = "payload cart origin";
        } else if (const MapGLBObject* object = mapObjectFor(ref)) {
            const glm::mat4& t = object->transform;
            const glm::mat3 basis(t);
            scale = glm::vec3(glm::length(basis[0]), glm::length(basis[1]),
                glm::length(basis[2]));
            glm::mat3 rotationBasis = basis;
            for (int i = 0; i < 3; ++i)
                if (scale[i] > 1e-5f) rotationBasis[i] /= scale[i];
            rotation = glm::degrees(glm::eulerAngles(glm::quat_cast(rotationBasis)));
            const MapGLBObjectOverride* override =
                MapConfigRegistry::instance().findGLBObjectOverride(ref.id);
            const bool glbVisible = override ? override->visible : true;
            details = object->name + " verts=" + std::to_string(object->vertexCount) +
                " visible=" + (glbVisible ? "1" : "0");
        } else if (const ChunkPart* part = chunkPartFor(ref)) {
            rotation = part->rotationEuler;
            scale = part->size;
            details = part->kind + " material=" +
                (part->material.empty() ? "default" : part->material) +
                " collision=" + (part->collision ? "1" : "0") +
                " visible=" + (part->visible ? "1" : "0");
        } else if (const AuthoredChunkConnector* connector =
                       chunkConnectorFor(ref)) {
            std::string tags;
            for (const std::string& tag : connector->tags) tags += " " + tag;
            std::string links;
            for (const std::string& link : connector->links)
                links += " " + link;
            details = "side=" + connector->side +
                " role=" + connector->role +
                " orientation=" + connector->orientation +
                " radius=" + std::to_string(connector->radius) +
                " tags=[" + tags + " ] links=[" + links + " ]";
        } else if (const ChunkSpawnPoint* spawn = chunkSpawnFor(ref)) {
            details = "allowed=" + spawn->allowedActors +
                " radius=" + std::to_string(spawn->radius) +
                " enabled=" + (spawn->enabled ? "1" : "0") +
                " chunk=" + mChunkPreviewChunkId;
        } else if (const MapAttachment* attachment = attachmentFor(ref)) {
            rotation = attachment->localRotation;
            scale = attachment->localScale;
            details = attachment->type + " parent=" + attachment->parentKind +
                ":" + attachment->parentId +
                (attachment->value.empty() ? "" : " value=" + attachment->value);
        } else if (const AuthoredConstraint* constraint = ropeFor(ref)) {
            details = "type=" + constraint->kind +
                " from=" + constraint->from + " to=" + constraint->to +
                " length_m=" + std::to_string(constraint->length) +
                " rest_m=" + std::to_string(constraint->restLength);
        } else if (ref.kind == EditorObjectKind::Folder) {
            const MapObjectGroup* folder =
                MapConfigRegistry::instance().findObjectGroup(ref.id);
            if (folder) {
                details = "organizational folder members=" +
                    std::to_string(folder->members.size()) +
                    " parent_folder=" + (folder->parentFolderId.empty()
                        ? std::string("root") : folder->parentFolderId) +
                    " (membership never changes world transforms)";
            }
        } else if (const SpawnPoint* spawn = spawnPointFor(ref)) {
            glm::vec3 euler = glm::degrees(glm::eulerAngles(spawn->rotation));
            rotation = euler;
            details = "spawnpoint tag=" + spawn->tag +
                " source=glb_spawn inherited=1 arena=" +
                std::to_string(spawn->arenaIndex) +
                " (meshless inherited GLB point)";
        }
        // R-MAP-EDITOR-PROPERTY-ANIM-01 inspector: show authored and live
        // values side by side while a property track drives the selected object.
        {
            const auto& attachments = MapConfigRegistry::instance().attachments();
            const long long tick = static_cast<long long>(
                PhysicalEntitySystem::instance().simulationTick());
            for (const MapAttachment& attachment : attachments) {
                if (attachment.type != "PropertyTrack" || attachment.value.empty())
                    continue;
                nlohmann::json parsed = nlohmann::json::parse(
                    attachment.value, nullptr, false);
                if (parsed.is_discarded() || !parsed.is_object()) continue;
                if (parsed.value("target_id", std::string()) != ref.id) continue;
                const std::string property = parsed.value("property", std::string());
                if (property.empty()) continue;
                nlohmann::json live = nullptr;
                readPropertyValueFromMapObject(MapConfigRegistry::instance(), ref.id,
                                               property, live);
                nlohmann::json authored = live;
                const auto baseIt = gPropertyAuthoredBase.find(
                    propertyBaseKey(ref.id, property));
                if (baseIt != gPropertyAuthoredBase.end())
                    authored = baseIt->second.value;
                const std::string label = "ANIM " + property +
                    " authored=" + authored.dump() + " live=" + live.dump() + " | ";
                details = label + details;
                static std::unordered_map<std::string, std::uint64_t> lastInspectorMs;
                const std::uint64_t nowMs = static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
                if (nowMs - lastInspectorMs[ref.id] >= 500) {
                    lastInspectorMs[ref.id] = nowMs;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.property.inspector.capture", ref.id,
                        "property inspector shows authored versus live animated value",
                        static_cast<std::uint32_t>(tick),
                        nlohmann::json{{"track_id", attachment.id},
                                       {"target_id", ref.id},
                                       {"property", property},
                                       {"authored_value", authored},
                                       {"live_value", live},
                                       {"overlay", baseIt != gPropertyAuthoredBase.end()},
                                       {"tick", tick}});
                }
                break;
            }
        }
        // Keep the summary inside its row, above the material input.
        const AuthoredBlock* shapeBlock =
            ref.kind == EditorObjectKind::Block ? blockFor(ref) : nullptr;
        const float detailsWidth = shapeBlock ? pw - 156.0f : pw - 24.0f;
        while (!details.empty() &&
               uiMeasureText(details.c_str(), cfg.rowScale) > detailsWidth)
            details.pop_back();
        uiDrawText(details.c_str(), px + 10.0f, propY + 145.0f, cfg.rowScale, dim);
        if (shapeBlock) {
            const std::string shapeLabel = "Shape: " + shapeBlock->shape;
            if (uiButton(window, shapeLabel.c_str(),
                         GuiCoordinateSystem::instance().screenToDesign(
                             {px + pw - 136.0f, propY + 140.0f, 126.0f, 24.0f}),
                         {0.18f, 0.30f, 0.48f, 0.95f},
                         "mapeditor_block_shape_cycle", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked) {
                static const char* kShapeCycle[] = {
                    "box", "wedge", "sphere", "cylinder", "cone", "ladder"};
                int next = 0;
                for (int i = 0; i < 6; ++i)
                    if (shapeBlock->shape == kShapeCycle[i]) {
                        next = (i + 1) % 6;
                        break;
                    }
                setSelectedBlockShape(kShapeCycle[next]);
            }
        }
        if (ref.kind == EditorObjectKind::AuthoredActor) {
            if (const AuthoredActor* actor =
                    MapConfigRegistry::instance().findAuthoredActor(ref.id)) {
                const float gap = 4.0f;
                const float buttonW = (pw - 32.0f - gap) / 2.0f;
                const float x1 = px + 12.0f;
                const float x2 = x1 + buttonW + gap;
                const auto actorButtonLabel = [](const char* prefix,
                                                 const std::string& value) {
                    std::string shown = value.empty() ? "default" : value;
                    if (shown.size() > 14) shown = shown.substr(0, 13) + "~";
                    return std::string(prefix) + " " + shown;
                };
                if (uiButton(window,
                        actorButtonLabel("Preset:", actor->presetId).c_str(),
                        GuiCoordinateSystem::instance().screenToDesign(
                            {x1, propY + 166.0f, buttonW, 24.0f}),
                        {0.16f, 0.24f, 0.34f, 0.95f},
                        "mapeditor_actor_preset_cycle", nullptr, nullptr,
                        nullptr, nullptr, 0.22f).clicked)
                    cycleSelectedAuthoredActorField("preset");
                if (uiButton(window,
                        actorButtonLabel("Behavior:",
                                         actor->behaviorProfile).c_str(),
                        GuiCoordinateSystem::instance().screenToDesign(
                            {x2, propY + 166.0f, buttonW, 24.0f}),
                        {0.16f, 0.24f, 0.34f, 0.95f},
                        "mapeditor_actor_behavior_cycle", nullptr, nullptr,
                        nullptr, nullptr, 0.22f).clicked)
                    cycleSelectedAuthoredActorField("behavior");
                if (uiButton(window,
                        actorButtonLabel("Avatar:", actor->avatar).c_str(),
                        GuiCoordinateSystem::instance().screenToDesign(
                            {x1, propY + 194.0f, buttonW, 24.0f}),
                        {0.16f, 0.24f, 0.34f, 0.95f},
                        "mapeditor_actor_avatar_cycle", nullptr, nullptr,
                        nullptr, nullptr, 0.22f).clicked)
                    cycleSelectedAuthoredActorField("avatar");
                if (uiButton(window,
                        actor->enabled ? "Enabled: ON" : "Enabled: OFF",
                        GuiCoordinateSystem::instance().screenToDesign(
                            {x2, propY + 194.0f, buttonW, 24.0f}),
                        actor->enabled ? glm::vec4(0.17f, 0.38f, 0.24f, 0.95f)
                                       : glm::vec4(0.36f, 0.20f, 0.18f, 0.95f),
                        "mapeditor_actor_enabled_toggle", nullptr, nullptr,
                        nullptr, nullptr, 0.22f).clicked)
                    cycleSelectedAuthoredActorField("enabled");
                if (uiButton(window, "Animate rig",
                        GuiCoordinateSystem::instance().screenToDesign(
                            {x1, propY + 222.0f, buttonW * 2 + gap, 24.0f}),
                        {0.18f, 0.38f, 0.55f, 1}, "mapeditor_actor_animate",
                        nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                    setAnimationTargetPreview(true);
                    setAnimationOpen(true);
                }
            }
        } else if (ref.kind == EditorObjectKind::Rope) {
            const AuthoredConstraint* constraint = ropeFor(ref);
            if (constraint) {
                if (uiButton(window, "Use Selected Endpoints",
                             {px + 12.0f, propY + 166.0f, 170.0f, 24.0f},
                             {0.16f, 0.34f, 0.24f, 0.95f},
                             "mapeditor_rope_use_selected", nullptr, nullptr,
                             nullptr, nullptr, 0.22f).clicked) {
                    std::vector<std::string> endpoints;
                    for (const EditorObjectRef& selected : mSelection) {
                        if (selected.kind != EditorObjectKind::Attachment &&
                            selected.kind != EditorObjectKind::Block)
                            continue;
                        if (std::find(endpoints.begin(), endpoints.end(),
                                      selected.id) == endpoints.end())
                            endpoints.push_back(selected.id);
                    }
                    std::string error;
                    if (endpoints.size() != 2)
                        notify("select exactly two block or attachment endpoints");
                    else if (!setConstraintEndpoints(constraint->id,
                                                     endpoints[0], endpoints[1],
                                                     error))
                        notify(constraint->kind + " rejected: " + error);
                }
                if (constraint->kind == "rope" &&
                    uiButton(window, "Length 20 m",
                             {px + 188.0f, propY + 166.0f, 100.0f, 24.0f},
                             {0.18f, 0.28f, 0.42f, 0.95f},
                             "mapeditor_rope_length_20", nullptr, nullptr,
                             nullptr, nullptr, 0.22f).clicked) {
                    std::string error;
                    if (!setRopeEndpoints(constraint->id, constraint->from,
                                          constraint->to, 20.0f, error))
                        notify("rope rejected: " + error);
                }
            }
        } else if (ref.kind == EditorObjectKind::Attachment) {
            if (uiButton(window, "Anchor Parent",
                         {px + 12.0f, propY + 166.0f, 110.0f, 24.0f},
                         {0.16f, 0.24f, 0.30f, 0.95f},
                         "mapeditor_attachment_anchor_parent", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked)
                setAttachmentAnchored(true);
            if (uiButton(window, "Unanchor Parent",
                         {px + 128.0f, propY + 166.0f, 126.0f, 24.0f},
                         {0.30f, 0.22f, 0.12f, 0.95f},
                         "mapeditor_attachment_unanchor_parent", nullptr, nullptr,
                         nullptr, nullptr, 0.22f).clicked)
                setAttachmentAnchored(false);
        } else if (generationZone) {
            for (GenerationZone& zone :
                 MapConfigRegistry::instance().generationZonesMutable()) {
                if (zone.id != ref.id) continue;
                uiDrawText("repeat axes", px + 12.0f, propY + 171.0f,
                           cfg.rowScale, dim);
                const char* axisNames[3] = {"X", "Y", "Z"};
                const float startX = px + 92.0f;
                const float gap = 4.0f;
                const float buttonW = std::max(42.0f,
                    (pw - 112.0f - gap * 2.0f) / 3.0f);
                for (int axis = 0; axis < 3; ++axis) {
                    char label[40];
                    std::snprintf(label, sizeof(label), "%s %s",
                                  axisNames[axis], zone.repeatAxes[axis]
                                      ? "ON" : "OFF");
                    const float buttonX = startX + axis * (buttonW + gap);
                    if (uiButton(window, label,
                            {buttonX, propY + 166.0f, buttonW, 24.0f},
                            zone.repeatAxes[axis]
                                ? glm::vec4(0.17f, 0.38f, 0.24f, 1.0f)
                                : glm::vec4(0.16f, 0.20f, 0.25f, 1.0f),
                            "mapeditor_zone_repeat_axis", nullptr, nullptr,
                            nullptr, nullptr, 0.22f).clicked) {
                        glm::ivec3 axes = zone.repeatAxes;
                        axes[axis] = axes[axis] ? 0 : 1;
                        setGenerationZoneRepeatAxes(zone.id, axes);
                        break;
                    }
                }
                uiDrawText("0 m = world default; Z requires up/down chunk connectors",
                           px + 12.0f, propY + 194.0f, cfg.rowScale, dim);
                break;
            }
        } else if (ref.kind == EditorObjectKind::ChunkPart ||
            ref.kind == EditorObjectKind::Block) {
            uiDrawText("material", px + 12.0f, propY + 169.0f, cfg.rowScale, dim);
            UITextInputOptions materialOptions;
            materialOptions.maxLength = 64;
            materialOptions.submitOnEnter = false;
            materialOptions.placeholder = "default";
            UIRect materialField{px + 84.0f, propY + 165.0f,
                                 pw - 174.0f, 24.0f};
            mPropertyMaterial.focused = uiTextInputRenderScreen(
                window, "mapeditor_part_material", materialField,
                mPropertyMaterial, materialOptions);
            if (uiButton(window, "Browse",
                         GuiCoordinateSystem::instance().screenToDesign(
                             {px + pw - 84.0f, propY + 165.0f, 72.0f, 24.0f}),
                         {0.18f, 0.32f, 0.5f, 1.0f},
                         "mapeditor_material_browse", nullptr, nullptr,
                         nullptr, nullptr, 0.24f).clicked)
                openMaterialPicker();
            bool collision = true;
            bool anchored = true;
            bool visible = true;
            std::string materialPreset;
            if (const AuthoredBlock* block = blockFor(ref)) {
                collision = block->collision;
                anchored = block->anchored;
                visible = block->visible;
                materialPreset = block->materialPreset;
            } else if (const ChunkPart* part = chunkPartFor(ref)) {
                collision = part->collision;
                anchored = part->anchored;
                visible = part->visible;
                materialPreset = part->materialPreset;
            }
            char flags[160];
            std::snprintf(flags, sizeof(flags),
                          "collision=%s anchored=%s visible=%s preset=%s",
                          collision ? "1" : "0", anchored ? "1" : "0",
                          visible ? "1" : "0",
                          materialPreset.empty() ? "custom" : materialPreset.c_str());
            uiDrawText(flags, px + 12.0f, propY + 197.0f, cfg.rowScale, dim);
            if (ref.kind == EditorObjectKind::ChunkPart ||
                ref.kind == EditorObjectKind::Block) {
                uiDrawText("uv", px + 12.0f, propY + 221.0f, cfg.rowScale, dim);
                for (int i = 0; i < 2; ++i) {
                    char id[48];
                    std::snprintf(id, sizeof(id), "mapeditor_part_uv_%d", i);
                    UITextInputOptions options;
                    options.maxLength = 24;
                    options.submitOnEnter = false;
                    options.characterFilter = isNumberChar;
                    UIRect field{px + 84.0f + i * 78.0f, propY + 217.0f, 70.0f,
                                 24.0f};
                    mPropertyUvScale[i].focused = uiTextInputRenderScreen(
                        window, id, field, mPropertyUvScale[i], options);
                }
            }
            glm::vec4 surfaceColor(1.0f);
            float surfaceOpacity = 1.0f;
            if (const AuthoredBlock* block = blockFor(ref)) {
                surfaceColor = block->color;
                surfaceOpacity = block->opacity;
            } else if (const ChunkPart* part = chunkPartFor(ref)) {
                surfaceColor = part->color;
                surfaceOpacity = part->opacity;
            }
            float rgb[3] = {surfaceColor.r * 255.0f,
                            surfaceColor.g * 255.0f,
                            surfaceColor.b * 255.0f};
            const char* rgbLabels[3] = {"R", "G", "B"};
            const float rgbW = (pw - 44.0f) / 3.0f;
            bool rgbChanged = false;
            for (int i = 0; i < 3; ++i) {
                char sliderId[40];
                std::snprintf(sliderId, sizeof(sliderId),
                              "mapeditor_part_rgb_%d", i);
                if (uiSliderScreen(window, rgbLabels[i],
                             {px + 10.0f + i * (rgbW + 6.0f), propY + 243.0f,
                              rgbW, 22.0f}, &rgb[i], 0.0f, 255.0f)) {
                    rgbChanged = true;
                }
            }
            if (rgbChanged) {
                setSelectedSurfaceColor({rgb[0] / 255.0f, rgb[1] / 255.0f,
                                         rgb[2] / 255.0f, surfaceColor.a});
            }
            if (uiSliderScreen(window, "Opacity", {px + 10.0f, propY + 269.0f,
                                             pw - 20.0f, 22.0f},
                         &surfaceOpacity, 0.0f, 1.0f)) {
                setSelectedOpacity(surfaceOpacity);
            }
            const float flagW = (pw - 32.0f) / 3.0f;
            const float flagY = propY + 299.0f;
            if (uiButton(window, collision ? "Collide: ON" : "Collide: OFF",
                         GuiCoordinateSystem::instance().screenToDesign(
                             {px + 8.0f, flagY, flagW, 20.0f}),
                         {0.16f, 0.24f, 0.3f, 0.95f}, "mapeditor_collide_toggle",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked)
                setSelectedCollision(!collision);
            if (uiButton(window, anchored ? "Anchor: ON" : "Anchor: OFF",
                         GuiCoordinateSystem::instance().screenToDesign(
                             {px + 12.0f + flagW, flagY, flagW, 20.0f}),
                         {0.16f, 0.24f, 0.3f, 0.95f}, "mapeditor_anchor_toggle",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked)
                setSelectedAnchored(!anchored);
            if (uiButton(window, visible ? "Visible: ON" : "Visible: OFF",
                         GuiCoordinateSystem::instance().screenToDesign(
                             {px + 16.0f + flagW * 2.0f, flagY, flagW, 20.0f}),
                         {0.16f, 0.24f, 0.3f, 0.95f}, "mapeditor_visible_toggle",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked)
                setSelectedVisible(!visible);
        } else if (ref.kind == EditorObjectKind::MapGLBObject) {
            const MapGLBObject* object = mapObjectFor(ref);
            const MapGLBObjectOverride* override =
                MapConfigRegistry::instance().findGLBObjectOverride(ref.id);
            const bool visible = override ? override->visible : true;
            uiDrawText("GLB node: visibility and deletion are authored overrides",
                       px + 10.0f, propY + 169.0f, cfg.rowScale, dim);
            if (object && uiButton(window, visible ? "Visible: ON" : "Visible: OFF",
                         {px + 10.0f, propY + 197.0f, (pw - 28.0f) * 0.5f, 24.0f},
                         {0.16f, 0.24f, 0.3f, 0.95f}, "mapeditor_glb_visible_toggle",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                setSelectedVisible(!visible);
            }
            if (uiButton(window, "Delete", {px + 18.0f + (pw - 28.0f) * 0.5f,
                          propY + 197.0f, (pw - 28.0f) * 0.5f, 24.0f},
                         {0.45f, 0.18f, 0.18f, 0.95f}, "mapeditor_glb_delete",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                deleteSelection();
            }
        } else if (entityFor(ref) || chunkSpawnFor(ref)) {
            const MapEntity* entity = entityFor(ref);
            const ChunkSpawnPoint* spawn = chunkSpawnFor(ref);
            const bool enabled = entity ? entity->enabled : spawn->enabled;
            if (uiButton(window, enabled ? "Enabled: ON" : "Enabled: OFF",
                         {px + 10.0f, propY + 166.0f, (pw - 28.0f) * 0.5f, 24.0f},
                         {0.16f, 0.30f, 0.25f, 0.95f}, "mapeditor_object_enabled",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked)
                setSelectedEnabled(!enabled);
        } else if (const ArenaGoalConfig* goal = goalFor(ref)) {
            const float buttonY = propY + 166.0f;
            const float buttonW = (pw - 28.0f) * 0.5f;
            if (uiButton(window,
                         goal->team == "blue" ? "Team: BLUE" : "Team: ORANGE",
                         {px + 10.0f, buttonY, buttonW, 24.0f},
                         {0.18f, 0.32f, 0.5f, 1.0f}, "mapeditor_goal_team",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                std::string error;
                const std::string nextTeam =
                    goal->team == "blue" ? "orange" : "blue";
                setGoalField(ref.id, "team", {nextTeam}, error);
            }
            if (uiButton(window,
                         goal->enabled ? "Enabled: ON" : "Enabled: OFF",
                         {px + 18.0f + buttonW, buttonY, buttonW, 24.0f},
                         {0.18f, 0.32f, 0.5f, 1.0f}, "mapeditor_goal_enabled",
                         nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
                std::string error;
                setGoalField(ref.id, "enabled",
                             {goal->enabled ? "0" : "1"}, error);
            }
            if (uiButton(window, "Team", {px + 10.0f, propY + 194.0f,
                                          (pw - 28.0f) * 0.5f, 22.0f},
                         {0.14f, 0.22f, 0.3f, 1.0f}, "mapeditor_goal_team_hint",
                         nullptr, nullptr, nullptr, nullptr, 0.20f).clicked)
                notify("mapeditor goal_field " + ref.id + " team <blue|orange>");
        } else {
            uiDrawText("F2 rename | Enter applies | Ctrl+Z undo", px + 10.0f,
                propY + 172.0f, cfg.rowScale, dim);
        }
    }

    if (mContextMenuOpen) {
        const UIRect ctx = contextMenuScreenRect(mContextMenuPos, w, h);
        const float menuW = ctx.w;
        const float mx = ctx.x;
        const float my = ctx.y;
        const float rowH = 28.0f;
        const int itemCount = mContextMenuRoot ? 2 : 6;
        const float menuH = ctx.h;
        UiInputOwnership::instance().registerRegion(
            "map.context-menu", {mx, my, menuW, menuH}, 20);
        uiDrawRect({mx, my, menuW, menuH},
                   bgOf("map-editor.context-menu", {0.05f, 0.06f, 0.09f, 0.96f}),
                   "map-editor-context-menu");
        uiDrawRectOutline({mx, my, menuW, menuH},
                          outlineOf("map-editor.context-menu",
                                    {0.5f, 0.7f, 0.9f, 1.0f}),
                          "map-editor-context-menu-outline");
        const char* items[] = {"Add Object  >", "Anchor", "Unanchor",
                               "Remove Attachment", "Copy Path", "Close"};
        const float contextFont = fontOf("map-editor.context-button", 0.28f);
        static const char* const kContextIds[] = {
            "mapeditor_context_add_object", "mapeditor_context_anchor",
            "mapeditor_context_unanchor", "mapeditor_context_remove_attachment",
            "mapeditor_context_copy_path", "mapeditor_context_close"};
        for (int i = 0; i < itemCount; ++i) {
            const char* label = (mContextMenuRoot && i == 1) ? "Close" : items[i];
            const char* itemId = (mContextMenuRoot && i == 1)
                ? "mapeditor_context_close" : kContextIds[i];
            if (uiButton(window, label,
                         GuiCoordinateSystem::instance().screenToDesign(
                             {mx + 5.0f, my + 5.0f + i * rowH,
                              menuW - 10.0f, rowH - 2.0f}),
                         bgOf("map-editor.context-button",
                              {0.14f, 0.20f, 0.28f, 0.95f}),
                         itemId, nullptr, nullptr, nullptr, nullptr,
                         contextFont).clicked) {
                if (i == 0) {
                    mAddObjectMenuOpen = true;
                    mAddObjectHoverTicks = 0;
                    mAddObjectScroll.scrollY = 0.0f;
                    mAddObjectSearch.value.clear();
                    mAddObjectLastQuery.clear();
                    mAddObjectSearchFocused = true;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "map-editor.add_object.opened",
                        mContextMenuRoot ? std::string("world")
                                         : mContextMenuTarget.id,
                        "Add Object submenu opened by click", 0,
                        nlohmann::json{{"target_id", mContextMenuTarget.id},
                                       {"root", mContextMenuRoot},
                                       {"cause", "click"}},
                        __FILE__, __LINE__, __FUNCTION__);
                } else {
                    if (!mContextMenuRoot) {
                        if (i == 1) setAttachmentAnchored(true);
                        else if (i == 2) setAttachmentAnchored(false);
                        else if (i == 3) removeAttachmentForSelection();
                        else if (i == 4)
                            copyObjectPath(mContextMenuTarget);
                    }
                    mContextMenuOpen = false;
                    mContextMenuRoot = false;
                    mAddObjectMenuOpen = false;
                    mAddObjectSearchFocused = false;
                    mAddObjectSearch.focused = false;
                    mAddObjectScroll.scrollY = 0.0f;
                }
                return;
            }
        }
    }

    if (mContextMenuOpen && mAddObjectMenuOpen) {
        const UIRect sub = addObjectMenuScreenRect(mContextMenuPos, w, h);
        const float sx = sub.x;
        const float sy = sub.y;
        const float subW = sub.w;
        const float subH = sub.h;
        const float rowH = 26.0f;
        UiInputOwnership::instance().registerRegion(
            "map.add-object-menu", {sx, sy, subW, subH}, 22);
        uiDrawRect({sx, sy, subW, subH}, {0.05f, 0.06f, 0.09f, 0.98f},
                   "map-editor-add-object");
        uiDrawRectOutline({sx, sy, subW, subH}, {0.45f, 0.75f, 1.0f, 1.0f},
                          "map-editor-add-object-outline");
        UIRect searchRect{sx + 8.0f, sy + 8.0f, subW - 16.0f, 26.0f};
        UITextInputOptions searchOptions;
        searchOptions.maxLength = 64;
        searchOptions.placeholder = "search objects";
        searchOptions.placeholderWhileFocused = true;
        searchOptions.submitOnEnter = false;
        mAddObjectSearchFocused = uiTextInputRenderScreen(
            window, "mapeditor_add_object_search", searchRect,
            mAddObjectSearch, searchOptions);
        mAddObjectSearch.focused = mAddObjectSearchFocused;
        std::string query = mAddObjectSearch.value;
        if (query != mAddObjectLastQuery) {
            mAddObjectLastQuery = query;
            mAddObjectScroll.scrollY = 0.0f;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.add_object.search", mContextMenuTarget.id,
                "Add Object search filter changed", 0,
                nlohmann::json{{"query", query}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        std::string lowerQuery = query;
        std::transform(lowerQuery.begin(), lowerQuery.end(), lowerQuery.begin(),
            [](unsigned char ch) { return (char)std::tolower(ch); });
        struct MenuEntry { const char* group; const char* type; };
        static const MenuEntry kEntries[] = {
            {"Constraints", "Attachment"}, {"Constraints", "Hinge"},
            {"Constraints", "Motor"}, {"Constraints", "Point"},
            {"Constraints", "Rod"}, {"Constraints", "Rope"},
            {"Constraints", "Spring"}, {"Constraints", "Weld"},
            {"GUI", "Button"}, {"GUI", "Frame"}, {"GUI", "Label"},
            {"GUI", "ScreenGui"},
            {"Item", "Model"}, {"Item", "Tool"},
            {"Utilities", "BoolValue"}, {"Utilities", "Folder"},
            {"Utilities", "IntValue"},
            {"Utilities", "Script"}, {"Utilities", "StringValue"},
            {"Utilities", "Tag"}};
        static const MenuEntry kRootEntries[] = {
            {"Constraints", "Hinge"}, {"Constraints", "Motor"},
            {"Constraints", "Point"}, {"Constraints", "Rod"},
            {"Constraints", "Rope"}, {"Constraints", "Spring"},
            {"Constraints", "Weld"},
            {"Create", "Block"}, {"Create", "Ladder"}, {"Create", "Spawn Point"},
            {"Create", "Monster Zone"}, {"Create", "Actor"},
            {"Create", "Part Actor"}, {"Create", "Rig"},
            {"Utilities", "Folder"}};
        struct MenuRow { const char* group; const char* type; bool header; };
        std::vector<MenuRow> rows;
        const char* lastGroup = nullptr;
        const auto addEntry = [&](const MenuEntry& entry) {
            std::string hay = std::string(entry.group) + " " + entry.type;
            std::transform(hay.begin(), hay.end(), hay.begin(),
                [](unsigned char ch) { return (char)std::tolower(ch); });
            if (!lowerQuery.empty() && hay.find(lowerQuery) == std::string::npos)
                return;
            if (!lastGroup || std::strcmp(lastGroup, entry.group) != 0) {
                rows.push_back({entry.group, nullptr, true});
                lastGroup = entry.group;
            }
            rows.push_back({nullptr, entry.type, false});
        };
        if (mContextMenuRoot) {
            for (const MenuEntry& entry : kRootEntries) addEntry(entry);
        } else {
            for (const MenuEntry& entry : kEntries) addEntry(entry);
        }
        const UIRect listRect{sx + 4.0f, sy + 40.0f, subW - 8.0f,
                              std::max(20.0f, subH - 46.0f)};
        const float contentH = (float)rows.size() * rowH + 8.0f;
        const float maxScroll = std::max(0.0f, contentH - listRect.h);
        mAddObjectScroll.scrollY = std::clamp(mAddObjectScroll.scrollY,
                                              0.0f, maxScroll);
        uiBeginScreenScrollArea(window, listRect, contentH, mAddObjectScroll);
        float y = listRect.y + 2.0f - mAddObjectScroll.scrollY;
        int shown = 0;
        for (const MenuRow& row : rows) {
            if (y + rowH <= listRect.y || y >= listRect.y + listRect.h) {
                y += rowH;
                continue;
            }
            if (row.header) {
                uiDrawText(row.group, sx + 12.0f, y + 4.0f, 0.25f,
                           {0.55f, 0.8f, 1.0f, 1.0f});
                y += rowH;
                continue;
            }
            const std::string buttonId = std::string("mapeditor_add_object_") +
                (std::strcmp(row.type, "Part Actor") == 0
                     ? "PartActor" : row.type);
            const UIRect buttonDesign =
                GuiCoordinateSystem::instance().screenToDesign(
                    {sx + 12.0f, y, subW - 24.0f, rowH - 2.0f});
            if (uiButton(window, row.type, buttonDesign,
                         {0.14f, 0.20f, 0.28f, 0.95f}, buttonId.c_str(),
                         nullptr, nullptr, nullptr, nullptr, 0.25f).clicked) {
                std::string error;
                std::string created;
                const std::string rowType = row.type;
                const bool constraintRow =
                    rowType == "Point" || rowType == "Rod" ||
                    rowType == "Spring" || rowType == "Hinge" ||
                    rowType == "Motor" || rowType == "Weld" ||
                    rowType == "Rope";
                if (std::strcmp(row.type, "Folder") == 0) {
                    std::string parentFolder;
                    if (!mContextMenuRoot) {
                        if (mContextMenuTarget.kind == EditorObjectKind::Folder)
                            parentFolder = mContextMenuTarget.id;
                        else
                            parentFolder = folderIdForMember(mContextMenuTarget);
                    }
                    created = createFolder("Folder", parentFolder, &error);
                } else if (constraintRow) {
                    std::vector<std::string> endpoints;
                    MapConfigRegistry& registry = MapConfigRegistry::instance();
                    for (const EditorObjectRef& ref : mSelection) {
                        if (ref.kind != EditorObjectKind::Block &&
                            ref.kind != EditorObjectKind::Attachment)
                            continue;
                        AuthoredEndpointFrame frame;
                        if (registry.resolveAuthoredEndpoint(ref.id, frame) &&
                            std::find(endpoints.begin(), endpoints.end(), ref.id) ==
                                endpoints.end())
                            endpoints.push_back(ref.id);
                    }
                    if (rowType == "Rope" && endpoints.size() < 2) {
                        for (const MapAttachment& attachment :
                             registry.attachments()) {
                            if (endpoints.size() >= 2) break;
                            if (std::find(endpoints.begin(), endpoints.end(),
                                          attachment.id) == endpoints.end())
                                endpoints.push_back(attachment.id);
                        }
                    }
                    if (endpoints.size() != 2) {
                        error = rowType == "Rope"
                            ? "rope requires two attachment endpoints"
                            : "select exactly two block or attachment endpoints";
                    } else {
                        const std::string kind = [&]() {
                            std::string lower = rowType;
                            std::transform(lower.begin(), lower.end(),
                                lower.begin(), [](unsigned char ch) {
                                    return static_cast<char>(std::tolower(ch));
                                });
                            return lower;
                        }();
                        AuthoredConstraint constraint;
                        constraint.id = registry.uniqueConstraintId(kind);
                        constraint.kind = kind;
                        constraint.from = endpoints[0];
                        constraint.to = endpoints[1];
                        if (kind == "rope")
                            constraint.length = mRopeDraftLength;
                        if (kind == "spring") {
                            constraint.stiffness = 80.0f;
                            constraint.damping = 8.0f;
                        }
                        if (kind == "motor") {
                            constraint.motorSpeed = 1.0f;
                            constraint.motorMaxForce = 1000.0f;
                        }
                        created = createAuthoredConstraint(constraint, error);
                        if (!created.empty() &&
                            registry.findConstraint(created))
                            selectOnly({EditorObjectKind::Rope, created});
                    }
                } else if (mContextMenuRoot) {
                    if (std::strcmp(row.type, "Block") == 0) {
                        created = addBlock();
                    } else if (std::strcmp(row.type, "Ladder") == 0) {
                        MapConfigRegistry& registry =
                            MapConfigRegistry::instance();
                        const glm::vec3 ladderSize(1.2f, 0.3f, 4.5f);
                        bool surfaceHit = false;
                        glm::vec3 hitNormal(0.0f, 0.0f, 1.0f);
                        glm::vec3 snapPoint(0.0f);
                        const glm::vec3 ladderPos = editorPlacementPosition(
                            10.0f, ladderSize * 0.5f, &surfaceHit,
                            &hitNormal, &snapPoint);
                        std::string ladderId = "ladder1";
                        for (int suffix = 1;
                             registry.findBlock(ladderId) && suffix < 10000;
                             ++suffix)
                            ladderId = "ladder" + std::to_string(suffix + 1);
                        created = createAuthoredBlock(
                            ladderId, "ladder", ladderPos, ladderSize, true,
                            700.0f, "Ladder",
                            glm::vec4(0.25f, 0.65f, 1.0f, 1.0f), error);
                    } else if (std::strcmp(row.type, "Spawn Point") == 0) {
                        created = addPlayerSpawn();
                    } else if (std::strcmp(row.type, "Monster Zone") == 0) {
                        created = addMonsterVolume();
                    } else if (std::strcmp(row.type, "Rig") == 0) {
                        sRigPicker.open = true;
                        sRigPicker.avatar.clear();
                        sRigPicker.preset.clear();
                        for (const NpcPreset& preset :
                             MapConfigRegistry::instance().npcPresets())
                            if (preset.enabled) { sRigPicker.preset = preset.id; break; }
                        sRigPicker.scroll.scrollY = 0.0f;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Important,
                            "map-editor.rig.picker.opened", "map-editor",
                            "rig body picker opened", 0, {},
                            __FILE__, __LINE__, __FUNCTION__);
                    } else if (std::strcmp(row.type, "Actor") == 0) {
                        created = addAuthoredActor();
                    } else if (std::strcmp(row.type, "Part Actor") == 0) {
                        created = spawnPrimitiveActorModel();
                    } else {
                        error = "unsupported_root_type";
                    }
                } else if (std::strcmp(row.type, "Rope") == 0) {
                    std::vector<std::string> endpoints;
                    for (const EditorObjectRef& ref : mSelection)
                        if (ref.kind == EditorObjectKind::Attachment)
                            endpoints.push_back(ref.id);
                    for (const MapAttachment& attachment :
                         MapConfigRegistry::instance().attachments()) {
                        if (endpoints.size() >= 2) break;
                        if (std::find(endpoints.begin(), endpoints.end(),
                                      attachment.id) == endpoints.end())
                            endpoints.push_back(attachment.id);
                    }
                    if (endpoints.size() < 2) {
                        error = "rope requires two attachment endpoints";
                    } else {
                        AuthoredConstraint rope;
                        int suffix = 1;
                        do { rope.id = "rope" + std::to_string(suffix++); }
                        while (MapConfigRegistry::instance().findConstraint(rope.id));
                        rope.from = endpoints[0];
                        rope.to = endpoints[1];
                        rope.length = mRopeDraftLength;
                        rope.name = "Rope";
                        created = createAuthoredConstraint(rope, error);
                        if (!created.empty())
                            selectOnly({EditorObjectKind::Rope, created});
                    }
                } else {
                    created = createAuthoredChild(
                        kindName(mContextMenuTarget.kind), mContextMenuTarget.id,
                        row.type, {}, glm::vec3(0.0f, 0.0f, 1.0f), {}, error);
                    if (!created.empty()) {
                        mExpandedObjects[mContextMenuTarget.id] = true;
                        ++mExplorerExpandVersion;
                        if (row.type == std::string("Rope"))
                            selectOnly({EditorObjectKind::Rope, created});
                        else
                            selectOnly({EditorObjectKind::Attachment, created});
                    }
                }
                if (sRigPicker.open) {
                    mAddObjectMenuOpen = false;
                    mContextMenuOpen = false;
                    mContextMenuRoot = false;
                    mAddObjectSearchFocused = false;
                    mAddObjectSearch.focused = false;
                    mAddObjectScroll.scrollY = 0.0f;
                    uiEndScreenScrollArea(listRect, contentH, mAddObjectScroll);
                    return;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.add_object.result",
                    mContextMenuRoot ? std::string("world")
                                     : mContextMenuTarget.id,
                    created.empty() ? "Add Object entry rejected"
                                    : "Add Object entry created object", 0,
                    nlohmann::json{{"type", row.type},
                                   {"created_id", created},
                                   {"ok", !created.empty()},
                                   {"root", mContextMenuRoot},
                                   {"error", error},
                                   {"search_query", query},
                                   {"scroll_y", mAddObjectScroll.scrollY}},
                    __FILE__, __LINE__, __FUNCTION__);
                if (created.empty()) notify(error);
                mAddObjectMenuOpen = false;
                mContextMenuOpen = false;
                mContextMenuRoot = false;
                mAddObjectSearchFocused = false;
                mAddObjectSearch.focused = false;
                mAddObjectScroll.scrollY = 0.0f;
                uiEndScreenScrollArea(listRect, contentH, mAddObjectScroll);
                return;
            }
            y += rowH;
            ++shown;
        }
        if (rows.empty()) {
            uiDrawText("no matching objects", sx + 12.0f, listRect.y + 4.0f,
                       0.26f, {0.8f, 0.55f, 0.55f, 1.0f});
        }
        uiEndScreenScrollArea(listRect, contentH, mAddObjectScroll);
        (void)shown;
    }
    if (sRigPicker.open) {
        const float pw = std::min(460.0f, w - 24.0f);
        const float ph = std::min(440.0f, h - 24.0f);
        const float x = (w - pw) * 0.5f, y = (h - ph) * 0.5f;
        UiInputOwnership::instance().registerRegion(
            "map.rig.modal-backdrop", {0, 0, w, h}, 110);
        UiInputOwnership::instance().registerRegion(
            "map.rig.modal", {x, y, pw, ph}, 111);
        uiDrawRect({0, 0, w, h}, {0, 0, 0, 0.55f}, "rig-picker-backdrop");
        uiDrawRect({x, y, pw, ph}, {0.05f, 0.07f, 0.10f, 0.98f}, "rig-picker");
        uiDrawText("SPAWN ACTOR - Choose body and preset", x + 12, y + 10, 0.32f,
                   {0.9f, 0.95f, 1, 1});
        const auto& presetsForSpawn = MapConfigRegistry::instance().npcPresets();
        std::string presetLabel = "Preset: " +
            (sRigPicker.preset.empty() ? std::string("default") : sRigPicker.preset);
        if (uiButton(window, presetLabel.c_str(),
                     GuiCoordinateSystem::instance().screenToDesign(
                         {x + 12, y + 38, pw - 24, 24}),
                     {0.16f, 0.24f, 0.34f, 0.95f}, "rig-picker-preset-cycle",
                     nullptr, nullptr, nullptr, nullptr, 0.22f).clicked) {
            std::vector<std::string> choices{""};
            for (const NpcPreset& preset : presetsForSpawn)
                if (preset.enabled) choices.push_back(preset.id);
            auto it = std::find(choices.begin(), choices.end(), sRigPicker.preset);
            if (it == choices.end() || std::next(it) == choices.end())
                sRigPicker.preset = choices.front();
            else
                sRigPicker.preset = *std::next(it);
        }
        const auto avatars = AvatarSystem::instance().listAvatars();
        const UIRect list{x + 10, y + 68, pw - 20, std::max(20.0f, ph - 124)};
        const float content = std::max<std::size_t>(1, avatars.size()) * 28.0f;
        sRigPicker.scroll.scrollY = std::clamp(sRigPicker.scroll.scrollY, 0.0f,
                                               std::max(0.0f, content - list.h));
        uiBeginScreenScrollArea(window, list, content, sRigPicker.scroll);
        for (std::size_t i = 0; i < avatars.size(); ++i) {
            const float rowY = list.y + i * 28.0f - sRigPicker.scroll.scrollY;
            if (rowY + 26 <= list.y || rowY >= list.y + list.h) continue;
            const std::string id = "rig-avatar-" + std::to_string(i);
            if (uiButton(window, avatars[i].c_str(),
                    GuiCoordinateSystem::instance().screenToDesign(
                        {list.x + 2, rowY, list.w - 8, 26}),
                    sRigPicker.avatar == avatars[i] ? glm::vec4{0.22f, 0.52f, 0.34f, 1}
                                                    : glm::vec4{0.16f, 0.24f, 0.34f, 1},
                    id.c_str(), nullptr, nullptr, nullptr, nullptr, 0.24f).clicked)
                sRigPicker.avatar = avatars[i];
        }
        if (avatars.empty())
            uiDrawText("No body models available", list.x + 4, list.y + 4, 0.24f,
                       {0.8f, 0.7f, 0.6f, 1});
        uiEndScreenScrollArea(list, content, sRigPicker.scroll);
        const auto button = [&](const char* label, float bx, const char* id) {
            return uiButton(window, label, GuiCoordinateSystem::instance().screenToDesign(
                {bx, y + ph - 40, 110, 28}), {0.16f, 0.30f, 0.40f, 1}, id,
                nullptr, nullptr, nullptr, nullptr, 0.24f).clicked;
        };
        if (button("Cancel", x + 12, "rig-picker-cancel")) sRigPicker.open = false;
        if (button("Spawn Actor", x + pw - 142, "rig-picker-add") &&
            !sRigPicker.avatar.empty()) {
            const std::string avatar = sRigPicker.avatar;
            const std::string id = spawnActorModel(avatar, sRigPicker.preset);
            if (!id.empty()) {
                sRigPicker.open = false;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.rig.added", id, "placed rig created", 0,
                    {{"actor_id", id}, {"avatar", avatar},
                     {"preset_id", sRigPicker.preset}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    if (mMaterialPickerOpen) {
        const auto materialButton = [&](const char* text, UIRect rect, glm::vec4 color,
                                        const char* id, const glm::vec4* hover,
                                        const glm::vec4* pressed, const char* hoverSound,
                                        const char* clickSound, float font) {
            return uiButton(window, text, GuiCoordinateSystem::instance().screenToDesign(rect),
                            color, id, hover, pressed, hoverSound, clickSound, font);
        };
        const float panelW = 720.0f;
        const float panelH = 620.0f;
        const float px0 = (w - panelW) * 0.5f;
        const float py0 = (h - panelH) * 0.5f;
        UiInputOwnership::instance().registerRegion(
            "map.material.modal-backdrop", {0.0f, 0.0f, w, h}, 100);
        UiInputOwnership::instance().registerRegion(
            "map.material.modal", {px0, py0, panelW, panelH}, 101);
        uiDrawRect({0, 0, w, h}, {0.0f, 0.0f, 0.0f, 0.55f},
                   "mapeditor-material-dim");
        uiDrawRect({px0, py0, panelW, panelH},
                   {0.05f, 0.06f, 0.09f, 0.98f},
                   "mapeditor-material-panel");
        uiDrawRectOutline({px0, py0, panelW, panelH},
                          {0.4f, 0.7f, 1.0f, 1.0f},
                          "mapeditor-material-outline");
        uiDrawText("MATERIAL PICKER", px0 + 16.0f, py0 + 12.0f, 0.36f,
                   {0.9f, 0.95f, 1.0f, 1.0f});
        uiDrawText("assets/textures + assets/textureshq  |  click to apply",
                   px0 + 16.0f, py0 + 42.0f, 0.24f,
                   {0.65f, 0.75f, 0.85f, 1.0f});
        if (materialButton(sMaterialPickerDescending ? "NAME Z-A" : "NAME A-Z",
                     {px0 + panelW - 236.0f, py0 + 10.0f, 132.0f, 28.0f},
                     {0.15f, 0.25f, 0.36f, 1.0f}, "mapeditor-material-sort",
                     nullptr, nullptr, nullptr, nullptr, 0.24f).clicked) {
            sMaterialPickerDescending = !sMaterialPickerDescending;
            openMaterialPicker();
        }
        if (materialButton("CLOSE",
                     {px0 + panelW - 96.0f, py0 + 10.0f, 80.0f, 28.0f},
                     {0.5f, 0.16f, 0.16f, 1.0f}, "mapeditor-material-close",
                     nullptr, nullptr, nullptr, nullptr, 0.24f).clicked) {
            mMaterialPickerOpen = false;
        } else {
            const int columns = 5;
            const int rows = 4;
            const int perPage = columns * rows;
            const int pages = std::max(1, ((int)mMaterialPickerLabels.size() +
                                           perPage - 1) / perPage);
            mMaterialPickerPage = std::clamp(mMaterialPickerPage, 0, pages - 1);
            const int first = mMaterialPickerPage * perPage;
            const int last = std::min(first + perPage, (int)mMaterialPickerLabels.size());
            const float cellW = (panelW - 32.0f) / columns;
            const float cellH = 118.0f;
            for (int index = first; index < last; ++index) {
                const int local = index - first;
                const float bx = px0 + 16.0f + (local % columns) * cellW;
                const float by = py0 + 72.0f + (local / columns) * cellH;
                const std::string id = "mapeditor-material-item-" + std::to_string(index);
                const bool clicked = materialButton("",
                    {bx, by, cellW - 6.0f, cellH - 5.0f},
                    {0.13f, 0.19f, 0.27f, 1.0f}, id.c_str(),
                    nullptr, nullptr, nullptr, nullptr, 0.22f).clicked;
                const float size = 78.0f;
                const UIRect image{bx + (cellW - 6.0f - size) * 0.5f,
                                   by + 5.0f, size, size};
                const std::string& path = mMaterialPickerValues[index];
                uiDrawRect(image, {0.25f, 0.10f, 0.10f, 1.0f}, "material-preview-bg");
                if (gTextures.getPath(path))
                    uiDrawImage(path.c_str(), image);
                else
                    uiDrawText("MISSING", image.x + 5.0f, image.y + 28.0f, 0.22f,
                               {1.0f, 0.55f, 0.55f, 1.0f});
                std::string label = mMaterialPickerLabels[index];
                while (!label.empty() && uiMeasureText(label.c_str(), 0.22f) > cellW - 16.0f)
                    label.pop_back();
                uiDrawText(label.c_str(), bx + 4.0f, by + 89.0f, 0.22f,
                           {0.9f, 0.95f, 1.0f, 1.0f});
                if (clicked) {
                    const std::filesystem::path file(path);
                    const std::string value = file.parent_path().filename() == "textureshq"
                        ? path : file.stem().string();
                    applyMaterialPicker(value);
                    break;
                }
            }
            if (pages > 1) {
                if (materialButton("PREV",
                             {px0 + 16.0f, py0 + panelH - 44.0f, 80.0f, 28.0f},
                             {0.15f, 0.2f, 0.3f, 1.0f},
                             "mapeditor-material-prev", nullptr, nullptr,
                             nullptr, nullptr, 0.22f).clicked &&
                    mMaterialPickerPage > 0)
                    --mMaterialPickerPage;
                if (materialButton("NEXT",
                             {px0 + 104.0f, py0 + panelH - 44.0f, 80.0f, 28.0f},
                             {0.15f, 0.2f, 0.3f, 1.0f},
                             "mapeditor-material-next", nullptr, nullptr,
                             nullptr, nullptr, 0.22f).clicked &&
                    mMaterialPickerPage + 1 < pages)
                    ++mMaterialPickerPage;
                char pageText[64];
                std::snprintf(pageText, sizeof(pageText), "page %d / %d",
                              mMaterialPickerPage + 1, pages);
                uiDrawText(pageText, px0 + 200.0f, py0 + panelH - 40.0f,
                           0.24f, {0.7f, 0.8f, 0.9f, 1.0f});
            }
        }
    }

    if (mBoxSelecting) {
        const float minX = std::min(mBoxStartScreen.x, mBoxEndScreen.x);
        const float maxX = std::max(mBoxStartScreen.x, mBoxEndScreen.x);
        const float minY = std::min(mBoxStartScreen.y, mBoxEndScreen.y);
        const float maxY = std::max(mBoxStartScreen.y, mBoxEndScreen.y);
        uiDrawRect({minX, minY, maxX - minX, maxY - minY},
                   bgOf("map-editor.box-select-fill",
                        {0.25f, 0.55f, 1.0f, 0.12f}),
                   "map-editor-box-select-fill");
        uiDrawRectOutline({minX, minY, maxX - minX, maxY - minY},
                          outlineOf("map-editor.box-select-outline",
                                    {0.4f, 0.8f, 1.0f, 1.0f}),
                          "map-editor-box-select");
    }

    {
        const MapObjectiveConfig& mapConfig = MapConfigRegistry::instance().current();
        const std::string project = currentWorldProjectId().empty()
            ? "none" : currentWorldProjectId();
        const std::string worldLine =
            "world project=" + project +
            " chunks=" + std::to_string(mapConfig.chunks.size()) +
            " zones=" + std::to_string(mapConfig.generationZones.size()) +
            " interactions=" + std::to_string(mapConfig.interactions.size()) +
            " | add chunk/zone: mapeditor add chunk <glb> / add zone <seed>";
        const UIRect helpWorld = rectOf(
            "map-editor.help-world", {16.0f, h - 42.0f, 0.0f, 0.0f});
        uiDrawText(worldLine.c_str(), helpWorld.x,
            helpWorld.y > 0.0f ? helpWorld.y : h - 42.0f,
            fontOf("map-editor.help-world", cfg.helpScale),
            textOf("map-editor.help-world", dim));
    }
    const UIRect helpCommands = rectOf(
        "map-editor.help-commands", {16.0f, h - 22.0f, 0.0f, 0.0f});
    uiDrawText("Commands are in docs/specs/entity-editor/entity-editor.md",
        helpCommands.x,
        helpCommands.y > 0.0f ? helpCommands.y : h - 22.0f,
        fontOf("map-editor.help-commands", cfg.helpScale),
        textOf("map-editor.help-commands", dim));
    LuauCodeEditor::render(window, mapId());
}
// map-authored-parity: saved for batch build 2026-11-27T01:45Z

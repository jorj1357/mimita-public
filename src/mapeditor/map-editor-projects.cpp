// 2026-11-05
// R-MAP-EDITOR-SCRIPT-01: project-backed source for Script attachments.
#include "mapeditor/map-editor-projects.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "game/resident-state-module.h"
#include "game/state-bridge-module.h"
#include "host/abi/state-capability.h"
#include "gamemode/map-config.h"
#include "luau/luau-code-editor.h"
#include "luau/luau-script-host.h"
#include "mapeditor/map-editor.h"
#include "mapeditor/property-animation-overlay.h"
#include "worldproject/world-project-sha256.h"
#include "worldproject/world-project-store.h"

namespace {

namespace fs = std::filesystem;
using MimitaWorldProject::WorldProjectStore;
using MimitaWorldProject::WorldProjectVersion;
using MimitaWorldProject::WorldProjectScriptDocument;

constexpr const char* kCreatorBaseMapPath = "assets/maps/arena1.glb";
constexpr const char* kCreatorStarterFloorId = "floor_starter";
constexpr const char* kCreatorStarterSpawnId = "spawn_player";

// R-MAP-EDITOR-SESSION-01: current creator project identity is resident across
// whole-game generation swaps. Keep the exact working map and base map paths.
struct ProjectSessionState
{
    std::uint64_t schema = 1;
    std::string projectId;
    std::string mapPath;
    std::string baseMapPath;
};

void log(const std::string& message)
{
    Terminal::instance().addLog(message);
}

void event(const char* name, const std::string& subject,
           const nlohmann::json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important, name, subject,
        "world project operation", 0, fields, __FILE__, __LINE__, __func__);
}

ProjectSessionState& projectState()
{
    static ProjectSessionState* sResident = nullptr;
    if (sResident) return *sResident;
    bool created = false;
    void* storage = mimita::game::ensureResidentObject(
        mimita::host::StateObjectId::MapEditorProjects,
        sizeof(ProjectSessionState), alignof(ProjectSessionState), &created);
    if (storage) {
        auto* state = static_cast<ProjectSessionState*>(storage);
        if (created) new (state) ProjectSessionState();
        if (state->schema == 1) {
            sResident = state;
            static bool sLogged = false;
            if (!sLogged) {
                sLogged = true;
                event(created ? "world-project.session-created"
                              : "world-project.session-attached",
                      state->projectId,
                      {{"project_id", state->projectId},
                       {"working_path", state->mapPath},
                       {"base_map_path", state->baseMapPath},
                       {"created", created}});
            }
            return *sResident;
        }
        static bool sMismatchLogged = false;
        if (!sMismatchLogged) {
            sMismatchLogged = true;
            event("world-project.session-rejected", "",
                  {{"found_schema", state->schema}, {"expected_schema", 1}});
        }
    }
    static ProjectSessionState fallback;
    return fallback;
}

std::string workingPath(const std::string& projectId)
{
    return (fs::path(WorldProjectStore::instance().root()) / projectId /
            "working" / "map.json").string();
}

// Hot reload recreates this module's globals. The resident active map path is
// still "assets/maps/<project-id>.glb" for an edit-mode creation, so use it to
// restore the active project identity when the working map exists. Ordinary
// gameplay maps have no working project and are left untouched.
bool recoverCurrentProjectFromResidentMap()
{
    ProjectSessionState& state = projectState();
    if (!state.projectId.empty()) {
        std::error_code ec;
        if (WorldProjectStore::validProjectId(state.projectId) &&
            fs::is_regular_file(workingPath(state.projectId), ec))
            return true;
        state.projectId.clear();
        state.mapPath.clear();
        state.baseMapPath.clear();
    }
    const std::string& active = mimita::game::activeMapPathRef();
    constexpr const char* prefix = "assets/maps/";
    constexpr const char* suffix = ".glb";
    if (active.rfind(prefix, 0) != 0 || active.size() <= strlen(prefix) + strlen(suffix) ||
        active.compare(active.size() - strlen(suffix), strlen(suffix), suffix) != 0)
        return false;
    const std::string projectId = active.substr(
        strlen(prefix), active.size() - strlen(prefix) - strlen(suffix));
    if (!WorldProjectStore::validProjectId(projectId)) return false;
    std::error_code ec;
    if (!fs::is_regular_file(workingPath(projectId), ec)) return false;
    state.projectId = projectId;
    state.mapPath = workingPath(projectId);
    state.baseMapPath = kCreatorBaseMapPath;
    event("world-project.session-recovered", projectId,
          {{"project_id", projectId}, {"map_id", projectId},
           {"working_path", state.mapPath},
           {"base_map_path", state.baseMapPath},
           {"source", "resident_active_map_path"}});
    return true;
}

std::string starterMapJson()
{
    nlohmann::json doc;
    doc["schema_version"] = 1;
    doc["bomb_sites"] = nlohmann::json::array();
    doc["bomb"] = {
        {"plant_seconds", 3.0f},
        {"defuse_seconds", 5.0f},
        {"explosion_seconds", 40.0f}};
    doc["entities"] = nlohmann::json::array();
    doc["entities"].push_back({
        {"id", kCreatorStarterSpawnId},
        {"name", "Player Spawn"},
        {"type", "spawnpoint"},
        {"position", {0.0f, 0.0f, 10.0f}},
        {"size", {1.0f, 1.0f, 1.0f}},
        {"yaw", 0.0f},
        {"radius", 1.0f},
        {"enabled", true},
        {"visible", true},
        {"oneShot", false},
        {"tag", "creator_spawn"}});
    doc["blocks"] = nlohmann::json::array();
    doc["blocks"].push_back({
        {"id", kCreatorStarterFloorId},
        {"name", "Starter Floor"},
        {"shape", "box"},
        {"position", {0.0f, 0.0f, 0.5f}},
        {"size", {50.0f, 50.0f, 1.0f}},
        {"rotationEuler", {0.0f, 0.0f, 0.0f}},
        {"material", "grass"},
        {"faces", {"", "", "", "", "", ""}},
        {"enabled", true},
        {"tags", nlohmann::json::array()}});
    doc["vehicles"] = nlohmann::json::array();
    doc["glb_objects"] = nlohmann::json::array();
    doc["chunks"] = nlohmann::json::array();
    doc["attachments"] = nlohmann::json::array();
    doc["generation_zones"] = nlohmann::json::array();
    doc["npc_presets"] = nlohmann::json::array();
    doc["weapon_overrides"] = nlohmann::json::array();
    doc["interactions"] = nlohmann::json::array();
    return doc.dump(2) + "\n";
}

std::string manifestPath(const std::string& projectId)
{
    return (fs::path(WorldProjectStore::instance().root()) / projectId /
            "project.json").string();
}

struct ScriptSaveResult {
    std::string sourceHash;
    std::string projectRevision;
    bool alreadyCurrent = false;
    bool rollbackSucceeded = true;
};

bool persistProjectScriptDocument(
    const std::string& projectId,
    WorldProjectScriptDocument document,
    const std::string& expectedSourceHash,
    const std::string& expectedProjectRevision,
    ScriptSaveResult& out,
    std::string& phase,
    std::string& error,
    bool replaceCapabilities = false)
{
    WorldProjectStore& store = WorldProjectStore::instance();
    error.clear();
    out.sourceHash = MimitaWorldProject::sha256Hex(document.source);
    out.alreadyCurrent = false;
    out.rollbackSucceeded = true;
    MimitaWorldProject::WorldProjectManifest manifest;
    phase = "read";
    if (!store.readManifest(projectId, manifest, &error)) return false;
    if (!expectedProjectRevision.empty() &&
        expectedProjectRevision != manifest.head) {
        phase = "conflict";
        error = "project head changed; reopen the script before saving";
        return false;
    }

    std::vector<WorldProjectScriptDocument> scripts;
    if (!store.readWorkingScripts(projectId, scripts, &error)) return false;
    const auto existing = std::find_if(scripts.begin(), scripts.end(),
        [&](const auto& item) { return item.scriptId == document.scriptId; });
    if (!expectedSourceHash.empty() &&
        (existing == scripts.end() ||
         existing->sourceSha256 != expectedSourceHash)) {
        phase = "conflict";
        error = "project script changed or was removed; reopen it before saving";
        return false;
    }
    if (existing != scripts.end()) {
        document.kind = existing->kind;
        document.context = existing->context;
        document.apiVersion = existing->apiVersion;
        if (!replaceCapabilities)
            document.capabilities = existing->capabilities;
    }
    document.byteLength = document.source.size();
    document.sourceSha256 = out.sourceHash;
    if (existing != scripts.end() &&
        existing->sourceSha256 == document.sourceSha256) {
        out.projectRevision = manifest.head;
        out.alreadyCurrent = true;
        return true;
    }

    const std::vector<WorldProjectScriptDocument> previousScripts = scripts;
    if (existing == scripts.end()) scripts.push_back(document);
    else *existing = document;
    phase = "validate";
    if (!store.writeWorkingScripts(projectId, scripts, &error)) return false;

    phase = "persist";
    std::string mapJson;
    std::string version;
    if (!store.readWorking(projectId, mapJson, &error) ||
        !store.saveVersion(projectId, "local", mapJson, "", &version, &error)) {
        out.rollbackSucceeded =
            store.writeWorkingScripts(projectId, previousScripts, nullptr);
        if (!out.rollbackSucceeded)
            error += "; previous script working copy could not be restored";
        return false;
    }

    out.projectRevision = version;
    const std::string operationId = WorldProjectStore::utcNow();
    event("code_editor.script.document.persisted", projectId,
          {{"world_id", projectId}, {"script_id", document.scriptId},
           {"revision", version}, {"source_hash", out.sourceHash},
           {"api_version", document.apiVersion},
           {"capabilities", document.capabilities},
           {"project_revision", out.projectRevision},
           {"operation_id", operationId}});
    return true;
}

bool fillResult(const std::string& projectId, const std::string& title,
                CreatorProjectResult& out, std::string& error)
{
    WorldProjectStore& store = WorldProjectStore::instance();
    MimitaWorldProject::WorldProjectManifest manifest;
    if (!store.readManifest(projectId, manifest, &error))
        return false;
    out.ok = true;
    out.projectId = projectId;
    out.mapId = projectId;
    out.title = title.empty() ? manifest.title : title;
    out.workingPath = workingPath(projectId);
    out.initialVersion = manifest.head;
    out.baseMapPath = kCreatorBaseMapPath;
    out.floorId = kCreatorStarterFloorId;
    out.spawnId = kCreatorStarterSpawnId;
    std::string hashError;
    out.manifestHash = MimitaWorldProject::sha256File(manifestPath(projectId),
                                                      &hashError);
    if (!hashError.empty())
        out.manifestHash.clear();
    return true;
}

bool openProject(const std::string& projectId, const std::string& version,
                 std::string& error)
{
    WorldProjectStore& store = WorldProjectStore::instance();
    std::string mapJson;
    std::vector<WorldProjectScriptDocument> scripts;
    bool restoreVersionScripts = !version.empty();
    if (version.empty()) {
        if (!store.readWorking(projectId, mapJson, &error)) {
            MimitaWorldProject::WorldProjectManifest manifest;
            if (!store.readManifest(projectId, manifest, &error))
                return false;
            if (manifest.head.empty()) {
                error = "project has no saved version";
                return false;
            }
            if (!store.readVersion(projectId, manifest.head, mapJson, nullptr,
                                   &error, &scripts))
                return false;
            restoreVersionScripts = true;
        }
    } else if (!store.readVersion(projectId, version, mapJson, nullptr, &error,
                                  &scripts)) {
        return false;
    }

    if (!store.writeWorking(projectId, mapJson, &error) ||
        (restoreVersionScripts && !store.writeWorkingScripts(projectId, scripts, &error)))
        return false;
    if (!MapConfigRegistry::instance().loadFromFile(projectId,
            workingPath(projectId))) {
        error = "project map could not be loaded";
        return false;
    }
    ProjectSessionState& state = projectState();
    state.projectId = projectId;
    state.mapPath = workingPath(projectId);
    state.baseMapPath = kCreatorBaseMapPath;
    return true;
}

} // namespace

// R-CODE-EXPLORER-OUTPUT-01: use the same project transaction for UI and commands.
bool saveActiveProjectScriptBuffer()
{
    using MimitaWorldProject::WorldProjectScriptDocument;
    std::string error;
    LuauCodeEditor::ProjectDocumentSnapshot snapshot;
    if (!LuauCodeEditor::getProjectDocumentSnapshot(snapshot)) {
        const std::string reason = "no project script is open in the Luau editor";
        event("code_editor.script.save_rejected", "",
              {{"world_id", ""}, {"script_id", ""},
               {"source_hash", ""}, {"phase", "snapshot"},
               {"reason", reason}});
        log("[WORLDPROJECT] " + reason);
        return false;
    }
    WorldProjectScriptDocument document;
    document.scriptId = snapshot.scriptId;
    document.path = snapshot.path;
    document.kind = "world";
    document.context = "server";
    document.apiVersion = "1";
    document.source = snapshot.source;
    document.capabilities = LuauScriptHost::declaredSourceCapabilities(document.source);
    ScriptSaveResult result;
    std::string phase;
    if (!persistProjectScriptDocument(snapshot.projectId,
            std::move(document), snapshot.baseSourceHash,
            snapshot.baseProjectRevision, result, phase, error, true)) {
        const std::string sourceHash =
            MimitaWorldProject::sha256Hex(snapshot.source);
        event("code_editor.script.save_rejected", snapshot.projectId,
              {{"world_id", snapshot.projectId},
               {"script_id", snapshot.scriptId},
               {"source_hash", sourceHash}, {"phase", phase},
               {"reason", error},
               {"active_revision", snapshot.baseProjectRevision},
               {"rollback_result", result.rollbackSucceeded}});
        LuauCodeEditor::reportProjectDocumentSaveFailure(error);
        log("[WORLDPROJECT] script save rejected: " + error);
        return false;
    }
    if (snapshot.scriptId.rfind("attach_", 0) == 0) {
        const std::string attachmentId = snapshot.scriptId.substr(7);
        for (MapAttachment& attachment :
             MapConfigRegistry::instance().attachmentsMutable()) {
            if (attachment.id != attachmentId || attachment.type != "Script")
                continue;
            if (attachment.value != snapshot.source) {
                attachment.value = snapshot.source;
                MapConfigRegistry::instance().markChanged();
            }
            event("map-editor.actor.script.synced", attachmentId,
                  {{"world_id", snapshot.projectId},
                   {"attachment_id", attachmentId},
                   {"script_id", snapshot.scriptId},
                   {"source_bytes", snapshot.source.size()},
                   {"source_hash", result.sourceHash}});
            break;
        }
    }
    if (!LuauCodeEditor::markProjectDocumentSaved(
            result.sourceHash, result.projectRevision)) {
        log("[WORLDPROJECT] source was saved but the editor could not refresh its baseline");
        return false;
    }
    log(result.alreadyCurrent
        ? "[WORLDPROJECT] editor buffer is already saved"
        : "[WORLDPROJECT] editor script saved @" +
            result.projectRevision.substr(0, 12));
    return true;
}

bool openWorldProjectScript(const std::string& projectId, const std::string& scriptId)
{
    using MimitaWorldProject::WorldProjectScriptDocument;
    WorldProjectStore& store = WorldProjectStore::instance();
    std::string error;
    std::vector<WorldProjectScriptDocument> scripts;
    if (!store.readWorkingScripts(projectId, scripts, &error)) {
        log("[WORLDPROJECT] script read failed: " + error);
        return false;
    }
    const auto found = std::find_if(scripts.begin(), scripts.end(),
        [&](const auto& item) { return item.scriptId == scriptId; });
    if (found == scripts.end()) {
        log("[WORLDPROJECT] script not found: " + scriptId);
        return false;
    }
    MimitaWorldProject::WorldProjectManifest manifest;
    if (!store.readManifest(projectId, manifest, &error)) {
        log("[WORLDPROJECT] script manifest read failed: " + error);
        return false;
    }
    if (!MapEditor::instance().active()) {
        event("code_editor.script.document.rejected", projectId,
              {{"world_id", projectId}, {"script_id", found->scriptId},
               {"source_hash", found->sourceSha256},
               {"phase", "open"},
               {"reason", "map editor is not active"},
               {"active_revision", manifest.head}});
        log("[WORLDPROJECT] open the map editor before opening a script");
        return false;
    }
    // R-EDITOR-SCRIPT-FILE-01: opening before Play Test must see the
    // external working file even when its stored blob has not been updated.
    const fs::path workingFile = fs::path(store.root()) / projectId / "working"
        / fs::path(found->path);
    std::string workingSource;
    std::error_code fileError;
    const bool hasWorkingFile = fs::is_regular_file(workingFile, fileError);
    if (hasWorkingFile) {
        const auto size = fs::file_size(workingFile, fileError);
        if (fileError || size > MimitaWorldProject::kWorldProjectMaxScriptBytes) {
            log("[WORLDPROJECT] working script exceeds the editor limit");
            return false;
        }
        std::ifstream input(workingFile, std::ios::binary);
        workingSource.resize(static_cast<std::size_t>(size));
        if (!input || (size && !input.read(workingSource.data(), size)) ||
            input.peek() != std::char_traits<char>::eof() ||
            workingSource.find('\0') != std::string::npos) {
            log("[WORLDPROJECT] could not read a stable working script");
            return false;
        }
        try {
            (void)nlohmann::json(workingSource).dump();
        } catch (const std::exception&) {
            log("[WORLDPROJECT] working script is not valid UTF-8");
            return false;
        }
    }
    const std::string workingHash = hasWorkingFile
        ? MimitaWorldProject::sha256Hex(workingSource) : found->sourceSha256;
    if (!LuauCodeEditor::openProjectDocument(
            MapEditor::instance().mapId(), projectId, found->scriptId,
            found->path, hasWorkingFile ? workingSource : found->source, found->sourceSha256,
            manifest.head)) {
        log("[WORLDPROJECT] script could not be opened in the editor");
        return false;
    }
    if (hasWorkingFile && workingHash != found->sourceSha256) {
        event("code_editor.script.external_buffer.loaded", projectId,
              {{"world_id", projectId}, {"script_id", found->scriptId},
               {"working_hash", workingHash}, {"stored_hash", found->sourceSha256},
               {"buffer_hash", workingHash}});
    }
    log("[WORLDPROJECT] opened script " + found->scriptId +
        " in the Luau editor");
    return true;
}

// R-MAP-EDITOR-SCRIPT-01: project scripts own source; map attachments own
// stable identity and parentage. Adopt inline legacy source once when opened.
bool prepareWorldProjectAttachmentScript(const std::string& attachmentId,
                                         std::string& absolutePath)
{
    const std::string projectId = currentWorldProjectId();
    if (projectId.empty() || attachmentId.empty()) return false;
    const std::string scriptId = "attach_" + attachmentId;
    WorldProjectStore& store = WorldProjectStore::instance();
    std::string error;
    std::vector<WorldProjectScriptDocument> scripts;
    if (!store.readWorkingScripts(projectId, scripts, &error)) {
        log("[WORLDPROJECT] attachment script read failed: " + error);
        return false;
    }
    auto found = std::find_if(scripts.begin(), scripts.end(),
        [&](const auto& item) { return item.scriptId == scriptId; });
    if (found == scripts.end()) {
        const MapAttachment* attachment = nullptr;
        for (const MapAttachment& candidate :
             MapConfigRegistry::instance().attachments())
            if (candidate.id == attachmentId && candidate.type == "Script") {
                attachment = &candidate;
                break;
            }
        if (!attachment) {
            log("[WORLDPROJECT] Script attachment not found: " + attachmentId);
            return false;
        }
        MimitaWorldProject::WorldProjectManifest manifest;
        if (!store.readManifest(projectId, manifest, &error)) return false;
        WorldProjectScriptDocument document;
        document.scriptId = scriptId;
        document.path = "scripts/" + scriptId + ".luau";
        document.kind = "world";
        document.source = attachment->value.empty()
            ? "-- @bind world\n-- @capabilities log.info\nmimita.log.info(\"Script started\")\n"
            : attachment->value;
        document.context =
            LuauScriptHost::declaredSourceContext(document.source);
        document.kind = document.context == "editor"
            ? "editor_automation" : "world";
        document.capabilities =
            LuauScriptHost::declaredSourceCapabilities(document.source);
        ScriptSaveResult result;
        std::string phase;
        if (!persistProjectScriptDocument(projectId, std::move(document), "",
                manifest.head, result, phase, error, true)) {
            log("[WORLDPROJECT] attachment script adoption failed: " + error);
            return false;
        }
        if (!store.readWorkingScripts(projectId, scripts, &error)) return false;
        found = std::find_if(scripts.begin(), scripts.end(),
            [&](const auto& item) { return item.scriptId == scriptId; });
    }
    if (found == scripts.end()) return false;
    std::error_code pathError;
    absolutePath = fs::absolute(
        fs::path(store.root()) / projectId / "working" / fs::path(found->path),
        pathError).lexically_normal().string();
    if (pathError) {
        log("[WORLDPROJECT] attachment source path could not be resolved: " +
            pathError.message());
        absolutePath.clear();
        return false;
    }
    return true;
}

bool openWorldProjectAttachmentScript(const std::string& attachmentId)
{
    std::string path;
    if (!prepareWorldProjectAttachmentScript(attachmentId, path)) return false;
    return openWorldProjectScript(currentWorldProjectId(),
                                  "attach_" + attachmentId);
}

bool createWorldProjectScript(const std::string& projectId)
{
    WorldProjectStore& store = WorldProjectStore::instance();
    std::vector<MimitaWorldProject::WorldProjectScriptDocument> scripts;
    std::string error;
    if (!store.readWorkingScripts(projectId, scripts, &error)) {
        log("[WORLDPROJECT] script read failed: " + error);
        return false;
    }
    MimitaWorldProject::WorldProjectManifest manifest;
    if (!store.readManifest(projectId, manifest, &error)) return false;
    std::string id = "Script";
    for (int suffix = 2; std::any_of(scripts.begin(), scripts.end(),
            [&](const auto& doc) { return doc.scriptId == id ||
                doc.path == "scripts/" + id + ".luau"; }); ++suffix)
        id = "Script" + std::to_string(suffix);
    MimitaWorldProject::WorldProjectScriptDocument doc;
    doc.scriptId = id;
    doc.path = "scripts/" + id + ".luau";
    doc.source = "-- @bind world\n-- @capabilities log.info\nmimita.log.info(\"Script started\")\n";
    doc.capabilities = LuauScriptHost::declaredSourceCapabilities(doc.source);
    ScriptSaveResult result;
    std::string phase;
    if (!persistProjectScriptDocument(projectId, std::move(doc), "", manifest.head,
                                      result, phase, error, true)) {
        log("[WORLDPROJECT] script create failed: " + error);
        return false;
    }
    return openWorldProjectScript(projectId, id);
}


std::string currentWorldProjectId()
{
    recoverCurrentProjectFromResidentMap();
    return projectState().projectId;
}

const std::string& currentWorldProjectMapPath()
{
    recoverCurrentProjectFromResidentMap();
    return projectState().mapPath;
}

const std::string& currentWorldProjectBaseMapPath()
{
    recoverCurrentProjectFromResidentMap();
    return projectState().baseMapPath;
}

void clearCurrentWorldProject()
{
    ProjectSessionState& state = projectState();
    state.projectId.clear();
    state.mapPath.clear();
    state.baseMapPath.clear();
}

void activateWorldProject(const std::string& projectId,
                          const std::string& workingPath,
                          const std::string& baseMapPath)
{
    ProjectSessionState& state = projectState();
    state.projectId = projectId;
    state.mapPath = workingPath;
    state.baseMapPath = baseMapPath;
}

bool creatorProjectCreate(const std::string& projectId,
                          const std::string& title,
                          CreatorProjectResult& out)
{
    out = CreatorProjectResult{};
    WorldProjectStore& store = WorldProjectStore::instance();
    out.projectId = projectId;
    out.mapId = projectId;
    out.failedStep = "validate";
    if (!WorldProjectStore::validProjectId(projectId)) {
        out.error = "project id must be 1-64 letters, digits, '.', '_' or '-'";
        return false;
    }
    std::string error;
    MimitaWorldProject::WorldProjectManifest existing;
    if (store.readManifest(projectId, existing, nullptr)) {
        out.error = "project already exists: " + projectId;
        return false;
    }
    out.failedStep = "persist";
    if (!store.createFromMap(projectId, "local", title, "public",
                             starterMapJson(), &error)) {
        out.error = error;
        return false;
    }
    out.failedStep = "starter_script";
    {
        MimitaWorldProject::WorldProjectScriptDocument starter;
        starter.scriptId = "main";
        starter.path = "scripts/main.luau";
        starter.kind = "world";
        starter.context = "server";
        starter.apiVersion = "1";
        starter.source =
            "-- @bind world\n"
            "-- Starter world script. It runs when this world is enabled.\n"
            "mimita.on_tick(function()\n"
            "end)\n";
        std::vector<MimitaWorldProject::WorldProjectScriptDocument> scripts{
            starter};
        std::string scriptError;
        if (!store.writeWorkingScripts(projectId, scripts, &scriptError)) {
            out.error = scriptError;
            return false;
        }
    }
    out.failedStep = "verify";
    if (!fillResult(projectId, title, out, error)) {
        out.error = error;
        out.ok = false;
        return false;
    }
    out.failedStep.clear();
    activateWorldProject(projectId, out.workingPath, out.baseMapPath);
    event("world-project.created", projectId,
          {{"project_id", projectId}, {"project", projectId},
           {"map_id", projectId}, {"owner", "local"},
           {"working_path", out.workingPath},
           {"initial_version", out.initialVersion},
           {"manifest_hash", out.manifestHash},
           {"result", "persisted"}, {"root", store.root()},
           {"source", "creator_create"}});
    return true;
}

bool creatorProjectClone(const std::string& sourceProjectId,
                         const std::string& projectId,
                         const std::string& title,
                         CreatorProjectResult& out)
{
    out = CreatorProjectResult{};
    WorldProjectStore& store = WorldProjectStore::instance();
    out.projectId = projectId;
    out.mapId = projectId;
    out.failedStep = "validate";
    if (!WorldProjectStore::validProjectId(sourceProjectId) ||
        !WorldProjectStore::validProjectId(projectId)) {
        out.error = "invalid source or destination project id";
        return false;
    }
    MimitaWorldProject::WorldProjectManifest source;
    if (!store.readManifest(sourceProjectId, source, nullptr)) {
        out.error = "source project does not exist: " + sourceProjectId;
        return false;
    }
    MimitaWorldProject::WorldProjectManifest existing;
    if (store.readManifest(projectId, existing, nullptr)) {
        out.error = "project already exists: " + projectId;
        return false;
    }
    out.failedStep = "fork";
    std::string error;
    if (!store.fork(sourceProjectId, source.head, projectId, "local",
                    title.empty() ? projectId : title, "public", &error)) {
        out.error = error;
        return false;
    }
    out.failedStep = "verify";
    if (!fillResult(projectId, title, out, error)) {
        out.error = error;
        out.ok = false;
        return false;
    }
    out.failedStep.clear();
    activateWorldProject(projectId, out.workingPath, out.baseMapPath);
    event("world-project.forked", projectId,
          {{"source", sourceProjectId}, {"fork", projectId},
           {"project_id", projectId}, {"map_id", projectId},
           {"version", out.initialVersion}, {"owner", "local"}});
    return true;
}

bool creatorProjectForkLive(const std::string& projectId,
                            const std::string& title,
                            CreatorProjectResult& out)
{
    out = CreatorProjectResult{};
    out.projectId = projectId;
    out.mapId = projectId;
    out.failedStep = "validate";
    WorldProjectStore& store = WorldProjectStore::instance();
    if (!WorldProjectStore::validProjectId(projectId)) {
        out.error = "invalid fork project id";
        return false;
    }
    ProjectSessionState& state = projectState();
    if (state.projectId.empty()) {
        out.error = "no active creator project; open or create one first";
        return false;
    }
    if (projectId == state.projectId) {
        out.error = "fork project id must differ from the active project";
        return false;
    }
    MimitaWorldProject::WorldProjectManifest source;
    std::string error;
    if (!store.readManifest(state.projectId, source, &error)) {
        out.error = error.empty() ? "active project is unavailable" : error;
        return false;
    }
    MimitaWorldProject::WorldProjectManifest existing;
    if (store.readManifest(projectId, existing, nullptr)) {
        out.error = "project already exists: " + projectId;
        return false;
    }

    out.failedStep = "save_source";
    const std::string mapJson =
        MapEditorPropertyOverlay::serializeAuthoredMapJson();
    std::string sourceVersion;
    if (!store.writeWorking(state.projectId, mapJson, &error) ||
        !store.saveVersion(state.projectId, "local", mapJson, "",
                           &sourceVersion, &error)) {
        out.error = error;
        return false;
    }

    out.failedStep = "fork";
    if (!store.fork(state.projectId, sourceVersion, projectId, "local",
                    title.empty() ? projectId : title, "public", &error)) {
        out.error = error;
        return false;
    }
    out.failedStep = "verify";
    if (!fillResult(projectId, title, out, error)) {
        out.error = error;
        out.ok = false;
        return false;
    }
    out.failedStep.clear();
    event("world-project.live-forked", projectId,
          {{"source_project", state.projectId},
           {"source_version", sourceVersion},
           {"previous_head", source.head},
           {"fork_project", projectId},
           {"fork_version", out.initialVersion},
           {"parent_version", sourceVersion},
           {"owner", "local"}, {"contributor", "local"},
           {"title", out.title}, {"visibility", "public"},
           {"source_unchanged", true}, {"root", store.root()},
           {"source", "live_save_fork"}});
    return true;
}

bool creatorProjectOpen(const std::string& projectId,
                        const std::string& version,
                        CreatorProjectResult& out)
{
    out = CreatorProjectResult{};
    out.projectId = projectId;
    out.mapId = projectId;
    out.failedStep = "load";
    std::string error;
    if (!openProject(projectId, version, error)) {
        out.error = error;
        return false;
    }
    out.failedStep = "verify";
    if (!fillResult(projectId, "", out, error)) {
        out.error = error;
        out.ok = false;
        return false;
    }
    out.failedStep.clear();
    event("world-project.opened", projectId,
          {{"project_id", projectId}, {"map_id", projectId},
           {"version", version.empty() ? std::string("working") : version},
           {"working_path", out.workingPath}, {"root",
            WorldProjectStore::instance().root()}});
    return true;
}

void creatorProjectListCommand()
{
    std::vector<MimitaWorldProject::WorldProjectSummary> projects;
    std::string error;
    if (!WorldProjectStore::instance().listProjects(projects, &error)) {
        log("[CREATOR] list failed: " + error);
        return;
    }
    if (projects.empty()) {
        log("[CREATOR] no local projects");
        return;
    }
    for (const auto& project : projects) {
        log("[CREATOR] " + project.manifest.projectId +
            " head=" + (project.manifest.head.empty()
                            ? std::string("unsaved")
                            : project.manifest.head.substr(0, 12)) +
            " versions=" + std::to_string(project.versionCount) +
            " title=" + project.manifest.title);
    }
}

void registerWorldProjectCommands()
{
    Terminal& terminal = Terminal::instance();
    terminal.registerCommand({
        "worldproject",
        "Create, open, fork, save, script, export, or recover native world projects",
        "worldproject <list|status|create <id> [title]|open <id> [version]|save [title]|script-save <project-id> <script-id> <path> <source>|script-save-buffer|script-open <project-id> <script-id>|fork <source> <new-id> [version]|fork_live <new-id> [title]|versions <id>|export <id> <dir> [version]|import <dir> [new-id]|drafts <id>|recover <id> <draft>|migrate>",
        [](const std::vector<std::string>& args) {
            WorldProjectStore& store = WorldProjectStore::instance();
            if (args.empty()) {
                log("[WORLDPROJECT] " + currentWorldProjectId());
                return;
            }
            const std::string& command = args[0];
            std::string error;

            if (command == "list") {
                std::vector<MimitaWorldProject::WorldProjectSummary> projects;
                if (!store.listProjects(projects, &error)) {
                    log("[WORLDPROJECT] list failed: " + error);
                    return;
                }
                for (const auto& project : projects) {
                    log("[WORLDPROJECT] " + project.manifest.projectId +
                        " head=" + (project.manifest.head.empty()
                                        ? "unsaved" : project.manifest.head.substr(0, 12)) +
                        " versions=" + std::to_string(project.versionCount) +
                        " visibility=" + project.manifest.visibility +
                        " title=" + project.manifest.title);
                }
                if (projects.empty())
                    log("[WORLDPROJECT] no local projects");
                return;
            }

            if (command == "status") {
                log("[WORLDPROJECT] root=" + store.root() +
                    " current=" + (currentWorldProjectId().empty()
                                       ? std::string("none")
                                       : currentWorldProjectId()));
                return;
            }

            if (command == "create") {
                if (args.size() < 2) {
                    log("[WORLDPROJECT] create <id> [title]");
                    return;
                }
                const std::string title = args.size() >= 3 ? args[2] : args[1];
                if (!store.createFromMap(args[1], "local", title, "public",
                                         MapEditorPropertyOverlay::serializeAuthoredMapJson(),
                                         &error)) {
                    log("[WORLDPROJECT] create failed: " + error);
                    return;
                }
                ProjectSessionState& state = projectState();
                state.projectId = args[1];
                state.mapPath = workingPath(args[1]);
                state.baseMapPath = kCreatorBaseMapPath;
                event("world-project.created", args[1],
                      {{"project", args[1]}, {"owner", "local"},
                       {"root", store.root()}, {"source", "map_editor"}});
                log("[WORLDPROJECT] created " + args[1]);
                return;
            }

            if (command == "open") {
                if (args.size() < 2) {
                    log("[WORLDPROJECT] open <id> [version]");
                    return;
                }
                const std::string version = args.size() >= 3 ? args[2] : "";
                if (!openProject(args[1], version, error)) {
                    log("[WORLDPROJECT] open failed: " + error);
                    return;
                }
                event("world-project.opened", args[1],
                      {{"project", args[1]},
                       {"version", version.empty() ? std::string("working") : version},
                       {"root", store.root()}});
                log("[WORLDPROJECT] opened " + args[1] +
                    (version.empty() ? std::string() : " @" + version.substr(0, 12)));
                return;
            }

            if (command == "save") {
                ProjectSessionState& saveState = projectState();
                if (saveState.projectId.empty()) {
                    log("[WORLDPROJECT] no current project; create or open one");
                    return;
                }
                const std::string mapJson =
                    MapEditorPropertyOverlay::serializeAuthoredMapJson();
                std::string version;
                if (!store.writeWorking(saveState.projectId, mapJson, &error) ||
                    !store.saveVersion(saveState.projectId, "local", mapJson,
                                       args.size() >= 2 ? args[1] : "",
                                       &version, &error)) {
                    log("[WORLDPROJECT] save failed: " + error);
                    return;
                }
                event("world-project.version-saved", saveState.projectId,
                      {{"project", saveState.projectId}, {"version", version},
                       {"author", "local"}, {"root", store.root()}});
                log("[WORLDPROJECT] saved " + saveState.projectId + " @" +
                    version.substr(0, 12));
                return;
            }

            if (command == "script-save") {
                if (args.size() < 5) {
                    log("[WORLDPROJECT] script-save <project-id> <script-id> <path> <source>");
                    return;
                }
                const std::string projectId = args[1];
                const std::string scriptId = args[2];
                std::string source;
                for (size_t i = 4; i < args.size(); ++i) {
                    if (!source.empty()) source += " ";
                    source += args[i];
                }
                // Terminal commands arrive as one line. Decode explicit escapes
                // so a creator or scenario can save a multi-line project script
                // without leaving the in-game command surface.
                std::string decoded;
                decoded.reserve(source.size() + 32);
                for (size_t i = 0; i < source.size(); ++i) {
                    if (source[i] != '\\' || i + 1 >= source.size()) {
                        decoded.push_back(source[i]);
                        continue;
                    }
                    const char next = source[++i];
                    switch (next) {
                        case 'n': decoded.push_back('\n'); break;
                        case 'r': decoded.push_back('\r'); break;
                        case 't': decoded.push_back('\t'); break;
                        case 's': decoded.push_back(' '); break;
                        case '\\': decoded.push_back('\\'); break;
                        default:
                            decoded.push_back('\\');
                            decoded.push_back(next);
                            break;
                    }
                }
                source = std::move(decoded);
                WorldProjectScriptDocument document;
                document.scriptId = scriptId;
                document.path = args[3];
                document.context =
                    LuauScriptHost::declaredSourceContext(source);
                document.kind = document.context == "editor"
                    ? "editor_automation" : "world";
                document.apiVersion = "1";
                document.source = std::move(source);
                document.capabilities =
                    LuauScriptHost::declaredSourceCapabilities(document.source);
                ScriptSaveResult result;
                std::string phase;
                if (!persistProjectScriptDocument(projectId, std::move(document),
                        "", "", result, phase, error, true)) {
                    event("code_editor.script.save_rejected", projectId,
                          {{"world_id", projectId}, {"script_id", scriptId},
                           {"source_hash", result.sourceHash},
                           {"phase", phase},
                           {"reason", error},
                           {"rollback_result", result.rollbackSucceeded}});
                    log("[WORLDPROJECT] script save rejected: " + error);
                    return;
                }
                log("[WORLDPROJECT] script saved " + scriptId + " @" +
                    result.projectRevision.substr(0, 12));
                return;
            }

            if (command == "script-save-buffer") {
                saveActiveProjectScriptBuffer();
                return;
            }

            if (command == "script-open") {
                if (args.size() < 3) {
                    log("[WORLDPROJECT] script-open <project-id> <script-id>");
                    return;
                }
                openWorldProjectScript(args[1], args[2]);
                return;
            }

            if (command == "fork_live" || command == "save_fork") {
                if (args.size() < 2) {
                    log("[WORLDPROJECT] fork_live <new-id> [title]");
                    return;
                }
                CreatorProjectResult result;
                if (!creatorProjectForkLive(
                        args[1], args.size() >= 3 ? args[2] : "", result)) {
                    log("[WORLDPROJECT] live fork failed at " +
                        result.failedStep + ": " + result.error);
                    return;
                }
                log("[WORLDPROJECT] saved live fork " + result.projectId +
                    " @" + result.initialVersion.substr(0, 12) +
                    " from " + currentWorldProjectId());
                return;
            }

            if (command == "fork") {
                if (args.size() < 3) {
                    log("[WORLDPROJECT] fork <source> <new-id> [version]");
                    return;
                }
                const std::string version = args.size() >= 4 ? args[3] : "";
                if (!store.fork(args[1], version, args[2], "local", args[2],
                                "public", &error)) {
                    log("[WORLDPROJECT] fork failed: " + error);
                    return;
                }
                if (!openProject(args[2], "", error)) {
                    log("[WORLDPROJECT] forked but open failed: " + error);
                    return;
                }
                event("world-project.forked", args[2],
                      {{"source", args[1]}, {"fork", args[2]},
                       {"version", version}, {"owner", "local"}});
                log("[WORLDPROJECT] forked " + args[1] + " as " + args[2]);
                return;
            }

            if (command == "versions") {
                if (args.size() < 2) {
                    log("[WORLDPROJECT] versions <id>");
                    return;
                }
                std::vector<WorldProjectVersion> versions;
                if (!store.listVersions(args[1], versions, &error)) {
                    log("[WORLDPROJECT] versions failed: " + error);
                    return;
                }
                for (const auto& version : versions) {
                    log("[WORLDPROJECTVERSION] " + version.version.substr(0, 12) +
                        " parent=" + (version.parent.empty()
                                          ? std::string("none")
                                          : version.parent.substr(0, 12)) +
                        " author=" + version.authorAccountId +
                        " created=" + version.createdUtc);
                }
                return;
            }

            if (command == "export") {
                if (args.size() < 3) {
                    log("[WORLDPROJECT] export <id> <dir> [version]");
                    return;
                }
                MimitaWorldProject::WorldProjectExportResult result;
                if (!store.exportPackage(args[1],
                        args.size() >= 4 ? args[3] : "", args[2], &result,
                        &error)) {
                    log("[WORLDPROJECT] export failed: " + error);
                    return;
                }
                event("world-project.exported", args[1],
                      {{"project", args[1]}, {"version", result.version},
                       {"directory", result.directory},
                       {"manifest_sha256", result.manifestSha256},
                       {"map_sha256", result.mapSha256}});
                log("[WORLDPROJECT] exported " + result.version.substr(0, 12) +
                    " to " + result.directory);
                return;
            }

            if (command == "import") {
                if (args.size() < 2) {
                    log("[WORLDPROJECT] import <dir> [new-id]");
                    return;
                }
                MimitaWorldProject::WorldProjectImportResult result;
                if (!store.importPackage(args[1],
                        args.size() >= 3 ? args[2] : "", &result, &error)) {
                    log("[WORLDPROJECT] import failed: " + error);
                    return;
                }
                if (!openProject(result.projectId, "", error)) {
                    log("[WORLDPROJECT] imported but open failed: " + error);
                    return;
                }
                event("world-project.imported", result.projectId,
                      {{"project", result.projectId}, {"version", result.version},
                       {"directory", result.directory}});
                log("[WORLDPROJECT] imported " + result.projectId + " @" +
                    result.version.substr(0, 12));
                return;
            }

            if (command == "drafts") {
                if (args.size() < 2) {
                    log("[WORLDPROJECT] drafts <id>");
                    return;
                }
                std::vector<MimitaWorldProject::WorldProjectDraft> drafts;
                if (!store.listDrafts(args[1], drafts, &error)) {
                    log("[WORLDPROJECT] drafts failed: " + error);
                    return;
                }
                for (const auto& draft : drafts) {
                    log("[WORLDPROJECTDRAFT] " + draft.draftId +
                        " author=" + (draft.authorAccountId.empty()
                                          ? std::string("guest")
                                          : draft.authorAccountId) +
                        " pending=" + std::to_string(draft.pendingOperations.size()));
                }
                return;
            }

            if (command == "recover") {
                if (args.size() < 3) {
                    log("[WORLDPROJECT] recover <id> <draft>");
                    return;
                }
                std::string version;
                if (!store.promoteDraft(args[1], args[2], "local", &version,
                                        &error)) {
                    log("[WORLDPROJECT] recover failed: " + error);
                    return;
                }
                if (!openProject(args[1], "", error)) {
                    log("[WORLDPROJECT] recovered but open failed: " + error);
                    return;
                }
                event("world-project.recovered", args[1],
                      {{"project", args[1]}, {"draft", args[2]},
                       {"version", version}});
                log("[WORLDPROJECT] recovered draft " + args[2] + " @" +
                    version.substr(0, 12));
                return;
            }

            if (command == "migrate") {
                std::vector<std::string> migrated;
                if (!store.migrateAllFormat1(migrated, &error)) {
                    log("[WORLDPROJECT] migrate failed: " + error);
                    return;
                }
                event("world-project.migrated", "world-project",
                      {{"count", migrated.size()}, {"root", store.root()}});
                log("[WORLDPROJECT] migrated " + std::to_string(migrated.size()) +
                    " format-1 project(s)");
                return;
            }

            log("[WORLDPROJECT] unknown command: " + command);
        }
    });
}

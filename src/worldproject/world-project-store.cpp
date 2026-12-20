// 2026-11-05
#include "worldproject/world-project-store.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <system_error>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "utils/json-comments.h"
#include "worldproject/world-project-sha256.h"

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace MimitaWorldProject {
namespace {

constexpr const char* kManifestName = "project.json";
constexpr const char* kLegacyManifestCopy = "project-format1.json";
constexpr const char* kWorkingDir = "working";
constexpr const char* kVersionsDir = "versions";
constexpr const char* kDraftsDir = "drafts";
constexpr const char* kBlobsDir = "blobs/sha256";

std::string timestampForName()
{
    const auto now = std::chrono::system_clock::now();
    const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(
        now.time_since_epoch()).count();
    return std::to_string(micros);
}

bool fail(std::string* error, const std::string& message)
{
    if (error) *error = message;
    return false;
}

json parseObject(const std::string& text, std::string* error)
{
    try {
        std::istringstream input(text);
        json value = parseJsonConfig(input);
        if (!value.is_object()) {
            if (error) *error = "JSON root must be an object";
            return json();
        }
        return value;
    } catch (const std::exception& e) {
        if (error) *error = std::string("invalid JSON: ") + e.what();
        return json();
    }
}

std::string canonicalJson(const json& value)
{
    return value.dump() + "\n";
}

bool writeAtomic(const fs::path& path, const std::string& bytes, std::string* error)
{
    std::error_code ec;
    if (!path.parent_path().empty())
        fs::create_directories(path.parent_path(), ec);
    if (ec)
        return fail(error, "cannot create directory: " + ec.message());

    const fs::path temp = path.parent_path() /
        (".write-" + timestampForName() + "-" + path.filename().string());
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.is_open())
            return fail(error, "cannot write temporary file: " + temp.string());
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out.good())
            return fail(error, "write failed: " + temp.string());
    }
    fs::remove(path, ec);
    ec.clear();
    fs::rename(temp, path, ec);
    if (ec) {
        std::error_code cleanup;
        fs::remove(temp, cleanup);
        return fail(error, "cannot replace file: " + ec.message());
    }
    return true;
}

bool readText(const fs::path& path, std::string& out, std::string* error)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
        return fail(error, "cannot read file: " + path.string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in.good() && !in.eof())
        return fail(error, "read failed: " + path.string());
    out = buffer.str();
    return true;
}

std::string dataRoot()
{
    if (const char* overrideRoot = std::getenv("MIMITA_WORLD_PROJECTS"))
        if (overrideRoot && *overrideRoot)
            return overrideRoot;
    if (const char* local = std::getenv("LOCALAPPDATA"))
        if (local && *local)
            return (fs::path(local) / "Mimita" / "WorldProjects").string();
    if (const char* roaming = std::getenv("APPDATA"))
        if (roaming && *roaming)
            return (fs::path(roaming) / "Mimita" / "WorldProjects").string();
    if (const char* home = std::getenv("HOME"))
        if (home && *home)
            return (fs::path(home) / ".local" / "share" / "Mimita" /
                    "WorldProjects").string();
    return (fs::current_path() / "WorldProjects").string();
}

json licenseToJson(const WorldProjectLicense& license)
{
    json dependencies = json::array();
    for (const auto& dep : license.dependencies) {
        dependencies.push_back({
            {"dependency_id", dep.dependencyId},
            {"license", dep.license},
            {"attribution", dep.attribution},
            {"source_version", dep.sourceVersion},
        });
    }
    return json{
        {"code_default", license.codeDefault},
        {"media_default", license.mediaDefault},
        {"status", license.status},
        {"dependency_licenses", dependencies},
    };
}

WorldProjectLicense licenseFromJson(const json& value)
{
    WorldProjectLicense license;
    if (!value.is_object()) return license;
    license.codeDefault = value.value("code_default", license.codeDefault);
    license.mediaDefault = value.value("media_default", license.mediaDefault);
    license.status = value.value("status", license.status);
    if (value.contains("dependency_licenses") && value["dependency_licenses"].is_array()) {
        for (const auto& item : value["dependency_licenses"]) {
            if (!item.is_object()) continue;
            WorldProjectDependencyLicense dep;
            dep.dependencyId = item.value("dependency_id", "");
            dep.license = item.value("license", "");
            dep.attribution = item.value("attribution", "");
            dep.sourceVersion = item.value("source_version", "");
            license.dependencies.push_back(std::move(dep));
        }
    }
    return license;
}

json dependencyToJson(const WorldProjectDependency& dep)
{
    return json{
        {"id", dep.id},
        {"kind", dep.kind},
        {"blob_sha256", dep.blobSha256},
        {"license", dep.license},
        {"attribution", dep.attribution},
        {"source_version", dep.sourceVersion},
    };
}

WorldProjectDependency dependencyFromJson(const json& item)
{
    WorldProjectDependency dep;
    if (!item.is_object()) return dep;
    dep.id = item.value("id", "");
    dep.kind = item.value("kind", "");
    dep.blobSha256 = item.value("blob_sha256", "");
    dep.license = item.value("license", "");
    dep.attribution = item.value("attribution", "");
    dep.sourceVersion = item.value("source_version", "");
    return dep;
}

json scriptToJson(const WorldProjectScriptDocument& script)
{
    return json{
        {"script_id", script.scriptId}, {"path", script.path},
        {"kind", script.kind}, {"context", script.context},
        {"api_version", script.apiVersion},
        {"capabilities", script.capabilities},
        {"byte_length", script.byteLength},
        {"source_sha256", script.sourceSha256},
    };
}

WorldProjectScriptDocument scriptFromJson(const json& item)
{
    WorldProjectScriptDocument script;
    if (!item.is_object()) return script;
    script.scriptId = item.value("script_id", "");
    script.path = item.value("path", "");
    script.kind = item.value("kind", "world");
    script.context = item.value("context", "server");
    script.apiVersion = item.value("api_version", "1");
    script.byteLength = item.value("byte_length", size_t(0));
    script.sourceSha256 = item.value("source_sha256", "");
    if (item.contains("capabilities") && item["capabilities"].is_array()) {
        for (const auto& capability : item["capabilities"])
            if (capability.is_string())
                script.capabilities.push_back(capability.get<std::string>());
    }
    return script;
}

bool validAsciiId(const std::string& value)
{
    if (value.empty() || value.size() > 64) return false;
    for (unsigned char c : value) {
        if (c >= 0x80 || !(std::isalnum(c) || c == '.' || c == '_' || c == '-'))
            return false;
    }
    return true;
}

bool validScriptPath(const std::string& value)
{
    if (value.empty() || value.front() == '/' || value.back() == '/' ||
        value.find('\\') != std::string::npos || value.size() < 5 ||
        value.substr(value.size() - 5) != ".luau")
        return false;
    size_t start = 0;
    while (start < value.size()) {
        const size_t end = value.find('/', start);
        const std::string part = value.substr(start,
            end == std::string::npos ? std::string::npos : end - start);
        if (part.empty() || part == "." || part == "..") return false;
        start = end == std::string::npos ? value.size() : end + 1;
    }
    const fs::path parsed(value);
    return !parsed.is_absolute() && parsed.generic_string() == value;
}

bool normalizeScripts(std::vector<WorldProjectScriptDocument>& scripts,
                      std::string* error)
{
    if (scripts.size() > kWorldProjectMaxScriptCount)
        return fail(error, "script count exceeds project limit");
    std::sort(scripts.begin(), scripts.end(), [](const auto& a, const auto& b) {
        return a.scriptId < b.scriptId;
    });
    std::set<std::string> ids;
    std::set<std::string> paths;
    size_t total = 0;
    for (auto& script : scripts) {
        if (!validAsciiId(script.scriptId) || !validScriptPath(script.path))
            return fail(error, "invalid script id or project-relative path");
        if (!ids.insert(script.scriptId).second || !paths.insert(script.path).second)
            return fail(error, "duplicate script id or path");
        if ((script.kind != "world" && script.kind != "editor_automation") ||
            (script.context != "server" && script.context != "client" &&
             script.context != "editor") ||
            (script.kind == "world" && script.context == "editor") ||
            (script.kind == "editor_automation" && script.context != "editor"))
            return fail(error, "invalid script kind/context pair");
        if (script.apiVersion.empty() || script.apiVersion.size() > 32)
            return fail(error, "invalid script API version");
        if (script.source.size() > kWorldProjectMaxScriptBytes)
            return fail(error, "script source exceeds 256 KiB");
        if (script.source.find('\0') != std::string::npos)
            return fail(error, "script source contains NUL");
        try {
            (void)json(script.source).dump();
        } catch (const std::exception&) {
            return fail(error, "script source is not valid UTF-8");
        }
        total += script.source.size();
        if (total > kWorldProjectMaxScriptsBytes)
            return fail(error, "aggregate script source exceeds 4 MiB");
        std::sort(script.capabilities.begin(), script.capabilities.end());
        script.capabilities.erase(std::unique(script.capabilities.begin(),
            script.capabilities.end()), script.capabilities.end());
        if (script.capabilities.size() > 64)
            return fail(error, "script capability count exceeds limit");
        for (const auto& capability : script.capabilities) {
            if (!validAsciiId(capability))
                return fail(error, "invalid script capability id");
        }
        script.byteLength = script.source.size();
        script.sourceSha256 = sha256Hex(script.source);
    }
    return true;
}

bool storeScriptBlobs(const fs::path& root,
                      const std::vector<WorldProjectScriptDocument>& scripts,
                      std::string* error)
{
    for (const auto& script : scripts) {
        const fs::path blob = root / kBlobsDir / script.sourceSha256;
        std::error_code ec;
        if (fs::exists(blob, ec)) {
            std::string existing;
            if (!readText(blob, existing, error)) return false;
            if (existing.size() != script.byteLength ||
                sha256Hex(existing) != script.sourceSha256)
                return fail(error, "existing script blob failed integrity check");
        } else if (!writeAtomic(blob, script.source, error)) {
            return false;
        }
    }
    return true;
}

bool loadScriptBlobs(const fs::path& root,
                     std::vector<WorldProjectScriptDocument>& scripts,
                     std::string* error)
{
    if (scripts.size() > kWorldProjectMaxScriptCount)
        return fail(error, "script count exceeds project limit");
    std::set<std::string> ids;
    std::set<std::string> paths;
    size_t total = 0;
    for (auto& script : scripts) {
        if (!validAsciiId(script.scriptId) || !validScriptPath(script.path) ||
            !ids.insert(script.scriptId).second || !paths.insert(script.path).second)
            return fail(error, "invalid or duplicate script manifest entry");
        if (script.sourceSha256.size() != 64 ||
            script.sourceSha256.find_first_not_of("0123456789abcdef") != std::string::npos)
            return fail(error, "invalid script source hash");
        if ((script.kind != "world" && script.kind != "editor_automation") ||
            (script.context != "server" && script.context != "client" &&
             script.context != "editor") ||
            (script.kind == "world" && script.context == "editor") ||
            (script.kind == "editor_automation" && script.context != "editor"))
            return fail(error, "invalid script kind/context pair");
        if (script.apiVersion.empty() || script.apiVersion.size() > 32)
            return fail(error, "invalid script API version");
        if (script.capabilities.size() > 64 ||
            !std::is_sorted(script.capabilities.begin(), script.capabilities.end()) ||
            std::adjacent_find(script.capabilities.begin(), script.capabilities.end()) !=
                script.capabilities.end())
            return fail(error, "script capabilities are not canonically normalized");
        for (const auto& capability : script.capabilities)
            if (!validAsciiId(capability))
                return fail(error, "invalid script capability id");
        const fs::path blob = root / kBlobsDir / script.sourceSha256;
        if (!readText(blob, script.source, error)) return false;
        if (script.source.size() != script.byteLength ||
            script.source.size() > kWorldProjectMaxScriptBytes ||
            sha256Hex(script.source) != script.sourceSha256)
            return fail(error, "script source blob failed integrity check");
        if (script.source.find('\0') != std::string::npos)
            return fail(error, "script source contains NUL");
        try {
            (void)json(script.source).dump();
        } catch (const std::exception&) {
            return fail(error, "script source is not valid UTF-8");
        }
        total += script.source.size();
        if (total > kWorldProjectMaxScriptsBytes)
            return fail(error, "aggregate script source exceeds 4 MiB");
    }
    if (!std::is_sorted(scripts.begin(), scripts.end(), [](const auto& a, const auto& b) {
            return a.scriptId < b.scriptId;
        }))
        return fail(error, "script manifest is not sorted by stable id");
    return true;
}

json scriptManifestJson(const std::vector<WorldProjectScriptDocument>& scripts)
{
    json out = json::array();
    for (const auto& script : scripts) out.push_back(scriptToJson(script));
    return out;
}

std::string scriptTreeHash(const std::string& mapHash,
                           const std::vector<WorldProjectDependency>& dependencies,
                           const std::vector<WorldProjectScriptDocument>& scripts)
{
    json deps = json::array();
    for (const auto& dependency : dependencies)
        deps.push_back(dependencyToJson(dependency));
    return sha256Hex(canonicalJson(json{
        {"schema", kScriptWorldProjectVersionSchema},
        {"map_sha256", mapHash},
        {"dependencies", deps},
        {"scripts", scriptManifestJson(scripts)},
    }));
}

json manifestToJson(const WorldProjectManifest& manifest)
{
    json parent = nullptr;
    if (manifest.parent.present) {
        parent = json{{"project_id", manifest.parent.projectId},
                      {"version", manifest.parent.version}};
    }
    return json{
        {"format", manifest.format},
        {"project_id", manifest.projectId},
        {"owner_account_id", manifest.ownerAccountId},
        {"title", manifest.title},
        {"visibility", manifest.visibility},
        {"license", licenseToJson(manifest.license)},
        {"parent", parent},
        {"head", manifest.head},
        {"created_utc", manifest.createdUtc},
        {"updated_utc", manifest.updatedUtc},
    };
}

WorldProjectManifest manifestFromJson(const json& root)
{
    WorldProjectManifest manifest;
    manifest.format = root.value("format", kLegacyWorldProjectFormat);
    manifest.projectId = root.value("project_id", "");
    manifest.ownerAccountId = root.value("owner_account_id", "");
    manifest.title = root.value("title", manifest.projectId);
    manifest.visibility = root.value("visibility", "public");
    if (root.contains("license"))
        manifest.license = licenseFromJson(root["license"]);
    if (root.contains("parent") && root["parent"].is_object()) {
        manifest.parent.present = true;
        manifest.parent.projectId = root["parent"].value("project_id", "");
        manifest.parent.version = root["parent"].value("version", "");
    }
    manifest.head = root.value("head", "");
    manifest.createdUtc = root.value("created_utc", "");
    manifest.updatedUtc = root.value("updated_utc", "");
    return manifest;
}

json versionToJson(const WorldProjectVersion& version)
{
    json deps = json::array();
    for (const auto& dep : version.dependencies)
        deps.push_back(dependencyToJson(dep));
    json value = json{
        {"version", version.version},
        {"parent", version.parent},
        {"map_sha256", version.mapSha256},
        {"tree_sha256", version.treeSha256},
        {"created_utc", version.createdUtc},
        {"author_account_id", version.authorAccountId},
        {"map_format", version.mapFormat},
        {"generator_version", version.generatorVersion},
        {"dependencies", deps},
    };
    if (version.versionSchema != kWorldProjectVersionSchema)
        value["version_schema"] = version.versionSchema;
    if (!version.scripts.empty())
        value["scripts"] = scriptManifestJson(version.scripts);
    return value;
}

WorldProjectVersion versionFromJson(const json& root)
{
    WorldProjectVersion version;
    version.versionSchema = root.value("version_schema", kWorldProjectVersionSchema);
    version.version = root.value("version", "");
    if (root.contains("parent") && root["parent"].is_string())
        version.parent = root["parent"].get<std::string>();
    version.mapSha256 = root.value("map_sha256", "");
    version.treeSha256 = root.value("tree_sha256", "");
    version.createdUtc = root.value("created_utc", "");
    version.authorAccountId = root.value("author_account_id", "");
    version.mapFormat = root.value("map_format", kWorldProjectFormat);
    version.generatorVersion = root.value("generator_version", "1");
    if (root.contains("dependencies") && root["dependencies"].is_array()) {
        for (const auto& item : root["dependencies"])
            version.dependencies.push_back(dependencyFromJson(item));
    }
    if (root.contains("scripts") && root["scripts"].is_array()) {
        for (const auto& item : root["scripts"])
            version.scripts.push_back(scriptFromJson(item));
    }
    return version;
}

json draftToJson(const WorldProjectDraft& draft)
{
    json value = json{
        {"draft_id", draft.draftId},
        {"project_id", draft.projectId},
        {"session_id", draft.sessionId},
        {"author_account_id", draft.authorAccountId},
        {"base_version", draft.baseVersion},
        {"state_json", draft.stateJson},
        {"created_utc", draft.createdUtc},
        {"pending_operations", draft.pendingOperations},
    };
    if (!draft.scripts.empty()) value["scripts"] = scriptManifestJson(draft.scripts);
    return value;
}

WorldProjectDraft draftFromJson(const json& root)
{
    WorldProjectDraft draft;
    draft.draftId = root.value("draft_id", "");
    draft.projectId = root.value("project_id", "");
    draft.sessionId = root.value("session_id", "");
    draft.authorAccountId = root.value("author_account_id", "");
    draft.baseVersion = root.value("base_version", "");
    draft.stateJson = root.value("state_json", "");
    draft.createdUtc = root.value("created_utc", "");
    if (root.contains("pending_operations") && root["pending_operations"].is_array()) {
        for (const auto& item : root["pending_operations"])
            if (item.is_string())
                draft.pendingOperations.push_back(item.get<std::string>());
    }
    if (root.contains("scripts") && root["scripts"].is_array()) {
        for (const auto& item : root["scripts"])
            draft.scripts.push_back(scriptFromJson(item));
    }
    return draft;
}

bool safeRelativePath(const std::string& value, fs::path& out)
{
    if (value.empty()) return false;
    const fs::path path(value);
    if (path.is_absolute()) return false;
    for (const auto& part : path) {
        if (part == "..") return false;
    }
    out = path;
    return true;
}

} // namespace

WorldProjectStore& WorldProjectStore::instance()
{
    static WorldProjectStore store;
    return store;
}

std::string WorldProjectStore::root() const
{
    if (!mRootOverride.empty()) return mRootOverride;
    return dataRoot();
}

std::string WorldProjectStore::utcNow()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &seconds);
#else
    gmtime_r(&seconds, &utc);
#endif
    char buffer[40] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

bool WorldProjectStore::validProjectId(const std::string& projectId)
{
    if (projectId.empty() || projectId.size() > 64) return false;
    if (!std::isalnum(static_cast<unsigned char>(projectId.front()))) return false;
    for (char c : projectId) {
        const bool okay = std::isalnum(static_cast<unsigned char>(c)) ||
                          c == '.' || c == '_' || c == '-';
        if (!okay) return false;
    }
    return true;
}

bool WorldProjectStore::readManifest(const std::string& projectId,
                                     WorldProjectManifest& out,
                                     std::string* error)
{
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    const fs::path path = fs::path(root()) / projectId / kManifestName;
    std::string text;
    if (!readText(path, text, error))
        return false;
    const json rootJson = parseObject(text, error);
    if (rootJson.is_null()) return false;
    try {
        out = manifestFromJson(rootJson);
    } catch (const json::exception& e) {
        return fail(error, "invalid manifest " + path.string() + ": " + e.what());
    }
    if (out.projectId != projectId)
        return fail(error, "manifest project_id does not match directory");
    if (out.format != kWorldProjectFormat &&
        out.format != kLegacyWorldProjectFormat)
        return fail(error, "unsupported project format");
    return true;
}

bool WorldProjectStore::writeManifest(const WorldProjectManifest& manifest,
                                      std::string* error)
{
    if (!validProjectId(manifest.projectId))
        return fail(error, "invalid project id");
    const fs::path path = fs::path(root()) / manifest.projectId / kManifestName;
    return writeAtomic(path, canonicalJson(manifestToJson(manifest)), error);
}

bool WorldProjectStore::ensureFormat2Impl(const std::string& projectId,
                                          WorldProjectManifest& out,
                                          std::string* error)
{
    if (!readManifest(projectId, out, error))
        return false;
    if (out.format == kWorldProjectFormat)
        return true;

    const fs::path directory = fs::path(root()) / projectId;
    const fs::path legacy = directory / kLegacyManifestCopy;
    std::error_code ec;
    if (!fs::exists(legacy, ec)) {
        if (!fs::copy_file(directory / kManifestName, legacy,
                           fs::copy_options::none, ec))
            return fail(error, "cannot preserve format-1 manifest: " + ec.message());
    }

    WorldProjectManifest migrated = out;
    migrated.format = kWorldProjectFormat;
    migrated.updatedUtc = utcNow();
    if (migrated.head.empty()) {
        const fs::path versions = directory / kVersionsDir;
        if (fs::is_directory(versions, ec)) {
            for (const auto& entry : fs::directory_iterator(versions, ec)) {
                if (ec) break;
                if (entry.is_directory()) {
                    migrated.head = entry.path().filename().string();
                    break;
                }
            }
        }
    }
    if (migrated.createdUtc.empty()) migrated.createdUtc = migrated.updatedUtc;
    out = migrated;
    return writeManifest(out, error);
}

bool WorldProjectStore::createFromMap(const std::string& projectId,
                                      const std::string& ownerAccountId,
                                      const std::string& title,
                                      const std::string& visibility,
                                      const std::string& mapJson,
                                      std::string* error)
{
    if (!validProjectId(projectId))
        return fail(error, "project id must be 1-64 letters, digits, '.', '_' or '-'");
    const fs::path directory = fs::path(root()) / projectId;
    std::error_code ec;
    if (fs::exists(directory, ec))
        return fail(error, "project already exists: " + projectId);

    const json map = parseObject(mapJson, error);
    if (map.is_null()) return false;

    fs::create_directories(directory / kWorkingDir, ec);
    if (ec)
        return fail(error, "cannot create project directory: " + ec.message());

    WorldProjectManifest manifest;
    manifest.format = kWorldProjectFormat;
    manifest.projectId = projectId;
    manifest.ownerAccountId = ownerAccountId;
    manifest.title = title.empty() ? projectId : title;
    manifest.visibility = visibility == "private" ? "private" : "public";
    manifest.createdUtc = utcNow();
    manifest.updatedUtc = manifest.createdUtc;

    if (!writeAtomic(directory / kWorkingDir / "map.json", canonicalJson(map), error))
        return false;
    if (!writeManifest(manifest, error))
        return false;
    return saveVersion(projectId, ownerAccountId, canonicalJson(map), title,
                       nullptr, error);
}

bool WorldProjectStore::saveVersion(const std::string& projectId,
                                    const std::string& authorAccountId,
                                    const std::string& mapJson,
                                    const std::string& title,
                                    std::string* outVersion,
                                    std::string* error)
{
    WorldProjectManifest manifest;
    if (!ensureFormat2Impl(projectId, manifest, error))
        return false;

    const json map = parseObject(mapJson, error);
    if (map.is_null()) return false;
    const std::string canonical = canonicalJson(map);
    const std::string mapHash = sha256Hex(canonical);
    std::vector<WorldProjectScriptDocument> scripts;
    if (!readWorkingScripts(projectId, scripts, error)) return false;
    if (!normalizeScripts(scripts, error)) return false;
    if (!storeScriptBlobs(root(), scripts, error)) return false;
    const int versionSchema = scripts.empty()
        ? kWorldProjectVersionSchema : kScriptWorldProjectVersionSchema;
    const std::string hash = scripts.empty()
        ? mapHash : scriptTreeHash(mapHash, {}, scripts);
    const fs::path directory = fs::path(root()) / projectId;
    const fs::path versionDir = directory / kVersionsDir / hash;
    const fs::path mapPath = versionDir / "map.json";
    const fs::path versionPath = versionDir / "version.json";

    std::error_code ec;
    fs::create_directories(versionDir, ec);
    if (ec)
        return fail(error, "cannot create version directory: " + ec.message());

    if (fs::exists(mapPath, ec)) {
        std::string existing;
        if (!readText(mapPath, existing, error))
            return false;
        if (sha256Hex(existing) != mapHash)
            return fail(error, "immutable version content hash mismatch");
    } else if (!writeAtomic(mapPath, canonical, error)) {
        return false;
    }

    if (!fs::exists(versionPath, ec)) {
        WorldProjectVersion version;
        version.versionSchema = versionSchema;
        version.version = hash;
        version.parent = manifest.head;
        version.mapSha256 = mapHash;
        version.treeSha256 = scripts.empty()
            ? sha256Hex(canonicalJson(json{
                {"map_sha256", mapHash},
                {"dependencies", json::array()},
            }))
            : hash;
        version.createdUtc = utcNow();
        version.authorAccountId = authorAccountId;
        version.mapFormat = kWorldProjectFormat;
        version.scripts = scripts;
        if (!writeAtomic(versionPath, canonicalJson(versionToJson(version)), error))
            return false;
    }

    std::string verifiedMap;
    std::vector<WorldProjectScriptDocument> verifiedScripts;
    WorldProjectVersion verifiedVersion;
    if (!readVersion(projectId, hash, verifiedMap, &verifiedVersion, error,
                     &verifiedScripts))
        return false;
    if (verifiedMap != canonical || verifiedVersion.versionSchema != versionSchema ||
        verifiedScripts.size() != scripts.size())
        return fail(error, "staged version failed content verification");

    if (!title.empty()) manifest.title = title;
    manifest.format = kWorldProjectFormat;
    manifest.head = hash;
    manifest.updatedUtc = utcNow();
    if (!writeManifest(manifest, error))
        return false;

    if (outVersion) *outVersion = hash;
    return true;
}

bool WorldProjectStore::readVersion(const std::string& projectId,
                                    const std::string& version,
                                    std::string& outMapJson,
                                    WorldProjectVersion* outVersion,
                                    std::string* error,
                                    std::vector<WorldProjectScriptDocument>* outScripts)
{
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    if (version.size() != 64 ||
        version.find_first_not_of("0123456789abcdef") != std::string::npos)
        return fail(error, "invalid version hash");

    const fs::path versionDir = fs::path(root()) / projectId / kVersionsDir / version;
    std::string mapText;
    if (!readText(versionDir / "map.json", mapText, error))
        return false;
    const std::string actual = sha256Hex(mapText);

    WorldProjectVersion parsed;
    parsed.version = version;
    parsed.mapSha256 = actual;
    const fs::path versionPath = versionDir / "version.json";
    std::error_code ec;
    if (fs::exists(versionPath, ec)) {
        std::string versionText;
        if (!readText(versionPath, versionText, error))
            return false;
        const json versionJson = parseObject(versionText, error);
        if (versionJson.is_null()) return false;
        parsed = versionFromJson(versionJson);
        if (!parsed.version.empty() && parsed.version != version)
            return fail(error, "version metadata does not match its directory");
        if (!parsed.mapSha256.empty() && parsed.mapSha256 != actual)
            return fail(error, "version metadata map hash mismatch");
        parsed.version = version;
        parsed.mapSha256 = actual;
        if (parsed.versionSchema == kWorldProjectVersionSchema) {
            if (actual != version)
                return fail(error, "schema-2 version id does not match map hash");
            if (!parsed.scripts.empty())
                return fail(error, "schema-2 version cannot contain scripts");
            if (parsed.treeSha256.empty())
                parsed.treeSha256 = sha256Hex(canonicalJson(json{
                    {"map_sha256", actual},
                    {"dependencies", json::array()},
                }));
        } else if (parsed.versionSchema == kScriptWorldProjectVersionSchema) {
            if (parsed.scripts.empty())
                return fail(error, "schema-3 version has no script documents");
            if (!loadScriptBlobs(root(), parsed.scripts, error)) return false;
            const std::string expectedTree = scriptTreeHash(
                actual, parsed.dependencies, parsed.scripts);
            if (version != expectedTree || parsed.treeSha256 != expectedTree)
                return fail(error, "schema-3 tree hash mismatch");
        } else {
            return fail(error, "unsupported project version schema");
        }
        if (parsed.treeSha256.empty())
            parsed.treeSha256 = sha256Hex(canonicalJson(json{
                {"map_sha256", actual},
                {"dependencies", json::array()},
            }));
    } else if (actual != version) {
        return fail(error, "version content hash mismatch");
    }

    outMapJson = mapText;
    if (outVersion) *outVersion = parsed;
    if (outScripts) *outScripts = parsed.scripts;
    return true;
}

bool WorldProjectStore::checkout(const std::string& projectId,
                                 const std::string& version,
                                 std::string* error)
{
    std::string mapJson;
    std::vector<WorldProjectScriptDocument> scripts;
    if (!readVersion(projectId, version, mapJson, nullptr, error, &scripts))
        return false;
    if (!writeWorking(projectId, mapJson, error))
        return false;
    if (!writeWorkingScripts(projectId, scripts, error))
        return false;
    WorldProjectManifest manifest;
    if (!ensureFormat2Impl(projectId, manifest, error))
        return false;
    manifest.head = version;
    manifest.updatedUtc = utcNow();
    return writeManifest(manifest, error);
}

bool WorldProjectStore::readWorking(const std::string& projectId,
                                    std::string& outMapJson,
                                    std::string* error)
{
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    return readText(fs::path(root()) / projectId / kWorkingDir / "map.json",
                    outMapJson, error);
}

bool WorldProjectStore::writeWorking(const std::string& projectId,
                                     const std::string& mapJson,
                                     std::string* error)
{
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    const json map = parseObject(mapJson, error);
    if (map.is_null()) return false;
    return writeAtomic(fs::path(root()) / projectId / kWorkingDir / "map.json",
                       canonicalJson(map), error);
}

bool WorldProjectStore::readWorkingScripts(
    const std::string& projectId,
    std::vector<WorldProjectScriptDocument>& out,
    std::string* error)
{
    out.clear();
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    const fs::path path = fs::path(root()) / projectId / kWorkingDir / "scripts.json";
    std::error_code ec;
    if (!fs::exists(path, ec)) return true;
    std::string text;
    if (!readText(path, text, error)) return false;
    const json manifest = parseObject(text, error);
    if (manifest.is_null()) return false;
    if (manifest.value("format", 0) != 1 || !manifest.contains("scripts") ||
        !manifest["scripts"].is_array())
        return fail(error, "unsupported working script manifest");
    for (const auto& item : manifest["scripts"])
        out.push_back(scriptFromJson(item));
    if (!loadScriptBlobs(root(), out, error)) {
        out.clear();
        return false;
    }
    return true;
}

bool WorldProjectStore::writeWorkingScripts(
    const std::string& projectId,
    const std::vector<WorldProjectScriptDocument>& scripts,
    std::string* error)
{
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    std::vector<WorldProjectScriptDocument> normalized = scripts;
    if (!normalizeScripts(normalized, error)) return false;
    const fs::path projectRoot = fs::path(root());
    if (!storeScriptBlobs(projectRoot, normalized, error)) return false;
    // Readable working documents share the one store writer. The blob store and
    // scripts.json stay canonical; these files are the external-editor surface.
    const fs::path readableDir = projectRoot / projectId / kWorkingDir / "scripts";
    std::error_code ec;
    fs::create_directories(readableDir, ec);
    std::unordered_set<std::string> readableNames;
    for (const auto& document : normalized)
    {
        const std::string name = fs::path(document.path).filename().string();
        if (name.empty()) continue;
        readableNames.insert(name);
        if (!writeAtomic(readableDir / name, document.source, error))
            return false;
    }
    for (const auto& entry : fs::directory_iterator(readableDir, ec))
    {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".luau") continue;
        if (readableNames.count(entry.path().filename().string())) continue;
        fs::remove(entry.path(), ec);
    }
    const json manifest = {
        {"format", 1},
        {"scripts", scriptManifestJson(normalized)},
    };
    return writeAtomic(projectRoot / projectId / kWorkingDir / "scripts.json",
                       canonicalJson(manifest), error);
}

std::string WorldProjectStore::workingTreeHash(const std::string& projectId,
                                               std::string* error)
{
    std::string mapText;
    if (!readWorking(projectId, mapText, error)) return {};
    std::vector<WorldProjectScriptDocument> scripts;
    if (!readWorkingScripts(projectId, scripts, error)) return {};
    const std::string mapHash = sha256Hex(mapText);
    return scripts.empty() ? mapHash : scriptTreeHash(mapHash, {}, scripts);
}

bool WorldProjectStore::listProjects(std::vector<WorldProjectSummary>& out,
                                     std::string* error)
{
    out.clear();
    if (error) error->clear();
    const fs::path directory = fs::path(root());
    std::error_code ec;
    if (!fs::is_directory(directory, ec))
        return true;
    // Snapshot directory names first; iterating directory_entry objects while
    // another process/test creates or removes sibling projects can invalidate
    // the iterator and surface a transient ENOENT. Retry the snapshot instead
    // of failing the entire creations browser.
    std::vector<std::string> names;
    for (int attempt = 0; attempt < 4; ++attempt) {
        names.clear();
        ec.clear();
        bool transient = false;
        fs::directory_iterator end;
        for (auto it = fs::directory_iterator(directory, ec);
             !ec && it != end; it.increment(ec)) {
            names.push_back(it->path().filename().string());
        }
        if (ec) {
            if (ec == std::errc::no_such_file_or_directory) {
                transient = true;
                ec.clear();
            } else {
                return fail(error, ec.message());
            }
        }
        if (!transient) break;
    }
    for (const std::string& name : names) {
        const fs::path entryPath = directory / name;
        std::error_code entryEc;
        if (!fs::is_directory(entryPath, entryEc)) {
            if (entryEc == std::errc::no_such_file_or_directory) continue;
            continue;
        }
        WorldProjectManifest manifest;
        std::string localError;
        if (!readManifest(name, manifest, &localError)) {
            std::error_code manifestEc;
            if (error && error->empty() && fs::is_regular_file(entryPath / kManifestName, manifestEc))
                *error = localError;
            continue;
        }
        WorldProjectSummary summary;
        summary.manifest = manifest;
        summary.directory = entryPath.string();
        const fs::path versions = entryPath / kVersionsDir;
        std::error_code versionsEc;
        if (fs::is_directory(versions, versionsEc)) {
            fs::directory_iterator vend;
            for (auto vit = fs::directory_iterator(versions, versionsEc);
                 !versionsEc && vit != vend; vit.increment(versionsEc)) {
                std::error_code isDirEc;
                if (vit->is_directory(isDirEc)) ++summary.versionCount;
            }
        }
        out.push_back(std::move(summary));
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.manifest.projectId < b.manifest.projectId;
    });
    return true;
}

bool WorldProjectStore::listVersions(const std::string& projectId,
                                     std::vector<WorldProjectVersion>& out,
                                     std::string* error)
{
    out.clear();
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    const fs::path versions = fs::path(root()) / projectId / kVersionsDir;
    std::error_code ec;
    if (!fs::is_directory(versions, ec))
        return true;
    for (const auto& entry : fs::directory_iterator(versions, ec)) {
        if (ec) return fail(error, ec.message());
        if (!entry.is_directory()) continue;
        std::string mapJson;
        WorldProjectVersion version;
        std::string localError;
        if (!readVersion(projectId, entry.path().filename().string(), mapJson,
                         &version, &localError))
            continue;
        out.push_back(std::move(version));
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.createdUtc < b.createdUtc;
    });
    return true;
}

bool WorldProjectStore::fork(const std::string& sourceProjectId,
                             const std::string& sourceVersion,
                             const std::string& newProjectId,
                             const std::string& ownerAccountId,
                             const std::string& title,
                             const std::string& visibility,
                             std::string* error)
{
    if (!validProjectId(newProjectId))
        return fail(error, "invalid fork project id");
    const fs::path target = fs::path(root()) / newProjectId;
    std::error_code ec;
    if (fs::exists(target, ec))
        return fail(error, "fork project already exists: " + newProjectId);

    WorldProjectManifest source;
    if (!ensureFormat2Impl(sourceProjectId, source, error))
        return false;
    const std::string version = sourceVersion.empty() ? source.head : sourceVersion;
    if (version.empty())
        return fail(error, "source project has no saved version");

    std::string mapJson;
    WorldProjectVersion sourceVersionData;
    std::vector<WorldProjectScriptDocument> scripts;
    if (!readVersion(sourceProjectId, version, mapJson, &sourceVersionData, error,
                     &scripts))
        return false;

    const fs::path sourceDir = fs::path(root()) / sourceProjectId / kVersionsDir / version;
    const fs::path targetVersionDir = target / kVersionsDir / version;
    fs::create_directories(targetVersionDir.parent_path(), ec);
    if (ec)
        return fail(error, "cannot create fork directory: " + ec.message());
    fs::copy(sourceDir, targetVersionDir,
             fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    if (ec)
        return fail(error, "cannot copy fork version: " + ec.message());

    WorldProjectManifest manifest;
    manifest.format = kWorldProjectFormat;
    manifest.projectId = newProjectId;
    manifest.ownerAccountId = ownerAccountId;
    manifest.title = title.empty() ? newProjectId : title;
    manifest.visibility = visibility == "private" ? "private" : "public";
    manifest.license = source.license;
    manifest.parent.present = true;
    manifest.parent.projectId = sourceProjectId;
    manifest.parent.version = version;
    manifest.head = version;
    manifest.createdUtc = utcNow();
    manifest.updatedUtc = manifest.createdUtc;

    if (!writeWorking(newProjectId, mapJson, error))
        return false;
    if (!writeWorkingScripts(newProjectId, scripts, error))
        return false;
    return writeManifest(manifest, error);
}

bool WorldProjectStore::exportPackage(const std::string& projectId,
                                      const std::string& version,
                                      const std::string& destination,
                                      WorldProjectExportResult* result,
                                      std::string* error)
{
    WorldProjectManifest manifest;
    if (!ensureFormat2Impl(projectId, manifest, error))
        return false;
    const std::string selected = version.empty() ? manifest.head : version;
    std::string mapJson;
    WorldProjectVersion versionData;
    if (!readVersion(projectId, selected, mapJson, &versionData, error))
        return false;

    const fs::path target(destination);
    std::error_code ec;
    fs::create_directories(target / kVersionsDir / selected, ec);
    if (ec)
        return fail(error, "cannot create export directory: " + ec.message());

    const fs::path mapPath = target / kVersionsDir / selected / "map.json";
    const fs::path versionPath = target / kVersionsDir / selected / "version.json";
    if (!writeAtomic(mapPath, mapJson, error)) return false;
    if (!writeAtomic(versionPath, canonicalJson(versionToJson(versionData)), error))
        return false;

    json files = json::array();
    files.push_back({{"path", (fs::path(kVersionsDir) / selected / "map.json").generic_string()},
                     {"sha256", sha256Hex(mapJson)}});
    files.push_back({{"path", (fs::path(kVersionsDir) / selected / "version.json").generic_string()},
                     {"sha256", sha256File(versionPath.string())}});

    json dependencies = json::array();
    size_t blobCount = 0;
    std::set<std::string> includedBlobs;
    for (const auto& dep : versionData.dependencies) {
        json dependency = dependencyToJson(dep);
        bool included = false;
        if (!dep.blobSha256.empty()) {
            const fs::path blobSource = fs::path(root()) / kBlobsDir / dep.blobSha256;
            if (fs::exists(blobSource, ec)) {
                const fs::path blobTarget = target / kBlobsDir / dep.blobSha256;
                fs::create_directories(blobTarget.parent_path(), ec);
                if (!ec) {
                    fs::copy_file(blobSource, blobTarget,
                                  fs::copy_options::overwrite_existing, ec);
                    if (!ec) {
                        included = true;
                        includedBlobs.insert(dep.blobSha256);
                        ++blobCount;
                        files.push_back({
                            {"path", (fs::path(kBlobsDir) / dep.blobSha256).generic_string()},
                            {"sha256", sha256File(blobTarget.string())},
                        });
                    }
                }
            }
        }
        dependency["included"] = included;
        dependencies.push_back(std::move(dependency));
    }

    for (const auto& script : versionData.scripts) {
        if (!includedBlobs.insert(script.sourceSha256).second) continue;
        const fs::path blobSource = fs::path(root()) / kBlobsDir /
                                    script.sourceSha256;
        const fs::path blobTarget = target / kBlobsDir / script.sourceSha256;
        fs::create_directories(blobTarget.parent_path(), ec);
        if (ec) return fail(error, "cannot create script blob export directory: " + ec.message());
        fs::copy_file(blobSource, blobTarget,
                      fs::copy_options::overwrite_existing, ec);
        if (ec) return fail(error, "cannot export script source blob: " + ec.message());
        if (sha256File(blobTarget.string()) != script.sourceSha256)
            return fail(error, "exported script source blob failed integrity check");
        ++blobCount;
        files.push_back({
            {"path", (fs::path(kBlobsDir) / script.sourceSha256).generic_string()},
            {"sha256", script.sourceSha256},
        });
    }

    const json package = json{
        {"format", kWorldProjectFormat},
        {"project_id", projectId},
        {"version", selected},
        {"manifest", manifestToJson(manifest)},
        {"version_metadata", versionToJson(versionData)},
        {"files", files},
        {"dependencies", dependencies},
        {"attribution", json{{"creator", manifest.ownerAccountId},
                              {"license", licenseToJson(manifest.license)}}},
        {"exported_utc", utcNow()},
    };
    if (!writeAtomic(target / "package.json", canonicalJson(package), error))
        return false;

    if (result) {
        result->directory = target.string();
        result->version = selected;
        result->manifestSha256 = sha256Hex(canonicalJson(package));
        result->mapSha256 = sha256Hex(mapJson);
        result->blobCount = blobCount;
    }
    return true;
}

bool WorldProjectStore::importPackage(const std::string& sourceDirectory,
                                      const std::string& projectIdOverride,
                                      WorldProjectImportResult* result,
                                      std::string* error)
{
    const fs::path source(sourceDirectory);
    std::string packageText;
    if (!readText(source / "package.json", packageText, error))
        return false;
    const json package = parseObject(packageText, error);
    if (package.is_null()) return false;
    if (!package.contains("manifest") || !package["manifest"].is_object())
        return fail(error, "package has no manifest");

    WorldProjectManifest manifest = manifestFromJson(package["manifest"]);
    const std::string projectId = projectIdOverride.empty()
        ? manifest.projectId : projectIdOverride;
    if (!validProjectId(projectId))
        return fail(error, "invalid package project id");
    const fs::path target = fs::path(root()) / projectId;
    std::error_code ec;
    if (fs::exists(target, ec))
        return fail(error, "project already exists: " + projectId);

    if (package.contains("files") && package["files"].is_array()) {
        for (const auto& item : package["files"]) {
            if (!item.is_object()) continue;
            fs::path relative;
            if (!safeRelativePath(item.value("path", ""), relative))
                return fail(error, "package contains an unsafe path");
            const std::string expected = item.value("sha256", "");
            const fs::path sourceFile = source / relative;
            std::string localError;
            const std::string actual = sha256File(sourceFile.string(), &localError);
            if (actual.empty() || actual != expected)
                return fail(error, "package file hash mismatch: " + relative.string());
        }
    }

    const std::string version = package.value("version", "");
    if (version.empty())
        return fail(error, "package has no version");
    const fs::path sourceVersion = source / kVersionsDir / version;
    const fs::path targetVersion = target / kVersionsDir / version;
    fs::create_directories(targetVersion, ec);
    if (ec)
        return fail(error, "cannot create import directory: " + ec.message());
    fs::copy(sourceVersion, targetVersion,
             fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    if (ec)
        return fail(error, "cannot copy package version: " + ec.message());

    const fs::path sourceBlobs = source / kBlobsDir;
    if (fs::is_directory(sourceBlobs, ec)) {
        const fs::path targetBlobs = fs::path(root()) / kBlobsDir;
        fs::create_directories(targetBlobs, ec);
        if (ec)
            return fail(error, "cannot create shared blob directory: " + ec.message());
        fs::copy(sourceBlobs, targetBlobs,
                 fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        if (ec)
            return fail(error, "cannot import script blobs: " + ec.message());
    }

    manifest.format = kWorldProjectFormat;
    manifest.projectId = projectId;
    manifest.head = version;
    manifest.updatedUtc = utcNow();
    if (manifest.createdUtc.empty()) manifest.createdUtc = manifest.updatedUtc;
    if (!writeManifest(manifest, error))
        return false;

    std::string mapJson;
    std::vector<WorldProjectScriptDocument> scripts;
    if (!readVersion(projectId, version, mapJson, nullptr, error, &scripts))
        return false;
    if (!writeWorking(projectId, mapJson, error) ||
        !writeWorkingScripts(projectId, scripts, error))
        return false;

    if (result) {
        result->projectId = projectId;
        result->version = version;
        result->directory = target.string();
    }
    return true;
}

bool WorldProjectStore::writeDraft(const WorldProjectDraft& draft,
                                   std::string* error)
{
    if (!validProjectId(draft.projectId))
        return fail(error, "invalid draft project id");
    if (!validProjectId(draft.draftId))
        return fail(error, "invalid draft id");
    WorldProjectDraft copy = draft;
    if (copy.createdUtc.empty()) copy.createdUtc = utcNow();
    if (!normalizeScripts(copy.scripts, error) ||
        !storeScriptBlobs(fs::path(root()), copy.scripts, error))
        return false;
    const fs::path path = fs::path(root()) / draft.projectId / kDraftsDir /
                          (draft.draftId + ".json");
    return writeAtomic(path, canonicalJson(draftToJson(copy)), error);
}

bool WorldProjectStore::readDraft(const std::string& projectId,
                                  const std::string& draftId,
                                  WorldProjectDraft& out,
                                  std::string* error)
{
    if (!validProjectId(projectId) || !validProjectId(draftId))
        return fail(error, "invalid draft identity");
    const fs::path path = fs::path(root()) / projectId / kDraftsDir /
                          (draftId + ".json");
    std::string text;
    if (!readText(path, text, error))
        return false;
    const json rootJson = parseObject(text, error);
    if (rootJson.is_null()) return false;
    out = draftFromJson(rootJson);
    if (!loadScriptBlobs(root(), out.scripts, error)) {
        out = {};
        return false;
    }
    return true;
}

bool WorldProjectStore::listDrafts(const std::string& projectId,
                                   std::vector<WorldProjectDraft>& out,
                                   std::string* error)
{
    out.clear();
    if (!validProjectId(projectId))
        return fail(error, "invalid project id");
    const fs::path directory = fs::path(root()) / projectId / kDraftsDir;
    std::error_code ec;
    if (!fs::is_directory(directory, ec))
        return true;
    for (const auto& entry : fs::directory_iterator(directory, ec)) {
        if (ec) return fail(error, ec.message());
        if (!entry.is_regular_file() || entry.path().extension() != ".json")
            continue;
        WorldProjectDraft draft;
        std::string localError;
        if (readDraft(projectId, entry.path().stem().string(), draft, &localError))
            out.push_back(std::move(draft));
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.createdUtc < b.createdUtc;
    });
    return true;
}

bool WorldProjectStore::promoteDraft(const std::string& projectId,
                                     const std::string& draftId,
                                     const std::string& authorAccountId,
                                     std::string* outVersion,
                                     std::string* error)
{
    WorldProjectDraft draft;
    if (!readDraft(projectId, draftId, draft, error))
        return false;
    if (!writeWorking(projectId, draft.stateJson, error) ||
        !writeWorkingScripts(projectId, draft.scripts, error))
        return false;
    return saveVersion(projectId, authorAccountId, draft.stateJson, "",
                       outVersion, error);
}

bool WorldProjectStore::migrateFormat1(const std::string& projectId,
                                       std::string* error)
{
    WorldProjectManifest ignored;
    return ensureFormat2Impl(projectId, ignored, error);
}

bool WorldProjectStore::migrateAllFormat1(std::vector<std::string>& migrated,
                                          std::string* error)
{
    migrated.clear();
    const fs::path directory = fs::path(root());
    std::error_code ec;
    if (!fs::is_directory(directory, ec))
        return true;
    for (const auto& entry : fs::directory_iterator(directory, ec)) {
        if (ec) return fail(error, ec.message());
        if (!entry.is_directory()) continue;
        WorldProjectManifest manifest;
        std::string localError;
        if (!readManifest(entry.path().filename().string(), manifest, &localError))
            continue;
        if (manifest.format == kLegacyWorldProjectFormat) {
            if (!migrateFormat1(manifest.projectId, &localError)) {
                if (error) *error = localError;
                return false;
            }
            migrated.push_back(manifest.projectId);
        }
    }
    return true;
}

} // namespace MimitaWorldProject

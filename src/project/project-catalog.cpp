#include "project/project-catalog.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

#include "config/runtime-paths.h"
#include "creative/creative-kernel.h"
#include "debug/structured-log.h"
#include "worldproject/world-project-store.h"

namespace MimitaProjectCatalog {
namespace {
namespace fs = std::filesystem;

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string fileMtimeUtc(const fs::path& path)
{
    std::error_code ec;
    const auto ft = fs::last_write_time(path, ec);
    if (ec) return "";
    // Convert file clock to system clock without locale-dependent formatting.
    const auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        ft - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    const std::time_t t = std::chrono::system_clock::to_time_t(sctp);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

std::string legacyVideoRoot()
{
    const fs::path creative = MimitaPaths::creativeProjectsRoot();
    const fs::path repo = creative.parent_path();
    if (lower(creative.filename().string()) == "creative-projects") {
        std::error_code ec;
        if (fs::is_directory(repo / "replays", ec))
            return (repo / "replays" / "video-projects").string();
    }
    return "replays/video-projects";
}

std::string normalizedKind(const std::string& raw)
{
    const std::string k = lower(raw);
    if (k == "video" || k == "videos") return "video";
    if (k == "map" || k == "world" || k == "worldproject") return "map";
    if (k == "game" || k == "gamemode") return "game";
    if (k == "audio" || k == "daw") return "audio";
    if (k == "image" || k == "texture") return "image";
    if (k == "animation") return "animation";
    return "other";
}

std::string editorForKind(const std::string& kind)
{
    if (kind == "video" || kind == "audio" || kind == "image" || kind == "animation")
        return "video";
    if (kind == "map" || kind == "game") return "map";
    return "video";
}

}  // namespace

bool isAutomatedName(const std::string& id, const std::string& title)
{
    const std::string combined = lower(id + " " + title);
    static const char* markers[] = {
        "probe", "proof", "devloop", "selftest", "envproof", "envfinal",
        "flproof", "physplay", "c09_", "c01_", "c08_", "video-editor-runtime",
        "creator_slice", "creator_chunk", "creator_script", "creator_goal",
        "creator_mycreations", "creator_editor_manual", "luau-sandbox",
        "vehicle-ai-whiskers", "luau-rpg-capabilities", "luau-gravity-demo",
        nullptr};
    for (int i = 0; markers[i]; ++i)
        if (combined.find(markers[i]) != std::string::npos) return true;
    return false;
}

ListResult list(bool includeAutomated)
{
    ListResult result;
    std::set<std::string> creativeIds;

    // 1) C01 creative-projects: authoritative for video/audio and future kinds.
    const std::string creativeRoot = MimitaPaths::creativeProjectsRoot();
    std::error_code ec;
    if (!fs::is_directory(creativeRoot, ec)) {
        result.rootMissing = true;
        fs::create_directories(creativeRoot, ec);
    } else {
        for (fs::directory_iterator it(creativeRoot, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_directory(ec)) continue;
            const fs::path manifestPath = it->path() / "project.json";
            if (!fs::is_regular_file(manifestPath, ec)) continue;
            try {
                std::ifstream in(manifestPath);
                nlohmann::json j = nlohmann::json::parse(in);
                Project p;
                p.source = "creative";
                p.sourceId = j.value("project_id", it->path().filename().string());
                p.kind = normalizedKind(j.value("kind", std::string("other")));
                p.editor = editorForKind(p.kind);
                p.id = p.kind + ":" + p.sourceId;
                p.title = j.value("name", p.sourceId);
                p.owner = j.value("owner_principal", std::string("local"));
                p.createdAtUtc = j.value("created_at_utc", std::string(""));
                p.updatedAtUtc = j.value("updated_at_utc", std::string(""));
                if (p.updatedAtUtc.empty()) p.updatedAtUtc = fileMtimeUtc(manifestPath);
                p.location = it->path().string();
                p.scope = p.owner == "local" ? "my" : "other";
                p.automated = isAutomatedName(p.sourceId, p.title);
                if (p.kind == "other" && !j.value("kind", std::string("")).empty()) {
                    // Preserve unknown kinds as a supported browser entry.
                }
                const fs::path snapshot = it->path() / "branches" / "main" / "snapshot.json";
                if (!fs::is_regular_file(snapshot, ec)) {
                    p.syncStatus = "incomplete";
                    p.missingDetail = "branch snapshot missing";
                }
                creativeIds.insert(p.kind + ":" + p.sourceId);
                if (includeAutomated || !p.automated) result.projects.push_back(std::move(p));
            } catch (const std::exception& e) {
                result.warnings.push_back("corrupt creative manifest " + manifestPath.string() + ": " + e.what());
            }
        }
        if (ec) result.warnings.push_back("creative-project scan: " + ec.message());
    }

    // 2) World/map projects: authoritative AppData store.
    std::vector<MimitaWorldProject::WorldProjectSummary> worlds;
    std::string worldError;
    {
        std::error_code worldEc;
        const std::string worldRoot = MimitaWorldProject::WorldProjectStore::instance().root();
        if (!fs::is_directory(worldRoot, worldEc)) {
            result.rootMissing = true;
            fs::create_directories(worldRoot, worldEc);
        }
    }
    if (!MimitaWorldProject::WorldProjectStore::instance().listProjects(worlds, &worldError)) {
        result.warnings.push_back("world-project scan: " + worldError);
    } else {
        if (!worldError.empty()) result.warnings.push_back(worldError);
        for (const auto& summary : worlds) {
            const auto& m = summary.manifest;
            Project p;
            p.source = "world";
            p.sourceId = m.projectId;
            p.kind = "map";
            p.editor = "map";
            p.id = "map:" + m.projectId;
            p.title = m.title.empty() ? m.projectId : m.title;
            p.owner = m.ownerAccountId.empty() ? "local" : m.ownerAccountId;
            p.createdAtUtc = m.createdUtc;
            p.updatedAtUtc = m.updatedUtc.empty() ? fileMtimeUtc(fs::path(summary.directory) / "project.json") : m.updatedUtc;
            p.location = summary.directory;
            p.scope = p.owner == "local" ? "my" : "other";
            p.automated = isAutomatedName(m.projectId, p.title);
            if (includeAutomated || !p.automated) result.projects.push_back(std::move(p));
        }
    }

    // 3) Legacy VideoProjectStore: keep discoverable without duplicating a
    // project that C01 already owns under the same kind/id.
    const std::string legacyRoot = legacyVideoRoot();
    ec.clear();
    if (fs::is_directory(legacyRoot, ec)) {
        for (fs::directory_iterator it(legacyRoot, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_directory(ec)) continue;
            const std::string sourceId = it->path().filename().string();
            // A directory with only revision-*.json is a valid legacy project.
            bool hasRevision = false;
            for (fs::directory_iterator rit(it->path(), ec), rend; !ec && rit != rend; rit.increment(ec)) {
                const std::string name = rit->path().filename().string();
                if (name.rfind("revision-", 0) == 0) { hasRevision = true; break; }
            }
            if (!hasRevision) continue;
            Project p;
            p.source = "legacy-video";
            p.sourceId = sourceId;
            p.kind = "video";
            p.editor = "video";
            p.id = "video:" + sourceId;
            p.title = sourceId;
            p.owner = "local";
            p.createdAtUtc = "";
            p.updatedAtUtc = fileMtimeUtc(it->path());
            p.location = it->path().string();
            p.scope = "my";
            p.automated = isAutomatedName(sourceId, sourceId);
            if (creativeIds.count(p.id) != 0) continue; // C01 entry already wins
            if (includeAutomated || !p.automated) result.projects.push_back(std::move(p));
        }
    }

    std::sort(result.projects.begin(), result.projects.end(), [](const Project& a, const Project& b) {
        if (a.updatedAtUtc != b.updatedAtUtc) return a.updatedAtUtc > b.updatedAtUtc;
        return a.id < b.id;
    });
    if (result.projects.empty() && !result.warnings.empty()) {
        result.error = result.warnings.front();
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "creator.catalog.scanned", "R-CREATIONS-01",
        "My Creations catalog scan completed", 0,
        {{"valid_count", result.projects.size()}, {"warning_count", result.warnings.size()},
         {"first_warning", result.warnings.empty() ? "" : result.warnings.front()}},
        __FILE__, __LINE__, __func__);
    return result;
}

std::string findProjectOwner(const std::string& catalogId)
{
    for (const auto& p : list(true).projects)
        if (p.id == catalogId) return p.owner;
    return "";
}

}  // namespace MimitaProjectCatalog

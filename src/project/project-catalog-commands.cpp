#include "project/project-catalog.h"

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"

namespace MimitaProjectCatalog {

void registerCatalogCommands()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    Terminal::instance().registerCommand({
        "project_catalog",
        "List the unified project catalog across video, map and other stores",
        "project_catalog [list|all|status]",
        [](const std::vector<std::string>& args) {
            const bool includeAutomated = !args.empty() && args[0] == "all";
            const ListResult result = list(includeAutomated);
            nlohmann::json projects = nlohmann::json::array();
            for (const auto& p : result.projects) {
                nlohmann::json fields = {
                    {"id", p.id}, {"kind", p.kind}, {"title", p.title},
                    {"owner", p.owner}, {"scope", p.scope},
                    {"source", p.source}, {"source_id", p.sourceId},
                    {"location", p.location}, {"updated_at_utc", p.updatedAtUtc},
                    {"sync_status", p.syncStatus},
                    {"automated", p.automated}};
                projects.push_back(fields);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Gui, StructuredLevel::Important,
                    "project.catalog.project", p.id,
                    "catalog project entry", 0, fields,
                    __FILE__, __LINE__, __func__);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "project.catalog.listed", "project_catalog",
                "unified project catalog listed", 0,
                nlohmann::json{
                    {"ok", result.ok}, {"error", result.error},
                    {"root_missing", result.rootMissing},
                    {"include_automated", includeAutomated},
                    {"projects", projects}, {"warnings", result.warnings}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                std::string("[CATALOG] ") + (result.ok ? "ok" : "failed") +
                " projects=" + std::to_string(result.projects.size()) +
                (result.error.empty() ? "" : " error=" + result.error));
        }}, CommandCategory::Editor);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "project.catalog.command_registered", "project_catalog",
        "project_catalog console command registered", 0,
        nlohmann::json{{"command", "project_catalog"}},
        __FILE__, __LINE__, __func__);
}

}  // namespace MimitaProjectCatalog

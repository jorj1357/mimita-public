#include "terminal/rpg-profile-commands.h"

#include "devtools/terminal.h"
#include "rpg/rpg-profile-store.h"
#include "terminal/terminal-state.h"
#include "profile/local-profile-system.h"
#include "network/server-gamemode.h"
#include "debug/structured-log.h"

#include <charconv>
#include <filesystem>
#include <string>
#include <vector>

namespace {
bool parseValue(const std::string& text, int64_t& value)
{
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

void refreshScope()
{
    std::string world = MimitaNet::serverGamemodeState().mapId;
    if (world.empty() && !ACTIVE_MAP_PATH.empty())
        world = std::filesystem::path(ACTIVE_MAP_PATH).stem().string();
    if (world.empty()) world = "offline";
    std::string player = LocalProfileSystem::instance().currentUsername();
    if (player.empty()) player = "local-player";
    RpgProfileStore::instance().setScope(world, player);
}

void reportResults()
{
    auto& store = RpgProfileStore::instance();
    for (const auto& result : store.takeResults()) {
        const std::string state = result.success
            ? (result.action == "load" && result.applied ? "applied" : "saved")
            : "failed";
        Terminal::instance().addLog(
            "[RPG DATA] " + result.action + " " + state + " op=" +
            std::to_string(result.operationId) + " revision=" +
            std::to_string(result.revision) + " path=" + result.path +
            (result.message.empty() ? "" : " reason=" + result.message));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General,
            result.success ? StructuredLevel::Important : StructuredLevel::Errors,
            "rpg.profile." + result.action + (result.success ? ".complete" : ".failed"),
            "rpg-profile-op:" + std::to_string(result.operationId),
            result.message, MP_CONTEXT.tick,
            {{"operation_id", result.operationId}, {"revision", result.revision},
             {"path", result.path}, {"applied", result.applied},
             {"success", result.success}},
            __FILE__, __LINE__, __func__);
    }
}
}

void registerRpgProfileCommands()
{
    Terminal::instance().registerCommand({
        "data_profile", "Inspect or edit the local RPG test profile",
        "data_profile <show|gold <amount>|xp <amount>|playtime <ticks>|item <id> <quantity>>",
        [](const std::vector<std::string>& args) {
            refreshScope();
            auto& store = RpgProfileStore::instance();
            reportResults();
            if (args.empty() || args[0] == "show") {
                const auto profile = store.snapshot();
                Terminal::instance().addLog(
                    "[RPG DATA] TEST profile world=" +
                    std::filesystem::path(store.scopePath()).stem().string() +
                    " revision=" + std::to_string(profile.revision) +
                    " gold=" + std::to_string(profile.gold) +
                    " xp=" + std::to_string(profile.xp) +
                    " playtime_ticks=" + std::to_string(profile.playtimeTicks) +
                    " item_types=" + std::to_string(profile.items.size()));
                Terminal::instance().addLog("[RPG DATA] path=" + store.scopePath());
                for (const auto& [id, quantity] : profile.items)
                    Terminal::instance().addLog("[RPG DATA] item " + id + " x" +
                                                std::to_string(quantity));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.profile.inspect", Terminal::instance().currentRequestId(),
                    "local test profile inspected", MP_CONTEXT.tick,
                    {{"revision", profile.revision}, {"gold", profile.gold},
                     {"xp", profile.xp}, {"playtime_ticks", profile.playtimeTicks},
                     {"item_types", profile.items.size()},
                     {"path", store.scopePath()}}, __FILE__, __LINE__, __func__);
                return;
            }
            int64_t value = 0;
            if (args[0] == "gold" && args.size() == 2 && parseValue(args[1], value) &&
                store.setGold(value)) {
                Terminal::instance().addLog("[RPG DATA] editable local test gold=" + std::to_string(value));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.profile.test_edit", Terminal::instance().currentRequestId(),
                    "local test gold edited", MP_CONTEXT.tick,
                    {{"field", "gold"}, {"value", value},
                     {"revision", store.snapshot().revision}}, __FILE__, __LINE__, __func__);
                return;
            }
            if (args[0] == "xp" && args.size() == 2 && parseValue(args[1], value) &&
                store.setXp(value)) {
                Terminal::instance().addLog("[RPG DATA] editable local test xp=" + std::to_string(value));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.profile.test_edit", Terminal::instance().currentRequestId(),
                    "local test XP edited", MP_CONTEXT.tick,
                    {{"field", "xp"}, {"value", value},
                     {"revision", store.snapshot().revision}}, __FILE__, __LINE__, __func__);
                return;
            }
            if (args[0] == "playtime" && args.size() == 2 && parseValue(args[1], value) &&
                store.setPlaytime(value)) {
                Terminal::instance().addLog("[RPG DATA] editable local test playtime_ticks=" +
                                            std::to_string(value));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.profile.test_edit", Terminal::instance().currentRequestId(),
                    "local test playtime edited", MP_CONTEXT.tick,
                    {{"field", "playtime"}, {"value", value},
                     {"revision", store.snapshot().revision}}, __FILE__, __LINE__, __func__);
                return;
            }
            if (args[0] == "item" && args.size() == 3 && parseValue(args[2], value) &&
                store.setItem(args[1], value)) {
                Terminal::instance().addLog("[RPG DATA] editable local test item=" + args[1] +
                                            " quantity=" + std::to_string(value));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.profile.test_edit", Terminal::instance().currentRequestId(),
                    "local test item edited", MP_CONTEXT.tick,
                    {{"field", "item"}, {"item_id", args[1]}, {"quantity", value},
                     {"revision", store.snapshot().revision}}, __FILE__, __LINE__, __func__);
                return;
            }
            Terminal::instance().addLog(
                "[RPG DATA] usage: data_profile <show|gold <amount>|xp <amount>|playtime <ticks>|item <id> <quantity>>");
        },
        "2026-11-29", CommandCategory::Inventory});

    Terminal::instance().registerCommand({
        "data_save", "Queue saving the local RPG test profile", "data_save",
        [](const std::vector<std::string>&) {
            refreshScope();
            reportResults();
            auto& store = RpgProfileStore::instance();
            const auto profile = store.snapshot();
            const uint64_t id = store.enqueueSave();
            if (id == 0) {
                Terminal::instance().addLog("[RPG DATA] save queue full; retry after data_status");
                return;
            }
            Terminal::instance().addLog(
                "[RPG DATA] save queued op=" + std::to_string(id) +
                " revision=" + std::to_string(profile.revision) +
                " path=" + store.scopePath());
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rpg.profile.save.queued", "rpg-profile-op:" + std::to_string(id),
                "save queued", MP_CONTEXT.tick,
                {{"operation_id", id}, {"revision", profile.revision},
                 {"path", store.scopePath()}, {"queue_depth", store.pendingCount()}},
                __FILE__, __LINE__, __func__);
        },
        "2026-11-29", CommandCategory::Inventory});

    Terminal::instance().registerCommand({
        "data_load", "Queue loading the local RPG test profile", "data_load",
        [](const std::vector<std::string>&) {
            refreshScope();
            reportResults();
            auto& store = RpgProfileStore::instance();
            const uint64_t id = store.enqueueLoad();
            if (id == 0) {
                Terminal::instance().addLog("[RPG DATA] load queue full; retry after data_status");
                return;
            }
            Terminal::instance().addLog("[RPG DATA] load queued op=" +
                                        std::to_string(id) + " path=" + store.scopePath());
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rpg.profile.load.queued", "rpg-profile-op:" + std::to_string(id),
                "load queued", MP_CONTEXT.tick,
                {{"operation_id", id}, {"path", store.scopePath()},
                 {"queue_depth", store.pendingCount()}},
                __FILE__, __LINE__, __func__);
        },
        "2026-11-29", CommandCategory::Inventory});

    Terminal::instance().registerCommand({
        "data_status", "Apply completed local RPG profile I/O results", "data_status",
        [](const std::vector<std::string>&) {
            refreshScope();
            reportResults();
            Terminal::instance().addLog("[RPG DATA] pending=" +
                std::to_string(RpgProfileStore::instance().pendingCount()));
        },
        "2026-11-29", CommandCategory::Inventory});
}

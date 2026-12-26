#include "network/schema/packet-ids.h"
#include "terminal/rpg-profile-commands.h"

#include "devtools/terminal.h"
#include "rpg/rpg-profile-store.h"
#include "rpg/rpg-shop.h"
#include "terminal/terminal-state.h"
#include "profile/local-profile-system.h"
#include "network/server-gamemode.h"
#include "network/multiplayer-context.h"
#include "network/schema/packet-rpg-profile.h"
#include "debug/structured-log.h"

#include <charconv>
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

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
} // namespace

bool publishProfileSnapshot(const RpgProfileState& profile, bool automatic)
{
    if (automatic && (!MP_CONTEXT.active || MP_CONTEXT.localPlayerId == 0))
        return true;

    nlohmann::json items = nlohmann::json::object();
    for (const auto& [id, quantity] : profile.items)
        items[id] = quantity;
    const std::string payload = nlohmann::json{
        {"revision", profile.revision}, {"gold", profile.gold},
        {"xp", profile.xp}, {"playtime_ticks", profile.playtimeTicks},
        {"items", std::move(items)}}.dump();
    if (payload.empty() || payload.size() > MimitaNet::RPG_PROFILE_MAX_SNAPSHOT_BYTES ||
        MP_CONTEXT.localPlayerId == 0) {
        if (!automatic)
            Terminal::instance().addLog("[RPG DATA] profile sync unavailable or snapshot too large");
        return false;
    }

    const uint16_t chunks = static_cast<uint16_t>(
        (payload.size() + MimitaNet::RPG_PROFILE_CHUNK_BYTES - 1) /
        MimitaNet::RPG_PROFILE_CHUNK_BYTES);
    bool sentAll = true;
    for (uint16_t index = 0; index < chunks; ++index) {
        MimitaNet::RpgProfileChunkPacket packet{};
        packet.header.type = MimitaNet::PACKET_PROFILE;
        packet.header.playerId = MP_CONTEXT.localPlayerId;
        packet.ownerPlayerId = MP_CONTEXT.localPlayerId;
        packet.profileRevision = profile.revision;
        packet.totalBytes = static_cast<uint32_t>(payload.size());
        packet.chunkIndex = index;
        packet.chunkCount = chunks;
        packet.kind = MimitaNet::RPG_PROFILE_UPLOAD;
        const size_t offset = static_cast<size_t>(index) *
            MimitaNet::RPG_PROFILE_CHUNK_BYTES;
        packet.payloadBytes = static_cast<uint16_t>(std::min<size_t>(
            MimitaNet::RPG_PROFILE_CHUNK_BYTES, payload.size() - offset));
        std::memcpy(packet.payload, payload.data() + offset, packet.payloadBytes);
        sentAll = MimitaNet::mpSendPacket(MP_CONTEXT, &packet,
            static_cast<int>(offsetof(MimitaNet::RpgProfileChunkPacket, payload) +
                             packet.payloadBytes)) && sentAll;
    }
    if (!automatic || !sentAll)
        Terminal::instance().addLog(std::string("[RPG DATA] profile revision ") +
            std::to_string(profile.revision) + (sentAll ? " sync queued" : " sync send failed"));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network,
        sentAll ? StructuredLevel::Important : StructuredLevel::Errors,
        sentAll ? "rpg.profile.sync.sent" : "rpg.profile.sync.failed",
        "player:" + std::to_string(MP_CONTEXT.localPlayerId),
        "complete local test profile revision sent to the session host", MP_CONTEXT.tick,
        {{"player_id", MP_CONTEXT.localPlayerId}, {"revision", profile.revision},
         {"bytes", payload.size()}, {"chunks", chunks}, {"success", sentAll},
         {"trigger", automatic ? "committed_change" : "manual"}},
        __FILE__, __LINE__, __func__);
    return sentAll;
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
        if (result.action == "load" && result.success && result.applied)
            publishProfileSnapshot(store.snapshot(), true);
    }
}

void rpgProfileTick()
{
    static uint64_t frame = 0;
    ++frame;
    // Twice per second is enough for profile binding and I/O result draining.
    if ((frame % 30u) != 0u) return;
    if (GAME_STATE != GAME_PLAYING) return;

    std::string world = MimitaNet::serverGamemodeState().mapId;
    if (world.empty() && !ACTIVE_MAP_PATH.empty())
        world = std::filesystem::path(ACTIVE_MAP_PATH).stem().string();
    if (world.empty()) return;
    std::string player = LocalProfileSystem::instance().currentUsername();
    if (player.empty()) return;

    auto& store = RpgProfileStore::instance();
    static std::string boundWorld;
    static std::string boundPlayer;
    if (world != boundWorld || player != boundPlayer) {
        boundWorld = world;
        boundPlayer = player;
        store.setScope(world, player);

        RpgProfileState starter;
        starter.gold = 100;
        starter.xp = 100;
        starter.items["swordsword"] = 1;
        const uint64_t operation = store.enqueueLoadOrSeed(starter);
        Terminal::instance().addLog(
            "[RPG DATA] world enter scope=" + world + "/" + player +
            " operation=" + std::to_string(operation) +
            " path=" + store.scopePath());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "rpg.world.enter", "world:" + world,
            "client bound its RPG profile to the active world and player",
            MP_CONTEXT.tick,
            {{"world", world}, {"player", player},
             {"operation_id", operation}, {"path", store.scopePath()}},
            __FILE__, __LINE__, __func__);
    }

    reportResults();

    static uint64_t tickCount = 0;
    ++tickCount;
    if ((tickCount % 120u) == 0u && store.pendingCount() < 3) {
        auto profile = store.snapshot();
        const uint64_t operation = store.enqueueSave();
        if (operation != 0) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rpg.profile.autosave.queued", "rpg-profile-op:" + std::to_string(operation),
                "periodic world profile autosave queued", MP_CONTEXT.tick,
                {{"operation_id", operation}, {"revision", profile.revision},
                 {"gold", profile.gold}, {"xp", profile.xp},
                 {"items", profile.items.size()}, {"path", store.scopePath()}},
                __FILE__, __LINE__, __func__);
        }
    }
}

void registerRpgProfileCommands()
{
    Terminal::instance().registerCommand({
        "rpg_profile_sharing", "Allow or reject test profile sharing for this world",
        "rpg_profile_sharing <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 1 || (args[0] != "0" && args[0] != "1")) {
                Terminal::instance().addLog(
                    "[RPG DATA] usage: rpg_profile_sharing <0|1> (host only)");
                return;
            }
            if (!MP_CONTEXT.active) {
                Terminal::instance().addLog(
                    "[RPG DATA] sharing requires a connected server session");
                return;
            }
            MimitaNet::mpSendServerCommand(
                MP_CONTEXT, "rpg_profile_sharing " + args[0]);
            Terminal::instance().addLog(
                "[RPG DATA] requested world profile sharing=" + args[0] +
                " (host only; server validates)");
        },
        "2026-11-29", CommandCategory::Network
    });

    Terminal::instance().registerCommand({
        "data_profile", "Inspect or edit the local RPG test profile",
        "data_profile <show|players|sync|gold <amount>|xp <amount>|playtime <ticks>|item <id> <quantity>>",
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
            if (args[0] == "players" && args.size() == 1) {
                const std::string world = std::filesystem::path(
                    store.scopePath()).parent_path().parent_path().filename().string();
                const auto profiles = store.sessionProfiles(world);
                Terminal::instance().addLog("[RPG DATA] shared test profiles world=" +
                    world + " players=" + std::to_string(profiles.size()));
                for (const auto& [playerId, profile] : profiles) {
                    Terminal::instance().addLog("[RPG DATA] player=" +
                        std::to_string(playerId) + " revision=" +
                        std::to_string(profile.revision) + " gold=" +
                        std::to_string(profile.gold) + " xp=" +
                        std::to_string(profile.xp) + " playtime_ticks=" +
                        std::to_string(profile.playtimeTicks) + " item_types=" +
                        std::to_string(profile.items.size()));
                }
                return;
            }
            if (args[0] == "sync" && args.size() == 1) {
                publishProfileSnapshot(store.snapshot(), false);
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
                publishProfileSnapshot(store.snapshot(), true);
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
                publishProfileSnapshot(store.snapshot(), true);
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
                publishProfileSnapshot(store.snapshot(), true);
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
                publishProfileSnapshot(store.snapshot(), true);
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

    Terminal::instance().registerCommand({
        "rpg_inventory", "Show the world profile gold, XP and owned items",
        "rpg_inventory",
        [](const std::vector<std::string>&) {
            refreshScope();
            auto profile = RpgProfileStore::instance().snapshot();
            Terminal::instance().addLog("[RPG] gold=" + std::to_string(profile.gold) +
                " xp=" + std::to_string(profile.xp) +
                " items=" + std::to_string(profile.items.size()));
            for (const auto& [id, quantity] : profile.items)
                Terminal::instance().addLog("[RPG] item " + id + " x" +
                    std::to_string(quantity));
        },
        "2026-12-08", CommandCategory::Inventory});

    Terminal::instance().registerCommand({
        "item_drop", "Drop one owned item into the world",
        "item_drop <item_id>",
        [](const std::vector<std::string>& args) {
            refreshScope();
            if (args.size() != 1) {
                Terminal::instance().addLog(
                    "[RPG ITEM] usage: item_drop <item_id>");
                return;
            }
            auto& store = RpgProfileStore::instance();
            const auto profile = store.snapshot();
            const auto item = profile.items.find(args[0]);
            if (item == profile.items.end()) {
                Terminal::instance().addLog(
                    "[RPG ITEM] not owned: " + args[0]);
                return;
            }
            if (!MP_CONTEXT.active) {
                Terminal::instance().addLog(
                    "[RPG ITEM] drop needs an active server session");
                return;
            }
            MimitaNet::mpSendServerCommand(MP_CONTEXT, "item_drop " + args[0]);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "inventory.drop.requested", "rpg-inventory-window",
                "inventory drop requested", MP_CONTEXT.tick,
                {{"player", LocalProfileSystem::instance().currentUsername()},
                 {"item_id", args[0]},
                 {"profile_revision", profile.revision}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                "[RPG ITEM] drop requested: " + args[0] +
                " (server transaction)");
        },
        "2026-12-09", CommandCategory::Inventory});

    Terminal::instance().registerCommand({
        "rpg_shop", "List authored RPG shop offers", "rpg_shop",
        [](const std::vector<std::string>&) {
            refreshScope();
            auto& shop = RpgShop::instance();
            if (shop.offers().empty()) shop.load();
            const auto profile = RpgProfileStore::instance().snapshot();
            Terminal::instance().addLog("[RPG SHOP] gold=" +
                std::to_string(profile.gold) + " offers=" +
                std::to_string(shop.offers().size()));
            for (const auto& offer : shop.offers()) {
                const bool owned = profile.items.find(offer.item) != profile.items.end();
                Terminal::instance().addLog(
                    "[RPG SHOP] " + offer.id + " | " + offer.name + " | " +
                    std::to_string(offer.cost) + "g | " + offer.kind +
                    (owned ? " | OWNED" : ""));
            }
        },
        "2026-12-08", CommandCategory::Inventory});

    Terminal::instance().registerCommand({
        "rpg_buy", "Buy an authored RPG shop offer with gold",
        "rpg_buy <offerId> [requestId]",
        [](const std::vector<std::string>& args) {
            refreshScope();
            if (args.empty() || args.size() > 2) {
                Terminal::instance().addLog(
                    "[RPG SHOP] usage: rpg_buy <offerId> [requestId]");
                return;
            }
            uint32_t requestId = 0;
            if (args.size() == 2) {
                int64_t parsed = 0;
                if (!parseValue(args[1], parsed) || parsed <= 0 ||
                    parsed > 0xFFFFFFFFLL) {
                    Terminal::instance().addLog(
                        "[RPG SHOP] invalid requestId; expected 1..4294967295");
                    return;
                }
                requestId = static_cast<uint32_t>(parsed);
            }
            // Server-accepted transaction: the client only requests. The
            // result arrives as a PACKET_SHOP_RESULT and is applied there.
            if (!MimitaNet::mpRequestShopPurchase(MP_CONTEXT, args[0],
                                                  requestId)) {
                Terminal::instance().addLog(
                    "[RPG SHOP] purchase request requires an active server session");
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Errors,
                    "rpg.shop.purchase.request.failed", args[0],
                    "server-accepted purchase request could not be sent",
                    MP_CONTEXT.tick,
                    {{"offer", args[0]}, {"active", MP_CONTEXT.active},
                     {"player", MP_CONTEXT.localPlayerId}},
                    __FILE__, __LINE__, __func__);
                return;
            }
            Terminal::instance().addLog(
                "[RPG SHOP] purchase requested: " + args[0] +
                " (server decides)");
        },
        "2026-12-08", CommandCategory::Inventory});

    // R-UPGRADE-EXPLOSIVE-01 / R-UPGRADE-HOMING-01 proof enabler. The server
    // owns target placement and authorization; this only forwards the request.
    Terminal::instance().registerCommand({
        "rpg_test_target",
        "Move living authored RPG NPCs in front of you for a weapon proof (admin)",
        "rpg_test_target <1..4> <1..20> [x y z]",
        [](const std::vector<std::string>& args) {
            refreshScope();
            int64_t count = 0;
            if ((args.size() != 2 && args.size() != 5) ||
                !parseValue(args[0], count)) {
                Terminal::instance().addLog(
                    "[RPG TEST] usage: rpg_test_target <1..4> <1..20> [x y z]");
                return;
            }
            char* end = nullptr;
            const float distance = std::strtof(args[1].c_str(), &end);
            if (end == args[1].c_str() || (end && *end != '\0')) {
                Terminal::instance().addLog(
                    "[RPG TEST] usage: rpg_test_target <1..4> <1..20> [x y z]");
                return;
            }
            if (count < 1 || count > 4 || distance < 1.0f || distance > 20.0f) {
                Terminal::instance().addLog(
                    "[RPG TEST] count must be 1..4 and distance 1..20");
                return;
            }
            if (!MP_CONTEXT.active || MP_CONTEXT.localPlayerId == 0) {
                Terminal::instance().addLog(
                    "[RPG TEST] requires an active server session");
                return;
            }
            std::string forwarded = "rpg_test_target " + std::to_string(count) +
                " " + std::to_string(distance);
            if (args.size() == 5)
                forwarded += " " + args[2] + " " + args[3] + " " + args[4];
            MimitaNet::mpSendServerCommand(MP_CONTEXT, forwarded);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rpg.test_target.requested", "rpg-test-target",
                "client requested deterministic NPC placement for a weapon proof",
                MP_CONTEXT.tick,
                {{"count", count}, {"distance_m", distance},
                 {"player", MP_CONTEXT.localPlayerId}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                "[RPG TEST] target placement requested: " +
                std::to_string(count) + " at " + std::to_string(distance) + "m");
        },
        "2026-12-09", CommandCategory::Debug});
}

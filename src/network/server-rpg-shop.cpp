// Server-accepted RPG shop transaction.
// The server owns the purchase decision, the accepted profile revision, and the
// idempotency record. The client only requests an authored offer and renders
// the returned result; it never mutates gold or items for a purchase.
#include "network/server.h"
#include "network/packets.h"
#include "network/server-gamemode.h"
#include "rpg/rpg-shop.h"
#include "rpg/rpg-profile-store.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace MimitaNet {

namespace {
void copyText(char* out, size_t size, const std::string& text)
{
    if (!out || size == 0) return;
    std::strncpy(out, text.c_str(), size - 1);
    out[size - 1] = '\0';
}
} // namespace

void handleShopRequest(SOCKET sock, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t tick, uint64_t& totalPacketsOut)
{
    if (bytes < (int)sizeof(RpgShopRequestPacket))
        return;
    const RpgShopRequestPacket* request =
        reinterpret_cast<const RpgShopRequestPacket*>(buffer);
    auto playerIt = players.find(request->header.playerId);
    if (playerIt == players.end())
        return;
    ServerPlayer& player = playerIt->second;
    const std::string offerId(request->offerId,
        strnlen(request->offerId, sizeof(request->offerId)));
    const std::string world = getServerMapId().empty()
        ? "offline" : getServerMapId();

    RpgShopResultPacket result{};
    result.header.type = PACKET_SHOP_RESULT;
    result.header.tick = tick;
    result.requestId = request->requestId;
    result.eventId = nextReliableGameplayEventId();
    result.eventSessionId = reliableGameplayEventSessionForPlayer(player);
    copyText(result.offerId, sizeof(result.offerId), offerId);

    RpgShop& shop = RpgShop::instance();
    if (shop.offers().empty())
        shop.load();
    const RpgShopOffer* offer = offerId.empty() ? nullptr : shop.find(offerId);
    if (!offer)
    {
        copyText(result.reason, sizeof(result.reason), "unknown offer");
    }
    else
    {
        result.cost = (int32_t)offer->cost;
        copyText(result.itemId, sizeof(result.itemId), offer->item);
        RpgProfileStore::RpgShopDecision decision;
        if (!RpgProfileStore::instance().purchaseSessionProfile(
                world, player.id, offer->id, offer->cost, offer->item,
                request->requestId, decision))
        {
            copyText(result.reason, sizeof(result.reason), "rejected");
        }
        else
        {
            result.applied = decision.applied ? 1 : 0;
            result.profileRevision = (uint32_t)decision.profile.revision;
            result.gold = (int32_t)std::min<int64_t>(decision.profile.gold,
                                                     INT32_MAX);
            result.xp = (int32_t)std::min<int64_t>(decision.profile.xp,
                                                   INT32_MAX);
            copyText(result.reason, sizeof(result.reason), decision.reason);
        }
    }

    queueReliableGameplayEventToPlayer(sock, player, &result, sizeof(result),
        result.eventId, result.eventSessionId, totalPacketsOut);

    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, result.applied ? StructuredLevel::Important
                                                    : StructuredLevel::Errors,
        result.applied ? "rpg.shop.purchase.applied" : "rpg.shop.purchase.rejected",
        std::to_string(player.id), "server-accepted RPG shop transaction", tick,
        {{"player", player.id}, {"offer", offerId},
         {"item", result.itemId}, {"cost", result.cost},
         {"applied", result.applied != 0}, {"reason", result.reason},
         {"profile_revision", result.profileRevision},
         {"gold", result.gold}, {"xp", result.xp},
         {"request_id", request->requestId}, {"event_id", result.eventId},
         {"world", world}});
}

} // namespace MimitaNet

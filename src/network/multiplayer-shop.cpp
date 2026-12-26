// Client side of the server-accepted RPG shop transaction.
// The client asks the server to buy an authored offer and renders the server's
// result. It never mutates gold or items for a purchase on its own.
#include "network/schema/packet-ids.h"
#include "network/schema/packet-gamemode.h"
#include "network/multiplayer-context.h"
#include "rpg/rpg-profile-store.h"
#include "debug/structured-log.h"

#include <cstdio>
#include <cstring>

namespace MimitaNet {

bool mpRequestShopPurchase(MultiplayerContext& ctx, const std::string& offerId,
                           uint32_t requestIdOverride)
{
    if (!ctx.active || ctx.localPlayerId == 0 || offerId.empty())
        return false;
    RpgShopRequestPacket packet{};
    packet.header.type = PACKET_SHOP_REQUEST;
    packet.header.tick = ctx.tick;
    packet.header.playerId = ctx.localPlayerId;
    if (requestIdOverride != 0)
    {
        packet.requestId = requestIdOverride;
    }
    else
    {
        packet.requestId = ctx.nextShopRequestId++;
        if (packet.requestId == 0)
            packet.requestId = ctx.nextShopRequestId++;
    }
    std::snprintf(packet.offerId, sizeof(packet.offerId), "%s", offerId.c_str());
    if (!mpSendPacket(ctx, &packet, sizeof(packet)))
        return false;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rpg.shop.request.sent", offerId,
        "server-accepted RPG shop purchase requested", ctx.tick,
        {{"player", ctx.localPlayerId}, {"offer", offerId},
         {"request_id", packet.requestId}});
    return true;
}

void mpProcessShopResultPacket(MultiplayerContext& ctx,
                               const RpgShopResultPacket* packet)
{
    if (!packet) return;
    if (!mpAcceptReliableEventOnce(ctx, packet->eventId, packet->eventSessionId))
        return;
    if (ctx.localPlayerId == 0 || packet->header.playerId != ctx.localPlayerId)
        return;
    const std::string offerId(packet->offerId,
        strnlen(packet->offerId, sizeof(packet->offerId)));
    const std::string itemId(packet->itemId,
        strnlen(packet->itemId, sizeof(packet->itemId)));
    const std::string reason(packet->reason,
        strnlen(packet->reason, sizeof(packet->reason)));
    bool appliedLocally = false;
    if (packet->applied != 0 && !itemId.empty())
    {
        auto& store = RpgProfileStore::instance();
        appliedLocally = store.applyServerPurchase(packet->gold, packet->xp,
                                                   packet->profileRevision,
                                                   itemId);
        if (appliedLocally)
            store.enqueueSave();
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rpg.shop.purchase", offerId,
        packet->applied ? "server-accepted RPG shop purchase applied"
                        : "server-accepted RPG shop purchase rejected",
        ctx.tick,
        {{"offer", offerId}, {"item", itemId},
         {"success", packet->applied != 0},
         {"applied_locally", appliedLocally},
         {"reason", reason}, {"cost", packet->cost},
         {"gold", packet->gold}, {"xp", packet->xp},
         {"revision", packet->profileRevision},
         {"request_id", packet->requestId},
         {"event_id", packet->eventId}});
}

} // namespace MimitaNet

// 2026-11-12
// Game-DLL CAP_TRANSPORT bridge. The host owns the socket/session; this builds a
// packet and asks the host to send it. No socket, sockaddr, or context pointer
// is stored here.

#include "network/schema/packet-session.h"
#include "network/server-player.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-header.h"
#include "game/transport-bridge-module.h"

#include <cstring>

#include "host/abi/transport-capability.h"
#include "network/server.h"

namespace mimita::game {
namespace {

const mimita::host::TransportCapabilityV1* gTransport = nullptr;
void* gHostData = nullptr;

}  // namespace

void initializeHostTransport(const mimita::host::HostServicesV1* services) {
    gTransport = nullptr;
    gHostData = services ? services->hostUserData : nullptr;
    if (!services || !services->get_capability) {
        return;
    }
    auto* capability = static_cast<const mimita::host::TransportCapabilityV1*>(
        services->get_capability(
            services->hostUserData,
            static_cast<std::uint32_t>(mimita::host::HostCapabilityId::Transport),
            mimita::host::kTransportCapabilityVersion));
    if (capability &&
        capability->version == mimita::host::kTransportCapabilityVersion &&
        capability->structSize >= sizeof(mimita::host::TransportCapabilityV1)) {
        gTransport = capability;
    }
}

bool sendToServer(std::uint32_t typeId, const void* data, std::size_t size) {
    if (!gTransport || !gTransport->send || !data || size == 0) {
        return false;
    }
    return gTransport->send(
               gHostData, 0, mimita::host::TransportChannel::Control, typeId, 0,
               static_cast<const std::uint8_t*>(data),
               static_cast<std::uint32_t>(size)) ==
           mimita::host::TransportResult::Ok;
}

bool sendToPeer(std::uint64_t peer, std::uint32_t typeId, const void* data,
                std::size_t size) {
    if (!gTransport || !gTransport->send || !data || size == 0) {
        return false;
    }
    return gTransport->send(
               gHostData, peer, mimita::host::TransportChannel::Control, typeId, 0,
               static_cast<const std::uint8_t*>(data),
               static_cast<std::uint32_t>(size)) ==
           mimita::host::TransportResult::Ok;
}

bool bindSession(std::uint64_t peer, std::uint32_t playerId) {
    if (!gTransport || !gTransport->bind_session) {
        return false;
    }
    return gTransport->bind_session(gHostData, peer, playerId) ==
           mimita::host::TransportResult::Ok;
}

bool sendServerCommand(const char* command, std::size_t size) {
    if (!gTransport || !gTransport->send || !gTransport->session_state || !command) {
        return false;
    }
    mimita::host::SessionStateV1 state{};
    state.structSize = static_cast<std::uint32_t>(sizeof(state));
    state.version = mimita::host::kTransportCapabilityVersion;
    if (gTransport->session_state(gHostData, &state) !=
            mimita::host::TransportResult::Ok ||
        !state.connected || state.localPlayerId == 0) {
        return false;
    }

    MimitaNet::ServerCommandPacket packet{};
    packet.header.type = MimitaNet::PACKET_SERVER_COMMAND;
    packet.header.tick = state.tick;
    packet.header.playerId = state.localPlayerId;
    std::memset(packet.commandText, 0, sizeof(packet.commandText));
    const std::size_t length = size < sizeof(packet.commandText) - 1
        ? size : sizeof(packet.commandText) - 1;
    std::memcpy(packet.commandText, command, length);
    packet.commandText[length] = '\0';

    const auto* bytes = reinterpret_cast<const std::uint8_t*>(&packet);
    return gTransport->send(gHostData, 0, mimita::host::TransportChannel::Control,
                            static_cast<std::uint32_t>(MimitaNet::PACKET_SERVER_COMMAND),
                            0, bytes, static_cast<std::uint32_t>(sizeof(packet))) ==
           mimita::host::TransportResult::Ok;
}

bool sendServerCommandResult(std::uint32_t playerId, std::int32_t accepted,
                             const char* status) {
    if (!gTransport || !gTransport->send_to_player) {
        return false;
    }
    MimitaNet::ServerCommandResultPacket result{};
    result.header.type = MimitaNet::PACKET_SERVER_COMMAND_RESULT;
    result.header.tick = 0;
    result.header.playerId = playerId;
    result.accepted = accepted;
    std::memset(result.statusText, 0, sizeof(result.statusText));
    if (status) {
        std::strncpy(result.statusText, status, sizeof(result.statusText) - 1);
    }
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(&result);
    return gTransport->send_to_player(
               gHostData, playerId,
               static_cast<std::uint32_t>(MimitaNet::PACKET_SERVER_COMMAND_RESULT),
               0, bytes, static_cast<std::uint32_t>(sizeof(result))) ==
           mimita::host::TransportResult::Ok;
}

bool sendToPlayer(std::uint32_t playerId, std::uint32_t typeId,
                  const void* data, std::size_t size) {
    if (!gTransport || !gTransport->send_to_player || !data || size == 0) {
        return false;
    }
    return gTransport->send_to_player(
               gHostData, playerId, typeId, 0,
               static_cast<const std::uint8_t*>(data),
               static_cast<std::uint32_t>(size)) ==
           mimita::host::TransportResult::Ok;
}

bool sendToEndpoint(std::uint32_t addressNetworkOrder,
                    std::uint16_t portNetworkOrder, std::uint32_t typeId,
                    const void* data, std::size_t size) {
    if (!gTransport || !gTransport->send_to_endpoint || !data || size == 0) {
        return false;
    }
    return gTransport->send_to_endpoint(
               gHostData, addressNetworkOrder, portNetworkOrder,
               mimita::host::TransportChannel::Control, typeId, 0,
               static_cast<const std::uint8_t*>(data),
               static_cast<std::uint32_t>(size)) ==
           mimita::host::TransportResult::Ok;
}

bool sendToSession(std::uint64_t session, std::uint32_t typeId,
                   const void* data, std::size_t size) {
    if (!gTransport || !gTransport->send_to_session || !session || !data ||
        size == 0) {
        return false;
    }
    return gTransport->send_to_session(
               gHostData, session, mimita::host::TransportChannel::Control,
               typeId, 0, static_cast<const std::uint8_t*>(data),
               static_cast<std::uint32_t>(size)) ==
           mimita::host::TransportResult::Ok;
}

void closeSession(std::uint64_t session) {
    if (gTransport && gTransport->close_session && session) {
        gTransport->close_session(gHostData, session);
    }
}

bool queryTransportSwapState(mimita::host::TransportSwapStateV1* out) {
    if (!gTransport || !gTransport->query_swap_state || !out) {
        return false;
    }
    std::memset(out, 0, sizeof(*out));
    out->structSize = static_cast<std::uint32_t>(sizeof(*out));
    out->version = mimita::host::kTransportCapabilityVersion;
    return gTransport->query_swap_state(gHostData, out) ==
           mimita::host::TransportResult::Ok;
}

bool sessionIsServerHost() {
    if (!gTransport || !gTransport->session_state) {
        return false;
    }
    mimita::host::SessionStateV1 state{};
    state.structSize = static_cast<std::uint32_t>(sizeof(state));
    state.version = mimita::host::kTransportCapabilityVersion;
    if (gTransport->session_state(gHostData, &state) !=
        mimita::host::TransportResult::Ok) {
        return false;
    }
    return state.role == 1 || state.role == 2;
}

}  // namespace mimita::game

// Compatibility surface for resident MimitaNet call sites. Folded here from
// network-compat-bridge-module.cpp (2026 11 14 1008): the host owns sockets,
// WSA lifetime, and server player endpoints, so these wrappers stay on the
// CAP_TRANSPORT bridge instead of opening a second network stack.
namespace MimitaNet {
namespace {

std::uint32_t packetTypeId(const void* data, std::size_t size) {
    if (!data || size < sizeof(PacketHeader)) {
        return 0;
    }
    return static_cast<std::uint32_t>(
        reinterpret_cast<const PacketHeader*>(data)->type);
}

}  // namespace

bool netStartup() {
    // The resident host owns process network lifetime.
    return true;
}

void netShutdown() {
    // The resident host owns process network lifetime.
}

ServerGameOverrides gServerOverrides;

ServerGameOverrides& serverGameOverrides() {
    return gServerOverrides;
}

bool isServerHost() {
    return mimita::game::sessionIsServerHost();
}

bool serverSendToPlayer(SOCKET, const ServerPlayer& player, const void* data,
                        std::size_t size) {
    if (player.transportHandle) {
        return mimita::game::sendToSession(player.transportHandle,
                                           packetTypeId(data, size), data, size);
    }
    return mimita::game::sendToPlayer(player.id, packetTypeId(data, size), data,
                                      size);
}

bool serverSendToEndpoint(SOCKET, const sockaddr_in& to, const void* data,
                          std::size_t size) {
    return mimita::game::sendToEndpoint(
        to.sin_addr.s_addr, to.sin_port, packetTypeId(data, size), data, size);
}

}  // namespace MimitaNet

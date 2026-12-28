// Transport identity types shared by server state, player records, and packet APIs.
#pragma once

#include <cstdint>

namespace MimitaNet {

enum class TransportKind : uint8_t
{
    Udp,
    Ice,
    Relay
};

struct TransportConnectionId
{
    TransportKind kind = TransportKind::Udp;
    uint64_t value = 0;

    bool operator==(const TransportConnectionId& other) const
    {
        return kind == other.kind && value == other.value;
    }
};

// Opaque resident transport handle. Game policy may store and pass it, but
// must never dereference it or keep a host object pointer across a swap.
using ServerTransportHandle = std::uint64_t;
inline constexpr ServerTransportHandle kNoServerTransport = 0;

} // namespace MimitaNet

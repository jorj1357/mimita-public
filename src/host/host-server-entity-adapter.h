// 2026-11-12
// Resident entity adapter for the dedicated server.
//
// Maps stable entity handles to live ServerPlayer/ServerNpc records. The game
// generation only receives a bounded EntitySnapshotV1.

#pragma once

#include <cstdint>
#include "network/server-player.h"
#include "network/server-npc.h"
#include <unordered_map>

#include "host/abi/entity-capability.h"
#include "host/abi/entity-domain-capability.h"
#include "host/generated/resident-state-v1.h"
#include "network/server.h"

namespace mimita::host {

class HostServerEntityAdapter {
public:
    static HostServerEntityAdapter& instance();

    void bindPlayers(std::unordered_map<std::uint32_t, MimitaNet::ServerPlayer>* players);
    void bindNpcs(std::unordered_map<std::uint32_t, MimitaNet::ServerNpc>* npcs);
    void bindNextIds(std::uint32_t* nextPlayerId, std::uint32_t* nextNpcId);
    void clear();

    HostResult readPlayerCore(EntityHandle handle,
                              mimita::host::state::player_core::Record* out);
    HostResult writePlayerCore(EntityHandle handle,
                               const mimita::host::state::player_core::Record* in);
    HostResult readPlayerSession(EntityHandle handle,
                                 mimita::host::state::player_session::Record* out);
    HostResult writePlayerSession(
        EntityHandle handle,
        const mimita::host::state::player_session::Record* in);
    HostResult readDomain(mimita::host::DomainId domain, EntityHandle handle,
                          void* record, std::uint32_t recordSize);
    HostResult writeDomain(mimita::host::DomainId domain, EntityHandle handle,
                           const void* record, std::uint32_t recordSize);

    const EntityAdapterV1* adapter() const { return &adapter_; }
    void* owner() { return this; }

private:
    HostServerEntityAdapter();

    static HostResult readThunk(void* owner, EntityHandle handle,
                                EntitySnapshotV1* out);
    static HostResult writeThunk(void* owner, EntityHandle handle,
                                 const EntitySnapshotV1* in);
    static std::uint32_t listThunk(void* owner, std::int32_t kind,
                                   EntityHandle* out, std::uint32_t capacity);
    static HostResult createThunk(void* owner, std::int32_t kind,
                                  EntityHandle* out);
    static HostResult resetTransformThunk(void* owner, EntityHandle handle,
                                          const float position[3],
                                          const float velocity[3], float yaw,
                                          std::uint32_t onGround,
                                          std::uint32_t invulnerabilityTicks,
                                          std::uint32_t maxAirJumps,
                                          std::uint32_t awaitAck);
    static HostResult removeThunk(void* owner, EntityHandle handle);
    static HostResult findConnectionThunk(void* owner, std::uint64_t peer,
                                          EntityHandle* out);
    static HostResult findReconnectTokenThunk(void* owner, const char* token,
                                              std::uint32_t includePrevious,
                                              EntityHandle* out);
    static HostResult findJoinTokenThunk(void* owner, const char* token,
                                         EntityHandle* out);
    static HostResult sendAvatarManifestsThunk(void* owner,
                                               EntityHandle receiver);

    std::unordered_map<std::uint32_t, MimitaNet::ServerPlayer>* players_ = nullptr;
    std::unordered_map<std::uint32_t, MimitaNet::ServerNpc>* npcs_ = nullptr;
    std::uint32_t* nextPlayerId_ = nullptr;
    std::uint32_t* nextNpcId_ = nullptr;
    EntityAdapterV1 adapter_{};
};

}  // namespace mimita::host

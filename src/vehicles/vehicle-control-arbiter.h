// Vehicle AI stage 1: generic controller ownership and tick barriers.
// Owns no physics and knows no game mode. Existing VehicleSystem stays the
// single writer of VehicleState; this table decides who may submit input.
#pragma once

#include <cstdint>
#include <unordered_map>

struct VehicleControlTicket {
    uint32_t vehicleId = 0;
    uint32_t generation = 0;
};

enum class VehicleOwnerKind : uint8_t { None, Human, Bot };

struct VehicleControlOwner {
    VehicleOwnerKind kind = VehicleOwnerKind::None;
    uint64_t id = 0;
    bool operator==(const VehicleControlOwner& other) const {
        return kind == other.kind && id == other.id;
    }
};

class VehicleControlArbiter {
public:
    VehicleControlTicket registerVehicle(uint32_t vehicleId);
    VehicleControlTicket ticket(uint32_t vehicleId) const;
    void unregisterVehicle(uint32_t vehicleId);

    bool claim(VehicleControlTicket ticket, VehicleControlOwner owner);
    bool release(VehicleControlTicket ticket, VehicleControlOwner owner);
    VehicleControlOwner owner(VehicleControlTicket ticket) const;

    // Submission is accepted only from the current owner while the gate is open.
    // Closing the gate also discards any held action, so release cannot replay a
    // pre-freeze press. Opening it alone does not make an old action current.
    bool submit(VehicleControlTicket ticket, VehicleControlOwner owner);
    bool setGate(VehicleControlTicket ticket, bool frozen);
    bool frozen(VehicleControlTicket ticket) const;

    // One tick-barrier operation: opens every requested participant. Returns the
    // number released; vehicles not in the list keep their previous gate state.
    uint32_t releaseAll(const VehicleControlTicket* tickets, uint32_t count);

private:
    struct Entry {
        uint32_t generation = 0;
        VehicleControlOwner owner;
        bool frozen = false;
        bool hasAction = false;
    };
    const Entry* find(VehicleControlTicket ticket) const;
    Entry* find(VehicleControlTicket ticket);
    std::unordered_map<uint32_t, Entry> mEntries;
    uint32_t mNextGeneration = 1;
};

// Vehicle AI stage 1: generic controller ownership and tick barriers.
#include "vehicles/vehicle-control-arbiter.h"

VehicleControlTicket VehicleControlArbiter::registerVehicle(uint32_t vehicleId)
{
    if (vehicleId == 0)
        return {};
    Entry entry;
    entry.generation = mNextGeneration++;
    if (entry.generation == 0)
        entry.generation = mNextGeneration++;
    mEntries[vehicleId] = entry;
    return {vehicleId, entry.generation};
}

VehicleControlTicket VehicleControlArbiter::ticket(uint32_t vehicleId) const
{
    auto it = mEntries.find(vehicleId);
    if (it == mEntries.end())
        return {};
    return {vehicleId, it->second.generation};
}

void VehicleControlArbiter::unregisterVehicle(uint32_t vehicleId)
{
    mEntries.erase(vehicleId);
}

const VehicleControlArbiter::Entry* VehicleControlArbiter::find(
    VehicleControlTicket ticket) const
{
    auto it = mEntries.find(ticket.vehicleId);
    if (it == mEntries.end() || ticket.generation == 0 ||
        it->second.generation != ticket.generation)
        return nullptr;
    return &it->second;
}

VehicleControlArbiter::Entry* VehicleControlArbiter::find(VehicleControlTicket ticket)
{
    auto it = mEntries.find(ticket.vehicleId);
    if (it == mEntries.end() || ticket.generation == 0 ||
        it->second.generation != ticket.generation)
        return nullptr;
    return &it->second;
}

bool VehicleControlArbiter::claim(VehicleControlTicket ticket,
                                  VehicleControlOwner owner)
{
    Entry* entry = find(ticket);
    if (!entry || owner.kind == VehicleOwnerKind::None || owner.id == 0)
        return false;
    if (entry->owner.kind != VehicleOwnerKind::None && !(entry->owner == owner))
        return false;
    entry->owner = owner;
    return true;
}

bool VehicleControlArbiter::release(VehicleControlTicket ticket,
                                    VehicleControlOwner owner)
{
    Entry* entry = find(ticket);
    if (!entry || !(entry->owner == owner))
        return false;
    entry->owner = {};
    entry->hasAction = false;
    return true;
}

VehicleControlOwner VehicleControlArbiter::owner(VehicleControlTicket ticket) const
{
    const Entry* entry = find(ticket);
    return entry ? entry->owner : VehicleControlOwner{};
}

bool VehicleControlArbiter::submit(VehicleControlTicket ticket,
                                   VehicleControlOwner owner)
{
    Entry* entry = find(ticket);
    if (!entry || !(entry->owner == owner) || entry->frozen)
        return false;
    entry->hasAction = true;
    return true;
}

bool VehicleControlArbiter::setGate(VehicleControlTicket ticket, bool frozen)
{
    Entry* entry = find(ticket);
    if (!entry)
        return false;
    if (frozen) {
        entry->frozen = true;
        entry->hasAction = false;
    } else {
        entry->frozen = false;
    }
    return true;
}

bool VehicleControlArbiter::frozen(VehicleControlTicket ticket) const
{
    const Entry* entry = find(ticket);
    return !entry || entry->frozen;
}

uint32_t VehicleControlArbiter::releaseAll(const VehicleControlTicket* tickets,
                                           uint32_t count)
{
    if (!tickets)
        return 0;
    uint32_t released = 0;
    // Validate the whole barrier before mutating: a stale handle must not let
    // some participants move while others stay frozen.
    for (uint32_t i = 0; i < count; ++i)
        if (!find(tickets[i]))
            return 0;
    for (uint32_t i = 0; i < count; ++i) {
        Entry* entry = find(tickets[i]);
        if (entry->frozen)
            ++released;
        entry->frozen = false;
    }
    return released;
}

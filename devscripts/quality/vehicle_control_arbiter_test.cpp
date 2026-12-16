#include "vehicles/vehicle-control-arbiter.h"
#include <cassert>

int main() {
    VehicleControlArbiter a;
    auto car = a.registerVehicle(7);
    assert(car.generation != 0);
    VehicleControlOwner human{VehicleOwnerKind::Human, 10};
    VehicleControlOwner bot{VehicleOwnerKind::Bot, 20};
    assert(a.claim(car, human));
    assert(!a.claim(car, bot));
    assert(a.submit(car, human));
    assert(!a.submit(car, bot));
    assert(a.setGate(car, true));
    assert(a.frozen(car));
    assert(!a.submit(car, human)); // discards held action
    auto other = a.registerVehicle(8);
    assert(a.claim(other, bot));
    auto cars = new VehicleControlTicket[2]{car, other};
    assert(a.releaseAll(cars, 2) == 1); // only one was frozen
    assert(!a.frozen(car) && !a.frozen(other));
    delete[] cars;
    // A stale generation cannot mutate a replacement vehicle.
    a.unregisterVehicle(7);
    auto replacement = a.registerVehicle(7);
    assert(replacement.generation != car.generation);
    assert(a.owner(replacement).kind == VehicleOwnerKind::None);
    assert(!a.setGate(car, true));
    // A stale participant makes the whole barrier fail without partial release.
    auto left = a.registerVehicle(9), right = a.registerVehicle(10);
    a.setGate(left, true); a.setGate(right, true);
    VehicleControlTicket bad[2]{left, car};
    assert(a.releaseAll(bad, 2) == 0);
    assert(a.frozen(left) && a.frozen(right));
    return 0;
}

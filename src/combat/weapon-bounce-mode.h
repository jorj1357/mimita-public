#pragma once

// Weapon collision response mode owned by weapon-collision-config.h.
// Kept header-light so player.h can carry the mode without pulling the full
// JSON collision configuration parser into every Player consumer.
enum class WeaponBounceMode {
    InheritActor,
    Custom,
    None
};

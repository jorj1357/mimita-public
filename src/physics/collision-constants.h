// 2026-12-26
// Shared collision/world constants and boolean exact-solid identity helpers.
#pragma once

#include <cstdint>

// Absolute sanity limit for one world-space coordinate. The chunk broadphase
// works for any finite position; this only rejects absurd/garbage values before
// they reach integer chunk-coordinate casts, and must stay large enough not to
// clip legitimate large maps (bhop1's spawn is near x = -21855).
inline constexpr float kMaxWorldExtent = 1.0e7f;
inline constexpr float kMaxWorldAABBSize = kMaxWorldExtent * 2.0f;

// Collision solid identity sentinels. These are distinct: a removed/destructible
// solid must not be collidable, while union output is real static collision.
inline constexpr uint32_t kRemovedCollisionSolidId = 0xFFFFFFFFu;
inline constexpr uint32_t kUnionCollisionSolidId = 0xFFFFFFFEu;

// Boolean-authored custom parts are closed triangle shells whose visible hole
// must remain physically open. Their solid IDs live in a reserved high range
// so collision decimation and static face cleanup leave their exact baked
// surface untouched while containment still sees each part as a real solid.
inline constexpr uint32_t kBooleanExactSolidIdBase = 0xFFFF0000u;
inline bool isBooleanExactSolidId(uint32_t id)
{
    return (id & 0xFFFF0000u) == kBooleanExactSolidIdBase &&
           id != kRemovedCollisionSolidId && id != kUnionCollisionSolidId;
}
inline uint32_t makeBooleanExactSolidId(uint32_t sequence)
{
    return kBooleanExactSolidIdBase | (sequence & 0x0000FFFEu);
}

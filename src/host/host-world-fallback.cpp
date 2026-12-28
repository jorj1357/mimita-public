// Resident weak fallback for World aspect-handle lifetimes.
//
// server.cpp (resident cold EXE) stores a World for the game module's world-load
// policy. World implementation moved to game-owned world.cpp during the world
// header decoupling. These weak definitions let the cold EXE link; the game
// generation's strong world.cpp definitions remain the runtime owner.
#include "world/world.h"
#include "world/world-render.h"
#include "world/world-collision.h"
#include "physics/chunk-size.h"

#include <memory>

__attribute__((weak))
WorldRenderHandle::WorldRenderHandle()
    : mImpl(std::make_unique<WorldRenderState>()) {}

__attribute__((weak))
WorldRenderHandle::~WorldRenderHandle() = default;

__attribute__((weak))
WorldRenderHandle::WorldRenderHandle(const WorldRenderHandle& other)
    : mImpl(other.mImpl ? std::make_unique<WorldRenderState>(*other.mImpl) : nullptr) {}

__attribute__((weak))
WorldRenderHandle& WorldRenderHandle::operator=(const WorldRenderHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<WorldRenderState>(*other.mImpl) : nullptr;
    return *this;
}

__attribute__((weak))
WorldRenderHandle::WorldRenderHandle(WorldRenderHandle&& other) noexcept = default;

__attribute__((weak))
WorldRenderHandle& WorldRenderHandle::operator=(WorldRenderHandle&& other) noexcept = default;

__attribute__((weak))
WorldRenderState& WorldRenderHandle::ensure()
{
    if (!mImpl) mImpl = std::make_unique<WorldRenderState>();
    return *mImpl;
}

__attribute__((weak))
const WorldRenderState& WorldRenderHandle::emptyState() const
{
    static const WorldRenderState empty;
    return empty;
}

__attribute__((weak))
WorldCollisionHandle::WorldCollisionHandle()
    : mImpl(std::make_unique<WorldCollisionState>()) {}

__attribute__((weak))
WorldCollisionHandle::~WorldCollisionHandle() = default;

__attribute__((weak))
WorldCollisionHandle::WorldCollisionHandle(const WorldCollisionHandle& other)
    : mImpl(other.mImpl ? std::make_unique<WorldCollisionState>(*other.mImpl) : nullptr) {}

__attribute__((weak))
WorldCollisionHandle& WorldCollisionHandle::operator=(const WorldCollisionHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<WorldCollisionState>(*other.mImpl) : nullptr;
    return *this;
}

__attribute__((weak))
WorldCollisionHandle::WorldCollisionHandle(WorldCollisionHandle&& other) noexcept = default;

__attribute__((weak))
WorldCollisionHandle& WorldCollisionHandle::operator=(WorldCollisionHandle&& other) noexcept = default;

__attribute__((weak))
WorldCollisionState& WorldCollisionHandle::ensure()
{
    if (!mImpl) mImpl = std::make_unique<WorldCollisionState>();
    return *mImpl;
}

__attribute__((weak))
const WorldCollisionState& WorldCollisionHandle::emptyState() const
{
    static const WorldCollisionState empty;
    return empty;
}

__attribute__((weak))
World::World()
    : chunkSize(CHUNK_SIZE) {}

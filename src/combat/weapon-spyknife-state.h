// SpyKnife client/server state and replicated hit results.
// Kept separate from the SpyKnife update API so server state headers do not pull
// the full weapon algorithm interface.
#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "physics/collision-primitives.h"

enum class SpyKnifeAnimState : uint8_t {
    Idle = 0,
    Swinging = 1
};

struct SpyKnifeHitResult {
    uint32_t targetId = 0;
    glm::vec3 hitPosition{0.0f};
    glm::vec3 victimPosition{0.0f};
    glm::vec3 direction{0.0f, 0.0f, 1.0f};
    uint32_t contactTick = 0;
    uint32_t contactId = 0;
    bool targetIsNpc = true;
    float impactSpeed = 0.0f;
    float impactForce = 0.0f;
    float impactDirectness = 0.0f;
    glm::vec3 hitboxCenter{0.0f};
    glm::vec3 hitboxHalfExtents{0.5f};
    glm::vec3 hitboxAxes[3] = {glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1)};
};

struct BladeOBB {
    glm::vec3 center{0.0f};
    glm::vec3 axes[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };
    glm::vec3 halfExtents{0.0f};

    glm::vec3 localToWorld(const glm::vec3& local) const {
        return center + axes[0] * local.x + axes[1] * local.y + axes[2] * local.z;
    }
};

struct SpyKnifeState {
    bool active = false;
    uint32_t swingTick = 0;
    uint32_t attackSequenceId = 0;

    SpyKnifeAnimState animState = SpyKnifeAnimState::Idle;

    Capsule previousBladeCapsule;
    bool hasPreviousBladeCapsule = false;

    BladeOBB prevBladeOBB;
    bool hasPrevBladeOBB = false;

    uint32_t readyTargetId = 0;
    bool hasReadyTarget = false;

    std::unordered_map<uint32_t, float> hitCooldowns;
    std::vector<SpyKnifeHitResult> pendingRemoteHits;
    float networkBatchTimer = 0.0f;
    uint32_t contactSerial = 0;
    uint32_t batchSerial = 0;
};

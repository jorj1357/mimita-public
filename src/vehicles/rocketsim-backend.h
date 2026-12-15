#pragma once

#include "rl_physics/rl_physics_core.h"
#include "rl_physics/rl_simulation.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

struct World;
struct VehicleSpec;
struct VehicleInput;
struct VehicleState;
struct PhysicalEntity;

enum class RLPhysicsBackendKind : uint8_t {
    RocketSim = 0,
    RocketGpu = 1,
};

struct RocketGpuCheckpointProbeResult {
    bool ok = false;
    bool checkpointBitExact = false;
    bool freshRestoreBitExact = false;
    bool resetOk = false;
    bool snapshotReadOnly = false;
    bool fallbackBlocked = false;
    uint64_t ticks = 0;
    uint64_t hashA = 0;
    uint64_t hashB = 0;
    float initialZ = 0.0f;
    float finalX = 0.0f;
    float finalY = 0.0f;
    float finalZ = 0.0f;
    float settleX = 0.0f;
    float settleY = 0.0f;
    float settleZ = 0.0f;
    float settleSpeed = 0.0f;
    bool settleOnGround = false;
    bool stepOwnershipEnforced = false;
    bool stateDigestExact = false;
    bool fullStateLoadExact = false;
    bool diagnosticsAvailable = false;
    uint64_t digestHash = 0;
    uint64_t digestBytes = 0;
    std::string error;
};

// Gate-1 deterministic checkpoint/read-only/fallback probe. Runs on an
// independent temporary RocketGPU instance and never mutates live gameplay.
RocketGpuCheckpointProbeResult runRocketGpuCheckpointProbe();

struct RocketGpuProbeCase {
    std::string name;
    bool pass = false;
    float metricA = 0.0f;
    float metricB = 0.0f;
    std::string detail;
};

// Regression probe for the MiMITA input conversion, real RocketGPU directional
// response, and the authoritative infinite-boost override. Runs on isolated
// temporary simulations and never mutates live gameplay.
struct RocketGpuRegressionProbeResult {
    bool ok = false;
    bool mappingOk = false;
    bool inputDirectionsOk = false;
    bool infiniteBoostOk = false;
    std::vector<RocketGpuProbeCase> inputCases;
    std::vector<RocketGpuProbeCase> boostCases;
    float boostMaxObserved = 0.0f;
    float boostMinWhileInfinite = 0.0f;
    float boostAfterEnableHold = 0.0f;
    float boostAfterDisableHold = 0.0f;
    float boostConsumedAfterDisable = 0.0f;
    std::string error;
};
RocketGpuRegressionProbeResult runRocketGpuRegressionProbe();

// R-RL-BACKEND-OWNER-01: owns the selected external RL physics arena island.
// R-RL-PHYSICS-ISOLATION-01: delegates physics to the isolated production core
// or the production RocketGPU simulation; this class only adapts MiMITA
// entities to and from the selected backend.
class RocketSimBackend {
public:
    static RocketSimBackend& instance();

    void selectBackend(RLPhysicsBackendKind kind);
    RLPhysicsBackendKind selectedBackend() const { return mKind; }
    const char* backendName() const;
    const char* stepOperation() const;
    rl_physics::BackendIdentity backendIdentity() const;
    // Reads the native CarConfig actually applied to the live RocketGPU solver
    // for this vehicle. Returns false until the solver has created the car or
    // when the active backend is not RocketGPU.
    bool appliedNativeCarConfig(uint32_t vehicleId,
                                rl_physics::NativeCarConfig& out,
                                uint64_t& appliedRevision) const;

    bool initialize(const World& world, std::string& error);
    bool ensureCar(const VehicleState& vehicle, const VehicleSpec& spec,
                   const PhysicalEntity& entity, std::string& error);
    void resetCarState(const VehicleState& vehicle,
                       const PhysicalEntity& entity);
    void setInput(uint32_t vehicleId, const VehicleInput& input);
    void setInfiniteBoost(uint32_t vehicleId, bool enabled);
    void ensureBall(const PhysicalEntity& entity);
    void resetBallState(const PhysicalEntity& entity);
    // Targeted authoritative mutations used by host-approved training actions.
    // They never rebuild the arena or disturb any other body.
    bool setBallTrainingState(PhysicalEntity& ball,
                              const glm::vec3& position,
                              const glm::quat& orientation,
                              const glm::vec3& velocity,
                              const glm::vec3& angularVelocity,
                              std::string& error);
    bool setCarTrainingState(VehicleState& vehicle, PhysicalEntity& entity,
                             const glm::vec3& position,
                             const glm::quat& orientation,
                             const glm::vec3& velocity,
                             const glm::vec3& angularVelocity,
                             bool resetState, std::string& error);
    bool stepAndSync(const std::vector<std::pair<uint32_t, PhysicalEntity*>>& cars,
                     PhysicalEntity* ball,
                     std::string& error);
    bool carState(uint32_t vehicleId, rl_physics::CarState& out) const;
    bool ownsEntity(uint32_t entityId) const;
    const std::string& geometryHash() const { return mGeometryHash; }
    size_t geometryTriangleCount() const { return mGeometryTriangleCount; }
    void reset();

private:
    RocketSimBackend() = default;
    ~RocketSimBackend();
    RocketSimBackend(const RocketSimBackend&) = delete;
    RocketSimBackend& operator=(const RocketSimBackend&) = delete;

    struct RocketGpuState;

    bool initializeRocketGpu(std::string& error);
    bool ensureRocketGpuCar(const VehicleState& vehicle,
                            const VehicleSpec& spec,
                            const PhysicalEntity& entity,
                            std::string& error);
    bool stepAndSyncRocketGpu(
        const std::vector<std::pair<uint32_t, PhysicalEntity*>>& cars,
        PhysicalEntity* ball, std::string& error);
    bool createRocketGpuSimulation(std::string& error);

    RLPhysicsBackendKind mKind = RLPhysicsBackendKind::RocketSim;
    bool mInitialized = false;
    const World* mWorld = nullptr;
    std::unique_ptr<rl_physics::Core> mCore;
    std::unique_ptr<RocketGpuState> mRocketGpu;
    std::unordered_map<uint32_t, uint32_t> mEntityByVehicle;
    uint32_t mBallEntityId = 0;
    std::string mGeometryHash;
    size_t mGeometryTriangleCount = 0;
};

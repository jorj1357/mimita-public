#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

struct World;
struct VehicleSpec;
struct VehicleInput;
struct VehicleState;
struct PhysicalEntity;

namespace RocketSim { class Arena; class Car; }
namespace RocketSim { struct CarState; }
class btTriangleMesh;
class btBvhTriangleMeshShape;
class btTriangleInfoMap;

// R-RL-BACKEND-OWNER-01: owns the RocketSim arena island for one RL world.
// MiMITA supplies inputs and mirrors the resulting states for presentation and
// networking; it must not integrate an entity while this backend owns it.
class RocketSimBackend {
public:
    static RocketSimBackend& instance();

    bool initialize(const World& world, std::string& error);
    bool ensureCar(const VehicleState& vehicle, const VehicleSpec& spec,
                   const PhysicalEntity& entity, std::string& error);
    void resetCarState(const VehicleState& vehicle,
                       const PhysicalEntity& entity);
    void setInput(uint32_t vehicleId, const VehicleInput& input);
    void ensureBall(const PhysicalEntity& entity);
    void resetBallState(const PhysicalEntity& entity);
    bool stepAndSync(const std::vector<std::pair<uint32_t, PhysicalEntity*>>& cars,
                     PhysicalEntity* ball,
                     std::string& error);
    bool carState(uint32_t vehicleId, RocketSim::CarState& out) const;
    bool ownsEntity(uint32_t entityId) const;
    const std::string& geometryHash() const { return mGeometryHash; }
    size_t geometryTriangleCount() const { return mGeometryTriangleCount; }
    void reset();

private:
    RocketSimBackend() = default;
    ~RocketSimBackend();
    RocketSimBackend(const RocketSimBackend&) = delete;
    RocketSimBackend& operator=(const RocketSimBackend&) = delete;

    bool mInitialized = false;
    const World* mWorld = nullptr;
    std::unique_ptr<RocketSim::Arena> mArena;
    std::vector<std::unique_ptr<btTriangleMesh>> mTriangleMeshes;
    std::vector<std::unique_ptr<btTriangleInfoMap>> mTriangleInfoMaps;
    std::vector<std::unique_ptr<btBvhTriangleMeshShape>> mTriangleShapes;
    std::unordered_map<uint32_t, RocketSim::Car*> mCars;
    std::unordered_map<uint32_t, uint32_t> mEntityByVehicle;
    uint32_t mBallEntityId = 0;
    std::string mGeometryHash;
    size_t mGeometryTriangleCount = 0;
};


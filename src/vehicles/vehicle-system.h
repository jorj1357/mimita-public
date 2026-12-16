// 2026-10-27
/* purpose
* Own spawned vehicles: spawn/despawn, local seat control, and the fixed-tick
* suspension/tire/drivetrain update. Vehicles are chassis PhysicalEntity bodies
* plus data-driven wheel units; no car-specific physics engine exists.
* Does NOT load JSON (VehicleConfigRegistry owns that), render, or send packets.
*/
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "vehicles/vehicle-control-arbiter.h"
#include "vehicles/vehicle-profile.h"
#include "vehicles/vehicle-types.h"

struct World;
struct VehicleProfile;
struct PhysicalEntity;
class Player;
class Camera;

// Cached broadphase ray query shared by vehicle wheel contact and authoring
// placement. Tests chunk triangles and large world triangles.
bool vehicleRaycastWorld(const World& world, const glm::vec3& origin,
                         const glm::vec3& direction, float maxDistance,
                         float& hitDistance, glm::vec3& hitNormal);

// Live playtest overrides for the RL car. Negative/zero clears and falls back
// to the hot-reloaded profile. Commands: vehicle_sticky, vehicle_dodge.
void setVehicleStickyScaleOverride(float scale);
float vehicleStickyScaleOverride();
void setVehicleDodgeMaxOverride(float radps);
float vehicleDodgeMaxOverride();
void setVehicleDodgeAccelOverride(float pitchAccel, float rollAccel);
float vehicleDodgePitchAccelOverride();
float vehicleDodgeRollAccelOverride();
// Residual dodge-spin damping rate (s^-1). Negative uses the built-in 20/s;
// zero disables the damping. Command: vehicle_cancel.
void setVehicleCancelDamping(float perSecond);
float vehicleCancelDamping();
// Edge/corner righting assist. -1 = profile, 0 = off (1:1 default), 1 = on.
void setVehicleEdgeAssistOverride(int enabled);
int vehicleEdgeAssistOverride();
// Wall/ceiling sticky term override (s^-1 scale). Negative = profile.
void setVehicleStickyWallOverride(float scale);
float vehicleStickyWallOverride();

class VehicleSystem {
public:
    static VehicleSystem& instance();

    bool loadConfig(const std::string& directory = "config/vehicles");
    bool pollReload();
    void registerFixedTick();

    // Active gamemode-selected arcade profile. New vehicles inherit it; an
    // empty id keeps template-only physics.
    void setActiveProfile(const std::string& profileId);
    const std::string& activeProfileId() const { return mActiveProfileId; }
    // A snapshot; callers hold it for the duration of use so a concurrent
    // profile reload can never free it from under them.
    VehicleProfileRegistry::ProfilePtr profileFor(const VehicleState& state) const;

    uint32_t spawn(const std::string& templateId, const glm::mat4& transform,
                   uint32_t driverActorId = 0);
    // Dedicated-server spawn. The chassis gets a replicated network id and is
    // the only body this vehicle advances on the server's shared fixed tick.
    uint32_t spawnAuthoritative(const std::string& templateId,
                                const glm::mat4& transform,
                                uint32_t chassisNetworkId,
                                uint32_t driverActorId = 0);
    // Client mirror. Creates/binds the chassis mirror and a non-simulating
    // VehicleState. Returns false when the template is missing.
    bool spawnMirror(uint32_t vehicleId, const std::string& templateId,
                     uint32_t chassisNetworkId, const glm::mat4& transform,
                     const std::vector<int>& occupants);
    bool despawn(uint32_t vehicleId);
    bool despawnByChassisNetworkId(uint32_t chassisNetworkId);
    void clear();

    VehicleState* find(uint32_t vehicleId);
    const VehicleState* find(uint32_t vehicleId) const;
    VehicleState* findByChassisNetworkId(uint32_t chassisNetworkId);
    const std::vector<VehicleState>& vehicles() const { return mVehicles; }
    std::vector<VehicleState>& vehiclesMutable() { return mVehicles; }

    void setInput(uint32_t vehicleId, const VehicleInput& input);
    // Internal owner-checked writer shared by the human/server and bot paths.
    void applyInput(uint32_t vehicleId, const VehicleInput& input);
    // Stage 1 generic controller ownership. Existing human/direct setInput
    // remains unchanged; bots and scripts use the gated path below.
    VehicleControlTicket controlTicket(uint32_t vehicleId) const;
    bool claimVehicleController(uint32_t vehicleId, VehicleControlOwner owner);
    bool releaseVehicleController(uint32_t vehicleId, VehicleControlOwner owner);
    bool submitVehicleControllerInput(uint32_t vehicleId, VehicleControlOwner owner,
                                      const VehicleInput& input);
    bool setVehicleInputGate(uint32_t vehicleId, bool frozen);
    bool releaseVehicleInputGateAll(const std::vector<uint32_t>& vehicleIds);
    bool vehicleInputFrozen(uint32_t vehicleId) const;
    VehicleControlOwner controlOwnerForScript(uint32_t vehicleId) const;
    bool enterLocalDriver(uint32_t vehicleId, int seat,
                          uint32_t actorId = 1);
    void exitLocalDriver();
    // Server-side occupancy authority.
    bool enterSeat(uint32_t vehicleId, int seat, uint32_t actorId);
    bool exitSeat(uint32_t vehicleId, int seat, uint32_t actorId);
    uint32_t exitSeatByActor(uint32_t actorId);
    bool seatOccupied(uint32_t vehicleId, int seat, uint32_t* actorId = nullptr) const;
    bool seatWorld(uint32_t vehicleId, int seat, glm::vec3& outPosition,
                   glm::vec3& outForward) const;
    bool isDriver(uint32_t vehicleId, uint32_t actorId) const;
    VehicleInput sampleLocalInput();
    // Interaction callback used by the general interaction target.
    bool activateVehicleInteraction(uint32_t vehicleId, const Camera* camera);
    // Nearest local-pilot vehicle within maxDistance (0 when none). One owner
    // for F entry and the vehicle_enter terminal command.
    uint32_t nearestVehicleToLocalPlayer(float maxDistance) const;
    bool hasLocalDriver() const { return mLocalVehicleId != 0; }
    uint32_t localVehicleId() const { return mLocalVehicleId; }
    uint32_t localVehicleEntityId() const;

    // Network seat request bridge. The interaction callback fills this while a
    // multiplayer client is connected; networking sends it until confirmed.
    void requestSeat(uint32_t vehicleId, int seat, bool exit);
    // One owner for the freeplay predictive pass request. The terminal command
    // and the local pad edge both call this; the server owns the throw.
    bool requestArenaBallPass(uint32_t vehicleId, const char* source,
                              uint32_t tick);
    bool hasPendingSeatRequest() const { return mSeatRequestPending; }
    uint32_t pendingSeatVehicleId() const { return mSeatRequestVehicleId; }
    int pendingSeatIndex() const { return mSeatRequestSeat; }
    uint32_t pendingSeatSerial() const { return mSeatRequestSerial; }
    bool pendingSeatIsExit() const { return mSeatRequestExit; }
    void clearSeatRequest();

    // Dedicated-server process has no local presentation/audio and owns
    // authoritative vehicle simulation.
    void setServerProcess(bool server) { mServerProcess = server; }
    bool isServerProcess() const { return mServerProcess; }

    // Despawns every vehicle below killZ. A locally driven occupant is unseated,
    // placed at the void position, and killed through the normal void-death path.
    void checkVoidDeath(Player& player, float killZ);

    // World-space seat pose for the locally controlled vehicle. Returns false
    // when there is no local driver or the vehicle entity is gone.
    bool localSeatWorld(glm::vec3& outPosition, glm::vec3& outForward) const;
    glm::vec3 localVehiclePosition() const;

    // Resets a vehicle to a spawn pose: zero linear/angular velocity, clear
    // jump/flip state, restore boost, and move the chassis immediately. Used by
    // va_car_reset and the arena goal reset.
    bool resetToPose(uint32_t vehicleId, const glm::vec3& position, float yawDegrees);
    // Test-only: clear the rest latch after a server-authoritative pose test so
    // the post-pose landing/rest is measured instead of inheriting the prior
    // sleep counter.
    void resetRestState(uint32_t vehicleId);

    // Fixed-step callback registered with PhysicalEntitySystem. Applies
    // suspension, tire, drag, and drivetrain forces before entity integration.
    void update(float dt, const World& world);

private:
    VehicleSystem() = default;

    uint32_t spawnInternal(const std::string& templateId,
                           const glm::mat4& transform, uint32_t driverActorId,
                           uint32_t chassisNetworkId, bool authoritative);
    VehicleInput readLocalInput(const VehicleState& state);
    // Ball cam is a local presentation preference, so it is polled and applied
    // outside the simulation branch; a networked client owns its car as a
    // server mirror and never reaches the input path in `update`.
    bool pollLocalBallCam(const VehicleState& state, uint32_t tick);
    // D-pad-left freeplay pass edge latch, polled for the local driver.
    void pollLocalPass(const VehicleState& state, uint32_t tick);
    // D-pad-down deterministic wall air-dribble reset, edge latched so every
    // press fires exactly once and repeats identically.
    void pollLocalAirDribble(const VehicleState& state, uint32_t tick);
    void pollLocalTrainingAction(const VehicleState& state, uint32_t tick,
                                 bool held, bool& previous, const char* command);
    void enterNearestLocalVehicle(uint32_t tick);
    // Exit-vehicle key (F) edge latch, polled for the local driver.
    void pollLocalVehicleKey(uint32_t tick);

public:
    // Presentation preferences owned here because they describe the local seat:
    // both default disabled and are toggled from the console.
    bool hudCarAssistEnabled() const { return mHudCarAssist; }
    bool hudSpeedEnabled() const { return mHudSpeed; }
    bool exitPromptEnabled() const { return mExitPrompt; }
    bool manualSeatEnterEnabled() const { return mManualSeatEnter; }
    void setHudCarAssistEnabled(bool on) { mHudCarAssist = on; }
    void setHudSpeedEnabled(bool on) { mHudSpeed = on; }
    void setExitPromptEnabled(bool on) { mExitPrompt = on; }
    void setManualSeatEnterEnabled(bool on) { mManualSeatEnter = on; }
    static bool defaultHudCarAssist() { return false; }
    static bool defaultHudSpeed() { return false; }
    static bool defaultExitPrompt() { return false; }
    // Console/test surfaces for the two profile-policy actions. They use the
    // same code paths as the pad/key, so a scenario proves the effective
    // policy instead of inspecting JSON.
    bool attemptManualSeatEntry(uint32_t tick);
    bool requestArenaAirDribble(uint32_t tick);

private:
    void updateDrivetrain(VehicleState& state, const VehicleSpec& spec, float dt);
    void updateWheel(VehicleState& state, const VehicleSpec& spec,
                     int wheelIndex, float dt, const World& world,
                     const std::vector<int>& candidates);
    void updateChassisAero(VehicleState& state, const VehicleSpec& spec,
                           float dt);
    void updateArcadeControls(VehicleState& state,
                              const VehicleProfile& profile,
                              PhysicalEntity& entity, float dt);

    std::vector<VehicleState> mVehicles;
    VehicleControlArbiter mControlArbiter;
    uint32_t mNextId = 1;
    uint32_t mLocalVehicleId = 0;
    bool mServerProcess = false;
    std::string mActiveProfileId;

    bool mSeatRequestPending = false;
    uint32_t mSeatRequestVehicleId = 0;
    int mSeatRequestSeat = -1;
    uint32_t mSeatRequestSerial = 0;
    bool mSeatRequestExit = false;

    bool mPrevEngineKey = false;
    bool mPrevModeKey = false;
    bool mPrevShiftUpKey = false;
    bool mPrevShiftDownKey = false;
    bool mPrevBallCamHeld = false;
    bool mPrevPassHeld = false;
    bool mPrevAirDribbleHeld = false;
    bool mPrevTakePossessionHeld = false;
    bool mPrevDefendShotHeld = false;
    bool mPrevVehicleKey = false;
    bool mHudCarAssist = false;
    bool mHudSpeed = false;
    bool mExitPrompt = false;
    // Profile policy: F may enter the nearest car. RL profiles disable it so a
    // stray press cannot unseat the freeplay driver. Exiting stays allowed.
    bool mManualSeatEnter = true;
};

// 2026-12-02 build cache repair: content edit forces this TU to rebuild after
// the gen-954 game-DLL link reported engineTickCamera/replayRocketState and the
// gRplx* counters missing. No behavior change.
// Owner spec: docs/specs/vehicles/rl-freeplay-1to1.md#R-RL-CAMERA-LIVE-TUNING-01
#include "entities/player-geometry.h"
#include "entities/player-dimensions.h"
#include "network/schema/packet-gamemode.h"
#include "config.h"
#include "combat/weapon-system.h"
#include "engine/engine-tick-camera.h"
#include "game/window-bridge-module.h"
#include "game/resident-state-module.h"
#include "engine/engine.h"
#include "terminal/terminal-state.h"
#include "mapeditor/map-editor.h"
#include "replay/replay-world.h"
#include "replay/replay-frame-provider.h"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <glm/gtx/quaternion.hpp>
#include <functional>
#include <GLFW/glfw3.h>
#include "camera.h"
#include "camera-collision-probe.h"
#include "render/camera-world-occlusion.h"
#include "gamemode/arena-ball.h"
#include "physics/physical-entity.h"
#include "input/scenario-input.h"
#include "input/input-poll.h"
#include "input/gamepad-input.h"
#include "motion/motion-policy.h"
#include "tools/aim-tool-runtime.h"

#include <fstream>
#include <nlohmann/json.hpp>
#include "utils/json-comments.h"

namespace {

// Rocket League vehicle camera tuning, live-reloaded from
// config/cameras/vehicle-camera.json. Presentation only.
struct VehicleCameraSettings
{
    uint64_t revision = 0;
    float distanceM = 2.20f;
    float heightM = 0.90f;
    float pitchDeg = -7.0f;
    float fovDeg = 110.0f;
    // Positional stiffness owns follow-target lag only. 1.0 = no lag.
    float stiffness = 1.0f;
    // Rotational stiffness owns yaw/pitch alignment independently. 1.0 =
    // immediate alignment to the selected look target.
    float rotationalStiffness = 1.0f;
    // 0 = look where the car points; 1 = velocity-blended travel look.
    float velocityInfluence = 0.0f;
    // How much the support normal replaces world-up for the camera frame.
    float surfaceUpBlend = 1.0f;
    // Prefer the existing world proximity-fade shader over pushing the chase
    // camera toward the car when world geometry is between them.
    bool occlusionFade = true;
    // Rocket League stiffness is expressed in car lengths of trailing at top
    // speed: 1.0 glued, 0.5 three lengths, 0.0 six. Six Octane bodies
    // (1.18 m) is 7.08 m; the profile top speed is 23 m/s.
    float stiffnessLagMaxM = 7.08f;
    float topSpeedMps = 23.0f;
    float transitionSpeed = 10.0f;
    float swivelSpeed = 10.0f;
    float ballCamSnap = 0.5f;
    float momentumRate = 4.0f;
    float ballCamMinRate = 1.2f;
    float ballCamMaxRate = 16.0f;
    float swivelReturnRate = 2.5f;
    float swivelMaxYawDeg = 110.0f;
    float swivelMaxPitchDeg = 55.0f;
    float swivelYawRateDeg = 120.0f;
    float swivelPitchRateDeg = 80.0f;
    float lookBehindYawDeg = 180.0f;
    // A separate ball-cam body, so the ball can sit below the car without the
    // camera dropping into the floor or hiding the chassis.
    float ballCamDistanceM = 2.60f;
    float ballCamHeightM = 1.20f;
    float ballCamPitchDeg = -5.0f;
    float ballCamFovDeg = 110.0f;
    float ballCamStiffness = 1.0f;
    float ballCamRotationalStiffness = 1.0f;
    float ballCamMinCarDistanceM = 1.40f;
    bool ballCamKeepCarInView = true;
    float ballCamMinCarScreenMargin = 0.12f;
    // R-RL-CAMERA-NEAR-BALL-01: close-ball framing. The configured base pitch
    // is respected and a bounded extra downward pitch blends in as the ball
    // gets close, so the car stays in the bottom third and the ball toward the
    // top third. All values are live JSON.
    float ballCamNearDistanceM = 4.0f;
    float ballCamNearFalloffM = 2.0f;
    float ballCamNearExtraPitchDeg = -18.0f;
    float ballCamNearResponsePerSec = 8.0f;
    float ballCamCarBottomFraction = 0.33f;
    float ballCamBallTopFraction = 0.33f;
    float minCarDistanceM = 1.40f;
    float collisionPushbackM = 0.30f;
    float collisionMinDistanceM = 0.90f;
    float collisionResponseInPerSec = 12.0f;
    float collisionResponseOutPerSec = 7.0f;
    float distanceResponsePerSec = 18.0f;
    float surfaceUpResponsePerSec = 12.0f;
    // Surface-up smoothing is an angle rotation, not a component mix: two
    // opposing support normals (floor -> ceiling) mix through zero and made the
    // camera snap. The step cap bounds the per-frame rotation during a seam or
    // support-normal switch.
    float surfaceUpMaxStepDegPerSec = 120.0f;
    // Airborne framing: keep roll locked to world up, but let the view pitch
    // with the car so a flip reads as a flip. 0 = old fixed pitch.
    float airPitchFollow = 0.35f;
    float airPitchMaxDeg = 45.0f;
    bool keepCarInView = true;
    float minCarScreenMargin = 0.12f;
    // Presentation budget: the camera may follow the car, but its own motion
    // around the car and its angular turn are capped so the view feels
    // consistent instead of snapping. Collision/respawn may bypass the linear
    // budget; the angular budget still applies.
    float maxRelativeSpeedMps = 6.0f;
    float maxAngularSpeedDegPerSec = 360.0f;
};

const VehicleCameraSettings& vehicleCameraSettings()
{
    static VehicleCameraSettings settings;
    static std::filesystem::file_time_type lastWrite{};
    static bool loaded = false;
    static uint64_t nextRevision = 0;
    constexpr const char* kPath = "config/cameras/vehicle-camera.json";
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (loaded && (ec || writeTime == lastWrite))
        return settings;
    loaded = true;
    lastWrite = writeTime;
    const VehicleCameraSettings previous = settings;
    const bool hadValidConfig = settings.revision != 0;
    settings = VehicleCameraSettings{};
    bool parsed = false;
    std::ifstream file(kPath);
    if (file.is_open())
    {
        try
        {
            const nlohmann::json root = parseJsonConfig(file);
            if (root.is_object())
            {
                settings.distanceM = root.value("distanceM", settings.distanceM);
                settings.heightM = root.value("heightM", settings.heightM);
                settings.pitchDeg = root.value("pitchDeg", settings.pitchDeg);
                settings.fovDeg = root.value("fovDeg", settings.fovDeg);
                settings.stiffness = root.value(
                    "positionalStiffness",
                    root.value("stiffness", settings.stiffness));
                settings.rotationalStiffness = root.value(
                    "rotationalStiffness", settings.rotationalStiffness);
                settings.velocityInfluence = root.value(
                    "velocityInfluence", settings.velocityInfluence);
                settings.surfaceUpBlend = root.value(
                    "surfaceUpBlend", settings.surfaceUpBlend);
                settings.occlusionFade = root.value(
                    "occlusionFade", settings.occlusionFade);
                settings.stiffnessLagMaxM = root.value(
                    "stiffnessLagMaxM", settings.stiffnessLagMaxM);
                settings.topSpeedMps = root.value(
                    "topSpeedMps", settings.topSpeedMps);
                settings.transitionSpeed = root.value(
                    "transitionSpeed", settings.transitionSpeed);
                settings.swivelSpeed = root.value(
                    "swivelSpeed", settings.swivelSpeed);
                settings.ballCamSnap =
                    root.value("ballCamSnap", settings.ballCamSnap);
                settings.momentumRate =
                    root.value("momentumRate", settings.momentumRate);
                settings.ballCamMinRate =
                    root.value("ballCamMinRate", settings.ballCamMinRate);
                settings.ballCamMaxRate =
                    root.value("ballCamMaxRate", settings.ballCamMaxRate);
                settings.swivelReturnRate = root.value(
                    "swivelReturnRate", settings.swivelReturnRate);
                settings.swivelMaxYawDeg = root.value(
                    "swivelMaxYawDeg", settings.swivelMaxYawDeg);
                settings.swivelMaxPitchDeg = root.value(
                    "swivelMaxPitchDeg", settings.swivelMaxPitchDeg);
                settings.swivelYawRateDeg = root.value(
                    "swivelYawRateDeg", settings.swivelYawRateDeg);
                settings.swivelPitchRateDeg = root.value(
                    "swivelPitchRateDeg", settings.swivelPitchRateDeg);
                settings.lookBehindYawDeg = root.value(
                    "lookBehindYawDeg", settings.lookBehindYawDeg);
                settings.minCarDistanceM = root.value(
                    "minCarDistanceM", settings.minCarDistanceM);
                const auto readBounded = [&root](const char* key,
                                                  float fallback,
                                                  float minimum,
                                                  float maximum) {
                    const float value = root.value(key, fallback);
                    return std::isfinite(value)
                        ? std::clamp(value, minimum, maximum) : fallback;
                };
                settings.collisionPushbackM = readBounded(
                    "collisionPushbackM", settings.collisionPushbackM,
                    0.05f, 1.0f);
                settings.collisionMinDistanceM = readBounded(
                    "collisionMinDistanceM", settings.collisionMinDistanceM,
                    0.30f, 3.0f);
                settings.collisionResponseInPerSec = readBounded(
                    "collisionResponseInPerSec",
                    settings.collisionResponseInPerSec, 0.1f, 60.0f);
                settings.collisionResponseOutPerSec = readBounded(
                    "collisionResponseOutPerSec",
                    settings.collisionResponseOutPerSec, 0.1f, 60.0f);
                settings.distanceResponsePerSec = readBounded(
                    "distanceResponsePerSec", settings.distanceResponsePerSec,
                    0.1f, 60.0f);
                settings.surfaceUpResponsePerSec = readBounded(
                    "surfaceUpResponsePerSec",
                    settings.surfaceUpResponsePerSec, 0.1f, 60.0f);
                settings.surfaceUpMaxStepDegPerSec = readBounded(
                    "surfaceUpMaxStepDegPerSec",
                    settings.surfaceUpMaxStepDegPerSec, 1.0f, 720.0f);
                settings.airPitchFollow = readBounded(
                    "airPitchFollow", settings.airPitchFollow, 0.0f, 1.0f);
                settings.airPitchMaxDeg = readBounded(
                    "airPitchMaxDeg", settings.airPitchMaxDeg, 0.0f, 89.0f);
                settings.keepCarInView = root.value(
                    "keepCarInView", settings.keepCarInView);
                settings.minCarScreenMargin = root.value(
                    "minCarScreenMargin", settings.minCarScreenMargin);
                settings.maxRelativeSpeedMps = root.value(
                    "maxRelativeSpeedMps", settings.maxRelativeSpeedMps);
                settings.maxAngularSpeedDegPerSec = root.value(
                    "maxAngularSpeedDegPerSec",
                    settings.maxAngularSpeedDegPerSec);
                if (root.contains("ballCam") &&
                    root["ballCam"].is_object())
                {
                    const auto& ballCam = root["ballCam"];
                    settings.ballCamDistanceM = ballCam.value(
                        "distanceM", settings.ballCamDistanceM);
                    settings.ballCamHeightM = ballCam.value(
                        "heightM", settings.ballCamHeightM);
                    settings.ballCamPitchDeg = ballCam.value(
                        "pitchDeg", settings.ballCamPitchDeg);
                    settings.ballCamFovDeg = ballCam.value(
                        "fovDeg", settings.ballCamFovDeg);
                    settings.ballCamStiffness = ballCam.value(
                        "stiffness", settings.ballCamStiffness);
                    settings.ballCamRotationalStiffness = ballCam.value(
                        "rotationalStiffness",
                        settings.ballCamRotationalStiffness);
                    settings.ballCamMinCarDistanceM = ballCam.value(
                        "minCarDistanceM", settings.ballCamMinCarDistanceM);
                    settings.ballCamKeepCarInView = ballCam.value(
                        "keepCarInView", settings.ballCamKeepCarInView);
                    settings.ballCamMinCarScreenMargin = ballCam.value(
                        "minCarScreenMargin", settings.ballCamMinCarScreenMargin);
                    settings.ballCamNearDistanceM = ballCam.value(
                        "nearBallDistanceM", settings.ballCamNearDistanceM);
                    settings.ballCamNearFalloffM = ballCam.value(
                        "nearBallFalloffM", settings.ballCamNearFalloffM);
                    settings.ballCamNearExtraPitchDeg = ballCam.value(
                        "nearBallExtraPitchDeg",
                        settings.ballCamNearExtraPitchDeg);
                    settings.ballCamNearResponsePerSec = ballCam.value(
                        "nearBallResponsePerSec",
                        settings.ballCamNearResponsePerSec);
                    settings.ballCamCarBottomFraction = ballCam.value(
                        "carBottomFraction",
                        settings.ballCamCarBottomFraction);
                    settings.ballCamBallTopFraction = ballCam.value(
                        "ballTopFraction", settings.ballCamBallTopFraction);
                }
                parsed = true;
                settings.stiffness = std::clamp(settings.stiffness, 0.0f, 1.0f);
                settings.rotationalStiffness =
                    std::clamp(settings.rotationalStiffness, 0.0f, 1.0f);
                settings.velocityInfluence =
                    std::clamp(settings.velocityInfluence, 0.0f, 1.0f);
                settings.surfaceUpBlend =
                    std::clamp(settings.surfaceUpBlend, 0.0f, 1.0f);
                settings.ballCamStiffness =
                    std::clamp(settings.ballCamStiffness, 0.0f, 1.0f);
                settings.ballCamRotationalStiffness =
                    std::clamp(settings.ballCamRotationalStiffness, 0.0f, 1.0f);
                settings.revision = ++nextRevision;
            }
        }
        catch (...)
        {
            // Preserve the last known-good presentation config on a bad edit.
            settings = hadValidConfig ? previous : VehicleCameraSettings{};
        }
    }
    if (!parsed && hadValidConfig)
        settings = previous;
    return settings;
}

// Stiffness follow state. It lives here, outside the localVehicle block,
// because the seated third-person camera branch is a sibling of that block.
glm::vec3 sVehicleCameraFollowTarget{0.0f};
glm::vec3 sVehicleSurfaceUp{0.0f, 0.0f, 1.0f};
bool sVehicleCameraFollowInitialised = false;
uint32_t sVehicleCameraLastVehicleId = 0;
float sVehicleCameraFollowLogTimer = 0.0f;
float sSmoothedVehicleCameraDistance = 2.2f;
bool sVehicleCameraDistanceInitialised = false;

} // namespace
#include "world/world.h"
#include "entities/player.h"
#include <algorithm>
#include "entities/player-avatar-animations.h"
#include "entities/aimbody-config.h"
#include "entities/aim-fov.h"
#include "gamemode/gamemode.h"
#include "network/community-match-client.h"
#include "npc/npc.h"
#include "physics/physics-debug-movement.h"
#include "audio/audio.h"
#include "audio/hitmarker-audio.h"
#include "effects/effect-part.h"
#include "effects/cosmetic-effect-presets.h"
// Owner spec: docs/specs/effects/effects.md#R-HITFX-IMPACT-TICK-01
#include "effects/hit-effects.h"
#include "replay/replay.h"
#include "replay/replay-camera.h"
#include "replay/replay-editor.h"
#include "replay/replay-export.h"
#include "gui/hud/chat-bubble.h"
#include "gui/hud/chat-history.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/pause-menu.h"
#include "ui/hitmarker.h"
#include "config/player-settings.h"
#include "config/camera-config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "debug/jitter-probe.h"
#include "debug/debug-visuals.h"
#include "game/duel.h"
#include "network/community-match-client.h"
#include "network/multiplayer-context.h"
#include "network/actor-match.h"
#include "devtools/terminal.h"
#include "input/input-commands.h"
#include "input/mouse-lock.h"
#include "input/input-router.h"
#include "game/game-state.h"
#include "physics/physical-entity.h"
#include "combat/projectile-render.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-rocket-launcher.h"
#include "combat/weapon-runtime.h"
#include "ragdoll/ragdoll-mode.h"
#include "vehicles/vehicle-system.h"
#include "ragdoll/ragdoll-mode-config.h"
// Presentation anchor for the local camera (issue-7c963343e9bf).
// The camera was anchored to the fixed-tick player position, so at any render
// rate it could only occupy ~60 distinct positions per second (measured: 55-61
// distinct positions per second across 96-316 frames). Interpolate the anchor on
// the same alpha the pose uses so the view advances continuously. Physics, hit
// poses and the fixed-tick simulation are unchanged. A step larger than the
// existing 8-unit pose guard is a teleport and is not interpolated.
// Measured before this change (generation 1230): 55-61 distinct camera positions
// per second while 62-316 frames rendered. The previous build attempt compiled
// this file and then failed in src/vehicles/vehicle-system.cpp, so the object was
// already cached; this comment marks the retry that must publish it.
static glm::vec3 localCameraAnchor(const Player& player)
{
    static std::uint64_t sAnchorTick = ~0ull;
    static glm::vec3 sAnchorPrev{0.0f};
    static glm::vec3 sAnchorCurrent{0.0f};
    static bool sAnchorHasPrev = false;
    static bool sAnchorHasAny = false;
    if (player.movementSimulationTick != sAnchorTick) {
        if (sAnchorHasAny) {
            sAnchorPrev = sAnchorCurrent;
            sAnchorHasPrev = true;
        }
        sAnchorCurrent = player.pos;
        sAnchorTick = player.movementSimulationTick;
        sAnchorHasAny = true;
    } else {
        sAnchorCurrent = player.pos;
    }
    if (!sAnchorHasPrev)
        return sAnchorCurrent;
    if (glm::length(sAnchorCurrent - sAnchorPrev) > 8.0f)
        return sAnchorCurrent;
    const float alpha = std::clamp(animationRenderAlpha(), 0.0f, 1.0f);
    return glm::mix(sAnchorPrev, sAnchorCurrent, alpha);
}



extern DuelManager gDuelManager;

// HitBurstEffect reconstruction from replay events
extern int gGlobalTick;

// Export debug effect counters (declared extern in replay-export.h)
int gRplxImpactWorldCount = 0;
int gRplxHitBurstCount = 0;
int gRplxDebrisBlockCount = 0;
int gRplxEffectDuplicateCount = 0;
static std::string gRplxLastEffectKey;
static RocketLauncherState gReplayRocketState;
static std::unordered_set<uint64_t> gReplayRocketEvents;
static uint32_t gReplayRocketLastTick = 0;
static uint32_t gReplayRocketSimTick = 0;
static WeaponRuntime gReplayRocketRuntime;

// Read-only accessor used by the render tick for replay rocket ghosts.
// Kept here so the launcher state stays owned by this translation unit.
const RocketLauncherState& replayRocketState() { return gReplayRocketState; }

static void syncPlayerYawFromCamera(Player& player, const Camera& camera)
{
    if (player.dead) return;
    if (CamConfig::instance().effectiveData().orientationMode == "head_world") {
        player.yaw = camera.yaw;
        return;
    }
    glm::vec2 flat(camera.front.x, camera.front.y);
    if (glm::length(flat) > 0.0001f) {
        flat = glm::normalize(flat);
        player.yaw = glm::degrees(std::atan2(flat.y, flat.x));
    }
}

static void logRotationDebug(const Player& player, const Camera& camera, float dt)
{
    if (!DebugConfig::DEBUG_ROTATION) return;
    static float timer = 0.0f;
    timer -= dt;
    if (timer > 0.0f) return;
    timer = 0.25f;

    float cameraYaw = camera.yaw;
    float rootYaw = player.yaw;
    float capsuleYaw = 0.0f;
    glm::vec3 capsuleFwd = player.geometry().movementCapsule.rotation * glm::vec3(0.0f, 1.0f, 0.0f);
    if (glm::length(capsuleFwd) > 0.0001f)
        capsuleYaw = glm::degrees(std::atan2(capsuleFwd.y, capsuleFwd.x));

    float aimYaw = 0.0f;
    if (player.hasAimData) {
        glm::vec3 flatAim = glm::normalize(glm::vec3(player.aimDirection.x, player.aimDirection.y, 0.0f));
        aimYaw = glm::degrees(std::atan2(flatAim.y, flatAim.x) - glm::radians(rootYaw));
    }

    Debug::log(Debug::Category::General,
        "[ROTATION] cameraYaw=%.2f rootYaw=%.2f capsuleYaw=%.2f aimYaw=%.2f diff(cam-root)=%.2f diff(root-cap)=%.2f\n",
        cameraYaw, rootYaw, capsuleYaw, aimYaw, cameraYaw - rootYaw, rootYaw - capsuleYaw);
}

// Helper: log camera state to structured logger during export
static void logModeState(const char* eventId, const char* stage)
{
    if (!isReplayExportActive()) return;
    if (!StructuredLogger::instance().shouldLog(
            StructuredCategory::Camera, StructuredLevel::Trace)) return;
    StructuredLogger::Entry e;
    e.category = StructuredCategory::Camera;
    e.level = StructuredLevel::Trace;
    e.eventId = eventId;
    e.correlationId = "REPLAY";
    e.reason = stage;
    e.sourceFile = __FILE__;
    e.sourceLine = __LINE__;
    e.functionName = __FUNCTION__;
    e.numericKeys = {"freecam", "cameraMode"};
    e.numericExpected = {
        gReplayEditor.freecam ? 1.0 : 0.0,
        (double)(int)REPLAY_PLAYER.cameraController().mode()
    };
    e.numericActual = e.numericExpected;
    StructuredLogger::instance().write(e);
}

// Coupling diagnostic: measures how much orientation changes per unit of
// position movement. In a correct system, this should be near-zero unless
// an orientation keyframe intentionally changes the rotation.
static void logCouplingDiagnostic(const Camera& cam, uint32_t tick)
{
    if (!isReplayExportActive()) return;
    if (!StructuredLogger::instance().shouldLog(
            StructuredCategory::Camera, StructuredLevel::Trace)) return;
    static glm::vec3 prevPos(0,0,0);
    static glm::vec3 prevFront(0,0,0);
    static bool firstFrame = true;
    if (firstFrame) {
        prevPos = cam.pos;
        prevFront = cam.front;
        firstFrame = false;
        return;
    }
    glm::vec3 dPos = cam.pos - prevPos;
    float distMoved = glm::length(dPos);
    if (distMoved < 0.001f) { prevPos = cam.pos; prevFront = cam.front; return; }
    float dotFwd = glm::clamp(glm::dot(cam.front, prevFront), -1.0f, 1.0f);
    float angleDelta = glm::degrees(std::acos(dotFwd));
    float coupling = angleDelta / distMoved;
    if (coupling > 0.01f) {
        StructuredLogger::Entry e;
        e.category = StructuredCategory::Camera;
        e.level = StructuredLevel::Important;
        e.eventId = "CAM_COUPLING";
        e.correlationId = "REPLAY_FRAME_" + std::to_string(tick);
        e.reason = "Position/rotation coupling detected";
        e.sourceFile = __FILE__;
        e.sourceLine = __LINE__;
        e.functionName = __FUNCTION__;
        e.tick = tick;
        e.numericKeys = {"angleDelta","distMoved","coupling"};
        e.numericExpected = {0.0, 0.0, 0.0}; // Expected: no coupling
        e.numericActual = {angleDelta, distMoved, coupling};
        e.tolerance = 0.01;
        StructuredLogger::instance().write(e);
    }
    prevPos = cam.pos;
    prevFront = cam.front;
}

// Helper: log camera state to structured logger during export
static void logCameraState(const Camera& cam, uint32_t tick,
    const char* eventId, const char* reason)
{
    if (!isReplayExportActive()) return;
    float ey = glm::radians(cam.yaw);
    float ep = glm::radians(cam.pitch);
    glm::vec3 expFront = glm::normalize(glm::vec3(
        std::cos(ey) * std::cos(ep),
        std::sin(ey) * std::cos(ep),
        std::sin(ep)));
    StructuredLogger::Entry e;
    e.category = StructuredCategory::Camera;
    e.level = StructuredLevel::Trace;
    e.eventId = eventId;
    e.correlationId = "REPLAY_FRAME_" + std::to_string(tick);
    e.reason = reason;
    e.sourceFile = __FILE__;
    e.sourceLine = __LINE__;
    e.functionName = __FUNCTION__;
    e.tick = tick;
    e.frame = tick;
    e.numericKeys = {"pos_x","pos_y","pos_z",
        "front_x","front_y","front_z",
        "right_x","right_y","right_z",
        "up_x","up_y","up_z",
        "exp_front_x","exp_front_y","exp_front_z",
        "yaw","pitch","roll","fov"};
    e.numericExpected = {(double)cam.pos.x,(double)cam.pos.y,(double)cam.pos.z,
        (double)expFront.x,(double)expFront.y,(double)expFront.z,
        (double)cam.right.x,(double)cam.right.y,(double)cam.right.z,
        (double)cam.up.x,(double)cam.up.y,(double)cam.up.z,
        (double)expFront.x,(double)expFront.y,(double)expFront.z,
        (double)cam.yaw,(double)cam.pitch,(double)cam.roll,(double)cam.fov};
    e.numericActual = {(double)cam.pos.x,(double)cam.pos.y,(double)cam.pos.z,
        (double)cam.front.x,(double)cam.front.y,(double)cam.front.z,
        (double)cam.right.x,(double)cam.right.y,(double)cam.right.z,
        (double)cam.up.x,(double)cam.up.y,(double)cam.up.z,
        (double)cam.front.x,(double)cam.front.y,(double)cam.front.z,
        (double)cam.yaw,(double)cam.pitch,(double)cam.roll,(double)cam.fov};
    e.tolerance = 0.001;
    StructuredLogger::instance().write(e);
}

// Rotate a unit vector toward another along the shortest arc, capped at `deg`.
// `axisHint` only disambiguates the exact-antiparallel case (a support jump
// from floor straight to ceiling); real transitions pass through the wall, so
// the axis comes from the actual cross product.
glm::vec3 rotateUnitToward(const glm::vec3& from, const glm::vec3& to,
                           float deg, const glm::vec3& axisHint)
{
    const glm::vec3 a = glm::normalize(from);
    const glm::vec3 b = glm::normalize(to);
    const float dot = glm::clamp(glm::dot(a, b), -1.0f, 1.0f);
    const float angle = glm::degrees(std::acos(dot));
    if (angle < 1e-4f)
        return b;
    glm::vec3 axis = glm::cross(a, b);
    if (glm::length(axis) < 1e-4f)
    {
        axis = glm::cross(a, axisHint);
        if (glm::length(axis) < 1e-4f)
            axis = glm::cross(a, glm::vec3(1.0f, 0.0f, 0.0f));
        if (glm::length(axis) < 1e-4f)
            axis = glm::cross(a, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    axis = glm::normalize(axis);
    const float step = glm::radians(glm::min(angle, std::max(0.0f, deg)));
    return glm::normalize(glm::angleAxis(step, axis) * a);
}

void engineTickCamera(Engine& engine, float dt)
{
    Player& player = THE_PLAYER;
    Camera& camera = THE_CAMERA;
    World& world = THE_WORLD;
    NpcSystem& npcSystem = THE_NPC_SYSTEM;
    WeaponSystem& weapons = THE_WEAPONS;
    bool& freecamEnabled = FREECAM_ENABLED;
    GameState& gameState = GAME_STATE;
    auto& gReplayPlayer = REPLAY_PLAYER;
    auto& gReplayCameraMgr = REPLAY_CAMERA_MGR;
    auto& gReplayChatStates = REPLAY_CHAT_STATES;
    auto& mpContext = MP_CONTEXT;

    MapEditor::instance().updateInput(engine.window(), dt);
    {
        static bool previousLock = MouseLock::locked();
        static bool initialLockApplied = false;
        const bool nowLocked = MouseLock::locked();
        if (!initialLockApplied) {
            initialLockApplied = true;
            InputRouter::setPointerLock(nowLocked);
        }
        if (nowLocked != previousLock) {
            previousLock = nowLocked;
            camera.firstMouse = true;
            InputRouter::setPointerLock(nowLocked);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Camera, StructuredLevel::Important,
                "input.pointer-lock", "input", "L toggled gameplay pointer lock", 0,
                nlohmann::json{{"locked", nowLocked},
                               {"cursor_mode", mimita::game::hostCursorMode()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        camera.ignoreHostMouse = !nowLocked;
    }
    InputRouter::applyPendingLook(camera);

    // Keyboard camera controls are local presentation/input intent. Arrow
    // left/right turn smoothly; Shift+Comma/Period snap to the next 45-degree
    // world-yaw alignment. Keep them out of replay and editor camera modes.
    const bool keyboardCameraControl =
        InputCommandSystem::instance().isKeyboardEnabled() &&
        InputRouter::gameWindowFocused() &&
        !MapEditor::instance().active() && !REPLAY_PLAYER.isPlaying() &&
        !freecamEnabled;
    if (keyboardCameraControl) {
        static bool leftWasDown = false;
        static bool rightWasDown = false;
        static bool alignLeftWasDown = false;
        static bool alignRightWasDown = false;
        const bool leftDown = InputRouter::keyDown(GLFW_KEY_LEFT);
        const bool rightDown = InputRouter::keyDown(GLFW_KEY_RIGHT);
        const bool shiftDown = InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
                               InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT);
        const bool alignLeftDown = shiftDown &&
                                   InputRouter::keyDown(GLFW_KEY_COMMA);
        const bool alignRightDown = shiftDown &&
                                    InputRouter::keyDown(GLFW_KEY_PERIOD);
        const float yawBefore = camera.yaw;
        if (alignLeftDown && !alignLeftWasDown) {
            camera.yaw = std::round(camera.yaw / 45.0f) * 45.0f - 45.0f;
        } else if (alignRightDown && !alignRightWasDown) {
            camera.yaw = std::round(camera.yaw / 45.0f) * 45.0f + 45.0f;
        } else if (!shiftDown) {
            constexpr float kArrowTurnDegreesPerSecond = 120.0f;
            const float direction = (rightDown ? 1.0f : 0.0f) -
                                    (leftDown ? 1.0f : 0.0f);
            camera.yaw += direction * kArrowTurnDegreesPerSecond *
                          std::max(0.0f, dt);
        }
        const bool alignApplied =
            (alignLeftDown && !alignLeftWasDown) ||
            (alignRightDown && !alignRightWasDown);
        if ((alignApplied || (leftDown && !leftWasDown) ||
             (rightDown && !rightWasDown)) &&
            StructuredLogger::instance().shouldLog(
                StructuredCategory::Camera, StructuredLevel::Important)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Camera, StructuredLevel::Important,
                "camera.keyboard_control", "keyboard-camera",
                alignApplied ? "camera yaw aligned by keyboard" :
                               "smooth keyboard camera turn started",
                static_cast<int>(player.movementSimulationTick),
                nlohmann::json{{"control", alignApplied
                    ? ((alignLeftDown && !alignLeftWasDown) ? "align_left_45" : "align_right_45")
                    : ((rightDown && !rightWasDown) ? "turn_right" : "turn_left")},
                    {"yaw_before_degrees", yawBefore},
                    {"yaw_after_degrees", camera.yaw},
                    {"turn_rate_degrees_per_second", 120.0f},
                    {"aligned_to_world_45_degree_grid", alignApplied}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        leftWasDown = leftDown;
        rightWasDown = rightDown;
        alignLeftWasDown = alignLeftDown;
        alignRightWasDown = alignRightDown;
    }

    if (InputCommandSystem::instance().isKeyboardEnabled())
        applyDebugMovement(player, engine.window(), camera, dt);

    const auto camCfg = CamConfig::instance().effectiveData();
    if (MimitaNet::CommunityMatchClient::instance().forceFirstPerson())
        camera.thirdPerson = false;
    // Bounded evidence that the bodycam policy reached the camera module and
    // which first-person branch owns the pose this second.
    {
        static double lastBodycamPathTrace = -1.0;
        const double now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count() / 1000.0;
        if (lastBodycamPathTrace < 0.0 || now - lastBodycamPathTrace >= 1.0) {
            lastBodycamPathTrace = now;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Camera, StructuredLevel::Important,
                "camera.bodycam.path", "bodycam",
                "bodycam camera path and spring ownership", 0,
                nlohmann::json{
                    {"third_person", camera.thirdPerson},
                    {"force_first_person",
                        MimitaNet::CommunityMatchClient::instance().forceFirstPerson()},
                    {"ragdoll_active", RagdollModeSystem::instance().isActive()},
                    {"ragdoll_aim_active", RagdollModeSystem::instance().aimActive()},
                    {"orientation_mode", camCfg.orientationMode},
                    {"bodycam_override",
                        CamConfig::instance().bodycamOverride().has_value()},
                    {"camconfig_ptr", reinterpret_cast<std::uintptr_t>(
                        &CamConfig::instance())}});
        }
    }
    camera.decayPunch(dt);
    const WeaponDefinition* recoilDef = weapons.getCurrentDef(player);
    camera.decayWeaponRecoil(
        dt,
        recoilDef && recoilDef->recoilDefinition.enabled
            ? recoilDef->recoilDefinition.cameraRecoveryRate
            : 12.0f);
    camera.updateCameraSway(dt, camCfg.cameraSwaySpringStiffness,
                            camCfg.cameraSwaySpringDamping,
                            camCfg.cameraSwayMaxPitch, camCfg.cameraSwayMaxRoll);
    static uint64_t lastLandingSwayTick = 0;
    if (camCfg.cameraSwayEnabled && player.ground.didLand &&
        player.movementSimulationTick != lastLandingSwayTick &&
        player.ground.landingImpactSpeed > camCfg.cameraSwayLandingThreshold) {
        lastLandingSwayTick = player.movementSimulationTick;
        const float intensity = std::clamp(
            (player.ground.landingImpactSpeed - camCfg.cameraSwayLandingThreshold) /
                std::max(1.0f, 5.0f - camCfg.cameraSwayLandingThreshold), 0.0f, 1.0f);
        camera.addCameraSwayImpulse(
            camCfg.cameraSwayLandingPitchImpulse * camCfg.cameraSwayAmount * intensity,
            camCfg.cameraSwayLandingRollImpulse * camCfg.cameraSwayAmount * intensity);
        Debug::logThrottled(Debug::Category::General, "camera-landing-sway", 0.25f,
            "[CAM SWAY] landing tick=%llu impact=%.3f threshold=%.3f intensity=%.3f amount=%.3f pitch=%.3f roll=%.3f stiffness=%.3f damping=%.3f\n",
            (unsigned long long)player.movementSimulationTick,
            player.ground.landingImpactSpeed, camCfg.cameraSwayLandingThreshold,
            intensity, camCfg.cameraSwayAmount,
            camCfg.cameraSwayLandingPitchImpulse, camCfg.cameraSwayLandingRollImpulse,
            camCfg.cameraSwaySpringStiffness, camCfg.cameraSwaySpringDamping);
    }
    // Zero weapon recoil punch during replay — it would otherwise add a
    // phantom rotation from decaying gameplay residuals into every frame's
    // effective yaw/pitch via updateVectors()'s internal punch inclusion.
    if (REPLAY_PLAYER.isPlaying()) {
        camera.punchPitch = 0.0f;
        camera.punchYaw = 0.0f;
        camera.weaponRecoilPitch = 0.0f;
        camera.weaponRecoilYaw = 0.0f;
    }
    camera.updateVectors();

    // Log camera mode state at start of engineTickCamera
    logModeState("CAM_MODE_START", "Mode state at engineTickCamera start");

    // ── Replay camera control ──────────────────────────────
    const bool replayPlaybackActive = gReplayPlayer.isPlaying();
    if (!replayPlaybackActive || gReplayPlayer.currentTick() < gReplayRocketLastTick) {
        WeaponRocketLauncher::clear(gReplayRocketState);
        gReplayRocketEvents.clear();
        gReplayRocketSimTick = gReplayPlayer.currentTick();
    }
    gReplayRocketLastTick = gReplayPlayer.currentTick();
    const bool replayFreecam =
        replayPlaybackActive &&
        (gReplayPlayer.cameraController().mode() ==
            ReplayCameraMode::Freecam ||
         gReplayCameraMgr.mode() == "freecam");

    // ── Round-based death spectator ─────────────────────────────────
    // In a round mode (Counter-Strike), a dead human is a spectator for the
    // rest of the round: force the gameplay freecam so they can look around
    // until the next round revives them. This is driven by the replicated
    // authoritative actor state, never decided on the client.
    {
        const MimitaNet::CommunityMatchClient& match =
            MimitaNet::CommunityMatchClient::instance();
        static bool spectatorForced = false;
        const bool aftermathFrozen = match.aftermathLocal() &&
            match.aftermathFreezeLocal();
        if (match.active() && match.teamName(0).size() > 0) {
            const uint8_t st = match.localActorState(mpContext.localPlayerId);
            // ActorState: 0=Alive,1=Dead,2=Respawning,3=Spectating
            const bool deadState = (st == (uint8_t)MimitaNet::ActorState::Dead ||
                                    st == (uint8_t)MimitaNet::ActorState::Respawning ||
                                    st == (uint8_t)MimitaNet::ActorState::Spectating);
            const bool roundInPlay =
                match.phase() != MimitaNet::DUEL_PHASE_INTERMISSION &&
                match.phase() != MimitaNet::DUEL_PHASE_WAITING;
            if (deadState && roundInPlay && !aftermathFrozen) {
                freecamEnabled = true;
                spectatorForced = true;
            } else if (spectatorForced) {
                // Round ended / revived: drop the forced spectator camera.
                freecamEnabled = false;
                spectatorForced = false;
            }
        } else if (spectatorForced) {
            freecamEnabled = false;
            spectatorForced = false;
        }
    }

    const bool anyFreecam = (freecamEnabled || replayFreecam) &&
                            InputCommandSystem::instance().isKeyboardEnabled();

    // Camera is the source of truth: player root yaw = camera yaw, no smoothing.
    // Skip during freecam to preserve the player's original facing direction.
    if (!anyFreecam) {
        syncPlayerYawFromCamera(player, camera);
        logRotationDebug(player, camera, dt);
    }

    // ── Replay Editor keyboard controls ─────────────────────
    // Space/Arrows handled by engine-tick-combat.cpp; this block handles
    // editor-only keys (F, K, Shift+Up/Down, Ctrl+Z).
    if (gReplayEditor.isLoaded()) {
        GLFWwindow* win = engine.window();

        // Process keyframe prompt
        // Keyboard 1/2/3 handled here; visual popup drawn in engine-tick-ui-replay-hud.cpp.
        // Popup handles mouse clicks; Escape cancels.
        if (InputCommandSystem::instance().isKeyboardEnabled() && gReplayEditor.keyframePromptStage > 0) {
            // Escape cancels prompt
            static bool escWasDown = false;
            bool escDown = InputRouter::keyDown(GLFW_KEY_ESCAPE);
            if (escDown && !escWasDown) {
                gReplayEditor.keyframePromptStage = 0;
                Terminal::instance().addLog("[RPLE] Keyframe creation canceled");
            }
            escWasDown = escDown;

            static bool promptKeyConsumed = false;
            if (!promptKeyConsumed) {
                if (gReplayEditor.keyframePromptStage == 1) {
                    if (InputRouter::keyDown(GLFW_KEY_1) ||
                        InputRouter::keyDown(GLFW_KEY_KP_1)) {
                        glm::vec3 pos = gReplayEditor.freecam
                            ? gReplayEditor.freecamPos : camera.pos;
                        glm::quat rot = gReplayEditor.freecam
                            ? gReplayEditor.freecamRot
                            : glm::quatLookAt(glm::normalize(camera.front), glm::vec3(0,0,1));
                        float roll = gReplayEditor.freecamRoll;
                        float fov = gReplayEditor.freecamFov;
                        gReplayEditor.addCameraKeyframe(
                            gReplayEditor.keyframePromptTick, pos, rot, roll, fov,
                            gReplayEditor.defaultInterp);
                        Terminal::instance().addLog(
                            "[RPLE] Camera position keyframe at tick " +
                            std::to_string(gReplayEditor.keyframePromptTick));
                        gReplayEditor.keyframePromptStage = 0;
                        promptKeyConsumed = true;
                    } else if (InputRouter::keyDown(GLFW_KEY_2) ||
                               InputRouter::keyDown(GLFW_KEY_KP_2)) {
                        gReplayEditor.keyframePromptStage = 2;
                        promptKeyConsumed = true;
                    } else if (InputRouter::keyDown(GLFW_KEY_3) ||
                               InputRouter::keyDown(GLFW_KEY_KP_3)) {
                        gReplayEditor.keyframePromptStage = 3;
                        gReplayEditor.pbspeedInputBuf[0] = '\0';
                        gReplayEditor.pbspeedInputLen = 0;
                        promptKeyConsumed = true;
                    }
                } else if (gReplayEditor.keyframePromptStage == 2) {
                    ReplayEditorCamMode mode = ReplayEditorCamMode::ThirdPerson;
                    if (InputRouter::keyDown(GLFW_KEY_1) ||
                        InputRouter::keyDown(GLFW_KEY_KP_1)) {
                        mode = ReplayEditorCamMode::ThirdPerson;
                    } else if (InputRouter::keyDown(GLFW_KEY_2) ||
                               InputRouter::keyDown(GLFW_KEY_KP_2)) {
                        mode = ReplayEditorCamMode::Freecam;
                    } else if (InputRouter::keyDown(GLFW_KEY_3) ||
                               InputRouter::keyDown(GLFW_KEY_KP_3)) {
                        mode = ReplayEditorCamMode::FirstPerson;
                    }
                    if (mode != ReplayEditorCamMode::ThirdPerson ||
                        InputRouter::keyDown(GLFW_KEY_1) ||
                        InputRouter::keyDown(GLFW_KEY_KP_1)) {
                        gReplayEditor.addCameraModeKeyframe(
                            gReplayEditor.keyframePromptTick, mode);
                        Terminal::instance().addLog(
                            "[RPLE] Camera mode keyframe at tick " +
                            std::to_string(gReplayEditor.keyframePromptTick));
                        gReplayEditor.keyframePromptStage = 0;
                        promptKeyConsumed = true;
                    }
                } else if (gReplayEditor.keyframePromptStage == 3) {
                    auto& ed = gReplayEditor;

                    // Edge-trackers — reset when stage 3 is first entered
                    static bool enterWasDown = false;
                    static bool backspaceWasDown = false;
                    static bool periodWasDown = false;
                    static int lastDigitKey = -1;
                    static int prevStage3 = 0;
                    if (prevStage3 != 3) {
                        enterWasDown = false;
                        backspaceWasDown = false;
                        periodWasDown = false;
                        lastDigitKey = -1;
                        prevStage3 = 3;
                    }

                    // Enter
                    bool enterDown = InputRouter::keyDown(GLFW_KEY_ENTER) ||
                                     InputRouter::keyDown(GLFW_KEY_KP_ENTER);
                    if (enterDown && !enterWasDown) {
                        if (ed.pbspeedInputLen > 0) {
                            float speed = 1.0f;
                            try {
                                speed = std::clamp(std::stof(ed.pbspeedInputBuf), 0.01f, 100.0f);
                            } catch (...) { speed = 1.0f; }
                            ed.addTimeKeyframe(ed.keyframePromptTick, speed, ed.defaultInterp);
                            char buf[96];
                            std::snprintf(buf, sizeof(buf),
                                "[RPLE] Playback speed keyframe at tick %d: %.2fx",
                                ed.keyframePromptTick, speed);
                            Terminal::instance().addLog(buf);
                        }
                        ed.keyframePromptStage = 0;
                        promptKeyConsumed = true;
                    }
                    enterWasDown = enterDown;

                    // Backspace
                    bool backspaceDown = InputRouter::keyDown(GLFW_KEY_BACKSPACE);
                    if (backspaceDown && !backspaceWasDown) {
                        if (ed.pbspeedInputLen > 0) {
                            ed.pbspeedInputBuf[--ed.pbspeedInputLen] = '\0';
                        }
                        promptKeyConsumed = true;
                    }
                    backspaceWasDown = backspaceDown;

                    // Period (keyboard and numpad)
                    bool periodDown = InputRouter::keyDown(GLFW_KEY_PERIOD) ||
                                      InputRouter::keyDown(GLFW_KEY_KP_DECIMAL);
                    if (periodDown && !periodWasDown) {
                        if (ed.pbspeedInputLen < 15) {
                            bool hasDot = false;
                            for (int i = 0; i < ed.pbspeedInputLen; i++)
                                if (ed.pbspeedInputBuf[i] == '.') { hasDot = true; break; }
                            if (!hasDot) {
                                ed.pbspeedInputBuf[ed.pbspeedInputLen++] = '.';
                                ed.pbspeedInputBuf[ed.pbspeedInputLen] = '\0';
                            }
                        }
                        promptKeyConsumed = true;
                    }
                    periodWasDown = periodDown;

                    // Digits 0-9 (keyboard and numpad)
                    {
                        int digitKey = -1;
                        for (int d = 0; d <= 9; d++) {
                            if (InputRouter::keyDown(GLFW_KEY_0 + d) ||
                                InputRouter::keyDown(GLFW_KEY_KP_0 + d)) {
                                digitKey = d;
                                break;
                            }
                        }
                        if (digitKey >= 0 && digitKey != lastDigitKey) {
                            if (ed.pbspeedInputLen < 15) {
                                ed.pbspeedInputBuf[ed.pbspeedInputLen++] = (char)('0' + digitKey);
                                ed.pbspeedInputBuf[ed.pbspeedInputLen] = '\0';
                            }
                            promptKeyConsumed = true;
                        }
                        lastDigitKey = digitKey;
                    }
                }
            }
            if (!InputRouter::keyDown(GLFW_KEY_1) &&
                !InputRouter::keyDown(GLFW_KEY_2) &&
                !InputRouter::keyDown(GLFW_KEY_3) &&
                !InputRouter::keyDown(GLFW_KEY_KP_1) &&
                !InputRouter::keyDown(GLFW_KEY_KP_2) &&
                !InputRouter::keyDown(GLFW_KEY_KP_3)) {
                promptKeyConsumed = false;
            }
        }

        // F key: toggle freecam
        if (gReplayEditor.keyframePromptStage == 0) {
            static bool fWasDown = false;
            bool fDown = InputRouter::keyDown(GLFW_KEY_F);
            if (fDown && !fWasDown) {
                gReplayEditor.freecam = !gReplayEditor.freecam;
                if (gReplayEditor.freecam) {
                    gReplayEditor.mPrevCameraMode = REPLAY_PLAYER.cameraController().modeName();
                    gReplayEditor.freecamPos = camera.pos;
                    gReplayEditor.freecamRot = glm::quatLookAt(
                        glm::normalize(camera.front), glm::vec3(0,0,1));
                    gReplayEditor.freecamRoll = camera.roll;
                    gReplayEditor.freecamFov = camera.fov;
                    REPLAY_PLAYER.cameraController().setMode("freecam");
                } else {
                    std::string restore = gReplayEditor.mPrevCameraMode.empty()
                        ? "tp" : gReplayEditor.mPrevCameraMode;
                    REPLAY_PLAYER.cameraController().setMode(restore);
                    gReplayEditor.mPrevCameraMode.clear();
                }
                Terminal::instance().addLog(std::string("[RPLE] Freecam: ") +
                    (gReplayEditor.freecam ? "ON" : "OFF"));
            }
            fWasDown = fDown;
        }

        // Shift+Up/Down: keyframe navigation
        // IMPORTANT: must never change playback state.
        if (gReplayEditor.keyframePromptStage == 0 &&
            (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
             InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT))) {
            static bool upWasDown = false, downWasDown = false;
            bool upDown = InputRouter::keyDown(GLFW_KEY_UP);
            bool downDown = InputRouter::keyDown(GLFW_KEY_DOWN);

            if (upDown && !upWasDown) {
                bool wasPlaying = gReplayEditor.playing;
                int tick = (int)gReplayEditor.movieTick;
                int next = gReplayEditor.nextKeyframeTick(tick);
                if (next >= 0) {
                    gReplayEditor.seekToTick(next);
                    if (REPLAY_PLAYER.totalTicks() > 0)
                        REPLAY_PLAYER.seekToTick(next);
                    gReplayEditor.playing = wasPlaying;
                    int kfIdx = gReplayEditor.findNearestCameraKeyframe(next);
                    char buf[128];
                    std::snprintf(buf, sizeof(buf),
                        "[RPLE] Next keyframe: tick %d (camera KF %d)", next, kfIdx);
                    Terminal::instance().addLog(buf);
                    // Move freecam to keyframe position if freecam is on
                    if (gReplayEditor.freecam && kfIdx >= 0) {
                        const auto& kf = gReplayEditor.cameraKeyframe(kfIdx);
                        gReplayEditor.freecamPos = kf.position;
                        gReplayEditor.freecamRot = kf.rotation;
                        camera.pos = kf.position;
                        camera.front = glm::normalize(kf.rotation * glm::vec3(0.0f, 0.0f, -1.0f));
                        camera.yaw = glm::degrees(std::atan2(camera.front.y, camera.front.x));
                        camera.pitch = glm::degrees(std::asin(std::clamp(camera.front.z, -1.0f, 1.0f)));
                        camera.fov = kf.fov;
                        camera.roll = kf.roll;
                        camera.updateVectors();
                    }
                }
            }
            if (downDown && !downWasDown) {
                bool wasPlaying = gReplayEditor.playing;
                int tick = (int)gReplayEditor.movieTick;
                int prev = gReplayEditor.prevKeyframeTick(tick);
                if (prev >= 0) {
                    gReplayEditor.seekToTick(prev);
                    if (REPLAY_PLAYER.totalTicks() > 0)
                        REPLAY_PLAYER.seekToTick(prev);
                    gReplayEditor.playing = wasPlaying;
                    int kfIdx = gReplayEditor.findNearestCameraKeyframe(prev);
                    char buf[128];
                    std::snprintf(buf, sizeof(buf),
                        "[RPLE] Previous keyframe: tick %d (camera KF %d)", prev, kfIdx);
                    Terminal::instance().addLog(buf);
                    if (gReplayEditor.freecam && kfIdx >= 0) {
                        const auto& kf = gReplayEditor.cameraKeyframe(kfIdx);
                        gReplayEditor.freecamPos = kf.position;
                        gReplayEditor.freecamRot = kf.rotation;
                        camera.pos = kf.position;
                        camera.front = glm::normalize(kf.rotation * glm::vec3(0.0f, 0.0f, -1.0f));
                        camera.yaw = glm::degrees(std::atan2(camera.front.y, camera.front.x));
                        camera.pitch = glm::degrees(std::asin(std::clamp(camera.front.z, -1.0f, 1.0f)));
                        camera.fov = kf.fov;
                        camera.roll = kf.roll;
                        camera.updateVectors();
                    }
                }
            }
            upWasDown = upDown;
            downWasDown = downDown;
        }

        // Ctrl+Z: undo via autosave
        if (gReplayEditor.keyframePromptStage == 0) {
            static bool zWasDown = false;
            bool ctrlDown = InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
                            InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
            bool zDown = InputRouter::keyDown(GLFW_KEY_Z);
            if (ctrlDown && zDown && !zWasDown) {
                if (gReplayEditor.undoLastAutosave())
                    Terminal::instance().addLog("[RPLE] Undo: restored previous state");
                else
                    Terminal::instance().addLog("[RPLE] Undo: no history available");
            }
            zWasDown = zDown;
        }

        // K: create keyframe with type selection (visual popup drawn in HUD)
        if (gReplayEditor.keyframePromptStage == 0) {
            static bool kWasDown = false;
            bool kDown = InputRouter::keyDown(GLFW_KEY_K);
            if (kDown && !kWasDown) {
                int tick = (int)std::round(gReplayEditor.movieTick);
                if (REPLAY_PLAYER.totalTicks() > 0)
                    tick = (int)REPLAY_PLAYER.currentTick();
                gReplayEditor.keyframePromptTick = tick;
                gReplayEditor.keyframePromptStage = 1;
                Debug::log(Debug::Category::Replay,
                    "[ReplayEditor] K: prompt at tick %d\n", tick);
            }
            kWasDown = kDown;
        }
    }

    if (replayPlaybackActive) {
        // Step 0: Apply camera mode keyframes from editor
        if (gReplayEditor.isLoaded() &&
            gReplayEditor.cameraModeKeyframeCount() > 0) {
            // During export with camera keyframes, freecam was forced by
            // startReplayExport. Do not allow mode keyframes to override it.
            bool skipModeOverride = isReplayExportActive() &&
                gReplayEditor.freecam &&
                gReplayEditor.cameraKeyframeCount() > 0;
            if (!skipModeOverride) {
            int currentTick = (int)gReplayPlayer.currentTick();
            ReplayEditorCamMode cm = gReplayEditor.cameraModeAtTick(currentTick);
            switch (cm) {
                case ReplayEditorCamMode::Freecam:
                    if (!gReplayEditor.freecam) {
                        gReplayEditor.mPrevCameraMode = REPLAY_PLAYER.cameraController().modeName();
                        // Restore freecam position from camera position keyframe at same tick if one exists
                        int posKfIdx = gReplayEditor.findNearestCameraKeyframe(currentTick);
                        if (posKfIdx >= 0) {
                            const auto& posKf = gReplayEditor.cameraKeyframe(posKfIdx);
                            if (std::abs(posKf.tick - currentTick) < 10) {
                                gReplayEditor.freecamPos = posKf.position;
                                gReplayEditor.freecamRot = posKf.rotation;
                                gReplayEditor.freecamRoll = posKf.roll;
                                gReplayEditor.freecamFov = posKf.fov;
                                camera.pos = posKf.position;
                                camera.front = glm::normalize(posKf.rotation * glm::vec3(0.0f, 0.0f, -1.0f));
                                camera.yaw = glm::degrees(std::atan2(camera.front.y, camera.front.x));
                                camera.pitch = glm::degrees(std::asin(std::clamp(camera.front.z, -1.0f, 1.0f)));
                                camera.fov = posKf.fov;
                                camera.roll = posKf.roll;
                                // 7 11 2026 commenting these all out test
                                camera.updateVectors();
                            } else {
                                gReplayEditor.freecamPos = camera.pos;
                                gReplayEditor.freecamRot = glm::quatLookAt(
                                    glm::normalize(camera.front), glm::vec3(0,0,1));
                                gReplayEditor.freecamFov = camera.fov;
                            }
                        } else {
                            gReplayEditor.freecamPos = camera.pos;
                            gReplayEditor.freecamRot = glm::quatLookAt(
                                glm::normalize(camera.front), glm::vec3(0,0,1));
                            gReplayEditor.freecamFov = camera.fov;
                        }
                        gReplayEditor.freecam = true;
                        REPLAY_PLAYER.cameraController().setMode("freecam");
                        Debug::log(Debug::Category::Replay,
                            "[ReplayEditor] Camera mode keyframe: entering freecam at tick %d\n",
                            currentTick);
                    }
                    break;
                case ReplayEditorCamMode::ThirdPerson:
                    if (gReplayEditor.freecam) {
                        gReplayEditor.freecam = false;
                        gReplayEditor.mPrevCameraMode.clear();
                    }
                    REPLAY_PLAYER.cameraController().setMode("tp");
                    break;
                case ReplayEditorCamMode::FirstPerson:
                    if (gReplayEditor.freecam) {
                        gReplayEditor.freecam = false;
                        gReplayEditor.mPrevCameraMode.clear();
                    }
                    REPLAY_PLAYER.cameraController().setMode("fp");
                    break;
            }
            Debug::log(Debug::Category::Replay,
                "[RPLE MODE] tick=%d cameraMode=%s paused=%d manualInputAllowed=%d\n",
                gReplayPlayer.currentTick(),
                gReplayEditor.freecam ? "FREECAM" : (camera.thirdPerson ? "THIRDPERSON" : "FIRSTPERSON"),
                (int)gReplayPlayer.isPaused(),
                (int)(gReplayEditor.freecam && gReplayPlayer.isPaused()));
            }
        }
        // Log camera mode state after mode keyframe block
        logModeState("CAM_MODE_AFTER_KF", "Mode state after camera mode keyframe block");

        // Step 1: Camera controller sets default camera
        glm::vec3 playerCamPos = camera.pos;
        glm::quat playerCamRot = glm::quat(1,0,0,0);
        {
            // Save player camera orientation before controller overwrites it
            float playerYaw = camera.yaw, playerPitch = camera.pitch;
            // Only use ReplayCameraMgr (separate config/cameratimeline.json system)
            // when the editor is NOT loaded. Editor keyframes are the authority.
            if (gReplayCameraMgr.mode() == "keyframed" && !gReplayEditor.isLoaded()) {
                gReplayCameraMgr.update(gReplayPlayer.currentTick(), camera, dt);
            } else if (!anyFreecam || isReplayExportActive()) {
                if (const ReplaySceneFrame* replayFrame =
                        gReplayPlayer.currentSceneFrame()) {
                    gReplayPlayer.cameraController().update(
                        camera, *replayFrame,
                        gReplayPlayer.killerId(),
                        gReplayPlayer.victimId(), dt,
                        gReplayPlayer.currentTick());
                }
            }
            // Structured log: camera state after Step 1 (camera controller)
            logCameraState(camera, gReplayPlayer.currentTick(),
                "CAM_CTRL_STATE", "Camera state after Step 1 (camera controller)");

            playerCamPos = camera.pos;
            playerCamRot = glm::quat(glm::vec3(
                glm::radians(camera.pitch),
                glm::radians(camera.yaw),
                0.0f));
        }

        if (!isReplayExportActive() || gReplayExportVerbose)
            Debug::log(Debug::Category::Replay,
                "[RPLE CAM BEFORE] tick=%d pos=(%.2f %.2f %.2f) look=(%.4f %.4f %.4f)\n",
                gReplayPlayer.currentTick(),
                camera.pos.x, camera.pos.y, camera.pos.z,
                camera.front.x, camera.front.y, camera.front.z);

        // Step 2: Editor keyframe interpolation.
        // Position keyframes only drive the camera when in Freecam mode.
        // In ThirdPerson / FirstPerson modes, the normal replay camera controller
        // (Step 1) runs instead — position keyframes are ignored by design.
        if (gReplayEditor.isLoaded() && gReplayEditor.freecam &&
            gReplayEditor.cameraKeyframeCount() > 0 && gReplayPlayer.isPlaying()
            && !gReplayPlayer.isPaused())
        {
            float currentTick = (float)gReplayPlayer.currentTick();
            int kfCount = gReplayEditor.cameraKeyframeCount();

            // Find bracketing keyframes
            int prevKf = -1, nextKf = -1;
            for (int i = 0; i < kfCount; i++) {
                if (gReplayEditor.cameraKeyframe(i).tick <= currentTick)
                    prevKf = i;
                if (gReplayEditor.cameraKeyframe(i).tick > currentTick && nextKf < 0)
                    nextKf = i;
            }

            if (prevKf >= 0 && nextKf >= 0) {
                // Between two keyframes: interpolate using per-keyframe easing
                const auto& kfA = gReplayEditor.cameraKeyframe(prevKf);
                const auto& kfB = gReplayEditor.cameraKeyframe(nextKf);
                float t = (currentTick - kfA.tick) / (float)(kfB.tick - kfA.tick);
                t = std::clamp(t, 0.0f, 1.0f);
                float st = ReplayEditor::applyEasing(t, kfA.interp);

                camera.pos = glm::mix(kfA.position, kfB.position, st);
                glm::quat rot = glm::normalize(glm::slerp(kfA.rotation, kfB.rotation, st));
                // Assert quaternion magnitude
                float qmag = glm::length(rot);
                if (std::fabs(qmag - 1.0f) > 0.001f) {
                    Debug::warn(Debug::Category::Replay,
                        "[QUAT] slerp magnitude=%.6f tick=%.0f\n", qmag, currentTick);
                    rot = glm::normalize(rot);
                }
                // Extract -Z axis (GLM quatLookAt convention): quatLookAt maps -Z to target
                camera.front = glm::normalize(rot * glm::vec3(0.0f, 0.0f, -1.0f));
                camera.yaw = glm::degrees(std::atan2(camera.front.y, camera.front.x));
                camera.pitch = glm::degrees(std::asin(std::clamp(camera.front.z, -1.0f, 1.0f)));
                camera.fov = glm::mix(kfA.fov, kfB.fov, st);
                camera.roll = glm::mix(kfA.roll, kfB.roll, st);
                // 7 11 2026 testing stopping this
                camera.updateVectors();

                if (isReplayExportActive() && gReplayExportVerbose) {
                    printf("[RPLX CAM] tick=%.0f mode=FREECAM segment=KF%d->KF%d alpha=%.3f"
                           " pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f) fov=%.0f roll=%.1f\n",
                           currentTick, prevKf, nextKf, st,
                           camera.pos.x, camera.pos.y, camera.pos.z,
                           camera.front.x, camera.front.y, camera.front.z,
                           camera.fov, camera.roll);
                }

                if (!isReplayExportActive() || gReplayExportVerbose)
                Debug::log(Debug::Category::Replay,
                    "[RPLE KF APPLY] tick=%.0f interp=%s KF%d->KF%d alpha=%.3f"
                    " pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f) fov=%.0f roll=%.1f\n",
                    currentTick, interpName(kfA.interp),
                    prevKf, nextKf, st,
                    camera.pos.x, camera.pos.y, camera.pos.z,
                    camera.front.x, camera.front.y, camera.front.z,
                    camera.fov, camera.roll);

            } else if (prevKf >= 0) {
                // After last keyframe: HOLD the final keyframe
                const auto& kf = gReplayEditor.cameraKeyframe(prevKf);
                camera.pos = kf.position;
                glm::quat rot = kf.rotation;
                camera.front = glm::normalize(rot * glm::vec3(0.0f, 0.0f, -1.0f));
                camera.yaw = glm::degrees(std::atan2(camera.front.y, camera.front.x));
                camera.pitch = glm::degrees(std::asin(std::clamp(camera.front.z, -1.0f, 1.0f)));
                camera.fov = kf.fov;
                camera.roll = kf.roll;
                // 7 11 2026 test comment 
                camera.updateVectors();

                if (isReplayExportActive() && gReplayExportVerbose) {
                    printf("[RPLX CAM] tick=%.0f mode=FREECAM after-last-KF"
                           " pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f) fov=%.0f roll=%.1f\n",
                           currentTick,
                           camera.pos.x, camera.pos.y, camera.pos.z,
                           camera.front.x, camera.front.y, camera.front.z,
                           camera.fov, camera.roll);
                }

                if (!isReplayExportActive() || gReplayExportVerbose)
                Debug::log(Debug::Category::Replay,
                    "[RPLE KF APPLY] tick=%.0f HOLD KF%d"
                    " pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f) fov=%.0f roll=%.1f\n",
                    currentTick, prevKf,
                    camera.pos.x, camera.pos.y, camera.pos.z,
                    camera.front.x, camera.front.y, camera.front.z,
                    camera.fov, camera.roll);
            } else {
                // Before first keyframe: in freecam mode, hold the first keyframe
                const auto& kf = gReplayEditor.cameraKeyframe(0);
                camera.pos = kf.position;
                glm::quat rot = kf.rotation;
                camera.front = glm::normalize(rot * glm::vec3(0.0f, 0.0f, -1.0f));
                camera.yaw = glm::degrees(std::atan2(camera.front.y, camera.front.x));
                camera.pitch = glm::degrees(std::asin(std::clamp(camera.front.z, -1.0f, 1.0f)));
                camera.fov = kf.fov;
                camera.roll = kf.roll;
                // 7 11 2026 teting this stopping 
                // 7 11 2026 155311 uncommenting all of them
                camera.updateVectors();

                if (isReplayExportActive() && gReplayExportVerbose) {
                    printf("[RPLX CAM] tick=%.0f mode=FREECAM before-first-KF"
                           " pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f) fov=%.0f roll=%.1f\n",
                           currentTick,
                           camera.pos.x, camera.pos.y, camera.pos.z,
                           camera.front.x, camera.front.y, camera.front.z,
                           camera.fov, camera.roll);
                }

                if (!isReplayExportActive() || gReplayExportVerbose)
                Debug::log(Debug::Category::Replay,
                    "[RPLE KF APPLY] tick=%.0f BEFORE first KF (tick=%d) — holding first KF\n",
                    currentTick, kf.tick);
            }
        } else if (gReplayEditor.isLoaded()) {
            if (isReplayExportActive() && gReplayExportVerbose) {
                printf("[RPLX CAM] tick=%u usingDefaultThirdPersonCamera=1"
                       " reason=no_editor_keyframes"
                       " pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f) fov=%.0f\n",
                       gReplayPlayer.currentTick(),
                       camera.pos.x, camera.pos.y, camera.pos.z,
                       camera.front.x, camera.front.y, camera.front.z,
                       camera.fov);
            }
            if (!isReplayExportActive() || gReplayExportVerbose)
                Debug::log(Debug::Category::Replay,
                    "[RPLE CAM FINAL] tick=%u pos=(%.1f %.1f %.1f) look=(%.3f %.3f %.3f)"
                    " fov=%.0f roll=%.1f source=%s\n",
                    gReplayPlayer.currentTick(),
                    camera.pos.x, camera.pos.y, camera.pos.z,
                    camera.front.x, camera.front.y, camera.front.z,
                    camera.fov, camera.roll,
                    gReplayEditor.freecam ? "freecam(no-kf)" : "cameraController");

            // Structured log: camera state after keyframe interpolation
            if (isReplayExportActive() && gReplayExportVerbose &&
                    StructuredLogger::instance().shouldLog(
                        StructuredCategory::Camera, StructuredLevel::Trace)) {
                logCameraState(camera, gReplayPlayer.currentTick(), "CAM_KF_STATE",
                    "Camera state after keyframe interpolation");
            }
        }
        if (!isReplayExportActive() || gReplayExportVerbose)
            Debug::log(Debug::Category::Replay,
                "[RPLE CAM AFTER KF] tick=%d pos=(%.2f %.2f %.2f) look=(%.4f %.4f %.4f)\n",
                gReplayPlayer.currentTick(),
                camera.pos.x, camera.pos.y, camera.pos.z,
                camera.front.x, camera.front.y, camera.front.z);
        // Structured log: final camera state after ALL processing
        if (!isReplayExportActive() || gReplayExportVerbose)
            logCameraState(camera, gReplayPlayer.currentTick(),
                "CAM_FINAL_STATE", "Final camera state after keyframe evaluation");
    }

    // C06 non-destructive replay-world camera/render hook. Recorded camera
    // playback is untouched unless the owner selected an independent or fly
    // camera in the replay-world session.
    if (ReplayWorld::isLoaded() && replayPlaybackActive) {
        if (!gReplayPlayer.isPaused())
            ReplayWorld::syncPlaybackTick(gReplayPlayer.currentTick());
        const std::string rwCamMode = ReplayWorld::cameraMode();
        if (rwCamMode != "recorded") {
            ReplayWorld::applyActiveCamera(camera, dt);
            if (rwCamMode == "fly") {
                float rwForward = 0.0f, rwRight = 0.0f, rwUp = 0.0f;
                if (InputRouter::keyDown(GLFW_KEY_W)) rwForward += 1.0f;
                if (InputRouter::keyDown(GLFW_KEY_S)) rwForward -= 1.0f;
                if (InputRouter::keyDown(GLFW_KEY_D)) rwRight += 1.0f;
                if (InputRouter::keyDown(GLFW_KEY_A)) rwRight -= 1.0f;
                if (InputRouter::keyDown(GLFW_KEY_E)) rwUp += 1.0f;
                if (InputRouter::keyDown(GLFW_KEY_Q)) rwUp -= 1.0f;
                float rwSpeedMul = 1.0f;
                if (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
                    InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT))
                    rwSpeedMul *= 3.0f;
                if (InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
                    InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL))
                    rwSpeedMul *= 0.3f;
                ReplayWorld::flyControls(camera, dt, rwForward, rwRight, rwUp,
                                         rwSpeedMul);
            }
        }
    }
    // C09 real 3D provider child: apply exact C06 camera quaternion/roll/FOV
    // after the engine camera pass so recorded/C04 tracks own every frame.
    ReplayFrameProvider::applySyntheticCamera(camera);

    if (anyFreecam) {
        // WASD + QE movement
        glm::vec3 flatForward = camera.front;
        flatForward.z = 0.0f;
        if (glm::length(flatForward) > 0.001f) flatForward = glm::normalize(flatForward);
        glm::vec3 flatRight = glm::normalize(glm::cross(flatForward, glm::vec3(0,0,1)));
        glm::vec3 move(0.0f);
        float speed = GetPlayerSettings().freecamSpeed;
        if (MapEditor::instance().active())
            speed *= MapEditor::instance().cameraSpeedMultiplier();
        if (!MapEditor::instance().active() &&
            (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
             InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT))) speed *= 3.0f;
        const bool precision = MapEditor::instance().active()
            ? (InputRouter::keyDown(GLFW_KEY_LEFT_ALT) || InputRouter::keyDown(GLFW_KEY_RIGHT_ALT))
            : (InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) || InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL));
        if (precision) speed *= 0.3f;
        // Typed digits/letters belong to a focused field, never the camera.
        const bool textOwned = MapEditor::instance().wantsTextInput();
        if (!textOwned) {
            if (InputRouter::keyDown(GLFW_KEY_W)) move += flatForward;
            if (InputRouter::keyDown(GLFW_KEY_S)) move -= flatForward;
            if (InputRouter::keyDown(GLFW_KEY_D)) move += flatRight;
            if (InputRouter::keyDown(GLFW_KEY_A)) move -= flatRight;
            if (InputRouter::keyDown(GLFW_KEY_E)) move.z += 1.0f;
            if (InputRouter::keyDown(GLFW_KEY_Q)) move.z -= 1.0f;
        }

        Debug::log(Debug::Category::Replay,
            "[RPLE INPUT] tick=%d paused=%d freecamEnabled=%d"
            " w=%d a=%d s=%d d=%d q=%d e=%d moveDelta=(%.2f %.2f %.2f)\n",
            gReplayPlayer.currentTick(),
            (int)gReplayPlayer.isPaused(), (int)(gReplayEditor.isLoaded() && gReplayEditor.freecam),
            (int)(InputRouter::keyDown(GLFW_KEY_W)),
            (int)(InputRouter::keyDown(GLFW_KEY_A)),
            (int)(InputRouter::keyDown(GLFW_KEY_S)),
            (int)(InputRouter::keyDown(GLFW_KEY_D)),
            (int)(InputRouter::keyDown(GLFW_KEY_Q)),
            (int)(InputRouter::keyDown(GLFW_KEY_E)),
            move.x, move.y, move.z);

        if (glm::length(move) > 0.001f)
            camera.pos += glm::normalize(move) * speed * dt;

        // Update editor freecam state from actual camera
        if (gReplayEditor.isLoaded() && gReplayEditor.freecam) {
            gReplayEditor.freecamPos = camera.pos;
            gReplayEditor.freecamRot = glm::quatLookAt(glm::normalize(camera.front), glm::vec3(0,0,1));
        }
    } else if (replayPlaybackActive) {
        // Non-freecam replay: camera already handled above (controller + keyframes)
    } else if (gDuelManager.phase() == DuelPhase::MatchEnd) {
        const auto camCfg = CamConfig::instance().effectiveData();
        camera.fov = camCfg.fov;
        camera.follow(gDuelManager.winnerCameraTarget(), camCfg.offset, camCfg.positionStiffness);
        camera.smoothCollision(gDuelManager.winnerCameraTarget(), world, dt, camCfg.positionStiffness, camCfg.stiffnessEnabled, camCfg.collisionEnabled, camCfg.collisionPushEnabled, camCfg.collisionPushback);
    } else if (player.ragdollModeActive && RagdollModeSystem::instance().isActive()) {
        const auto& rcfg = RagdollModeConfig::instance().data();
        // If ragdoll third person is not allowed, force first person.
        if (!rcfg.thirdPersonAllowed && camera.thirdPerson)
            camera.thirdPerson = false;

        if (camera.thirdPerson) {
            // Keep the player's existing third-person view while ragdolled.
            const auto camCfg = CamConfig::instance().effectiveData();
            camera.fov = camCfg.fov;
            camera.follow(localCameraAnchor(player), camCfg.offset, camCfg.positionStiffness);
            camera.smoothCollision(localCameraAnchor(player), world, dt, camCfg.positionStiffness,
                camCfg.stiffnessEnabled, camCfg.collisionEnabled,
                camCfg.collisionPushEnabled, camCfg.collisionPushback);
        } else {
            // First person: camera sits at the head, with smoothing from ragdoll.json.
            camera.pos = RagdollModeSystem::instance().computeCameraPosition(dt);
        }
    } else if (VehicleSystem::instance().hasLocalDriver() &&
               !player.ragdollModeActive && !player.dead &&
               !player.voidDeathTriggered) {
        // The arena car must be visible. A first-person seat camera sits inside
        // the chassis collision box, where backface culling hides the whole car;
        // the vehicle camera branch is always the 2.2 m chase view.
        camera.thirdPerson = true;
        glm::vec3 seatPosition(0.0f);
        glm::vec3 seatForward(0.0f, 1.0f, 0.0f);
        if (VehicleSystem::instance().localSeatWorld(seatPosition, seatForward)) {
            VehicleState* localVehicle = VehicleSystem::instance().find(
                VehicleSystem::instance().localVehicleId());
            // Support frame, computed once per frame. The airborne pitch follow
            // needs to know whether the car is supported, and the camera up
            // vector below needs the same support normal.
            glm::vec3 targetUp(0.0f, 0.0f, 1.0f);
            bool cameraSupported = false;
            float carPitchDeg = 0.0f;
            float airPitchAppliedDeg = 0.0f;
            float ballCamTargetPitchDeg = 0.0f;
            float ballCamExtraPitchDeg = 0.0f;
            float ballDistanceM = 0.0f;
            float carScreenMargin = 0.0f;
            glm::vec3 carForwardAxis(1.0f, 0.0f, 0.0f);
            CameraWorldOcclusion::clearTargets();
            if (localVehicle)
            {
                const PhysicalEntity* cameraChassis =
                    PhysicalEntitySystem::instance().find(
                        localVehicle->entityId);
                if (cameraChassis)
                {
                    carForwardAxis = glm::normalize(
                        glm::normalize(glm::quat_cast(glm::mat3(
                            physicalEntityRenderTransform(*cameraChassis)))) *
                        glm::vec3(1.0f, 0.0f, 0.0f));
                    carPitchDeg = glm::degrees(std::asin(
                        glm::clamp(carForwardAxis.z, -1.0f, 1.0f)));
                    const glm::vec3 carUp = glm::normalize(
                        glm::normalize(glm::quat_cast(glm::mat3(
                            physicalEntityRenderTransform(*cameraChassis)))) *
                        glm::vec3(0.0f, 0.0f, 1.0f));
                    glm::vec3 contactNormal =
                        localVehicle->lastWheelContactNormal;
                    if (glm::length(contactNormal) < 1e-4f &&
                        glm::length(cameraChassis->lastContactNormal) > 1e-4f)
                        contactNormal = cameraChassis->lastContactNormal;
                    cameraSupported = localVehicle->wheelMask != 0 ||
                        cameraChassis->lastContactedWorld;
                    if (cameraSupported)
                    {
                        const glm::vec3 supportUp =
                            glm::length(contactNormal) > 1e-4f
                                ? glm::normalize(contactNormal) : carUp;
                        const float blend = std::clamp(
                            vehicleCameraSettings().surfaceUpBlend,
                            0.0f, 1.0f);
                        targetUp = glm::normalize(glm::mix(
                            glm::vec3(0.0f, 0.0f, 1.0f), supportUp, blend));
                    }
                }
            }
            if (localVehicle) {
                // Vehicle camera owner. Presentation only: it never feeds back
                // into the car controls, which stay car-local. Ball cam eases
                // toward the ball, off-ball follows momentum rather than the
                // nose, the right stick swivels with a slow return, and R3
                // snaps 180 degrees behind.
                struct VehicleCameraState {
                    bool initialised = false;
                    float baseYaw = 0.0f;
                    float basePitch = 0.0f;
                    float swivelYaw = 0.0f;
                    float swivelPitch = 0.0f;
                };
                static VehicleCameraState sVehicleCamera;
                const GamepadInput& pad = GamepadInput::instance();
                const VehicleCameraSettings& cam = vehicleCameraSettings();

                if (sVehicleCameraLastVehicleId != localVehicle->id) {
                    sVehicleCameraLastVehicleId = localVehicle->id;
                    sVehicleCamera = VehicleCameraState{};
                    sVehicleCameraFollowInitialised = false;
                    sVehicleCameraDistanceInitialised = false;
                    sVehicleSurfaceUp = glm::vec3(0.0f, 0.0f, 1.0f);
                }
                if (!sVehicleCamera.initialised) {
                    sVehicleCamera.initialised = true;
                    sVehicleCamera.baseYaw = camera.yaw;
                    sVehicleCamera.basePitch = cam.pitchDeg;
                }
                static uint64_t sLoggedCameraRevision = 0;
                if (sLoggedCameraRevision != cam.revision) {
                    sLoggedCameraRevision = cam.revision;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Gui, StructuredLevel::Important,
                        "vehicle.camera.applied", "vehicle-camera",
                        "vehicle camera JSON applied or reloaded", 0,
                        {{"distance_m", cam.distanceM},
                         {"height_m", cam.heightM},
                         {"pitch_deg", cam.pitchDeg},
                         {"fov_deg", cam.fovDeg},
                         {"stiffness", cam.stiffness},
                         {"positional_stiffness", cam.stiffness},
                         {"rotational_stiffness", cam.rotationalStiffness},
                         {"velocity_influence", cam.velocityInfluence},
                         {"surface_up_blend", cam.surfaceUpBlend},
                         {"min_car_distance_m", cam.minCarDistanceM},
                         {"collision_pushback_m", cam.collisionPushbackM},
                         {"collision_min_distance_m",
                          cam.collisionMinDistanceM},
                         {"collision_response_in_per_sec",
                          cam.collisionResponseInPerSec},
                         {"collision_response_out_per_sec",
                          cam.collisionResponseOutPerSec},
                         {"distance_response_per_sec",
                          cam.distanceResponsePerSec},
                         {"surface_up_response_per_sec",
                          cam.surfaceUpResponsePerSec},
                         {"surface_up_max_step_deg_s",
                          cam.surfaceUpMaxStepDegPerSec},
                         {"air_pitch_follow", cam.airPitchFollow},
                         {"air_pitch_max_deg", cam.airPitchMaxDeg},
                         {"ball_cam_distance_m", cam.ballCamDistanceM},
                         {"ball_cam_height_m", cam.ballCamHeightM},
                         {"ball_cam_min_car_distance_m",
                          cam.ballCamMinCarDistanceM},
                         {"max_relative_speed_mps",
                          cam.maxRelativeSpeedMps},
                         {"max_angular_speed_deg_s",
                          cam.maxAngularSpeedDegPerSec},
                         {"stiffness_lag_max_m", cam.stiffnessLagMaxM},
                         {"top_speed_mps", cam.topSpeedMps},
                         {"transition_speed", cam.transitionSpeed},
                         {"swivel_speed", cam.swivelSpeed},
                         {"ball_cam_snap", cam.ballCamSnap}},
                        __FILE__, __LINE__, __func__);
                }

                // transitionSpeed and swivelSpeed are real multipliers now.
                const float transitionScale =
                    std::clamp(cam.transitionSpeed / 10.0f, 0.05f, 4.0f);
                const float swivelScale =
                    std::clamp(cam.swivelSpeed / 10.0f, 0.05f, 4.0f);
                const float ballCamRate =
                    (cam.ballCamMinRate +
                     (cam.ballCamMaxRate - cam.ballCamMinRate) * cam.ballCamSnap) *
                    transitionScale;
                const glm::vec3 target =
                    VehicleSystem::instance().localVehiclePosition();
                float targetYaw = sVehicleCamera.baseYaw;
                float targetPitch = sVehicleCamera.basePitch;
                float rate = cam.momentumRate;
                const bool isBallCam = localVehicle->ballCam;
                const glm::vec3 renderedCarForward =
                    glm::normalize(carForwardAxis);

                if (localVehicle->ballCam) {
                    const PhysicalEntity* ball = nullptr;
                    for (const PhysicalEntity& entity :
                         PhysicalEntitySystem::instance().entities())
                        if (entity.persistenceId == "arena-ball") {
                            ball = &entity;
                            break;
                        }
                    static bool sLoggedBallCamState = false;
                    static bool sLastBallCamFound = false;
                    if (!sLoggedBallCamState ||
                        sLastBallCamFound != (ball != nullptr)) {
                        sLoggedBallCamState = true;
                        sLastBallCamFound = ball != nullptr;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "vehicle.camera.ballcam", "vehicle-camera",
                            ball ? "ball cam found the arena ball"
                                 : "ball cam could not find the arena ball",
                            0,
                            {{"ball_found", ball != nullptr},
                             {"ball_network_id", ball ? ball->networkId : 0u}},
                            __FILE__, __LINE__, __func__);
                    }
                    if (ball) {
                        const glm::vec3 ballPosition =
                            physicalEntityRenderPosition(*ball);
                        const glm::vec3 toBall = ballPosition - target;
                        const float length = glm::length(toBall);
                        ballDistanceM = length;
                        if (length > 0.01f) {
                            targetYaw = glm::degrees(
                                std::atan2(toBall.y, toBall.x));
                            const float lookAtPitch = glm::degrees(
                                std::asin(std::clamp(toBall.z / length,
                                                     -0.99f, 0.99f)));
                            // R-RL-CAMERA-NEAR-BALL-01: respect the
                            // configured base pitch and add a bounded
                            // downward bias as the ball gets close. This
                            // keeps the car in the bottom third and the ball
                            // toward the top third instead of centering both.
                            const float falloff =
                                std::max(cam.ballCamNearFalloffM, 0.01f);
                            const float nearT = std::clamp(
                                (cam.ballCamNearDistanceM + falloff - length) /
                                    falloff,
                                0.0f, 1.0f);
                            ballCamExtraPitchDeg =
                                nearT * cam.ballCamNearExtraPitchDeg;
                            targetPitch = lookAtPitch + cam.ballCamPitchDeg +
                                          ballCamExtraPitchDeg;
                            // Keep the chassis in the lower frame when the
                            // ball is directly below; a full -90 pitch hides
                            // the car and ruins dribble/flip-reset reads.
                            targetPitch = std::clamp(targetPitch,
                                                     -75.0f, 75.0f);
                            ballCamTargetPitchDeg = targetPitch;
                            rate = std::max(
                                ballCamRate,
                                cam.ballCamNearResponsePerSec * nearT);
                        }
                    } else {
                        // Never freeze: if the ball is not replicated yet, follow
                        // the car nose until it appears.
                        targetYaw = glm::degrees(
                            std::atan2(renderedCarForward.y,
                                       renderedCarForward.x));
                        targetPitch = cam.pitchDeg;
                        rate = cam.momentumRate * transitionScale;
                    }
                } else {
                    const glm::vec3 velocity = localVehicle->originVelocity;
                    const float speed = glm::length(
                        glm::vec2(velocity.x, velocity.y));
                    glm::vec3 direction = renderedCarForward;
                    const float influence =
                        std::clamp(cam.velocityInfluence, 0.0f, 1.0f);
                    if (influence > 0.001f && speed > 1.5f) {
                        const glm::vec3 travel =
                            glm::normalize(glm::vec3(velocity.x, velocity.y, 0.0f));
                        direction = glm::normalize(glm::mix(
                            renderedCarForward, travel,
                            std::clamp(speed / 12.0f, 0.0f, 1.0f) * influence));
                    }
                    targetYaw = glm::degrees(std::atan2(direction.y,
                                                        direction.x));
                    targetPitch = cam.pitchDeg;
                    rate = cam.momentumRate * transitionScale;
                }
                // Airborne chase framing: keep roll world-locked (surface_up
                // stays world up) but pitch the view with the car so a flip
                // reads as a flip instead of a fixed horizon. Ball cam already
                // tracks the ball in 3D, so it keeps its own aim.
                if (!cameraSupported && localVehicle && !isBallCam)
                {
                    airPitchAppliedDeg = std::clamp(
                        cam.airPitchFollow * carPitchDeg,
                        -cam.airPitchMaxDeg, cam.airPitchMaxDeg);
                    targetPitch = std::clamp(
                        targetPitch + airPitchAppliedDeg, -85.0f, 85.0f);
                }
                if (pad.lookBehind())
                    targetYaw += cam.lookBehindYawDeg;

                const float swivelX = pad.swivelX();
                const float swivelY = pad.swivelY();
                if (std::fabs(swivelX) > 0.01f || std::fabs(swivelY) > 0.01f) {
                    sVehicleCamera.swivelYaw = std::clamp(
                        sVehicleCamera.swivelYaw + swivelX * swivelScale *
                            cam.swivelYawRateDeg * dt,
                        -cam.swivelMaxYawDeg, cam.swivelMaxYawDeg);
                    sVehicleCamera.swivelPitch = std::clamp(
                        sVehicleCamera.swivelPitch + swivelY * swivelScale *
                            cam.swivelPitchRateDeg * dt,
                        -cam.swivelMaxPitchDeg, cam.swivelMaxPitchDeg);
                } else {
                    const float decay = std::exp(-cam.swivelReturnRate * dt);
                    sVehicleCamera.swivelYaw *= decay;
                    sVehicleCamera.swivelPitch *= decay;
                }

                const float rotationalStiffness = std::clamp(
                    isBallCam ? cam.ballCamRotationalStiffness
                              : cam.rotationalStiffness,
                    0.0f, 1.0f);
                const float yawDelta = std::remainder(
                    targetYaw - sVehicleCamera.baseYaw, 360.0f);
                if (rotationalStiffness >= 0.999f) {
                    // Stiffness 1: alignment owns no smoothing lag. The
                    // target pose itself is already render-interpolated.
                    sVehicleCamera.baseYaw += yawDelta;
                    sVehicleCamera.basePitch = targetPitch;
                } else {
                    const float rotationRate =
                        std::max(0.05f, rate * rotationalStiffness);
                    const float ease = 1.0f - std::exp(-rotationRate * dt);
                    const float yawStepRaw = yawDelta * ease;
                    const float pitchStepRaw =
                        (targetPitch - sVehicleCamera.basePitch) * ease;
                    const float maxAngularStep =
                        std::max(1.0f, cam.maxAngularSpeedDegPerSec) * dt;
                    const float largestStep = std::max(
                        std::fabs(yawStepRaw), std::fabs(pitchStepRaw));
                    const float angularScale =
                        largestStep > maxAngularStep && largestStep > 1e-6f
                            ? maxAngularStep / largestStep
                            : 1.0f;
                    sVehicleCamera.baseYaw += yawStepRaw * angularScale;
                    sVehicleCamera.basePitch += pitchStepRaw * angularScale;
                }
                camera.yaw = sVehicleCamera.baseYaw + sVehicleCamera.swivelYaw;
                camera.pitch = std::clamp(
                    sVehicleCamera.basePitch + sVehicleCamera.swivelPitch,
                    -85.0f, 85.0f);
                camera.updateVectors();
            }
            if (!camera.thirdPerson) {
                camera.fov = CamConfig::instance().effectiveData().fov;
                camera.pos = seatPosition + glm::vec3(0.0f, 0.0f, 0.55f);
            } else {
                const VehicleCameraSettings& vehicleCam = vehicleCameraSettings();
                const bool ballCam = localVehicle && localVehicle->ballCam;
                const float activeDistance = ballCam
                    ? vehicleCam.ballCamDistanceM : vehicleCam.distanceM;
                const float activeHeight = ballCam
                    ? vehicleCam.ballCamHeightM : vehicleCam.heightM;
                const float activeFov = ballCam
                    ? vehicleCam.ballCamFovDeg : vehicleCam.fovDeg;
                const float activeMinCarDistance = ballCam
                    ? vehicleCam.ballCamMinCarDistanceM
                    : vehicleCam.minCarDistanceM;
                camera.fov = activeFov;
                const glm::vec3 target = VehicleSystem::instance().localVehiclePosition();

                // Surface-relative camera frame. On the floor this stays world
                // up. On a wall the support normal pushes the camera into the
                // arena; on the ceiling it pushes down away from the ceiling.
                // The transition rotates along the real arc (never a component
                // mix through zero) and the per-frame step is capped, so a
                // support-normal switch cannot snap the view.
                const float upBlend = 1.0f - std::exp(
                    -vehicleCam.surfaceUpResponsePerSec * dt);
                const float upAngleDeg = glm::degrees(std::acos(glm::clamp(
                    glm::dot(sVehicleSurfaceUp, targetUp), -1.0f, 1.0f)));
                const float upMaxStepDeg =
                    std::max(1.0f, vehicleCam.surfaceUpMaxStepDegPerSec) * dt;
                const float upStepDeg =
                    glm::min(upAngleDeg * upBlend, upMaxStepDeg);
                sVehicleSurfaceUp = rotateUnitToward(
                    sVehicleSurfaceUp, targetUp, upStepDeg, carForwardAxis);

                // Rocket League stiffness: 1.0 is 1:1 (no trailing lag and no
                // hidden spring), 0.5 trails three car lengths at top speed,
                // 0.0 trails six. The trailing lag is a first-order follow with
                // tau = (1 - stiffness) * lagMax / topSpeed, so steady-state
                // extra distance is speed * tau. Collision stays rigid: the
                // stiffness value owns all lag, so 1.0 cannot acquire jitter.
                const float stiffness = glm::clamp(
                    ballCam ? vehicleCam.ballCamStiffness : vehicleCam.stiffness,
                    0.0f, 1.0f);
                const float lagTau = (1.0f - stiffness) *
                    vehicleCam.stiffnessLagMaxM /
                    std::max(1.0f, vehicleCam.topSpeedMps);
                if (!sVehicleCameraFollowInitialised) {
                    sVehicleCameraFollowInitialised = true;
                    sVehicleCameraFollowTarget = target;
                } else if (glm::length(target - sVehicleCameraFollowTarget) >
                           20.0f) {
                    // Respawn, teleport, or replay jump: do not drag the
                    // camera across the arena.
                    sVehicleCameraFollowTarget = target;
                    sVehicleCameraDistanceInitialised = false;
                } else if (lagTau > 1e-4f) {
                    const float alpha = 1.0f - std::exp(-dt / lagTau);
                    sVehicleCameraFollowTarget = glm::mix(
                        sVehicleCameraFollowTarget, target, alpha);
                } else {
                    sVehicleCameraFollowTarget = target;
                }
                camera.followSurface(sVehicleCameraFollowTarget,
                                     sVehicleSurfaceUp, activeDistance,
                                     activeHeight);
                cameraSetNextCollisionResponseRates(
                    vehicleCam.collisionResponseInPerSec,
                    vehicleCam.collisionResponseOutPerSec);
                camera.smoothCollision(sVehicleCameraFollowTarget, world, dt,
                    stiffness, false, !vehicleCam.occlusionFade, true,
                    vehicleCam.collisionPushbackM);
                bool collisionClearanceConflict = false;
                // Keep the normal car-clearance floor where possible, but
                // clamp immediately to the collision-safe limit. A conflict
                // means the world margin and car floor cannot both be met.
                {
                    const glm::vec3 toCamera = camera.pos - target;
                    const float distance = glm::length(toCamera);
                    const float worldSafeLimit = cameraLastCollisionHit()
                        ? std::max(0.0f, cameraLastCollisionDistance() -
                                           vehicleCam.collisionPushbackM)
                        : 1.0e9f;
                    // Normal framing owns distance/height. The floor only
                    // prevents approaching closer than intended; it never
                    // replaces the configured framing distance.
                    const float requestedMinimum =
                        std::max(0.05f, activeMinCarDistance);
                    if (!sVehicleCameraDistanceInitialised) {
                        sVehicleCameraDistanceInitialised = true;
                        sSmoothedVehicleCameraDistance = distance;
                    }
                    float desired = std::max(distance, requestedMinimum);
                    collisionClearanceConflict =
                        cameraLastCollisionHit() &&
                        worldSafeLimit < requestedMinimum;
                    if (cameraLastCollisionHit())
                        desired = std::min(desired, worldSafeLimit);
                    const float response = 1.0f - std::exp(
                        -vehicleCam.distanceResponsePerSec * dt);
                    sSmoothedVehicleCameraDistance = glm::mix(
                        sSmoothedVehicleCameraDistance, desired, response);
                    if (cameraLastCollisionHit())
                        // Collision safety wins over the smoothing rate.
                        sSmoothedVehicleCameraDistance = std::min(
                            sSmoothedVehicleCameraDistance, worldSafeLimit);
                    if (distance > 1e-4f)
                        camera.pos = target +
                            (toCamera / distance) *
                                sSmoothedVehicleCameraDistance;
                }

                // Presentation budget: cap the camera's own motion around the
                // target, not the target-following motion (the car can move
                // faster than any useful absolute camera cap). Collision and
                // respawn bypass the linear budget; the angular budget above
                // still applies.
                static glm::vec3 sPrevCameraBudgetPos{0.0f};
                static glm::vec3 sPrevCameraBudgetTarget{0.0f};
                static float sCameraRelativeSpeed = 0.0f;
                static bool sCameraBudgetInitialised = false;
                static bool sCameraBudgetBypassed = false;
                const glm::vec3 budgetTargetStep =
                    sVehicleCameraFollowTarget - sPrevCameraBudgetTarget;
                if (!sCameraBudgetInitialised)
                {
                    sCameraBudgetInitialised = true;
                    sPrevCameraBudgetPos = camera.pos;
                    sPrevCameraBudgetTarget = sVehicleCameraFollowTarget;
                    sCameraRelativeSpeed = 0.0f;
                    sCameraBudgetBypassed = false;
                }
                else if (!cameraLastCollisionHit() &&
                         glm::length(budgetTargetStep) < 2.0f)
                {
                    const glm::vec3 cameraStep =
                        camera.pos - sPrevCameraBudgetPos;
                    glm::vec3 relativeStep = cameraStep - budgetTargetStep;
                    const float maxRelativeStep =
                        std::max(0.1f, vehicleCam.maxRelativeSpeedMps) * dt;
                    if (glm::length(relativeStep) > maxRelativeStep)
                    {
                        relativeStep = glm::normalize(relativeStep) *
                            maxRelativeStep;
                        camera.pos = sPrevCameraBudgetPos +
                            budgetTargetStep + relativeStep;
                    }
                    sCameraRelativeSpeed = glm::length(relativeStep) /
                        std::max(dt, 1e-5f);
                    sCameraBudgetBypassed = false;
                    sPrevCameraBudgetPos = camera.pos;
                    sPrevCameraBudgetTarget = sVehicleCameraFollowTarget;
                }
                else
                {
                    // Collision or a teleport moved the camera outside the
                    // budget. Report the motion that actually rendered instead
                    // of claiming zero, so a watchdog can tell "budget ignored
                    // for collision" from "camera did not move".
                    const glm::vec3 cameraStep =
                        camera.pos - sPrevCameraBudgetPos;
                    sCameraRelativeSpeed = glm::length(
                        cameraStep - budgetTargetStep) / std::max(dt, 1e-5f);
                    sCameraBudgetBypassed = true;
                    sPrevCameraBudgetPos = camera.pos;
                    sPrevCameraBudgetTarget = sVehicleCameraFollowTarget;
                }

                // Occlusion only consumes the final pose. It never moves the
                // camera, changes collision, or feeds back into the simulation.
                if (glm::length(camera.pos - target) > 1e-4f)
                {
                    glm::vec3 ballTarget(0.0f);
                    bool hasBall = false;
                    if (const PhysicalEntity* ball = ArenaBall::find())
                    {
                        ballTarget = glm::vec3(ball->transform[3]);
                        hasBall = glm::length(ballTarget - camera.pos) > 1e-4f;
                    }
                    CameraWorldOcclusion::setTargets(
                        camera.pos, target, ballTarget, hasBall, true);
                }

                // Bounded presentation sample: 10 Hz is enough to see a whip
                // or a per-frame jump without flooding the client journal.
                {
                    static float sCameraStateTimer = 0.0f;
                    static glm::vec3 sCameraStatePos{0.0f};
                    static glm::vec3 sCameraStateFront{0.0f, 1.0f, 0.0f};
                    static bool sCameraStateInitialised = false;
                    if (!sCameraStateInitialised)
                    {
                        sCameraStateInitialised = true;
                        sCameraStatePos = camera.pos;
                        sCameraStateFront = camera.front;
                        sCameraStateTimer = 0.0f;
                    }
                    sCameraStateTimer += dt;
                    if (sCameraStateTimer >= 0.10f)
                    {
                        const glm::vec3 frontNow = glm::normalize(camera.front);
                        const glm::vec3 frontBefore =
                            glm::length(sCameraStateFront) > 1e-5f
                                ? glm::normalize(sCameraStateFront)
                                : frontNow;
                        const float linearSpeed =
                            glm::length(camera.pos - sCameraStatePos) /
                            sCameraStateTimer;
                        const float angularSpeed = glm::degrees(std::acos(
                            glm::clamp(glm::dot(frontNow, frontBefore),
                                       -1.0f, 1.0f))) /
                            sCameraStateTimer;
                        // Vertical screen margin of the car (0 at the frame
                        // edge, 1 at the centre). This is the evidence the
                        // creator asked for when tuning ball-cam framing.
                        const glm::vec3 toCar = target - camera.pos;
                        const float carDepth = glm::dot(toCar, camera.front);
                        if (carDepth > 0.01f)
                        {
                            const float halfFov = glm::radians(
                                std::max(camera.fov, 10.0f) * 0.5f);
                            const float ndcY =
                                (glm::dot(toCar, camera.up) / carDepth) /
                                std::max(std::tan(halfFov), 1e-4f);
                            carScreenMargin = 1.0f - std::fabs(ndcY);
                        }
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui,
                            StructuredLevel::Important,
                            "vehicle.camera.state", "vehicle-camera",
                            "camera motion budget sample", 0,
                            {{"position", {camera.pos.x, camera.pos.y,
                                           camera.pos.z}},
                             {"target", {sVehicleCameraFollowTarget.x,
                                          sVehicleCameraFollowTarget.y,
                                          sVehicleCameraFollowTarget.z}},
                             {"distance_m",
                              glm::length(camera.pos - target)},
                             {"configured_distance_m", activeDistance},
                             {"configured_height_m", activeHeight},
                             {"configured_pitch_deg",
                              ballCam ? vehicleCam.ballCamPitchDeg
                                      : vehicleCam.pitchDeg},
                             {"ball_cam_target_pitch_deg",
                              ballCamTargetPitchDeg},
                             {"ball_cam_extra_pitch_deg",
                              ballCamExtraPitchDeg},
                             {"ball_distance_m", ballDistanceM},
                             {"car_screen_margin", carScreenMargin},
                             {"min_car_distance_m", activeMinCarDistance},
                             {"collision_pushback_m",
                              vehicleCam.collisionPushbackM},
                             {"collision_min_distance_m",
                              vehicleCam.collisionMinDistanceM},
                             {"collision_response_in_per_sec",
                              vehicleCam.collisionResponseInPerSec},
                             {"collision_response_out_per_sec",
                              vehicleCam.collisionResponseOutPerSec},
                             {"distance_response_per_sec",
                              vehicleCam.distanceResponsePerSec},
                             {"surface_up_response_per_sec",
                              vehicleCam.surfaceUpResponsePerSec},
                             {"surface_up_max_step_deg_s",
                              vehicleCam.surfaceUpMaxStepDegPerSec},
                             {"air_pitch_follow", vehicleCam.airPitchFollow},
                             {"air_pitch_max_deg", vehicleCam.airPitchMaxDeg},
                             {"air_pitch_applied_deg", airPitchAppliedDeg},
                             {"air_pitch_abs_deg", std::fabs(airPitchAppliedDeg)},
                             {"car_pitch_deg", carPitchDeg},
                             {"surface_up_from_world_up_deg",
                              glm::degrees(std::acos(glm::clamp(
                                  glm::dot(sVehicleSurfaceUp,
                                           glm::vec3(0.0f, 0.0f, 1.0f)),
                                  -1.0f, 1.0f)))},
                             {"supported", cameraSupported},
                             {"airborne", !cameraSupported},
                             {"fov_deg", activeFov},
                             {"yaw_deg", camera.yaw},
                             {"pitch_deg", camera.pitch},
                             {"linear_speed_mps", linearSpeed},
                             {"relative_speed_mps", sCameraRelativeSpeed},
                             {"collision_budget_bypass", sCameraBudgetBypassed},
                             {"angular_speed_deg_s", angularSpeed},
                             {"max_relative_speed_mps",
                              vehicleCam.maxRelativeSpeedMps},
                             {"max_angular_speed_deg_s",
                              vehicleCam.maxAngularSpeedDegPerSec},
                             {"ball_cam", ballCam},
                             {"surface_up", {sVehicleSurfaceUp.x,
                                              sVehicleSurfaceUp.y,
                                              sVehicleSurfaceUp.z}},
                             {"collision_hit", cameraLastCollisionHit()},
                             {"collision_distance_m",
                              cameraLastCollisionHit()
                                  ? cameraLastCollisionDistance() : 0.0f},
                             {"collision_clearance_conflict",
                              collisionClearanceConflict},
                             {"snap_reason",
                              collisionClearanceConflict
                                  ? "collision_clearance_conflict"
                                  : cameraLastCollisionHit()
                                      ? "collision" : ""}},
                            __FILE__, __LINE__, __func__);
                        sCameraStateTimer = 0.0f;
                        sCameraStatePos = camera.pos;
                        sCameraStateFront = camera.front;
                    }
                }

                sVehicleCameraFollowLogTimer += dt;
                if (sVehicleCameraFollowLogTimer >= 3.0f) {
                    sVehicleCameraFollowLogTimer = 0.0f;
                    const float speed = localVehicle ? glm::length(glm::vec3(
                        localVehicle->originVelocity.x,
                        localVehicle->originVelocity.y, 0.0f)) : 0.0f;
                    StructuredLogger::instance().writeEvent(
                        // The client logger does not emit the Camera category
                        // (vehicle.camera.applied already uses Gui for the same
                        // reason), so the evidence sample must be Gui.
                        StructuredCategory::Gui, StructuredLevel::Important,
                        "vehicle.camera.follow", "vehicle-camera",
                        "vehicle camera stiffness follow distance", 0,
                        {{"stiffness", stiffness},
                         {"lag_tau_s", lagTau},
                         {"speed_mps", speed},
                         {"extra_distance_m", glm::length(
                             sVehicleCameraFollowTarget - target)},
                         {"expected_extra_m", speed * lagTau},
                         {"ball_cam", ballCam},
                         {"fov_deg", activeFov},
                         {"configured_distance_m", activeDistance},
                         {"configured_height_m", activeHeight},
                         {"min_car_distance_m", activeMinCarDistance},
                         {"surface_up", {sVehicleSurfaceUp.x,
                                          sVehicleSurfaceUp.y,
                                          sVehicleSurfaceUp.z}},
                         {"collision_hit", cameraLastCollisionHit()},
                         {"collision_distance_m",
                          cameraLastCollisionHit()
                              ? cameraLastCollisionDistance()
                              : 0.0f},
                         {"camera_distance_m", glm::length(
                             camera.pos - sVehicleCameraFollowTarget)}},
                        __FILE__, __LINE__, __func__);
                }
            }
        }
    } else if (!camera.thirdPerson) {
        // First-person camera at eye height
        camera.fov = CamConfig::instance().effectiveData().fov;
        const float crouchScale = player.crouching
            ? std::clamp(animationRuntimeSettings().crouchHeightScale, 0.1f, 1.0f)
            : 1.0f;
        float eyeHeight = PLAYER_HEIGHT * 0.52f * crouchScale;
        camera.pos = localCameraAnchor(player) + glm::vec3(0.0f, 0.0f, eyeHeight);
        // Apply punch for weapon recoil
        camera.pos += camera.front * glm::vec3(0.0f, 0.0f, 0.0f); // no offset
        // A bodycam override still owns the presentation spring on the plain
        // first-person path, when the local actor is not in ragdoll/aim mode.
        const auto& bodycam = CamConfig::instance().bodycamOverride();
        const bool wishSpringMode = bodycam &&
            CamConfig::instance().effectiveData().orientationMode != "head_world";
        if (bodycam && (wishSpringMode ||
            (!RagdollModeSystem::instance().isActive() &&
             !RagdollModeSystem::instance().aimActive()))) {
            camera.applyBodycamPose(camera.pos, camera.front, camera.up,
                player.pos, world, dt, bodycam->positionResponseSeconds,
                bodycam->rotationResponseSeconds,
                bodycam->settleDeadbandDegrees,
                bodycam->settlePositionMeters,
                bodycam->settleHoldTicks, false,
                bodycam->wallCollision, bodycam->wallProbeRadiusMeters);
        }
    } else {
        const auto camCfg = CamConfig::instance().effectiveData();
        camera.fov = camCfg.fov;
        camera.follow(localCameraAnchor(player), camCfg.offset, camCfg.positionStiffness);
        camera.smoothCollision(localCameraAnchor(player), world, dt, camCfg.positionStiffness, camCfg.stiffnessEnabled, camCfg.collisionEnabled, camCfg.collisionPushEnabled, camCfg.collisionPushback);
    }

    // In head-world mode mouse look remains the target, while the rendered
    // camera uses the world-space orientation of the physical head.
    if (CamConfig::instance().effectiveData().orientationMode == "head_world" &&
        !replayPlaybackActive && !gReplayEditor.isLoaded() &&
        !player.dead && !player.voidDeathTriggered &&
        (RagdollModeSystem::instance().isActive() ||
         RagdollModeSystem::instance().aimActive())) {
        const glm::mat4 headTransform =
            RagdollModeSystem::instance().getHeadTransform();
        const glm::quat headRotation = glm::normalize(
            glm::quat_cast(glm::mat3(headTransform)));
        const auto& ragdollConfig = RagdollModeConfig::instance().data();
        glm::vec3 localForward(1.0f, 0.0f, 0.0f);
        glm::vec3 localUp(0.0f, 0.0f, 1.0f);
        const auto axes = ragdollConfig.aim.find("head");
        if (axes != ragdollConfig.aim.end()) {
            localForward = axes->second.frontAxis;
            localUp = axes->second.upAxis;
        }
        const glm::vec3 headFront = glm::normalize(headRotation * localForward);
        glm::vec3 headUp = glm::normalize(headRotation * localUp);
        const glm::vec3 headRight = glm::normalize(glm::cross(headFront, headUp));
        if (glm::length(headRight) > 1e-4f)
            headUp = glm::normalize(glm::cross(headRight, headFront));
        const auto& bodycam = CamConfig::instance().bodycamOverride();
        // A bodycam override is explicitly a presentation spring. It must also
        // damp the fully active ragdoll head, not only the aim-only path.
        if (!camera.thirdPerson &&
            (!RagdollModeSystem::instance().isActive() || bodycam)) {
            glm::vec3 eyePosition = glm::vec3(headTransform[3]);
            if (bodycam) eyePosition += headRotation * bodycam->eyeOffsetMeters;
            if (bodycam) {
                static float previousYaw = 0.0f;
                static float previousPitch = 0.0f;
                static bool previousValid = false;
                const float yawDelta = previousValid
                    ? std::fabs(camera.yaw - previousYaw) : 0.0f;
                const float pitchDelta = previousValid
                    ? std::fabs(camera.pitch - previousPitch) : 0.0f;
                previousYaw = camera.yaw;
                previousPitch = camera.pitch;
                previousValid = true;
                const bool stationary =
                    glm::length(glm::vec2(player.vel.x, player.vel.y)) < 0.05f &&
                    player.ground.onGround;
                const bool looking = yawDelta > 0.01f || pitchDelta > 0.01f;
                camera.applyBodycamPose(eyePosition, headFront, headUp, player.pos,
                    world, dt, bodycam->positionResponseSeconds,
                    bodycam->rotationResponseSeconds,
                    bodycam->settleDeadbandDegrees,
                    bodycam->settlePositionMeters,
                    bodycam->settleHoldTicks,
                    stationary && !looking,
                    bodycam->wallCollision,
                    bodycam->wallProbeRadiusMeters);
            } else {
                camera.resetBodycamPose();
                camera.pos = eyePosition;
                camera.front = headFront;
                camera.up = headUp;
                camera.right = headRight;
            }
        } else {
            camera.front = headFront;
            camera.up = headUp;
            camera.right = headRight;
        }
    }

    // RMB FOV zoom is presentation-only. A gamemode may own a mode-level
    // override (Counter-Strike) whose input condition is simply "right mouse
    // held", independent of the physical aim-body mode; otherwise the
    // config/aimbody.json right-arm FOV values apply. Apply it after camera
    // mode selection so every camera mode uses the camconfig base FOV.
    if (!replayPlaybackActive && !gReplayEditor.isLoaded() &&
        !MapEditor::instance().active()) {
        const MimitaNet::CommunityMatchClient& fovMatch =
            MimitaNet::CommunityMatchClient::instance();
        const Gamemode& fovMode = GamemodeRegistry::instance().get(fovMatch.mode());

        // Reset the blend on a mode change, leaving the match, a death/
        // respawn (the local actor leaves Alive), or entering ragdoll mode.
        // The spectator camera block above is not touched.
        static float aimFovBlend = 0.0f;
        static std::string aimFovLastMode;
        static bool aimFovLastActive = false;
        const bool matchActive = fovMatch.active();
        const uint8_t actorState = matchActive
            ? fovMatch.localActorState(mpContext.localPlayerId)
            : (uint8_t)MimitaNet::ActorState::Alive;
        const bool actorAlive = actorState == (uint8_t)MimitaNet::ActorState::Alive;
        // In ragdoll mode RMB extends the right arm; it must not narrow the
        // camera FOV. Keep the blend at zero and ignore the held input.
        const bool ragdollSuppressAimFov = player.ragdollModeActive;
        if (fovMatch.mode() != aimFovLastMode || matchActive != aimFovLastActive ||
            !actorAlive || ragdollSuppressAimFov)
            aimFovBlend = 0.0f;
        aimFovLastMode = fovMatch.mode();
        aimFovLastActive = matchActive;

        const bool rmbHeld =
            effectiveGameplayMouseButton(engine.window(), GLFW_MOUSE_BUTTON_RIGHT);
        const auto scriptPolicy = LuauMotionPolicy::active();
        const MotionCameraPolicy* scriptCamera =
            (scriptPolicy && scriptPolicy->active && scriptPolicy->camera.enabled)
                ? &scriptPolicy->camera : nullptr;

        // Luau camera policy owns effective base FOV and aim transition with
        // precedence over the mode/actor preset. Previous CamConfig remains
        // untouched and is restored automatically when the policy clears.
        static float scriptFovCurrent = 0.0f;
        static float scriptFovFrom = 0.0f;
        static float scriptFovTarget = 0.0f;
        static float scriptFovElapsed = 0.0f;
        static float scriptFovDuration = 0.0f;
        static bool scriptFovInit = false;
        static bool scriptPolicyWasActive = false;
        static std::uint64_t scriptPolicyRevision = 0;
        static std::uint32_t scriptCameraTick = 0;
        static float scriptPreviousPolicyFov = 0.0f;
        ++scriptCameraTick;
        const float configBaseFov = CamConfig::instance().effectiveData().fov;
        if (!scriptFovInit)
        {
            scriptFovCurrent = scriptFovFrom = scriptFovTarget = configBaseFov;
            scriptFovInit = true;
        }
        if (scriptCamera)
        {
            const std::uint64_t revision = scriptPolicy->revision;
            if (!scriptPolicyWasActive || revision != scriptPolicyRevision)
            {
                scriptFovFrom = scriptFovCurrent;
                scriptFovTarget = scriptCamera->baseFov;
                scriptFovElapsed = 0.0f;
                scriptFovDuration = scriptCamera->transitionSeconds;
                scriptPolicyRevision = revision;
                scriptPreviousPolicyFov = scriptFovCurrent;
            }
            if (scriptFovDuration <= 0.0001f)
                scriptFovCurrent = scriptFovTarget;
            else if (scriptFovElapsed < scriptFovDuration)
            {
                scriptFovElapsed = std::min(scriptFovDuration,
                                            scriptFovElapsed + std::max(0.0f, dt));
                float t = scriptFovElapsed / scriptFovDuration;
                t = t * t * (3.0f - 2.0f * t);
                scriptFovCurrent = scriptFovFrom +
                                   (scriptFovTarget - scriptFovFrom) * t;
            }
            scriptPolicyWasActive = true;
        }
        else
        {
            if (scriptPolicyWasActive)
            {
                scriptFovFrom = scriptFovCurrent;
                scriptFovTarget = configBaseFov;
                scriptFovElapsed = 0.0f;
                scriptFovDuration = 0.15f;
                scriptPolicyWasActive = false;
            }
            if (scriptFovElapsed < scriptFovDuration)
            {
                scriptFovElapsed = std::min(scriptFovDuration,
                                            scriptFovElapsed + std::max(0.0f, dt));
                float t = scriptFovElapsed / scriptFovDuration;
                t = t * t * (3.0f - 2.0f * t);
                scriptFovCurrent = scriptFovFrom +
                                   (scriptFovTarget - scriptFovFrom) * t;
            }
            else
            {
                scriptFovCurrent = configBaseFov;
            }
        }

        bool held = false;
        float multiplier = 1.0f;
        float duration = 0.5f;
        std::string easing = "ease_in_out";
        if (scriptCamera) {
            held = scriptCamera->aimInput == "right_mouse" && rmbHeld;
            multiplier = scriptCamera->aimFovScale;
            duration = std::max(0.01f, scriptCamera->aimTransitionSeconds);
            easing = scriptCamera->easing;
        } else if (fovMode.aimFov.enabled) {
            held = fovMode.aimFov.input == "right_mouse" && rmbHeld;
            multiplier = fovMode.aimFov.multiplier;
            duration = fovMode.aimFov.duration;
            easing = fovMode.aimFov.easing;
        } else {
            held = AimBodyConfig::instance().rightArmPointingRmb() && rmbHeld;
            multiplier = AimBodyConfig::instance().rightArmPointingFovMultiplier();
            duration = AimBodyConfig::instance().rightArmPointingFovDuration();
            easing = AimBodyConfig::instance().rightArmPointingFovEasing();
        }
        if (player.usesMeleeAuthoredPose() || ragdollSuppressAimFov) held = false;
        aimFovBlend = updateAimFovBlend(aimFovBlend, held, dt, duration);
        const float fovBase = scriptCamera ? scriptFovCurrent
                         : (scriptPolicyWasActive ? scriptFovCurrent
                                                  : configBaseFov);
        // The vehicle camera owns its FOV (config/cameras/vehicle-camera.json,
        // 110 degrees). The combat aim-FOV block ran after the vehicle branch
        // and overwrote it, so the arena never actually rendered at 110.
        const bool vehicleDriverCamera =
            VehicleSystem::instance().hasLocalDriver() &&
            !player.ragdollModeActive && !player.dead &&
            !player.voidDeathTriggered;
        if (!vehicleDriverCamera) {
            camera.fov = applyAimFov(fovBase, multiplier,
                                     aimFovEase(easing, aimFovBlend));
            // Per-actor tool/presentation FOV modifier (scope 0.5x). Identity
            // when no modifier is active, so all non-trainer modes are unchanged.
            const float toolFovScale = AimTools::clientFovScaleForLocalPlayer();
            if (toolFovScale > 0.0f &&
                std::fabs(toolFovScale - 1.0f) > 1e-4f)
                camera.fov *= toolFovScale;
        }
        if (scriptCamera &&
            (scriptCameraTick % 30 == 1 || scriptFovElapsed < scriptFovDuration ||
             scriptPolicyRevision != scriptPolicy->revision))
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "camera.policy.applied", "luau-camera", "effective fov",
                scriptCameraTick,
                nlohmann::json{{"policy_revision", scriptPolicy->revision},
                               {"base_fov", fovBase},
                               {"target_base_fov", scriptCamera->baseFov},
                               {"applied_fov", camera.fov},
                               {"aim_fov_scale", multiplier},
                               {"aim_transition_seconds", duration},
                               {"aim_fov_held", held},
                               {"aim_blend", aimFovBlend},
                               {"transition_active",
                                scriptFovElapsed < scriptFovDuration},
                               {"tick", scriptCameraTick}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        static bool aimFovRagdollSuppressLogged = false;
        if (ragdollSuppressAimFov != aimFovRagdollSuppressLogged) {
            aimFovRagdollSuppressLogged = ragdollSuppressAimFov;
            if (StructuredLogger::instance().shouldLog(
                    StructuredCategory::Ragdoll, StructuredLevel::Important)) {
                nlohmann::json fields = {
                    {"ragdoll_active", ragdollSuppressAimFov},
                    {"rmb_held", rmbHeld},
                    {"aim_fov_held", held},
                    {"base_fov", fovBase},
                    {"applied_fov", camera.fov}
                };
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Ragdoll, StructuredLevel::Important,
                    "ragdoll.aim_fov_suppressed", "CAMERA_AIM_FOV",
                    ragdollSuppressAimFov
                        ? "Ragdoll suppresses RMB aim-FOV; FOV stays at base"
                        : "Ragdoll ended; RMB aim-FOV allowed again",
                    0, fields, __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    // Luau camera-policy restoration evidence. This runs even when the map
    // editor becomes active during Play Test exit (the presentation block
    // above is intentionally skipped in the editor).
    {
        static bool sLuauCameraPolicySeen = false;
        static std::uint64_t sLuauCameraPolicyRevision = 0;
        static float sLuauCameraLastAppliedFov = 0.0f;
        const auto outerPolicy = LuauMotionPolicy::active();
        const bool outerActive = outerPolicy && outerPolicy->active &&
                                 outerPolicy->camera.enabled;
        if (outerActive)
        {
            sLuauCameraPolicySeen = true;
            sLuauCameraPolicyRevision = outerPolicy->revision;
            sLuauCameraLastAppliedFov = camera.fov;
        }
        else if (sLuauCameraPolicySeen)
        {
            sLuauCameraPolicySeen = false;
            const float restoredFov = CamConfig::instance().effectiveData().fov;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "camera.policy.restored", "luau-camera",
                "policy cleared; previous camera settings restored",
                static_cast<std::uint32_t>(player.movementSimulationTick),
                nlohmann::json{{"policy_revision", sLuauCameraPolicyRevision},
                               {"previous_fov", sLuauCameraLastAppliedFov},
                               {"restored_fov", restoredFov},
                               {"tick", player.movementSimulationTick}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Debug: final camera state after all evaluation
    if ((gReplayEditor.isLoaded() || replayPlaybackActive) &&
        (!isReplayExportActive() || gReplayExportVerbose)) {
        Debug::log(Debug::Category::Replay,
            "[RPLE CAM FINAL] tick=%u pos=(%.2f %.2f %.2f) look=(%.4f %.4f %.4f)"
            " fov=%.0f roll=%.1f\n",
            gReplayPlayer.currentTick(),
            camera.pos.x, camera.pos.y, camera.pos.z,
            camera.front.x, camera.front.y, camera.front.z,
            camera.fov, camera.roll);
    }

    setAudioListener(camera.pos, camera.front);
    EffectPartSystem::instance().setWorld(world);
    if (replayPlaybackActive) {
        const double tFx0 = replayExportNowSec();
        static thread_local std::vector<ReplayEffectEvent> effects;
        gReplayPlayer.takeTriggeredEffects(effects);
        for (const ReplayEffectEvent& effect : effects) {
            if (!ReplayWorld::isEffectVisible(effect)) continue;
            if (gReplayExportVerbose)
                printf("[REPLAY EFFECT] type=%s pos=(%.1f %.1f %.1f) label=%s\n",
                       effect.type.c_str(),
                       effect.position.x, effect.position.y, effect.position.z,
                       effect.label.c_str());
            // Track effect duplicates for world hit effects
            std::string effectKey = effect.type + ":" + std::to_string((int)effect.position.x) + "," + std::to_string((int)effect.position.y) + "," + std::to_string((int)effect.position.z);
            if (effectKey == gRplxLastEffectKey)
                gRplxEffectDuplicateCount++;
            gRplxLastEffectKey = effectKey;
            if (effect.type == "impact_world" || effect.type == "hit_burst" || effect.type == "debris_block")
            {
                RPLXDEBUG("[EFFECT] frame=? tick=? type=%s source=recorded_replay pos=(%.2f %.2f %.2f) spawned=YES reason=playback duplicate=%d\n",
                          effect.type.c_str(),
                          effect.position.x, effect.position.y, effect.position.z,
                          gRplxEffectDuplicateCount);
            }
            if (effect.type == "impact_world") gRplxImpactWorldCount++;
            else if (effect.type == "hit_burst") gRplxHitBurstCount++;
            else if (effect.type == "debris_block") gRplxDebrisBlockCount++;
            if (effect.type == "chat") {
                ActorChatState& chatState = gReplayChatStates[effect.sourceActorId];
                addChatMessage(chatState, effect.assetId, effect.sourceActorId);
                if (mimita::game::chatHistoryPtr()) {
                    ChatHistoryEntry entry;
                    entry.messageId = ((uint64_t)(uint32_t)effect.spawnTick << 32) |
                        (uint64_t)std::hash<std::string>{}(effect.sourceActorId + effect.assetId);
                    entry.serverTick = (uint64_t)std::max(effect.spawnTick, 0);
                    entry.senderName = effect.sourceActorId;
                    entry.text = effect.assetId;
                    gChatHistory.append(entry);
                    gChatWindowVisible = true;
                }
                if (!isReplayExportActive())
                    playChatSound((int)effect.assetId.size());
            } else if (effect.type == "gunshot") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=gunshot tick=%d from=(%.2f %.2f %.2f) to=(%.2f %.2f %.2f) source=%s weapon=%s\n",
                    effect.spawnTick, effect.from.x, effect.from.y, effect.from.z,
                    effect.to.x, effect.to.y, effect.to.z, effect.sourceActorId.c_str(),
                    effect.assetId.c_str());
                const bool muzzleLighting = !isReplayExportActive() || gExportConfig.effects.muzzleLighting;
                const bool muzzleFlash = !isReplayExportActive() || gExportConfig.effects.muzzleFlash;
                float sizeScale = effect.scale.x > 0.0f ? effect.scale.x : 1.0f;
                EffectPartSystem::instance().spawnMuzzleFlash(
                    effect.from, effect.sourceActorId, sizeScale, effect.assetId,
                    muzzleFlash, muzzleLighting);
                const WeaponDefinition* weapon = effect.assetId.empty()
                    ? nullptr : WeaponRegistry::instance().get(effect.assetId);
                const bool isHitscan = weapon
                    ? weapon->hitscan
                    : effect.assetId != "rocket_launcher";
                if (isHitscan) {
                    EffectPartSystem::instance().spawnTracer(
                        effect.from, effect.to, effect.sourceActorId, sizeScale, effect.assetId);
                } else {
                    Debug::log(Debug::Category::Replay,
                        "[REPLAY EFFECT] gunshot has projectile behavior; tracer suppressed weapon=%s\n",
                        effect.assetId.c_str());
                }
            } else if (effect.type == "blood_spurt_emitter") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=blood_spurt_emitter tick=%d pos=(%.2f %.2f %.2f) dir=(%.2f %.2f %.2f) source=%s target=%s\n",
                    effect.spawnTick, effect.position.x, effect.position.y, effect.position.z,
                    effect.direction.x, effect.direction.y, effect.direction.z,
                    effect.sourceActorId.c_str(), effect.targetActorId.c_str());
                EffectPartSystem::instance().spawnBloodEffect(
                    effect.position, effect.direction, 50.0f,
                    effect.sourceActorId, effect.targetActorId);
                if (effect.sourceActorId == gReplayPlayer.killerId() &&
                    !isReplayExportActive())
                    hitmarker();
            } else if (effect.type == "dash") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=dash tick=%d pos=(%.2f %.2f %.2f)\n",
                    effect.spawnTick, effect.position.x, effect.position.y, effect.position.z);
                EffectPartSystem::instance().spawnDash(effect.position);
            } else if (effect.type == "footstep") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=footstep tick=%d pos=(%.2f %.2f %.2f)\n",
                    effect.spawnTick, effect.position.x, effect.position.y, effect.position.z);
                EffectPartSystem::instance().spawnFootstep(effect.position);
            } else if (effect.type == "impact_world") {
                // Recreate the surface effects here; HitEffects::onHit is not
                // called during playback because it also owns live hit feedback.
                if (!isReplayExportActive() || gExportConfig.effects.worldDebris)
                    EffectPartSystem::instance().spawnWorldDebris(
                        effect.position, effect.normal, 1.0f);
                if (!isReplayExportActive() || gExportConfig.effects.bulletHoles)
                    EffectPartSystem::instance().spawnBulletImpact(
                        effect.position, effect.normal, 1.0f);
                if (!isReplayExportActive() || gExportConfig.effects.worldCracks)
                    EffectPartSystem::instance().spawnWorldCracks(
                        effect.position, effect.normal, effect.direction, 1.0f);
            } else if (effect.type == "debris_block") {
                // No-op: impact_world already spawns the full debris burst.
                // Per-particle debris_block events recorded during gameplay
                // must not spawn another full burst here.
            } else if (effect.type == "hit_burst") {
                // Reconstruct HitBurstEffect from replay data so it renders
                // identically to live gameplay (sphere timeline, elongated sphere, etc.)
                {
                    constexpr int MAX_BURSTS = 64;
                    extern HitBurstEffect gBursts[MAX_BURSTS];
                    extern int gBurstCount;
                    if (gBurstCount < MAX_BURSTS) {
                        HitBurstEffect& b = gBursts[gBurstCount++];
                        b = HitBurstEffect{};
                        b.position = effect.position;
                        b.direction = glm::length(effect.direction) > 0.001f
                            ? glm::normalize(effect.direction)
                            : glm::vec3(0.0f, 0.0f, 1.0f);
                        b.normal = glm::length(effect.normal) > 0.001f
                            ? glm::normalize(effect.normal)
                            : -b.direction;
                        b.spawnTick = gGlobalTick;
                        b.totalTicks = std::max(1, (int)(effect.lifetime * 60.0f));
                        b.alive = true;
                        b.dashBurst = effect.dashBurst;
                        b.dashSpeed = effect.dashSpeed;
                        b.burstType = (BurstType)effect.burstType;
                    }
                }
            } else if (effect.type == "impact_entity") {
                // Visual effects are separate events; no action needed.
            } else if (effect.type == "muzzle_flash") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=muzzle_flash tick=%d pos=(%.2f %.2f %.2f) source=%s weapon=%s\n",
                    effect.spawnTick, effect.position.x, effect.position.y, effect.position.z,
                    effect.sourceActorId.c_str(), effect.assetId.c_str());
                const bool muzzleFlash = !isReplayExportActive() || gExportConfig.effects.muzzleFlash;
                const bool muzzleLighting = !isReplayExportActive() || gExportConfig.effects.muzzleLighting;
                float sizeScale = effect.scale.x > 0.0f ? effect.scale.x : 1.0f;
                EffectPartSystem::instance().spawnMuzzleFlash(
                    effect.position, effect.sourceActorId, sizeScale, effect.assetId,
                    muzzleFlash, muzzleLighting);
            } else if (effect.type == "tracer") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=tracer tick=%d from=(%.2f %.2f %.2f) to=(%.2f %.2f %.2f) source=%s\n",
                    effect.spawnTick, effect.from.x, effect.from.y, effect.from.z,
                    effect.to.x, effect.to.y, effect.to.z, effect.sourceActorId.c_str());
                EffectPartSystem::instance().spawnTracer(
                    effect.from, effect.to, effect.sourceActorId);
            } else if (effect.type == "projectile_spawn") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=projectile_spawn tick=%d pos=(%.2f %.2f %.2f) velocity=(%.2f %.2f %.2f)\n",
                    effect.spawnTick, effect.position.x, effect.position.y, effect.position.z,
                    effect.velocity.x, effect.velocity.y, effect.velocity.z);
                if (effect.eventId == 0 || gReplayRocketEvents.insert(effect.eventId).second) {
                    RocketLauncherState::Rocket rocket;
                    rocket.position = effect.position;
                    rocket.prevPosition = effect.position;
                    rocket.velocity = effect.velocity;
                    rocket.lifetime = std::max(effect.lifetime, 0.1f);
                    rocket.maxLifetime = rocket.lifetime;
                    rocket.replayEventId = effect.eventId;
                    gReplayRocketState.activeRockets.push_back(rocket);
                    Debug::log(Debug::Category::Replay,
                        "[REPLAY ROCKET] spawn event=%llu tick=%u pos=(%.2f %.2f %.2f)\n",
                        (unsigned long long)effect.eventId, gReplayPlayer.currentTick(),
                        effect.position.x, effect.position.y, effect.position.z);
                }
            } else if (effect.type == "impact_tick") {
                const bool configDrivenImpactTick = effect.label == "hitfx.impactTick";
                const auto& impactTickConfig = HitEffects::config().impactTick;
                if (configDrivenImpactTick && !impactTickConfig.enabled) {
                    if (isHitFxTraceEnabled()) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Rendering, StructuredLevel::Important,
                            "hitfx.impact_tick.decision", "hitfx-impact-tick", "suppressed", (uint32_t)gGlobalTick,
                            nlohmann::json{{"decision", "suppressed"}, {"source", "replay"},
                                           {"config_enabled", false}, {"effect_created", false},
                                           {"position", {effect.position.x, effect.position.y, effect.position.z}}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                    continue;
                }
                EffectPart impact;
                impact.position = effect.position;
                impact.color = glm::vec3(effect.color);
                impact.alpha = effect.alpha;
                impact.scale = effect.scale.x;
                impact.endScale = effect.endScale.x;
                impact.maxLifetime = std::max(effect.lifetime, 1.0f / 60.0f);
                impact.replayType = "impact_tick";
                impact.label = effect.label;
                impact.sticky = true;
                EffectPart* spawned = EffectPartSystem::instance().spawn(impact);
                if (configDrivenImpactTick && isHitFxTraceEnabled()) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Rendering, StructuredLevel::Important,
                        "hitfx.impact_tick.decision", "hitfx-impact-tick", "replay", (uint32_t)gGlobalTick,
                        nlohmann::json{{"decision", spawned ? "spawned" : "rejected"},
                                       {"source", "replay"}, {"config_enabled", impactTickConfig.enabled},
                                       {"effect_created", spawned != nullptr},
                                       {"position", {effect.position.x, effect.position.y, effect.position.z}},
                                       {"radius", effect.scale.x}, {"lifetime_seconds", effect.lifetime}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            } else if (effect.type == "death_ellipsoid") {
                glm::vec3 dir = glm::length(effect.to - effect.from) > 0.001f
                    ? glm::normalize(effect.to - effect.from)
                    : glm::vec3(1.0f, 0.0f, 0.0f);
                float len = glm::length(effect.to - effect.from);
                const auto& deCfg = HitEffects::config().deathEllipsoid;
                float rad = effect.scale.x > 0.0f ? effect.scale.x : deCfg.radius;
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=death_ellipsoid tick=%d from=(%.2f %.2f %.2f) to=(%.2f %.2f %.2f) len=%.2f rad=%.2f alpha=%.2f\n",
                    effect.spawnTick, effect.from.x, effect.from.y, effect.from.z,
                    effect.to.x, effect.to.y, effect.to.z, len, rad, effect.alpha);
                EffectPartSystem::instance().spawnDeathEllipsoid(
                    effect.from, dir, len, rad, std::max(effect.lifetime, 0.1f));
            } else if (effect.type == "damage_number") {
                if (!effect.label.empty()) {
                    int damage = 0;
                    try { damage = std::stoi(effect.label); } catch (...) {}
                    Debug::log(Debug::Category::Replay,
                        "[REPLAY EFFECT] spawned type=damage_number tick=%d pos=(%.2f %.2f %.2f) damage=%d target=%s\n",
                        effect.spawnTick, effect.position.x, effect.position.y, effect.position.z,
                        damage, effect.targetActorId.c_str());
                    EffectPartSystem::instance().spawnDamage(
                        effect.position, effect.targetActorId, damage);
                }
            } else if (effect.type == "damage_impact_sphere") {
                glm::vec3 dir = glm::length(effect.to - effect.from) > 0.001f
                    ? glm::normalize(effect.to - effect.from)
                    : glm::vec3(1.0f, 0.0f, 0.0f);
                EffectPartSystem::instance().spawnDamageImpactSphere(
                    effect.position, dir, effect.targetActorId);
            } else if (effect.type == "godball") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=godball tick=%d pos=(%.2f %.2f %.2f) scale=(%.2f %.2f %.2f) color=(%.2f %.2f %.2f %.2f) alpha=%.2f\n",
                    effect.spawnTick, effect.position.x, effect.position.y, effect.position.z,
                    effect.scale.x, effect.scale.y, effect.scale.z,
                    effect.color.x, effect.color.y, effect.color.z, effect.color.w,
                    effect.alpha);
                DebugVis::drawFilledSphere(camera, effect.position, effect.scale.x, effect.color);
                DebugVis::drawWireSphere(camera, effect.position, effect.scale.x, {0.4f, 0.6f, 1.0f, 1.0f});
            } else if (effect.type == "godball_rope") {
                glm::vec3 dir = effect.to - effect.from;
                float dist = glm::length(dir);
                if (dist > 0.01f) {
                    constexpr int SEGMENTS = 6;
                    constexpr float ROPE_RADIUS = 0.025f;
                    glm::vec3 segDir = dir / (float)SEGMENTS;
                    glm::vec3 current = effect.from;
                    for (int i = 0; i < SEGMENTS; i++) {
                        glm::vec3 next = current + segDir;
                        glm::vec3 mid = (current + next) * 0.5f;
                        glm::vec3 axis = next - current;
                        float segLen = glm::length(axis);
                        if (segLen > 0.001f) {
                            DebugVis::drawFilledCylinder(camera, mid, glm::normalize(axis),
                                                          ROPE_RADIUS, segLen, {0.6f, 0.5f, 0.3f, 0.9f});
                        }
                        current = next;
                    }
                }
            } else if (!effect.type.empty() &&
                       effect.type != "corpse_spawn") {
                Debug::log(Debug::Category::Replay,
                    "[REPLAY EFFECT] spawned type=%s tick=%d pos=(%.2f %.2f %.2f) scale=(%.2f %.2f %.2f) endScale=(%.2f %.2f %.2f) color=(%.2f %.2f %.2f %.2f) alpha=%.2f lifetime=%.2f\n",
                    effect.type.c_str(), effect.spawnTick,
                    effect.position.x, effect.position.y, effect.position.z,
                    effect.scale.x, effect.scale.y, effect.scale.z,
                    effect.endScale.x, effect.endScale.y, effect.endScale.z,
                    effect.color.x, effect.color.y, effect.color.z, effect.color.w,
                    effect.alpha, effect.lifetime);
                EffectPart spawnParams;
                spawnParams.position = effect.position;
                spawnParams.color = effect.color;
                spawnParams.velocity = effect.velocity;
                spawnParams.maxLifetime = std::max(effect.lifetime, 0.1f);
                spawnParams.replayType = effect.type;
                spawnParams.label = effect.label;
                spawnParams.scale = effect.scale.x > 0.0f ? effect.scale.x : 0.2f;
                spawnParams.endScale = effect.endScale.x > 0.0f ? effect.endScale.x : 0.01f;
                spawnParams.alpha = effect.alpha;
                spawnParams.endPosition = effect.to;
                spawnParams.rotation = effect.rotation;
                spawnParams.normal = effect.normal;
                spawnParams.thickness = effect.thickness;
                spawnParams.endThickness = effect.endThickness;
                spawnParams.billboardText = effect.billboardText;
                spawnParams.beam = effect.beam;
                spawnParams.gravity = effect.gravity;
                if (effect.type.rfind("cosmetic_", 0) == 0) {
                    MimitaEffects::applyCosmeticReplayStyle(effect.type,
                                                            spawnParams);
                    spawnParams.halfSize = effect.scale * 0.5f;
                    spawnParams.affectedByGravity = effect.gravity > 0.0f;
                }
                EffectPartSystem::instance().spawn(spawnParams);
            }
        }
        // takeTriggeredEffects() swaps ownership with this reusable buffer.
        // Clear the consumed batch so it cannot be swapped back and replayed
        // on the next rendered frame.
        effects.clear();
        gExportFrameTimings.weaponEventsMs +=
            (replayExportNowSec() - tFx0) * 1000.0;
        {
            const double tAud0 = replayExportNowSec();
            const ReplayCameraMode camMode =
                gReplayPlayer.cameraController().mode();
            std::string viewedEntity;
            switch (camMode) {
                case ReplayCameraMode::Freecam:
                    break;
                case ReplayCameraMode::Recorded:
                case ReplayCameraMode::FirstPerson:
                case ReplayCameraMode::Orbit:
                    viewedEntity = gReplayPlayer.killerId();
                    break;
                case ReplayCameraMode::Victim:
                    viewedEntity = gReplayPlayer.victimId();
                    break;
            }
            static thread_local std::vector<ReplaySoundEvent> sounds;
            gReplayPlayer.takeTriggeredSounds(sounds);
            for (const ReplaySoundEvent& sound : sounds) {
                bool play = true;
                if (sound.soundPath == "hitmarker1") {
                    play = ReplayShouldPlayHitmarkerAudio(
                        gReplayPlayer.killerId(), camMode, viewedEntity);
                }
                if (!play)
                    continue;
                {
                    glm::vec3 toSound = sound.position - camera.pos;
                    float dist = glm::length(toSound);
                    if (gReplayExportVerbose)
                        Debug::warn(Debug::Category::Replay, "[REPLAY AUDIO] triggered tick=%d name=%s world=%d listenerValid=%d pos=(%.2f %.2f %.2f) camera=(%.2f %.2f %.2f) dist=%.2f vol=%.2f maxDist=%.2f\n",
                                    sound.tick,
                                    sound.soundPath.c_str(), (int)sound.world, (int)sound.listenerValid,
                                    sound.position.x, sound.position.y, sound.position.z,
                                    camera.pos.x, camera.pos.y, camera.pos.z,
                                    dist, sound.volume, sound.maxDistance);
                    // Structured log: replay sound trigger
                    if (StructuredLogger::instance().shouldLog(
                            StructuredCategory::Audio, StructuredLevel::Important)) {
                        StructuredLogger::Entry se;
                        se.category = StructuredCategory::Audio;
                        se.level = StructuredLevel::Important;
                        se.eventId = "REPLAY_SOUND_TRIGGER";
                        se.correlationId = "REPLAY_FRAME_" + std::to_string(gReplayPlayer.currentTick());
                        se.reason = "Replay sound triggered during playback";
                        se.sourceFile = __FILE__;
                        se.sourceLine = __LINE__;
                        se.functionName = __FUNCTION__;
                        se.tick = gReplayPlayer.currentTick();
                        se.numericKeys = {"triggerTick","dist","volume","recordedPitch"};
                        se.numericExpected = {(double)sound.tick,(double)dist,(double)sound.volume,(double)sound.pitch};
                        se.numericActual = se.numericExpected;
                        StructuredLogger::instance().write(se);
                    }
                }
                float pbspeedMul = 1.0f;
                if (gReplayEditor.isLoaded())
                    pbspeedMul = gReplayEditor.playbackSpeedAtTick((int)gReplayPlayer.currentTick());
                // During export the clip audio is mixed into the MP4 separately;
                // do not also play the sounds live.
                if (!isReplayExportActive())
                    playWorldSound(
                        sound.soundPath, sound.position,
                        sound.volume, sound.pitch * pbspeedMul,
                        sound.maxDistance > 0.0f ? sound.maxDistance : 40.0f);
            }
            // takeTriggeredSounds() also uses swap() into this reusable buffer.
            sounds.clear();
            gExportFrameTimings.audioEventsMs +=
                (replayExportNowSec() - tAud0) * 1000.0;
        }
    }
    if (replayPlaybackActive) {
        const WeaponDefinition* rocketDef = WeaponRegistry::instance().get("rocket_launcher");
        if (rocketDef) {
            while (gReplayRocketSimTick < gReplayPlayer.currentTick()) {
                WeaponRocketLauncher::update(
                    gReplayRocketState, *rocketDef, gReplayRocketRuntime,
                    player, npcSystem, world, camera, 1.0f / 60.0f,
                    nullptr, true);
                ++gReplayRocketSimTick;
            }
        }
    }

    // Coupling diagnostic: orientation change per unit of position movement
    if (replayPlaybackActive && (!isReplayExportActive() || gReplayExportVerbose))
        logCouplingDiagnostic(camera, gReplayPlayer.currentTick());

    // Log view matrix for debug verification during export
    if (isReplayExportActive() && gReplayExportVerbose &&
            StructuredLogger::instance().shouldLog(
                StructuredCategory::Camera, StructuredLevel::Trace)) {
        glm::mat4 view = camera.getView();
        StructuredLogger::Entry ve;
        ve.category = StructuredCategory::Camera;
        ve.level = StructuredLevel::Trace;
        ve.eventId = "CAM_VIEW_MATRIX";
        ve.correlationId = "REPLAY_FRAME_" + std::to_string(gReplayPlayer.currentTick());
        ve.reason = "View matrix after all camera processing";
        ve.sourceFile = __FILE__;
        ve.sourceLine = __LINE__;
        ve.functionName = __FUNCTION__;
        ve.tick = gReplayPlayer.currentTick();
        ve.numericKeys = {
            "m00","m01","m02","m03",
            "m10","m11","m12","m13",
            "m20","m21","m22","m23",
            "m30","m31","m32","m33"};
        ve.numericExpected = {
            view[0][0],view[0][1],view[0][2],view[0][3],
            view[1][0],view[1][1],view[1][2],view[1][3],
            view[2][0],view[2][1],view[2][2],view[2][3],
            view[3][0],view[3][1],view[3][2],view[3][3]};
        ve.numericActual = ve.numericExpected;
        StructuredLogger::instance().write(ve);
    }

    JitterProbe::sampleCamera(THE_CAMERA.pos,
        glm::vec3(THE_CAMERA.pitch, THE_CAMERA.yaw, 0.0f), dt);
}



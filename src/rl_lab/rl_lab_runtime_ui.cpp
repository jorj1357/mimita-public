// R-RL-LAB-01/03/05/06/07/08/12: in-game production lab surface.
// Real solver states and Newton's authentic truth package are value reads; the
// freeplay world is not stepped or modified by this runtime.

#include "rl_lab/rl_lab_runtime_ui.h"

#include "rl_lab/rl_lab.h"
#include "rl_lab/rl_lab_package.h"
#include "rl_lab/rl_lab_production.h"

#include "camera.h"
#include "debug/structured-log.h"
#include "debug/debug-visuals.h"
#include "gui/gui-coord.h"
#include "gui/ui-system.h"
#include "vehicles/vehicle-system.h"
#include "vehicles/vehicle-types.h"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace DebugVis {
void flushDiagnosticLines(const Camera& camera);
}

namespace rl_lab {
namespace {

struct Runtime {
    bool open = false;
    bool ghostVisible = true;
    std::shared_ptr<RecordingPackage> package;
    std::unique_ptr<LabController> controller;
    std::string status;
};

Runtime& runtime() {
    static Runtime state;
    return state;
}

LabProject packageProject(const RecordingPackage& package) {
    LabProject project;
    project.recording_id = package.recording;
    project.segment_id = std::to_string(package.segment);
    project.recording_hash = package.recording_sha256;
    project.recorded_ticks = package.ticks;
    Branch branch;
    branch.id = "b0";
    branch.fork_tick = 0;
    branch.comparable_through = package.ticks;
    branch.kind = BranchKind::Recorded;
    branch.inputs = package.controls;
    project.branches.emplace(branch.id, std::move(branch));
    project.current_branch = "b0";
    return project;
}

TickInputs currentLiveInputs() {
    TickInputs inputs;
    VehicleSystem& vehicles = VehicleSystem::instance();
    const VehicleState* state = vehicles.find(vehicles.localVehicleId());
    if (!state)
        return inputs;
    PlayerControls& c = inputs.players[0];
    c.throttle = std::clamp(state->throttle - state->brake, -1.0f, 1.0f);
    c.steer = std::clamp(state->steer, -1.0f, 1.0f);
    c.pitch = std::clamp(state->pitchInput, -1.0f, 1.0f);
    c.yaw = std::clamp(state->yawInput, -1.0f, 1.0f);
    c.roll = std::clamp(state->rollInput, -1.0f, 1.0f);
    c.jump = state->jumpHeld;
    c.boost = state->boostInput > 0.5f;
    c.handbrake = state->handbrake > 0.5f || state->powerslide;
    return inputs;
}

std::string stateHash(const LabController& controller) {
    const StepResult* state = controller.current_state();
    return state ? state->state_hash : std::string();
}

void emitAction(const char* event, const char* reason) {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return;
    const LabController& c = *rt.controller;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        event, "rl-lab-runtime", reason, static_cast<uint32_t>(c.tick()),
        {{"backend", c.backend_label()},
         {"session_identity", c.session_identity()},
         {"tick", c.tick()},
         {"playback_seconds", c.playback_seconds()},
         {"branch", c.current_branch().id},
         {"branch_kind", c.current_branch().kind == BranchKind::Live
                             ? "live"
                             : (c.current_branch().kind == BranchKind::Edited
                                    ? "edited" : "recorded")},
         {"comparable_through", c.current_branch().comparable_through},
         {"playing", c.playing()},
         {"speed", c.speed()},
         {"state_digest", stateHash(c)}},
        __FILE__, __LINE__, __func__);
}

void queueLiveForStep(LabController& c) {
    if (c.current_branch().kind != BranchKind::Live)
        return;
    if (c.tick() >= c.current_branch().inputs.size() &&
        c.pending_live_inputs() == 0) {
        c.queue_live_input(currentLiveInputs());
    }
}

bool stepOnce() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    queueLiveForStep(*rt.controller);
    StepStatus status = rt.controller->step_one();
    if (!status.ok()) {
        rt.status = status.message.empty() ? "step failed" : status.message;
        return false;
    }
    rt.status = "stepped";
    emitAction("rl_lab.step", "single-tick step over production RocketGPU state");
    return true;
}

void queueLiveForPlayback(LabController& c, float dt) {
    if (c.current_branch().kind != BranchKind::Live)
        return;
    const uint64_t due = std::min<uint64_t>(
        64, static_cast<uint64_t>(std::ceil(
                std::max(0.0f, dt) * static_cast<float>(kPhysicsHz) * c.speed())) + 1);
    const uint64_t frontier = c.current_branch().inputs.size();
    const uint64_t pending = c.pending_live_inputs();
    const uint64_t projected = c.tick() + due;
    const uint64_t covered = frontier + pending;
    if (projected > covered) {
        const uint64_t count = std::min<uint64_t>(64, projected - covered);
        for (uint64_t i = 0; i < count; ++i)
            c.queue_live_input(currentLiveInputs());
    }
}

void drawOrientedBox(const Camera& camera, const Vec3& position,
                     const std::array<double, 4>& orientation,
                     const glm::vec4& color) {
    const glm::vec3 center(static_cast<float>(position.x),
                           static_cast<float>(position.y),
                           static_cast<float>(position.z));
    const glm::quat q(static_cast<float>(orientation[3]),
                      static_cast<float>(orientation[0]),
                      static_cast<float>(orientation[1]),
                      static_cast<float>(orientation[2]));
    const glm::mat3 basis = glm::mat3_cast(q);
    // Newton package axes: MiMITA +Z up, car local +X forward.
    const float hx = 0.59f, hy = 0.42f, hz = 0.18f;
    glm::vec3 corners[8];
    int index = 0;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                corners[index++] = center + basis * glm::vec3(sx * hx, sy * hy, sz * hz);
    static const int edges[12][2] = {
        {0, 1}, {0, 2}, {0, 4}, {1, 3}, {1, 5}, {2, 3},
        {2, 6}, {3, 7}, {4, 5}, {4, 6}, {5, 7}, {6, 7}};
    for (const auto& edge : edges)
        DebugVis::drawDiagnosticLine(camera, corners[edge[0]], corners[edge[1]], color);
    DebugVis::drawDiagnosticLine(camera, center,
                                 center + basis * glm::vec3(1.25f, 0.0f, 0.0f),
                                 {1.0f, 1.0f, 1.0f, 0.95f});
}

void drawActualCar(const Camera& camera, const CarView& car,
                   const glm::vec4& color) {
    drawOrientedBox(camera, car.position, car.orientation_xyzw, color);
}

void drawExpectedCar(const Camera& camera, const ExpectedCarState& car) {
    drawOrientedBox(camera, car.position, car.orientation_xyzw,
                    {0.35f, 1.0f, 0.45f, 0.92f});
}

void drawWorldStates(const Camera& camera, const LabController& c) {
    const SimulationView* view = c.current_view();
    if (!view)
        return;
    const glm::vec4 carColors[2] = {
        {0.15f, 0.85f, 1.0f, 0.95f},
        {1.0f, 0.55f, 0.12f, 0.95f}};
    for (size_t i = 0; i < view->cars.size(); ++i)
        drawActualCar(camera, view->cars[i], carColors[i % 2]);
    const glm::vec3 ball(static_cast<float>(view->ball.position.x),
                         static_cast<float>(view->ball.position.y),
                         static_cast<float>(view->ball.position.z));
    DebugVis::drawDiagnosticWireSphere(camera, ball, 0.92f,
                                       {1.0f, 0.95f, 0.35f, 0.95f});
    DebugVis::drawFilledSphere(camera, ball, 0.22f,
                               {1.0f, 0.9f, 0.2f, 0.9f});

    Runtime& rt = runtime();
    if (!rt.ghostVisible || !rt.package ||
        c.tick() >= rt.package->truth.size())
        return;
    const ExpectedState& expected = rt.package->truth[c.tick()];
    for (const ExpectedCarState& car : expected.cars)
        drawExpectedCar(camera, car);
    const glm::vec3 expectedBall(static_cast<float>(expected.ball_position.x),
                                 static_cast<float>(expected.ball_position.y),
                                 static_cast<float>(expected.ball_position.z));
    DebugVis::drawDiagnosticWireSphere(camera, expectedBall, 0.92f,
                                       {0.35f, 1.0f, 0.45f, 0.92f});
}

void screenText(const char* text, float x, float y, float scale,
                const glm::vec4& color) {
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    uiDrawText(text, cs.designToScreenX(x), cs.designToScreenY(y), scale, color);
}

void drawPanel(GLFWwindow* window, float dt) {
    (void)dt;
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return;
    LabController& c = *rt.controller;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    const float x = 22.0f, y = 86.0f, w = 710.0f, h = 430.0f;
    UIRect panel{x, y, w, h};
    uiDrawRect(cs.designToScreen(panel), {0.025f, 0.04f, 0.065f, 0.88f},
               "rl_lab.panel");
    uiDrawRectOutline(cs.designToScreen(panel), {0.25f, 0.75f, 1.0f, 0.85f},
                      "rl_lab.panel.border");
    screenText("ROCKETGPU PHYSICS LAB - AUTHENTIC D01 S49", x + 14.0f, y + 10.0f,
               0.34f, {0.55f, 0.9f, 1.0f, 1.0f});
    float lineY = y + 40.0f;
    auto line = [&](const std::string& text, const glm::vec4& color =
                                               {0.86f, 0.9f, 0.95f, 1.0f}) {
        screenText(text.c_str(), x + 14.0f, lineY, 0.29f, color);
        lineY += 21.0f;
    };
    char buf[360];
    std::snprintf(buf, sizeof(buf), "backend: %s", c.backend_label().c_str());
    line(buf, {0.65f, 0.95f, 0.72f, 1.0f});
    if (rt.package) {
        std::snprintf(buf, sizeof(buf), "recording: %s  seg %llu  hash %.12s",
                      rt.package->recording.c_str(),
                      static_cast<unsigned long long>(rt.package->segment),
                      rt.package->recording_sha256.c_str());
        line(buf, {0.72f, 0.85f, 0.92f, 1.0f});
    }
    std::snprintf(buf, sizeof(buf), "tick: %llu   time: %.3fs   speed: %.2fx   %s",
                  static_cast<unsigned long long>(c.tick()), c.playback_seconds(),
                  c.speed(), c.playing() ? "PLAYING" : "PAUSED");
    line(buf, {1.0f, 0.92f, 0.6f, 1.0f});
    const Branch& branch = c.current_branch();
    const char* kind = branch.kind == BranchKind::Live ? "LIVE"
                       : (branch.kind == BranchKind::Edited ? "EDITED" : "RECORDED");
    std::snprintf(buf, sizeof(buf), "branch: %s (%s)   compare-through: %llu   ghost: %s",
                  branch.id.c_str(), kind,
                  static_cast<unsigned long long>(branch.comparable_through),
                  rt.ghostVisible ? "ON" : "OFF");
    line(buf);

    const SimulationView* view = c.current_view();
    if (view) {
        for (size_t i = 0; i < view->cars.size() && i < 2; ++i) {
            const CarView& car = view->cars[i];
            std::snprintf(buf, sizeof(buf),
                          "car%zu ACTUAL  pos(%.3f %.3f %.3f)  vel(%.2f %.2f %.2f)  boost %.1f",
                          i, car.position.x, car.position.y, car.position.z,
                          car.velocity.x, car.velocity.y, car.velocity.z,
                          car.boost);
            line(buf, i == 0 ? glm::vec4(0.65f, 0.93f, 1.0f, 1.0f)
                             : glm::vec4(1.0f, 0.8f, 0.55f, 1.0f));
        }
        const BallView& ball = view->ball;
        std::snprintf(buf, sizeof(buf),
                      "ball  ACTUAL  pos(%.3f %.3f %.3f)  vel(%.2f %.2f %.2f)",
                      ball.position.x, ball.position.y, ball.position.z,
                      ball.velocity.x, ball.velocity.y, ball.velocity.z);
        line(buf, {1.0f, 0.96f, 0.65f, 1.0f});
    }
    const ExpectedState* expected =
        rt.package && c.tick() < rt.package->truth.size()
            ? &rt.package->truth[c.tick()] : nullptr;
    if (expected) {
        for (size_t i = 0; i < expected->cars.size() && i < 2; ++i) {
            const ExpectedCarState& car = expected->cars[i];
            std::snprintf(buf, sizeof(buf),
                          "car%zu EXPECT  pos(%.3f %.3f %.3f)  boost %.1f  dodge %s",
                          i, car.position.x, car.position.y, car.position.z,
                          car.boost, car.dodge_available ? "yes" : "no");
            line(buf, {0.55f, 1.0f, 0.62f, 1.0f});
        }
        std::snprintf(buf, sizeof(buf),
                      "ball  EXPECT  pos(%.3f %.3f %.3f)  vel(%.2f %.2f %.2f)",
                      expected->ball_position.x, expected->ball_position.y,
                      expected->ball_position.z, expected->ball_velocity.x,
                      expected->ball_velocity.y, expected->ball_velocity.z);
        line(buf, {0.55f, 1.0f, 0.62f, 1.0f});
    }
    const TickComparison* comparison = c.comparison_at(c.tick());
    if (comparison && comparison->diverged()) {
        const FieldDivergence& d = comparison->divergences.front();
        std::snprintf(buf, sizeof(buf),
                      "DIVERGENCE tick %llu  %s.%s  (%zu field%s differ)",
                      static_cast<unsigned long long>(comparison->tick),
                      d.entity.c_str(), d.field.c_str(),
                      comparison->divergences.size(),
                      comparison->divergences.size() == 1 ? "" : "s");
        line(buf, {1.0f, 0.35f, 0.3f, 1.0f});
        std::snprintf(buf, sizeof(buf),
                      "  expected %.7g  actual %.7g  abs %.3g  ULP %llu",
                      d.expected, d.actual, d.absolute_error,
                      static_cast<unsigned long long>(d.ulp_error));
        line(buf, {1.0f, 0.45f, 0.38f, 1.0f});
    } else if (c.tick() > branch.comparable_through) {
        line("compare: reference only - live/edited branch is no longer compared",
             {1.0f, 0.75f, 0.35f, 1.0f});
    } else if (comparison) {
        std::snprintf(buf, sizeof(buf),
                      "compare: EXACT (%zu fields, tick %llu)",
                      static_cast<size_t>(expected ? expected->cars.size() * 13 + 13 : 0),
                      static_cast<unsigned long long>(c.tick()));
        line(buf, {0.55f, 1.0f, 0.62f, 1.0f});
    } else {
        line("compare: unavailable (no comparison result for this tick)",
             {1.0f, 0.75f, 0.35f, 1.0f});
    }
    std::snprintf(buf, sizeof(buf), "status: %s", rt.status.c_str());
    line(buf, {0.7f, 0.75f, 0.8f, 1.0f});

    const float bx = x + 14.0f;
    const float row1 = y + h - 80.0f;
    const float row2 = y + h - 42.0f;
    const glm::vec4 buttonColor{0.12f, 0.25f, 0.42f, 0.96f};
    const float labelSize = 0.25f;
    if (uiButton(window, c.playing() ? "Pause" : "Play",
                 {bx, row1, 96.0f, 30.0f}, buttonColor, "rl_lab.play",
                 nullptr, nullptr, nullptr, nullptr, labelSize).clicked) {
        if (c.playing()) productionLabPause();
        else productionLabPlay();
    }
    if (uiButton(window, "Step +1", {bx + 104.0f, row1, 96.0f, 30.0f},
                 buttonColor, "rl_lab.step", nullptr, nullptr, nullptr, nullptr,
                 labelSize).clicked) {
        productionLabStep();
    }
    if (uiButton(window, "Rewind -1", {bx + 208.0f, row1, 110.0f, 30.0f},
                 buttonColor, "rl_lab.rewind", nullptr, nullptr, nullptr, nullptr,
                 labelSize).clicked) {
        productionLabRewind();
    }
    if (uiButton(window, "Restart", {bx + 326.0f, row1, 100.0f, 30.0f},
                 buttonColor, "rl_lab.restart", nullptr, nullptr, nullptr, nullptr,
                 labelSize).clicked) {
        productionLabRestart();
    }
    if (uiButton(window, "Take Control", {bx, row2, 160.0f, 30.0f},
                 {0.15f, 0.45f, 0.28f, 0.96f}, "rl_lab.take",
                 nullptr, nullptr, nullptr, nullptr, labelSize).clicked) {
        productionLabTakeControl();
    }
    if (uiButton(window, "Speed -", {bx + 168.0f, row2, 90.0f, 30.0f},
                 buttonColor, "rl_lab.speed.down", nullptr, nullptr, nullptr,
                 nullptr, labelSize).clicked) {
        productionLabSetSpeed(c.speed() / 1.5);
    }
    if (uiButton(window, "Speed +", {bx + 266.0f, row2, 90.0f, 30.0f},
                 buttonColor, "rl_lab.speed.up", nullptr, nullptr, nullptr,
                 nullptr, labelSize).clicked) {
        productionLabSetSpeed(c.speed() * 1.5);
    }
    if (uiButton(window, rt.ghostVisible ? "Ghost ON" : "Ghost OFF",
                 {bx + 364.0f, row2, 120.0f, 30.0f},
                 rt.ghostVisible ? glm::vec4{0.12f, 0.38f, 0.22f, 0.96f}
                                 : glm::vec4{0.25f, 0.25f, 0.28f, 0.96f},
                 "rl_lab.ghost", nullptr, nullptr, nullptr, nullptr,
                 labelSize).clicked) {
        rt.ghostVisible = !rt.ghostVisible;
        rt.status = rt.ghostVisible ? "expected ghost ON" : "expected ghost OFF";
    }
}

} // namespace

bool openProductionLab() {
    Runtime& rt = runtime();
    if (rt.open && rt.controller)
        return true;
    std::string error;
    auto package = std::make_shared<RecordingPackage>();
    if (!loadRecordingPackage(defaultRecordingPackagePath(), package.get(),
                              &error)) {
        rt.status = "recording package unavailable: " + error;
        return false;
    }
    auto session = createProductionRocketGpuSessionFromFullState(
        package->production_full_state, &error);
    if (!session) {
        rt.status = "RocketGPU loading recording state failed: " + error;
        return false;
    }
    auto verifier = std::make_unique<PackageVerifier>(package);
    auto controller = std::make_unique<LabController>(
        std::move(session), std::move(verifier), packageProject(*package), 24);
    StepStatus initialized = controller->initialize();
    if (!initialized.ok()) {
        rt.status = "Lab initialize failed: " + initialized.message;
        return false;
    }
    rt.package = std::move(package);
    rt.ghostVisible = true;
    rt.controller = std::move(controller);
    rt.open = true;
    rt.status = "authentic recording loaded";
    const TickComparison* initialComparison = rt.controller->comparison_at(0);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rl_lab.session.opened", "rl-lab-runtime",
        "Physics Lab opened on the authentic d01 segment 49 production recording",
        static_cast<uint32_t>(rt.controller->tick()),
        {{"backend", rt.controller->backend_label()},
         {"session_identity", rt.controller->session_identity()},
         {"recording", rt.package->recording},
         {"segment", rt.package->segment},
         {"recording_sha256", rt.package->recording_sha256},
         {"recording_ticks", rt.package->ticks},
         {"start_frame", rt.package->start_frame},
         {"package_directory", rt.package->directory},
         {"initial_state_source", "newton-package-production-fullstate"},
         {"comparison_source", "newton-package-live-field-comparison"},
         {"comparison_fields_per_tick", 39},
         {"tick0_diverged", initialComparison && initialComparison->diverged()},
         {"tick", rt.controller->tick()},
         {"state_digest", stateHash(*rt.controller)}},
        __FILE__, __LINE__, __func__);
    return true;
}

void closeProductionLab() {
    Runtime& rt = runtime();
    if (!rt.open)
        return;
    emitAction("rl_lab.session.closed", "Physics Lab closed");
    rt.open = false;
    rt.controller.reset();
    rt.package.reset();
    rt.status = "closed";
}

bool productionLabOpen() {
    return runtime().open && runtime().controller != nullptr;
}

std::string productionLabStatus() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return "Physics Lab is closed";
    LabController& c = *rt.controller;
    char buf[420];
    std::snprintf(buf, sizeof(buf),
                  "Physics Lab: tick=%llu/%.0f time=%.3fs %s speed=%.2fx branch=%s(%s) ghost=%s recording=%s seg=%s backend=%s status=%s",
                  static_cast<unsigned long long>(c.tick()),
                  rt.package ? static_cast<double>(rt.package->ticks) : 0.0,
                  c.playback_seconds(), c.playing() ? "playing" : "paused",
                  c.speed(), c.current_branch().id.c_str(),
                  c.current_branch().kind == BranchKind::Live ? "live"
                  : (c.current_branch().kind == BranchKind::Edited ? "edited"
                                                                   : "recorded"),
                  rt.ghostVisible ? "on" : "off",
                  rt.package ? rt.package->recording.c_str() : "none",
                  rt.package ? std::to_string(rt.package->segment).c_str() : "?",
                  c.backend_label().c_str(), rt.status.c_str());
    return buf;
}

bool productionLabPlay() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    StepStatus status = rt.controller->play();
    if (!status.ok()) {
        rt.status = status.message.empty() ? "play failed" : status.message;
        return false;
    }
    rt.status = "playing";
    emitAction("rl_lab.playback.started", "Production lab playback started");
    return true;
}

bool productionLabPause() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    rt.controller->pause();
    rt.status = "paused";
    emitAction("rl_lab.playback.paused", "Production lab playback paused");
    return true;
}

bool productionLabStep() {
    if (!productionLabOpen())
        return false;
    return stepOnce();
}

bool productionLabRewind() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    rt.controller->pause();
    StepStatus status = rt.controller->rewind_one();
    rt.status = status.ok() ? "rewound one tick"
                            : (status.message.empty() ? "rewind failed"
                                                      : status.message);
    if (status.ok())
        emitAction("rl_lab.rewind.completed", "Rewind by native checkpoint restore and resimulation");
    return status.ok();
}

bool productionLabRestart() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    rt.controller->pause();
    StepStatus status = rt.controller->restart();
    rt.status = status.ok() ? "restarted segment"
                            : (status.message.empty() ? "restart failed"
                                                      : status.message);
    if (status.ok())
        emitAction("rl_lab.restart.completed", "Restart by restoring the initial native checkpoint");
    return status.ok();
}

bool productionLabTakeControl() {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    LabController& c = *rt.controller;
    const std::string before = stateHash(c);
    const uint64_t forkTick = c.tick();
    const std::string parent = c.current_branch().id;
    StepStatus status = c.take_control();
    if (!status.ok()) {
        rt.status = status.message.empty() ? "take control failed" : status.message;
        return false;
    }
    rt.status = "LIVE: driving from current production state";
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rl_lab.takeover", "rl-lab-runtime",
        "Take Control preserved production native state and forked a live input branch",
        static_cast<uint32_t>(c.tick()),
        {{"backend", c.backend_label()},
         {"session_identity", c.session_identity()},
         {"fork_tick", forkTick},
         {"parent_branch", parent},
         {"child_branch", c.current_branch().id},
         {"state_digest_before", before},
         {"state_digest_after", stateHash(c)},
         {"preserved", before == stateHash(c)},
         {"comparable_through", c.current_branch().comparable_through},
         {"comparison_stopped_after", c.current_branch().comparable_through}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool productionLabSetSpeed(double speed) {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return false;
    rt.controller->set_speed(speed);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "speed %.2fx", rt.controller->speed());
    rt.status = buf;
    return true;
}

void productionLabSetAutoPause(bool enabled) {
    if (productionLabOpen())
        runtime().controller->set_auto_pause_enabled(enabled);
}

void productionLabSetGhost(bool enabled) {
    if (!productionLabOpen())
        return;
    runtime().ghostVisible = enabled;
    runtime().status = enabled ? "expected ghost ON" : "expected ghost OFF";
}

bool productionLabInjectFault(uint64_t tick, const std::string& entity,
                              const std::string& field, double delta) {
    Runtime& rt = runtime();
    if (!rt.open || !rt.package || tick >= rt.package->truth.size())
        return false;
    ExpectedState& truth = rt.package->truth[tick];
    ExpectedCarState* car = nullptr;
    if (entity == "car0" && !truth.cars.empty()) car = &truth.cars[0];
    if (entity == "car1" && truth.cars.size() > 1) car = &truth.cars[1];
    auto applyVec = [&](Vec3& v) {
        if (field == "position.x" || field == "velocity.x" || field == "angular_velocity.x") {
            v.x += delta; return true;
        }
        if (field == "position.y" || field == "velocity.y" || field == "angular_velocity.y") {
            v.y += delta; return true;
        }
        if (field == "position.z" || field == "velocity.z" || field == "angular_velocity.z") {
            v.z += delta; return true;
        }
        return false;
    };
    bool changed = false;
    if (car) {
        if (field.rfind("position.", 0) == 0) changed = applyVec(car->position);
        else if (field.rfind("velocity.", 0) == 0) changed = applyVec(car->velocity);
        else if (field.rfind("angular_velocity.", 0) == 0) changed = applyVec(car->angular_velocity);
        else if (field == "orientation.x") { car->orientation_xyzw[0] += delta; changed = true; }
        else if (field == "orientation.y") { car->orientation_xyzw[1] += delta; changed = true; }
        else if (field == "orientation.z") { car->orientation_xyzw[2] += delta; changed = true; }
        else if (field == "orientation.w") { car->orientation_xyzw[3] += delta; changed = true; }
    } else if (entity == "ball") {
        if (field.rfind("position.", 0) == 0) changed = applyVec(truth.ball_position);
        else if (field.rfind("velocity.", 0) == 0) changed = applyVec(truth.ball_velocity);
        else if (field.rfind("angular_velocity.", 0) == 0) changed = applyVec(truth.ball_angular_velocity);
        else if (field.rfind("orientation.", 0) == 0) {
            const size_t at = field.back() == 'x' ? 0 : field.back() == 'y' ? 1
                            : field.back() == 'z' ? 2 : 3;
            truth.ball_orientation_xyzw[at] += delta;
            changed = true;
        }
    }
    if (!changed)
        return false;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rl_lab.fault_mutation.injected", "rl-lab-runtime",
        "In-memory expected-truth fault injected for divergence proof",
        static_cast<uint32_t>(tick),
        {{"tick", tick}, {"entity", entity}, {"field", field},
         {"delta", delta}, {"comparison_fields_per_tick", 39}},
        __FILE__, __LINE__, __func__);
    // Recompute the comparison for the current state if the mutated tick is
    // already the current tick, so the panel/first divergence reflects it.
    if (rt.controller && rt.controller->tick() == tick)
        rt.status = "fault injected at current tick";
    return true;
}

bool productionLabVerifyPackage(std::string* outReport) {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller || !rt.package)
        return false;
    LabController& c = *rt.controller;
    if (c.current_branch().kind != BranchKind::Recorded) {
        if (outReport) *outReport = "package verify requires the recorded branch";
        return false;
    }
    c.pause();
    StepStatus seek0 = c.seek(0);
    if (!seek0.ok()) {
        if (outReport) *outReport = "package verify seek(0) failed: " + seek0.message;
        return false;
    }
    const uint64_t ticks = rt.package->ticks;
    const uint64_t states = ticks + 1;
    size_t exactFields = 0;
    size_t totalFields = 0;
    size_t divergenceTicks = 0;
    std::string firstEntity, firstField;
    uint64_t firstTick = 0;
    double firstExpected = 0.0, firstActual = 0.0, firstAbs = 0.0;
    uint64_t firstUlp = 0;
    for (uint64_t tick = 0; tick <= ticks; ++tick) {
        const TickComparison* cmp = c.comparison_at(tick);
        const size_t fieldsPerTick =
            rt.package->truth[tick].cars.size() * 13 + 13;
        totalFields += fieldsPerTick;
        if (!cmp) {
            if (outReport) {
                *outReport = "package verify missing comparison at tick " +
                             std::to_string(tick);
            }
            return false;
        }
        const size_t divergent = std::min(cmp->divergences.size(), fieldsPerTick);
        exactFields += fieldsPerTick - divergent;
        if (cmp->diverged()) {
            ++divergenceTicks;
            if (firstEntity.empty()) {
                const FieldDivergence& d = cmp->divergences.front();
                firstTick = tick;
                firstEntity = d.entity;
                firstField = d.field;
                firstExpected = d.expected;
                firstActual = d.actual;
                firstAbs = d.absolute_error;
                firstUlp = d.ulp_error;
            }
        }
        if (tick < ticks) {
            StepStatus step = c.step_one();
            if (!step.ok()) {
                if (outReport) {
                    *outReport = "package verify step failed at tick " +
                                 std::to_string(tick) + ": " + step.message;
                }
                return false;
            }
        }
    }
    const bool exact = exactFields == totalFields && totalFields != 0;
    char buf[512];
    if (exact) {
        std::snprintf(buf, sizeof(buf),
                      "package verify PASS recording=%s segment=%llu states=%llu exact_fields=%zu/%zu divergence_ticks=0 state_digest=%s",
                      rt.package->recording.c_str(),
                      static_cast<unsigned long long>(rt.package->segment),
                      static_cast<unsigned long long>(states), exactFields,
                      totalFields, stateHash(c).c_str());
    } else {
        std::snprintf(buf, sizeof(buf),
                      "package verify FAIL recording=%s segment=%llu states=%llu exact_fields=%zu/%zu divergence_ticks=%zu first_tick=%llu entity=%s field=%s expected=%.7g actual=%.7g abs=%.3g ulp=%llu",
                      rt.package->recording.c_str(),
                      static_cast<unsigned long long>(rt.package->segment),
                      static_cast<unsigned long long>(states), exactFields,
                      totalFields, divergenceTicks,
                      static_cast<unsigned long long>(firstTick),
                      firstEntity.c_str(), firstField.c_str(), firstExpected,
                      firstActual, firstAbs,
                      static_cast<unsigned long long>(firstUlp));
    }
    rt.status = exact ? "package verify PASS" : "package verify FAIL";
    if (outReport) *outReport = buf;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rl_lab.package_verify.result", "rl-lab-runtime",
        exact ? "Production lab matched every Newton truth field for the recorded segment"
              : "Production lab diverged from Newton truth during package verify",
        static_cast<uint32_t>(c.tick()),
        {{"result", exact ? "PASS" : "FAIL"},
         {"recording", rt.package->recording},
         {"segment", rt.package->segment},
         {"states", states},
         {"exact_fields", exactFields},
         {"total_fields", totalFields},
         {"divergence_ticks", divergenceTicks},
         {"first_tick", firstTick},
         {"first_entity", firstEntity},
         {"first_field", firstField},
         {"backend", c.backend_label()},
         {"session_identity", c.session_identity()},
         {"state_digest", stateHash(c)}},
        __FILE__, __LINE__, __func__);
    return exact;
}

void drawProductionLabWorld(const Camera& camera) {
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return;
    drawWorldStates(camera, *rt.controller);
    DebugVis::flushDiagnosticLines(camera);
}

void tickAndDrawPhysicsLab(GLFWwindow* window, const Camera& camera, float dt) {
    (void)camera;
    Runtime& rt = runtime();
    if (!rt.open || !rt.controller)
        return;
    LabController& c = *rt.controller;
    if (c.playing()) {
        queueLiveForPlayback(c, dt);
        StepStatus status = c.advance(static_cast<double>(dt), 64);
        if (!status.ok()) {
            rt.status = status.message.empty() ? "playback needs input" : status.message;
        } else if (status.auto_paused) {
            const TickComparison* comparison = c.comparison_at(c.tick());
            if (comparison && comparison->diverged()) {
                const FieldDivergence& d = comparison->divergences.front();
                char buf[240];
                std::snprintf(buf, sizeof(buf),
                              "auto-paused tick %llu: %s.%s expected %.7g actual %.7g abs %.3g ULP %llu",
                              static_cast<unsigned long long>(comparison->tick),
                              d.entity.c_str(), d.field.c_str(), d.expected,
                              d.actual, d.absolute_error,
                              static_cast<unsigned long long>(d.ulp_error));
                rt.status = buf;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rl_lab.divergence.auto_paused", "rl-lab-runtime",
                    "Playback auto-paused on first divergence against Newton truth",
                    static_cast<uint32_t>(c.tick()),
                    {{"tick", comparison->tick},
                     {"branch", c.current_branch().id},
                     {"entity", d.entity},
                     {"field", d.field},
                     {"expected", d.expected},
                     {"actual", d.actual},
                     {"absolute_error", d.absolute_error},
                     {"ulp_error", d.ulp_error},
                     {"expected_bits", d.expected_bits},
                     {"actual_bits", d.actual_bits},
                     {"divergent_fields_at_tick", comparison->divergences.size()},
                     {"state_digest", stateHash(c)}},
                    __FILE__, __LINE__, __func__);
            } else {
                rt.status = "auto-paused on first divergence";
            }
        }
    }
    // If a state was just reached that has a fresh divergence (manual step,
    // rewind, seek), surface it in the status without auto-pausing.
    if (!c.playing() && c.comparison_at(c.tick()) &&
        c.comparison_at(c.tick())->diverged()) {
        rt.status = "divergence at current tick";
    }
    drawPanel(window, dt);
}

} // namespace rl_lab

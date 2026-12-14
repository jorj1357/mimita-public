// R-RL-LAB-02/03/08/12: in-game production lab surface.
// Real solver states are drawn from Atlas StateSnapshot values; the freeplay
// world is not stepped or modified by this runtime.

#include "rl_lab/rl_lab_runtime_ui.h"

#include "rl_lab/rl_lab.h"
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
#include <memory>
#include <string>
#include <vector>

namespace DebugVis {
void flushDiagnosticLines(const Camera& camera);
}

namespace rl_lab {
namespace {

constexpr uint64_t kScriptedTicks = 600;

struct Runtime {
    bool open = false;
    std::unique_ptr<LabController> controller;
    std::string status;
};

Runtime& runtime() {
    static Runtime state;
    return state;
}

TickInputs scriptedInputs(uint64_t tick) {
    TickInputs inputs;
    PlayerControls& car = inputs.players[0];
    car.throttle = 1.0f;
    car.steer = static_cast<float>(std::sin(static_cast<double>(tick) * 0.055) * 0.55);
    car.pitch = ((tick % 140) >= 80 && (tick % 140) < 85) ? 0.35f : 0.0f;
    car.yaw = ((tick % 230) >= 120 && (tick % 230) < 124) ? 0.25f : 0.0f;
    car.roll = ((tick % 310) >= 180 && (tick % 310) < 184) ? -0.25f : 0.0f;
    car.jump = (tick % 170) == 60 || (tick % 170) == 61;
    car.boost = (tick % 90) < 24;
    car.handbrake = (tick % 260) == 130;
    return inputs;
}

LabProject scriptedProject() {
    LabProject project;
    project.recording_id = "lab-production-scripted";
    project.segment_id = "factory-spawn";
    project.recording_hash = "atlas-production-rocketgpu-factory";
    project.recorded_ticks = kScriptedTicks;
    Branch branch;
    branch.id = "b0";
    branch.fork_tick = 0;
    branch.comparable_through = kScriptedTicks;
    branch.kind = BranchKind::Recorded;
    branch.inputs.reserve(static_cast<size_t>(kScriptedTicks));
    for (uint64_t tick = 0; tick < kScriptedTicks; ++tick)
        branch.inputs.push_back(scriptedInputs(tick));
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
    const uint64_t have = c.current_branch().inputs.size();
    const uint64_t pending = c.pending_live_inputs();
    const uint64_t projected = c.tick() + pending + due;
    if (projected > have) {
        const uint64_t count = std::min<uint64_t>(128, projected - have);
        for (uint64_t i = 0; i < count; ++i)
            c.queue_live_input(currentLiveInputs());
    }
}

void drawOrientedCar(const Camera& camera, const CarView& car,
                     const glm::vec4& color) {
    const glm::vec3 center(static_cast<float>(car.position.x),
                           static_cast<float>(car.position.y),
                           static_cast<float>(car.position.z));
    const glm::quat q(static_cast<float>(car.orientation_xyzw[3]),
                      static_cast<float>(car.orientation_xyzw[0]),
                      static_cast<float>(car.orientation_xyzw[1]),
                      static_cast<float>(car.orientation_xyzw[2]));
    const glm::mat3 basis = glm::mat3_cast(q);
    const float hx = 0.42f, hy = 0.59f, hz = 0.18f;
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
                                 center + basis * glm::vec3(0.0f, 1.25f, 0.0f),
                                 {1.0f, 1.0f, 1.0f, 0.95f});
}

void drawWorldStates(const Camera& camera, const LabController& c) {
    const SimulationView* view = c.current_view();
    if (!view)
        return;
    const glm::vec4 carColors[2] = {
        {0.15f, 0.85f, 1.0f, 0.95f},
        {1.0f, 0.55f, 0.12f, 0.95f}};
    for (size_t i = 0; i < view->cars.size(); ++i)
        drawOrientedCar(camera, view->cars[i], carColors[i % 2]);
    const glm::vec3 ball(static_cast<float>(view->ball.position.x),
                         static_cast<float>(view->ball.position.y),
                         static_cast<float>(view->ball.position.z));
    DebugVis::drawDiagnosticWireSphere(camera, ball, 0.92f,
                                       {1.0f, 0.95f, 0.35f, 0.95f});
    DebugVis::drawFilledSphere(camera, ball, 0.22f,
                               {1.0f, 0.9f, 0.2f, 0.9f});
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
    const float x = 22.0f, y = 86.0f, w = 710.0f, h = 360.0f;
    UIRect panel{x, y, w, h};
    uiDrawRect(cs.designToScreen(panel), {0.025f, 0.04f, 0.065f, 0.88f},
               "rl_lab.panel");
    uiDrawRectOutline(cs.designToScreen(panel), {0.25f, 0.75f, 1.0f, 0.85f},
                      "rl_lab.panel.border");
    screenText("ROCKETGPU PHYSICS LAB — PRODUCTION SOLVER", x + 14.0f, y + 10.0f,
               0.34f, {0.55f, 0.9f, 1.0f, 1.0f});
    float lineY = y + 40.0f;
    auto line = [&](const std::string& text, const glm::vec4& color =
                                               {0.86f, 0.9f, 0.95f, 1.0f}) {
        screenText(text.c_str(), x + 14.0f, lineY, 0.29f, color);
        lineY += 21.0f;
    };
    char buf[320];
    std::snprintf(buf, sizeof(buf), "backend: %s", c.backend_label().c_str());
    line(buf, {0.65f, 0.95f, 0.72f, 1.0f});
    std::snprintf(buf, sizeof(buf), "tick: %llu   time: %.3fs   speed: %.2fx   %s",
                  static_cast<unsigned long long>(c.tick()), c.playback_seconds(),
                  c.speed(), c.playing() ? "PLAYING" : "PAUSED");
    line(buf, {1.0f, 0.92f, 0.6f, 1.0f});
    const Branch& branch = c.current_branch();
    const char* kind = branch.kind == BranchKind::Live ? "LIVE"
                       : (branch.kind == BranchKind::Edited ? "EDITED" : "RECORDED");
    std::snprintf(buf, sizeof(buf), "branch: %s (%s)   compare-through: %llu",
                  branch.id.c_str(), kind,
                  static_cast<unsigned long long>(branch.comparable_through));
    line(buf);

    const SimulationView* view = c.current_view();
    if (view) {
        for (size_t i = 0; i < view->cars.size() && i < 2; ++i) {
            const CarView& car = view->cars[i];
            std::snprintf(buf, sizeof(buf),
                          "car%zu ACTUAL  pos(%.3f %.3f %.3f)  vel(%.2f %.2f %.2f)  boost %.1f  dodge %s",
                          i, car.position.x, car.position.y, car.position.z,
                          car.velocity.x, car.velocity.y, car.velocity.z,
                          car.boost, car.dodge_available ? "yes" : "no");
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
    const TickComparison* comparison = c.comparison_at(c.tick());
    if (comparison && comparison->diverged()) {
        const FieldDivergence& d = comparison->divergences.front();
        std::snprintf(buf, sizeof(buf),
                      "DIVERGENCE tick %llu  %s.%s  expected %.6g actual %.6g  abs %.3g ULP %llu",
                      static_cast<unsigned long long>(comparison->tick),
                      d.entity.c_str(), d.field.c_str(), d.expected, d.actual,
                      d.absolute_error, static_cast<unsigned long long>(d.ulp_error));
        line(buf, {1.0f, 0.35f, 0.3f, 1.0f});
    } else if (c.tick() > branch.comparable_through) {
        line("expected: reference only — live/edited branch is no longer compared",
             {1.0f, 0.75f, 0.35f, 1.0f});
    } else {
        line("expected: Newton comparison feed not connected (no divergence verdict)",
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
    if (uiButton(window, "Take Control", {bx, row2, 170.0f, 30.0f},
                 {0.15f, 0.45f, 0.28f, 0.96f}, "rl_lab.take",
                 nullptr, nullptr, nullptr, nullptr, labelSize).clicked) {
        productionLabTakeControl();
    }
    if (uiButton(window, "Speed -", {bx + 178.0f, row2, 86.0f, 30.0f},
                 buttonColor, "rl_lab.speed.down", nullptr, nullptr, nullptr,
                 nullptr, labelSize).clicked) {
        productionLabSetSpeed(c.speed() / 1.5);
    }
    if (uiButton(window, "Speed +", {bx + 272.0f, row2, 86.0f, 30.0f},
                 buttonColor, "rl_lab.speed.up", nullptr, nullptr, nullptr,
                 nullptr, labelSize).clicked) {
        productionLabSetSpeed(c.speed() * 1.5);
    }
}

} // namespace

bool openProductionLab() {
    Runtime& rt = runtime();
    if (rt.open && rt.controller)
        return true;
    std::string error;
    auto session = createProductionRocketGpuSession(&error);
    if (!session) {
        rt.status = "RocketGPU session unavailable: " + error;
        return false;
    }
    auto controller = std::make_unique<LabController>(
        std::move(session), nullptr, scriptedProject(), 24);
    StepStatus initialized = controller->initialize();
    if (!initialized.ok()) {
        rt.status = "Lab initialize failed: " + initialized.message;
        return false;
    }
    rt.controller = std::move(controller);
    rt.open = true;
    rt.status = "ready (scripted production input sequence)";
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rl_lab.session.opened", "rl-lab-runtime",
        "Physics Lab opened on a production RocketGPU simulation session",
        static_cast<uint32_t>(rt.controller->tick()),
        {{"backend", rt.controller->backend_label()},
         {"session_identity", rt.controller->session_identity()},
         {"recording_id", rt.controller->project().recording_id},
         {"segment_id", rt.controller->project().segment_id},
         {"recording_ticks", rt.controller->project().recorded_ticks},
         {"initial_state_source", "atlas-production-factory-spawn"},
         {"comparison_source", "not-connected"},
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
    char buf[320];
    std::snprintf(buf, sizeof(buf),
                  "Physics Lab: tick=%llu time=%.3fs %s speed=%.2fx branch=%s(%s) backend=%s status=%s",
                  static_cast<unsigned long long>(c.tick()), c.playback_seconds(),
                  c.playing() ? "playing" : "paused", c.speed(),
                  c.current_branch().id.c_str(),
                  c.current_branch().kind == BranchKind::Live ? "live"
                  : (c.current_branch().kind == BranchKind::Edited ? "edited"
                                                                   : "recorded"),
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
            rt.status = "auto-paused on first divergence";
        }
    }
    drawPanel(window, dt);
}

} // namespace rl_lab

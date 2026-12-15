#pragma once

// R-RL-LAB-02/03/08/12: in-game production lab runtime and presentation.
// The UI owns no physics: it steps an Atlas production RocketGPU session
// through LabController and draws immutable value snapshots.

#include <cstdint>
#include <string>

struct GLFWwindow;
class Camera;

namespace rl_lab {

bool openProductionLab();
void closeProductionLab();
bool productionLabOpen();
std::string productionLabStatus();

bool productionLabPlay();
bool productionLabPause();
bool productionLabStep();
bool productionLabRewind();
bool productionLabRestart();
bool productionLabTakeControl();
bool productionLabSetSpeed(double speed);
void productionLabSetAutoPause(bool enabled);
void productionLabSetGhost(bool enabled);
// Dev-only fault mutation of the in-memory expected truth for divergence proof.
bool productionLabInjectFault(uint64_t tick, const std::string& entity,
                              const std::string& field, double delta);
// Replays the recorded branch from tick 0 to the end and reports exact field
// counts against Newton's package. Leaves the lab at the final recorded tick.
bool productionLabVerifyPackage(std::string* outReport);

// Draws actual lab car(s)/ball into the world debug-line pass and flushes it.
// Called from the world-render pass so the overlay is visible with debug off.
void drawProductionLabWorld(const Camera& camera);

// Runs lab playback and draws the control/status panel.
// Called once per rendered frame from the existing HUD pass.
void tickAndDrawPhysicsLab(GLFWwindow* window, const Camera& camera, float dt);

} // namespace rl_lab

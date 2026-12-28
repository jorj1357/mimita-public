// Legacy movement tuning globals shared by the movement conversion/config and
// fixed-step physics stages.
#pragma once

#include "physics/physics-config.h"

inline float AIR_SPEED = 20.0f;
inline float MAX_FALL_SPEED = 400.0f;
inline float MAX_PLAYER_MOVE_SPEED = PHYS.moveSpeed * 100;
inline float MAX_EXTERNAL_IMPULSE_SPEED = 120.0f;
inline float EXTERNAL_IMPULSE_DECAY = 0.6f;
inline float EXTERNAL_IMPULSE_STEER_RATE = 40.0f;
inline float EXTERNAL_IMPULSE_BRAKE_RATE = 20.0f;
inline float COYOTE_JUMP_TIME = 0.001f;
inline float GROUND_FRICTION_AMOUNT = 10.0f;
inline float AIR_FRICTION_AMOUNT = 2.0f;
inline float DASH_IMPULSE = 100.0f;
inline float AIR_DASH_IMPULSE = 50.0f;
constexpr float DOWN_DASH_SPEED = -100.0f;
constexpr float FREEZE_MAX_TIME = 5.0f;
constexpr float GROUND_RETURN_MAX_CHARGES = 3.0f;
constexpr float GROUND_RETURN_SPEED = -150.0f;
inline float JUMP_BUFFER_TIME = 0.12f;
constexpr int AIR_JUMPS_MAX = 1;

// Global physics step configuration values.
#pragma once

struct PhysicsConfig {
    float gravity;
    float moveSpeed;
    float jumpStrength;
};

inline PhysicsConfig PHYS = {
    -58.0f, // gravity
    20.0f,  // move speed
    19.0f   // jump strength
};

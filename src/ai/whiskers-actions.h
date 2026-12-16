#pragma once

struct WhiskersControls {
    float throttle = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    bool jump = false;
    bool boost = false;
    bool handbrake = false;
    int actionIndex = 0;
};

// Generated from the pinned Whiskers V5 action table (commit c301ec4).
WhiskersControls decodeWhiskersAction(int index);
int argmaxWhiskersLogits(const float* logits, int count);

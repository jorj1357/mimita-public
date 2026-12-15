// R-RL-INPUT-REFERENCE-01: tick-duration matrices against an independently
// stepped RocketGPU reference instance. Isolated temporary simulations only;
// never mutates live gameplay or solver constants.
#pragma once

#include <string>
#include <vector>

struct RlInputTimingCaseResult {
    std::string kind;
    float magnitude = 0.0f;
    int durationTicks = 0;
    bool pass = false;
    bool releaseZeroOk = false;
    bool trajectoryMatchOk = false;
    float maxPositionDeltaM = 0.0f;
    float maxVelocityDeltaMps = 0.0f;
    float maxAngularDeltaRadps = 0.0f;
    float finalPositionX = 0.0f;
    float finalVelocityX = 0.0f;
    float finalAngularX = 0.0f;
    std::string detail;
};

struct RlInputTimingProbeResult {
    bool ok = false;
    bool mappingOk = false;
    bool releaseZeroOk = false;
    bool trajectoryMatchOk = false;
    int caseCount = 0;
    int passedCases = 0;
    int failedCases = 0;
    float maxPositionDeltaM = 0.0f;
    float maxVelocityDeltaMps = 0.0f;
    float maxAngularDeltaRadps = 0.0f;
    std::vector<RlInputTimingCaseResult> cases;
    std::string error;
};

RlInputTimingProbeResult runRlInputTimingProbe();

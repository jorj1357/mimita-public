#pragma once

// R-RL-LAB-01/05/06/07/20: consumer for Newton's authentic recording package
// (mimita.rl.truth.v1 + production full-state container). No solver code.

#include "rl_lab/rl_lab.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rl_lab {

struct ExpectedCarState {
    Vec3 position;
    Vec3 velocity;
    Vec3 angular_velocity;
    std::array<double, 4> orientation_xyzw{{0.0, 0.0, 0.0, 1.0}};
    bool on_ground = false;
    std::array<bool, 4> wheel_contact{{false, false, false, false}};
    bool world_contact = false;
    double boost = 0.0;
    bool dodge_available = false;
};

struct ExpectedState {
    uint64_t tick = 0;
    uint64_t frame = 0;
    std::vector<ExpectedCarState> cars;
    Vec3 ball_position;
    Vec3 ball_velocity;
    Vec3 ball_angular_velocity;
    std::array<double, 4> ball_orientation_xyzw{{0.0, 0.0, 0.0, 1.0}};
};

struct RecordingPackage {
    std::string directory;
    std::string recording;
    std::string recording_sha256;
    std::string solver_revision;
    std::string arena_sha256;
    uint64_t segment = 0;
    uint64_t start_frame = 0;
    uint64_t ticks = 0;
    uint32_t tick_rate_hz = 0;
    std::vector<TickInputs> controls;
    std::vector<ExpectedState> truth;
    std::vector<uint8_t> production_full_state;
};

std::string defaultRecordingPackagePath();
bool loadRecordingPackage(const std::string& directory, RecordingPackage* out,
                          std::string* error);

// Live per-field comparison against Newton's truth package, using the
// mimita.rl.divergence.v1 field set and exact/1-ULP rules:
// 13 fields per body (position xyz, orientation xyzw, velocity xyz,
// angular_velocity xyz) for each car and the ball.
class PackageVerifier final : public NumericalVerifier {
public:
    explicit PackageVerifier(std::shared_ptr<RecordingPackage> package)
        : package_(std::move(package)) {}

    SimulationResult compare_tick(const ComparisonRequest& request,
                                  TickComparison* out) override;

private:
    std::shared_ptr<RecordingPackage> package_;
};

} // namespace rl_lab

#pragma once

// R-RL-LAB-01..13, R-RL-LAB-17..20: interactive Rocket League Physics Lab.
//
// This module owns time, authored input branches, checkpoint selection and
// presentation data. It does NOT own a physics solver. Authoritative stepping,
// native checkpoints and solver diagnostics come from the simulation session
// owned by Atlas. Numerical comparison values come from the verifier owned by
// Newton. No RocketGPU or engine headers are allowed here.

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace rl_lab {

constexpr uint32_t kPhysicsHz = 120;
constexpr double kMinPlaybackSpeed = 0.01;
constexpr double kMaxPlaybackSpeed = 10.0;
constexpr size_t kPlayerCount = 2;

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// EXACT values accepted by the authoritative simulation for one player tick.
// Live input is recorded after normalization/quantization through the shared
// vehicle control surface, so replay feeds these same values back.
struct PlayerControls {
    float throttle = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    bool jump = false;
    bool boost = false;
    bool handbrake = false;
};

inline bool operator==(const PlayerControls& a, const PlayerControls& b) {
    return a.throttle == b.throttle && a.steer == b.steer &&
           a.pitch == b.pitch && a.yaw == b.yaw && a.roll == b.roll &&
           a.jump == b.jump && a.boost == b.boost &&
           a.handbrake == b.handbrake;
}
inline bool operator!=(const PlayerControls& a, const PlayerControls& b) {
    return !(a == b);
}

struct TickInputs {
    std::array<PlayerControls, kPlayerCount> players{};
};

inline bool operator==(const TickInputs& a, const TickInputs& b) {
    return a.players == b.players;
}
inline bool operator!=(const TickInputs& a, const TickInputs& b) {
    return !(a == b);
}

// Read-only presentation projection. It is safe for rendering/interpolation
// and carries no handles that can mutate the solver.
struct CarView {
    std::string entity;
    Vec3 position;
    Vec3 velocity;
    Vec3 angular_velocity;
    Vec3 forward{1.0, 0.0, 0.0};
    Vec3 up{0.0, 0.0, 1.0};
    // xyzw, MiMITA world axes. Presentation-only value copy.
    std::array<double, 4> orientation_xyzw{{0.0, 0.0, 0.0, 1.0}};
    bool on_ground = false;
    std::array<bool, 4> wheel_contacts{{false, false, false, false}};
    std::array<Vec3, 4> wheel_positions{};
    std::array<float, 4> suspension_compression{{0.0f, 0.0f, 0.0f, 0.0f}};
    float boost = 0.0f;
    bool dodge_available = false;
};

struct BallView {
    std::string entity = "ball";
    Vec3 position;
    Vec3 velocity;
    Vec3 angular_velocity;
    std::array<double, 4> orientation_xyzw{{0.0, 0.0, 0.0, 1.0}};
};

struct ContactView {
    std::string entity_a;
    std::string entity_b;
    Vec3 position;
    Vec3 normal;
    double normal_force = 0.0;
};

struct CollisionShapeView {
    std::string entity;
    Vec3 center;
    Vec3 half_extent;
    Vec3 axis_x{1.0, 0.0, 0.0};
    Vec3 axis_y{0.0, 1.0, 0.0};
    Vec3 axis_z{0.0, 0.0, 1.0};
};

struct DiagnosticCapabilities {
    bool contacts = false;
    bool collision_shapes = false;
    bool wheel_contacts = false;
    bool suspension = false;
    bool dodge_availability = false;
};

struct DiagnosticsView {
    DiagnosticCapabilities capabilities;
    std::vector<ContactView> contacts;
    std::vector<CollisionShapeView> collision_shapes;
};

struct SimulationView {
    uint64_t tick = 0;
    std::vector<CarView> cars;
    BallView ball;
    DiagnosticsView diagnostics;
};

struct StepResult {
    uint64_t tick = 0;
    std::string state_hash;
    SimulationView view;
};

// Opaque native checkpoint. The lab never inspects or converts `bytes`.
struct SimulationCheckpoint {
    std::string identity;
    uint64_t tick = 0;
    std::vector<uint8_t> bytes;
};

enum class SimulationStatus {
    Ok,
    NeedInput,
    NotAvailable,
    InvalidState,
    BackendError,
};

struct SimulationResult {
    SimulationStatus status = SimulationStatus::Ok;
    std::string message;
    bool ok() const { return status == SimulationStatus::Ok; }
};

// Implemented by Atlas's production simulation ownership path.
class SimulationSession {
public:
    virtual ~SimulationSession() = default;

    // Stable identity of backend + solver revision + configuration + arena +
    // recording/segment. Checkpoints from another identity are rejected.
    virtual const std::string& identity() const = 0;
    virtual const std::string& backend_label() const = 0;
    virtual uint64_t tick() const = 0;
    virtual std::string state_hash() const = 0;
    virtual const SimulationView& view() const = 0;

    // Restore the authentic recorded tick-0 state and clear solver runtime.
    virtual SimulationResult reset_initial() = 0;

    // Advance exactly one authoritative tick. `expected_tick` must equal the
    // session's current tick. One call consumes exactly one input frame.
    virtual SimulationResult step(const TickInputs& input, uint64_t expected_tick,
                                  StepResult* out) = 0;

    virtual SimulationResult save_checkpoint(SimulationCheckpoint* out) const = 0;
    virtual SimulationResult restore_checkpoint(const SimulationCheckpoint& checkpoint) = 0;
};

enum class ComparisonTier {
    Exact = 0,
    Within1Ulp = 1,
    Within0_01mm = 2,
    Within0_1mm = 3,
    Within1mm = 4,
    Within1cm = 5,
    DiscreteMismatch = 6,
    Worse = 7,
};

struct FieldDivergence {
    std::string entity;
    std::string field;
    uint32_t expected_bits = 0;
    uint32_t actual_bits = 0;
    double expected = 0.0;
    double actual = 0.0;
    double absolute_error = 0.0;
    uint64_t ulp_error = 0;
    ComparisonTier tier = ComparisonTier::Exact;
};

struct TickComparison {
    uint64_t tick = 0;
    std::vector<FieldDivergence> divergences;
    bool diverged() const { return !divergences.empty(); }
};

struct ComparisonRequest {
    std::string branch_id;
    uint64_t tick = 0;       // state tick being compared (after the input step)
    uint64_t input_tick = 0; // tick of the input that produced it
    bool comparable = true;
    TickInputs input;
    StepResult actual;
};

// Implemented by Newton's numerical verification event producer/adapter.
class NumericalVerifier {
public:
    virtual ~NumericalVerifier() = default;
    // Called only for ticks that are still on the recorded input prefix.
    // Returns one immutable comparison result for that tick.
    virtual SimulationResult compare_tick(const ComparisonRequest& request,
                                          TickComparison* out) = 0;
};

enum class BranchKind {
    Recorded = 0,
    Edited = 1,
    Live = 2,
};

inline bool requires_live_input(BranchKind kind) {
    return kind == BranchKind::Live;
}

struct Branch {
    std::string id;
    std::string parent_id;
    uint64_t fork_tick = 0;
    // Highest state tick that may still be compared against recorded truth.
    // Inputs before this state are unchanged from the recorded prefix.
    uint64_t comparable_through = 0;
    BranchKind kind = BranchKind::Recorded;
    // inputs[t] is consumed by the step from state tick t to tick t+1.
    std::vector<TickInputs> inputs;
    // Authored bookmark list. Native bytes are derived cache, never project data.
    std::set<uint64_t> saved_checkpoints;
};

struct LabProject {
    std::string recording_id;
    std::string segment_id;
    std::string recording_hash;
    uint64_t recorded_ticks = 0;

    std::map<std::string, Branch> branches;
    std::string current_branch;
    std::vector<std::string> undo_stack;
    std::vector<std::string> redo_stack;
    uint64_t next_branch_number = 1;
};

struct StepStatus {
    SimulationStatus status = SimulationStatus::Ok;
    std::string message;
    uint64_t tick = 0;
    bool auto_paused = false;
    bool diverged = false;
    bool ok() const { return status == SimulationStatus::Ok; }
};

struct DivergenceRef {
    uint64_t tick = 0;
    const TickComparison* comparison = nullptr;
};

// Owns the lab time state, branch caches and checkpoint selection. All
// authoritative state changes are made by calling `SimulationSession`.
class LabController {
public:
    LabController(std::unique_ptr<SimulationSession> session,
                  std::unique_ptr<NumericalVerifier> verifier,
                  LabProject project,
                  uint64_t automatic_checkpoint_interval = 120);

    ~LabController();
    LabController(const LabController&) = delete;
    LabController& operator=(const LabController&) = delete;

    // Validate project, restore tick 0 and install the initial checkpoint.
    StepStatus initialize();

    bool playing() const { return playing_; }
    bool auto_pause_enabled() const { return auto_pause_; }
    void set_auto_pause_enabled(bool enabled);
    double speed() const { return speed_; }
    void set_speed(double speed);
    uint64_t tick() const { return tick_; }
    uint64_t max_reachable_tick() const;
    double playback_seconds() const {
        return static_cast<double>(tick_) / static_cast<double>(kPhysicsHz);
    }

    const LabProject& project() const { return project_; }
    const Branch& current_branch() const;
    const StepResult* current_state() const;
    const StepResult* state_at(uint64_t tick) const;
    const SimulationView* current_view() const;
    const SimulationCheckpoint* initial_checkpoint() const { return &initial_checkpoint_; }

    const std::string& backend_label() const;
    const std::string& session_identity() const;

    StepStatus play();
    StepStatus pause();
    // Advance wall time by `seconds`. Returns after at most `max_steps`.
    // Physics ticks never depend on render frame count or speed.
    StepStatus advance(double seconds, size_t max_steps = 256);
    // Manual single step. The lab stays paused; auto-pause belongs to playback.
    StepStatus step_one();
    StepStatus rewind_one();
    StepStatus seek(uint64_t target_tick);
    StepStatus restart();

    StepStatus save_checkpoint();
    StepStatus restore_saved_checkpoint(uint64_t checkpoint_tick);
    // Derived native checkpoints currently cached for the current branch.
    std::vector<uint64_t> cached_checkpoint_ticks() const;

    // Replace the current recorded/edited branch from the current state.
    StepStatus take_control();
    StepStatus queue_live_input(const TickInputs& input);
    size_t pending_live_inputs() const;

    StepStatus select_branch(const std::string& branch_id);
    StepStatus edit_player_controls(uint64_t tick, size_t player,
                                    const PlayerControls& controls);
    StepStatus edit_tick(uint64_t tick, const TickInputs& inputs);
    StepStatus paste_inputs(uint64_t target_tick,
                            const std::vector<TickInputs>& frames);
    std::vector<TickInputs> copy_inputs(uint64_t start_tick, uint64_t count) const;
    StepStatus undo();
    StepStatus redo();

    std::vector<DivergenceRef> divergences() const;
    const TickComparison* comparison_at(uint64_t state_tick) const;
    StepStatus seek_next_divergence();
    StepStatus seek_previous_divergence();

private:
    struct RuntimeBranch {
        std::map<uint64_t, std::shared_ptr<const StepResult>> views;
        std::map<uint64_t, std::shared_ptr<const SimulationCheckpoint>> checkpoints;
        std::map<uint64_t, TickComparison> comparisons;
        std::deque<TickInputs> pending_live;
    };

    RuntimeBranch& runtime();
    const RuntimeBranch& runtime() const;
    RuntimeBranch& runtime_for(const std::string& branch_id);
    const RuntimeBranch& runtime_for(const std::string& branch_id) const;

    Branch& mutable_current_branch();
    std::string next_branch_id();
    StepStatus apply_edits(const std::vector<std::pair<uint64_t, TickInputs>>& edits);
    StepStatus switch_branch(const std::string& branch_id);
    StepStatus simulate_one(bool from_playback, bool* auto_paused, bool* diverged);
    StepStatus seek_internal(uint64_t target_tick, bool allow_input_mutation);
    void cache_view(const StepResult& result);
    void cache_checkpoint(const SimulationCheckpoint& checkpoint);
    void copy_runtime_prefix(const std::string& from, const std::string& to,
                             uint64_t through_tick);

    std::unique_ptr<SimulationSession> session_;
    std::unique_ptr<NumericalVerifier> verifier_;
    LabProject project_;
    std::map<std::string, RuntimeBranch> runtimes_;
    SimulationCheckpoint initial_checkpoint_;
    uint64_t tick_ = 0;
    uint64_t automatic_checkpoint_interval_ = 120;
    double speed_ = 1.0;
    double tick_accumulator_ = 0.0;
    bool playing_ = false;
    bool auto_pause_ = true;
    bool auto_pause_armed_ = false;
    bool initialized_ = false;
    std::string last_error_;
    std::string session_branch_id_;
};

// Project file serialization. Only authored data is stored (recording reference,
// branches, exact input frames, bookmarks, undo/redo branch selection). Native
// simulation bytes and cached states are deliberately omitted.
std::string serialize_project(const LabProject& project);
bool deserialize_project(const std::string& json, LabProject* out, std::string* error);

} // namespace rl_lab

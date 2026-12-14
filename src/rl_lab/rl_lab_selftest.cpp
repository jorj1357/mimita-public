// R-RL-LAB focused self-test. The fixture below is a deterministic trace
// double for time/branch/checkpoint mechanics; it is not Rocket League physics
// and is never registered as a production backend.

#include "rl_lab/rl_lab_selftest.h"

#include "rl_lab/rl_lab.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace rl_lab {
namespace {

struct FixtureNative {
    uint64_t tick = 0;
    double car_x[kPlayerCount] = {0.0, 5.0};
    double car_y[kPlayerCount] = {0.0, -2.0};
    double car_z[kPlayerCount] = {0.0, 0.0};
    double ball_x = 0.0;
    double ball_y = 0.0;
    double ball_z = 1.0;
    double mix = 1469598103934665603.0;
};

uint64_t hash_bytes(const void* data, size_t size, uint64_t seed = 14695981039346656037ull) {
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    uint64_t hash = seed;
    for (size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string hex64(uint64_t value) {
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(16) << value;
    return out.str();
}

class FixtureSession final : public SimulationSession {
public:
    FixtureSession() { native_.tick = 0; }

    const std::string& identity() const override { return identity_; }
    const std::string& backend_label() const override { return label_; }
    uint64_t tick() const override { return native_.tick; }
    std::string state_hash() const override {
        const FixtureNative copy = native_;
        return hex64(hash_bytes(&copy, sizeof(copy)));
    }
    const SimulationView& view() const override { return view_; }

    SimulationResult reset_initial() override {
        native_ = FixtureNative{};
        rebuild_view();
        return {};
    }

    SimulationResult step(const TickInputs& input, uint64_t expected_tick,
                          StepResult* out) override {
        if (!out) {
            return {SimulationStatus::InvalidState, "missing step output"};
        }
        if (expected_tick != native_.tick) {
            return {SimulationStatus::InvalidState, "step tick mismatch"};
        }
        if (native_.tick >= 100000) {
            return {SimulationStatus::BackendError, "fixture trace limit"};
        }
        for (size_t i = 0; i < kPlayerCount; ++i) {
            const PlayerControls& c = input.players[i];
            native_.car_x[i] += 1.0 + static_cast<double>(c.throttle) * 0.25 +
                                (c.boost ? 0.5 : 0.0) + (c.jump ? 0.2 : 0.0) +
                                static_cast<double>(c.pitch) * 0.03;
            native_.car_y[i] += static_cast<double>(c.steer) * 0.05 +
                                static_cast<double>(c.yaw) * 0.02 +
                                static_cast<double>(c.roll) * 0.01 +
                                (c.handbrake ? 0.03 : 0.0);
            native_.car_z[i] += (c.jump ? 0.1 : 0.0) +
                                static_cast<double>(c.pitch) * 0.01;
            native_.mix = std::fmod(native_.mix * 1.000001 +
                                        static_cast<double>(c.throttle) * 0.37 +
                                        static_cast<double>(c.steer) * 0.11,
                                    1000000007.0);
        }
        native_.ball_x += 0.01 + native_.car_x[0] * 1e-6;
        native_.ball_y += native_.car_y[1] * 1e-6;
        native_.ball_z += 1e-4;
        ++native_.tick;
        rebuild_view();

        out->tick = native_.tick;
        out->state_hash = state_hash();
        out->view = view_;
        return {};
    }

    SimulationResult save_checkpoint(SimulationCheckpoint* out) const override {
        if (!out) {
            return {SimulationStatus::InvalidState, "missing checkpoint output"};
        }
        out->identity = identity_;
        out->tick = native_.tick;
        out->bytes.resize(sizeof(FixtureNative));
        std::memcpy(out->bytes.data(), &native_, sizeof(FixtureNative));
        return {};
    }

    SimulationResult restore_checkpoint(const SimulationCheckpoint& checkpoint) override {
        if (checkpoint.identity != identity_) {
            return {SimulationStatus::InvalidState, "checkpoint identity mismatch"};
        }
        if (checkpoint.bytes.size() != sizeof(FixtureNative)) {
            return {SimulationStatus::InvalidState, "checkpoint size mismatch"};
        }
        FixtureNative restored;
        std::memcpy(&restored, checkpoint.bytes.data(), sizeof(restored));
        if (restored.tick != checkpoint.tick) {
            return {SimulationStatus::InvalidState, "checkpoint tick mismatch"};
        }
        native_ = restored;
        rebuild_view();
        return {};
    }

private:
    void rebuild_view() {
        view_.tick = native_.tick;
        view_.cars.resize(kPlayerCount);
        for (size_t i = 0; i < kPlayerCount; ++i) {
            CarView& car = view_.cars[i];
            car.entity = "car" + std::to_string(i);
            car.position = {native_.car_x[i], native_.car_y[i], native_.car_z[i]};
            car.velocity = {1.0, 0.0, 0.0};
            car.on_ground = (native_.tick % 7) != 0;
            car.wheel_contacts = {car.on_ground, car.on_ground, car.on_ground,
                                  (native_.tick % 5) == 0};
            for (size_t w = 0; w < 4; ++w) {
                car.wheel_positions[w] = {car.position.x, car.position.y,
                                          car.position.z - 0.2};
                car.suspension_compression[w] = car.on_ground ? 0.25f : 0.0f;
            }
            car.dodge_available = car.on_ground || (native_.tick % 11) == 0;
            car.boost = static_cast<float>((native_.tick * 3) % 100);
        }
        view_.ball.entity = "ball";
        view_.ball.position = {native_.ball_x, native_.ball_y, native_.ball_z};
        view_.ball.velocity = {0.01, 0.0, 0.0001};
        view_.diagnostics = {};
        view_.diagnostics.capabilities = {true, true, true, true, true};
        ContactView contact;
        contact.entity_a = "car0";
        contact.entity_b = "arena";
        contact.position = view_.cars[0].position;
        contact.normal = {0.0, 0.0, 1.0};
        contact.normal_force = view_.cars[0].on_ground ? 300.0 : 0.0;
        view_.diagnostics.contacts.push_back(contact);
        CollisionShapeView shape;
        shape.entity = "car0";
        shape.center = view_.cars[0].position;
        shape.half_extent = {0.5, 0.4, 0.2};
        view_.diagnostics.collision_shapes.push_back(shape);
    }

    FixtureNative native_;
    SimulationView view_;
    std::string identity_ = "fixture-trace-no-physics-v1";
    std::string label_ = "Test fixture (not a physics solver)";
};

struct ScriptedFault {
    uint64_t tick = 0;
    std::string entity;
    std::string field;
    double expected = 0.0;
    double actual = 0.0;
    double absolute_error = 0.0;
    uint64_t ulp_error = 0;
    ComparisonTier tier = ComparisonTier::Worse;
};

class ScriptedVerifier final : public NumericalVerifier {
public:
    explicit ScriptedVerifier(std::vector<ScriptedFault> faults)
        : faults_(std::move(faults)) {}

    SimulationResult compare_tick(const ComparisonRequest& request,
                                  TickComparison* out) override {
        calls.push_back(request.tick);
        if (!out) {
            return {SimulationStatus::InvalidState, "missing comparison output"};
        }
        *out = {};
        out->tick = request.tick;
        for (const ScriptedFault& fault : faults_) {
            if (fault.tick != request.tick) {
                continue;
            }
            FieldDivergence divergence;
            divergence.entity = fault.entity;
            divergence.field = fault.field;
            divergence.expected = fault.expected;
            divergence.actual = fault.actual;
            divergence.absolute_error = fault.absolute_error;
            divergence.ulp_error = fault.ulp_error;
            divergence.tier = fault.tier;
            const float expected = static_cast<float>(fault.expected);
            const float actual = static_cast<float>(fault.actual);
            std::memcpy(&divergence.expected_bits, &expected, sizeof(expected));
            std::memcpy(&divergence.actual_bits, &actual, sizeof(actual));
            out->divergences.push_back(std::move(divergence));
        }
        return {};
    }

    std::vector<uint64_t> calls;

private:
    std::vector<ScriptedFault> faults_;
};

TickInputs make_inputs(uint64_t tick) {
    TickInputs inputs;
    for (size_t p = 0; p < kPlayerCount; ++p) {
        PlayerControls& c = inputs.players[p];
        const uint64_t seed = tick + p * 17;
        c.throttle = static_cast<float>(static_cast<int>(seed % 37) - 18) / 18.0f;
        c.steer = static_cast<float>(static_cast<int>((seed * 5) % 31) - 15) / 15.0f;
        c.pitch = static_cast<float>(static_cast<int>((seed * 3) % 11) - 5) / 5.0f;
        c.yaw = ((seed % 13) == 0) ? 0.5f : 0.0f;
        c.roll = ((seed % 19) == 0) ? -0.5f : 0.0f;
        c.jump = (seed % 29) < 3;
        c.boost = (seed % 7) < 2;
        c.handbrake = (seed % 23) == 0;
    }
    return inputs;
}

LabProject make_project(uint64_t ticks, bool add_fault_free_frames = true) {
    LabProject project;
    project.recording_id = "fixture";
    project.segment_id = "core-selftest";
    project.recording_hash = "fixture-trace-no-physics-v1";
    project.recorded_ticks = ticks;
    Branch branch;
    branch.id = "b0";
    branch.parent_id.clear();
    branch.fork_tick = 0;
    branch.comparable_through = ticks;
    branch.kind = BranchKind::Recorded;
    branch.inputs.reserve(ticks);
    for (uint64_t tick = 0; tick < ticks; ++tick) {
        branch.inputs.push_back(add_fault_free_frames ? make_inputs(tick)
                                                      : TickInputs{});
    }
    project.branches.emplace(branch.id, std::move(branch));
    project.current_branch = "b0";
    return project;
}

std::unique_ptr<LabController> make_controller(
    std::vector<ScriptedFault> faults, uint64_t ticks, ScriptedVerifier** verifier_out,
    LabProject* project_override = nullptr, uint64_t checkpoint_interval = 20) {
    auto session = std::make_unique<FixtureSession>();
    auto verifier = std::make_unique<ScriptedVerifier>(std::move(faults));
    if (verifier_out) {
        *verifier_out = verifier.get();
    }
    LabProject project = project_override ? *project_override : make_project(ticks);
    return std::make_unique<LabController>(
        std::move(session), std::move(verifier), std::move(project),
        checkpoint_interval);
}

struct Checker {
    std::ostringstream report;
    bool all_ok = true;
    int passed = 0;
    int failed = 0;

    void check(bool condition, const std::string& name, const std::string& detail = {}) {
        if (condition) {
            ++passed;
            report << "PASS " << name << "\n";
        } else {
            ++failed;
            all_ok = false;
            report << "FAIL " << name;
            if (!detail.empty()) {
                report << ": " << detail;
            }
            report << "\n";
        }
    }
};

void test_rewind_and_resimulation(Checker& check) {
    ScriptedVerifier* verifier = nullptr;
    auto lab = make_controller({}, 300, &verifier);
    check.check(lab->initialize().ok(), "rewind: initialize");
    std::vector<std::string> original(301);
    for (uint64_t tick = 1; tick <= 300; ++tick) {
        StepStatus status = lab->step_one();
        if (!status.ok()) {
            check.check(false, "rewind: forward step", status.message);
            return;
        }
        const StepResult* state = lab->state_at(tick);
        original[tick] = state ? state->state_hash : std::string();
    }
    check.check(lab->state_at(300) && !original[300].empty(),
                "rewind: forward run reached 300");

    StepStatus seek = lab->seek(37);
    check.check(seek.ok() && lab->tick() == 37, "rewind: seek to 37");
    const StepResult* at37 = lab->state_at(37);
    check.check(at37 && at37->state_hash == original[37],
                "rewind: state at 37 matches original");

    bool all_match = seek.ok() && lab->tick() == 37;
    for (uint64_t tick = 38; tick <= 300 && all_match; ++tick) {
        const StepStatus forward = lab->step_one();
        const StepResult* state = lab->state_at(tick);
        if (!forward.ok() || !state || state->state_hash != original[tick]) {
            all_match = false;
        }
    }
    check.check(all_match && lab->tick() == 300,
                "rewind: resimulated ticks 38..300 bit-identical");

    check.check(lab->seek(51).ok(), "rewind: seek to 51");
    StepStatus back = lab->rewind_one();
    const StepResult* at50 = lab->state_at(50);
    check.check(back.ok() && lab->tick() == 50 && at50 &&
                    at50->state_hash == original[50],
                "rewind: one-tick rewind restores state through earlier checkpoint");
    check.check(lab->seek(20).ok(), "rewind: seek to checkpoint tick 20");
    StepStatus at21 = lab->step_one();
    const StepResult* state21 = lab->state_at(21);
    check.check(at21.ok() && state21 && state21->state_hash == original[21],
                "rewind: stepping from restored checkpoint matches original");
}

void test_divergence_auto_pause_and_navigation(Checker& check) {
    std::vector<ScriptedFault> faults;
    ScriptedFault first;
    first.tick = 25;
    first.entity = "car0";
    first.field = "position.x";
    first.expected = 10.0;
    first.actual = 10.25;
    first.absolute_error = 0.25;
    first.ulp_error = 12345;
    first.tier = ComparisonTier::Worse;
    faults.push_back(first);
    ScriptedFault second;
    second.tick = 60;
    second.entity = "ball";
    second.field = "velocity.y";
    second.expected = 2.0;
    second.actual = 2.5;
    second.absolute_error = 0.5;
    second.ulp_error = 999;
    second.tier = ComparisonTier::Worse;
    faults.push_back(second);

    ScriptedVerifier* verifier = nullptr;
    auto lab = make_controller(faults, 100, &verifier);
    check.check(lab->initialize().ok(), "divergence: initialize");
    check.check(lab->play().ok(), "divergence: play");
    StepStatus first_advance = lab->advance(2.0, 200);
    check.check(first_advance.ok() && first_advance.auto_paused,
                "divergence: auto-pause reported");
    check.check(lab->tick() == 25 && !lab->playing(),
                "divergence: paused on the divergent tick 25",
                "tick=" + std::to_string(lab->tick()));
    check.check(lab->state_at(26) == nullptr,
                "divergence: tick 26 was not stepped after auto-pause");
    const TickComparison* cmp = lab->comparison_at(25);
    check.check(cmp && cmp->diverged() && cmp->divergences.size() == 1 &&
                    cmp->divergences[0].entity == "car0" &&
                    cmp->divergences[0].field == "position.x" &&
                    cmp->divergences[0].absolute_error == 0.25 &&
                    cmp->divergences[0].ulp_error == 12345,
                "divergence: notification carries tick/entity/field/errors");
    check.check(lab->divergences().size() == 1 &&
                    lab->divergences()[0].tick == 25,
                "divergence: divergence list has tick 25");

    check.check(lab->play().ok(), "divergence: play again after first pause");
    StepStatus second_advance = lab->advance(2.0, 200);
    check.check(second_advance.auto_paused && lab->tick() == 60,
                "divergence: re-armed auto-pause stops at next run's first divergence");
    check.check(lab->divergences().size() == 2, "divergence: both ticks listed");

    StepStatus prev = lab->seek_previous_divergence();
    check.check(prev.ok() && lab->tick() == 25, "divergence: previous navigates to 25");
    StepStatus next = lab->seek_next_divergence();
    check.check(next.ok() && lab->tick() == 60, "divergence: next navigates to 60");
    StepStatus none = lab->seek_next_divergence();
    check.check(!none.ok(), "divergence: no later divergence is reported");
}

void test_edit_invalidates_descendant_checkpoints(Checker& check) {
    ScriptedVerifier* verifier = nullptr;
    LabProject project = make_project(100);
    auto lab = make_controller({}, 100, &verifier, &project, 20);
    check.check(lab->initialize().ok(), "edit: initialize");
    for (int i = 0; i < 45; ++i) {
        if (!lab->step_one().ok()) {
            check.check(false, "edit: advance to 45");
            return;
        }
    }
    std::vector<std::string> original(101);
    for (uint64_t tick = 0; tick <= 45; ++tick) {
        const StepResult* state = lab->state_at(tick);
        original[tick] = state ? state->state_hash : std::string();
    }
    check.check(lab->save_checkpoint().ok() &&
                    lab->current_branch().saved_checkpoints.count(45) == 1,
                "edit: explicit checkpoint saved at tick 45");
    const std::vector<TickInputs> parent_inputs = lab->current_branch().inputs;
    PlayerControls edited = parent_inputs[10].players[0];
    edited.throttle = edited.throttle > 0.0f ? -1.0f : 1.0f;
    edited.boost = !edited.boost;

    StepStatus edit = lab->edit_player_controls(10, 0, edited);
    check.check(edit.ok() && lab->tick() == 10 &&
                    lab->current_branch().kind == BranchKind::Edited,
                "edit: creates edited branch and returns to edit tick");
    check.check(lab->current_branch().inputs[10].players[0] == edited,
                "edit: selected input replaced");
    check.check(lab->current_branch().inputs[10].players[1] ==
                    parent_inputs[10].players[1],
                "edit: other player's input is preserved");
    check.check(lab->current_branch().saved_checkpoints.count(45) == 0,
                "edit: later authored checkpoint bookmark is not inherited");
    std::vector<uint64_t> cached = lab->cached_checkpoint_ticks();
    check.check(std::all_of(cached.begin(), cached.end(),
                            [](uint64_t tick) { return tick <= 10; }),
                "edit: no cached native checkpoint after the edited tick is reused");

    StepStatus after = lab->step_one();
    const StepResult* edited_state = lab->state_at(11);
    check.check(after.ok() && edited_state && edited_state->state_hash != original[11],
                "edit: resimulation changes the descendant state");

    StepStatus undo = lab->undo();
    const StepResult* parent_state = lab->state_at(11);
    check.check(undo.ok() && lab->current_branch().id == "b0" &&
                    lab->tick() == 11 && parent_state &&
                    parent_state->state_hash == original[11],
                "edit: undo returns to the parent branch at the same tick");
    check.check(lab->current_branch().inputs == parent_inputs,
                "edit: parent inputs are untouched");
    check.check(lab->save_checkpoint().ok() && lab->restore_saved_checkpoint(45).ok() &&
                    lab->current_branch().saved_checkpoints.count(45) == 1,
                "edit: parent still owns its later authored checkpoint");
    check.check(lab->seek(45).ok() && original[45] ==
                    (lab->state_at(45) ? lab->state_at(45)->state_hash : std::string()),
                "edit: parent replays exactly after undo");
    StepStatus redo = lab->redo();
    const StepResult* redo_state = lab->state_at(45);
    check.check(redo.ok() && lab->current_branch().kind == BranchKind::Edited &&
                    lab->tick() == 45 && redo_state &&
                    redo_state->state_hash != original[45],
                "edit: redo returns to the edited branch and resimulates the edited future");
}

void test_copy_paste(Checker& check) {
    ScriptedVerifier* verifier = nullptr;
    auto lab = make_controller({}, 80, &verifier);
    check.check(lab->initialize().ok(), "copy/paste: initialize");
    check.check(lab->step_one().ok() && lab->step_one().ok(), "copy/paste: step");
    std::vector<TickInputs> copied = lab->copy_inputs(2, 4);
    check.check(copied.size() == 4 && copied[0] == lab->current_branch().inputs[2],
                "copy/paste: range copied");
    StepStatus paste = lab->paste_inputs(20, copied);
    check.check(paste.ok() && lab->tick() == 20 &&
                    lab->current_branch().inputs[20] == copied[0] &&
                    lab->current_branch().inputs[23] == copied[3],
                "copy/paste: pasted range forms a child branch at target");
    check.check(lab->undo().ok() && lab->redo().ok() &&
                    lab->current_branch().inputs[23] == copied[3],
                "copy/paste: undo and redo preserve pasted input");
}

void test_takeover_and_branch(Checker& check) {
    ScriptedVerifier* verifier = nullptr;
    LabProject original_project = make_project(100);
    auto recorded = make_controller({}, 100, &verifier, &original_project, 10);
    check.check(recorded->initialize().ok(), "takeover: recorded initialize");
    std::vector<std::string> recorded_hashes(101);
    for (uint64_t tick = 1; tick <= 40; ++tick) {
        if (!recorded->step_one().ok()) {
            check.check(false, "takeover: recorded forward run");
            return;
        }
        recorded_hashes[tick] = recorded->state_at(tick)
                                    ? recorded->state_at(tick)->state_hash
                                    : std::string();
    }
    check.check(recorded->seek(30).ok() && recorded->state_at(30) &&
                    recorded->state_at(30)->state_hash == recorded_hashes[30],
                "takeover: restore recorded state at tick 30");
    const std::string before_takeover = recorded_hashes[30];
    ScriptedVerifier* live_verifier = nullptr;
    std::unique_ptr<LabController> live;
    {
        // Rebuild a fresh controller with a verifier we can inspect.
        auto session = std::make_unique<FixtureSession>();
        auto scripted = std::make_unique<ScriptedVerifier>(std::vector<ScriptedFault>{});
        live_verifier = scripted.get();
        LabProject project = make_project(100);
        live = std::make_unique<LabController>(
            std::move(session), std::move(scripted), std::move(project), 10);
    }
    check.check(live->initialize().ok(), "takeover: live controller initialize");
    for (uint64_t tick = 1; tick <= 30; ++tick) {
        live->step_one();
    }
    check.check(live->state_at(30) && live->state_at(30)->state_hash == before_takeover,
                "takeover: pre-takeover state matches recorded run");
    const size_t comparison_calls_before = live_verifier->calls.size();
    StepStatus takeover = live->take_control();
    check.check(takeover.ok() && live->current_branch().kind == BranchKind::Live &&
                    live->tick() == 30 && live->current_branch().inputs.size() == 30,
                "takeover: creates live child at tick 30 with prefix inputs only");
    check.check(live->state_at(30) &&
                    live->state_at(30)->state_hash == before_takeover,
                "takeover: state is preserved at the fork tick");
    check.check(live->current_branch().comparable_through == 30,
                "takeover: comparison validity ends at the fork tick");
    check.check(live->project().branches.count("b0") == 1 &&
                    live->project().branches.at("b0").inputs.size() == 100,
                "takeover: original recorded branch is untouched");

    ScriptedVerifier* live_check_verifier = live_verifier;
    TickInputs live_input = make_inputs(500);
    live_input.players[0].throttle = 1.0f;
    live_input.players[0].boost = true;
    StepStatus need = live->step_one();
    check.check(need.status == SimulationStatus::NeedInput,
                "takeover: stepping without live input fails loudly");
    for (uint64_t tick = 31; tick <= 35; ++tick) {
        TickInputs frame = live_input;
        frame.players[0].steer = static_cast<float>(tick - 30) / 10.0f;
        check.check(live->queue_live_input(frame).ok(), "takeover: queue live input");
        StepStatus step = live->step_one();
        if (!step.ok()) {
            check.check(false, "takeover: live step", step.message);
            return;
        }
    }
    check.check(live_verifier->calls.size() == comparison_calls_before,
                "takeover: verifier is not asked to compare the branched future");
    std::vector<std::string> live_hashes(36);
    for (uint64_t tick = 30; tick <= 35; ++tick) {
        live_hashes[tick] = live->state_at(tick)
                                ? live->state_at(tick)->state_hash
                                : std::string();
    }
    check.check(live_hashes[32] != recorded_hashes[32],
                "takeover: live branch follows a different trajectory");
    live_check_verifier = live_verifier;
    check.check(live->current_branch().inputs.size() == 35,
                "takeover: applied live inputs are saved into the branch");
    std::string saved = serialize_project(live->project());
    LabProject loaded_project;
    std::string error;
    check.check(deserialize_project(saved, &loaded_project, &error),
                "takeover: project serializes and parses", error);
    auto loaded_session = std::make_unique<FixtureSession>();
    auto loaded_verifier = std::make_unique<ScriptedVerifier>(std::vector<ScriptedFault>{});
    ScriptedVerifier* loaded_verifier_ptr = loaded_verifier.get();
    auto loaded = std::make_unique<LabController>(
        std::move(loaded_session), std::move(loaded_verifier),
        std::move(loaded_project), 10);
    check.check(loaded->initialize().ok(), "takeover: loaded project initializes");
    check.check(loaded->current_branch().id == live->current_branch().id &&
                    loaded->max_reachable_tick() == 35,
                "takeover: loaded current branch and input count survive save");
    StepStatus replay = loaded->seek(35);
    bool replay_matches = replay.ok() && loaded->tick() == 35;
    for (uint64_t tick = 30; tick <= 35 && replay_matches; ++tick) {
        const StepResult* state = loaded->state_at(tick);
        if (!state || state->state_hash != live_hashes[tick]) {
            replay_matches = false;
        }
    }
    check.check(replay_matches,
                "takeover: saved live branch replays bit-identically after reload");
    check.check(loaded_verifier_ptr->calls.size() <= 30,
                "takeover: reloaded branch never compares beyond the fork tick");
    check.check(loaded->select_branch("b0").ok() && loaded->seek(40).ok() &&
                    loaded->state_at(40) &&
                    loaded->state_at(40)->state_hash == recorded_hashes[40],
                "takeover: original branch still replays recorded trajectory");
}

void test_speed_and_frame_independence(Checker& check) {
    ScriptedVerifier* fast_verifier = nullptr;
    auto fast = make_controller({}, 80, &fast_verifier, nullptr, 20);
    ScriptedVerifier* slow_verifier = nullptr;
    auto slow = make_controller({}, 80, &slow_verifier, nullptr, 20);
    check.check(fast->initialize().ok() && slow->initialize().ok(),
                "speed: initialize both controllers");
    fast->set_speed(10.0);
    slow->set_speed(0.01);
    check.check(fast->play().ok(), "speed: fast play");
    fast->advance(1.0 / 60.0, 256); // up to 20 ticks per render frame
    fast->advance(0.5, 256);
    check.check(fast->tick() == 80, "speed: fast run reaches tick 80",
                "tick=" + std::to_string(fast->tick()));
    // Pause half-way through the slow run, then resume without changing state.
    check.check(slow->play().ok(), "speed: slow play");
    slow->advance(1.0 / 6.0, 256); // at 0.01x -> 0.2 ticks, no step
    check.check(slow->tick() == 0, "speed: slow run does not step before a tick is due");
    while (slow->tick() < 40) {
        slow->advance(0.9, 1);
    }
    check.check(slow->pause().ok() && slow->tick() == 40,
                "speed: slow run pauses at tick 40");
    check.check(slow->play().ok(), "speed: slow run resumes");
    while (slow->tick() < 80) {
        slow->advance(0.9, 1);
    }
    bool all_match = fast->tick() == 80 && slow->tick() == 80;
    for (uint64_t tick = 0; tick <= 80 && all_match; ++tick) {
        const StepResult* a = fast->state_at(tick);
        const StepResult* b = slow->state_at(tick);
        if (!a || !b || a->state_hash != b->state_hash) {
            all_match = false;
        }
    }
    check.check(all_match,
                "speed: 10x, 0.01x, pause and resume produce identical tick states");
}

} // namespace

bool run_lab_selftest(std::string* out_report) {
    Checker check;
    check.report << "rl_lab_selftest: fixture trace double, not production physics\n";
    test_rewind_and_resimulation(check);
    test_divergence_auto_pause_and_navigation(check);
    test_edit_invalidates_descendant_checkpoints(check);
    test_copy_paste(check);
    test_takeover_and_branch(check);
    test_speed_and_frame_independence(check);
    check.report << "SUMMARY passed=" << check.passed << " failed=" << check.failed
                 << " result=" << (check.failed == 0 ? "PASS" : "FAIL") << "\n";
    if (out_report) {
        *out_report = check.report.str();
    }
    return check.failed == 0;
}

} // namespace rl_lab

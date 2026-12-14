// R-RL-LAB-01/02/08/12/19: production RocketGPU adapter over Atlas's public
// simulation contract, plus focused real-solver mechanics checks.

#include "rl_lab/rl_lab_production.h"

#include "rl_physics/rl_rocketgpu_simulation.h"
#include "rl_physics/rl_simulation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace rl_lab {
namespace {

rl_physics::SimulationInitialState productionSpawnInitialState() {
    rl_physics::SimulationInitialState initial;
    initial.ball.entityId = 3;
    initial.ball.position = {0.0f, 0.0f, 0.9525f};
    initial.ball.orientation = {0.0f, 0.0f, 0.0f, 1.0f};

    rl_physics::SimulationCarInit car1;
    car1.carId = 1;
    car1.entityId = 1;
    car1.orange = false;
    car1.state.carId = 1;
    car1.state.entityId = 1;
    car1.state.position = {-40.0f, 0.0f, 0.2f};
    car1.state.orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    car1.state.boost = 33.3f;
    initial.cars.push_back(car1);

    rl_physics::SimulationCarInit car2;
    car2.carId = 2;
    car2.entityId = 2;
    car2.orange = true;
    car2.state.carId = 2;
    car2.state.entityId = 2;
    car2.state.position = {40.0f, 0.0f, 0.2f};
    car2.state.orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    car2.state.boost = 33.3f;
    initial.cars.push_back(car2);
    return initial;
}

std::string hex64(uint64_t value) {
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(16) << value;
    return out.str();
}

std::string identityString(const rl_physics::BackendIdentity& id) {
    std::ostringstream out;
    out << "backend=" << rl_physics::backendName(id.backend)
        << "|name=" << id.name
        << "|engine=" << id.engineVersion
        << "|revision=" << id.revision
        << "|library=" << id.librarySha256
        << "|cache=" << id.cacheKey
        << "|arena_manifest=" << id.arenaManifestSha256
        << "|geometry=" << id.geometryHash
        << "|triangles=" << id.geometryTriangles
        << "|hz=" << id.tickRateHz;
    return out.str();
}

std::string backendLabel(const rl_physics::BackendIdentity& id) {
    std::ostringstream out;
    out << rl_physics::backendName(id.backend);
    if (!id.engineVersion.empty()) out << " " << id.engineVersion;
    if (!id.revision.empty()) out << " rev " << id.revision.substr(0, 12);
    return out.str();
}

rl_physics::Controls toAtlasControls(const PlayerControls& controls) {
    rl_physics::Controls out;
    out.throttle = controls.throttle;
    out.steer = controls.steer;
    out.pitch = controls.pitch;
    out.yaw = controls.yaw;
    out.roll = controls.roll;
    out.jump = controls.jump;
    out.boost = controls.boost;
    out.handbrake = controls.handbrake;
    return out;
}

struct DVec3 {
    double x = 0.0, y = 0.0, z = 0.0;
};

DVec3 rotateByQuat(const rl_physics::Quat& q, DVec3 v) {
    const DVec3 u{q.x, q.y, q.z};
    const double w = q.w;
    const DVec3 uv{v.y * u.z - v.z * u.y,
                   v.z * u.x - v.x * u.z,
                   v.x * u.y - v.y * u.x};
    const DVec3 uuv{v.y * uv.z - v.z * uv.y,
                    v.z * uv.x - v.x * uv.z,
                    v.x * uv.y - v.y * uv.x};
    return {v.x + 2.0 * (w * uv.x + uuv.x),
            v.y + 2.0 * (w * uv.y + uuv.y),
            v.z + 2.0 * (w * uv.z + uuv.z)};
}

void encodeCheckpoint(const rl_physics::Checkpoint& native,
                      SimulationCheckpoint* out) {
    std::vector<uint8_t> bytes;
    const char magic[4] = {'R', 'L', 'C', '1'};
    bytes.insert(bytes.end(), magic, magic + 4);
    auto append = [&](const void* data, size_t size) {
        const uint8_t* begin = static_cast<const uint8_t*>(data);
        bytes.insert(bytes.end(), begin, begin + size);
    };
    const uint32_t schema = native.schemaVersion;
    const uint32_t archSize = static_cast<uint32_t>(native.architecture.size());
    append(&schema, sizeof(schema));
    append(&archSize, sizeof(archSize));
    if (archSize) append(native.architecture.data(), archSize);
    append(native.nativeState.data(), native.nativeState.size());
    out->bytes = std::move(bytes);
}

bool decodeCheckpoint(const SimulationCheckpoint& in,
                      const rl_physics::BackendIdentity& identity,
                      rl_physics::Checkpoint* out, std::string* error) {
    if (in.bytes.size() < 12 ||
        std::memcmp(in.bytes.data(), "RLC1", 4) != 0) {
        if (error) *error = "checkpoint blob is not RLC1";
        return false;
    }
    std::memcpy(&out->schemaVersion, in.bytes.data() + 4,
                sizeof(out->schemaVersion));
    uint32_t archSize = 0;
    std::memcpy(&archSize, in.bytes.data() + 8, sizeof(archSize));
    if (archSize > in.bytes.size() - 12) {
        if (error) *error = "checkpoint architecture length is invalid";
        return false;
    }
    out->architecture.assign(
        reinterpret_cast<const char*>(in.bytes.data() + 12), archSize);
    const size_t nativeOffset = 12 + static_cast<size_t>(archSize);
    out->nativeState.assign(in.bytes.begin() + nativeOffset, in.bytes.end());
    out->tick = in.tick;
    out->identity = identity;
    if (out->nativeState.empty()) {
        if (error) *error = "checkpoint native state is empty";
        return false;
    }
    return true;
}

class ProductionRocketGpuSession final : public SimulationSession {
public:
    explicit ProductionRocketGpuSession(
        rl_physics::SimulationInitialState initial)
        : initial_(std::move(initial)) {}

    bool create(std::string* error) {
        rl_physics::RocketGpuSimulationOptions options;
        options.bindAsActive = false;
        options.initialStepOwner = rl_physics::kLabStepOwner;
        std::string localError;
        simulation_ = rl_physics::createRocketGpuSimulation(
            initial_, options, localError);
        if (!simulation_) {
            if (error) *error = localError.empty()
                                    ? "RocketGPU simulation creation failed"
                                    : localError;
            return false;
        }
        const rl_physics::BackendIdentity id =
            simulation_->getBackendIdentity();
        identity_ = identityString(id);
        label_ = backendLabel(id);
        rebuildView(simulation_->getState());
        return true;
    }

    const std::string& identity() const override { return identity_; }
    const std::string& backend_label() const override { return label_; }
    uint64_t tick() const override {
        return simulation_ ? simulation_->getTick() : 0;
    }

    std::string state_hash() const override {
        if (!simulation_) return {};
        std::string error;
        const rl_physics::StateDigest digest =
            simulation_->getStateDigest(error);
        if (!error.empty()) return {};
        return hex64(digest.hash);
    }

    const SimulationView& view() const override { return view_; }

    bool loadFullState(const std::vector<uint8_t>& nativeState,
                       std::string* error) {
        if (!simulation_) {
            if (error) *error = "simulation is missing";
            return false;
        }
        std::string localError;
        if (!simulation_->loadFullState(nativeState, localError)) {
            if (error) *error = localError.empty()
                                    ? "RocketGPU loadFullState failed"
                                    : localError;
            return false;
        }
        nativeInitialState_ = nativeState;
        rebuildView(simulation_->getState());
        return true;
    }

    SimulationResult reset_initial() override {
        if (!simulation_) {
            return {SimulationStatus::NotAvailable, "simulation is missing"};
        }
        std::string error;
        if (!nativeInitialState_.empty()) {
            if (!simulation_->loadFullState(nativeInitialState_, error)) {
                return {SimulationStatus::BackendError,
                        error.empty() ? "RocketGPU recording initial restore failed"
                                      : error};
            }
        } else if (!simulation_->reset(error)) {
            if (!create(&error)) {
                return {SimulationStatus::BackendError,
                        error.empty() ? "RocketGPU reset failed" : error};
            }
        }
        rebuildView(simulation_->getState());
        return {};
    }

    SimulationResult step(const TickInputs& input, uint64_t expected_tick,
                          StepResult* out) override {
        if (!out) {
            return {SimulationStatus::InvalidState, "missing step output"};
        }
        if (!simulation_) {
            return {SimulationStatus::NotAvailable, "simulation is missing"};
        }
        if (simulation_->getTick() != expected_tick) {
            return {SimulationStatus::InvalidState,
                    "session tick does not match expected input tick"};
        }
        const rl_physics::StateSnapshot before = simulation_->getState();
        const size_t cars = std::min<size_t>(kPlayerCount, before.cars.size());
        for (size_t i = 0; i < cars; ++i) {
            std::string error;
            if (!simulation_->setControls(before.cars[i].carId,
                                          toAtlasControls(input.players[i]),
                                          error)) {
                return {SimulationStatus::BackendError,
                        error.empty() ? "setControls failed" : error};
            }
        }
        std::string error;
        if (!simulation_->stepAs(rl_physics::kLabStepOwner, error)) {
            return {SimulationStatus::BackendError,
                    error.empty() ? "RocketGPU step failed" : error};
        }
        const rl_physics::StateSnapshot after = simulation_->getState();
        if (after.tick != expected_tick + 1) {
            return {SimulationStatus::BackendError,
                    "RocketGPU step returned an unexpected tick"};
        }
        rebuildView(after);
        out->tick = after.tick;
        out->state_hash = state_hash();
        out->view = view_;
        if (out->state_hash.empty()) {
            return {SimulationStatus::BackendError,
                    "RocketGPU native checkpoint digest failed"};
        }
        return {};
    }

    SimulationResult save_checkpoint(SimulationCheckpoint* out) const override {
        if (!out) {
            return {SimulationStatus::InvalidState,
                    "missing checkpoint output"};
        }
        if (!simulation_) {
            return {SimulationStatus::NotAvailable, "simulation is missing"};
        }
        rl_physics::Checkpoint native;
        std::string error;
        if (!simulation_->saveCheckpoint(native, error)) {
            return {SimulationStatus::BackendError,
                    error.empty() ? "saveCheckpoint failed" : error};
        }
        if (native.nativeState.empty()) {
            return {SimulationStatus::BackendError,
                    "saveCheckpoint returned no native bytes"};
        }
        out->identity = identity_;
        out->tick = native.tick;
        encodeCheckpoint(native, out);
        return {};
    }

    SimulationResult restore_checkpoint(
        const SimulationCheckpoint& checkpoint) override {
        if (!simulation_) {
            return {SimulationStatus::NotAvailable, "simulation is missing"};
        }
        if (checkpoint.identity != identity_) {
            return {SimulationStatus::InvalidState,
                    "checkpoint belongs to another simulation identity"};
        }
        rl_physics::Checkpoint native;
        std::string error;
        if (!decodeCheckpoint(checkpoint, simulation_->getBackendIdentity(),
                              &native, &error)) {
            return {SimulationStatus::InvalidState, error};
        }
        if (!simulation_->restoreCheckpoint(native, error)) {
            return {SimulationStatus::BackendError,
                    error.empty() ? "restoreCheckpoint failed" : error};
        }
        if (simulation_->getTick() != checkpoint.tick) {
            return {SimulationStatus::BackendError,
                    "restored session tick does not match checkpoint"};
        }
        rebuildView(simulation_->getState());
        return {};
    }

private:
    void rebuildView(const rl_physics::StateSnapshot& snapshot) {
        view_.tick = snapshot.tick;
        view_.cars.clear();
        view_.cars.reserve(snapshot.cars.size());
        for (const rl_physics::CarSnapshot& source : snapshot.cars) {
            CarView car;
            car.entity = "car" + std::to_string(source.carId);
            car.position = {source.position.x, source.position.y,
                            source.position.z};
            car.velocity = {source.velocity.x, source.velocity.y,
                            source.velocity.z};
            car.angular_velocity = {source.angularVelocity.x,
                                    source.angularVelocity.y,
                                    source.angularVelocity.z};
            car.orientation_xyzw = {source.orientation.x, source.orientation.y,
                                    source.orientation.z, source.orientation.w};
            const DVec3 fwd = rotateByQuat(source.orientation, {0.0, 1.0, 0.0});
            const DVec3 up = rotateByQuat(source.orientation, {0.0, 0.0, 1.0});
            car.forward = {fwd.x, fwd.y, fwd.z};
            car.up = {up.x, up.y, up.z};
            car.on_ground = source.onGround;
            for (int wheel = 0; wheel < 4; ++wheel)
                car.wheel_contacts[static_cast<size_t>(wheel)] =
                    source.wheelContact[wheel];
            car.boost = source.boost;
            car.dodge_available = source.dodgeAvailable;
            view_.cars.push_back(car);
        }
        view_.ball.entity = "ball";
        view_.ball.position = {snapshot.ball.position.x, snapshot.ball.position.y,
                               snapshot.ball.position.z};
        view_.ball.velocity = {snapshot.ball.velocity.x, snapshot.ball.velocity.y,
                               snapshot.ball.velocity.z};
        view_.ball.angular_velocity = {snapshot.ball.angularVelocity.x,
                                       snapshot.ball.angularVelocity.y,
                                       snapshot.ball.angularVelocity.z};
        view_.ball.orientation_xyzw = {
            snapshot.ball.orientation.x, snapshot.ball.orientation.y,
            snapshot.ball.orientation.z, snapshot.ball.orientation.w};
        view_.diagnostics = {};
        view_.diagnostics.capabilities.wheel_contacts = true;
        view_.diagnostics.capabilities.dodge_availability = true;
        view_.diagnostics.capabilities.contacts = false;
        view_.diagnostics.capabilities.collision_shapes = false;
        view_.diagnostics.capabilities.suspension = false;

        if (simulation_) {
            rl_physics::SimulationDiagnostics diagnostics;
            std::string error;
            if (simulation_->getDiagnostics(diagnostics, error)) {
                view_.diagnostics.capabilities.suspension =
                    diagnostics.capabilities.suspension;
                view_.diagnostics.capabilities.wheel_contacts =
                    diagnostics.capabilities.wheelContacts;
                for (const rl_physics::CarDiagnostics& source :
                     diagnostics.cars) {
                    for (CarView& car : view_.cars) {
                        if (car.entity != "car" + std::to_string(source.carId))
                            continue;
                        if (!diagnostics.capabilities.suspension)
                            continue;
                        for (int wheel = 0; wheel < 4; ++wheel) {
                            if (source.wheels[wheel].suspensionAvailable) {
                                car.suspension_compression[
                                    static_cast<size_t>(wheel)] =
                                    source.wheels[wheel].suspensionCompression;
                            }
                        }
                    }
                }
            }
        }
    }

    rl_physics::SimulationInitialState initial_;
    std::vector<uint8_t> nativeInitialState_;
    std::unique_ptr<rl_physics::Simulation> simulation_;
    std::string identity_;
    std::string label_;
    SimulationView view_;
};

class CountingVerifier final : public NumericalVerifier {
public:
    SimulationResult compare_tick(const ComparisonRequest& request,
                                  TickComparison* out) override {
        calls.push_back(request.tick);
        if (out) {
            *out = {};
            out->tick = request.tick;
        }
        return {};
    }
    std::vector<uint64_t> calls;
};

TickInputs productionInputs(uint64_t tick, uint64_t player) {
    TickInputs inputs;
    for (size_t p = 0; p < kPlayerCount; ++p) {
        PlayerControls& c = inputs.players[p];
        const uint64_t seed = tick + p * 13 + player * 101;
        c.throttle = 1.0f;
        c.steer = ((seed % 17) < 5) ? 0.35f : ((seed % 17) > 12 ? -0.35f : 0.0f);
        c.pitch = ((seed % 23) == 3) ? 0.5f : 0.0f;
        c.yaw = ((seed % 19) == 4) ? 0.25f : 0.0f;
        c.roll = ((seed % 29) == 5) ? -0.25f : 0.0f;
        c.jump = (seed % 31) < 2;
        c.boost = (seed % 11) < 3;
        c.handbrake = (seed % 37) == 1;
    }
    return inputs;
}

LabProject makeProject(uint64_t ticks) {
    LabProject project;
    project.recording_id = "production-solver-mechanics";
    project.segment_id = "spawn-fixture";
    project.recording_hash = "production-rocketgpu-session";
    project.recorded_ticks = ticks;
    Branch branch;
    branch.id = "b0";
    branch.fork_tick = 0;
    branch.comparable_through = ticks;
    branch.kind = BranchKind::Recorded;
    branch.inputs.reserve(ticks);
    for (uint64_t tick = 0; tick < ticks; ++tick)
        branch.inputs.push_back(productionInputs(tick, 0));
    project.branches.emplace(branch.id, std::move(branch));
    project.current_branch = "b0";
    return project;
}

std::unique_ptr<LabController> makeController(
    uint64_t ticks, CountingVerifier** verifierOut, std::string* error,
    LabProject* projectOverride = nullptr, uint64_t interval = 8) {
    auto session = createProductionRocketGpuSession(error);
    if (!session) return nullptr;
    auto verifier = std::make_unique<CountingVerifier>();
    if (verifierOut) *verifierOut = verifier.get();
    LabProject project = projectOverride ? *projectOverride : makeProject(ticks);
    return std::make_unique<LabController>(
        std::move(session), std::move(verifier), std::move(project), interval);
}

struct Checker {
    std::ostringstream report;
    bool allOk = true;
    int passed = 0;
    int failed = 0;
    void check(bool ok, const std::string& name, const std::string& detail = {}) {
        if (ok) {
            ++passed;
            report << "PASS " << name << "\n";
        } else {
            ++failed;
            allOk = false;
            report << "FAIL " << name;
            if (!detail.empty()) report << ": " << detail;
            report << "\n";
        }
    }
};

void test_real_rewind_and_speed(Checker& check) {
    CountingVerifier* verifier = nullptr;
    std::string error;
    auto lab = makeController(24, &verifier, &error);
    if (!lab) {
        check.check(false, "real: create RocketGPU session", error);
        return;
    }
    check.check(lab->backend_label().find("rocketgpu") != std::string::npos,
                "real: backend label identifies rocketgpu",
                lab->backend_label());
    StepStatus init = lab->initialize();
    check.check(init.ok(), "real: initialize production session",
                init.message);
    if (!init.ok()) return;
    std::vector<std::string> hashes(25);
    hashes[0] = lab->current_state() ? lab->current_state()->state_hash : "";
    check.check(!hashes[0].empty(), "real: owner native digest available at tick 0");
    const SimulationView* v0 = lab->current_view();
    const Vec3 p0 = v0 && !v0->cars.empty() ? v0->cars[0].position : Vec3{};
    for (uint64_t tick = 1; tick <= 16; ++tick) {
        StepStatus status = lab->step_one();
        if (!status.ok()) {
            check.check(false, "real: step production solver", status.message);
            return;
        }
        const StepResult* state = lab->state_at(tick);
        hashes[tick] = state ? state->state_hash : "";
    }
    const SimulationView* v16 = lab->current_view();
    const Vec3 p16 = v16 && !v16->cars.empty() ? v16->cars[0].position : Vec3{};
    const bool moved = p16.x != p0.x || p16.y != p0.y || p16.z != p0.z;
    check.check(hashes[16] != hashes[0] && moved,
                "real: production solver advances car state on real inputs");

    StepStatus seek = lab->seek(5);
    const StepResult* at5 = lab->state_at(5);
    check.check(seek.ok() && at5 && at5->state_hash == hashes[5],
                "real: seek restores native checkpoint and matches tick 5 digest");
    bool resimMatches = seek.ok();
    for (uint64_t tick = 6; tick <= 16 && resimMatches; ++tick) {
        StepStatus step = lab->step_one();
        const StepResult* state = lab->state_at(tick);
        if (!step.ok() || !state || state->state_hash != hashes[tick]) {
            resimMatches = false;
        }
    }
    check.check(resimMatches,
                "real: rewind then resimulate reproduces native state digests 6..16");

    StepStatus rewind = lab->rewind_one();
    const StepResult* at15 = lab->state_at(15);
    check.check(rewind.ok() && lab->tick() == 15 && at15 &&
                    at15->state_hash == hashes[15],
                "real: rewind-one restores the previous production tick");
    StepStatus back16 = lab->step_one();
    const StepResult* state16 = lab->state_at(16);
    check.check(back16.ok() && state16 && state16->state_hash == hashes[16],
                "real: single-tick step after rewind matches original tick 16");

    // Fresh-instance native checkpoint restore.
    std::string errorA;
    auto a = createProductionRocketGpuSession(&errorA);
    if (!a) {
        check.check(false, "real: fresh session A", errorA);
        return;
    }
    for (uint64_t tick = 0; tick < 10; ++tick) {
        StepResult ignored;
        if (!a->step(productionInputs(tick, 1), tick, &ignored).ok()) {
            check.check(false, "real: session A step", "step failed");
            return;
        }
    }
    SimulationCheckpoint checkpoint;
    SimulationResult saved = a->save_checkpoint(&checkpoint);
    check.check(saved.ok() && checkpoint.tick == 10 &&
                    checkpoint.identity == a->identity(),
                "real: save native checkpoint at tick 10");
    std::vector<std::string> reference(16);
    reference[10] = a->state_hash();
    for (uint64_t tick = 10; tick < 15; ++tick) {
        StepResult result;
        if (!a->step(productionInputs(tick, 1), tick, &result).ok()) {
            check.check(false, "real: session A continue", "step failed");
            return;
        }
        reference[tick + 1] = a->state_hash();
    }
    std::string errorB;
    auto b = createProductionRocketGpuSession(&errorB);
    if (!b) {
        check.check(false, "real: fresh session B", errorB);
        return;
    }
    SimulationResult restored = b->restore_checkpoint(checkpoint);
    bool freshMatches = restored.ok() && b->tick() == 10 &&
                        b->state_hash() == reference[10];
    for (uint64_t tick = 10; tick < 15 && freshMatches; ++tick) {
        StepResult result;
        if (!b->step(productionInputs(tick, 1), tick, &result).ok() ||
            b->state_hash() != reference[tick + 1]) {
            freshMatches = false;
        }
    }
    check.check(freshMatches,
                "real: fresh RocketGPU instance restored from native checkpoint matches ticks 10..15");

    // Playback speed must not change solver results.
    CountingVerifier* fastVerifier = nullptr;
    CountingVerifier* slowVerifier = nullptr;
    auto fast = makeController(16, &fastVerifier, &error);
    auto slow = makeController(16, &slowVerifier, &error);
    if (!fast || !slow || !fast->initialize().ok() || !slow->initialize().ok()) {
        check.check(false, "real: create speed test sessions", error);
        return;
    }
    fast->set_speed(10.0);
    slow->set_speed(0.01);
    fast->play();
    fast->advance(0.5, 64);
    slow->play();
    while (slow->tick() < 16)
        slow->advance(0.9, 1);
    bool speedMatches = fast->tick() == 16 && slow->tick() == 16;
    for (uint64_t tick = 1; tick <= 16 && speedMatches; ++tick) {
        const StepResult* s1 = fast->state_at(tick);
        const StepResult* s2 = slow->state_at(tick);
        if (!s1 || !s2 || s1->state_hash != s2->state_hash)
            speedMatches = false;
    }
    check.check(speedMatches,
                "real: 10x and 0.01x playback produce identical production state digests");
}

void test_real_takeover_and_reload(Checker& check) {
    CountingVerifier* verifier = nullptr;
    std::string error;
    auto lab = makeController(32, &verifier, &error);
    if (!lab) {
        check.check(false, "real takeover: create session", error);
        return;
    }
    if (!lab->initialize().ok()) {
        check.check(false, "real takeover: initialize");
        return;
    }
    // Record the untouched recorded future on an independent production
    // RocketGPU instance for comparison with the later live branch.
    CountingVerifier* referenceVerifier = nullptr;
    auto reference = makeController(32, &referenceVerifier, &error);
    if (!reference || !reference->initialize().ok()) {
        check.check(false, "real takeover: reference production session", error);
        return;
    }
    std::vector<std::string> recorded(33);
    recorded[0] = reference->current_state() ? reference->current_state()->state_hash : "";
    for (uint64_t tick = 1; tick <= 18; ++tick) {
        if (!reference->step_one().ok()) {
            check.check(false, "real takeover: reference recorded step");
            return;
        }
        recorded[tick] = reference->state_at(tick) ? reference->state_at(tick)->state_hash : "";
    }
    for (uint64_t tick = 1; tick <= 12; ++tick) {
        if (!lab->step_one().ok()) {
            check.check(false, "real takeover: recorded step");
            return;
        }
    }
    const size_t callsBefore = verifier->calls.size();
    StepStatus takeover = lab->take_control();
    check.check(takeover.ok() && lab->current_branch().kind == BranchKind::Live &&
                    lab->tick() == 12 && lab->state_at(12) &&
                    lab->state_at(12)->state_hash == recorded[12],
                "real takeover: preserves production native state at tick 12");
    for (uint64_t tick = 12; tick < 18; ++tick) {
        TickInputs live = productionInputs(tick + 500, 2);
        live.players[0].boost = true;
        live.players[0].throttle = 0.75f;
        if (!lab->queue_live_input(live).ok()) {
            check.check(false, "real takeover: queue live input");
            return;
        }
        StepStatus status = lab->step_one();
        if (!status.ok()) {
            check.check(false, "real takeover: live step", status.message);
            return;
        }
    }
    check.check(verifier->calls.size() == callsBefore,
                "real takeover: comparisons stop after the fork tick");
    std::vector<std::string> liveHashes(19);
    for (uint64_t tick = 12; tick <= 18; ++tick)
        liveHashes[tick] = lab->state_at(tick) ? lab->state_at(tick)->state_hash : "";
    check.check(liveHashes[14] != recorded[14],
                "real takeover: live inputs produce a different production trajectory");
    std::string json = serialize_project(lab->project());
    LabProject loadedProject;
    check.check(deserialize_project(json, &loadedProject, &error),
                "real takeover: project serialization", error);
    CountingVerifier* loadedVerifier = nullptr;
    auto loaded = makeController(32, &loadedVerifier, &error, &loadedProject, 8);
    if (!loaded || !loaded->initialize().ok()) {
        check.check(false, "real takeover: loaded production session", error);
        return;
    }
    StepStatus replay = loaded->seek(18);
    bool replayMatches = replay.ok() && loaded->tick() == 18;
    for (uint64_t tick = 12; tick <= 18 && replayMatches; ++tick) {
        const StepResult* state = loaded->state_at(tick);
        if (!state || state->state_hash != liveHashes[tick])
            replayMatches = false;
    }
    check.check(replayMatches,
                "real takeover: saved live branch replays bit-identically on a fresh RocketGPU instance");
    check.check(loadedVerifier->calls.size() <= 12,
                "real takeover: reloaded branch never compares after tick 12");
    StepStatus parent = loaded->select_branch("b0");
    if (parent.ok()) parent = loaded->seek(18);
    check.check(parent.ok() && loaded->state_at(18) &&
                    loaded->state_at(18)->state_hash == recorded[18],
                "real takeover: original recorded branch still replays unchanged");
}

} // namespace

std::unique_ptr<SimulationSession> createProductionRocketGpuSession(
    std::string* error) {
    auto session = std::make_unique<ProductionRocketGpuSession>(
        productionSpawnInitialState());
    if (!session->create(error)) return nullptr;
    return session;
}

std::unique_ptr<SimulationSession> createProductionRocketGpuSessionFromFullState(
    const std::vector<uint8_t>& nativeState, std::string* error) {
    auto session = std::make_unique<ProductionRocketGpuSession>(
        productionSpawnInitialState());
    if (!session->create(error)) return nullptr;
    if (nativeState.empty()) {
        if (error) *error = "native full state is empty";
        return nullptr;
    }
    if (!session->loadFullState(nativeState, error)) return nullptr;
    return session;
}

bool run_production_lab_selftest(std::string* out_report) {
    Checker check;
    check.report << "rl_lab_production_selftest: real RocketGPU production solver, no trace double\n";
    test_real_rewind_and_speed(check);
    test_real_takeover_and_reload(check);
    check.report << "SUMMARY passed=" << check.passed
                 << " failed=" << check.failed
                 << " result=" << (check.failed == 0 ? "PASS" : "FAIL")
                 << " backend=production-rocketgpu-session\n";
    if (out_report) *out_report = check.report.str();
    return check.failed == 0;
}

} // namespace rl_lab

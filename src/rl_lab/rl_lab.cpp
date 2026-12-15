// R-RL-LAB-01..13, R-RL-LAB-17..20: lab time, branches and checkpoint selection.
// No solver implementation lives here; every authoritative state change is
// performed by the Atlas-owned SimulationSession.

#include "rl_lab/rl_lab.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace rl_lab {
namespace {

StepStatus ok_status(uint64_t tick) {
    StepStatus out;
    out.status = SimulationStatus::Ok;
    out.tick = tick;
    return out;
}

StepStatus fail(SimulationStatus status, const std::string& message, uint64_t tick) {
    StepStatus out;
    out.status = status;
    out.message = message;
    out.tick = tick;
    return out;
}

StepStatus from_simulation(const SimulationResult& result, uint64_t tick,
                           const char* fallback) {
    if (result.ok()) {
        return ok_status(tick);
    }
    return fail(result.status, result.message.empty() ? std::string(fallback)
                                                     : result.message,
                tick);
}

} // namespace

LabController::LabController(std::unique_ptr<SimulationSession> session,
                             std::unique_ptr<NumericalVerifier> verifier,
                             LabProject project,
                             uint64_t automatic_checkpoint_interval)
    : session_(std::move(session)),
      verifier_(std::move(verifier)),
      project_(std::move(project)),
      automatic_checkpoint_interval_(
          automatic_checkpoint_interval == 0 ? 1 : automatic_checkpoint_interval) {}

LabController::~LabController() = default;

StepStatus LabController::initialize() {
    playing_ = false;
    auto_pause_armed_ = false;
    tick_accumulator_ = 0.0;
    tick_ = 0;
    initialized_ = false;
    session_branch_id_.clear();
    runtimes_.clear();

    if (!session_) {
        return fail(SimulationStatus::NotAvailable, "no simulation session", 0);
    }
    if (project_.branches.empty()) {
        return fail(SimulationStatus::InvalidState, "project has no input branch", 0);
    }
    auto current = project_.branches.find(project_.current_branch);
    if (current == project_.branches.end()) {
        return fail(SimulationStatus::InvalidState, "current branch is missing", 0);
    }

    SimulationResult reset = session_->reset_initial();
    if (!reset.ok()) {
        return from_simulation(reset, 0, "initial state restore failed");
    }

    SimulationCheckpoint checkpoint;
    SimulationResult saved = session_->save_checkpoint(&checkpoint);
    if (!saved.ok()) {
        return from_simulation(saved, 0, "initial checkpoint failed");
    }
    if (checkpoint.tick != 0) {
        return fail(SimulationStatus::BackendError,
                    "initial checkpoint reported a non-zero tick", 0);
    }
    if (checkpoint.identity != session_->identity()) {
        return fail(SimulationStatus::BackendError,
                    "initial checkpoint identity mismatch", 0);
    }
    initial_checkpoint_ = checkpoint;

    StepResult state0;
    state0.tick = 0;
    state0.state_hash = session_->state_hash();
    state0.view = session_->view();
    state0.view.tick = 0;
    cache_view(state0);

    if (verifier_) {
        const Branch& branch = project_.branches.at(project_.current_branch);
        ComparisonRequest request;
        request.branch_id = branch.id;
        request.tick = 0;
        request.input_tick = 0;
        request.comparable = true;
        request.actual = state0;
        TickComparison comparison;
        SimulationResult compared = verifier_->compare_tick(request, &comparison);
        if (compared.ok()) {
            comparison.tick = 0;
            runtime().comparisons[0] = comparison;
        }
    }

    runtime().checkpoints[0] =
        std::make_shared<const SimulationCheckpoint>(std::move(checkpoint));
    session_branch_id_ = project_.current_branch;
    initialized_ = true;
    return ok_status(0);
}

const Branch& LabController::current_branch() const {
    auto it = project_.branches.find(project_.current_branch);
    return it->second;
}

Branch& LabController::mutable_current_branch() {
    return project_.branches.at(project_.current_branch);
}

LabController::RuntimeBranch& LabController::runtime() {
    return runtimes_[project_.current_branch];
}

const LabController::RuntimeBranch& LabController::runtime() const {
    static const RuntimeBranch empty;
    auto it = runtimes_.find(project_.current_branch);
    return it == runtimes_.end() ? empty : it->second;
}

LabController::RuntimeBranch& LabController::runtime_for(const std::string& branch_id) {
    return runtimes_[branch_id];
}

const LabController::RuntimeBranch& LabController::runtime_for(
    const std::string& branch_id) const {
    static const RuntimeBranch empty;
    auto it = runtimes_.find(branch_id);
    return it == runtimes_.end() ? empty : it->second;
}

void LabController::set_auto_pause_enabled(bool enabled) {
    auto_pause_ = enabled;
    if (!enabled) {
        auto_pause_armed_ = false;
    }
}

void LabController::set_speed(double speed) {
    if (!std::isfinite(speed)) {
        speed_ = 1.0;
        return;
    }
    speed_ = std::max(kMinPlaybackSpeed, std::min(kMaxPlaybackSpeed, speed));
}

const StepResult* LabController::current_state() const {
    return state_at(tick_);
}

const StepResult* LabController::state_at(uint64_t tick) const {
    auto it = runtime().views.find(tick);
    return it == runtime().views.end() ? nullptr : it->second.get();
}

const SimulationView* LabController::current_view() const {
    const StepResult* state = current_state();
    return state ? &state->view : nullptr;
}

const std::string& LabController::backend_label() const {
    return session_->backend_label();
}

const std::string& LabController::session_identity() const {
    return session_->identity();
}

uint64_t LabController::max_reachable_tick() const {
    if (!initialized_) {
        return 0;
    }
    return current_branch().inputs.size();
}

StepStatus LabController::play() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (!current_branch().inputs.empty()) {
        // Inputs may be extended at the frontier by a live input queue; allow
        // playback there. A recorded branch at its end has nothing more to run.
    }
    if (!requires_live_input(current_branch().kind) &&
        tick_ >= max_reachable_tick()) {
        return fail(SimulationStatus::InvalidState,
                    "end of recorded inputs", tick_);
    }
    playing_ = true;
    tick_accumulator_ = 0.0;
    auto_pause_armed_ = true;
    return ok_status(tick_);
}

StepStatus LabController::pause() {
    playing_ = false;
    auto_pause_armed_ = false;
    return ok_status(tick_);
}

StepStatus LabController::advance(double seconds, size_t max_steps) {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (!playing_) {
        return ok_status(tick_);
    }
    if (!(seconds > 0.0) || !std::isfinite(seconds)) {
        return ok_status(tick_);
    }
    tick_accumulator_ += seconds * static_cast<double>(kPhysicsHz) * speed_;
    size_t stepped = 0;
    StepStatus last = ok_status(tick_);
    while (tick_accumulator_ >= 1.0 && stepped < max_steps) {
        if (!requires_live_input(current_branch().kind) &&
            tick_ >= max_reachable_tick()) {
            playing_ = false;
            auto_pause_armed_ = false;
            tick_accumulator_ = 0.0;
            break;
        }
        bool auto_paused = false;
        bool diverged = false;
        last = simulate_one(true, &auto_paused, &diverged);
        last.auto_paused = auto_paused;
        last.diverged = diverged;
        if (!last.ok()) {
            playing_ = false;
            auto_pause_armed_ = false;
            last.auto_paused = true;
            return last;
        }
        tick_accumulator_ -= 1.0;
        ++stepped;
        if (auto_paused) {
            break;
        }
    }
    // Do not build an unbounded wall-clock backlog when a frame stalls. This
    // affects only when ticks are requested, never their results.
    if (tick_accumulator_ > 1.0) {
        tick_accumulator_ = 1.0;
    }
    return last;
}

StepStatus LabController::step_one() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    pause();
    bool auto_paused = false;
    bool diverged = false;
    StepStatus status = simulate_one(false, &auto_paused, &diverged);
    status.diverged = diverged;
    return status;
}

StepStatus LabController::rewind_one() {
    if (!initialized_ || tick_ == 0) {
        return fail(SimulationStatus::InvalidState, "already at tick 0", tick_);
    }
    return seek(tick_ - 1);
}

StepStatus LabController::seek(uint64_t target_tick) {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    pause();
    return seek_internal(target_tick, false);
}

StepStatus LabController::restart() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    pause();
    return seek_internal(0, false);
}

void LabController::cache_view(const StepResult& result) {
    runtime().views[result.tick] =
        std::make_shared<const StepResult>(result);
}

void LabController::cache_checkpoint(const SimulationCheckpoint& checkpoint) {
    runtime().checkpoints[checkpoint.tick] =
        std::make_shared<const SimulationCheckpoint>(checkpoint);
}

void LabController::copy_runtime_prefix(const std::string& from,
                                        const std::string& to,
                                        uint64_t through_tick) {
    if (from == to) {
        return;
    }
    const RuntimeBranch& source = runtime_for(from);
    RuntimeBranch& target = runtime_for(to);
    for (const auto& entry : source.views) {
        if (entry.first <= through_tick) {
            target.views[entry.first] = entry.second;
        }
    }
    for (const auto& entry : source.checkpoints) {
        if (entry.first <= through_tick) {
            target.checkpoints[entry.first] = entry.second;
        }
    }
    for (const auto& entry : source.comparisons) {
        if (entry.first <= through_tick) {
            target.comparisons[entry.first] = entry.second;
        }
    }
}

std::string LabController::next_branch_id() {
    return "b" + std::to_string(project_.next_branch_number++);
}

StepStatus LabController::simulate_one(bool from_playback, bool* auto_paused,
                                       bool* diverged) {
    if (auto_paused) *auto_paused = false;
    if (diverged) *diverged = false;

    Branch& branch = mutable_current_branch();
    if (!requires_live_input(branch.kind) && tick_ >= branch.inputs.size()) {
        return fail(SimulationStatus::InvalidState,
                    "no recorded input for this tick", tick_);
    }
    if (branch.kind == BranchKind::Live && tick_ > branch.inputs.size()) {
        return fail(SimulationStatus::InvalidState,
                    "live branch has a gap before this tick", tick_);
    }

    TickInputs input;
    bool appended_live = false;
    if (tick_ < branch.inputs.size()) {
        input = branch.inputs[tick_];
    } else {
        RuntimeBranch& live = runtime();
        if (live.pending_live.empty()) {
            return fail(SimulationStatus::NeedInput,
                        "waiting for live input", tick_);
        }
        input = live.pending_live.front();
        live.pending_live.pop_front();
        branch.inputs.push_back(input);
        appended_live = true;
    }

    const uint64_t input_tick = tick_;
    StepResult result;
    SimulationResult step =
        session_->step(input, input_tick, &result);
    if (!step.ok()) {
        // The session contract says a failed step leaves state unchanged. Put
        // an appended live frame back so accepted input is not lost.
        if (appended_live) {
            branch.inputs.pop_back();
            runtime().pending_live.push_front(input);
        }
        return from_simulation(step, input_tick, "simulation step failed");
    }
    if (result.tick != input_tick + 1) {
        return fail(SimulationStatus::BackendError,
                    "simulation returned an unexpected tick", tick_);
    }

    tick_ = result.tick;
    session_branch_id_ = branch.id;
    result.view.tick = result.tick;
    cache_view(result);

    if (verifier_ && tick_ <= branch.comparable_through) {
        ComparisonRequest request;
        request.branch_id = branch.id;
        request.tick = tick_;
        request.input_tick = input_tick;
        request.comparable = true;
        request.input = input;
        request.actual = result;
        TickComparison comparison;
        SimulationResult compared = verifier_->compare_tick(request, &comparison);
        if (compared.ok()) {
            comparison.tick = tick_;
            runtime().comparisons[tick_] = comparison;
            if (comparison.diverged()) {
                if (diverged) *diverged = true;
                if (from_playback && auto_pause_ && auto_pause_armed_) {
                    playing_ = false;
                    auto_pause_armed_ = false;
                    if (auto_paused) *auto_paused = true;
                }
            }
        } else {
            last_error_ = compared.message;
        }
    }

    if (tick_ % automatic_checkpoint_interval_ == 0 ||
        branch.saved_checkpoints.count(tick_) != 0) {
        SimulationCheckpoint checkpoint;
        SimulationResult saved = session_->save_checkpoint(&checkpoint);
        if (saved.ok()) {
            cache_checkpoint(checkpoint);
        } else {
            last_error_ = saved.message;
        }
    }
    return ok_status(tick_);
}

StepStatus LabController::seek_internal(uint64_t target_tick,
                                        bool /*allow_input_mutation*/) {
    const Branch& branch = current_branch();
    const uint64_t max_tick = branch.inputs.size();
    if (target_tick > max_tick) {
        return fail(SimulationStatus::InvalidState,
                    "target tick is beyond the available input sequence",
                    target_tick);
    }
    if (target_tick == tick_ && session_branch_id_ == branch.id) {
        return ok_status(tick_);
    }

    const RuntimeBranch& rt = runtime();
    const SimulationCheckpoint* chosen = nullptr;
    uint64_t chosen_tick = 0;
    for (const auto& entry : rt.checkpoints) {
        if (entry.first <= target_tick && entry.second &&
            (!chosen || entry.first > chosen_tick)) {
            chosen = entry.second.get();
            chosen_tick = entry.first;
        }
    }
    if (initial_checkpoint_.tick <= target_tick &&
        (!chosen || initial_checkpoint_.tick > chosen_tick)) {
        chosen = &initial_checkpoint_;
        chosen_tick = initial_checkpoint_.tick;
    }
    if (!chosen) {
        return fail(SimulationStatus::InvalidState,
                    "no checkpoint is available to seek from", tick_);
    }

    SimulationResult restored = session_->restore_checkpoint(*chosen);
    if (!restored.ok()) {
        return from_simulation(restored, chosen->tick, "checkpoint restore failed");
    }
    tick_ = chosen->tick;
    session_branch_id_ = branch.id;

    if (runtime().views.find(tick_) == runtime().views.end()) {
        StepResult restored_view;
        restored_view.tick = tick_;
        restored_view.state_hash = session_->state_hash();
        restored_view.view = session_->view();
        restored_view.view.tick = tick_;
        cache_view(restored_view);
    }

    while (tick_ < target_tick) {
        bool auto_paused = false;
        bool diverged = false;
        StepStatus status = simulate_one(false, &auto_paused, &diverged);
        if (!status.ok()) {
            return status;
        }
    }

    // Make the landing tick cheap to leave and return to. This is derived
    // cache, not an authored checkpoint bookmark.
    if (runtime().checkpoints.find(tick_) == runtime().checkpoints.end()) {
        SimulationCheckpoint checkpoint;
        SimulationResult saved = session_->save_checkpoint(&checkpoint);
        if (saved.ok()) {
            cache_checkpoint(checkpoint);
        }
    }
    StepStatus out = ok_status(tick_);
    const TickComparison* cmp = comparison_at(tick_);
    out.diverged = cmp && cmp->diverged();
    return out;
}

StepStatus LabController::save_checkpoint() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    pause();
    SimulationCheckpoint checkpoint;
    SimulationResult saved = session_->save_checkpoint(&checkpoint);
    if (!saved.ok()) {
        return from_simulation(saved, tick_, "checkpoint save failed");
    }
    if (checkpoint.tick != tick_) {
        return fail(SimulationStatus::BackendError,
                    "checkpoint tick does not match the lab tick", tick_);
    }
    cache_checkpoint(checkpoint);
    mutable_current_branch().saved_checkpoints.insert(tick_);
    return ok_status(tick_);
}

StepStatus LabController::restore_saved_checkpoint(uint64_t checkpoint_tick) {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (current_branch().saved_checkpoints.count(checkpoint_tick) == 0) {
        return fail(SimulationStatus::InvalidState,
                    "no saved checkpoint at this tick", tick_);
    }
    pause();
    return seek_internal(checkpoint_tick, false);
}

std::vector<uint64_t> LabController::cached_checkpoint_ticks() const {
    std::vector<uint64_t> ticks;
    if (!initialized_) {
        return ticks;
    }
    for (const auto& entry : runtime().checkpoints) {
        ticks.push_back(entry.first);
    }
    return ticks;
}

StepStatus LabController::take_control() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (current_branch().kind == BranchKind::Live) {
        return ok_status(tick_);
    }
    pause();
    const Branch parent = current_branch();

    // Capture the exact native state at the fork tick before switching input
    // ownership. The session itself continues without a reset.
    SimulationCheckpoint fork_checkpoint;
    SimulationResult saved = session_->save_checkpoint(&fork_checkpoint);
    if (!saved.ok()) {
        return from_simulation(saved, tick_, "takeover checkpoint failed");
    }
    if (fork_checkpoint.tick != tick_) {
        return fail(SimulationStatus::BackendError,
                    "takeover checkpoint tick mismatch", tick_);
    }
    cache_checkpoint(fork_checkpoint);

    Branch child;
    child.id = next_branch_id();
    child.parent_id = parent.id;
    child.fork_tick = tick_;
    child.comparable_through = std::min(parent.comparable_through, tick_);
    child.kind = BranchKind::Live;
    const uint64_t prefix = std::min<uint64_t>(tick_, parent.inputs.size());
    child.inputs.assign(parent.inputs.begin(), parent.inputs.begin() + prefix);
    for (uint64_t checkpoint : parent.saved_checkpoints) {
        if (checkpoint <= tick_) {
            child.saved_checkpoints.insert(checkpoint);
        }
    }

    const std::string child_id = child.id;
    project_.branches.emplace(child_id, std::move(child));
    copy_runtime_prefix(parent.id, child_id, tick_);
    project_.undo_stack.push_back(parent.id);
    project_.redo_stack.clear();
    project_.current_branch = child_id;
    // State through the fork tick is identical, so the live session continues.
    session_branch_id_ = child_id;
    return ok_status(tick_);
}

StepStatus LabController::queue_live_input(const TickInputs& input) {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (!requires_live_input(current_branch().kind)) {
        return fail(SimulationStatus::InvalidState,
                    "current branch is not accepting live input", tick_);
    }
    runtime().pending_live.push_back(input);
    return ok_status(tick_);
}

size_t LabController::pending_live_inputs() const {
    if (!initialized_) {
        return 0;
    }
    auto it = runtimes_.find(project_.current_branch);
    return it == runtimes_.end() ? 0 : it->second.pending_live.size();
}

StepStatus LabController::apply_edits(
    const std::vector<std::pair<uint64_t, TickInputs>>& edits) {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (edits.empty()) {
        return fail(SimulationStatus::InvalidState, "no input edits supplied", tick_);
    }
    pause();
    const Branch parent = current_branch();
    uint64_t fork_tick = std::numeric_limits<uint64_t>::max();
    for (const auto& edit : edits) {
        if (edit.first >= parent.inputs.size()) {
            return fail(SimulationStatus::InvalidState,
                        "cannot edit an input that does not exist", edit.first);
        }
        fork_tick = std::min(fork_tick, edit.first);
    }

    Branch child;
    child.id = next_branch_id();
    child.parent_id = parent.id;
    child.fork_tick = fork_tick;
    child.comparable_through = std::min(parent.comparable_through, fork_tick);
    child.kind = BranchKind::Edited;
    child.inputs = parent.inputs;
    for (uint64_t checkpoint : parent.saved_checkpoints) {
        if (checkpoint <= fork_tick) {
            child.saved_checkpoints.insert(checkpoint);
        }
    }
    for (const auto& edit : edits) {
        child.inputs[edit.first] = edit.second;
    }

    const std::string child_id = child.id;
    project_.branches.emplace(child_id, std::move(child));
    copy_runtime_prefix(parent.id, child_id, fork_tick);
    project_.undo_stack.push_back(parent.id);
    project_.redo_stack.clear();
    project_.current_branch = child_id;
    // The session belongs to the old branch's state at the current tick. Force
    // a deterministic restore/resim to the fork tick on the new branch.
    session_branch_id_.clear();
    return seek_internal(fork_tick, false);
}

StepStatus LabController::edit_player_controls(uint64_t tick, size_t player,
                                               const PlayerControls& controls) {
    if (player >= kPlayerCount) {
        return fail(SimulationStatus::InvalidState, "player index out of range", tick_);
    }
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    const Branch& branch = current_branch();
    if (tick >= branch.inputs.size()) {
        return fail(SimulationStatus::InvalidState,
                    "cannot edit an input that does not exist", tick);
    }
    TickInputs inputs = branch.inputs[tick];
    inputs.players[player] = controls;
    return apply_edits({{tick, inputs}});
}

StepStatus LabController::edit_tick(uint64_t tick, const TickInputs& inputs) {
    return apply_edits({{tick, inputs}});
}

StepStatus LabController::paste_inputs(uint64_t target_tick,
                                       const std::vector<TickInputs>& frames) {
    if (frames.empty()) {
        return fail(SimulationStatus::InvalidState, "clipboard is empty", tick_);
    }
    std::vector<std::pair<uint64_t, TickInputs>> edits;
    edits.reserve(frames.size());
    for (size_t i = 0; i < frames.size(); ++i) {
        edits.emplace_back(target_tick + static_cast<uint64_t>(i), frames[i]);
    }
    return apply_edits(edits);
}

std::vector<TickInputs> LabController::copy_inputs(uint64_t start_tick,
                                                   uint64_t count) const {
    std::vector<TickInputs> out;
    if (!initialized_) {
        return out;
    }
    const Branch& branch = current_branch();
    if (start_tick >= branch.inputs.size()) {
        return out;
    }
    const uint64_t end = std::min<uint64_t>(branch.inputs.size(), start_tick + count);
    out.assign(branch.inputs.begin() + static_cast<std::ptrdiff_t>(start_tick),
               branch.inputs.begin() + static_cast<std::ptrdiff_t>(end));
    return out;
}

StepStatus LabController::undo() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (project_.undo_stack.empty()) {
        return fail(SimulationStatus::InvalidState, "nothing to undo", tick_);
    }
    pause();
    const std::string from = project_.current_branch;
    const std::string to = project_.undo_stack.back();
    project_.undo_stack.pop_back();
    project_.redo_stack.push_back(from);
    project_.current_branch = to;
    session_branch_id_.clear();
    const uint64_t target = std::min(tick_, max_reachable_tick());
    return seek_internal(target, false);
}

StepStatus LabController::redo() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (project_.redo_stack.empty()) {
        return fail(SimulationStatus::InvalidState, "nothing to redo", tick_);
    }
    pause();
    const std::string from = project_.current_branch;
    const std::string to = project_.redo_stack.back();
    project_.redo_stack.pop_back();
    project_.undo_stack.push_back(from);
    project_.current_branch = to;
    session_branch_id_.clear();
    const uint64_t target = std::min(tick_, max_reachable_tick());
    return seek_internal(target, false);
}

StepStatus LabController::select_branch(const std::string& branch_id) {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    if (project_.branches.find(branch_id) == project_.branches.end()) {
        return fail(SimulationStatus::InvalidState, "unknown branch", tick_);
    }
    if (branch_id == project_.current_branch) {
        return ok_status(tick_);
    }
    pause();
    project_.current_branch = branch_id;
    session_branch_id_.clear();
    const uint64_t target = std::min(tick_, max_reachable_tick());
    return seek_internal(target, false);
}

std::vector<DivergenceRef> LabController::divergences() const {
    std::vector<DivergenceRef> out;
    if (!initialized_) {
        return out;
    }
    const Branch& branch = current_branch();
    for (const auto& entry : runtime().comparisons) {
        if (entry.first <= branch.comparable_through &&
            entry.second.diverged()) {
            out.push_back({entry.first, &entry.second});
        }
    }
    return out;
}

const TickComparison* LabController::comparison_at(uint64_t state_tick) const {
    if (!initialized_) {
        return nullptr;
    }
    auto it = runtime().comparisons.find(state_tick);
    return it == runtime().comparisons.end() ? nullptr : &it->second;
}

StepStatus LabController::seek_next_divergence() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    for (const DivergenceRef& ref : divergences()) {
        if (ref.tick > tick_) {
            pause();
            return seek_internal(ref.tick, false);
        }
    }
    return fail(SimulationStatus::InvalidState, "no later divergence", tick_);
}

StepStatus LabController::seek_previous_divergence() {
    if (!initialized_) {
        return fail(SimulationStatus::InvalidState, "lab is not initialized", tick_);
    }
    const std::vector<DivergenceRef> refs = divergences();
    for (auto it = refs.rbegin(); it != refs.rend(); ++it) {
        if (it->tick < tick_) {
            pause();
            return seek_internal(it->tick, false);
        }
    }
    return fail(SimulationStatus::InvalidState, "no earlier divergence", tick_);
}

} // namespace rl_lab

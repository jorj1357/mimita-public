// R-RL-LAB-13: authored Lab project serialization (data only, no native state).
// Kept separate from rl_lab.cpp so project-format edits do not recompile the
// time/branch controller or any physics/UI translation unit.

#include "rl_lab/rl_lab.h"

#include <algorithm>
#include <exception>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

namespace rl_lab {
namespace {

nlohmann::json serialize_inputs(const TickInputs& inputs) {
    nlohmann::json players = nlohmann::json::array();
    for (const PlayerControls& controls : inputs.players) {
        nlohmann::json item;
        item["throttle"] = controls.throttle;
        item["steer"] = controls.steer;
        item["pitch"] = controls.pitch;
        item["yaw"] = controls.yaw;
        item["roll"] = controls.roll;
        item["jump"] = controls.jump;
        item["boost"] = controls.boost;
        item["handbrake"] = controls.handbrake;
        players.push_back(std::move(item));
    }
    return players;
}

bool deserialize_inputs(const nlohmann::json& json, TickInputs* out) {
    if (!json.is_array() || json.size() != kPlayerCount) {
        return false;
    }
    for (size_t i = 0; i < kPlayerCount; ++i) {
        const nlohmann::json& item = json[i];
        if (!item.is_object()) {
            return false;
        }
        PlayerControls& controls = out->players[i];
        try {
            controls.throttle = item.value("throttle", 0.0f);
            controls.steer = item.value("steer", 0.0f);
            controls.pitch = item.value("pitch", 0.0f);
            controls.yaw = item.value("yaw", 0.0f);
            controls.roll = item.value("roll", 0.0f);
            controls.jump = item.value("jump", false);
            controls.boost = item.value("boost", false);
            controls.handbrake = item.value("handbrake", false);
        } catch (const std::exception&) {
            return false;
        }
    }
    return true;
}

const char* kind_name(BranchKind kind) {
    switch (kind) {
        case BranchKind::Recorded: return "recorded";
        case BranchKind::Edited: return "edited";
        case BranchKind::Live: return "live";
    }
    return "recorded";
}

bool parse_kind(const std::string& name, BranchKind* out) {
    if (name == "recorded") {
        *out = BranchKind::Recorded;
        return true;
    }
    if (name == "edited") {
        *out = BranchKind::Edited;
        return true;
    }
    if (name == "live") {
        *out = BranchKind::Live;
        return true;
    }
    return false;
}

} // namespace

std::string serialize_project(const LabProject& project) {
    nlohmann::json root;
    root["schema_version"] = 1;
    root["recording_id"] = project.recording_id;
    root["segment_id"] = project.segment_id;
    root["recording_hash"] = project.recording_hash;
    root["recorded_ticks"] = project.recorded_ticks;
    root["current_branch"] = project.current_branch;
    root["next_branch_number"] = project.next_branch_number;
    root["undo_stack"] = project.undo_stack;
    root["redo_stack"] = project.redo_stack;

    nlohmann::json branches = nlohmann::json::array();
    for (const auto& entry : project.branches) {
        const Branch& branch = entry.second;
        nlohmann::json item;
        item["id"] = branch.id;
        item["parent_id"] = branch.parent_id;
        item["fork_tick"] = branch.fork_tick;
        item["comparable_through"] = branch.comparable_through;
        item["kind"] = kind_name(branch.kind);
        nlohmann::json inputs = nlohmann::json::array();
        for (const TickInputs& frame : branch.inputs) {
            inputs.push_back(serialize_inputs(frame));
        }
        item["inputs"] = std::move(inputs);
        item["saved_checkpoints"] =
            std::vector<uint64_t>(branch.saved_checkpoints.begin(),
                                  branch.saved_checkpoints.end());
        branches.push_back(std::move(item));
    }
    root["branches"] = std::move(branches);
    return root.dump(2);
}

bool deserialize_project(const std::string& json, LabProject* out, std::string* error) {
    auto set_error = [&](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    try {
        nlohmann::json root = nlohmann::json::parse(json);
        if (!root.is_object() || root.value("schema_version", 0) != 1) {
            return set_error("unsupported project schema_version");
        }
        LabProject project;
        project.recording_id = root.value("recording_id", std::string());
        project.segment_id = root.value("segment_id", std::string());
        project.recording_hash = root.value("recording_hash", std::string());
        project.recorded_ticks = root.value("recorded_ticks", uint64_t{0});
        project.current_branch = root.value("current_branch", std::string());
        project.next_branch_number = root.value("next_branch_number", uint64_t{1});
        project.undo_stack = root.value("undo_stack", std::vector<std::string>());
        project.redo_stack = root.value("redo_stack", std::vector<std::string>());

        if (!root.contains("branches") || !root["branches"].is_array()) {
            return set_error("project has no branches array");
        }
        for (const nlohmann::json& item : root["branches"]) {
            if (!item.is_object()) {
                return set_error("branch entry is not an object");
            }
            Branch branch;
            branch.id = item.value("id", std::string());
            if (branch.id.empty() || project.branches.count(branch.id) != 0) {
                return set_error("branch id is missing or duplicated");
            }
            branch.parent_id = item.value("parent_id", std::string());
            branch.fork_tick = item.value("fork_tick", uint64_t{0});
            branch.comparable_through =
                item.value("comparable_through", uint64_t{0});
            if (!parse_kind(item.value("kind", std::string()), &branch.kind)) {
                return set_error("unknown branch kind");
            }
            if (!item.contains("inputs") || !item["inputs"].is_array()) {
                return set_error("branch inputs are missing");
            }
            branch.inputs.reserve(item["inputs"].size());
            for (const nlohmann::json& frame : item["inputs"]) {
                TickInputs inputs;
                if (!deserialize_inputs(frame, &inputs)) {
                    return set_error("invalid input frame");
                }
                branch.inputs.push_back(inputs);
            }
            if (branch.kind != BranchKind::Live &&
                branch.inputs.size() > project.recorded_ticks) {
                return set_error("branch has more inputs than the recording");
            }
            branch.comparable_through =
                std::min(branch.comparable_through,
                         static_cast<uint64_t>(branch.inputs.size()));
            project.branches.emplace(branch.id, std::move(branch));
        }
        for (const nlohmann::json& item : root["branches"]) {
            const std::string id = item.value("id", std::string());
            Branch& branch = project.branches.at(id);
            if (item.contains("saved_checkpoints")) {
                for (uint64_t checkpoint :
                     item["saved_checkpoints"].get<std::vector<uint64_t>>()) {
                    if (checkpoint <= branch.inputs.size()) {
                        branch.saved_checkpoints.insert(checkpoint);
                    }
                }
            }
            if (!branch.parent_id.empty() &&
                project.branches.count(branch.parent_id) == 0) {
                return set_error("branch parent is missing");
            }
        }
        if (project.branches.count(project.current_branch) == 0) {
            return set_error("current branch is missing");
        }
        for (const std::string& id : project.undo_stack) {
            if (project.branches.count(id) == 0) {
                return set_error("undo stack references a missing branch");
            }
        }
        for (const std::string& id : project.redo_stack) {
            if (project.branches.count(id) == 0) {
                return set_error("redo stack references a missing branch");
            }
        }
        *out = std::move(project);
        return true;
    } catch (const std::exception& ex) {
        return set_error(std::string("project parse error: ") + ex.what());
    }
}

} // namespace rl_lab

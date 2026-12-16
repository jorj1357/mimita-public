#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

struct Camera;

namespace WorldLabels {

// Reuses the existing reliable LuauSnapshotPacket transport with a third
// presentation-only kind. The server remains the sole authority for label
// definitions; clients only resolve attachment/position and render them.
constexpr uint8_t kSnapshotKind = 3;

// Server-side Luau capability entry point. Returns false and sets error on
// malformed input, leaving the previous registry unchanged.
bool setServerLabels(const nlohmann::json& labels, uint32_t tick,
                     std::string* error);
int serverLabelCount();
bool currentServerSnapshot(std::string& jsonOut, uint64_t& revision);
bool takeServerSnapshotIfChanged(std::string& jsonOut, uint64_t& revision);

// Client-side snapshot application. Presentation only; never grants control
// or mutates gameplay state.
void applyClientSnapshot(const nlohmann::json& payload, uint64_t revision,
                         uint32_t tick);
void clearClientLabels(const char* reason);
int clientLabelCount();

// Resolve attached entities, project their world anchors, draw readable
// outlined labels through the existing UI text batch and emit structured
// per-label render evidence for the actual submission. Reuses the same
// DebugVis::projectToScreen + uiDrawText path as player-nameplates.cpp.
void renderWorldLabels(const Camera& camera, uint32_t localPlayerId,
                       uint32_t localVehicleId, uint32_t tick);

} // namespace WorldLabels

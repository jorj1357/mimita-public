#include "gui/hud/world-labels.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <mutex>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "camera.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "gui/ui-system.h"
#include "vehicles/vehicle-system.h"

namespace WorldLabels {
namespace {

using Json = nlohmann::json;

struct LabelSpec
{
    std::string id;
    std::string entityKind = "vehicle";
    uint32_t entityId = 0;
    uint32_t chassisNetworkId = 0;
    std::string text;
    std::string tag;
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    glm::vec4 outlineColor{0.0f, 0.0f, 0.0f, 1.0f};
    bool outline = true;
    bool visible = true;
    float heightM = 1.85f;
    float nearScale = 0.34f;
    float farScale = 0.40f;
    float nearDistanceM = 12.0f;
    float farDistanceM = 95.0f;
    float maxDistanceM = 260.0f;
    float fadeStartDistanceM = 190.0f;
    float fadeEndDistanceM = 260.0f;
    float minAlpha = 0.85f;
    uint32_t hideForActorId = 0;
    bool hideLocalVehicle = true;

    // Client runtime evidence state. Never serialized.
    bool missingLogged = false;
    bool renderLogged = false;
    bool cullLogged = false;
    std::string lastCullReason;
    int lastRenderLogTick = -10000;
    std::string lastLogText;
    glm::vec4 lastLogColor{0.0f};
    uint32_t lastLogEntity = 0;
    glm::vec3 lastLogWorld{0.0f};
    glm::vec2 lastLogScreen{0.0f};
};

std::mutex gMutex;
std::vector<LabelSpec> gServerLabels;
std::string gServerSnapshot = "{\"schema_version\":1,\"labels\":[]}";
uint64_t gServerRevision = 0;
bool gServerConfigured = false;
bool gServerDirty = false;

std::vector<LabelSpec> gClientLabels;
uint64_t gClientRevision = 0;

float clampf(float value, float lo, float hi)
{
    return std::clamp(value, lo, hi);
}

float numberOr(const Json& object, const char* key, float fallback)
{
    if (!object.is_object())
        return fallback;
    auto it = object.find(key);
    if (it == object.end() || !it->is_number())
        return fallback;
    return it->get<float>();
}

uint32_t uintOr(const Json& object, const char* key, uint32_t fallback = 0)
{
    if (!object.is_object())
        return fallback;
    auto it = object.find(key);
    if (it == object.end())
        return fallback;
    if (it->is_number_unsigned())
        return it->get<uint32_t>();
    if (it->is_number_integer()) {
        const long long value = it->get<long long>();
        return value > 0 ? static_cast<uint32_t>(value) : 0u;
    }
    if (it->is_number_float()) {
        const double value = it->get<double>();
        return value > 0.0 ? static_cast<uint32_t>(value) : 0u;
    }
    return fallback;
}

bool boolOr(const Json& object, const char* key, bool fallback)
{
    if (!object.is_object())
        return fallback;
    auto it = object.find(key);
    if (it == object.end())
        return fallback;
    if (it->is_boolean())
        return it->get<bool>();
    if (it->is_number())
        return it->get<double>() != 0.0;
    return fallback;
}

std::string stringOr(const Json& object, const char* key, const std::string& fallback)
{
    if (!object.is_object())
        return fallback;
    auto it = object.find(key);
    if (it == object.end() || !it->is_string())
        return fallback;
    return it->get<std::string>();
}

glm::vec4 colorOr(const Json& object, const char* key, glm::vec4 fallback)
{
    auto it = object.is_object() ? object.find(key) : object.end();
    if (it == object.end())
        return fallback;
    if (it->is_array()) {
        if (it->size() >= 3) {
            const float r = clampf((*it)[0].is_number() ? (*it)[0].get<float>() : fallback.r, 0.0f, 1.0f);
            const float g = clampf((*it)[1].is_number() ? (*it)[1].get<float>() : fallback.g, 0.0f, 1.0f);
            const float b = clampf((*it)[2].is_number() ? (*it)[2].get<float>() : fallback.b, 0.0f, 1.0f);
            const float a = it->size() >= 4 && (*it)[3].is_number()
                ? clampf((*it)[3].get<float>(), 0.0f, 1.0f) : fallback.a;
            return glm::vec4(r, g, b, a);
        }
        return fallback;
    }
    if (it->is_object()) {
        return glm::vec4(
            clampf(numberOr(*it, "r", fallback.r), 0.0f, 1.0f),
            clampf(numberOr(*it, "g", fallback.g), 0.0f, 1.0f),
            clampf(numberOr(*it, "b", fallback.b), 0.0f, 1.0f),
            clampf(numberOr(*it, "a", fallback.a), 0.0f, 1.0f));
    }
    return fallback;
}

Json colorJson(const glm::vec4& color)
{
    return Json::array({color.r, color.g, color.b, color.a});
}

bool parseLabels(const Json& input, std::vector<LabelSpec>& out,
                 std::vector<std::string>* errors)
{
    const Json* list = nullptr;
    if (input.is_array()) {
        list = &input;
    } else if (input.is_object()) {
        auto it = input.find("labels");
        if (it != input.end() && it->is_array())
            list = &(*it);
    }
    if (!list) {
        if (errors) errors->push_back("labels must be an array or {labels=array}");
        return false;
    }
    if (list->size() > 64) {
        if (errors) errors->push_back("at most 64 world labels are allowed");
        return false;
    }
    std::unordered_set<std::string> ids;
    out.clear();
    out.reserve(list->size());
    for (size_t i = 0; i < list->size(); ++i) {
        const Json& entry = (*list)[i];
        if (!entry.is_object()) {
            if (errors) errors->push_back("label " + std::to_string(i) + " is not an object");
            return false;
        }
        LabelSpec spec;
        spec.id = stringOr(entry, "id", "");
        if (spec.id.empty() || spec.id.size() > 96) {
            if (errors) errors->push_back("label " + std::to_string(i) + " needs a non-empty id (<=96 bytes)");
            return false;
        }
        if (!ids.insert(spec.id).second) {
            if (errors) errors->push_back("duplicate label id " + spec.id);
            return false;
        }
        spec.entityKind = stringOr(entry, "entity_kind", "vehicle");
        spec.entityId = uintOr(entry, "entity_id", 0u);
        spec.chassisNetworkId = uintOr(entry, "chassis_network_id", 0u);
        if (spec.entityKind != "vehicle") {
            if (errors) errors->push_back("label " + spec.id + " has unsupported entity_kind");
            return false;
        }
        if (spec.entityId == 0 && spec.chassisNetworkId == 0) {
            if (errors) errors->push_back("label " + spec.id + " needs entity_id or chassis_network_id");
            return false;
        }
        spec.text = stringOr(entry, "text", "");
        if (spec.text.empty() || spec.text.size() > 64) {
            if (errors) errors->push_back("label " + spec.id + " needs text (1..64 bytes)");
            return false;
        }
        spec.tag = stringOr(entry, "tag", "").substr(0, 32);
        spec.color = colorOr(entry, "color", spec.color);
        spec.outlineColor = colorOr(entry, "outline_color", spec.outlineColor);
        spec.outline = boolOr(entry, "outline", true);
        spec.visible = boolOr(entry, "visible", true);
        spec.heightM = clampf(numberOr(entry, "height_m", spec.heightM), 0.0f, 12.0f);
        spec.nearScale = clampf(numberOr(entry, "font_scale_near", spec.nearScale), 0.08f, 1.5f);
        spec.farScale = clampf(numberOr(entry, "font_scale_far", spec.farScale), 0.08f, 1.5f);
        spec.nearDistanceM = clampf(numberOr(entry, "near_distance_m", spec.nearDistanceM), 0.0f, 500.0f);
        spec.farDistanceM = std::max(spec.nearDistanceM + 0.1f,
            clampf(numberOr(entry, "far_distance_m", spec.farDistanceM), 0.1f, 600.0f));
        spec.maxDistanceM = clampf(numberOr(entry, "max_distance_m", spec.maxDistanceM), 1.0f, 1000.0f);
        spec.fadeStartDistanceM = clampf(numberOr(entry, "fade_start_distance_m", spec.fadeStartDistanceM),
                                         0.0f, spec.maxDistanceM);
        spec.fadeEndDistanceM = std::max(spec.fadeStartDistanceM,
            clampf(numberOr(entry, "fade_end_distance_m", spec.fadeEndDistanceM),
                   spec.fadeStartDistanceM, spec.maxDistanceM));
        spec.minAlpha = clampf(numberOr(entry, "min_alpha", spec.minAlpha), 0.0f, 1.0f);
        spec.hideForActorId = uintOr(entry, "hide_for_actor_id", 0u);
        spec.hideLocalVehicle = boolOr(entry, "hide_local_vehicle", true);
        out.push_back(std::move(spec));
    }
    return true;
}

Json specJson(const LabelSpec& spec)
{
    return Json{
        {"id", spec.id},
        {"entity_kind", spec.entityKind},
        {"entity_id", spec.entityId},
        {"chassis_network_id", spec.chassisNetworkId},
        {"text", spec.text},
        {"tag", spec.tag},
        {"color", colorJson(spec.color)},
        {"outline", spec.outline},
        {"outline_color", colorJson(spec.outlineColor)},
        {"visible", spec.visible},
        {"height_m", spec.heightM},
        {"font_scale_near", spec.nearScale},
        {"font_scale_far", spec.farScale},
        {"near_distance_m", spec.nearDistanceM},
        {"far_distance_m", spec.farDistanceM},
        {"max_distance_m", spec.maxDistanceM},
        {"fade_start_distance_m", spec.fadeStartDistanceM},
        {"fade_end_distance_m", spec.fadeEndDistanceM},
        {"min_alpha", spec.minAlpha},
        {"hide_for_actor_id", spec.hideForActorId},
        {"hide_local_vehicle", spec.hideLocalVehicle},
    };
}

Json snapshotJson(const std::vector<LabelSpec>& labels)
{
    Json out;
    out["schema_version"] = 1;
    out["labels"] = Json::array();
    for (const LabelSpec& label : labels)
        out["labels"].push_back(specJson(label));
    return out;
}

const VehicleState* resolveVehicle(const LabelSpec& spec)
{
    VehicleSystem& vehicles = VehicleSystem::instance();
    const VehicleState* vehicle = spec.entityId != 0 ? vehicles.find(spec.entityId) : nullptr;
    if (vehicle && (spec.chassisNetworkId == 0 || vehicle->chassisNetworkId == spec.chassisNetworkId))
        return vehicle;
    if (spec.chassisNetworkId != 0) {
        for (const VehicleState& candidate : vehicles.vehicles()) {
            if (candidate.chassisNetworkId == spec.chassisNetworkId)
                return &candidate;
        }
    }
    if (!vehicle && spec.entityId != 0)
        return vehicles.find(spec.entityId);
    return vehicle;
}

void emitEvent(const char* name, const std::string& correlation,
               const std::string& reason, uint32_t tick, const Json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important, name, correlation,
        reason, tick, fields, __FILE__, __LINE__, __FUNCTION__);
}

void emitCull(LabelSpec& label, const char* reason, uint32_t tick,
              uint32_t localPlayerId, const glm::vec3* world)
{
    if (label.cullLogged && label.lastCullReason == reason)
        return;
    label.cullLogged = true;
    label.lastCullReason = reason;
    Json fields{
        {"label_id", label.id},
        {"entity_kind", label.entityKind},
        {"entity_id", label.entityId},
        {"chassis_network_id", label.chassisNetworkId},
        {"text", label.text},
        {"tag", label.tag},
        {"reason", reason},
        {"local_player_id", localPlayerId},
    };
    if (world) {
        fields["world_x"] = world->x;
        fields["world_y"] = world->y;
        fields["world_z"] = world->z;
    }
    emitEvent("world.label.cull", label.id, "world-space label not rendered",
              tick, fields);
}

void emitRemoved(LabelSpec& label, const char* reason, uint32_t tick)
{
    if (label.missingLogged && std::string(reason) == "entity_missing")
        return;
    label.missingLogged = true;
    emitEvent("world.label.removed", label.id,
              "world-space label attachment removed", tick,
              Json{{"label_id", label.id},
                   {"entity_kind", label.entityKind},
                   {"entity_id", label.entityId},
                   {"chassis_network_id", label.chassisNetworkId},
                   {"text", label.text},
                   {"tag", label.tag},
                   {"reason", reason}});
}

} // namespace

bool setServerLabels(const Json& input, uint32_t tick, std::string* error)
{
    std::vector<LabelSpec> parsed;
    std::vector<std::string> errors;
    if (!parseLabels(input, parsed, &errors)) {
        if (error) *error = errors.empty() ? "invalid world labels" : errors.front();
        emitEvent("world.labels.rejected", "world-labels",
                  "Lua world label configuration rejected", tick,
                  Json{{"reason", error ? *error : "invalid world labels"}});
        return false;
    }
    const Json canonical = snapshotJson(parsed);
    const std::string text = canonical.dump();
    bool changed = false;
    uint64_t revision = 0;
    size_t count = 0;
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        changed = !gServerConfigured || text != gServerSnapshot;
        if (changed) {
            gServerLabels = std::move(parsed);
            gServerSnapshot = text;
            gServerConfigured = true;
            gServerDirty = true;
            gServerRevision += 1;
            revision = gServerRevision;
            count = gServerLabels.size();
            for (const LabelSpec& label : gServerLabels)
                ids.push_back(label.id);
        }
    }
    if (changed) {
        emitEvent("world.labels.registry_updated", "world-labels",
                  "Lua published generic world-space label definitions", tick,
                  Json{{"count", count}, {"revision", revision},
                       {"label_ids", ids}});
    }
    return true;
}

int serverLabelCount()
{
    std::lock_guard<std::mutex> lock(gMutex);
    return static_cast<int>(gServerLabels.size());
}

bool currentServerSnapshot(std::string& jsonOut, uint64_t& revision)
{
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gServerConfigured)
        return false;
    jsonOut = gServerSnapshot;
    revision = gServerRevision;
    return true;
}

bool takeServerSnapshotIfChanged(std::string& jsonOut, uint64_t& revision)
{
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gServerConfigured || !gServerDirty)
        return false;
    jsonOut = gServerSnapshot;
    revision = gServerRevision;
    gServerDirty = false;
    return true;
}

void applyClientSnapshot(const Json& payload, uint64_t revision, uint32_t tick)
{
    std::vector<LabelSpec> parsed;
    std::vector<std::string> errors;
    if (!parseLabels(payload, parsed, &errors)) {
        emitEvent("world.labels.rejected", "client",
                  "client rejected world label snapshot", tick,
                  Json{{"revision", revision},
                       {"reason", errors.empty() ? "invalid world labels" : errors.front()}});
        return;
    }
    std::vector<LabelSpec> removed;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        for (const LabelSpec& previous : gClientLabels) {
            const bool stillPresent = std::any_of(
                parsed.begin(), parsed.end(),
                [&](const LabelSpec& candidate) { return candidate.id == previous.id; });
            if (!stillPresent)
                removed.push_back(previous);
        }
        gClientLabels = std::move(parsed);
        gClientRevision = revision;
    }
    for (LabelSpec& label : removed)
        emitRemoved(label, "snapshot_removed", tick);
    emitEvent("world.labels.received", "client",
              "client applied generic world-space label snapshot", tick,
              Json{{"revision", revision},
                   {"count", clientLabelCount()},
                   {"removed", removed.size()}});
}

void clearClientLabels(const char* reason)
{
    std::vector<LabelSpec> removed;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        removed.swap(gClientLabels);
        gClientRevision = 0;
    }
    for (LabelSpec& label : removed)
        emitRemoved(label, reason ? reason : "cleared", 70777u);
}

int clientLabelCount()
{
    std::lock_guard<std::mutex> lock(gMutex);
    return static_cast<int>(gClientLabels.size());
}

void renderWorldLabels(const Camera& camera, uint32_t localPlayerId,
                       uint32_t localVehicleId, uint32_t tick)
{
    if (gClientLabels.empty())
        return;
    struct Candidate
    {
        LabelSpec* label = nullptr;
        const VehicleState* vehicle = nullptr;
        glm::vec3 anchor{0.0f};
        float anchorScreenX = 0.0f;
        float anchorScreenY = 0.0f;
        float drawX = 0.0f;
        float drawY = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
        float fontScale = 0.34f;
        float alpha = 1.0f;
        glm::vec4 color{1.0f};
    };
    thread_local std::vector<Candidate> candidates;
    candidates.clear();
    const auto frameStart = std::chrono::steady_clock::now();
    uint32_t renderedThisFrame = 0;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        for (LabelSpec& label : gClientLabels) {
            if (!label.visible) {
                emitCull(label, "disabled", tick, localPlayerId, nullptr);
                continue;
            }
            const VehicleState* vehicle = resolveVehicle(label);
            if (!vehicle) {
                emitRemoved(label, "entity_missing", tick);
                continue;
            }
            label.missingLogged = false;
            const bool hiddenForLocalActor =
                label.hideForActorId != 0 && label.hideForActorId == localPlayerId;
            const bool hiddenForLocalVehicle =
                label.hideLocalVehicle && localVehicleId != 0 &&
                vehicle->id == localVehicleId;
            if (hiddenForLocalActor || hiddenForLocalVehicle) {
                emitCull(label, "local_player", tick, localPlayerId, nullptr);
                continue;
            }
            const glm::vec3 anchor = vehicle->origin + glm::vec3(0.0f, 0.0f, label.heightM);
            const float distance = glm::length(camera.pos - anchor);
            if (distance > label.maxDistanceM) {
                emitCull(label, "too_far", tick, localPlayerId, &anchor);
                continue;
            }
            const float scaleT = clampf(
                (distance - label.nearDistanceM) /
                    std::max(0.1f, label.farDistanceM - label.nearDistanceM),
                0.0f, 1.0f);
            const float fontScale = label.nearScale + (label.farScale - label.nearScale) * scaleT;
            float alpha = 1.0f;
            if (label.fadeEndDistanceM > label.fadeStartDistanceM &&
                distance > label.fadeStartDistanceM) {
                const float fadeT = clampf(
                    (distance - label.fadeStartDistanceM) /
                        (label.fadeEndDistanceM - label.fadeStartDistanceM),
                    0.0f, 1.0f);
                alpha = 1.0f + (label.minAlpha - 1.0f) * fadeT;
            }
            float screenX = 0.0f;
            float screenY = 0.0f;
            if (!DebugVis::projectToScreen(camera, anchor, screenX, screenY)) {
                emitCull(label, "offscreen", tick, localPlayerId, &anchor);
                continue;
            }
            const float width = uiMeasureText(label.text.c_str(), fontScale);
            glm::vec4 mainColor = label.color;
            mainColor.a = clampf(mainColor.a * alpha, 0.0f, 1.0f);
            Candidate candidate;
            candidate.label = &label;
            candidate.vehicle = vehicle;
            candidate.anchor = anchor;
            candidate.anchorScreenX = screenX;
            candidate.anchorScreenY = screenY;
            candidate.drawX = screenX - width * 0.5f;
            candidate.drawY = screenY;
            candidate.width = width;
            candidate.height = std::max(10.0f, 46.0f * fontScale);
            candidate.fontScale = fontScale;
            candidate.alpha = alpha;
            candidate.color = mainColor;
            candidates.push_back(candidate);
        }
        // Stable visual ordering plus bounded vertical de-overlap so distant
        // clusters (kickoff rows, opponents across the arena) remain readable
        // instead of painting multiple nametags on top of each other.
        std::sort(candidates.begin(), candidates.end(),
                  [](const Candidate& a, const Candidate& b) {
                      // Strict weak ordering (no epsilon comparisons): std::sort
                      // must never receive a fuzzy comparator.
                      if (a.anchorScreenY != b.anchorScreenY)
                          return a.anchorScreenY < b.anchorScreenY;
                      if (a.anchorScreenX != b.anchorScreenX)
                          return a.anchorScreenX < b.anchorScreenX;
                      return a.label->id < b.label->id;
                  });
        const float screenHeight = std::max(1.0f, uiScreenH());
        const float verticalGap = 3.0f;
        for (size_t i = 0; i < candidates.size(); ++i) {
            Candidate& current = candidates[i];
            const auto overlaps = [&](float top) {
                const float left = current.drawX - 3.0f;
                const float right = current.drawX + current.width + 3.0f;
                for (size_t j = 0; j < i; ++j) {
                    const Candidate& placed = candidates[j];
                    const float otherLeft = placed.drawX - 3.0f;
                    const float otherRight = placed.drawX + placed.width + 3.0f;
                    if (right <= otherLeft || left >= otherRight)
                        continue;
                    const float bottom = top + current.height + 1.5f;
                    const float otherBottom = placed.drawY + placed.height + 1.5f;
                    if (bottom + verticalGap > placed.drawY &&
                        top < otherBottom + verticalGap)
                        return true;
                }
                return false;
            };
            float drawY = current.anchorScreenY;
            bool found = false;
            for (int step = 0; step <= 8; ++step) {
                const float candidateY = current.anchorScreenY - step * (current.height + verticalGap);
                if (candidateY >= 6.0f && !overlaps(candidateY)) {
                    drawY = candidateY;
                    found = true;
                    break;
                }
            }
            if (!found) {
                for (int step = 1; step <= 8; ++step) {
                    const float candidateY = current.anchorScreenY + step * (current.height + verticalGap);
                    if (candidateY + current.height <= screenHeight - 6.0f &&
                        !overlaps(candidateY)) {
                        drawY = candidateY;
                        found = true;
                        break;
                    }
                }
            }
            current.drawY = clampf(drawY, 6.0f, std::max(6.0f, screenHeight - current.height - 6.0f));
        }
        for (Candidate& candidate : candidates) {
            LabelSpec& label = *candidate.label;
            const VehicleState& vehicle = *candidate.vehicle;
            const float x = candidate.drawX;
            const float y = candidate.drawY;
            int submissions = 1;
            if (label.outline) {
                glm::vec4 outline = label.outlineColor;
                outline.a = clampf(outline.a * candidate.alpha, 0.0f, 1.0f);
                const float o = std::max(1.5f, 2.0f * (candidate.fontScale / 0.34f));
                static constexpr float offsets[8][2] = {
                    {-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f},
                    {-0.7f, -0.7f}, {0.7f, -0.7f}, {-0.7f, 0.7f}, {0.7f, 0.7f},
                };
                for (const auto& offset : offsets) {
                    uiDrawText(label.text.c_str(), x + offset[0] * o, y + offset[1] * o,
                               candidate.fontScale, outline);
                    ++submissions;
                }
            }
            uiDrawText(label.text.c_str(), x, y, candidate.fontScale, candidate.color);
            ++renderedThisFrame;

            const float deoverlapDy = candidate.drawY - candidate.anchorScreenY;
            const float zDelta = std::fabs(candidate.anchor.z - label.lastLogWorld.z);
            const float screenMove = glm::length(
                glm::vec2(candidate.anchorScreenX, candidate.drawY) - label.lastLogScreen);
            const bool urgentMove = zDelta > 0.5f || screenMove > 120.0f;
            const bool changed = !label.renderLogged || label.lastLogText != label.text ||
                glm::length(candidate.color - label.lastLogColor) > 0.01f ||
                label.lastLogEntity != vehicle.id;
            if (changed || urgentMove ||
                tick >= static_cast<uint32_t>(label.lastRenderLogTick + 15)) {
                label.renderLogged = true;
                label.cullLogged = false;
                label.lastCullReason.clear();
                label.lastRenderLogTick = static_cast<int>(tick);
                label.lastLogText = label.text;
                label.lastLogColor = candidate.color;
                label.lastLogEntity = vehicle.id;
                label.lastLogWorld = candidate.anchor;
                label.lastLogScreen = glm::vec2(candidate.anchorScreenX, candidate.drawY);
                emitEvent("world.label.render", label.id,
                          "world-space label submitted to UI text batch", tick,
                          Json{
                              {"label_id", label.id},
                              {"entity_kind", label.entityKind},
                              {"entity_id", vehicle.id},
                              {"chassis_network_id", vehicle.chassisNetworkId},
                              {"text", label.text},
                              {"tag", label.tag},
                              {"color_r", candidate.color.r},
                              {"color_g", candidate.color.g},
                              {"color_b", candidate.color.b},
                              {"color_a", candidate.color.a},
                              {"outline", label.outline},
                              {"outline_r", label.outlineColor.r},
                              {"outline_g", label.outlineColor.g},
                              {"outline_b", label.outlineColor.b},
                              {"outline_a", label.outlineColor.a},
                              {"world_x", candidate.anchor.x},
                              {"world_y", candidate.anchor.y},
                              {"world_z", candidate.anchor.z},
                              {"vehicle_world_z", vehicle.origin.z},
                              {"screen_x", candidate.anchorScreenX},
                              {"screen_y", candidate.drawY},
                              {"anchor_screen_y", candidate.anchorScreenY},
                              {"deoverlap_dy", deoverlapDy},
                              {"distance_m", glm::length(camera.pos - candidate.anchor)},
                              {"font_scale", candidate.fontScale},
                              {"alpha", candidate.alpha},
                              {"hide_for_actor_id", label.hideForActorId},
                              {"rendered", true},
                              {"projected", true},
                              {"text_submissions", submissions},
                              {"local_player_id", localPlayerId},
                          });
            }
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - frameStart).count();
    static uint32_t sWindowFrames = 0;
    static uint32_t sWindowRendered = 0;
    static double sWindowTotalUs = 0.0;
    static double sWindowMaxUs = 0.0;
    static uint32_t sLastWindowTick = 0;
    sWindowFrames += 1;
    sWindowRendered += renderedThisFrame;
    sWindowTotalUs += static_cast<double>(elapsed);
    sWindowMaxUs = std::max(sWindowMaxUs, static_cast<double>(elapsed));
    if (sWindowFrames >= 60 || (sLastWindowTick != 0 && tick >= sLastWindowTick + 60)) {
        emitEvent("world.labels.render_window", "client",
                  "bounded world-label render cost window", tick,
                  Json{{"frames", sWindowFrames},
                       {"configured", clientLabelCount()},
                       {"labels_rendered", sWindowRendered},
                       {"avg_render_us", sWindowTotalUs / std::max<uint32_t>(1, sWindowFrames)},
                       {"max_render_us", sWindowMaxUs},
                       {"revision", gClientRevision}});
        sWindowFrames = 0;
        sWindowRendered = 0;
        sWindowTotalUs = 0.0;
        sWindowMaxUs = 0.0;
        sLastWindowTick = tick;
    }
}

} // namespace WorldLabels

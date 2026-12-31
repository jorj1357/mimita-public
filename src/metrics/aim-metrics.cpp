// 2026-12-28
/* purpose
 * Implements fixed-tick aim smoothness metrics, gap/exclusion accounting,
 * private-by-default feedback share/revoke and bounded load window events.
 * See src/metrics/aim-metrics.h for the ownership contract.
 */
#include "metrics/aim-metrics.h"

#include "debug/structured-log.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <thread>

namespace MimitaAimMetrics {

namespace {

void emitEvent(const char* eventName, const std::string& correlation,
               std::uint32_t tick, const nlohmann::json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important, eventName,
        correlation, "", tick, fields, __FILE__, __LINE__, __FUNCTION__);
}

bool finiteNumber(double value)
{
    return std::isfinite(value);
}

nlohmann::json summaryJson(const WindowSummary& s)
{
    return nlohmann::json{
        {"window", s.windowId},
        {"player", s.playerId},
        {"start_tick", s.startTick},
        {"end_tick", s.endTick},
        {"samples", s.samples},
        {"gaps", s.gaps},
        {"invalid_samples", s.invalidSamples},
        {"punch_excluded", s.punchExcluded},
        {"switch_excluded", s.switchExcluded},
        {"sample_ticks", s.sampleTicks},
        {"sample_rate_hz", s.sampleRateHz},
        {"angular_units", s.unit},
        {"angular_velocity_avg_deg_s", s.angularVelocityAvgDegPerSec},
        {"angular_velocity_max_deg_s", s.angularVelocityMaxDegPerSec},
        {"angular_velocity_change_avg_deg_s2", s.angularChangeAvgDegPerSec2},
        {"angular_velocity_change_max_deg_s2", s.angularChangeMaxDegPerSec2},
        {"smoothness", s.smoothness},
        {"accuracy", s.accuracy},
        {"tracking", s.trackingPct},
        {"damage", s.damageDealt},
        {"acquisition_ms", s.acquisitionMs},
        {"reacquisition_ms", s.reacquisitionMs},
    };
}

bool containsRecipient(const std::vector<std::uint32_t>& recipients,
                       std::uint32_t playerId)
{
    return std::find(recipients.begin(), recipients.end(), playerId) !=
           recipients.end();
}

} // namespace

AimMetricsSystem& AimMetricsSystem::instance()
{
    static AimMetricsSystem system;
    return system;
}

void AimMetricsSystem::configure(const Config& cfg)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_config = cfg;
    m_config.sampleTicks = std::clamp(m_config.sampleTicks, 1, 30);
    m_config.windowTicks = std::clamp(m_config.windowTicks, 10, 7200);
    m_config.gapTicks = std::clamp(m_config.gapTicks, 1, 600);
    m_config.punchExclusionTicks =
        std::clamp(m_config.punchExclusionTicks, 0, 120);
    m_config.targetSwitchExclusionTicks =
        std::clamp(m_config.targetSwitchExclusionTicks, 0, 120);
    m_config.maxPlayers = std::clamp(m_config.maxPlayers, 1, 256);
}

bool AimMetricsSystem::configureFromJson(const nlohmann::json& spec,
                                         std::string* error)
{
    if (!spec.is_object())
    {
        if (error) *error = "spec must be an object";
        return false;
    }
    Config cfg;
    auto readInt = [&](const char* key, int fallback, int lo, int hi,
                       int* out) -> bool {
        if (!spec.contains(key) || spec[key].is_null()) { *out = fallback; return true; }
        if (!spec[key].is_number())
        {
            if (error) *error = std::string(key) + " must be a number";
            return false;
        }
        const double raw = spec[key].get<double>();
        if (!finiteNumber(raw) || raw < lo || raw > hi)
        {
            if (error) *error = std::string(key) + " out of range";
            return false;
        }
        *out = static_cast<int>(std::lround(raw));
        return true;
    };
    if (!readInt("sample_ticks", cfg.sampleTicks, 1, 30, &cfg.sampleTicks) ||
        !readInt("window_ticks", cfg.windowTicks, 10, 7200, &cfg.windowTicks) ||
        !readInt("gap_ticks", cfg.gapTicks, 1, 600, &cfg.gapTicks) ||
        !readInt("punch_exclusion_ticks", cfg.punchExclusionTicks, 0, 120,
                 &cfg.punchExclusionTicks) ||
        !readInt("target_switch_exclusion_ticks",
                 cfg.targetSwitchExclusionTicks, 0, 120,
                 &cfg.targetSwitchExclusionTicks) ||
        !readInt("max_players", cfg.maxPlayers, 1, 256, &cfg.maxPlayers))
        return false;
    if (spec.contains("include_raw_samples") &&
        !spec["include_raw_samples"].is_null())
    {
        if (!spec["include_raw_samples"].is_boolean())
        {
            if (error) *error = "include_raw_samples must be boolean";
            return false;
        }
        cfg.includeRawSamples = spec["include_raw_samples"].get<bool>();
    }
    configure(cfg);
    return true;
}

void AimMetricsSystem::reset()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_players.clear();
    m_feedback.clear();
    m_nextWindowId = 1;
    m_loadEnabled = false;
    m_tickSamples.clear();
    m_loadWindowTicks = 0;
    m_loadTotalTicks = 0;
    m_loadWindowErrors = 0;
    m_loadWindowDropped = 0;
    m_load = LoadContext{};
}

void AimMetricsSystem::removePlayer(std::uint32_t playerId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_players.erase(playerId);
}

double AimMetricsSystem::wrapDegrees(double value)
{
    while (value > 180.0) value -= 360.0;
    while (value < -180.0) value += 360.0;
    return value;
}

double AimMetricsSystem::angularDistanceDeg(float yawA, float pitchA,
                                            float yawB, float pitchB)
{
    const double dyaw = wrapDegrees(static_cast<double>(yawB) - yawA);
    const double dpitch = static_cast<double>(pitchB) - pitchA;
    return std::sqrt(dyaw * dyaw + dpitch * dpitch);
}

void AimMetricsSystem::resetWindowLocked(PlayerState& state, std::uint32_t tick)
{
    state.windowStartTick = tick;
    state.windowEndTick = tick;
    state.samples = 0;
    state.gaps = 0;
    state.invalidSamples = 0;
    state.punchExcluded = 0;
    state.switchExcluded = 0;
    state.angularSamples = 0;
    state.sumAngularVelocity = 0.0;
    state.maxAngularVelocity = 0.0;
    state.changeSamples = 0;
    state.sumAngularChange = 0.0;
    state.maxAngularChange = 0.0;
    state.rawSamples = nlohmann::json::array();
}

void AimMetricsSystem::emitInvalidLocked(std::uint32_t playerId,
                                         std::uint32_t tick,
                                         const std::string& reason,
                                         std::uint32_t gapTicks)
{
    emitEvent("luau.metrics.invalid", "player-" + std::to_string(playerId),
              tick,
              nlohmann::json{{"player", playerId},
                             {"tick", tick},
                             {"reason", reason},
                             {"gap_ticks", gapTicks},
                             {"sample_ticks", m_config.sampleTicks}});
}

bool AimMetricsSystem::ingestView(const ViewSample& sample)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return ingestViewLocked(sample);
}

bool AimMetricsSystem::ingestViewLocked(const ViewSample& sample)
{
    if (sample.playerId == 0)
        return false;
    if (m_players.size() >= static_cast<std::size_t>(m_config.maxPlayers) &&
        m_players.find(sample.playerId) == m_players.end())
        return false;
    PlayerState& state = m_players[sample.playerId];
    if (!state.initialized)
    {
        state.initialized = true;
        state.windowStartTick = sample.tick;
        resetWindowLocked(state, sample.tick);
        state.lastSampleTick = sample.tick;
    }

    const std::uint32_t deltaTicks =
        sample.tick >= state.lastSampleTick
            ? sample.tick - state.lastSampleTick
            : 0;
    const std::uint32_t spacing =
        static_cast<std::uint32_t>(std::max(1, m_config.sampleTicks));
    if (state.samples > 0 && deltaTicks > spacing)
    {
        const std::uint32_t missed =
            (deltaTicks + spacing - 1) / spacing - 1;
        if (missed > 0)
        {
            state.gaps += missed;
            emitInvalidLocked(sample.playerId, sample.tick, "sample_gap",
                              deltaTicks);
            state.hasPreviousValid = false;
            state.hasLastAngularVelocity = false;
        }
    }
    state.lastSampleTick = sample.tick;
    state.samples += 1;
    state.windowEndTick = sample.tick;

    const bool punchActive = sample.tick <= state.punchUntilTick;
    const bool switchActive = sample.tick <= state.switchUntilTick;
    if (!sample.valid)
    {
        state.invalidSamples += 1;
        state.gaps += 1;
        state.hasPreviousValid = false;
        state.hasLastAngularVelocity = false;
        emitInvalidLocked(sample.playerId, sample.tick,
                          sample.invalidReason.empty() ? "invalid_view"
                                                       : sample.invalidReason,
                          deltaTicks);
    }
    else if (punchActive)
    {
        state.punchExcluded += 1;
        state.hasPreviousValid = false;
        state.hasLastAngularVelocity = false;
    }
    else if (switchActive)
    {
        state.switchExcluded += 1;
        state.hasPreviousValid = false;
        state.hasLastAngularVelocity = false;
    }
    else
    {
        const double dtSeconds =
            std::max(1, static_cast<int>(deltaTicks)) / 60.0;
        if (state.hasPreviousValid && deltaTicks > 0)
        {
            const double angle = angularDistanceDeg(
                state.lastYawDeg, state.lastPitchDeg,
                sample.yawDeg, sample.pitchDeg);
            const double angularVelocity = angle / dtSeconds;
            state.angularSamples += 1;
            state.sumAngularVelocity += angularVelocity;
            state.maxAngularVelocity =
                std::max(state.maxAngularVelocity, angularVelocity);
            if (state.hasLastAngularVelocity)
            {
                const double change =
                    std::abs(angularVelocity - state.lastAngularVelocityDegPerSec) /
                    dtSeconds;
                state.changeSamples += 1;
                state.sumAngularChange += change;
                state.maxAngularChange = std::max(state.maxAngularChange, change);
            }
            state.lastAngularVelocityDegPerSec = angularVelocity;
            state.hasLastAngularVelocity = true;
        }
        state.lastYawDeg = sample.yawDeg;
        state.lastPitchDeg = sample.pitchDeg;
        state.hasPreviousValid = true;
        state.lastValidTick = sample.tick;
        if (m_config.includeRawSamples &&
            state.rawSamples.size() < 2048)
        {
            state.rawSamples.push_back(
                nlohmann::json{{"tick", sample.tick},
                               {"yaw_deg", sample.yawDeg},
                               {"pitch_deg", sample.pitchDeg},
                               {"forward", {sample.forwardX, sample.forwardY,
                                            sample.forwardZ}}});
        }
    }

    if (sample.tick >= state.windowStartTick +
                           static_cast<std::uint32_t>(m_config.windowTicks))
    {
        emitWindowLocked(sample.playerId, state);
        resetWindowLocked(state, sample.tick);
        return true;
    }
    return false;
}

void AimMetricsSystem::emitWindowLocked(std::uint32_t playerId,
                                        PlayerState& state)
{
    WindowSummary summary;
    summary.windowId = m_nextWindowId++;
    summary.playerId = playerId;
    summary.startTick = state.windowStartTick;
    summary.endTick = state.windowEndTick;
    summary.samples = state.samples;
    summary.gaps = state.gaps;
    summary.invalidSamples = state.invalidSamples;
    summary.punchExcluded = state.punchExcluded;
    summary.switchExcluded = state.switchExcluded;
    summary.sampleTicks = std::max(1, m_config.sampleTicks);
    summary.sampleRateHz =
        static_cast<int>(std::lround(60.0 / summary.sampleTicks));
    summary.angularVelocityAvgDegPerSec =
        state.angularSamples > 0
            ? state.sumAngularVelocity / state.angularSamples
            : 0.0;
    summary.angularVelocityMaxDegPerSec = state.maxAngularVelocity;
    summary.angularChangeAvgDegPerSec2 =
        state.changeSamples > 0 ? state.sumAngularChange / state.changeSamples
                                : 0.0;
    summary.angularChangeMaxDegPerSec2 = state.maxAngularChange;
    // 0 change in angular velocity => smoothness 1.0; 180 deg/s^2 mean change
    // => 0.5; large jitter approaches 0. Documented with the window event.
    summary.smoothness = std::clamp(
        1.0 / (1.0 + summary.angularChangeAvgDegPerSec2 / 180.0), 0.0, 1.0);
    if (state.hasStats)
    {
        summary.accuracy = state.stats.accuracy;
        summary.trackingPct = state.stats.trackingPct;
        summary.damageDealt = state.stats.damageDealt;
        summary.acquisitionMs = state.stats.acquisitionMs;
        summary.reacquisitionMs = state.stats.reacquisitionMs;
    }

    nlohmann::json fields = summaryJson(summary);
    fields["window_id"] = summary.windowId;
    fields["smoothness_formula"] = "1/(1+angular_velocity_change_avg_deg_s2/180)";
    emitEvent("luau.metrics.window", "player-" + std::to_string(playerId),
              summary.endTick, fields);

    FeedbackRecord record;
    record.windowId = summary.windowId;
    record.ownerId = playerId;
    record.createdTick = summary.endTick;
    record.summary = summary;
    if (m_config.includeRawSamples)
        record.rawSamples = state.rawSamples;
    m_feedback[record.windowId] = record;
    emitEvent("luau.metrics.feedback.created",
              "feedback-" + std::to_string(record.windowId), summary.endTick,
              nlohmann::json{{"window_id", record.windowId},
                             {"player", playerId},
                             {"private", true},
                             {"shared", false},
                             {"tick", summary.endTick},
                             {"samples", summary.samples},
                             {"raw_captured", !record.rawSamples.empty()},
                             {"summary", summaryJson(summary)}});
}

void AimMetricsSystem::noteCameraPunch(std::uint32_t playerId,
                                       std::uint32_t tick)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    PlayerState& state = m_players[playerId];
    state.initialized = true;
    state.punchUntilTick = std::max(
        state.punchUntilTick,
        tick + static_cast<std::uint32_t>(
                   std::max(0, m_config.punchExclusionTicks)));
    state.hasPreviousValid = false;
    state.hasLastAngularVelocity = false;
}

void AimMetricsSystem::noteTargetSwitch(std::uint32_t playerId,
                                        std::uint32_t tick)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    PlayerState& state = m_players[playerId];
    state.initialized = true;
    state.switchUntilTick = std::max(
        state.switchUntilTick,
        tick + static_cast<std::uint32_t>(
                   std::max(0, m_config.targetSwitchExclusionTicks)));
    state.hasPreviousValid = false;
    state.hasLastAngularVelocity = false;
}

void AimMetricsSystem::setPlayerStats(std::uint32_t playerId,
                                      const PlayerStats& stats)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    PlayerState& state = m_players[playerId];
    state.initialized = true;
    state.hasStats = true;
    state.stats = stats;
}

void AimMetricsSystem::flushAll(std::uint32_t tick)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& entry : m_players)
    {
        PlayerState& state = entry.second;
        if (!state.initialized || state.samples == 0)
            continue;
        state.windowEndTick = tick > state.windowStartTick
                                  ? tick
                                  : state.windowEndTick;
        emitWindowLocked(entry.first, state);
        resetWindowLocked(state, tick);
    }
}

bool AimMetricsSystem::shareFeedback(
    std::uint32_t ownerId, std::uint64_t windowId,
    const std::vector<std::uint32_t>& recipients, bool includeRaw,
    std::string* reason)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_feedback.find(windowId);
    if (it == m_feedback.end())
    {
        if (reason) *reason = "unknown_window";
        emitEvent("luau.metrics.feedback.rejected",
                  "feedback-" + std::to_string(windowId), 0,
                  nlohmann::json{{"window_id", windowId},
                                 {"player", ownerId},
                                 {"action", "share"},
                                 {"reason", "unknown_window"}});
        return false;
    }
    FeedbackRecord& record = it->second;
    if (record.ownerId != ownerId)
    {
        if (reason) *reason = "not_owner";
        emitEvent("luau.metrics.feedback.rejected",
                  "feedback-" + std::to_string(windowId), record.createdTick,
                  nlohmann::json{{"window_id", windowId},
                                 {"player", ownerId},
                                 {"action", "share"},
                                 {"reason", "not_owner"}});
        return false;
    }
    std::vector<std::uint32_t> unique;
    for (std::uint32_t id : recipients)
    {
        if (id == 0 || id == ownerId)
            continue;
        if (!containsRecipient(unique, id))
            unique.push_back(id);
    }
    if (unique.empty())
    {
        if (reason) *reason = "no_recipients";
        return false;
    }
    record.shared = true;
    record.revoked = false;
    record.recipients = unique;
    record.includeRawShared =
        includeRaw && !record.rawSamples.empty();
    nlohmann::json to = nlohmann::json::array();
    for (std::uint32_t id : unique) to.push_back(id);
    emitEvent("luau.metrics.feedback.shared",
              "feedback-" + std::to_string(windowId), record.createdTick,
              nlohmann::json{{"window_id", windowId},
                             {"player", ownerId},
                             {"recipients", to},
                             {"include_raw", record.includeRawShared},
                             {"revocable", true},
                             {"tick", record.createdTick}});
    return true;
}

bool AimMetricsSystem::revokeFeedback(std::uint32_t ownerId,
                                      std::uint64_t windowId,
                                      std::string* reason)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_feedback.find(windowId);
    if (it == m_feedback.end() || it->second.ownerId != ownerId)
    {
        if (reason) *reason = "not_owner";
        emitEvent("luau.metrics.feedback.rejected",
                  "feedback-" + std::to_string(windowId), 0,
                  nlohmann::json{{"window_id", windowId},
                                 {"player", ownerId},
                                 {"action", "revoke"},
                                 {"reason", "not_owner"}});
        return false;
    }
    FeedbackRecord& record = it->second;
    record.shared = false;
    record.revoked = true;
    record.includeRawShared = false;
    record.recipients.clear();
    emitEvent("luau.metrics.feedback.revoked",
              "feedback-" + std::to_string(windowId), record.createdTick,
              nlohmann::json{{"window_id", windowId},
                             {"player", ownerId},
                             {"revoked", true},
                             {"tick", record.createdTick}});
    return true;
}

bool AimMetricsSystem::readFeedback(std::uint32_t requesterId,
                                    std::uint64_t windowId,
                                    nlohmann::json* out,
                                    std::string* reason)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_feedback.find(windowId);
    if (it == m_feedback.end())
    {
        if (reason) *reason = "unknown_window";
        return false;
    }
    const FeedbackRecord& record = it->second;
    const bool owner = requesterId == record.ownerId;
    const bool permitted =
        owner || (record.shared && !record.revoked &&
                  containsRecipient(record.recipients, requesterId));
    if (!permitted)
    {
        if (reason)
            *reason = record.revoked ? "revoked" : "not_shared";
        emitEvent("luau.metrics.feedback.rejected",
                  "feedback-" + std::to_string(windowId), record.createdTick,
                  nlohmann::json{{"window_id", windowId},
                                 {"player", requesterId},
                                 {"action", "read"},
                                 {"reason", record.revoked ? "revoked"
                                                           : "not_shared"}});
        return false;
    }
    const bool rawIncluded =
        !record.rawSamples.empty() &&
        (owner || record.includeRawShared);
    nlohmann::json payload{
        {"window_id", windowId},
        {"owner", record.ownerId},
        {"requester", requesterId},
        {"created_tick", record.createdTick},
        {"shared", record.shared},
        {"revoked", record.revoked},
        {"raw_included", rawIncluded},
        {"summary", summaryJson(record.summary)},
    };
    if (rawIncluded)
        payload["raw_samples"] = record.rawSamples;
    if (out) *out = payload;
    emitEvent("luau.metrics.feedback.received",
              "feedback-" + std::to_string(windowId), record.createdTick,
              nlohmann::json{{"window_id", windowId},
                             {"owner", record.ownerId},
                             {"requester", requesterId},
                             {"raw_included", rawIncluded},
                             {"samples", record.summary.samples},
                             {"tick", record.createdTick}});
    return true;
}

std::uint32_t AimMetricsSystem::recipientCount(std::uint64_t windowId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_feedback.find(windowId);
    if (it == m_feedback.end() || !it->second.shared || it->second.revoked)
        return 0;
    return static_cast<std::uint32_t>(it->second.recipients.size());
}

bool AimMetricsSystem::isShared(std::uint64_t windowId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_feedback.find(windowId);
    return it != m_feedback.end() && it->second.shared &&
           !it->second.revoked;
}

void AimMetricsSystem::emitLoadWindow(const LoadWindowSample& sample)
{
    emitEvent(
        "luau.metrics.load.window", "load-window", sample.tick,
        nlohmann::json{
            {"participants", sample.participants},
            {"tick_p50_ms", sample.tickP50Ms},
            {"tick_p95_ms", sample.tickP95Ms},
            {"tick_p99_ms", sample.tickP99Ms},
            {"bandwidth_kb_s", sample.bandwidthKBPerSec},
            {"memory_mb", sample.memoryMB},
            {"errors", sample.errors},
            {"dropped_samples", sample.droppedSamples},
            {"duration_s", sample.durationSeconds},
            {"hardware", sample.hardware},
            {"mode_mix", sample.modeMix},
            {"tick", sample.tick},
        });
}

namespace {
std::string defaultHardware()
{
    std::string hardware;
    if (const char* cpu = std::getenv("PROCESSOR_IDENTIFIER"))
        hardware = cpu;
    const unsigned logical = std::thread::hardware_concurrency();
    if (logical > 0)
    {
        if (!hardware.empty()) hardware += "; ";
        hardware += std::to_string(logical) + " logical CPUs";
    }
    if (hardware.empty()) hardware = "unknown";
    return hardware;
}

double percentile(const std::vector<double>& sorted, double q)
{
    if (sorted.empty()) return 0.0;
    const double pos = std::clamp(q, 0.0, 1.0) *
                       static_cast<double>(sorted.size() - 1);
    const std::size_t lo = static_cast<std::size_t>(std::floor(pos));
    const std::size_t hi = static_cast<std::size_t>(std::ceil(pos));
    const double frac = pos - static_cast<double>(lo);
    return sorted[lo] * (1.0 - frac) + sorted[hi] * frac;
}
} // namespace

void AimMetricsSystem::configureLoad(const LoadContext& context)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_load = context;
    m_load.participants = std::min<std::uint32_t>(m_load.participants, 512);
    m_load.intervalTicks = std::clamp(m_load.intervalTicks, 30, 7200);
    if (m_load.hardware.empty()) m_load.hardware = defaultHardware();
    m_load.bandwidthKBPerSec =
        std::isfinite(m_load.bandwidthKBPerSec)
            ? std::max(0.0, m_load.bandwidthKBPerSec) : 0.0;
    m_load.memoryMB =
        std::isfinite(m_load.memoryMB) ? std::max(0.0, m_load.memoryMB) : 0.0;
    m_tickSamples.clear();
    m_loadWindowTicks = 0;
    m_loadTotalTicks = 0;
    m_loadWindowErrors = m_load.errors;
    m_loadWindowDropped = m_load.droppedSamples;
    m_loadEnabled = true;
}

bool AimMetricsSystem::configureLoadFromJson(const nlohmann::json& spec,
                                             std::string* error)
{
    if (!spec.is_object())
    {
        if (error) *error = "load spec must be an object";
        return false;
    }
    LoadContext ctx;
    auto readNumber = [&](const char* key, double fallback, double lo,
                          double hi, double* out) -> bool {
        if (!spec.contains(key) || spec[key].is_null()) { *out = fallback; return true; }
        if (!spec[key].is_number())
        {
            if (error) *error = std::string(key) + " must be a number";
            return false;
        }
        const double raw = spec[key].get<double>();
        if (!std::isfinite(raw) || raw < lo || raw > hi)
        {
            if (error) *error = std::string(key) + " out of range";
            return false;
        }
        *out = raw;
        return true;
    };
    double participants = 0.0, bandwidth = 0.0, memory = 0.0, errors = 0.0,
           dropped = 0.0, interval = 120.0;
    if (!readNumber("participants", 0.0, 0.0, 512.0, &participants) ||
        !readNumber("bandwidth_kb_s", 0.0, 0.0, 1.0e7, &bandwidth) ||
        !readNumber("memory_mb", 0.0, 0.0, 1.0e6, &memory) ||
        !readNumber("errors", 0.0, 0.0, 1.0e9, &errors) ||
        !readNumber("dropped_samples", 0.0, 0.0, 1.0e9, &dropped) ||
        !readNumber("interval_ticks", 120.0, 30.0, 7200.0, &interval))
        return false;
    ctx.participants = static_cast<std::uint32_t>(std::lround(participants));
    ctx.bandwidthKBPerSec = bandwidth;
    ctx.memoryMB = memory;
    ctx.errors = static_cast<std::uint32_t>(std::lround(errors));
    ctx.droppedSamples = static_cast<std::uint32_t>(std::lround(dropped));
    ctx.intervalTicks = static_cast<int>(std::lround(interval));
    if (spec.contains("mode_mix") && spec["mode_mix"].is_string())
        ctx.modeMix = spec["mode_mix"].get<std::string>().substr(0, 128);
    if (spec.contains("hardware") && spec["hardware"].is_string())
        ctx.hardware = spec["hardware"].get<std::string>().substr(0, 128);
    configureLoad(ctx);
    return true;
}

void AimMetricsSystem::noteServerTick(double tickMs)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_loadEnabled) return;
    if (!std::isfinite(tickMs)) tickMs = 0.0;
    tickMs = std::clamp(tickMs, 0.0, 60000.0);
    if (m_tickSamples.size() < 7200) m_tickSamples.push_back(tickMs);
    ++m_loadWindowTicks;
    ++m_loadTotalTicks;
    if (m_loadWindowTicks >= static_cast<std::uint32_t>(m_load.intervalTicks))
        emitLoadWindowLocked(0, true);
}

void AimMetricsSystem::recordLoadError(std::uint32_t count)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_loadWindowErrors += count;
}

void AimMetricsSystem::recordDroppedSamples(std::uint32_t count)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_loadWindowDropped += count;
}

void AimMetricsSystem::noteResources(double bandwidthKBPerSec, double memoryMB)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (std::isfinite(bandwidthKBPerSec) && bandwidthKBPerSec >= 0.0)
        m_load.bandwidthKBPerSec = bandwidthKBPerSec;
    if (std::isfinite(memoryMB) && memoryMB >= 0.0)
        m_load.memoryMB = memoryMB;
}

void AimMetricsSystem::emitLoadWindowLocked(std::uint32_t tick, bool measured)
{
    LoadWindowSample sample;
    sample.participants = m_load.participants;
    sample.bandwidthKBPerSec = m_load.bandwidthKBPerSec;
    sample.memoryMB = m_load.memoryMB;
    sample.errors = m_loadWindowErrors;
    sample.droppedSamples = m_loadWindowDropped;
    sample.durationSeconds = static_cast<double>(m_loadTotalTicks) / 60.0;
    sample.tick = tick != 0 ? tick : m_loadTotalTicks;
    sample.hardware = m_load.hardware.empty() ? defaultHardware() : m_load.hardware;
    sample.modeMix = m_load.modeMix;
    if (measured && !m_tickSamples.empty())
    {
        std::vector<double> sorted = m_tickSamples;
        std::sort(sorted.begin(), sorted.end());
        sample.tickP50Ms = percentile(sorted, 0.50);
        sample.tickP95Ms = percentile(sorted, 0.95);
        sample.tickP99Ms = percentile(sorted, 0.99);
    }
    const std::uint32_t windowTicks = m_loadWindowTicks;
    const std::size_t sampleCount = m_tickSamples.size();
    emitEvent(
        "luau.metrics.load.window", "load-window", sample.tick,
        nlohmann::json{
            {"participants", sample.participants},
            {"tick_p50_ms", sample.tickP50Ms},
            {"tick_p95_ms", sample.tickP95Ms},
            {"tick_p99_ms", sample.tickP99Ms},
            {"bandwidth_kb_s", sample.bandwidthKBPerSec},
            {"memory_mb", sample.memoryMB},
            {"errors", sample.errors},
            {"dropped_samples", sample.droppedSamples},
            {"duration_s", sample.durationSeconds},
            {"window_ticks", windowTicks},
            {"tick_samples", sampleCount},
            {"sample_rate_hz", 60},
            {"measured", measured},
            {"hardware", sample.hardware},
            {"mode_mix", sample.modeMix},
            {"tick", sample.tick},
        });
    m_tickSamples.clear();
    m_loadWindowTicks = 0;
    m_loadWindowErrors = 0;
    m_loadWindowDropped = 0;
}

} // namespace MimitaAimMetrics

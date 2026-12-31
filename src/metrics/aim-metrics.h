// 2026-12-28
/* purpose
 * Fixed-tick per-player aim metrics, smoothness, personal feedback consent and
 * staged load window reporting for the multiplayer Luau Aim Trainer.
 * Owns server-side view sampling state, angular velocity/change math, gap
 * accounting, private-by-default feedback records and explicit share/revoke.
 * Does NOT own player input, damage, scores, networking or script bindings;
 * the Luau host feeds accepted view samples/stats and forwards feedback calls.
 */
#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace MimitaAimMetrics {

struct Config
{
    int sampleTicks = 2;
    int windowTicks = 120;
    int gapTicks = 12;
    int punchExclusionTicks = 8;
    int targetSwitchExclusionTicks = 6;
    bool includeRawSamples = false;
    int maxPlayers = 256;
};

struct ViewSample
{
    std::uint32_t playerId = 0;
    std::uint32_t tick = 0;
    float yawDeg = 0.0f;
    float pitchDeg = 0.0f;
    float forwardX = 0.0f;
    float forwardY = 0.0f;
    float forwardZ = 1.0f;
    bool valid = true;
    std::string invalidReason;
};

struct PlayerStats
{
    std::uint64_t shots = 0;
    std::uint64_t hits = 0;
    std::uint64_t damageDealt = 0;
    double accuracy = 0.0;
    double trackingPct = 0.0;
    double acquisitionMs = -1.0;
    double reacquisitionMs = -1.0;
};

struct WindowSummary
{
    std::uint64_t windowId = 0;
    std::uint32_t playerId = 0;
    std::uint32_t startTick = 0;
    std::uint32_t endTick = 0;
    std::uint32_t samples = 0;
    std::uint32_t gaps = 0;
    std::uint32_t invalidSamples = 0;
    std::uint32_t punchExcluded = 0;
    std::uint32_t switchExcluded = 0;
    int sampleTicks = 2;
    int sampleRateHz = 30;
    double angularVelocityAvgDegPerSec = 0.0;
    double angularVelocityMaxDegPerSec = 0.0;
    double angularChangeAvgDegPerSec2 = 0.0;
    double angularChangeMaxDegPerSec2 = 0.0;
    double smoothness = 1.0;
    double accuracy = 0.0;
    double trackingPct = 0.0;
    std::uint64_t damageDealt = 0;
    double acquisitionMs = -1.0;
    double reacquisitionMs = -1.0;
    std::string unit = "deg/s";
};

struct FeedbackRecord
{
    std::uint64_t windowId = 0;
    std::uint32_t ownerId = 0;
    std::uint32_t createdTick = 0;
    bool shared = false;
    bool revoked = false;
    bool includeRawShared = false;
    std::vector<std::uint32_t> recipients;
    WindowSummary summary;
    nlohmann::json rawSamples = nlohmann::json::array();
};

struct LoadWindowSample
{
    std::uint32_t participants = 0;
    double tickP50Ms = 0.0;
    double tickP95Ms = 0.0;
    double tickP99Ms = 0.0;
    double bandwidthKBPerSec = 0.0;
    double memoryMB = 0.0;
    std::uint32_t errors = 0;
    std::uint32_t droppedSamples = 0;
    double durationSeconds = 0.0;
    std::uint32_t tick = 0;
    std::string hardware;
    std::string modeMix;
};

// P32 staged load configuration. The host (or creation binding) declares the
// staged participant count/mode mix/resources and feeds measured server tick
// durations through noteServerTick (milliseconds). The module computes
// p50/p95/p99 over intervalTicks and emits luau.metrics.load.window.
struct LoadContext
{
    std::uint32_t participants = 0;
    std::string modeMix;
    double bandwidthKBPerSec = 0.0;
    double memoryMB = 0.0;
    std::uint32_t errors = 0;
    std::uint32_t droppedSamples = 0;
    std::string hardware;
    int intervalTicks = 120;
};

class AimMetricsSystem
{
public:
    static AimMetricsSystem& instance();

    void configure(const Config& cfg);
    bool configureFromJson(const nlohmann::json& spec, std::string* error = nullptr);
    const Config& config() const { return m_config; }

    void reset();
    void removePlayer(std::uint32_t playerId);

    // Host calls this once per server tick with the accepted player look.
    // Returns true when a metrics window was completed/emitted on this tick.
    bool ingestView(const ViewSample& sample);

    // Camera punch and deliberate target switching reset angular continuity
    // and mark the exclusion span so they cannot inflate smoothness values.
    void noteCameraPunch(std::uint32_t playerId, std::uint32_t tick);
    void noteTargetSwitch(std::uint32_t playerId, std::uint32_t tick);

    // Creation-owned accuracy/tracking/damage/acquisition snapshot for the
    // next completed metrics window.
    void setPlayerStats(std::uint32_t playerId, const PlayerStats& stats);

    // Flush all open windows (mode change, disconnect, cleanup).
    void flushAll(std::uint32_t tick);

    // Feedback sharing: private by default. The owner must explicitly share a
    // specific window with chosen recipients; revoke withdraws it immediately.
    bool shareFeedback(std::uint32_t ownerId, std::uint64_t windowId,
                       const std::vector<std::uint32_t>& recipients,
                       bool includeRaw, std::string* reason = nullptr);
    bool revokeFeedback(std::uint32_t ownerId, std::uint64_t windowId,
                        std::string* reason = nullptr);
    bool readFeedback(std::uint32_t requesterId, std::uint64_t windowId,
                      nlohmann::json* out, std::string* reason = nullptr);
    std::uint32_t recipientCount(std::uint64_t windowId) const;
    bool isShared(std::uint64_t windowId) const;

    // Staged participant load reporting (measured values from the runtime).
    void emitLoadWindow(const LoadWindowSample& sample);
    // Configure a measured load stage from JSON/table keys: participants,
    // mode_mix, bandwidth_kb_s, memory_mb, errors, dropped_samples, hardware,
    // interval_ticks. Resets the tick sample window for the new stage.
    bool configureLoadFromJson(const nlohmann::json& spec,
                               std::string* error = nullptr);
    void configureLoad(const LoadContext& context);
    // Host calls once per fixed server tick with measured tick duration (ms).
    void noteServerTick(double tickMs);
    void recordLoadError(std::uint32_t count = 1);
    void recordDroppedSamples(std::uint32_t count = 1);
    void noteResources(double bandwidthKBPerSec, double memoryMB);
    bool loadEnabled() const { return m_loadEnabled; }

private:
    AimMetricsSystem() = default;
    struct PlayerState
    {
        bool initialized = false;
        bool hasPreviousValid = false;
        bool hasLastAngularVelocity = false;
        bool hasStats = false;
        std::uint32_t lastSampleTick = 0;
        std::uint32_t lastValidTick = 0;
        std::uint32_t windowStartTick = 0;
        std::uint32_t windowEndTick = 0;
        std::uint32_t punchUntilTick = 0;
        std::uint32_t switchUntilTick = 0;
        float lastYawDeg = 0.0f;
        float lastPitchDeg = 0.0f;
        double lastAngularVelocityDegPerSec = 0.0;
        std::uint32_t samples = 0;
        std::uint32_t gaps = 0;
        std::uint32_t invalidSamples = 0;
        std::uint32_t punchExcluded = 0;
        std::uint32_t switchExcluded = 0;
        std::uint32_t angularSamples = 0;
        double sumAngularVelocity = 0.0;
        double maxAngularVelocity = 0.0;
        std::uint32_t changeSamples = 0;
        double sumAngularChange = 0.0;
        double maxAngularChange = 0.0;
        PlayerStats stats;
        nlohmann::json rawSamples = nlohmann::json::array();
    };

    bool ingestViewLocked(const ViewSample& sample);
    void emitWindowLocked(std::uint32_t playerId, PlayerState& state);
    void emitInvalidLocked(std::uint32_t playerId, std::uint32_t tick,
                           const std::string& reason, std::uint32_t gapTicks);
    void resetWindowLocked(PlayerState& state, std::uint32_t tick);
    static double wrapDegrees(double value);
    static double angularDistanceDeg(float yawA, float pitchA, float yawB, float pitchB);

    void emitLoadWindowLocked(std::uint32_t tick, bool measured);

    Config m_config;
    mutable std::mutex m_mutex;
    std::unordered_map<std::uint32_t, PlayerState> m_players;
    std::unordered_map<std::uint64_t, FeedbackRecord> m_feedback;
    std::uint64_t m_nextWindowId = 1;
    bool m_loadEnabled = false;
    LoadContext m_load;
    std::vector<double> m_tickSamples;
    std::uint32_t m_loadWindowTicks = 0;
    std::uint32_t m_loadTotalTicks = 0;
    std::uint32_t m_loadWindowErrors = 0;
    std::uint32_t m_loadWindowDropped = 0;
};

} // namespace MimitaAimMetrics

// 12 06 2026
/* purpose
* expose process-local journal telemetry accounting and the NPC observation
* budget config without touching src/debug/structured-log.h
* this file DOES NOT own the journal writer or the NPC simulation
* this file DOES NOT change logging categories or storage limits
*/
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace MimitaTelemetry {

// One accepted journal event type's cumulative contribution in this process.
struct EventTypeStat {
    std::string name;
    uint64_t count = 0;
    uint64_t bytes = 0;
};

// Cumulative accepted bytes/count per event type. The caller computes
// per-window deltas (npc.telemetry-window, R-NPC-TELEMETRY-01/03).
std::vector<EventTypeStat> journalEventTypeStats();

// NPC observation telemetry contract (npc-behavior §19, R-NPC-TELEMETRY-01).
// Parsed from config/debuglogger.json `telemetry` by
// StructuredLogger::loadConfig. Kept out of StructuredLogConfig so the
// logging header does not gain a 378-source fanout for a telemetry field.
struct NpcTelemetryConfig {
    int npcWindowHz = 1;
    double journalMbPerMinute = 1.5;
    int ringSeconds = 20;
    int deepSliceSeconds = 10;
    // R-NPC-TELEMETRY-02/03 thresholds.
    double reversalNetM = 1.0;
    int reversalWindowS = 10;
    double stuckProgressM = 0.5;
};

// Current parsed values. The journal budget is launch-time policy; the window
// and threshold values may hot-reload.
const NpcTelemetryConfig& npcTelemetryConfig();

} // namespace MimitaTelemetry

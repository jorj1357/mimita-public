# issue-7228e75c9652: Request bounded per-entity subsystem traces through events.jsonl

## Human report (verbatim, immutable)

> Trace:\n  Entity: car_1\n  Subsystem: suspension\n  Start: tick 1200\n  End: tick 1440\n  Frequency: every tick\n\nwe should make it so agetns can do this with events jsonl


## Agent suggestion

### 2026-12-10T21:04:13.026Z — trace-events-jsonl

SPEC DECISION (2026-12-10): v1 is an agent-authored hot-reloaded `trace_requests` selector in `config/debuglogger.json`, with the existing owner emitting only selected rows into canonical events.jsonl. First slice: RL vehicle suspension; resolve `car_1` to vehicle/chassis/network IDs, filter inclusive ticks and cadence, and emit accepted/rejected/start/complete/incomplete lifecycle rows. Existing trace already includes suspension fields but globally enables vehicle rows and lacks tick/entity filters/completeness. Keep issue unowned pending implementation; pinned live proof must measure exact rows, gaps, bytes, and tick-time cost.

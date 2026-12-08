# 2026-12-07 — Vehicle trace default and journal size

Reviewed the live Rocket League journal and the vehicle trace owner path. Appended the confirmed trace-enable evidence and a bounded-capture proposal to `issue-879697346dab`, then asked `vehicle-trace-finish` to review the config/spec mismatch. No source, config, build, or runtime process was changed.

## Direct evidence

- Run `20261207_220419`, server PID 19756, began at 2026-12-07T22:04:20.514Z with `vehicle.physics.trace.started`, tick 1, reason `vehicle per-tick trace enabled`; record is in `logs/2026-12-07/20261207_220419/server-01/events-0001.jsonl:98`. Source marker is in `src/vehicles/vehicle-system.cpp:6026`.
- `config/debuglogger.json:41` sets `vehicle_physics` to `trace`, throttle 0.0. The spec `docs/specs/debug-logging/debug-logging.md:296` says the category default is `off`; `docs/specs/vehicles/rocketsim-parity.md:348` also specifies default-off opt-in tracing.
- Journal analysis counted 111,007 `vehicle.physics.tick` rows totaling 552.2 MB. At 2026-12-07T22:45:21.763Z, evidence-watch reported server journal 710,254,536 bytes; no client process was present and the executable identity was stale.

## Conclusion and follow-up

Trace enablement is directly evidenced by both the startup marker and the current config value; these full per-tick snapshots account for a large portion of retained bytes. This does not prove any FPS impact, and it remains unknown whether the shared trace value was deliberately left on for a diagnostic capture. The proposed follow-up is to align normal config with the documented off default while preserving an explicit, bounded trace session for diagnostics. Validate by comparing routine bytes/min and verifying a scoped capture still retains complete tick/contact evidence and reports completeness. Owner reply is pending.

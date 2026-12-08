# 2026-12-07 — Server tick window journal size

Inspected the live journal and the existing server tick event owner. Appended a measured compaction proposal to `issue-879697346dab` and sent an issue-linked review request to `server-tick`. No source, spec, config, build, or process was changed.

## Evidence

At about 22:51 UTC, `journal-status.py --run 20261207_220419 --top 8` reported a 719.0 MB run journal (716.2 MB server). `vehicle.physics.tick` remained the dominant family at 552.2 MB / 111,007 rows. `performance.server-tick-window` was 14.6 MB / 2,762 rows.

Tail inspection of the live server journal found three consecutive `performance.server-tick-window` rows at 22:51:13.725Z, 22:51:14.741Z, and 22:51:15.743Z with serialized lengths 5,343, 5,370, and 5,409 bytes. The rows include both the full `tick_samples` array and a detailed `slowest_ticks` array, alongside percentiles and threshold counts. Emission is in `src/network/server.cpp:543-563`. The performance spec requires a once-per-second canonical distribution (`docs/specs/performance/server-tick-budget.md:50-80`) and explicitly requires raw per-tick samples for its 60-second acceptance interval (`:786-790`).

## Proposal and limits

Explore keeping summary percentiles, threshold counts, and a concise worst-tick/phase summary in routine rows, while gating raw sample arrays and detailed top-tick rows to bounded performance captures or anomalous windows. Preserve full per-tick samples for the exact acceptance capture. Proposed falsifiable target: at least 50% fewer bytes per routine row without changing percentiles/threshold counts, while the bounded acceptance run still contains every required sample and bad windows retain phase detail. This is a hypothesis requiring spec-owner review. The event family is materially smaller than the per-tick vehicle trace; prioritize the trace default first.

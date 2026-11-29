# issue-9986b9501c9f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-29T03:25:54.185Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: confirmed. The over-budget wait is real and the detector behaved correctly; the waited-on build was genuine work, not a stall. No duplicate issue created.

OBSERVED (direct):
- Dev-loop journal `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl` line 255 `dev-loop.wait.over_budget`: wait_id `game-dll-build:2026-11-29T02:38:10.254Z`, elapsed 60.979s > 60s budget, generation 863, source_generation 19, request `2026-11-29T02:38:10.021Z-c8385147:mode3:game`.
- Line 254 `dev-loop.wait.reviewer-wake` fired at 02:39:21.765Z, but its embedded launch_result is a foreign wake (wake-db8781857716 / rocket-rl-boost-smooth-proof ctx-b80efb46eaa1), not the build-wait review wake. The real review wake `wake-3fa89a7dda9f` was queued once in `.dev/agent-wake/events.jsonl:4533` at 02:39:12.410Z. One queue, misattributed launch record.
- Waited-on attempt `.dev/build-timings/game-dll-20261129T023810294019Z-811b40.json`: success; generation 864; 22 compiled / 630 skipped (incremental, not cold); total 288.297s, compile 273.468s, link 3.969s; started 02:38:10.294Z, completed 02:42:58.588Z. The wait fired because the build truly took ~4.8 min.
- Cause (resource.jsonl, 12 logical CPUs, 16.8 GB RAM): host CPU peak 99.6% at 02:40:19.456Z (mean 78.7%); physical memory 99.7% used with 55 MB free at peak and min 17 MB free at 02:40:20.540Z; pagefile ~5 GB used. jobs=3; queue_wait_max 262.344s, mean 82.5s. Slowest TUs: server-packet-chat 184.556s, vehicle-networking 176.466s, server-players 170.148s. A live game pair (run 20261129_005539, reported vehicle_freeplay/arena2) was running during the build.

INFERENCE / UNCERTAINTY:
- Dominant cause is host memory/CPU starvation during compile, not a wait-policy bug. Contributing factor: only 3 compile jobs with heavy network TUs on a machine already at ~100% physical memory.
- UNKNOWN, not zero (evidence gap): all 8 `top_processes` entries in resource.jsonl have `name=null` and `cpu_percent=null`; process attribution was `warming_up`. Competing PIDs/roles cannot be named from this artifact.

DEFECTS FOUND (reported, not fixed in this review):
1. Wait `reason` is a truncated JSON tail, e.g. `50734.0,"build_attempt_id":...}`. `dev-loop.py:3129-3161 _record_game_build_output` sets `game_build_detail` to the last 240 chars of the raw worker line, and `check_wait_budget:3912` uses it as `reason`. Recurred at journal lines 49/255/388/509. Smallest fix: pass a human-readable stage/summary as reason and keep the raw line only in the event payload; needs an approved dev-loop restart to observe. Unclaimed.
2. Reviewer-wake misattribution + ~41 min late dispatch: recorded as an occurrence on issue-84c584957e65.
3. Missing resource process names: same as the UNKNOWN gap above; recorded on issue-2a5c5da53565.

ACCEPTANCE CHECK: wait_id, stage, elapsed, build/generation, source_generation, request_ids, and evidence are present; one issue was created; one wake was queued for the wait (launch record misattributed). Issue readiness ready=true, missing=[].

NEXT DISCRIMINATING CHECK: repeat a ~22-TU header-fanout build when host physical memory is <80% used and confirm either build total <60s with no wait issue, or a new over-budget wait that isolates compile cost from contention. Handle the two code fixes as separately claimed work.

Reviewer: build-wait-reviewer, wake-3fa89a7dda9f.

# issue-c84bf5980835: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-wait-real;recurrence-of-game-dll-wait-cluster;budget+attribution-owned-by-issue-136d4553ff92)

### 2026-11-29T21:15:50.390Z — build-wait-reviewer

Reviewer: build-wait-reviewer

(no body)

## Review (confirmed-wait-real;recurrence-of-game-dll-wait-cluster;budget+attribution-owned-by-issue-136d4553ff92)

### 2026-11-29T21:16:19.783Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-48a70fa61d36) at 2026-11-29T21:1xZ. Read-only: no source edit, no compiler/build/test started by this agent, no fix or closure claimed. (This body supersedes review id 649, whose body was empty due to a shell-quoting error.)

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability/friction record, not a behavior claim)
- Issue carries wait_id game-dll-build:2026-11-29T20:52:39.515Z, stage game_build, elapsed 60.284s vs budget 60.0s, source_generation 25, request_ids [2026-11-29T20:52:39.276Z-32ae14ff:mode3:game]. Present.
- Reviewer wake queued exactly once: .dev/agent-wake/requests/wake-48a70fa61d36.json (created 2026-11-29T20:53:40, status launched, agent build-wait-reviewer) is the only request for issue-c84bf5980835. No duplicate wake for this occurrence.
- Identity fields are NOT clean (known defect): evidence.build_id=2026-11-29T20:18:47.249742Z is the prior EXE artifact, and generation=901 is the previous published generation; the in-flight attempt was game-dll-20261129T205239542784Z-e2813c targeting generation 902. No build_attempt_id or run_id field is stored.
- reason is the clean '[GAME BUILD] revision=... sources=656 jobs=5 ...' line this time; the 240-char raw-tail corruption did not reproduce on this occurrence.

ROOT CAUSE - REAL PROGRESSING COMPILE, NOT A STALL (attempt game-dll-20261129T205239542784Z-e2813c)
- build.started 20:52:39.611Z; the only real changed TU src/vehicles/vehicle-system.cpp started 20:52:47.393Z and completed 20:53:51.004Z in 63.603s. The 60s crossing was ~20:53:39.8Z, i.e. ~11s before that TU finished. module-identity-provider.cpp compiled 0.427s; 655 objects skipped.
- The attempt SUCCEEDED as generation 902 (published 20:53:58.337Z) in total_seconds 78.809s: compile 64.225s (the single vehicle-system.cpp TU is ~62% of total), link 3.11s, publish 1.453s. queue_wait_max 0.001s, so this was raw single-TU cost, not slot starvation.
- The build note (rocket-rl-parity, note 62861beea278) declared expected_seconds=120 for this exact change. The attempt finished 41.191s UNDER its declared budget yet still tripped the flat 60s wait. Same false-positive class already recorded for issue-004c549df353 (note expected_seconds=1000) and many prior occurrences.

RESOURCE PRESSURE (direct observation)
- Postmortem: mean host CPU 92.93%, peak 100.0%, minimum available memory 1552 MB; jobs=5.
- A concurrent live run 20261129_203806 was active: server pid 30000 (payload mode) and client pid 13996 at ~75 fps with 75/75 frames over the 4.17ms budget (max frame 38.1ms). Client mode was 'stale_or_unreported' so mode verification is incomplete (runtime_alignment match=false), but the live server workload (23 NPCs) is directly measured. The build competed with this pair; the exact contribution to the 63.6s TU is not isolated.

JOURNAL / EVIDENCE GAP
- The active root dev-loop daemon has .dev/state.json events_path=null. rg found no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake line for this wait_id in any logs/2026-11-29 events.jsonl nor in .dev/dev-loop-watch.log (only the '[DEV CONTROL] ... action=game-dll' request line). So the 'dev-loop wait event' half of the proof expectation exists only as the coordinator issue record and wake request, not a persisted runtime journal line. Same gap class as issue-0498cbef4ef3 and the 2026-11-29 review of issue-357a00126b5c.

RECURRENCE / OWNERSHIP
- One more occurrence of the recurring 'Wait over budget: game-dll-build at game_build' class (hundreds of identical-title docs). No duplicate issue created.
- Budget/attribution defects are owned by umbrella issue-136d4553ff92 (build-coordinator); stage accounting also tracked under issue-7d3dcfd7433b. The specific ask to derive the wait budget from the build-note expected_seconds is already recorded in the 2026-11-28 review of issue-004c549df353; this occurrence is a recurrence, not a new finding.
- The 63.6s vehicle-system.cpp TU cost belongs to the RocketSim/vehicle-system owner (rocket-rl-parity note); reduction is out of scope for this friction record.

RECOMMENDATIONS (no fix claimed; shared dev-loop policy needs human approval)
1. Size a game-DLL wait budget from the approved build-note expected_seconds when present: max(WAIT_ISSUE_SECONDS, expected_seconds). That would have suppressed this wake (78.8s < 120s) while still paging on a genuine overrun.
2. Record the in-flight build_attempt_id, target generation, and run_id in wait evidence instead of self.latest_build / previous generation (stale here: EXE artifact + gen 901 vs attempt gen 902).
3. Persist dev-loop.wait.over_budget to a journal even when the root daemon has no active run (events_path null).
4. Keep the readable '[GAME BUILD]' reason it produced this time (regression guard for the raw-tail defect in issue-6e08d89b55e3).

CONFIDENCE
- High: attempt identity, per-TU timing, wait crossing while the TU was still compiling, build success/78.8s, wake exactly-once, resource figures.
- Medium: contribution of the concurrent live run to the 63.6s TU; cause of the journal gap.
- No runtime/behavior proof applies to this friction record. No source edited; no build/test started by this agent.

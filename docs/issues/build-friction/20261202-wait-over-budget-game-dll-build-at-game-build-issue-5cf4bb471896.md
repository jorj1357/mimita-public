# issue-5cf4bb471896: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-wait-policy-noise)

### 2026-12-02T15:42:20.423Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer, wake-6ea701349dee, 2026-12-02. Read-only: no source edit, no build/test requested, no fix or closure claimed.

CONCLUSION
Not a hung build. The exact attempt behind this wait completed successfully as generation 974 after 775.542s of wall work, 714.7s after the 60.865s budget fired. The wait is a legitimate over-budget signal from a flat 60s policy hitting an unusually slow, host-saturated build (attempt total is above the p90 of the 424-sample corpus), not a stall. Issue fields and one-wake-per-occurrence are present, but the occurrence still carries three known attribution/evidence gaps, one of which (the dev-loop wait event) was not persisted at all because no run journal was active. Keep in_review; the systemic fixes are already tracked elsewhere.

VERIFIED WAIT OCCURRENCE
- wait_id game-dll-build:2026-12-02T14:58:33.755Z; kind game-dll-build; stage game_build; elapsed 60.865s; budget 60.0s; started_utc 2026-12-02T14:58:33.755Z; source_generation 95; request_ids ["build-request-9a4effb10dce"].
- Deadline ~2026-12-02T14:59:34.62Z fell early in compile: worker_started_utc 14:58:49.697Z, module-identity-provider.cpp done 14:59:05.881Z, and the three nav/server TUs ran until 15:03:42-15:08:35Z.
- .dev/state.json game_build.requests["build-request-9a4effb10dce"] = success; the next run (logs/2026-12-02/20261202_151832) loaded game_generation 974.

PINNED ATTEMPT EVIDENCE (.dev/build-timings/game-dll-20261202T145833771222Z-4b032c.json; build/game/current.json, ready.json)
- attempt game-dll-20261202T145833771222Z-4b032c; started 14:58:33.772Z; completed 15:11:29.314Z; total_seconds 775.542; success true; no_op false; generation 974; revision 0363d77d6be9af73a12e4ab2d95dcaf7c10e734946a2065cec8addbf0f498dc9; code_hash 7d2be4d1...; dll build/game/generation-974/game-g974.dll; published ready 15:11:29.143Z; build_cause mixed (changed src/network/server.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigator.cpp, src/npc/npc-nav-graph.h; header fanout 4).
- Phase durations (ms): compile 577461.22 (worker compile_seconds 577.416); link 110038.9 (worker link_seconds 99.952); publish 50169.316 (worker publish_seconds 8.079, so ~42s is dev-loop-side publish); coherence_validation 6682.448; object_cache_scan 6957.895.
- Slowest compiles: npc-nav-graph.cpp 291.567s, player-ai.cpp 276.726s (invalidated by newer npc-nav-graph.h), npc-navigator.cpp 275.766s, module-identity-provider 7.006s. Per-TU queue wait max 291.588s, mean 72.898s: with jobs=2 and a shrinking pool the third nav TU waited nearly the whole compile.
- Resource sampling (727 one-second samples, .dev/build-timings/game-dll-20261202T145833771222Z-4b032c.resource.jsonl): mean host CPU 99.332%, peak 100%, minimum available memory 16,756,736 bytes (~16.0 MiB). Worker capacity flapped 2->1 at 14:58:58 (CPU 89.74%), 1->2 at 14:59:06 (CPU 99.4%), 2->1 at 14:59:11, all reason host_saturated_aggressive_jobs. Runtime alignment is unavailable (no matched server/client journal; live mode/workload/frame-tick metrics unavailable), so observed CPU/memory pressure is direct but the competing workload behind it is not attributed.
- Build notes: three horde-perf-3 nav/perf notes (npc-nav-graph.h/.cpp budgeted chunk builds; npc-navigator.cpp update-cost diagnostic; server.cpp tick phase counters), each expected 300s; postmortem over-2x (overrun 475.542s).

ACCEPTANCE CHECK
- wait_id, stage, elapsed, evidence, reproduction, expected behavior, acceptance, paths, proof expectation: present (issue readiness ready=true, missing=[]).
- build/run IDs: partial / misattributed. evidence build_id is the latest EXE artifact 2026-12-02T11:50:21.385428Z (state.latest_successful_build) and evidence generation is 973 (the previous game generation), while the actual in-flight attempt is game-dll-...4b032c / generation 974. First divergence: dev-loop.py:3919-3921 sets build_id=self.latest_build and generation=self.game_build_generation, and the game generation is updated only after success, so an in-flight wait is labelled with the previous artifact. The real attempt id appears only inside the truncated reason string.
- reason: weak. The reason is a mid-JSON fragment ("43.853,\"build_attempt_id\":\"game-dll-...\",...") because game_build_detail stores the last 240 chars of a worker row (same defect already tracked as issue-6e08d89b55e3).
- Reviewer wake queued exactly once for this occurrence: yes. .dev/agent-wake/events.jsonl: wake-6ea701349dee queued 14:59:35.544Z for issue-5cf4bb471896; codex launched 14:59:41.018Z; stale retry 15:20:10.030Z; opencode claimed/launched 15:31:14.392Z/423Z (attempts=2 on one request, not two wakes). Delivery was ~31m39s after the wait, matching the already-filed late-wake defect issue-84c584957e65.
- Dev-loop wait event: MISSING. Proof expectation requires "Dev-loop wait event plus the issue record and wake record", but only issue + wake records exist. At 14:58-15:11 no run was active: .dev/state.json events_path=null/run_dir=null, run 20261202_142407 stopped 14:26:23.203Z, and the next run 20261202_151832 started 15:18. record_runtime_event returns early when self.events_path is None (dev-loop.py:2352), so dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake were never written for this occurrence. Already tracked as issue-6e2d7b91e7d9 / issue-0498cbef4ef3.
- occurrences stays empty: the terminal result (success, 775.542s, generation 974) is never attached. dev-loop.py:3926 suppresses repeats of the same wait_id via reported_wait_ids, and build_friction.record_wait_incident's issue_occurrence path (build_friction.py:166-169) is never reached again.

POLICY NOISE / CORPUS
- 424 game-dll timing samples in .dev/build-timings/game-dll-*.json: p50 39.2s, p75 122.1s, p90 326.8s, max 1086.1s; 165/424 (38.9%) exceed the flat 60s budget. This attempt (775.5s) is above p90, so it is a genuinely slow build, but the 60s threshold fires on nearly two fifths of all DLL builds regardless.
- Brain now holds 410 build-friction issues, 377 "Wait over budget", 336 game-dll-build wait issues (314 in_review, 21 new, 1 assigned). Dedupe is per exact wait_id (build_friction.py:144-169), so each distinct occurrence intentionally creates a new issue; this is the systemic noise already tracked under issue-9a4503f6ed68.

ROOT CAUSE OF THIS SLOW BUILD (observed vs inferred)
- Direct observation: compile 577.4s dominated by three ~276-292s navigation/server TUs, max queue wait 291.6s; link 100s; ~42s dev-loop publish overhead; host CPU ~99-100% and free memory collapsing to ~16 MiB with worker capacity flapping 1<->2.
- Inference (not proven by aligned runtime samples): concurrent host work plus the 2-worker cap starved the third nav TU, and the link/publish tail ran under the same pressure. Do not claim a specific competing process without a matched workload sample.

RECOMMENDATION (not claimed here)
- Keep in_review. Do not raise or lower the 60s budget here; a measured per-class budget needs human approval.
- Reuse the existing systemic issues instead of opening duplicates: issue-6e2d7b91e7d9 / issue-0498cbef4ef3 (dev-loop drops wait/watcher events when no run journal), issue-6e08d89b55e3 (reason stores raw truncated worker output), issue-84c584957e65 (late reviewer-wake delivery), issue-9a4503f6ed68 (automatic over-budget wait issue policy), and the build-stage accounting work in issue-136d4553ff92.
- Attribution next step: record the in-flight build_attempt_id and target generation in wait evidence, append the terminal result as an occurrence instead of suppressing it, and persist a human-readable phase line (not the last 240 chars of a JSON row) as reason; verify all three in a journal from a build that has an active run.

Confidence: high (pinned attempt JSON, 727-sample resource JSONL, state.json request result, wake queue/claim/launch events, 424-sample timing corpus). No source, build, test, or runtime behavior changed.

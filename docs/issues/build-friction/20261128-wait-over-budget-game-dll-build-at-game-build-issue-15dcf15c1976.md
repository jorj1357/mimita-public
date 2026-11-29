# issue-15dcf15c1976: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T00:12:34.821Z — build-wait-reviewer

related_build: game-dll-20261128T235740944493Z-43cb66
related_run: 20261128_235837

## Review (reviewed)

### 2026-11-29T00:12:58.199Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-d5dceb453a3e), 2026-11-29T00:10-00:14Z. Read-only: no source edit, no build/test requested by this agent, no fix/close/proof claimed.

VERDICT: reviewed — the 60 s wait was a real long build in progress, not a wedged wait. Acceptance for this wait occurrence is met (wait_id, stage, reason, elapsed, request id, evidence, one reviewer wake). This occurrence also exposes two already-tracked defects: the unreadable `reason` field (issue-6e08d89b55e3) and the fixed 60 s wait->issue policy/one-issue-per-wait_id duplication (issue-cd4419a21129). The attempt ultimately FAILED at 701 s with a masked cause under severe host resource pressure.

DIRECT OBSERVATIONS (journal + artifacts; attempt game-dll-20261128T235740944493Z-43cb66)
- Wait event: dev-loop.wait.over_budget for wait_id `game-dll-build:2026-11-28T23:57:40.930Z`, kind game-dll-build, stage game_build, elapsed 60.092 s, budget 60.0 s, created=true, issue issue-15dcf15c1976, in `logs/2026-11-28/20261128_235837/dev-loop/events.jsonl`. Issue created_utc 2026-11-28T23:58:41.105Z.
- Reviewer wake: dev-loop.wait.reviewer-wake, queued=true, adapter=codex, exactly one for this wait_id. Acceptance "reviewer wake queued exactly once" is satisfied.
- `reason` is a mid-JSON tail, not a human stage: `360.401,"build_attempt_id":"game-dll-20261128T235740944493Z-43cb66",...}`. Root cause already filed in issue-6e08d89b55e3: `_record_game_build_output` (devscripts/dev-loop.py:3129-3131) sets `game_build_detail = line.rstrip()[-240:]` for every worker line; `check_wait_budget` (devscripts/dev-loop.py:3912) reuses it as `reason`. This occurrence is added there as new evidence.
- Build state at the 60 s wait: phase=compile, 8 active TUs queued; host CPU 86.6 %, ~1.2 GB RAM free, RobloxPlayerBeta ~22.4 % whole-host. No sign of a hang at 60 s.
- Build outcome (summary .dev/build-timings/game-dll-20261128T235740944493Z-43cb66.json): success=false, completed 2026-11-29T00:09:21.914Z, total_seconds 700.97, worker_total_seconds 686.323, compiled 19, exit_code 4294967295, failed_phase "" (empty), worker_error == the worker output tail (packet-codegen line + `[GAME BUILD]` banner), so the actionable failure cause is NOT recorded. Postmortem: note budget 240 s, class over-2x, overrun 460.97 s.
- Duplicate-policy observation: `devscripts/build_friction.py:143-200` deliberately keys one issue per wait_id (bypasses `_existing` title dedup). The same journal already records the next over-budget wait issue-889425ffe841 (attempt game-dll-20261129T001038427017Z-c5290d, elapsed 60.161 s), so the recurrence is ongoing.
- Minor naming: issue evidence `build_id` = 2026-11-28T20:17:44.094847Z is the latest EXE build id, not the DLL attempt; evidence `generation`=852 while the terminal result reports generation 851. Not material to the wait, flagged for the observability umbrella.

RESOURCE EVIDENCE HANDOFF (required format; see AGENTS.md). Source: .dev/build-timings/game-dll-20261128T235740944493Z-43cb66.resource.jsonl (+ .resource.json), 620 x 1.0 s samples, 2026-11-28T23:57:40.944Z -> 2026-11-29T00:09:21.881Z, duration 700.937 s. Host logical_cpu_count = 12.
- Host CPU: mean 93.045 %, peak 100.0 % (median 94.96 %). Memory used median 92 %, max 99 %; minimum available 143,810,560 B (~137 MiB).
- Per-process CPU, whole-host avg/max (and per-logical avg = whole x 12), computed across the 620 samples:
  - RobloxPlayerBeta.exe PID 9212 role=other (NOT checkout): 19.242 % / 30.730 % whole (≈230.9 % / 368.8 % of one logical CPU). Running since 2026-11-28 18:03 local.
  - mimita.exe PID 16776 role=mimita, path C:\mimita-v9\.dev\builds\2026-11-28T20-17-44.094847Z\mimita.exe, started 18:58:37 local: 8.609 % / 10.211 % whole (≈103.3 % / 122.5 % per-logical).
  - cc1plus.exe role=compiler_linker (the build's own compilers): 0.674 % / 7.490 % whole (≈8.1 % / 89.9 % per-logical) — the build was starved of CPU.
  - Editors/agents aggregate (opencode.exe, OpenCode.exe, Code.exe): roughly 9-10 % whole across multiple instances.
- Concurrent build phase: compile (8 active TUs) at the wait moment; final sample phase=failed.
- Where the exact live mode/workload is unknown: resource_sampling.runtime_alignment.status=unavailable (reason fresh_server_and_client_journal_evidence_not_matched); reported_mode/reported_map empty, reported_npcs 0, dev-loop launch mode=59, no live server process. So this is NOT matched same-run frame/tick evidence.

INFERENCES (labeled, not proof)
- The 60 s budget that triggered this issue is far below the attempt's own note expectation (240 s), and the attempt ran 701 s, so the wait was legitimate. The 60 s trigger is fixed (`WAIT_ISSUE_SECONDS`, devscripts/dev-loop.py:114) and ignores note expected_seconds; this is the policy mismatch tracked by issue-cd4419a21129.
- Severe host CPU/memory saturation plus near-zero compiler CPU is consistent with the build being starved and then terminated (exit_code -1 with empty failed_phase). An OOM/termination cause is plausible given ~137 MiB minimum free RAM, but is UNKNOWN — there is no matched baseline and no terminal diagnostic.

UNKNOWNS
- Exact failure cause of attempt 43cb66 (exit -1, empty failed_phase, no diagnostic).
- Whether resource pressure caused the failure vs. only lengthened it.
- Exact live mode/player/NPC/frame workload during the build (runtime alignment unavailable).

CROSS-LINKS / NEXT STEPS (report only; not implemented here)
1. issue-6e08d89b55e3 (unreadable wait reason) — this occurrence appended as fresh evidence; smallest fix is to keep a bounded human stage/summary in `game_build_detail` instead of the raw last-240-char line, while preserving the raw line in the runtime event.
2. issue-cd4419a21129 (wait policy + one-issue-per-wait_id) — this recurrence (plus issue-889425ffe841 already created) confirms the duplication; needs a build-coordinator/human decision on canonical issue and budget-vs-note.
3. issue-136d4553ff92 (build observability umbrella, owner build-coordinator) — resource sample + masked-failure (exit -1, empty failed_phase) evidence appended for the terminal-cause gap.
4. The masked failure cause (empty failed_phase / exit -1 / error=worker tail) is the first missing step for root-causing the actual build failure; recommend a bounded terminal-diagnostic capture before new tests.

PROOF / ACCEPTANCE: Wait event + issue record + single reviewer wake all present, so the stated proof expectation for this observability-friction record is satisfied. No runtime/behavior proof applies. Confidence: high on wait/build/resource facts (journal, summary, 620-sample sidecar); medium on the starvation inference; low/unknown on failure cause and live workload.

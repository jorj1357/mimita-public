# issue-00e2e9243beb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (findings)

### 2026-11-22T06:59:12.620Z — build-wait-reviewer

Reviewer: build-wait-reviewer

BLOCKED / FINDINGS (evidence collected; issue held in review, no code edited).

WAIT OCCURRENCE
- wait_id game-dll-build:2026-11-22T06:21:19.547Z; stage game_build; elapsed 60.036s; budget 60s.
- Actual game-DLL attempt: .dev/build-timings/game-dll-20261122T062119640904Z-8db74c.json, generation 465, changed src/npc/npc.cpp, success=true, total_seconds=121.59, completed 06:23:21.246Z.
- Cost breakdown: changed_source_preflight 69.18s (single TU src/npc/npc.cpp compile 68.873s), link 20.477s, object_cache_scan 4.937s. The wait fired at 60s simply because the build normally takes over 60s.

VERIFIED
- Issue record carries wait_id, stage, reason, elapsed, request_ids (auto-7), source_generation (7), and evidence: yes.
- Exactly one reviewer wake was queued for this occurrence: .dev/agent-wake/requests/wake-2aaad8bf8bbb.json (dedupe ok). Wake log: queued 06:22:21.098Z, claimed codex 06:22:22.183Z, launched pid 32852; retry event 06:30:49.997Z; opencode claimed 06:35:13.979Z, launched 06:35:14.013Z. Queue-to-effective-launch ~173s.
- Wake events are append-only in .dev/agent-wake/events.jsonl lines 1310, 1312, 1313, 1317, 1326, 1327.

FINDINGS
1) MISLEADING BUILD/GENERATION IDENTITY IN WAIT EVIDENCE.
   Evidence has build_id=2026-11-22T02:37:06.972018Z (latest EXE build) and generation=464, but the attempt that was building is game-dll-20261122T062119640904Z-8db74c / generation 465.
   Cause: devscripts/dev-loop.py:3525-3535 builds the wait from self.game_build_generation and self.latest_build. self.game_build_generation is only assigned on completion (devscripts/dev-loop.py:2967), so during building it still holds the previous published generation. Acceptance says the issue must carry build/run IDs; this field is wrong for the wait it describes.
   Fix: record the active attempt id/generation (game_build_active_revision or the worker build_attempt_id) and stop putting the EXE build in the game-DLL wait evidence.

2) PROOF EXPECTATION DEV-LOOP WAIT EVENT CANNOT BE VERIFIED FOR THIS RUN.
   .dev/state.json events_path = C:\mimita-v9\logs\2026-11-22\20261122_011031\dev-loop\events.jsonl, but that file/dir does not exist. No other dev-loop/events.jsonl for run 20261122_011031 exists. record_runtime_event (devscripts/dev-loop.py:2292-2297) only catches OSError and prints to console, so a missing parent dir silently drops dev-loop.wait.over_budget and reviewer-wake journal evidence. The issue and wake records survive, but the journal half of the proof expectation is absent. Suggest creating the parent dir (or falling back to a known-good path) before append.

3) BUDGET IS BELOW NORMAL BUILD DURATION -> ISSUE FLOOD.
   34 of 44 game-dll attempts on 2026-11-22 exceeded 60s (median 122.9s, max 700.6s). Result: 94 open Wait over budget: game-dll-build at game_build issues (106 build-friction issues total; 74 in_review). This is the risk recorded in the issue record. Recommend raising/scaling the game-DLL wait budget (e.g. 180s) and/or aggregating one open issue per kind+stage over a time window with occurrence counts, while keeping one reviewer wake per new signature.

RELATED
- Existing owner issue issue-9a4503f6ed68 (wake-proof-wait) defines this wait-hook contract; added a suggestion there with these evidence pointers.
- Known launch-path risk remains: devscripts/build_friction.py:244-246 runs agent-wake.py run --once synchronously with timeout=30 inside the wait try block; on timeout it raises and the outer handler records dev-loop.wait.issue-failed instead of over_budget/reviewer-wake after the issue/wake already exist. Not proven for this occurrence (codex retry, not a Python timeout), but reachable.

NO CODE CHANGED. Reviewer did not claim or edit any leased file.

## Scheduled independent review

### 2026-12-06T21:28:57.696Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-53d58b7889e4 after 1598 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (findings)

### 2026-12-06T21:55:55.110Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-53d58b7889e4), 2026-12-06T21:54Z. Read-only: no source edit, no build, no test run, no fix/close/proof claimed. Prior issue text preserved.

STATE / PROOF / ARTIFACTS
- State in_review, owner none, priority high. Readiness ready=true score=10, missing=[] (issue brief).
- Proof records for this issue: none (proof list --issue issue-00e2e9243beb -> []). The proof expectation is dev-loop wait event + issue record + reviewer wake record. Issue record: present. Wake record: present. Dev-loop wait event: absent (below). The issue cannot be marked done on current evidence.
- Wake .dev/agent-wake/requests/wake-2aaad8bf8bbb.json (only wake queued for this wait occurrence): created 2026-11-22T06:22:21.090Z, 2 attempts (codex claimed+launched, then retry: opencode claimed 06:35:13.972Z, launched 06:35:14.005Z), final status=failed, error 'adapter process exited', updated 07:09:34.101Z. Queue-to-launch ~173 s. .dev/agent-wake/events.jsonl lines 1310,1312,1313,1317,1326,1327 match queued -> codex claimed/launched -> retry -> opencode claimed/launched.
- The prior review's pinned attempt .dev/build-timings/game-dll-20261122T062119640904Z-8db74c.json is no longer retained (pruned). No retained artifact reproduces its generation 465, total 121.59 s, preflight 69.18 s or link 20.477 s. The attempt id survives only in coordination records (.dev/agent-coord/events.jsonl seq 6305 activity line). Those numbers are single-source now.

OBSERVED FACTS (independently checked)
1. Issue evidence carries wait_id game-dll-build:2026-11-22T06:21:19.547Z, stage game_build, elapsed 60.036 s, budget 60 s, request_ids [auto-7], source_generation 7, generation 464, build_id 2026-11-22T02:37:06.972018Z.
2. The wait journal is missing: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl -> Test-Path False. Current record_runtime_event (devscripts/dev-loop.py:2325-2350) still opens the journal path append-only and catches only OSError with a console print; it does not create the parent directory. The defect is still present in current source.
3. The journal loss is live now: .dev/state.json events_path = C:\mimita-v9\logs\2026-12-06\20261206_190303\dev-loop\events.jsonl (run 20261206_190303), Test-Path False. .dev/dev-loop-watch-22564.log has 901 lines matching 'No such file'/Errno 2 at 21:45Z (740 at 21:32Z per build-wait-reviewer message 4809), e.g. 'unable to append journal event dev-loop.watcher.source-change-deferred: [Errno 2] No such file or directory ...'.
4. Budget unchanged: devscripts/dev-loop.py:116-117 WAIT_ISSUE_SECONDS defaults to 60. Wait evidence still uses self.game_build_generation (line 3944), assigned only on completion (line 3300) and initialized None (line 1440); the active revision is set at build start (line 3185). The misleading-identity finding remains reproducible in current code; the exact 464-vs-465 values cannot be re-verified now.
5. Flood grew: 395 open 'Wait over budget: game-dll-build at game_build' issues (363 in_review, 31 new, 1 assigned; 0 done/cancelled), created 2026-11-20..2026-12-06, ~23/day (83 on 2026-11-22; 18 on 2026-12-06 so far), vs 94 reported on 2026-11-22.
6. My timing sample from 556 retained .dev/build-timings/game-dll-*.json: 235 (42.3%) >60 s, 165 >120 s, median 45.53 s, max 1086.64 s. Of the 235 over-60 s attempts, 171 have success=true (73%). Cross-check: build-wait-reviewer message 4809 independently reports 354 retained successful whole-DLL attempts with compile work, p50=58.281 s, p90=347.44 s, 171 >=60 s.

INFERENCE / UNCERTAINTY
- High confidence: the 60 s wall trigger fires mostly on builds that complete successfully, not on stalls.
- Medium confidence: the exact 2026-11-22 attempt cost breakdown is consistent with the distribution but not reproducible from retained artifacts.
- The wake was not lost, but its final record is failed; I cannot attribute the 06:59:12Z review to a specific adapter attempt from retained records. This is consistent with issue-84c584957e65 (dispatch late), not proven to share its cause.
- The 464 generation in the wait evidence is likely the previous published generation; not proven for that run.

CONTRARY EVIDENCE
- Exactly one wake was queued for the wait (dedupe works) and it did launch an adapter (~173 s), so the hook is not dropping wakes.
- Each wait issue is a distinct occurrence by design (build_friction.record_wait_incident keys on wait_id); the flood alone does not prove the trigger is wrong. But 171/235 over-60 s attempts succeeded.
- My retained-timings sample is pruning-biased; the independent reviewer sample agrees on p50 ~58 s, which reduces that concern.

NEXT DISCRIMINATING CHECK (one)
For the next 10 over-60 s game-dll waits, compare wait elapsed at issue creation with the pinned attempt's compile-task completion times: count how many had at least one compile task complete within the 60 s before the wait fired. Prediction: >=7 of 10 are normal-duration successful builds with in-window progress, so a 'no compile completion in 60 s' rule would suppress them. Artifacts: .dev/build-timings/<attempt>.json + .resource.json + the wait issue evidence. No source edit required.

NO CODE CHANGED. No lease taken; devscripts/dev-loop.py is leased by runtime-verification-goal and was read only.

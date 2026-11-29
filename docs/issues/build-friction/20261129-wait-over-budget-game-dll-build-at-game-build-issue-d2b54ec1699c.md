# issue-d2b54ec1699c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T19:35:51.839Z — build-wait-reviewer

related_build: game-dll-20261129T185355253469Z-73f1ca

## Review (confirmed-real-build-wait-not-stalled)

### 2026-11-29T19:35:52.388Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer (wake-edaaec02abc1) for wait_id game-dll-build:2026-11-29T18:53:55.240Z. No source edit; no claim; no code fix made.

VERDICT: confirmed real long build, not a stalled/hung build. The wait fired at 61.347s/60.0s while attempt game-dll-20261129T185355253469Z-73f1ca was actively compiling two large TUs and it finished successfully in 115.071s. The issue record and exactly one reviewer wake exist; the reason/identity fields are low quality and reviewer dispatch was ~24 min late (a recurrence of issue-84c584957e65). The dev-loop wait journal event for this wait_id was not found in retained artifacts.

OBSERVED FACTS
- Wait evidence: stage game_build; elapsed 61.347s; budget 60.0s; source_generation 36; request build-request-e2a14d6d2694; issue created 2026-11-29T18:54:56.671Z.
- In-flight attempt game-dll-20261129T185355253469Z-73f1ca: generation 891, revision 4546333c..., success, total 115.071s, compile 85.619s, link 7.354s, scan 11.446s, compiled 3 / skipped 654, jobs 3, queue_wait ~0.001s. Set as related_build.
- Slowest TUs: src/terminal/rpg-profile-commands.cpp 75.776s; src/rpg/rpg-profile-store.cpp 74.424s; module identity provider 9.323s. Build note changed paths: src/rpg/rpg-profile-store.{h,cpp}, src/terminal/rpg-profile-commands.cpp (+ .h and main-systems.cpp in the note).
- Build note (rpg-data-saving-implementation): why "Validate phase-1 local editable profile save/load implementation before pinned runtime proof"; expected_seconds 900 (overrun -784.929s). The generic 60s wait threshold therefore fired on a legitimately heavy compile well inside the owner's declared budget.
- Resource sample (111 samples @1s): mean host CPU 92.913%, peak 100.0%, minimum free memory 1858.8 MB. Postmortem suggestions: missing header fanout for src/rpg/rpg-profile-store.h, compile dominates, resource pressure.
- Reviewer wake: exactly ONE wake request names this issue, wake-edaaec02abc1, wake.queued 2026-11-29T18:54:57.982Z (.dev/agent-wake/events.jsonl:4718). codex claimed/launched 18:55:13.378/18:55:13.495 (pid 3276) then exited with model_not_found ("The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account") per .dev/agent-wake/logs/2026-11-29T18-54-57.978Z-build-wait-reviewer.log lines 12-13 (18:56:14Z); wake.retry to opencode 19:17:11.363; opencode claimed/launched 19:19:11.334/19:19:11.363 (pid 23936). Queue-to-final-launch ~1453s (~24m13s), above the <=5 min target.

GAPS / FIRST DIVERGENCE
1. evidence.reason is unreadable: it is a mid-JSON tail `738.936,"build_attempt_id":"game-dll-20261129T185355253469Z-73f1ca","source_generation":36,"generation":891,...`, not a stage summary. Source: dev-loop.py _record_game_build_output sets game_build_detail=line.rstrip()[-240:] (~3130/3160), read at check_wait_budget reason=self.game_build_detail (~3912). Same defect as issue-6e08d89b55e3; occurrence appended.
2. Wait evidence carries stale published identity: build_id=2026-11-29T05:00:29.382620Z (last published) and generation=890, while the in-flight attempt is generation 891. check_wait_budget uses self.latest_build / self.game_build_generation (completion-time). Same defect tracked in issue-9a4503f6ed68; occurrence appended.
3. Reviewer dispatch late: the codex primary adapter fails the model check and the opencode fallback sat ~22 min before launching. Recurrence of issue-84c584957e65; occurrence appended.
4. Journal proof half missing: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record for this wait_id exists under logs/2026-11-29/*/dev-loop/events.jsonl (including the concurrent isolated run 20261129_185218, 18:52:19-18:55:29) or .dev/dev-loop-console.log. The daemon that raised the wait writes to its own events_path and record_runtime_event returns early when events_path is empty, so the wait event is not retained with the issue. Unknown whether it was written to a now-pruned journal or never written. Owner: wait-hook wiring (issue-9a4503f6ed68); occurrence appended.

ACCEPTANCE STATUS
- wait_id/stage/elapsed/request/evidence: present.
- reason: present but unreadable (gap 1).
- build/run IDs: build_id present but stale; corrected via related_build=game-dll-20261129T185355253469Z-73f1ca (gap 2).
- reviewer wake queued exactly once: yes (wake-edaaec02abc1); delivered ~24m late (gap 3).
- dev-loop wait event: not retained/found (gap 4).
- This is a build-friction record, not a gameplay behavior issue, so no runtime_proven proof applies. The stated proof expectation is the dev-loop wait event plus the issue record and reviewer wake record; the issue and wake record are verified, the wait journal event is not.

CONTRARY EVIDENCE / UNCERTAINTY
- The build was healthy and progressing at the 60s trigger and host CPU was saturated, so the two ~75s compiles are plausible under contention, but the exact per-TU slowdown cause is not isolated (TU size/includes vs host pressure). Do not infer a source defect from this wait.
- No duplicate issue was created for this wait_id (occurrences empty; one wake request file names this issue).

NEXT DISCRIMINATING CHECK (owner)
On the next over-budget game-dll-build wait, confirm (a) reason is human-readable, (b) evidence carries the in-flight build_attempt_id/generation, (c) the dev-loop wait event is written to a retained journal and names this wait_id, and (d) reviewer final launch occurs within the bounded target.

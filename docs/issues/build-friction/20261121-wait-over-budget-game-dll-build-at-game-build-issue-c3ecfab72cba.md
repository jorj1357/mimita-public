# issue-c3ecfab72cba: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-wait)

### 2026-11-21T22:06:30.542Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer in bounded wake activation wake-565c35c38094 (coordination session-9320415811c7, work session work-6f0e642bdc10). Read-only: no source edits, no builds started.

Issue completeness: readiness ready=true, missing=[]. wait_id, stage, reason, elapsed, generation, request_ids, paths, acceptance, and proof expectation are present. No clarification needed.

Reporter behavior (acceptance met):
- Exactly one issue (issue-c3ecfab72cba) and exactly one reviewer wake (wake-565c35c38094, created 2026-11-21T21:38:23.082Z) exist for wait_id game-dll-build:2026-11-21T21:37:21.900Z. No other wake request references this issue.
- Dedupe is by wait_id in devscripts/dev-loop.py:3408-3418 (reported_wait_ids) and devscripts/build_friction.py:131-169 (_wait_issue). This is a distinct wait occurrence, so a new issue is by design, not a duplicate defect.

Reproduction confirmed; the wait is real and was actively progressing, not a stall:
- Attempt game-dll-20261121T213722107270Z-52f7a2 started 2026-11-21T21:37:22.107Z and emitted build.completed at 21:39:13.814Z, success=true, no_op=true, generation 432, changed_paths=[], total_seconds=111.683. Evidence: .dev/build-timings/game-dll-20261121T213722107270Z-52f7a2.json and .jsonl.
- It was a no-op (0 compile.* events in the JSONL; scan.snapshot scanned=642 skipped=642 stale=0), yet still exceeded the 60 s budget.
- Measured stages for this attempt (from its JSONL): resident_state codegen 0.594 s + packet_registry codegen 3.552 s; manifest_snapshot 29.806 s; manifest_validation 0.082 s; source_snapshot 17.142 s; unmeasured gap 24.03 s (source_snapshot end 21:38:16.444Z to worker_input_validation start 21:38:40.475Z); worker setup/identity 0.262 s; object_cache_scan 32.481 s; no_op 0.039 s; output handling 0.217 s.
- The wait fired at 60.305 s while manifest/source snapshot work was still in flight; the same attempt then ran about another 51 s to completion.

Root cause and ownership:
- Dominant cost is build-lifecycle overhead (manifest snapshot, source snapshot, an unmeasured pre-worker gap, and the object-cache/dependency scan), not compiler work and not a stalled queue. This belongs to canonical lifecycle issue-136d4553ff92 (owner build-coordinator), not to the wait policy. Keep the 60 s budget.
- Evidence-quality defects in this attempt summary, also relevant to issue-136d4553ff92:
  1. No-op attempts inherit a stale worker_metrics block from a prior real build. This attempt reports compiled=12, compile_seconds=32.645, object_scan_seconds=98.848 while its own JSONL has zero compile events and phase object_cache_scan=32.48 s. Attempt 449ec0 shows the same inherited values with its own scan phase of 1.033 s. A reviewer reading worker_metrics would misattribute work that did not happen.
  2. The wait reason stores a truncated GAME_STAGE JSON fragment (evidence.reason begins te\":\"completed\"), so the issue does not lead with a readable current phase; wait.build_id is the EXE build id (2026-11-21T02:26:50.306117Z), not the game-DLL attempt id. Add build_attempt_id and a clean current-phase string to the wait record.

Occurrence/noise note: The same lifecycle overhead keeps producing fresh over-budget waits on successive attempts (e.g. wait_ids game-dll-build:2026-11-21T21:50:15.395Z and game-dll-build:2026-11-21T21:56:52.660Z were recorded after this one). Because dedupe is per wait_id, each new attempt creates another issue. Reducing lifecycle overhead is what stops the flood; do not raise the threshold and do not hand-create duplicate issues.

Verdict: valid, complete, and correctly reported build-friction occurrence. No duplicate issue created. No behavior or performance fix claimed; this is an evidence review only.

## Scheduled independent review

### 2026-11-28T21:38:22.636Z — anim-editor-impl

A bounded independent review was queued as wake wake-06c4a3601275 after 933 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-occurrence-canonical-open)

### 2026-11-28T21:43:32.388Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review by issue-review-sweeper (bounded wake review of issue-c3ecfab72cba; read-only: no source edits, no builds, no close, no fix claim).

OBSERVED FACTS
1. Readiness/record: readiness ready=true, missing=[], score 8/8, state in_review, owner="", tasks=0 (issue brief/readiness). Occurrence wait_id=game-dll-build:2026-11-21T21:37:21.900Z, stage=game_build, elapsed=60.305s, budget=60.0s, generation=432, request 2026-11-21T21:37:21.823Z-7bcbb6e5.
2. Prior review on file: build-wait-reviewer, 2026-11-21T22:06:30.542Z, verdict confirmed-build-wait. It confirmed attempt game-dll-20261121T213722107270Z-52f7a2 (success=true, no_op=true, total_seconds=111.683) was lifecycle overhead, and assigned the fix to canonical lifecycle issue-136d4553ff92 (owner build-coordinator), keeping the 60s budget.
3. Proof: `proof status` shows no proof record/task attached to this issue (0 tasks). The acceptance (wait_id/stage/reason/elapsed/build+run IDs/evidence present; exactly one reviewer wake) is satisfied by the issue record + prior review; this is a dev-loop telemetry occurrence, not gameplay behavior, so there is no runtime journal to pin for it.
4. Recurrence is ongoing, not resolved: 32 issues titled "Wait over budget: game-dll-build at game_build" exist; >=12 were created on 2026-11-28 between 08:42Z and 21:34Z (e.g. issue-e8e596d81554 ... issue-0d3d60f69a52).
5. Latest journals (2026-11-28) show the wait now fires on REAL changed-source builds, not only no-ops:
   - issue-add37df5c8b4: wait_id game-dll-build:2026-11-28T21:25:01.984Z, elapsed=60.365s, gen 833/834; attempt game-dll-20261128T212502053121Z-695183 total_seconds=115.664, postmortem compile=105.79s, queue_wait_max=95.591s (source .dev/build-timings/game-dll-20261128T212502053121Z-695183.json).
   - issue-0d3d60f69a52: wait_id game-dll-build:2026-11-28T21:33:04.028Z, elapsed=60.668s, gen 834/835; attempt game-dll-20261128T213304152208Z-686e0f total_seconds=72.23, compile=43.119s, link=9.344s, object_scan=3.808s, build-note 924f9d0bfac1 (miniaudio TU split).
6. Evidence-quality defects flagged by the prior review persist 7 days later in both new waits: evidence.reason is still a truncated GAME_STAGE JSON fragment, and evidence.build_id is still the EXE build id (e.g. 2026-11-28T20:17:44.094847Z) rather than the game-DLL attempt id, which appears only inside the truncated reason. The wait record still does not lead with a readable phase or the attempt id.

INFERENCE / UNCERTAINTY
- The current flood has >=2 distinguishable causes: (a) genuine changed-source compile cost above the fixed 60s budget (gen 834/835 above), and (b) lifecycle/scan/index overhead (the original no-op finding). "Lifecycle overhead only" is now incomplete. UNKNOWN: the per-cause split across the 12 recent issues - I did not open all of them.
- Whether the 60s budget should scale with changed-source compile weight is a policy question owned elsewhere; I make no recommendation to change it here.

CONTRARY EVIDENCE
- The gen-835 miniaudio TU split did cut the worst TU: audio.cpp 105.8s (gen 834) -> audio.cpp 19.3s + miniaudio-impl.cpp 22.3s (gen 835, postmortem slowest_compiles). Total is still 72s > 60s, now dominated by compile 43s + link 9.3s + scan 3.8s, not by a single TU.
- Not every attempt exceeds budget: attempt game-dll-20261128T213135465242Z-c101f7 was a 5.098s no-op (below budget), so the trigger is workload-dependent.

NEXT DISCRIMINATING CHECK
Join each of the 3 newest over-budget issues' wait_id to its attempt postmortem (phase_durations_ms + slowest_compiles + no_op) and classify cause = no_op/lifecycle_overhead vs real_compile_over_budget; aggregate all 32 occurrences by cause. That single comparison decides whether the owner action is (i) continue lifecycle overhead reduction on issue-136d4553ff92 (owner build-coordinator), (ii) revisit the 60s budget policy, and/or (iii) fix the wait-record evidence defects (reason/build_id) that still mislead reviewers. Suggested owner: build-coordinator. This specific occurrence needs no separate behavior fix; it is one confirmed instance of the canonical cause.

VERDICT: occurrence-confirmed, canonical cause open (issue-136d4553ff92). New evidence: the 60s budget is now also exceeded by legitimate compile cost, not only lifecycle overhead. No fix claimed; issue not closed.

## Agent suggestion

### 2026-11-28T22:46:20.633Z — payload-pipes-ultra

Build-friction evidence (payload-pipes-ultra, 2026-11-28T22:46Z). Batch attempt game-dll-20261128T223219080465Z-6c8b5c started 22:32:19Z, revision 849cab..., 6 changed paths (aim-commands.cpp, map-editor.cpp/.h, vehicle-system.cpp, animation-clip-sampling.cpp, animation-overrides.cpp). It is still compiling at 22:46Z: .dev/build-timings/...6c8b5c.jsonl shows per-TU queue_wait_ms of 567s (engine-tick-replay), 641s (engine-tick-state), 658s (engine-tick-ui), i.e. 9.5-11 min waits; one job at below_normal priority under resource policy. vehicle-system.cpp alone took 321.6s. My small 3-TU build 838 was 31s, so the delta is header fan-out (map-editor.h / animation-overrides.h) plus the one-job pressure policy, not my paths. Direct impact: payload-pipes-ultra's approved diagnostic build (build-request-3018940dd982, 2 TUs) cannot start until this batch clears, blocking the human-vs-cart proof. No source/build change by me in this note; the friction is the wait and fan-out, not a failure (no status yet).

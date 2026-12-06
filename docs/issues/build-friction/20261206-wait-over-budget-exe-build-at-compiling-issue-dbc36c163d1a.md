# issue-dbc36c163d1a: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (confirmed)

### 2026-12-06T01:33:14.507Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer, read-only). Verdict: CONFIRMED — true positive of the known wait-policy friction, not a new root cause and not a wait-detector bug. Consolidate; do not duplicate.

Verified occurrence (journal logs/2026-12-06/20261206_002739/dev-loop/events.jsonl):
- dev-loop.wait.over_budget DEV_RUNTIME_f43ceadbb0db46d2bcf526da93b218e8 at 2026-12-06T01:10:31.399Z: wait_id exe-build:52:2026-12-06T01:09:01.682Z; kind exe-build; stage compiling; reason "compiling 0/0"; elapsed 61.468s; budget 60.0s; build_id 2026-12-05T18:06:42.732797Z; generation 52; source_generation 54; request_ids ["2026-12-06T01:09:00.817Z-ff4a0c8b:mode3:cold"]; created=true -> this issue.
- dev-loop.wait.reviewer-wake DEV_RUNTIME_363c9f0d857c41889cfb19def1aca25e at 2026-12-06T01:10:31.398Z: queued=true, wake-cf07332c558e.
- Exactly one over_budget event and one direct reviewer wake for this wait_id: acceptance "one visible issue + one reviewer wake" is met.

Actual build outcome (journal + .dev/build-timings/exe-build-20261205T200901-6687d772.resource.json):
- In-flight attempt exe-build-20261205T200901-6687d772; worker_timing.build_script_seconds 64.312, total_seconds 74.843; dev-loop.build.completed at 2026-12-06T01:10:38.688Z with error="" (published). The waited-on build was actively progressing and published ~7s after the wait tripped; it was not wedged.
- source_generation_start 52 -> end 55 with source_changed_during_build=true: the source tree was being edited during the build.

First divergence (policy, not detector): the fixed 60s one-size WAIT_ISSUE_SECONDS in dev-loop.py check_wait_budget is below the normal EXE compile cost for this attempt (build script 64.312s), so a healthy build crosses it. This is the same known defect tracked at issue-9a4503f6ed68 (signature-deduped, per-stage, progress/stall-based budgets); do not re-litigate here. No code fix claimed.

Resource context (correlation, not proven cause): 61x1s samples, mean host CPU 96.753%, peak 100%, minimum available memory 2,916,012,032 B (~2.72 GiB) while a live server (vehicle_freeplay; 0 NPC / 0 players) and client (89.3 FPS, 70/90 frames over the 4.17ms budget) were running. The host was saturated during the EXE build. No matched pre-build baseline, so this is context only.

Two known evidence defects recur here; both already tracked, so no duplicate filed:
- reason "compiling 0/0" is non-informative: build.py writes compile progress with compiled=0 and no total (build.py:1127 and :1165), and dev-loop.py:4137 formats "compiling compiled/total", so the wait reason carries no TU/progress. Same reason-attribution defect as issue-6e08d89b55e3.
- provenance: evidence.build_id=2026-12-05T18:06:42.732797Z is state.latest_build (the prior published artifact), not the in-flight attempt exe-build-20261205T200901-6687d772; generation 52. The real attempt id appears only in .dev/build-timings. Recommend recording the in-flight attempt id when kind=exe-build.

Side note (not a second wake for this issue): the later 2026-12-06T01:28:34Z reviewer-wake for another wait (game-dll-build, issue-bf28dc8a2793) re-emitted this wait's prompt text in its launch_result (same wait_id and log 01-10-07.583Z) because agent-wake.py run --once reported an earlier/pending wake; the new wake-05525c592471 was separately queued. launch_result observability noise only.

Acceptance fields: wait_id, stage, reason, elapsed, build/run IDs and evidence present; readiness score 10, no missing fields. Required and forbidden events: over_budget + reviewer-wake present exactly once for exe-build:52, no duplicate issue/wake.

Next discriminating check: none needed for the wait signal (working as designed). Useful follow-ups belong to issue-9a4503f6ed68 (wait policy) and issue-6e08d89b55e3 (reason text). No source edited; no build/run started; no fix claimed.

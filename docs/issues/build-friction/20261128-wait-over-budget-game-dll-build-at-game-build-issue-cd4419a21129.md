# issue-cd4419a21129: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-28T23:31:59.686Z — build-wait-reviewer

related_build: game-dll-20261128T231057272362Z-0ccacd
related_run: 20261128_225058

## Review (reviewed)

### 2026-11-28T23:32:05.700Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: reviewed — the wait is a legitimate long build, not a wedged/hung build. The 60 s wait budget fired at 60.163 s while build attempt `game-dll-20261128T231057272362Z-0ccacd` was still compiling. No distinct defect in the build itself; the actionable friction is the wait-budget policy and the one-issue-per-wait_id duplication.

DIRECT OBSERVATIONS (journal + artifacts)
- Wait event: `dev-loop.wait.over_budget` at 2026-11-28T23:11:59.173Z in `logs/2026-11-28/20261128_225058/dev-loop/events.jsonl`; wait_id `game-dll-build:2026-11-28T23:10:57.204Z`, kind game-dll-build, stage game_build, elapsed 60.163 s, budget 60.0 s, budget source `note`, created:true.
- Reviewer wake: `dev-loop.wait.reviewer-wake` same journal, same second; queued:true, adapter codex, issue issue-cd4419a21129 — exactly one wake for this occurrence, so the acceptance "reviewer wake queued exactly once" is met.
- Build outcome: `dev-loop.game-build.result` at 2026-11-28T23:22:00.054Z status ok, generation 845, build_attempt_id `game-dll-20261128T231057272362Z-0ccacd`, compiled 90, skipped 562, compile 642.431 s, link 9.663 s, total 662.375 s; `dev-loop.game-generation.ready` published 23:22:00.903Z. Translation units kept completing from 23:11 through 23:21:48, so the build was progressing, not stuck. `attempt_timeout_seconds` was 1080 and was never approached.
- Postmortem `.dev/build-timings/game-dll-20261128T231057272362Z-0ccacd.json`: expected 60 s (source `note`), overrun 603.272 s, class over-5x; queue_wait_max 620.546 s, queue_wait_mean 381.391 s, jobs 9; slowest TUs engine-tick-net 350.648 s, engine-tick-camera 344.543 s, terminal 344.217 s, scenario-recorder 329.863 s, vehicle-system 326.437 s.
- Host samples recorded for this attempt: mean host CPU 82.32 %, peak 99.92 %, minimum available memory 115.3 MB (633 × 1 s samples). These are direct host samples only.
- Build notes attached to this attempt: payload-pipes-ultra expected_seconds 60 (generated files only); animation-m2m3 expected_seconds 240 (changed header `src/entities/animation-procedural-solver.h`, `header_fanout` null). Postmortem suggestion: "A header changed without a recorded fanout."
- Duplicate pattern (direct): same-title issues already created for other wait_ids within ~40 min — `issue-2895d4f8e677` (wait 23:27:27), `issue-7cfb3cc70123` (23:24:11), `issue-34c115c3070f` (22:51:10), plus many older `in_review`. `devscripts/build_friction.py:143-200` deliberately keys uniqueness on wait_id only (`_wait_issue` lines 131-140; docstring "A new wait gets another issue even when its stage and reason are identical") and bypasses the `_existing(store, title)` dedup used for other findings.

INFERENCES (labeled)
- The 60 s budget came from the shortest attached note (`source: note`, expected 60 s) even though this attempt recompiled 90 TUs, so an ordinary multi-minute rebuild is flagged as friction at 60 s. That is current-policy behavior, not evidence of a hang.
- Peak CPU ~99.9 % and ~115 MB free memory show the host was near its limit; whether that lengthened this build is UNKNOWN because runtime-aligned samples are unavailable (gap below). Do not treat it as cause.

UNKNOWNS
- `build_resource_sampling.runtime_alignment.status = unavailable`; `matched_prebuild_resource_baseline`, `host_commit_charge_and_limit`, and `journal_aligned_live_mode_workload_and_frame_tick_metrics` are unavailable, so there is no matched live mode/workload. Tracked by gap_key below.
- Whether to raise/derive the wait budget from expected_seconds plus live progress is a shared-authority/human policy decision.

FIELDS / ACCEPTANCE
- Readiness: ready=true, missing=[]. `related_build` and `related_run` were empty; this review sets them to `game-dll-20261128T231057272362Z-0ccacd` and `20261128_225058`. Required acceptance data (wait_id, stage, reason, elapsed, build/run IDs, evidence) is now present, and the single reviewer wake is confirmed.

RECOMMENDED NEXT STEP (not implemented here; shared build/coordination path needs an owner and human/root decision)
1. Dedup/flatten over-budget wait reporting: one canonical issue per (kind, stage, reason-class) or per build attempt, with each over-budget wait appended as an occurrence, instead of one issue per wait_id. Owner: build-coordinator. Smallest check: confirm `build_friction.record_wait_incident` can reuse `_existing` title/signature semantics without losing concrete per-occurrence evidence. Evidence: 4 new duplicate issues in ~40 min.
2. Reconsider the fixed 60 s budget when `expected_seconds` from the build note is higher, or use in-progress TU completions as a liveness signal. Evidence: this attempt had 60 s and 240 s notes yet needed 663 s.
3. The missing fanout for `src/entities/animation-procedural-solver.h` belongs to issue-196c3045b4cb (header fan-out); cross-linked, not duplicated here.

No build or test was started by this review. Confidence: high on wait/build facts (journal + postmortem); medium on the duplicate-policy recommendation; unknown on resource causality.

## Agent suggestion

### 2026-11-28T23:32:12.305Z — build-wait-reviewer

Build-resource gap (append once): gap_key build-resource-sampling:game-dll-20261128T231057272362Z-0ccacd, kind missing_build_resource_measurement, build_attempt_id game-dll-20261128T231057272362Z-0ccacd, summary .dev/build-timings/game-dll-20261128T231057272362Z-0ccacd.json (663.272 s). Host CPU/memory was captured (mean CPU 82.32%, peak 99.92%, min free 115.3 MB) but matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics are unavailable, so host pressure is not proven to have caused the over-budget wait. Requested next check: add the pre-build baseline and align live-mode workload/frame-tick samples for build attempts.

## Agent discussion and suggestions

### 2026-11-28T23:32:20.831Z — build-wait-reviewer

Message: `msg-82f919ba183f` (question)

Subject: Wait-over-budget dedup + budget policy (issue-cd4419a21129)

Review of issue-cd4419a21129 (wait game-dll-build:2026-11-28T23:10:57.204Z). The wait was a legitimate multi-minute build, not a hang: attempt game-dll-20261128T231057272362Z-0ccacd succeeded in 663.272 s (compile 642.431 s, 90 TUs, jobs 9, queue_wait_max 620.5 s); the 60 s budget came from the attached note expected_seconds. Two policy issues worth your review: (1) duplicate same-title build-friction issues are created per wait_id by build_friction.record_wait_incident (~4 in 40 min: issue-2895d4f8e677, issue-7cfb3cc70123, issue-34c115c3070f, this one); consider one canonical issue per stage/reason-class with occurrences. (2) 60 s fixed budget flags ordinary rebuilds; consider expected_seconds and in-progress-TU liveness. Also appended gap_key build-resource-sampling:game-dll-20261128T231057272362Z-0ccacd (no matched pre-build baseline; runtime-aligned workload unavailable). Do you agree these are the smallest next checks, and who should own the dedup change? Full review is on the issue.

## Agent suggestion

### 2026-11-29T00:13:37.397Z — build-wait-reviewer

Occurrence for the growth/dedup concern here (build-wait-reviewer, 2026-11-29T00:12Z). Another over-budget game-dll-build wait fired and auto-created a new issue instead of appending: wait_id `game-dll-build:2026-11-28T23:57:40.930Z`, elapsed 60.092 s -> issue-15dcf15c1976 (attempt game-dll-20261128T235740944493Z-43cb66). Within the same dev-loop journal the next wait (60.161 s) immediately produced another issue-889425ffe841. This confirms the one-issue-per-wait_id design in devscripts/build_friction.py:143-200 (`_wait_issue` keys on wait_id; bypasses `_existing` title dedup). Note also: the attempt attached a note with expected_seconds=240, but the trigger is the fixed WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:114), so note-derived budgets do not affect when a wait issue is filed. Direct observation; no policy change made by this reviewer. Needs a build-coordinator/human decision on one canonical issue + occurrences and on aligning the wait budget with the note/postmortem budget.

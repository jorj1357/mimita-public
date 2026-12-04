# issue-8aae0621645f Independent Issue Review

# Task

- Task ID: bounded independent review issue-8aae0621645f (wake-cba1763b8de1)
- Owner: issue-review-sweeper
- Focus: `Wait over budget: exe-build at setup`; wait-attribution/proof status; whether the 2026-11-22 presentation-DLL remediation closed the class
- Summary: Verified readiness and proof state, read the issue doc and prior review (id 104), then compared the recorded wait to the current dev-loop journal, build timings, and current wait-tracking source. Appended one review (verdict `confirmed-partial-fix-attribution-open`, review id 795) and one measurable process proposal to issue-9a4503f6ed68. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-03T23:07Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits (config, devscripts, src, docs). This session edited no source and reverted nothing.
- Files created by this session: this changelog and append-only issue records written through `agent-coord.py issue review` / `issue suggest`.

# Requested behavior

- Complete one bounded independent review of issue-8aae0621645f starting from issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append observed facts, inference/uncertainty, contrary evidence, and one next discriminating check. Then do a short process review and, if evidence supports it, append one measurable proposal to the best existing improvement issue. Do not edit source, build, close, or claim a fix.

# Findings

- Readiness: ready=true, score 8/8, missing=[], state=in_review. `proof list --issue issue-8aae0621645f` returns `[]` (no proof task/record, no exemption). Only prior review is id 104 (build-wait-reviewer, 2026-11-22, verdict `confirmed-wait-policy-noise`).
- The exact `exe-build at setup / preparing build` signature recurred AFTER the 2026-11-22 presentation-DLL change: issue-38dd439ad62c (11-22T19:47Z), issue-79cec25b1b6a + issue-128ca34b21c6 (11-24), issue-6e15970df117 (11-27T17:27Z), all stage=setup, reason "preparing build", request_ids=[], stale build_id. The class was not eliminated by that fix.
- Real partial remediation did ship: commit 70f3c051 (2026-11-22) writes a distinct `presentation_dll` sub-stage (build.py:849-957) and a 30-min failure cache `.dev/presentation-dll-attempt.json` (build.py:797-810) after `setup` (build.py:779). This addresses the hidden ~77.76s failed child but leaves ccache_stats/source scan/preflight inside an untimed `setup`.
- Current dev-loop run 20261203_220224 has 5 `dev-loop.wait.over_budget` events (22:08-22:55Z), ALL game-dll-build at game_build; NONE exe-build/setup. The specific signature is dormant in the latest ~1h sample, not proven eliminated.
- Attribution defect confirmed LIVE on 2026-12-03: all 5 waits record `build_id=2026-12-03T21:14:40.778409Z` (previous artifact). For the 22:55:44Z wait, evidence generation=1011/source_generation=12 while the in-flight attempt was `game-dll-20261203T225441531716Z-be77f9`, generation 1012, success, total_seconds=440.351. Root: dev-loop.py:3884/3902/3919 set `build_id=self.latest_build`; `game_build_generation` is only assigned on completion.
- Reason-field defect also live: issue-b0bbb290e71f reason is a truncated raw worker JSON tail (`678.544,"build_attempt_id":...`), matching issue-6e08d89b55e3.
- The 5 waits each minted a new issue (created=true) and a reviewer wake within 47 minutes for the same kind+stage, each on a healthy build (e.g., 440.351s success): flat-60s false positives, not stalls.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4 and the build-friction/proof rules: kept build evidence separate from runtime proof, made no source/build change, did not close the issue, and did not duplicate existing proposals while adding one safe-capability angle.
- Followed `docs/specs/dev-loop/agent-self-improvement.md`, `docs/specs/dev-loop/agent-proof-and-verification.md`, and `docs/workflows/issue-intake-and-triage.md`.

# Exact implementation changes

- None. Append-only issue review + suggestion and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue list/issue readiness/proof list/issue review/issue suggest/activity set/end`, plus read-only inspection of `logs/2026-12-03/20261203_220224/dev-loop/events.jsonl`, `.dev/build-timings/game-dll-*.json`, and `devscripts/dev-loop.py` / `devscripts/build_friction.py` / `build.py`.
- Review artifact: issue-8aae0621645f review id 795 (verdict `confirmed-partial-fix-attribution-open`), 2026-12-03T23:03:47Z.
- Process proposal: appended to issue-9a4503f6ed68 at 2026-12-03T23:06:47Z (ship the wait-identity fix alone, unbundled from the human-gated dedup policy).

# Measured evidence

- 5 over-budget waits in run 20261203_220224 (22:08, 22:17, 22:32, 22:47, 22:55Z), all game-dll-build/game_build, all `build_id=2026-12-03T21:14:40.778409Z`.
- In-flight attempt for the 22:55:44Z wait: `game-dll-20261203T225441531716Z-be77f9`, generation 1012, success=true, total_seconds=440.351, per `.dev/build-timings/game-dll-20261203T225441531716Z-be77f9.json`.
- 10 build-friction issues whose title is `Wait over budget: exe-build at setup` exist; the newest post-fix recurrence is issue-6e15970df117 (2026-11-27T17:28Z).
- No proof record exists for this issue (`proof list` empty).

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: which non-presentation-DLL setup substep consumes >60s on later setup waits; whether the identity fix ships; whether the flat-60s/noisy-mint policy change is approved.

# Agent handoff context

- Owner of the wait-issue policy: wake-proof-wait (issue-9a4503f6ed68). Stage-accounting owner: issue-136d4553ff92. Presentation-DLL follow-up: issue-ae248907f1f1. Survivors of the class: issue-38dd439ad62c, issue-79cec25b1b6a, issue-128ca34b21c6, issue-6e15970df117.
- Next discriminating check: on the next `exe-build` wait at `setup`, read build/progress.json phase_seconds/phase_details and build/build-metrics.jsonl for that attempt to name the >60s substep, and compare the wait evidence `build_id`/`generation` to that attempt's `build_attempt_id`/generation. If no setup wait recurs over the next N exe builds, mark the class dormant but not proven.
- Do not redo: this review's evidence collection. Do not close as fixed without the next-check evidence and owner/human review.

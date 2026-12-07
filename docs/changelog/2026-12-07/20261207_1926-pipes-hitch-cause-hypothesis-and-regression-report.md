# Pipes hitch cause hypothesis and regression report

- Task ID: issue-2be3a893dc5e / pipes-hitch-root-cause-report
- Session ID: session-e67e0623b098
- Owner: pipes-hitch-root-cause-report
- Focus: `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md`
- Summary: Traced Dec. 5–6 performance claims to source changes and pinned runtime reports; documented the best-supported server hitch hypothesis, falsification criteria, and ongoing performance/behavior regression plan.
- Status: Report written; cause is supported but not isolated by a one-variable A/B. GPU offload is not evidenced. 240 FPS remains unmet; strict every-tick server budget remains unmet.
- Date, time, timezone: 2026-12-07T19:26:00Z, ISO 8601
- Branch: current shared checkout
- Base commit: shared checkout at task start; existing worktree changes preserved
- Final commit: working tree (not committed)

## Pre-existing changes

- The shared checkout had extensive concurrent source, spec, test, and issue work before this report. No gameplay code, config, or test implementation was changed by this task.
- This task appended a follow-up to the existing untracked gold checkpoint; it did not replace the historical checkpoint or claim its original work.

## Requested behavior

User asked to trace changelogs for what likely improved performance, test the GPU-offload recollection against repository evidence, and describe how to preserve the improvement with regression tests. A second linked user request asks for Rocket League movement/control/performance coverage, current pass status, and all-mode gates for existing and future modes.

## Decision record

- Problem and observed evidence: the Dec. 6 user commit says projectile performance improved and hitching stopped, while available logs show projectile phase falling from 7.6 ms/tick in run `20261206_170635` to 1.04 ms/tick in `20261206_navproj_g1071`. The latter change batch also included NPC/navigation work, so this does not isolate a single cause. Recorded client runs still miss the 4.167 ms frame budget.
- Options considered:
  1. Attribute the smooth feeling to GPU offload — rejected because inspected source/changelogs show no GPU migration; the work-distribution plan discusses it as future architecture, and the navigation implementation explicitly deferred worker threads.
  2. Attribute everything to the projectile change — rejected as too strong because NPC/nav changes shared the candidate and the human's exact smooth session is not pinned.
  3. Preserve the report as a ranked, falsifiable hypothesis and list a controlled A/B plus paired behavior regressions — chosen.
- Why this option: it follows the source history and measured phase evidence without confusing correlation with proof, while making the next experiment actionable.
- Falsifiable check: on the same pinned 24-actor Payload scene and quiet host, a candidate that changes only the pass-through fast path must lower projectile phase cost outside measured run-to-run noise while preserving actor damage, wall-decay/lifetime, and ordinary projectile collision. If phase cost and whole-tick tail do not move, H1 is weakened or falsified.
- Rollback: revert only the appended follow-up section and this changelog; no implementation or behavior changed.

## Specification alignment

- Relevant specifications/workflows: `docs/specs/performance/performance.md`, `docs/specs/performance/perf-report-overlay.md`, `docs/specs/performance/server-tick-budget.md`, `docs/workflows/measurement-hypothesis-driven-improvement.md`, `docs/workflows/runtime-scenario-validation.md`.
- Exact requirements: keep client frame and server tick evidence separate; identify artifact and run; report distributions and confounders; distinguish a runtime observation from source/build/human acceptance; missing or invalid evidence is not a pass.
- This documentation records the current all-mode coverage rule as a draft, not a verified capability. The existing canonical performance gate is opt-in for Payload; it does not prove every mode or Rocket League behavior.
- Related issue/context: `issue-2be3a893dc5e`, `issue-f7be57b463a0`, context `ctx-e1c54f708b4f`; the all-mode request was already linked as `ctx-ef899dcffc4f`.

## Exact changes

- Appended `2026-12-07 follow-up: changelog-traced cause hypotheses` to `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md`.
- Added timeline, measured before/after values, ranked hypotheses with verdicts, explicit GPU-offload finding, a one-variable A/B protocol, regression coverage for projectile and NPC behavior, separate 240 FPS/60 Hz verdicts, and Rocket League/all-mode coverage gaps.
- Added an evidence-bearing suggestion to `issue-2be3a893dc5e` linking the report and proposed next experiment.

## Validation

- Read `docs/ROUTER.md`, `docs/skills/documentation-checker-v1.md`, and `docs/workflows/measurement-hypothesis-driven-improvement.md`.
- `git diff --check -- docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md` -> clean (Git emitted only its standard LF-to-CRLF warning).
- No build or runtime test was run; this task changes documentation only. `python devscripts/changelog.py --validate docs/changelog/2026-12-07/20261207_1926-pipes-hitch-cause-hypothesis-and-regression-report.md` -> `[CHANGELOG] validate: no source/config changes; decision record not required`.
- Runtime measurements below are quoted from the pinned Dec. 6 changelog/journal reports; this task did not rerun those scenarios.

## Measured evidence reviewed

- Baseline `20261206_170635`, generation 1067, 23 NPC + 1 client: projectile phase 7.6 ms/tick, NPC 7.5 ms/tick, contact 3.1 ms/tick, mean server cadence 44.3 Hz.
- Candidate `20261206_navproj_g1071`, same nominal roster: projectile phase 1.04 ms/tick; pass-through fast-path event on 12/12 simulation steps; NPC phase 5.1 ms/tick; contact 1.79 ms/tick; 59.04 Hz mean and 59.78 Hz p50. Multiple code changes were bundled, so this is supporting correlation, not isolated attribution.
- Clean server-only `20261206_navproj_g1086b`: mean 59.999 Hz, zero dropped steps, average tick work 4.95 ms, but 64 of about 3,600 ticks exceeded 16.667 ms; maximum 28.81 ms. Strict every-tick budget remains a miss.
- Client `20261206_212848`, generation 1087: about 141 FPS, p50 6.36 ms, p95 10.30 ms, 8,414 frames over 4.167 ms. The 240 FPS client gate remains a fail.
- No inspected record shows GPU compute/render offload for the projectile/NPC work. The navigation changelog says worker-thread execution was deferred in favor of cross-tick deterministic time slicing.

## Human acceptance and open proof

- The user-reported smooth Pipes experience remains a valuable manual checkpoint, but its exact run/build is unpinned.
- No claim is made that Rocket League controls/settling pass a live performance gate, that all modes pass 240 FPS/60 Hz, or that the Dec. 6 smooth feeling has been reproduced.
- Next proof is a controlled fast-path A/B plus behavior-preservation checks; the all-mode workload matrix remains under `issue-f7be57b463a0`.


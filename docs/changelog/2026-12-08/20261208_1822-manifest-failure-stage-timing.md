# Emit manifest-stage timing on failed attempts

## Scope

Close the evidence-backed failed-stage timing gap in the root dev-loop. The change adds bounded stage diagnostics and makes recent history consume them for failed attempts. It does not change snapshot consistency, retry policy, build scheduling, inputs, or output artifacts.

## Evidence

Natural attempts `game-dll-20261208T173727485418Z-8e50d9` and `game-dll-20261208T175648406789Z-3057ff` each started `manifest_snapshot` and then failed without a terminal stage row, so their exact stage duration is unavailable. Attempt `game-dll-20261208T174223065390Z-899026` recorded a completed manifest snapshot of 20.858244 seconds in its timeline, but the saved summary omitted it and recent history skipped stage reconstruction for failures.

## Changes

- `devscripts/dev_loop/game_build.py`: timeout and exception exits from `manifest_snapshot` now emit `stage.failed` with typed `duration_ms`, a bounded `error`, and `failure_class`. The existing timeout failure return remains; other exceptions are re-raised unchanged.
- `devscripts/dev_loop/gui.py`: recent-history reconstruction now considers failed attempts too, using only the matching attempt's terminal `stage.completed` or `stage.failed` event. Started stages without a terminal event remain unknown.
- `docs/specs/dev-loop/build-why-and-postmortem.md`: the decision and acceptance for failed-stage timings were already recorded against issue `issue-136d4553ff92`.

## Decision record

**Problem and observed evidence:** Failed attempts could lose exact manifest-stage duration even though the attempt timeline retained stage events. For 8e50d9 and 3057ff the terminal stage row was absent; for 899026 a completed 20.858244-second stage was available but not reflected in the saved postmortem or failed-attempt history.

**Options considered:** Inferring duration from `build.failed` was rejected because failure handling can add unrelated time. Changing snapshot retries or freshness checks was rejected because it would alter build behavior without evidence that the consistency policy is wrong. Emitting the duration at the stage boundary and reconstructing only from terminal stage events was selected because it adds evidence without changing build decisions.

**Falsifiable check:** On the next naturally occurring manifest-stage failure, the attempt timeline must contain `stage.failed` with `duration_ms`, `error`, and `failure_class`; recent build history must show the measured duration. A stage with no matching terminal row must remain unknown. No build was started to perform this check.

## Validation and limits

`python -m py_compile devscripts/dev_loop/game_build.py devscripts/dev_loop/gui.py` passed. `git diff --check` passed. No live build has yet exercised the new producer or verified the dashboard display. The natural build watcher remains passive; the existing dev-loop reports no running build and a pending batch.

# DLL history shows per-attempt resource pressure

## Change

Recent DLL generation history now shows each attempt's persisted mean and peak
host CPU use and minimum available RAM. Attempts without complete resource
measurements are labeled unavailable. The dashboard reads the existing
postmortem summary; build scheduling, compiler behavior, and measurement
collection are unchanged.

## Decision

- Problem and observed evidence: Dec 8 attempt
  `game-dll-20261208T153253434436Z-17cb5f` completed generation 1120 in
  1,032.893 seconds. Its summary already contained resource measurements
  (96.78% mean CPU, 100.0% peak CPU, 151.0 MB minimum available RAM), but the
  recent-generation history displayed no resource values.
- Options considered: add a second resource measurement store (rejected because
  the attempt postmortem and resource sidecar already own the typed values);
  change build scheduling or compiler behavior (rejected because this task is
  about explainability and the observed compile delay needs separate design
  work); display the existing per-attempt fields (chosen).
- Chosen option: render mean/peak CPU and minimum free RAM in each recent DLL
  history item, marking incomplete records unavailable.
- Why: it exposes recorded pressure beside that attempt's compile and wait
  times without changing the build path or conflating current pressure with
  historical samples.
- Falsifiable check: with a saved attempt summary containing all three
  `postmortem.resource` values, the dashboard history renders them; with any
  missing value, it renders `resources: unavailable`.
- Durable decision: `docs/specs/dev-loop/dashboard.md`, Decision log,
  2026-12-08; issue `issue-136d4553ff92`.

## Evidence

- Attempt summary: `.dev/build-timings/game-dll-20261208T153253434436Z-17cb5f.json`
- Resource summary: `.dev/build-timings/game-dll-20261208T153253434436Z-17cb5f.resource.json`
- Attempt JSONL and 1 Hz resource JSONL are adjacent files with the same
  attempt ID.
- Source validation: pending.
- Dashboard visual acceptance: pending.

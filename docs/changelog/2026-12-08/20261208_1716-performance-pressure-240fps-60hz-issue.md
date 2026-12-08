# High-pressure 240 FPS / 60 Hz performance issue intake

- Task ID: issue-80aeccab948a / performance-pressure-240fps-60hz
- Session ID: session-3d92e4f36a30
- Owner: perf-goal-investigation
- Focus: `docs/issues/performance/20261208-meet-240-fps-and-60-hz-budgets-under-controlled--issue-80aeccab948a.md`
- Summary: Investigated live process identity, reviewed prior runtime performance evidence and contracts, and created a ready high-pressure performance issue linked to the existing per-run gate and all-mode matrix.
- Status: Issue created and ready; no source/config change, build, stress test, or runtime performance pass claimed.
- Date, time, timezone: 2026-12-08T17:16Z, UTC
- Branch: current shared checkout
- Base commit: shared checkout at task start; unrelated work preserved
- Final commit: working tree (not committed)

## User request

> issue create  like 240fps 60hz goals not being met need to meet even on resource pressure  like can u invesitgate live  and see why and get issue super strong for an agent o work on and stuff
>
> it should also work like
> like be total smooth at 99% cpua nd ram usage
> 240fps and 60hz met ther liek its so
> its like something so simple to run we shoudl get that optimized

## Decision record

- Problem and observed evidence: The user requests 240 FPS and 60 Hz to hold under high host CPU and RAM pressure. The canonical contract is every controlled client frame <=4.167 ms, and a separate server contract requires actual >=59.9 ticks/s plus a strict tick-time tail. At initial discovery `evidence-watch.py list --json` returned no processes. `dev-loop.py --status --json --no-coord` showed stale registry PID 6788, stale published build `2026-12-06T19:03:00.569282Z` (SHA `932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`), `source_current=false`, source generation 0 vs latest successful generation 5, and pending batch changes. `evidence-watch.py show 6788 --json` could not match it, so no current live performance result is attributable.
- Options considered:
  1. Claim the current live game is failing based on the registry PID — rejected because the read-only observer could not resolve the process or its run/journal identity.
  2. Reopen the existing generic 240/60 gate as a duplicate — rejected because issue `issue-e69d9b2c3837` already owns the single-run evaluator and `issue-f7be57b463a0` owns all-mode aggregation. Neither captures the user's distinct controlled 99% pressure-resilience target.
  3. Create a pressure-resilience issue linked to those owners, seed it with verified historical evidence, and require fresh pinned live pressure tests — chosen.
- Why this option: It preserves the user's stronger new constraint while reusing the current evaluator/matrix and avoids treating an unverified stale registration as live evidence.
- Falsifiable check: A pinned baseline and staged CPU-only, memory/commit-only, and combined-pressure runtime runs either meet every specified client-frame and server-cadence/tail predicate at the measured pressure, or identify the first failing scope and measured host/process/resource context. Missing or unsafe pressure cannot pass.
- Rollback: Revert the new issue and this changelog; no runtime, source, or config changed.

## Prior work reviewed

- Read `docs/specs/performance/performance.md`, `docs/specs/performance/server-tick-budget.md`, `docs/specs/dev-loop/system-resource-measurement.md`, `docs/workflows/measurement-hypothesis-driven-improvement.md`, `docs/workflows/issue-intake-and-triage.md`, and performance routes in `docs/ROUTER.md`.
- Read the Pipes performance checkpoint `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md` and Dec. 7 report `docs/changelog/2026-12-07/20261207_1926-pipes-hitch-cause-hypothesis-and-regression-report.md`.
- Prior evidence: projectile phase cost fell from 7.6 to 1.04 ms/tick across bundled work; a clean server-only run approached 60 Hz but 64 of about 3,600 ticks exceeded 16.667 ms, with 28.81 ms maximum; the cited best client sample was about 141 FPS with p50 6.36 ms and p95 10.30 ms. Those results show progress, but do not isolate a single cause or prove 240 FPS/60 Hz under pressure.
- Dec. 6 instrumentation added client CPU, page-fault, Swap, hitch, draw-call, and triangle evidence. A historical build-time sample reached mean host CPU 89.1%, peak 98.5%, and minimum free RAM 2233 MB. It was build-time resource evidence, not a runtime pressure test.

## Exact changes

- Created `docs/issues/performance/20261208-meet-240-fps-and-60-hz-budgets-under-controlled--issue-80aeccab948a.md`, issue `issue-80aeccab948a`, readiness score 10/10.
- The issue records separate client/server acceptance, a pinned live baseline, staged CPU/memory/combined pressure, strict resource/process identity evidence, safe stop limits, and reuse of issues `issue-e69d9b2c3837` and `issue-f7be57b463a0`.
- Added an evidence-based implementation order and prior performance numbers to the issue discussion.

## Validation and limitations

- Issue readiness returned `ready=true`, `missing=[]`, `invalid=[]`.
- `evidence-watch.py list --json` returned no discoverable game processes. The stale PID in dev-loop status could not be matched by `evidence-watch.py show`; no live run was started, adopted, or changed.
- No stress workload was started because the discoverable process/build identity was unresolved and the current publication was stale with a pending batch.
- No build, code test, FPS/tick pass, or human smoothness acceptance is claimed. The issue's next owner should launch a fresh exact-pinned root-dev-loop baseline before controlled pressure experiments.
- Related issues: `issue-e69d9b2c3837` (single-run gate), `issue-f7be57b463a0` (all-mode performance matrix), `issue-067bf728d818` (Payload server below 60 Hz), `issue-2be3a893dc5e` (Pipes hitch cause report).

## Intake cleanup

An unintended second placeholder issue record, `issue-6ca30bce98b9`, was generated by an attempted readiness-check command. It was marked done as a duplicate of `issue-80aeccab948a` with a proof exemption because no runtime behavior was changed or claimed. Its duplicate context was moved to the authoritative issue. Do not work the placeholder issue.

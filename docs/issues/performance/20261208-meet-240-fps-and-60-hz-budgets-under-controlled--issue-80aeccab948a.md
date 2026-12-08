# issue-80aeccab948a: Meet 240 FPS and 60 Hz budgets under controlled CPU and memory pressure

## Human report (verbatim, immutable)

> issue create  like 240fps 60hz goals not being met need to meet even on resource pressure  like can u invesitgate live  and see why and get issue super strong for an agent o work on and stuff
> 
> it should also work like 
> like be total smooth at 99% cpua nd ram usage 
> 240fps and 60hz met ther liek its so 
> its like something so simple to run we shoudl get that optimized


## Agent suggestion

### 2026-12-08T17:17:28.682Z — perf-goal-investigation

Evidence-based starting point and implementation order (2026-12-08): 1) Live discovery now: evidence-watch list returned no discoverable game process; dev-loop status exposed PID 6788 but marked its published build stale/source_current=false and a pending batch; evidence-watch show 6788 could not resolve it. Do not treat that registry entry as a measured live run or take it over. 2) Prior source/runtime trace in docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md and docs/changelog/2026-12-07/20261207_1926-pipes-hitch-cause-hypothesis-and-regression-report.md: projectile phase fell from 7.6 to 1.04 ms/tick across a bundled candidate; the clean server-only run reached 59.999 Hz but 64/~3600 ticks exceeded 16.667 ms (max 28.81 ms); best cited client sample was ~141 FPS (p50 6.36 ms, p95 10.30 ms). This shows progress and the remaining gap, but not an isolated cause or 99% pressure resilience. 3) Start with a fresh pinned live baseline on the existing 24-actor Payload workload; add same-artifact RL scene only via the registered matrix. Capture complete per-frame/per-tick tails and resource counters. Then stage controlled CPU, memory/commit, and combined stress while retaining an explicit safe stop condition. Attribute the first miss to a measured owner before optimization. 4) Existing perf-goal-gate treats host contention as INCONCLUSIVE; this issue's requested outcome requires a new controlled stress profile that yields an honest PASS/FAIL under pressure, not silently relabeling arbitrary uncontrolled contention. Coordinate the extension with issue-e69d9b2c3837 and issue-f7be57b463a0 so there is one evaluator/matrix. 5) Preserve fixed simulation correctness and the human Pipes feel checkpoint; do not claim the target until matching pinned runtime reports pass.

## Agent suggestion

### 2026-12-08T17:18:14.004Z — perf-goal-investigation

Evidence-based starting point (2026-12-08): evidence-watch list returned no discoverable game process. dev-loop status exposed PID 6788 with a stale build and pending batch, but evidence-watch show 6788 could not resolve it, so current live FPS/tick identity is unknown. Prior trace in docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md and docs/changelog/2026-12-07/20261207_1926-pipes-hitch-cause-hypothesis-and-regression-report.md: projectile phase fell from 7.6 to 1.04 ms/tick across bundled changes; clean server-only run reached 59.999 Hz but 64/~3600 ticks exceeded 16.667 ms (max 28.81 ms); best cited client sample was ~141 FPS (p50 6.36 ms, p95 10.30 ms). This is measured progress, not an isolated cause or 99% pressure proof. Next: obtain a fresh exact-pinned baseline using the existing 24-actor Payload scene, then staged CPU-only, memory/commit-only, and combined pressure with explicit safety stop conditions. Attribute the first miss using complete frame/tick and resource evidence before optimizing. Existing gate classifies arbitrary host contention as INCONCLUSIVE, so coordinate a controlled stress profile with issue-e69d9b2c3837 and issue-f7be57b463a0; reuse one evaluator/matrix and never treat INCONCLUSIVE as PASS. Preserve fixed simulation correctness and the human Pipes feel checkpoint.

// 2026-11-27
/* purpose
* define the build-time and resource budgets the finished system must meet
* make the whole-game DLL fast, small, and predictable under concurrent agents
* replace "more jobs" tuning with measured, memory-aware work reduction
* this file DOES NOT change build authority or approval rules
* this file DOES NOT claim current builds meet these budgets
*/

# Build performance budget

**Status:** Desired behavior contract.

## Budgets

Measured from request to a runnable generation on this checkout. Values are
wall time on the development machine, not summed CPU time.

| Interim scenario budget | p50 | p90 | Hard ceiling |
|---|---:|---:|---:|
| One changed leaf `.cpp` in one hot module | 10 s | 20 s | 30 s |
| 15–20 changed files in one hot module | 20 s | 35 s | 60 s |
| Changed header with fan-out ≤ 50 | 25 s | 45 s | 75 s |
| Full cold whole-game link | 120 s | 180 s | 240 s |
| Publish + activate | 1 s | 2 s | 5 s |
| Test run start to first ready event | 5 s | 10 s | 20 s |

## Current end-state target

- A no-op request reaches a validated, already-published DLL in under 1 second
  from request acceptance.
- Every C++ edit request reaches a ready, linked, coherence-validated,
  immutable DLL generation in under 1 second from request acceptance. This
  applies to `.cpp`, header, and mixed edits at every fan-out, cache state, and
  build size, including cold/full builds.
- Readiness is tied to the exact source revision accepted for that request.
  Queueing, deferred compilation, a stale DLL, or an unvalidated artifact does
  not satisfy the target.
- The existing under-10-second warm single-leaf `.cpp` objective remains a
  nearer-term milestone; meeting it does not meet the universal sub-second
  target. The interim scenario budgets above likewise do not replace it.

This is a desired end-state contract, not a claim that current builds meet it.
Until a correctness-preserving design is agreed, build behavior and settings
remain unchanged while passive measurements establish the baseline.

## Resource budgets

Per idle test client, at the default test frame cap:

```text
CPU      <= 0.25 logical core
memory   <= 350 MB working set
audio    muted unless explicitly enabled
```

Per whole-game build:

```text
host CPU mean   <= 70% of logical capacity
free memory     >= 2 GB to start; if paging starts mid-build, reduce to one job
compiler jobs   memory-aware; 10 hard max, 4-6 practical on a 16 GB host
paging          no build starts while pagefile pressure is above threshold
compiler priority below normal; link normal
```

The low-memory one-job fallback applies only to a build that is already
running. A new build is queued, not started, below 2 GB free or while paging is
measurable. It is not a promise that a compile will fit below 512 MB; the host
may become unresponsive or run out of memory, so the dashboard must keep the
critical pressure visible.

Four idle test clients plus one build MUST fit without paging.

## Build profiles

Three explicit profiles, each with its own object cache key:

| Profile | Optimization | Debug info | Use |
|---|---|---|---|
| `fast` | `-Og` | `-g0` | agent verification and test runs |
| `debug` | `-Og` | `-g1` | interactive debugging |
| `release` | `-O2` | `-g` | shipping |

`fast` MUST use:

```text
-ffunction-sections -fdata-sections
-Wl,--gc-sections
-Wl,--build-id=none
```

and MAY use `--strip-debug` for the runtime artifact while keeping an
unstripped copy beside it for symbols. The goal is a smaller link input and a
smaller output without losing journal line numbers (`__LINE__` is compile-time).

A profile change is a distinct cache identity. It must not silently invalidate
the existing cache; it creates a parallel one.

## Compiler cache (ccache)

The worker may prepend `ccache` to the compiler command. That is a second cache
layer on top of the content-addressed object cache, and it is allowed only
under a measured policy:

- Every build records `ccache` direct hits, misses, cache size, and the wall
  time spent in cache lookup/store.
- Keep `ccache` only when it produces a measured wall-time win over the object
  cache alone on this checkout.
- If the hit rate is low or the lookup/store time exceeds the saved compile
  time, disable it in the worker and remove the second cache layer.
- The decision and the numbers go in the postmortem.
- Agents still never invoke `ccache` directly. The root dev-loop worker is the
  only caller, and only under this policy.
- A cache directory change or a flags change is recorded as a cache identity
  event, not as a silent miss.

Acceptance for the policy: a build summary answers "did ccache help, by how
much, and why is it still enabled or disabled" without reading the worker
source.

## Memory-aware jobs

The compiler pool has a fixed upper bound, but its **active worker capacity is
recomputed during compilation**. The worker samples available physical RAM
every five seconds and updates the number of compiler tasks allowed to run:
This contract applies to the cold executable worker in `build.py` and the hot
game module worker in `devscripts/game_build_worker.py`.

```text
ram_jobs = max(1, floor((available_ram_mb - 1536) / 256))
cpu_jobs = max(1, logical_cores - 1)
capacity = min(ram_jobs, cpu_jobs, 10, requested_jobs_if_set)
```

Rules:

- The fixed-size executor is bounded by the largest allowed job count, while a
  live gate controls how many tasks may enter the compiler at once.
- When RAM capacity falls, lower the gate immediately. Already running compiler
  processes finish; queued tasks wait and no process is killed for resizing.
- Raise the gate only after RAM supports the higher count plus a 128 MB margin.
- Keep at least one worker so low-memory pressure is visible as slower progress
  rather than a silent stall; record the low-memory condition.
- Re-sample every five seconds during each compile batch. Record resource
  samples and each capacity change in the live build progress and timing log.
- CPU count is a hard capacity bound. Do not reduce workers just because total
  host CPU is high: that may be the compiler pool itself doing useful work.
- `--jobs`, when set, remains a ceiling. It does not prevent the live capacity
  from decreasing when resources tighten.
- No `high` priority for compiles.
- The final link runs at normal priority so it finishes predictably.
- The estimate and postmortem record initial/final capacity, every resize,
  sampled RAM/CPU, and the reason.

## Link budget

A link is a fixed per-generation tax. The finished system MUST keep it under
the budget by reducing inputs, not by accepting a 45-second link.

Required reductions, in order:

1. **Hot module split.** Link only the modules whose sources changed. Each
   module target is 30–60 MB and 1–3 s of lld time.
2. **Fast profile.** `-g0` and section GC reduce output size substantially.
3. **Identity wrappers.** The eleven module-identity wrappers MUST NOT rebuild
   on every generation. Runtime identity comes from host services; only
   standalone module DLLs keep compile-time identity.
4. **Object hygiene.** Remove stale objects and unknown-owner depfiles so the
   link input is the real input.

## Compile outliers

No single translation unit may exceed 10% of the full-build compile budget.

Current known outlier: `src/npc/recast-navigation.cpp` at 95–123 s. It MUST be
split into at least:

- the Recast/Detour build and configuration;
- the tile/mesh adoption;
- the query and path result adapter.

Each part must compile in a few seconds and keep the same public behavior.

## Header and fan-out budget

Covered in detail by
[`hot-modules-and-header-boundaries.md`](hot-modules-and-header-boundaries.md).
The build budget consumes those rules:

- a header edit reports its exact affected count;
- a header over budget cannot gain a dependent;
- PCH changes report that they invalidate every unit;
- generated identity headers do not fan out per generation.

## Estimate

Before a check or build, produce:

```text
changed files, affected TU count
compile p50/p90, worst TU
link p50/p90 and object count
estimate p50/p90
admission result
top three actions with seconds saved
```

The estimate learns per-path compile seconds from
`.dev/build-timings/*.json` and the resource samples. It is a forecast, not a
promise, and the postmortem records the error.

## Postmortem

Every build records:

- why;
- phase seconds: snapshot, compile, link, publish, activate;
- slowest TUs;
- per-TU queue wait;
- header fan-out;
- cache invalidations;
- host CPU mean and peak, minimum free memory;
- jobs chosen and why;
- suggestions ranked by measured seconds.

The largest measured cause MUST be acted on before the next build request.

## Acceptance

- A no-op request reaches validated ready state in under 1 s from request
  acceptance.
- Every C++ edit class, including arbitrary header fan-out and cold/full
  builds, reaches its exact validated generation in under 1 s from request
  acceptance.
- As an interim milestone, a warm one-file leaf change in a hot module
  completes under 10 s request-to-ready.
- A 20-file batch in one module completes under 20 s p50 and 35 s p90.
- No translation unit exceeds 10% of the full-compile budget.
- A build never drives free memory below 2 GB.
- Four idle test clients consume less than one logical core total.
- The estimate is within 25% of measured p50 on the same machine.
- The postmortem identifies the largest cause and the next action.

## Decision log

- 2026-12-08 — Set the desired no-op and every-C++-edit request-to-ready target
  to under one second, regardless of cache state, fan-out, or build size;
  preserve the warm single-leaf under-10-second milestone as an interim check.
  Rationale: the active user goal makes sub-second output the intended end
  state, while the separate milestone keeps current progress measurable.
  Context: issue `issue-136d4553ff92` and the user's active build-observability
  goal.

## Why builds are slow: measured diagnosis and experiments (2026-12-10)

Observed on this checkout: a full game-DLL build took 1038 s (generation 1179);
`src/mapeditor/map-editor-commands.cpp` alone took 607 s; a small clean train
took 58 s; queue wait reached 653 s behind another agent; available RAM fell to
279-343 MB; seven phase-1 attempts were spent on stale generated files,
concurrent-edit compile errors, and one link cache fault. The tables are time
slices, not additive.

### Mechanisms and why they change wall time

1. **Optimization level.** `-O2` runs the optimizer, inliner, vectorizer, and
   register allocation over every function; `-Og` runs fewer passes for
   debuggability; `-O0` skips almost all optimization. On a 607 s editor TU the
   pass count and peak memory are the dominant cost, so `-O0` can cut wall time
   sharply while producing a larger, slower binary. Use `-O0` only for
   edit-heavy tooling/iteration builds; keep `-Og`/`-O2` for gameplay and
   shipping. A profile is a distinct cache identity, never a silent flag change.
2. **Headers, PCH, and modules.** Every TU re-preprocesses and re-parses the
   headers it includes; a header with 101 dependents (`npc.h`) multiplies that
   cost. A precompiled header parses the common set once. C++20 modules would
   import a compiled interface instead of re-parsing text, but tooling and ABI
   must be proven. Measure one isolated subsystem before any migration.
3. **Translation-unit size.** A giant `.cpp` is one serial compile and one
   cache entry. Splitting it into focused TUs lets an edit compile only the
   affected file, exposes parallelism, and reduces agent edit overlap. It does
   not make a full cold build free, but it removes the 607 s single-file tax.
4. **Linker and link input.** LLD is already used. Link time grows with the
   number of sections/objects and debug data; `-ffunction-sections`,
   `-fdata-sections`, `--gc-sections`, and a smaller input reduce it. The link
   is a per-generation fixed tax, not the main 607 s cause.
5. **Compiler implementation.** GCC and Clang have different front ends and
   optimizers; one can be materially faster on the same code. Clang can target
   MinGW and use LLD, but the DLL ABI, hot-reload behavior, deterministic
   networking, and FPS must be verified before adoption. C++17 vs C++23 is a
   language standard, not a speed setting.
6. **Memory and paging.** Compilation is memory-heavy; at 279 MB free Windows
   pages to disk and a compile that should take seconds can take minutes. A
   memory floor and fewer jobs can be faster than more jobs. 32/64 GB RAM is
   justified only after hard-fault measurements show paging.
7. **Queue and trains.** Waiting for another agent's build is pure latency. A
   sealed build train removes per-agent slot waits; edits continue during a
   build. This does not make a TU faster, but it removes the 653 s wait class.
8. **Cache correctness.** A wrong cache hit forces a retry and can break the
   link (`ScenarioRecorder::instance`, `PauseMenu::isOpen`). The object key must
   include source/header hashes, compiler, flags, config, and generated schema;
   verify every expected object before link. A retry is not a speedup.
9. **Syntax preflight.** `-fsyntax-only` with the exact flags catches missing
   declarations, unqualified types, and signature errors in seconds without
   linking or taking the build slot. It would have prevented several failed
   attempts in this report.

### Experiment matrix (measured, not assumed)

| Compiler | Standard | Optimization | Linker | Cache | Purpose |
|---|---|---|---|---|---|
| GCC 15 | C++17 | current profile | GNU/LLD | existing | baseline |
| GCC 15 | C++17 | `-O0 -g0` | LLD | isolated | fastest iteration candidate |
| GCC 15 | C++17 | `-Og -g1` | LLD | isolated | debug/iteration balance |
| GCC 15 | C++17 | `-O2 -g` | LLD | isolated | shipping reference |
| Clang | C++17 | `-O0` / `-O2` | LLD | isolated | compiler comparison |
| GCC/Clang | C++20 modules | one subsystem | LLD | isolated | header-cost experiment |

Run each against the three slowest TUs (`map-editor-commands.cpp`,
`luau-script-host.cpp`, `server-gamemode.cpp`) and a matched small leaf. Record
wall time, peak RSS, object size, cache hit rate, and (for any profile used in a
gameplay run) server tick and client FPS. Use isolated build directories and
caches; do not disturb the shared published generation.

### Acceptance targets (desired, not current)

- Largest TU under 10 s after splitting (interim: identify and cap the 607 s TU).
- One-to-three-file incremental train under 5-10 s.
- Queue/seal-to-build-start under 5 s when idle.
- Zero agent-induced build conflicts (train + conflict protocol).
- Zero incorrect cached objects (identity verification before link).
- No-change build under 1 s; Lua/JSON edit applies in under 100 ms locally.
- No build starts below the free-RAM floor; no 100 % CPU thrash from too many
  compiler jobs.

### Decision log

- 2026-12-22 - User requested a 256 MB per-job estimate for a trial. Keep the 1536 MB reserve and ten-job ceiling. Check live capacity, available RAM and paging during the next build; revert if memory pressure harms build time.

- 2026-12-10 — Measure before changing compiler/profile defaults. The immediate
  wins are: one build train per N agents, a RAM floor + job cap, splitting the
  607 s TU, content-addressed cache verification, and an `-O0` iteration
  experiment. GCC vs Clang and modules are benchmark-gated. Rationale: the
  observed cost is memory pressure + one giant TU + queue latency, not proof
  that the language standard is slow. Context: user build diagnosis 2026-12-10,
  `issue-5534074d9309`.


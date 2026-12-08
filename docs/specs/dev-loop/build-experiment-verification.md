# Build experiment verification: PCH, header cost, and concurrency

Status: normative verification contract. This document does not turn on PCH,
change compiler flags, launch builds, or change default job limits.

Related: [build time observability](build-time-observability.md),
[build performance budget](build-performance-budget.md),
[header fan-out architecture](../../architecture/live-development/incremental-build-and-header-fanout.md),
[persistent build measurement workflow](../../workflows/persistent-build-and-fanout-measurement-agent.md).

## Intended behavior

Choose build settings using **save-to-live latency**, not compile speed alone.
The clock starts at the controlled edit and ends at the matching generation's
runtime activation on the relevant client/server. Keep request-to-ready and
request-to-active separate. A successful compile is not runtime proof.
A setting that makes builds faster but makes an active match hitch does not
qualify as an improvement.

## PCH-001: select the right PCH profile

Compare current per-file policy, PCH off, and a small stable PCH only where the
current policy and off show that include work is worth optimizing. Sample a
thin source (start with `src/npc/npc-world-query.cpp`), one heavy UI source,
and one multiplayer source. Use MiMITA's actual C++17 MinGW compile flags and
separate cache keys for each profile. Keep changing gameplay headers, notably
`packets.h`, out of broad PCHs. Do not copy the paper's PCH header list blindly.

Warm and alternate variants on the same pinned source, flags, and workload.
Record 30 paired warm single-source trials for a rollout claim; use a smaller
pilot to decide if it merits the full run. Report no-op, clean/PCH creation,
and PCH-dependency change cases separately. Track PCH use directly: GCC `-H`
marks valid and invalid PCHs, and `-Winvalid-pch` flags fallback. Use these
on diagnostic runs, not in one arm of the timed comparison. Ensure a test
change to a header inside the PCH invalidates affected objects; GCC
`-fpch-deps` can include those dependencies. Recheck normal-header
invalidation, no-op reuse, regression tests, and DLL activation.

## FANOUT-002: rank header edits by cost

Use compiler-generated depfiles to deduplicate the dependent translation
units for each header. Rank by both dependent count and the sum of observed
compile durations for those units in a comparable profile. Record coverage
and missing values; don't treat unavailable times as zero. Report measured
elapsed rebuild time separately, plus edit frequency over a fixed period;
treat estimated frequent-edit burden as a prioritization aid, not measured
time saved. The historical `packets.h` count of 156 is a starting point,
not today's dependency count. Validate any proposed split by measuring a
controlled header edit before and after and matching expected versus actual
rebuilt object sets.

## JOBS-001: find the fastest responsive job setting

Test the same fixed workload under the same active game/map/NPC and
background-app load. Compare the current limit with lower and higher settings
(e.g. 2/4/6/8/10/12 where supported), at least five interleaved repetitions each
for screening. Track low-water available RAM, commit and paging, game P99
frame time, and server tick rate in the same measurement window. Repeat the
finalists for a reliable tail estimate. Keep the fastest setting that meets
the mode's frame/tick budgets without sustained paging. Use only the root
Dev Loop for integrated builds; don't run competing full builds.

## Evidence and rollout gate

For each attempt retain the commit, variant, compiler/flags, target, cache
state, workload, attempt ID, source-to-object paths, dependency edges, queue
time, per-file compile times, link/publish, activation event and generation,
resource samples, and test results. Use monotonic durations and UTC
timestamps. Report cumulative per-file work separately from wall time:
overlapping intervals do not add up to elapsed time. Report median/P95 and
sample counts, and account for failed trials and unknown time explicitly.

Accept a profile change only when warm save-to-live improvement is larger
than run-to-run noise, no-op/header invalidation and regression checks pass,
and the matching generation activates without frame/tick regressions.
If a warm gain costs materially more on cold or header-change builds, report
that tradeoff against the observed workload mix before changing defaults.
A PCH fallback, stale object, failed activation, or game regression falsifies
the rollout claim. Restore the existing profile/limit and use its original
cache namespace on rollback. Keep routine telemetry compatible with the
existing observability spec; don't create a parallel timing pipeline.

## Evidence behind this decision (December 8, 2026)

- External GCC 15.2 benchmark: 516 ms ordinary vs 85 ms with PCH for an
  include-only C++17 test, startup excluded. No MiMITA code generation,
  linking, Windows workload, or PCH creation cost was measured. Even applying
  431 ms to all 156 historical dependents gives 67.24 s of summed compiler
  work, not 67.24 s off the clock.
- MiMITA already has a broad `src/pch.h` and per-source PCH policy in
  `devscripts/game_build_worker.py`. The in-repo November trials went the
  other direction: `npc-world-query.cpp` was 20.008 s with PCH versus 1.060 s
  without in a historical comparison. The 15-source trial also favored
  PCH-off for those files. Host load wasn't matched, so neither result
  establishes a repeatable saving for today's checkout. Preserve the
  existing configuration until the controlled comparison identifies a win.

Sources: [benchmark scripts and updated results](https://github.com/whatchamacallem/cxx-std-include-bench),
[original research note](https://lists.isocpp.org/std-discussion/2026/05/3369.php),
[GCC 15.2 PCH requirements](https://gcc.gnu.org/onlinedocs/gcc-15.2.0/gcc/Precompiled-Headers.html),
[GCC 15.2 dependency and tracing flags](https://gcc.gnu.org/onlinedocs/gcc-15.2.0/cpp/Invocation.html),
[Gen545 per-source evidence](../../changelog/2026-11-22/20261122-cpp-latency-pch-optout-measured-gen545.md),
[Mode 3 PCH-off evidence](../../changelog/2026-11-23/20261123_0902-mode3-pch-off-and-generation554.md).

// 2026-11-28 15:10 EST
/* purpose
* record Phase 0 of the complete-CPU-accounting plan requested by the human
* separate source, build, runtime, and unproven claims
* preserve the exact numbers, run IDs, journals, and build attempt
* this file DOES NOT claim a CPU reduction from the instrumentation itself
* this file DOES NOT rewrite the CPU issue history
*/

# Phase 0 CPU accounting: named threads, per-thread sampler, persistent maxframes

# Task

- Task ID: work-75c9d5739d70
- Owner: npc-cost-and-measurement
- Session: session-bccfd6d19d90
- Focus: performance / CPU accounting (user request 2026-11-28)
- Branch: checkpoint/one-checkout-condensation-20261111
- Build request: `build-request-5230f25bcfd7` (approved `auto:resource_pressure_idle`)
- Build attempt: `game-dll-20261128T200150...` → generation **827**
- Test run: `20261128_200454` (counter_strike just map / dust2cyberiav4 / tdm-validation), stopped after measurement

# Requested behavior

The human asked for complete CPU accounting: every process, every named thread,
function and source line, CPU vs wall time, inclusive/exclusive costs, and an
automatic collector. Phase 0 is the attribution layer only; optimization is a
later phase.

# Source changes

## `src/utils/thread-name.h` (new, header-only)

`mimita::threads::nameCurrentThread(name, role)` sets the OS thread description
(SetThreadDescription resolved dynamically) and writes one
`runtime.thread.started` journal event with `thread_id`, `thread_name`,
`thread_role`. `ThreadNameGuard` adds `runtime.thread.stopped` on thread exit.
Header-only so neither build list changes; no hot-path call.

Wired at: `audio-sound-loader`, `audio-music-predecode`, `perf-watchdog`,
`world-rebuild`, `duel-poll` (game DLL).

## `src/video/video-commands.cpp`

The `maxframes` console command now calls `VideoSettings::instance().save()`.
Before this, the cap applied only to the live pacer and silently reverted to
`config/video-settings.json` on the next generation init
(`main-systems.cpp:1258`).

## `src/gui/menus/settings-menu.cpp`

The Frame Rate Limit slider now calls `gFramePacer.setMaxFrames(...)` as well as
saving the value. Previously the slider changed the saved value but never the
live pacer, so it did nothing until restart.

## `devscripts/perf-watch.py` (rewritten, backward compatible)

- per-thread CSV (`--threads` / `--threads-csv`): thread id, OS name, thread
  creation UTC, user/kernel/total CPU seconds, delta, core %, host %, host CPU.
- `--run <run_id>` discovers server/client PIDs from the run manifest.
- `--pid` accepts multiple targets; native counters only (no PowerShell/WMI).
- actual measured interval per sample (not the configured interval), so a slow
  sample cannot inflate percentages.
- JSON summary with collector PID, host CPU mean/max, sample count.

## `devscripts/cpu-report.py` (new)

Prints the accounting table for a run: per-thread `core%`/`host%`, user/kernel
seconds, thread start UTC, per-process sums, and journal phase numbers via
`devscripts/measure-events.py` (presets `server-tick` and `frame`) rather than a
second journal parser.

## `devscripts/dev_loop/runtimes.py`

Every dev-loop launch now starts the per-thread collector automatically and
writes `<run>/cpu-threads.csv`, `<run>/cpu-process.csv`,
`<run>/cpu-threads.summary.json`, `<run>/cpu-threads.log`.
Disable with `MIMITA_RUNTIME_CPU_SAMPLE=0`. The collector exits when the target
processes exit or after 15 minutes.

## `config/hot-reload/packet-ledger.json` (regenerated)

`python devscripts/packet_registry_codegen.py --check` failed on a stale ledger,
which failed every game-DLL build in the pre-worker codegen stage. Regenerated
with the sanctioned generator; `--check` then passed. No packet source changed.

# Build evidence

- First attempt `game-dll-20261128T195351347755Z-52ab02` failed in pre_worker:
  `codegen check failed: packet_registry_codegen.py` (stale ledger).
- Second attempt, after the ledger fix and a new approved request, published
  generation 827: total 59.3 s, compile 43.2 s, link 4.9 s, 8 compiled / 639
  skipped. Postmortem resource: host CPU mean 89.9 %, minimum available memory
  **29.3 MB**; slowest TUs audio.cpp 38.9 s, duel-queue.cpp 28.1 s.
- Build-blocker mapping: the daemon marked the first retry `blocked` with
  "revision 95 failed" even after the source generation advanced; the request
  had to be released (`status=superseded`) and a new request filed. Recorded as
  build friction, not fixed here.

# Runtime evidence

Run `20261128_200454`, generation 827, client PID 8500 / server PID 29736,
sampled 1 Hz with the new collector:

- `runtime.thread.started` events present and named: server `world-rebuild`
  (tid 30324), client `perf-watchdog` (31292), `audio-sound-loader` (1184),
  `audio-music-predecode` (14548, followed by `runtime.thread.stopped`).
- Thread names are readable from outside the process. One pre-existing
  third-party name appeared: server tid 25664 `juice agent` (libjuice).
- Per-thread CPU over 10 s: client total ~155 % of one core in three hot threads
  (78.1 %, ~39 %, ~37 %); server total ~76 % of one core. The hottest client
  thread reported the string `0xdd100001`, which is not a name this change sets
  and is treated as an unknown/third-party label.
- The hottest threads on both processes are still unnamed because they are
  resident-EXE threads (main frame loop, listen server, network/ICE, replay,
  host job workers). Naming those needs a cold EXE build; that is the next
  experiment, not part of generation 827.

# What is proven / unproven

- Proven: named threads and start/stop journal events work in the game DLL;
  the external collector reads names, creation times, and user/kernel CPU;
  the report runs; the auto-start wiring compiles (`py_compile`).
- Proven (source): the console cap now persists and the settings slider reaches
  the pacer.
- Unproven (runtime): that the cap persists across a hot reload in a live
  session, because the test run had no agent command queue to type
  `maxframes 60`. Verification command for the next session:
  `maxframes 60` in the client console, then confirm `target_fps_max: 60` in
  `performance.fps` after a generation swap.
- Unproven: the empty-server generation-thread-leak hypothesis. The 9-hour
  baseline (0.64 core total, 0.16 core tick, 61 % in three long-lived threads
  created at generation swaps) is recorded in `issue-ed3ac775283d`; the
  confirmation needs the EXE-side names plus five forced reloads.

# Files changed

- `src/utils/thread-name.h` (new)
- `src/audio/audio.cpp`, `src/audio/music-manager.cpp`, `src/duel/duel-queue.cpp`,
  `src/network/server-authored-rebuild.cpp`, `src/perf/perf-frame.cpp`
- `src/video/video-commands.cpp`, `src/gui/menus/settings-menu.cpp`
- `devscripts/perf-watch.py`, `devscripts/cpu-report.py`,
  `devscripts/dev_loop/runtimes.py`
- `config/hot-reload/packet-ledger.json` (regenerated)
- `.dev/perf-captures/live-baseline-*`, `.dev/perf-captures/gen827-*` (artifacts)

# Next experiment
1. Name the resident-EXE threads (main frame loop, `listen-server-sim`,
   `server-room-register`, `ice-coordinator-poll`, `json-file-watch`,
   `replay-save-worker`, `log-capture`, `host-ready-watch`, host job threads) in
   one cold EXE build, then re-run the collector and confirm every hot thread is
   named.
2. Force five generation reloads on one idle server and compare live thread
   count and per-thread CPU before/after. Acceptance: no growth.
3. Then the highest measured single win: apply and prove the frame cap in a live
   session (expected main-thread drop from ~1 core to ~0.15 core at 60 FPS).

# Phase 1 - measurement found the cost (2026-11-28, later in the same session)

Phase 0 named the threads; that was enough to identify two defects.

## 1. Recursive watcher over build/game (fixed in generation 828)

`src/game/hot-status-tips.cpp` watched `build/game` and `build/hot-reload` with a
`JsonFileWatch` at 250 ms. `JsonFileWatch::collect` walks every entry of a root
recursively; `build/game` held **11,570 files**, so this watcher performed about
46,000 directory/stat operations per second to read four JSON files.

Measured before (run `20261128_202029_cpu-phase0b`, gen 827, 1 Hz per-thread):
- client `json-file-watch` **82.65 % of one core** across three watcher threads;
- server `json-file-watch` **42.9 %** across two.

Fix: the hot-status watcher is deleted; `update()` now stats
`current.json`, `progress.json`, `ready.json`, `change-report.json` at 1 Hz.
Animation/weapon watcher intervals raised from 100/250 ms to 500 ms.

Measured after (run `20261128_203523_cpu-cap`, gen 828):
- client `json-file-watch` **17.75 %** of one core; server **15.17 %**.

## 2. Generation swaps leak threads (fix written, build blocked)

Across one 827 -> 828 hot reload in the same processes:
- client 27 -> 34 threads: `json-file-watch` 3 -> 5, new perf-watchdog and
  audio-sound-loader; 22 of 27 pre-swap tids still alive, no
  `runtime.thread.stopped` for the old watchers.
- server 15 -> 18 threads: `json-file-watch` 2 -> 4, `world-rebuild` 1 -> 2;
  all 15 pre-swap tids still alive.

`shutdownWholeGameEntry()` stopped only audio and the perf watchdog.
`JsonFileWatch` instances lived in function-local statics that are never
destroyed, and world-rebuild/duel-poll were never stopped.

Fix written this session (not yet built): animation/weapon watchers moved into
resettable holders with `shutdownAnimationFileWatch()` /
`WeaponData::shutdownWeaponFileWatch()`; `shutdownWholeGameEntry()` calls both
plus `AuthoredWorldRebuildWorker::shutdown()` and `DuelQueue::endPolling()`.
Build request `build-request-af84988ccb77` is **proposed** and could not be
approved: two peers (`anim-editor-impl`, `tdm-ultra-elite`) were active and the
auto policy refused self-approval. A non-requester approval is required.

## 3. Frame cap persistence is runtime-proven

`maxframes 60` was delivered through the runtime command queue; the console
applied it and `config/video-settings.json` recorded `maxFrames: 60` (restored to
999 afterwards). FPS stayed 36-40 at ~25 ms/frame because the client was
work-bound and two other game processes were running; the cap is a ceiling.

## Revised next experiment

1. Approve and build `build-request-af84988ccb77`; repeat the swap test and
   confirm the thread count stays flat and old tids emit `runtime.thread.stopped`.
2. Then re-measure the 0-NPC client frame cost (2.26 ms unloaded vs 25 ms loaded)
   and the empty-server tick, where 83 % of a 2.1 ms tick is the gamemode phase
   with zero players.

# Phase 2 - build fast-fail and the failure ledger (2026-11-28, same session)

Trigger: attempt `game-dll-20261128T204054281833Z-f985d2` spent 593.4 s of
compile and then failed in an 18.4 s link with two undefined symbols. The two
defining sources had objects from 12:46 while the sources were edited at 15:32,
and the attempt's `changed_paths` contained only `src/duel/duel-queue.h`. The
build ran against a stale source manifest and skipped the edited TUs.

## Permanent fix in the worker

`devscripts/game_build_worker.py` now compares each source's mtime with its
object mtime during the object scan (`source newer than object`). One stat per
translation unit closes the class regardless of what the change report says.

Verification: generation 831 compiled exactly 4 TUs including
`src/entities/player-avatar-animations.cpp` and
`src/combat/weapon-json-config.cpp`, and linked in 4.349 s.
`build/game/current.json` gen 831 status ok.

## New tools

- `devscripts/build_preflight.py` - read-only C0/C4 preflight. Object-source
  freshness deduped across object variants (515 ms for 674 TUs, 391 ms for
  677). `--fail-on-stale` and `--forbid <path>` exit 1; `--symbols` adds an
  nm scan (opt-in, ~45 s).
- `devscripts/build-report.py` - cross-attempt ledger: failure classes,
  time-to-fail p50/p95/max, slowest phases and TUs, expected-vs-actual overrun.
- `devscripts/dev_loop/build_postmortem.py` - records `success`,
  `failed_phase`, `failure_class`, `expected_seconds`,
  `expected_overrun_seconds`, and adds a link-undefined-symbol suggestion.

## Ledger result (60 attempts, 2026-11-27T06:04Z .. 2026-11-28T21:04Z)

40 success / 20 failed:
- `codegen` 8, mean time-to-fail 22.9 s (max 128.4 s)
- `compile` 5, mean 45.4 s (max 63.0 s)
- `link-undefined-symbol` 4, mean **283.8 s** (max 621.2 s)
- `changed_source_preflight` 2, mean 234.4 s (max 440.6 s)
- `attempt_timeout` 1, 1086.1 s
- time-to-fail p50 30.6 s, p95 1086.1 s; 5 failures over 120 s

## Issue and coordination

- New issue `issue-8358938e06c8` with the f985d2 evidence and C0-C5 acceptance.
- Preflight result posted to that issue.
- Bounded messages sent to `anim-editor-impl` and `tdm-ultra-elite` describing
  the worker self-heal and asking them to run the preflight before their next
  build request.

## Still open

Wire C0/C1 into the check ladder before compile (warn-only first), add
admission (free RAM < 1 GB, host CPU > 90 %, active build), add per-header parse
attribution via `-ftime-report` for the slowest TUs, and set the incremental
budget (<=15 s for 1-5 files) with the overrun recorded per attempt.

# Phase 2b - admission gate, budget, Clang header attribution (2026-11-28)

## Admission gate in the worker

`devscripts/game_build_worker.py` now samples available RAM, host CPU (0.5 s),
and other `game_build_worker.py` processes before toolchain setup. It emits an
`admission` phase with `admission_status` and `admission_blockers`.
`MIMITA_BUILD_GATES=off|warn|enforce` (default `warn`); thresholds
`MIMITA_BUILD_MIN_RAM_MB` (1024) and `MIMITA_BUILD_MAX_CPU` (90). In enforce mode
a blocked attempt fails with exit 4 and `failed_phase=admission` in under two
seconds.

Live sample while writing this: 2402 MB free, 91.6 % host CPU, 0 other workers ->
`high_cpu` blocker. Under warn this records and continues.

## Budget per attempt

`build_postmortem.py` derives `budget_seconds` (note `expected_seconds`, else
`5 + 3 per changed source` capped at 60), `overrun_seconds`, and `budget_class`
(`under`, `over`, `over-2x`, `over-5x`) for every attempt.

## Clang installed and per-header attribution

`mingw-w64-x86_64-clang` 22.1.8 installed through pacman (52 MiB download).
New `devscripts/build_trace.py` compiles one TU with `clang++ -ftime-trace`,
parses `Parse*`/`Instantiate*` event details (`file:line:col`) and reports
per-file SELF milliseconds plus front-end/backend totals. Diagnostic only: it
never writes the object cache or `current.json`. `--top N` picks the slowest TUs
from the latest build attempt.

First finding was a regression this session introduced: `thread-name.h` included
`<windows.h>`, which cost **6.4 s in winnt.h and 2.4 s in minwindef.h** per newly
including TU. The header now declares the five kernel32 entry points itself with
Windows-compatible types and includes no Windows headers. Verified with GCC and
Clang in both include orders (`windows.h` before and after), exit 0.

## Verification state

- `build_preflight.py`: 391 ms, 677 TUs, 0 stale after generation 831.
- Generation 831 proved the self-heal: it compiled both defining TUs and linked
  in 4.349 s.
- The `thread-name.h` change and the worker gates are **not yet built**; build
  request `build-request-0c9b14ba3433` is waiting on `build_in_progress`
  (another agent's build). Next step: submit it with
  `--request agent-build --build-request <id>` once it is approved, then check
  the attempt for an `admission` phase and `budget` block.

# Phase 2c - admission verified, miniaudio isolated (2026-11-28)

## Admission verified in a real build

Generation 835 (attempt `game-dll-20261128T213304152208Z-686e0f`) recorded:

```text
phase admission mode=warn status=pass ram=1627.7 MB cpu=89.0 % provider=native
```

An earlier generation recorded `psutil unavailable` because the worker runs
under an interpreter without third-party packages. `host_admission_sample` now
uses `GlobalMemoryStatusEx` and `GetSystemTimes` deltas directly and keeps psutil
only as a fallback.

Budget fields are implemented in `build_postmortem.py` but will appear only
after the long-lived dev-loop process reloads that module (daemon restart);
attempts before the restart show no budget block.

## Miniaudio implementation isolated

New `src/audio/miniaudio-impl.cpp` holds the only `MINIAUDIO_IMPLEMENTATION`.
`audio.cpp` keeps declarations only.

Measured on generation 835 (3 compiled TUs):
- `src/audio/miniaudio-impl.cpp` 22.3 s
- `src/audio/audio.cpp` **19.3 s** (was 38.9 s)
- compile total 43.1 s, link 9.3 s

Audio verified at runtime on run `20261128_213448_audio-check`: client journal
records `audio.spatial.config.loaded`, two `music.track.started`, and
`audio.spatial.applied`. One `music.decode.failed` names a malformed asset path
(`assets/music/ingame/UW eric scp 066 A creep phonk that  WOTN like.wav .opus`),
pre-existing and unrelated to the split.

## Next measurement-driven step

The remaining 19.3 s in `audio.cpp` (and the same cost in `music-manager.cpp`)
is parsing the 4.2 MB header's declarations, not the implementation. The next
change is a GCC precompiled header for `miniaudio.h`, cached by the existing
flags identity, so every including TU memory-maps it instead of parsing. If that
is not compatible with the snapshot workflow, the fallback is an opaque bridge
header that hides `ma_*` types from gameplay TUs.

# Phase 3 - target architecture spec and open backlog (2026-11-28)

Documentation-only session; no code or build state changed.

- New target spec `docs/specs/performance/magic-wand-computational-architecture.md`
  written under the magic-wand rule: one producer per fact, hard budgets,
  sleep-by-default activity, finite named threads, compiled configuration, a
  checked and sealed build, and always-on instrumentation. It includes a
  falsifiable-claims table (with the measurement that would disprove each claim),
  open questions the spec deliberately does not answer, budgets, acceptance
  facts, and non-goals.
- Routed from `docs/ROUTER.md` under Performance.
- New backlog issues in the shared brain:
  - `issue-7f4a164e195e` CPU reduction after Phase 2 (frame cap value, empty
    server gamemode tick, NPC tiers, remaining watchers, replay/config polling,
    release build, leak-swap verification, client-frames name).
  - `issue-1bdac0adb9cf` build fast-fail after Phase 2 (request-path C0/C1,
    admission enforce flip, budget activation after a daemon restart, miniaudio
    PCH, gamemode include reduction before splitting, cached symbol index,
    automatic trace for over-budget attempts).
- Both issues carry an explicit debate prompt: one claim per reply, the metric
  and threshold, the run/attempt path, and the confounder.

Measured state recorded for the backlog (live run `20261128_213858`, RL free
play, 0 NPCs, 1 player): client 73.8 % of one core with the main thread at
71.46 % and `target_fps_max 999` (169-327 fps); json-file-watch 2.34 % per
process; server 23.9 % with `server-sim` at 21.53 %, 14 threads, no duplicate
named threads; server tick gamemode 2.42-4.51 ms, NPC 0.59-1.14 ms, snapshot
max 7.09-26.58 ms.


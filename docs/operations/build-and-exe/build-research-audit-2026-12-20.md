# MiMITA C++ build research audit

## Main finding

The published incremental build already reused 787 objects and compiled two.
Its total was 91.438 s. Avoiding a full rebuild alone will not get this case
near one second. One changed source, map-config.cpp, took 47.071 s. The link
took 7.891 s. The source preflight took 47.297 s and overlaps the reported
48.516 s compile time. Do not add those two figures.

Evidence is build/game/current.json, generation 1435, attempt
game-dll-20261220T200246762842Z-4779ab, and
.dev/build-timings/game-dll-20261220T200246762842Z-4779ab.json.
The later attempt e73e59 timed out at 3600 s and did not publish. Its record
does not establish a full recompile. Its output ended after the worker startup
line, with one job selected. Investigate that stalled attempt separately.

## Priorities

1. Profile map-config.cpp and other slow translation units using the existing
   GCC timing support. Check whether the 47 s was compiler work or host
   contention. Split only the expensive cohesive code if the measurements
   support it. A single changed file cannot benefit much from extra jobs.
2. Investigate the timed-out worker and preserve its logs. Confirm actual
   child process state, CPU, memory, and progress before changing timeouts.
3. Reduce frequently edited header fanout. Published fanout includes pch.h
   770, structured-log.h 392, physics-types.h 316 and config.h 280.
   Keep stable library headers in the PCH and move volatile definitions
   behind narrower interfaces. Measure before and after each split.
4. Measure the fast no-op and source-only paths, including scan and publish
   overhead. Preserve cache validation and the shared dev-loop authority.
5. Compare compiler caching against the existing object cache only after
   measuring real misses. Try scheduling and compiler changes in bounded
   experiments. Keep modules and unity builds lower priority.

## Status key

IMPLEMENTED means source or configuration was found. PARTIAL means only part
of the requested contract was found. VERIFIED is reserved for a checked
specific observation in the cited evidence. UNKNOWN means the audit did not
establish the whole behavior. MISSING means no implementation was located
in the inspected paths, not a proof of repository-wide absence. BROKEN
means a concrete failure was observed. No GUI or multiplayer acceptance was
performed in this audit.

## Shared builds

| ID | Status | Evidence and remaining work |
|---|---|---|
| B01 | IMPLEMENTED | agent-build-queue.md R-BUILD-TRAIN-01 and agent_coord.py record shared requests. Exercise two requests in one train. |
| B02 | IMPLEMENTED | R-BUILD-TRAIN-01 seals a manifest. Verify compatible requests share one attempt. |
| B03 | PARTIAL | Request recovery exists in dev_loop and test_build_request_recovery.py. The timed-out attempt shows terminal failure, but automatic startup under all queue states is unproven. |
| B04 | IMPLEMENTED | agent_coord.py same_snapshot_in_flight and snapshot_already_published paths deduplicate. Exercise equivalent requests. |
| B05 | PARTIAL | Shared integration builds serialize. Explicit previews can use separate resources under authority policy. Check admission and resource limits. |
| B06 | IMPLEMENTED | agent_coord.py request ownership and build request records. Check requester attribution in a live train. |
| B07 | IMPLEMENTED | dev_loop/source_snapshot.py and snapshot_fingerprint in agent_coord.py. Check against sealed artifact identity. |
| B08 | PARTIAL | Train manifest and pending_after_generation exist. Verify request-to-published coverage after concurrent edits. |
| B09 | PARTIAL | Drift is recorded for the next train. Verify automatic follow-up startup after publication. |
| B10 | IMPLEMENTED | devscripts/module_verify.py and its target definitions support isolated verification. Verify the changed target's actual test output. |

## Compilation

| ID | Status | Evidence and remaining work |
|---|---|---|
| C01 | VERIFIED | current.json reports 2 compiled and 787 skipped for the published incremental attempt. |
| C02 | IMPLEMENTED | game_build_worker.py parse_depfile, header_input_signature and scan_entries use dependency data. Verify a private-header edit. |
| C03 | PARTIAL | Published fanout lists large shared headers. Split based on edit frequency and dependent count. |
| C04 | IMPLEMENTED | src/pch.h and worker source_uses_pch enable PCH; confirm actual GCC PCH use and time savings on representative files. |
| C05 | PARTIAL | Forward declarations require per-header review. Check complete-type requirements before removing includes. |
| C06 | MISSING | No module rollout established in inspected build path. GCC 15 modules need dependency ordering and toolchain validation. |
| C07 | IMPLEMENTED | Content-addressed object cache and optional ccache() in build_toolchain.py. sccache integration and benefit unverified. |
| C08 | VERIFIED | Published attempt selected one worker for one changed source. This does not measure throughput on a clean build. |
| C09 | IMPLEMENTED | memory_aware_jobs in game_build_worker.py chooses capacity from host resources. Benchmark under normal competing workloads. |
| C10 | VERIFIED | Published dependency records show RocketSim, RocketGPU and RL physics cache hits with zero dependency build seconds. |
| C11 | VERIFIED | Published linker is lld and link_seconds is 7.891. No alternative linker comparison was run. |
| C12 | PARTIAL | hot-modules-and-header-boundaries.md and hotness-matrix.md describe hot boundaries. Runtime coverage varies by module. |
| C13 | PARTIAL | hotness-matrix.md describes data reload paths. Verify Lua edits for each supported owner. |
| C14 | IMPLEMENTED | module_verify.py supports independent targets. No native target was built in this audit. |

## Output and deadlocks

| ID | Status | Evidence and remaining work |
|---|---|---|
| D01 | VERIFIED | NonBlockingOutput and Progress.record in game_build_worker.py. Stalled-stream test passed. |
| D02 | VERIFIED | NonBlockingOutput writer test passed in test_game_build_stdout_recovery.py. |
| D03 | VERIFIED | Bounded queue saturation test passed in the same file. |
| D04 | VERIFIED | Dropped-output counter assertion passed in the same file. |
| D05 | VERIFIED | dev_loop/game_build.py read_worker_output and blocked-callback test passed. |
| D06 | VERIFIED | Blocked callback test passed with child pipe drained. |
| D07 | PARTIAL | Progress persistence under stalled output passed. Full publish under stalled output was not exercised. |
| D08 | IMPLEMENTED | Worker writes progress and published current metadata; dev_loop/game_build.py records attempt results. Check all terminal paths. |
| D09 | VERIFIED | test_game_build_stdout_recovery.py passed its stopped-consumer tests. |

## Progress and diagnostics

| ID | Status | Evidence and remaining work |
|---|---|---|
| P01 | IMPLEMENTED | Progress.record and progress.json track completed work. Compare displayed percent with stage costs. |
| P02 | PARTIAL | Build timing and budget history exist. Validate ETA error against completed attempts. |
| P03 | VERIFIED | Published timing JSON separates compile, link, scan and publish. Preflight overlaps compile. |
| P04 | VERIFIED | current.json slowest_compiles identifies map-config.cpp at 47.071 s. |
| P05 | VERIFIED | current.json records compiled and skipped counts. |
| P06 | IMPLEMENTED | stale_reason and record_cache_invalidations in game_build_worker.py. Check reason coverage on each invalidation type. |
| P07 | PARTIAL | Postmortem and resource samples exist. Timeouts can leave incomplete phase metrics. |
| P08 | IMPLEMENTED | current.json records revision, code_hash and DLL identity. Verify dirty source identity against the sealed request. |
| P09 | PARTIAL | Historical timing JSON exists. Compare equivalent workload and host conditions. |
| P10 | VERIFIED | e73e59 retains failed_phase=attempt_timeout and worker output in its timing JSON. |

## Dashboard

| ID | Status | Evidence and remaining work |
|---|---|---|
| G01 | IMPLEMENTED | dev_loop/gui.py _add_restart_watcher_menu_item and _run_restart_watcher_command; dashboard resource tests exist. |
| G02 | UNKNOWN | Check watcher restart with a live game and the configured default. |
| G03 | IMPLEMENTED | gui.py select_all_processes and quality/check_dashboard_process_select_all.py. |
| G04 | PARTIAL | Process ownership is part of dashboard and runtime registry specs. Verify live human/AI attribution. |
| G05 | UNKNOWN | Verify a live AI launch does not steal focus. |
| G06 | UNKNOWN | Verify the actual AI launch command and window mode. |
| G07 | UNKNOWN | Verify minimized startup on Windows. |
| G08 | UNKNOWN | Verify monitor selection in the live dashboard. |
| G09 | PARTIAL | Coordination board reports task, phase and build. Verify GUI displays live state. |
| G10 | UNKNOWN | Visual review of icon, theme and text size remains. |

## Verification scenarios

| ID | Status | Evidence and remaining work |
|---|---|---|
| T01 | IMPLEMENTED | R-BUILD-TRAIN-01 defines shared builds. Run a two-request integration proof. |
| T02 | IMPLEMENTED | pending_after_generation records drift. Verify the follow-up contains it. |
| T03 | PARTIAL | test_build_request_recovery.py exists. Timeout evidence shows failure reporting, not all accepted-request paths. |
| T04 | VERIFIED | Published incremental attempt compiled two objects, including the identity provider, and skipped 787. |
| T05 | PARTIAL | test_game_build_stale_layout_objects.py checks freshness. Run a pinned private-header build. |
| T06 | PARTIAL | Cache marker fast-path tests passed after fixture correction. Measure a live no-change build. |
| T07 | VERIFIED | test_game_build_stdout_recovery.py passed. |
| T08 | VERIFIED | e73e59 recorded attempt_timeout. Worker failure recovery beyond timeout remains untested. |
| T09 | UNKNOWN | Requires a live watcher restart with a running game. |
| T10 | PARTIAL | Artifact identity is recorded. Verify against requested snapshot and launched artifact. |
| T11 | UNKNOWN | No server-start run in this audit. |
| T12 | UNKNOWN | No client-join run in this audit. |
| T13 | UNKNOWN | No reconnect run in this audit. |
| T14 | IMPLEMENTED | module_verify.py exists. Native compilation requires dev-loop approval. |

## Launcher

| ID | Status | Evidence and remaining work |
|---|---|---|
| L01 | IMPLEMENTED | dev_loop/launcher_build.py and dev-loop.py launcher-build handler. No build requested here. |
| L02 | IMPLEMENTED | launcher_build.py stores evidence under .dev/launcher-builds. Verify a successful artifact and hash. |
| L03 | PARTIAL | launcher/main.cpp contains channel selection and version handling. Verify release download. |
| L04 | PARTIAL | launcher/main.cpp supports unstable names and channel selection. Verify published unstable download. |
| L05 | IMPLEMENTED | versionDir and active-version.txt in launcher/main.cpp. Verify installation on a clean profile. |
| L06 | UNKNOWN | Verify live download and install progress. |
| L07 | UNKNOWN | Verify patch notes from published metadata. |
| L08 | PARTIAL | launcher/updater_stage1.h exists in the shared tree. End-to-end self-update remains unverified. |
| L09 | UNKNOWN | Verify dev-loop launch resolves the latest stable artifact. |
| L10 | UNKNOWN | Channel, install and launch identity require an end-to-end run. |

## Additional research

| ID | Assessment |
|---|---|
| R01 | Trial sccache only if the existing object cache misses useful repeat work. Its GCC and Windows support does not guarantee this MinGW/PCH combination works. Verify cache hits and output equivalence. |
| R02 | Existing optional ccache integration is the first comparison. Check direct/depend modes and PCH restrictions. Do not assume a second cache wins. |
| R03 | Ninja supports depfiles, pools and restat. Compare scheduler overhead with the current worker before replacing it. Preserve dev-loop ownership. |
| R04 | GCC -ftime-report is already supported by the worker. Prioritize it on the slowest real translation units. |
| R05 | IWYU can find unnecessary includes using a compatible Clang setup. Review Windows and MinGW compatibility before applying suggestions. |
| R06 | packet_registry_codegen.py and resident_state_codegen.py have write_if_changed. Check other generators for unchanged writes. |
| R07 | Unity builds can reduce repeated parsing but one edit recompiles the entire batch. Trial small stable groups and check symbol collisions. |
| R08 | Current build already uses lld. Measure link verification and actual linker separately before switching. |
| R09 | Compare Clang on representative MinGW-compatible sources with equivalent flags and output checks. No measured result yet. |
| R10 | ThinLTO is relevant only if release optimization uses LTO. It is a separate toolchain experiment. |
| R11 | GCC 15 documents incremental LTO. Check actual flags and installed linker plugin support before testing. It does not speed ordinary non-LTO compilation. |
| R12 | Separate PCH groups may reduce invalidation but add build variants and complexity. Measure header churn and PCH hit rate first. |

## MiMITA-specific research

| ID | Assessment |
|---|---|
| M01 | IMPLEMENTED: stale_reason and cache invalidation records in game_build_worker.py. Check completeness. |
| M02 | PARTIAL: header_fanout_top is published. Add a warning only if frequently changed headers exceed an agreed budget. |
| M03 | PARTIAL: flags_identity includes mode and flags. Check all output paths for configuration isolation. |
| M04 | IMPLEMENTED: flags_identity, compiler stamp, source revision and dependency signatures. Test changed compiler binaries and flags. |
| M05 | PARTIAL: compile_priority metadata exists; published attempt reports it disabled. Test duration-based ordering on larger batches. |
| M06 | PARTIAL: changed-source preflight exists. Measure latency and ensure priority cannot starve required work. |
| M07 | IMPLEMENTED: module identity provider source is generated separately. Published attempt compiled that provider in 0.956 s. |
| M08 | VERIFIED: published dependency cache hits and zero build seconds. |
| M09 | IMPLEMENTED: dev_loop/game_build.py snapshot and overlay paths; R-BUILD-TRAIN-01 records later drift. Do not create extra worktrees. |
| M10 | IMPLEMENTED: object counts, invalidations and postmortems. Check whether cache lookup time and wrapper hit statistics are available. |
| M11 | PARTIAL: timing JSONL and resource sampling exist. Inspect timeline for idle gaps and attribution. |
| M12 | IMPLEMENTED: module_verify.py supports small targets. Verify a representative target through the approved workflow. |

## Benchmark plan

Use the root dev-loop and approved requests. Do not invoke compilers or
workers directly. Record generation, revision, flags, host load, peak RAM,
wall time, object counts and artifact paths. Repeat comparable runs before
attributing a difference to an optimization.

| Scenario | Current evidence | Next measurement |
|---|---|---|
| No change | Cache marker tests pass | Confirm zero compiled and record total time |
| One CPP | 2 compiled including identity provider, 91.438 s | Repeat with a small and a slow source |
| Private header | Freshness tests pass | Record actual transitive dependents |
| packets.h | No current pinned benchmark | Count dependent TUs and measure rebuild |
| Lua | Hotness depends on owner | Confirm no C++ build for supported reload |
| Dependencies unchanged | Published dependency cache hits | Confirm on next attempt |
| Clean build | No comparable clean run here | Use approved isolated experiment if warranted |
| Four requests | Train implementation found | Record shared attempt count and wait time |
| Edit during build | Drift tracking found | Verify next published generation includes edit |

## Primary references

## Source navigation

- B01–B09: docs/specs/dev-loop/agent-build-queue.md:86 and
  devscripts/agent_coord.py:5064, 5094, 5119.
- B10, C14, T14, M12: devscripts/module_verify.py:47.
- C01–C05, C07–C09, C11, P01–P08, M01–M07, M10–M11:
  devscripts/game_build_worker.py:603, 942, 1168, 1407, 1416, 1421,
  1487, 1564, 1635, 1729, 3008, 3087, 3561, 3949.
- C06, C12–C13: docs/specs/hotreload/hotreload.md,
  docs/specs/hotreload/hotness-matrix.md and
  docs/specs/dev-loop/hot-modules-and-header-boundaries.md.
- C07, R01–R02: build_toolchain.py:56 and
  devscripts/game_build_worker.py:2852.
- C10, P09–P10, T04, T08, M08: the generation and timing files in Main finding.
- D01–D09, T07: devscripts/game_build_worker.py:80, 942,
  devscripts/dev_loop/game_build.py:1409, 1429 and
  devscripts/quality/test_game_build_stdout_recovery.py.
- G01–G10: devscripts/dev_loop/gui.py:88, 3712, 3861 and
  docs/specs/dev-loop/dashboard.md.
- T01–T03, T10: docs/specs/dev-loop/agent-build-queue.md and
  devscripts/quality/test_build_request_recovery.py.
- T05–T06: devscripts/quality/test_game_build_stale_layout_objects.py and
  devscripts/quality/test_game_build_cache_marker_fast_path.py.
- T11–T13: docs/specs/dev-loop/multi-instance.md and
  docs/workflows/multi-client-dev-testing.md. Runtime proof remains open.
- L01–L10: devscripts/dev_loop/launcher_build.py:58,
  devscripts/dev-loop.py:4539 and launcher/main.cpp:240, 314, 462.
- R06: devscripts/packet_registry_codegen.py:403 and
  devscripts/resident_state_codegen.py:265.
- M09: devscripts/dev_loop/source_snapshot.py:62 and
  devscripts/dev_loop/game_build.py:314, 468, 723.

## External documentation

- [GCC 15.2 precompiled headers](https://gcc.gnu.org/onlinedocs/gcc-15.2.0/gcc/Precompiled-Headers.html)
- [GCC developer options](https://gcc.gnu.org/onlinedocs/gcc-15.2.0/gcc/Developer-Options.html)
- [GCC 15.2 optimization options](https://gcc.gnu.org/onlinedocs/gcc-15.2.0/gcc/Optimize-Options.html)
- [GCC modules](https://gcc.gnu.org/onlinedocs/gcc-15.1.0/gcc/C_002b_002b-Modules.html)
- [ccache manual](https://ccache.dev/manual/latest.html)
- [sccache](https://github.com/mozilla/sccache)
- [Ninja manual](https://ninja-build.org/manual.html)
- [CMake unity builds](https://cmake.org/cmake/help/latest/prop_tgt/UNITY_BUILD.html)
- [CMake configure_file](https://cmake.org/cmake/help/latest/command/configure_file.html)
- [LLD](https://lld.llvm.org/)
- [Clang ThinLTO](https://clang.llvm.org/docs/ThinLTO.html)
- [Include What You Use](https://github.com/include-what-you-use/include-what-you-use)

## Validation

The three focused Python test modules for stdout recovery, source-only cache
markers and stale layout objects passed 14 tests after fixing stale schema
fixtures. The stdout test emitted a ResourceWarning about an unclosed pipe.
The initial run had two failures because test fixtures still used marker
schema 1 while the worker requires schema 2. The source-only fixture now
isolates project freshness from unrelated live edits. The separate freshness
test still exercises real temporary files. No C++ build, deployment or
runtime benchmark was started for this audit.

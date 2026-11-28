// 2026-11-28 17:06 EST
/* purpose
* record the read-only CPU accounting pass for user context ctx-afc09a1426c8
* separate source, build, runtime, and unproven claims
* preserve the exact run IDs, journals, and per-thread numbers
* this file DOES NOT claim a code change or a CPU reduction from this pass
*/

# CPU backlog answer: post-build idle server split and one-swap leak-fix proof

# Task

- Agent: map-editor-intake-20261128
- Work session: work-cef6aad3a21c
- User context: ctx-afc09a1426c8 — "can ew get cpu usge down further ? what else is left to do"
- Issue: `issue-7f4a164e195e` (forum thread; CPU reduction after Phase 2)
- Type: read-only measurement and issue evidence. No source edit, no build, no
  config change.

# Source and build evidence

- No compiler inputs changed. The only build in flight was `eb3629`
  (owner `anim-editor-impl`), which published generation **836** at
  22:02:45Z (postmortem: compile 549.1 s, link 8.1 s, 15 compiled / 633
  skipped, peak host CPU 100 %, minimum free memory 223.9 MB).
- The tree still carries unrelated uncommitted agent edits
  (`src/mapeditor/*`, `src/entities/aim-commands.cpp`, `devscripts/*`); this
  pass did not touch them.

# Runtime evidence — server after the build quieted

Pinned run `20261128_213858` (arena2, `vehicle_freeplay`, 0 NPCs, 0 players),
server PID 29008, 20 s at 1 Hz. Artifacts:
`.dev/perf-captures/cpu-task-20261128-2205-server-{process,threads}.csv` and
`...-server-summary.json`.

- Total **15.3 % of one core** (host mean 27.2 %, no build running).
- `server-sim` **11.6 %**, one `json-file-watch` **3.6 %**, every other thread
  ~0.0 %.
- `performance.server-tick-window`: `gamemode_avg_ms` **2.06** (`max` 5.66),
  `npc_avg_ms` **0.48** with `npcs: 0`, `snapshot_avg` ~0.02 ms.
- Conclusion: idle server CPU is almost entirely `serverGamemodeTick` work;
  snapshot and persistence are not the cost. This confirms the empty-server
  lever on a quieter host.

# Runtime evidence — watcher number correction

During the build, the same run sampled client **118 %** and server **63.6 %**
of one core, with `json-file-watch` at **21-29 %** per process
(`.dev/perf-captures/cpu-task-20261128-2200-threads.csv`). Idle, one live
watcher is **3.6 %**. The build-time figure was inflated by the build writing
the watched trees; the watcher cost is a build-time contention problem more
than an idle problem. The two recursive watchers are resident/EXE-owned
(`src/utils/json-file-watch.cpp` `owner=resident`), so converting them to
`ReadDirectoryChangesW` or raising the interval is an EXE-build decision.

# Runtime evidence — thread-leak fix across one real swap

The generation-836 swap at 22:02:46-47Z on server 29008 emitted:

- `runtime.thread.stopped` for `json-file-watch` tids 30844 and 22108 and
  `world-rebuild` tid 23232 (old generation);
- `game.generation.old_shutdown` -> `new_init` -> `swap_end` -> `activated`;
- `runtime.thread.started` for `json-file-watch` 28788 and `world-rebuild` 5216.

Server thread count **14 -> 14** for one swap. This is one of the five forced
swaps the acceptance needs; the 5-swap check remains unproven.

# Observation, unproven

Client PID 29584 exited during the same 22:02:46.8Z swap. Its journal stops at
`runtime.thread.stopped` (`json-file-watch` 28344) with no
`game.generation.swap_end`/`activated` and no exit event, while the server
finished the same swap normally. Recorded as an observation, not a defect:
run ownership and crash artifacts were not checked by this pass.

# What is left (ranked, unchanged from the issue thread)

1. Client frame cap: `config/video-settings.json` still `maxFrames: 999`; the
   client main thread is the dominant consumer. A 60 Hz cap is the single
   largest lever and is a human feel decision the user deferred.
2. Empty-server `serverGamemodeTick`: 2.06 ms/tick with 0 players and 0 NPCs.
3. Gate empty world-sim phases (NPC/melee/contact/impacts with nothing live).
4. Throttle three 60 Hz config stat polls (`npc-difficulty-config.cpp`,
   `melee-rules-config.cpp`, `server-world-destruction.cpp`).
5. NPC tiers/budget, release `-O2` A/B, replay ring-buffer gate, centralize
   config polling, name the `client-frames` thread (overwritten as
   `0xdd100001`), and complete the 5-swap leak proof.

Items 2-4 were declared as paths by `cpu-investigation`, so this pass did not
edit them; it added measurement and swap evidence to the issue instead.

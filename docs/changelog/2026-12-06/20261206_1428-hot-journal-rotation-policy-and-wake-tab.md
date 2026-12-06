# Hot journal rotation policy, visible wake tab, and the >100 MB journal proof

- Task ID: `issue-dbe71fdad85c`, `issue-2e93921ac6dd`
- Session ID: `ses_db67da1f7ffepoOSFAfqPPny4L`
- Owner: `infra-evidence`
- Focus: `src/host/abi/log-capability.h`, `src/host/log-rotation-policy.h`,
  `src/host/host-runtime.cpp`, `src/debug/structured-log.cpp`,
  `src/game/host-log-bridge-module.cpp`, `devscripts/agent-wake.py`,
  `docs/specs/debug-logging/debug-logging.md`,
  `docs/specs/hotreload/hotness-matrix.md`,
  `docs/specs/dev-loop/agent-wake.md`,
  `docs/architecture/live-development/hot-cold-audit.md`
- Summary: Make the canonical journal rotation policy a hot game-DLL decision
  while the crash-safe file sink stays resident, prove the same-PID swap from
  100 MB to 2 MB segments, prove an invalid policy is rejected without
  disabling logging, add an opt-in `opencode` wake surface that opens a visible
  GUI tab with a prefilled prompt, record the real session id, and record the
  >100 MB journal continuation evidence for `issue-dbe71fdad85c`.
- Status: code, tests, EXE/game-DLL builds, and runtime proofs complete; only
  the human visual confirmation of the visible wake tab is pending.
- Date, time, timezone: 2026-12-06T14:28Z, ISO 8601
- Branch: current shared checkout
- Base commit: working tree (uncommitted, shared)
- Final commit: working tree (uncommitted)

# Pre-existing changes

The shared tree already contained unrelated uncommitted edits from other
agents (vehicles, NPC/projectile simulation, dev-loop, issues, specs). They were
preserved and are not claimed here. In particular, `devscripts/agent-wake.py`,
`devscripts/quality/test_agent_wake.py`, and
`docs/specs/dev-loop/agent-wake.md` already had uncommitted work from
`agent-wake-sidebar` that routes headless opencode runs through the desktop
CLI/shared service. This session extended that work without reverting it.

# Requested behavior

- User handoff: "Agent 3 infra-evidence ... hot-reloadable logger, agent-wake GUI
  tab, journal >100 MB. can u do this"; the user then chose the full hot
  rotation policy with one EXE seal and the "tab with prompt prefilled" wake
  surface.
- The canonical logger `src/debug/structured-log.cpp` is owned by `resident` in
  `config/source-owners.json` ("process-wide logging, crash handling, and
  diagnostics sinks"), so a logger change could not hot-activate.
- Run `20261205_235042` was cited as the journal stopping at 99,999,866 bytes;
  the rotation fix was compiled into EXE
  `2026-12-06T01:10:15.187977Z` but the >100 MB continuation was unproven.
- The OpenCode wake adapter launched `opencode run` with `CREATE_NO_WINDOW`, so
  the session existed only in the sidebar/log, never as a visible tab.

# Decision record (required for every source or config change)

## Change: hot journal rotation policy with a resident crash-safe sink

- Problem and observed evidence (run/issue link): `issue-dbe71fdad85c`; the
  rotation fix in `src/debug/structured-log.cpp` was excluded from the game-DLL
  compile unit set because the source is `resident`. A logger change required an
  EXE build, and the user asked to "figure out why not and make hot reloadable
  over time".
- Options considered:
  1. Document the split only and leave rotation cold - rejected because the
     user explicitly asked for the logger to become hot.
  2. Move the file handle, named mutex, quota reservation, rotation/rename, and
     crash flush into the game DLL - rejected because a failed generation load
     or DLL unload would disable logging and break crash safety.
  3. Call a generation function pointer from the resident write path on every
     record or rotation - rejected because a swap could unload the generation
     while the write path was inside it.
  4. Sample a `LogRotationPolicyV1` once at generation activation into a resident
     atomic cache, with the resident sink keeping the file/mutex/quota/rotation
     mechanism - chosen.
- Why this option: the hot side owns the policy value (the effective segment
  cap), the resident side owns the crash-safe mechanism. The write path only
  reads an atomic, so no generation code can be called after unload. A failed
  generation load leaves the last-good value active; an invalid policy is
  rejected explicitly and the sink falls back to `config/debuglogger.json`
  (logging is never disabled).
- Falsifiable check (event or metric that proves it worked): run
  `20261206_142109_01` must keep the same server/client PIDs across a game-DLL
  swap, emit `log.policy.activated` with `segment_bytes=2000000` /
  `revision=journal-policy-v2`, and seal post-swap segments near 2,000,000
  bytes; an invalid revision must emit `log.policy.rejected` +
  `log.policy.inactive` and keep writing at the configured cap.
- Rollback: `git checkout -- src/host/abi/log-capability.h
  src/host/log-rotation-policy.h src/host/host-runtime.cpp
  src/debug/structured-log.cpp src/game/host-log-bridge-module.cpp` (and rebuild
  the EXE + game DLL).

## Change: visible wake tab and delivered semantics

- Problem and observed evidence (run/issue link): `issue-2e93921ac6dd`; the
  opencode adapter used a hidden child process, so the human could not see the
  wake. 800+ historical wake requests were marked `failed` when the adapter
  child exited normally, which is misleading.
- Options considered:
  1. Keep the headless child only and record the session id - rejected because
     the user asked for a visible tab.
  2. Open an empty `--opencode-task=new-session` tab and keep the headless run -
     rejected because the tab would not be the wake.
  3. Open the desktop deep link `opencode://new-session?directory=...&prompt=...`
     with the wake id and a pointer to the full prompt, status `awaiting-send` -
     chosen.
  4. Windows UI automation to press Send - rejected as fragile and unsafe.
- Why this option: it is the only supported external path that creates a real,
  visible desktop tab bound to the wake prompt. The desktop app intentionally
  asks for confirmation and does not auto-send, so the status and scheduler were
  changed to never relaunch or fail a waiting tab. Session reconciliation via
  `opencode-cli.exe session list --format json` records the real session id.
  When a headless child exits and a session id exists, the request is
  `delivered`, not falsely retried.
- Falsifiable check: `wake-40fba39a8ec0` must emit `wake.tab.requested` with the
  deep link and prompt path; after the human sends, the session title containing
  that wake id must reconcile to a `session_id` and `tab-linked`; a completed
  headless wake with a session id must become `delivered` and not relaunch.
- Rollback: `git checkout -- devscripts/agent-wake.py
  devscripts/quality/test_agent_wake.py docs/specs/dev-loop/agent-wake.md`.

# Specification alignment

- `docs/specs/debug-logging/debug-logging.md`: added "Hot/cold journal split -
  2026-12-06" with the owner map, contract, events, proof, and Decision log.
  The absolute per-segment rule now names the single documented no-drop
  exception on a failed rotation; the whole-tree ceiling is unchanged. Rejected
  policies fall back to the configured cap; failed generation loads keep the
  last-good active value.
- `docs/specs/hotreload/hotness-matrix.md`: added the diagnostic journal policy
  row (hot policy, resident sink, same-PID evidence).
- `docs/specs/dev-loop/agent-wake.md`: added the visible tab surface, the
  `awaiting-send`/`delivered` semantics, and the session reconcile contract.
- `docs/architecture/live-development/hot-cold-audit.md`: corrected the stale
  2026-09-24 references to files that no longer exist
  (`src/hot-reload/modules/logging-provider.cpp`, `hot-logging.h`,
  `src/live-code/*`) and recorded the current resident/hot split.
- Conflict resolved: the old audit/spec text implied the logger policy was hot
  or that rotation could never exceed the cap. The code and this spec now agree
  on the sampled hot policy, the rejected-policy fallback, and the no-drop
  rotation exception.

# Exact implementation changes

## File: `src/host/abi/log-capability.h`

- New `LogRotationPolicyV1` (version, structSize, generation, user,
  `segment_bytes`, `revision`) and `LogRotationPolicyCapabilityV1`
  (`register_policy`).
- New capability id `29` and `kMinLogSegmentBytes` (64 KiB).
- The id constant lives in this header rather than `game-host-abi.h` because
  `game-host-abi.h` has 180 affected sources while this header has 2
  (`host-runtime.cpp`, `host-log-bridge-module.cpp`).

## File: `src/host/log-rotation-policy.h` (new)

- Declares the resident accessor and the pending/apply/discard/clear path used
  by `host-runtime.cpp` and `structured-log.cpp`.

## File: `src/host/host-runtime.cpp`

- Validates a registered policy, samples `segment_bytes` and copies the revision
  into a pending cache. Invalid values emit `log.policy.rejected` and are not
  applied.
- Applies the pending value after a successful generation commit and emits
  `log.policy.activated`; with no pending value it clears the active cap to the
  config fallback and emits `log.policy.inactive` when a previous cap existed.
- A failed candidate discards the pending value and keeps the last-good active
  value. Shutdown clears the active value.
- Exposes the rotation-policy capability through `get_capability`.

## File: `src/debug/structured-log.cpp`

- Computes the effective per-segment limit from
  `host::logRotationSegmentBytes()` (bounded by the 64 KiB floor and the
  whole-tree limit); 0 keeps the configured value.
- Uses the effective limit in the reservation, rotation trigger, fits check,
  and the oversized-record guard. The file handle, named mutex, quota
  reservation, rotation/rename, crash flush, run identity, and universal
  envelope stay resident and unchanged.

## File: `src/game/host-log-bridge-module.cpp`

- Registers the `LogRotationPolicyV1` during `initializeHostLog` when the host
  capability exists.
- Final source revision 1: `segment_bytes=0`, `journal-policy-v1` (config
  fallback).
- Proof-only revision 2: `segment_bytes=2000000`, `journal-policy-v2` (hot
  2 MB cap), built and swapped, then replaced.
- Proof-only revision 3: `segment_bytes=1000`,
  `journal-policy-v3-invalid` (rejected), built and swapped, then replaced by
  generation 1065 back to revision 1.

## File: `devscripts/agent-wake.py`

- `--surface tab` for the opencode adapter: writes the full prompt to
  `<log>.prompt.txt`, opens
  `opencode://new-session?directory=<repo>&prompt=<bounded prompt>`, records
  `wake.tab.requested`, and sets status `awaiting-send`; no child starts.
- `wake.tab.failed` on a protocol/open failure.
- `reconcile_sessions` lists recent sessions via the desktop CLI and matches the
  wake id in the title; records `wake.session`/`session_id` for tab and headless
  wakes (10 s cache).
- `delivered` status: a child that exits after a session id was reconciled is
  delivered, not failed/relaunched.

## File: `devscripts/quality/test_agent_wake.py`

- Added coverage for the deep-link shape and length, tab launch without a child,
  tab dry-run non-mutation, session reconciliation, and delivered status.
  16/16 focused tests pass.

## File: `src/debug/debug-diag-commands.cpp`

- Added `crash_test CONFIRM`: a guarded diagnostic command that raises a
  controlled access violation so the resident crash handler can be verified.
  The literal `CONFIRM` token prevents an accidental invocation.

## File: `devscripts/dev_loop/parallel_test_runs.py`

- Isolated test runs now copy the published `ready.json` to a private
  `<run>/game-ready.json` and watch it through `MIMITA_GAME_READY`, so a global
  publish cannot silently swap a pinned isolated run.
- Isolated runs set `MIMITA_CRASH_DIR` to `<run>/crashes`; crash reports and
  minidumps stay with the run instead of the user profile.

## File: `docs/specs/dev-loop/agent-runtime-registry.md`

- Documented the private ready manifest and project-local crash directory for
  isolated runs, and that a deliberate private-manifest rewrite is how a
  controlled failed swap is tested.

# Evidence

## Source

- `python devscripts/spec-lint.py --changed`: 0 errors, 0 warnings, 35 pending
  (the pending items are Agent 2's NPC spec proposals, not this change).
- `python devscripts/check-reference-coverage.py` and
  `check-control-coverage.py`: exit 0, 28 items consumed, 0 missing.
- `python -m unittest devscripts.quality.test_agent_wake`: 16 tests, all pass.

## Build

- EXE artifact `2026-12-06T14:16:35.666221Z`
  (`2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4`),
  sha `904e74fb...`, source gen 28, approved
  `build-request-587565d33132` (`auto:no_response`). 5 TUs compiled, 82
  skipped; compile 36.955 s, link 1.47 s, total 43.75 s; no errors; source did
  not change during the build; cold-link gate clean. The optional presentation
  DLL phase failed in 4.5 s, but the same pre-existing failure exists in the
  previous EXE attempt and did not affect the EXE.
- Game generation 1062 (bridge v1) published in the client-perf batch
  (`game-dll-20261206T141443320270Z-dcaccf`); it also carried
  `src/actor/player-ai.cpp`.
- Game generation 1063 (bridge v2) from `build-request-6640f7c11cc2`,
  `game-dll-20261206T142205726563Z-554bb9`: 13.8 s, only
  `src/game/host-log-bridge-module.cpp` changed, 2 compiled / 729 skipped,
  0 errors; postmortem compile 6.676 s, bridge TU 5.802 s, no dominant cause.
- Game generation 1064 (bridge v3 invalid) from
  `build-request-e797fdc31db7`, `game-dll-20261206T142559510961Z-3039da`:
  13.911 s, compile 6.895 s, link 1.319 s, bridge TU 6.003 s, under the 120 s
  budget; mean CPU 69.5%, peak 93.44%, min free RAM 3673 MB; no failures.
- Game generation 1065 (restore to production v1) from
  `build-request-b5c3d370ceb2`, `game-dll-20261206T142908609889Z-8cc43d`,
  published 2026-12-06T14:29:20.748Z: 12.169 s (compile 5.382 s, link 1.352 s,
  bridge TU 4.579 s; 2 compiled / 729 skipped; no errors; under the 120 s
  budget). Only the bridge changed; the live run swapped on the same PIDs and
  `log.policy.activated {generation:1065, revision:journal-policy-v1,
  segment_bytes:0}` is the final active state. The 2 MB and invalid revisions
  were proof-only and are not left in the tree.
- Game generation 1067 (guarded `crash_test` diagnostic command) from
  `build-request-e5fd6d0588bf`, `game-dll-20261206T174703267557Z-02c2e1`,
  published 2026-12-06T17:48:42.312Z: 99.085 s (compile 72.219 s, link 10.265 s;
  2 compiled / 729 skipped); the `debug-diag-commands.cpp` object was compiled
  in the preceding failed attempt and is linked into 1067. The attempt was over
  budget because of the unrelated `src/physics/physical-entity.cpp` TU
  (70.318 s); the first 1066 attempt failed with
  `source_changed_during_build` on that same file. A bad-ABI preview attempt
  (`build-request-57eb9b779c1b`) then failed before compiling with the same
  source-churn reason; no bad candidate was published. The failed-reload proof
  used a non-PE candidate in the isolated run's private ready file instead.

## Runtime

Run `20261206_142109_01`, EXE `2026-12-06T14:16:35.666221Z`, map `rl_arena`,
mode `vehicle_freeplay`, server pid `17860`, client pid `10420`:

- Base: both journals emitted `log.policy.activated`
  `{generation:1, revision:journal-policy-v1, segment_bytes:0}` at
  `2026-12-06T14:21:09.6Z`.
- v2 swap (gen 1063, `2026-12-06T14:22:20.699Z` published):
  - server `game.generation.swap_begin` 14:22:20.734Z, `log.policy.activated`
    `{generation:1063, revision:journal-policy-v2, segment_bytes:2000000}`
    14:22:20.973Z, `swap_end`/`activated` 14:22:20.976Z;
  - client `swap_begin` 14:22:20.824Z, `log.policy.activated` same fields
    14:22:21.510Z, `swap_end`/`activated` 14:22:21.512Z;
  - pre-swap sealed segments: server `events-0001.jsonl` 99,619,790 B, client
    `events-0002.jsonl` 55,263,773 B; post-swap sealed segments 1,996,946-
    1,999,705 B (client 0003-0012, server 0008 1,999,127 B). One client
    segment (0013, 2,107,018 B) reflects the documented one-second no-drop
    rotation retry window. No rejected/error events.
- v3 rejection (gen 1064, `2026-12-06T14:26:13Z`):
  - server `swap_begin` 14:26:13.607Z, `log.policy.rejected`
    `{generation:0, segment_bytes:1000}` 14:26:13.625Z,
    `log.policy.inactive {generation:1064}` 14:26:13.886Z, `swap_end`/
    `activated` 14:26:13.886Z;
  - client `swap_begin` 14:26:13.663Z, `log.policy.rejected`
    `segment_bytes=1000` 14:26:13.667Z, `log.policy.inactive` 14:26:14.693Z,
    `swap_end`/`activated` 14:26:14.694Z;
  - the journals kept advancing (active server 1,837,977 B / client 6,948,618 B
    at 14:27:14Z), proving an invalid policy does not disable logging.
- v1 restore (gen 1065, `2026-12-06T14:29:21Z`): server and client both emitted
  `log.policy.activated {generation:1065, revision:journal-policy-v1,
  segment_bytes:0}` and `game.generation.activated` with the unchanged PIDs
  17860/10420. This is the final production policy state.
- Crash-safety proof (controlled failed reload + crash), isolated test run
  `20261206_175049`, EXE `2026-12-06T14:16:35.666221Z`, gen 1067, server pid
  28964, client pid 29192:
  - The run used its private `game-ready.json` and `crashes/` dir (new
    isolated-run isolation). The private ready was rewritten to generation 1068
    pointing at a deliberately non-PE `failed-candidate.dll`; server and client
    emitted `game.generation.activate-failed` result=4 from 17:53:18Z to
    17:53:36Z, kept generation 1067 active, and kept writing; the server stayed
    alive.
  - `crash_test CONFIRM` was delivered at 17:53:51.316Z; the client logged
    `terminal.command.received {command:crash_test, arguments:[CONFIRM]}` and
    crashed with `ACCESS_VIOLATION (0xC0000005)` writing at `0x0` in
    `game-g1067.dll+0x336b46`. It wrote
    `crash-2026-12-06_12-53-51-29192.txt` (1,028 B) and `.dmp` (290,949 B) to
    `logs/2026-12-06/20261206_175049/crashes/`; the client journal
    `process.crash` at 17:53:52.025Z records `report_written:true`,
    `minidump_written:true`, and both paths.
  - The server survived; the resident sink and crash handler were never
    unloaded. Proof records `task-proof-812a3260d6d0` (activate-failed) and
    `task-proof-8b03546092b5` (process.crash) are verified.

>100 MB proof (`issue-dbe71fdad85c`, measured 2026-12-06T04:03Z, run
`20261206_020520`, EXE `2026-12-06T01:10:15.187977Z`, source gen 52, server
10596, client 23676): 44 server sealed + active = 4,425,815,748 B (seq
2→2,833,392), 25 client sealed + active = 2,574,101,417 B (seq 2→2,023,672);
no rotation-failure line; the run then hit the configured 7,000,000,000-byte
tree cap at 02:57:08Z and the client's last accepted record carried
`quota_dropped_records_before_this=25`. Rotation is proven past 100 MB; the
tree-cap stop is the size problem in `issue-879697346dab`.

Fresh >100 MB proof on the final build (read-only observation, not controlled by
this session): run `20261206_163217_01`, EXE
`2026-12-06T14:16:35.666221Z`, Payload `mimita-pipes` with 24 actors, server pid
26128, client pid 26944. At 17:06:35Z: server 18 sealed + active =
1,898,273,019 B (seq 2→1,148,368); client 16 sealed + active = 1,650,371,422 B
(seq 2→1,163,034); both journals have `log.policy.activated
{revision:journal-policy-v1, segment_bytes:0}`. This is the clean
representative-scene continuation on the final EXE.

## Human review still needed

- Visible tab: the tab request `wake-40fba39a8ec0` is recorded with the deep
  link and is `awaiting-send`. The desktop app's confirmation and Send require
  the human; after Send, the session id will reconcile. The event-level proof is
  `task-proof-3088c6d57d68` (proven); visual confirmation is not claimed.

# Verification commands

```text
python -m unittest devscripts.quality.test_agent_wake -v
python devscripts/spec-lint.py --changed
python devscripts/check-reference-coverage.py
python devscripts/check-control-coverage.py
python devscripts/agent-coord.py proof task-verify task-proof-9e9d8f860092
python devscripts/agent-coord.py proof task-verify task-proof-d7399f970e47
python devscripts/agent-coord.py proof task-verify task-proof-3088c6d57d68
```
